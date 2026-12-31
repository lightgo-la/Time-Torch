#include "TTEnvironment.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "TTArt.h"
#include "TTCityGenerator.h"
#include "TTHouseLogic.h"
#include "TTShared.h"
#include "UObject/ConstructorHelpers.h"

ATTEnvironment::ATTEnvironment()
{
	PrimaryActorTick.bCanEverTick = true; // only for the weather and the lamps of some maps
	PrimaryActorTick.bStartWithTickEnabled = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	// Late afternoon: the sun stands low over the sea on the south (-X) side of the city.
	Sun->SetRelativeRotation(FRotator(-27.f, 38.f, 0.f));
	Sun->Intensity = 9.f;
	Sun->LightColor = FColor(255, 226, 190);
	Sun->LightSourceAngle = 0.9f;
	Sun->CastShadows = true;
	Sun->bCastCloudShadows = false;
	Sun->ContactShadowLength = 0.012f; // blades of grass, buttons and door handles are too small for the shadow map
	Sun->VolumetricScatteringIntensity = 1.f;

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SourceType = ESkyLightSourceType::SLS_CapturedScene;
	SkyLight->bRealTimeCapture = true;
	SkyLight->Intensity = 2.3f;
	SkyLight->bLowerHemisphereIsBlack = false;
	SkyLight->LowerHemisphereColor = FLinearColor(0.22f, 0.2f, 0.18f);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->SetMobility(EComponentMobility::Movable);
	Fog->FogDensity = 0.011f;
	Fog->FogHeightFalloff = 0.11f;
	Fog->FogInscatteringLuminance = FLinearColor(0.09f, 0.11f, 0.15f);
	Fog->DirectionalInscatteringExponent = 16.f;
	Fog->DirectionalInscatteringLuminance = FLinearColor(0.40f, 0.31f, 0.21f);
	// The air close to the camera catches the light: rays between the houses, cones below the lamps. Only with the qualities HIGH and BEST (r.VolumetricFog belongs to the shadows).
	Fog->bEnableVolumetricFog = true;
	Fog->VolumetricFogScatteringDistribution = 0.55f;
	Fog->VolumetricFogAlbedo = FColor(238, 242, 250);
	Fog->VolumetricFogDistance = 9000.f;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);
	// Looked for here, so that the packaged game contains it.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sky(TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
	CloudMaterial = Sky.Object;

	// Keep auto exposure in a narrow band (EV100): otherwise standing in a building's shade
	// brightens the view until every sunlit wall is plain white.
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcess->Settings.AutoExposureMinBrightness = 0.46f;
	PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
	PostProcess->Settings.AutoExposureMaxBrightness = 2.2f;
	auto Set = [this](auto FPostProcessSettings::* Value, auto NewValue) { PostProcess->Settings.*Value = NewValue; };
	PostProcess->Settings.bOverride_BloomIntensity = true;
	Set(&FPostProcessSettings::BloomIntensity, 0.55f);
	PostProcess->Settings.bOverride_VignetteIntensity = true;
	Set(&FPostProcessSettings::VignetteIntensity, 0.32f);
	PostProcess->Settings.bOverride_ColorSaturation = true;
	Set(&FPostProcessSettings::ColorSaturation, FVector4(1.06f, 1.06f, 1.06f, 1.f));
	PostProcess->Settings.bOverride_ColorContrast = true;
	Set(&FPostProcessSettings::ColorContrast, FVector4(1.06f, 1.06f, 1.06f, 1.f));
	PostProcess->Settings.bOverride_ColorGainHighlights = true;
	Set(&FPostProcessSettings::ColorGainHighlights, FVector4(1.04f, 1.f, 0.95f, 1.f));
	PostProcess->Settings.bOverride_ColorGainShadows = true;
	Set(&FPostProcessSettings::ColorGainShadows, FVector4(0.97f, 1.f, 1.05f, 1.f));
	// Streets between towers live from bounced light.
	PostProcess->Settings.bOverride_LumenDiffuseColorBoost = true;
	Set(&FPostProcessSettings::LumenDiffuseColorBoost, 1.6f);
	PostProcess->Settings.bOverride_LumenSkylightLeaking = true;
	Set(&FPostProcessSettings::LumenSkylightLeaking, 0.3f);
	// Lifts the shade between the maze walls without washing out the sunlit street.
	PostProcess->Settings.bOverride_LocalExposureShadowContrastScale = true;
	Set(&FPostProcessSettings::LocalExposureShadowContrastScale, 0.78f);
	PostProcess->Settings.bOverride_MotionBlurAmount = true;
	Set(&FPostProcessSettings::MotionBlurAmount, 0.2f);
	// Smoothing the edges over several frames takes a little of the fine lines away; this brings them back.
	PostProcess->Settings.bOverride_Sharpen = true;
	Set(&FPostProcessSettings::Sharpen, 0.7f);
	PostProcess->Settings.bOverride_LensFlareIntensity = true;
	Set(&FPostProcessSettings::LensFlareIntensity, 0.12f);
}

void ATTEnvironment::BeginPlay()
{
	Super::BeginPlay();
	Sun->SetAtmosphereSunLight(true);

	if (CloudMaterial)
	{
		Clouds->SetMaterial(CloudMaterial);
	}
}

void ATTEnvironment::SetNight(bool bOn)
{
	if (bNight == bOn)
	{
		return;
	}
	bNight = bOn;
	FLook Dusk;
	Dusk.Sun = FRotator(-9.f, 38.f, 0.f);
	Dusk.Power = 1.1f;
	Dusk.Color = FLinearColor(0.75f, 0.62f, 0.42f);
	Dusk.Sky = 1.5f;
	Dusk.Fog = 0.05f;
	Dusk.Falloff = 0.06f;
	Dusk.Mist = FLinearColor(0.035f, 0.045f, 0.035f);
	Dusk.Glare = FLinearColor(0.12f, 0.08f, 0.03f);
	Dusk.Glow = 0.0035f;
	Show(bOn ? Dusk : Day);
	if (Weather)
	{
		Weather->SetVisibility(!bOn); // nothing moves in a city that sleeps
	}
	SwitchLamps();
	SetTorch(LastGlow, bLastCalm); // the colours belong to the mode as well
}

void ATTEnvironment::Show(const FLook& Look)
{
	Sun->SetRelativeRotation(Look.Sun);
	Sun->SetIntensity(Look.Power);
	Sun->SetLightColor(Look.Color);
	SkyLight->SetIntensity(Look.Sky);
	Atmosphere->SetSkyLuminanceFactor(Look.SkyColor);
	Fog->SetFogDensity(Look.Fog);
	Fog->SetFogHeightFalloff(Look.Falloff);
	Fog->SetFogInscatteringColor(Look.Mist);
	Fog->SetDirectionalInscatteringColor(Look.Glare);
	Fog->SetVolumetricFogEmissive(Look.Mist * Look.Glow);
	if (SpaceLook)
	{
		const FVector To = -Look.Sun.Vector();
		SpaceLook->SetVectorParameterValue(TEXT("SunDir"), FLinearColor(static_cast<float>(To.X), static_cast<float>(To.Y), static_cast<float>(To.Z)));
		SpaceLook->SetScalarParameterValue(TEXT("Night"), bNight ? 1.f : 0.f);
	}
}

// ---- the other maps ----------------------------------------------------------------------------

namespace
{
	/** The shore of every map, and a second colour for the leaves of some; the same as in site/play/render.mjs. */
	const FLinearColor Sands[TTMap::Count] = {{0.46f, 0.37f, 0.25f}, {0.70f, 0.73f, 0.78f}, {0.10f, 0.095f, 0.10f}, {0.60f, 0.50f, 0.34f}, {0.42f, 0.29f, 0.16f}, {0.42f, 0.35f, 0.25f},
		{0.46f, 0.38f, 0.28f}, {0.40f, 0.32f, 0.20f}, {0.20f, 0.185f, 0.16f}, {0.12f, 0.085f, 0.045f}, {0.05f, 0.046f, 0.045f}, {0.185f, 0.185f, 0.19f}, {0.36f, 0.165f, 0.085f}};
	constexpr int32 NightLamps = 20;
	constexpr float Mean(const FLinearColor& C) { return (C.R + C.G + C.B) / 3.f; }
}

void ATTEnvironment::SetMap(const ATTCityGenerator* InCity)
{
	City = InCity;
	const int32 Map = TTMap::Chosen();
	if (Map == 0)
	{
		return; // everything has its values already
	}
	const TTMap::Look &V = TTMap::View(), &First = TTMap::At(0).View;
	const bool bSpace = TTMap::InSpace(Map);

	// The ground, the leaves and what lies on them.
	if (UMaterialParameterCollection* Look = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/TT/Materials/MPC_Map.MPC_Map")))
	{
		auto Number = [&](const TCHAR* Name, double Value) { UKismetMaterialLibrary::SetScalarParameterValue(this, Look, Name, static_cast<float>(Value)); };
		auto Color = [&](const TCHAR* Name, const FLinearColor& Value) { UKismetMaterialLibrary::SetVectorParameterValue(this, Look, Name, Value); };
		const FLinearColor Leaf = bSpace ? FLinearColor(0.085f, 0.17f, 0.05f) : TT::ToColor(V.Leaf), Sand = Sands[Map]; // the plants under glass are green everywhere
		Number(TEXT("Snow"), V.Snow);
		Number(TEXT("Wet"), V.Beyond == TTMap::Outside::Desert || bSpace ? -0.25 : V.Wet);
		Number(TEXT("Space"), V.Beyond == TTMap::Outside::Moon ? 1.0 : bSpace ? 2.0 : 0.0);
		Number(TEXT("Dark"), V.bNight ? 1.0 : 0.0);
		Color(TEXT("GroundA"), TT::ToColor(V.Ground));
		Color(TEXT("GroundB"), TT::ToColor(V.Ground2));
		Color(TEXT("GroundC"), TT::ToColor(V.Dry));
		Color(TEXT("SandA"), Sand);
		Color(TEXT("SandB"), Sand * 0.8f);
		Color(TEXT("Leaf"), Leaf);
		Color(TEXT("Leaf2"), Map == 6 ? FLinearColor(0.74f, 0.47f, 0.54f) : Map == 7 ? FLinearColor(0.50f, 0.30f, 0.035f) : Leaf * FLinearColor(1.18f, 1.1f, 0.9f));
		// Hedges stay green where the trees have flowers or red leaves; without rain they are dry.
		Color(TEXT("Bush"), V.Beyond == TTMap::Outside::Moon ? FLinearColor(0.50f, 0.50f, 0.515f) : V.Beyond == TTMap::Outside::Mars ? FLinearColor(0.86f, 0.41f, 0.23f) // there the stones have this colour
			: V.Beyond == TTMap::Outside::Desert ? FLinearColor(0.16f, 0.15f, 0.065f) : V.Beyond == TTMap::Outside::Volcano ? FLinearColor(0.07f, 0.062f, 0.052f)
			: Map == 6 || Map == 7 ? FLinearColor(0.07f, 0.115f, 0.035f) : Leaf);
		const bool bIsland = V.Beyond == TTMap::Outside::Sea || V.Beyond == TTMap::Outside::Bay;
		Color(TEXT("Coast"), bIsland ? FLinearColor(static_cast<float>(TTCity::ShoreX), static_cast<float>(TTCity::NorthEdge + TTCity::Coast), static_cast<float>(-TTCity::WorldEdge - TTCity::Coast), static_cast<float>(TTCity::WorldEdge + TTCity::Coast))
			: FLinearColor(static_cast<float>(TTCity::ShoreX), 0.f, 0.f, 0.f));
	}

	// The sky of the engine follows from the sun; the factor brings its colours to those of the map.
	auto By = [](const TTMap::Rgb& A, const TTMap::Rgb& B) { return FLinearColor(static_cast<float>(A.R / B.R), static_cast<float>(A.G / B.G), static_cast<float>(A.B / B.B)); };
	const FLinearColor SunNow = By(V.Sun, First.Sun) * static_cast<float>(V.SunPower), Horizon = By(V.Horizon, First.Horizon), Zenith = By(V.Zenith, First.Zenith);
	const FLinearColor Wanted = (Horizon + Zenith) * 0.5f;
	Day.Sun = FRotator(static_cast<float>(-V.SunHeight), static_cast<float>(V.SunTurn), 0.f);
	Day.Power = 9.f * static_cast<float>(V.SunPower);
	Day.Color = FLinearColor(FColor(255, 226, 190)) * By(V.Sun, First.Sun);
	// The air of the engine makes a low sun redder, and the colours of the maps are meant without that.
	const double Longer = 1.0 / FMath::Sin(FMath::DegreesToRadians(V.SunHeight)) - 1.0 / FMath::Sin(FMath::DegreesToRadians(First.SunHeight));
	const FLinearColor Clear(static_cast<float>(FMath::Exp(0.05 * Longer)), static_cast<float>(FMath::Exp(0.11 * Longer)), static_cast<float>(FMath::Exp(0.24 * Longer)));
	Day.Color *= Clear;
	const float Most = FMath::Max3(Day.Color.R, Day.Color.G, Day.Color.B);
	Day.Color *= 1.f / Most;
	Day.Power *= Most;
	for (int32 K = 0; K < 3; ++K)
	{
		Day.SkyColor.Component(K) = Wanted.Component(K) / FMath::Max(0.02f, SunNow.Component(K) * Clear.Component(K));
	}
	const float Even = Mean(Day.SkyColor); // the haze colours the lower sky already; half of the difference keeps a blue sky blue
	for (int32 K = 0; K < 3; ++K)
	{
		Day.SkyColor.Component(K) = FMath::Clamp(FMath::Lerp(Even, Day.SkyColor.Component(K), 0.5f), 0.25f, 4.f);
	}
	Day.Sky = 2.3f * static_cast<float>(V.SkyPower) * FMath::Clamp(Mean(Horizon * 0.86f + Zenith * 0.35f) / 1.21f / FMath::Max(0.05f, Mean(Wanted)), 0.6f, 1.6f);
	Day.Fog = 0.011f * (1.f + (static_cast<float>(V.Haze) - 1.f) * 0.7f);
	// Shade has the colour of the sky, light that of the sun: every map gets its own mood.
	auto Tint = [](const FLinearColor& Color, float Share)
	{
		const float Even = FMath::Max(0.001f, Mean(Color));
		return FVector4(1.f + (FMath::Clamp(Color.R / Even, 0.5f, 1.6f) - 1.f) * Share, 1.f + (FMath::Clamp(Color.G / Even, 0.5f, 1.6f) - 1.f) * Share, 1.f + (FMath::Clamp(Color.B / Even, 0.5f, 1.6f) - 1.f) * Share, 1.f);
	};
	Cool = Tint(Horizon * 0.86f + Zenith * 0.5f, 0.20f);
	Warm = Tint(Day.Color, 0.14f);
	SetTorch(LastGlow, bLastCalm);
	Day.Mist *= Horizon;
	Day.Glare *= SunNow;
	if (bSpace)
	{
		MakeSpaceSky();
	}
	Show(Day);

	if (V.Weather != TTMap::Air::Clear && V.Thick > 0.0)
	{
		Falling = UMaterialInstanceDynamic::Create(TTArt::Material(TEXT("M_Weather")), this);
		Falling->SetScalarParameterValue(TEXT("Kind"), static_cast<float>(V.Weather));
		Falling->SetScalarParameterValue(TEXT("Thick"), static_cast<float>(V.Thick));
		Falling->SetVectorParameterValue(TEXT("Light"), FLinearColor::White * (V.bNight ? 0.35f : 0.25f + 0.4f * static_cast<float>(V.SunPower)));
		Weather = NewObject<UStaticMeshComponent>(this, TEXT("Weather"));
		Weather->SetMobility(EComponentMobility::Movable);
		Weather->SetStaticMesh(TTArt::Mesh(TEXT("SM_Weather")));
		Weather->SetMaterial(0, Falling);
		Weather->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Weather->SetCastShadow(false);
		Weather->bAffectDistanceFieldLighting = false;
		Weather->BoundsScale = 40.f; // the material moves the quads to the camera
		Weather->SetupAttachment(GetRootComponent());
		Weather->RegisterComponent();
	}
	SwitchLamps();
	SetActorTickEnabled(Weather || LampLights.Num() > 0);
}

void ATTEnvironment::MakeSpaceSky()
{
	const TTMap::Look& V = TTMap::View();
	const bool bMoon = V.Beyond == TTMap::Outside::Moon;
	// No blue sky and no clouds, and on the Moon nothing at all between the eye and the hills.
	Atmosphere->SetVisibility(false);
	Clouds->SetVisibility(false);
	Fog->SetVisibility(!bMoon);
	Sun->SetAtmosphereSunLight(false);
	Sun->SetLightSourceAngle(bMoon ? 0.53f : 0.35f);
	const FLinearColor Light = TT::ToColor(V.Sun);
	Day.Color = Light * (1.f / FMath::Max3(Light.R, Light.G, Light.B));
	Day.Power = 9.f * static_cast<float>(V.SunPower) * 0.78f; // so much of it the air of the Earth lets through at this height
	Day.Sky = 2.3f;

	SpaceLook = UMaterialInstanceDynamic::Create(TTArt::Material(TEXT("M_SpaceSky")), this);
	SpaceLook->SetVectorParameterValue(TEXT("Horizon"), TT::ToColor(V.Horizon));
	SpaceLook->SetVectorParameterValue(TEXT("Zenith"), TT::ToColor(V.Zenith));
	SpaceSky = NewObject<UStaticMeshComponent>(this, TEXT("SpaceSky"));
	SpaceSky->SetMobility(EComponentMobility::Movable);
	SpaceSky->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TT::SpherePath()));
	SpaceSky->SetMaterial(0, SpaceLook);
	SpaceSky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpaceSky->SetCastShadow(false);
	SpaceSky->bAffectDistanceFieldLighting = false;
	SpaceSky->bAffectDynamicIndirectLighting = false;
	SpaceSky->bVisibleInRayTracing = false;
	SpaceSky->SetRelativeScale3D(FVector(9000.f)); // 4.5 km, far behind the last hill
	SpaceSky->SetupAttachment(GetRootComponent());
	SpaceSky->RegisterComponent();
}

void ATTEnvironment::SwitchLamps()
{
	const bool bMap = TTMap::View().bNight, bOn = bMap || bNight;
	if (bOn && LampLights.Num() == 0 && City.IsValid())
	{
		City->GetLamps(Lamps);
		for (int32 K = 0; K < FMath::Min(NightLamps, Lamps.Num()); ++K)
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetupAttachment(GetRootComponent());
			Light->SetCastShadows(false);
			Light->SetAttenuationRadius(1700.f);
			Light->SetSourceRadius(20.f);
			Light->SetLightColor(FLinearColor(1.f, 0.72f, 0.42f));
			Light->SetVolumetricScatteringIntensity(2.f);
			Light->SetVisibility(false);
			Light->RegisterComponent();
			LampLights.Add(Light);
		}
	}
	for (UPointLightComponent* Light : LampLights)
	{
		Light->SetIntensity(bNight ? 45000.f : 90000.f);
		if (!bOn)
		{
			Light->SetVisibility(false);
		}
	}
	LookAround = 0.f;
	SetActorTickEnabled(Weather || LampLights.Num() > 0);
}

void ATTEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	if (Weather)
	{
		Weather->SetWorldLocation(Eye);
	}
	if ((LookAround -= DeltaSeconds) > 0.f)
	{
		return;
	}
	LookAround = 0.4f;
	if (Weather)
	{
		KeepRoomsDry(Eye);
	}
	if (LampLights.Num() > 0 && (bNight || TTMap::View().bNight))
	{
		LightLamps(Eye);
	}
}

void ATTEnvironment::KeepRoomsDry(const FVector& Eye)
{
	struct FNear { double Away; const TTHouse::House* House; };
	TArray<FNear> Near;
	if (City.IsValid())
	{
		for (const TTHouse::House& H : City->GetHouses())
		{
			const double Away = FMath::Max(FMath::Abs(H.At.X - Eye.X) - H.SizeX * 0.5, FMath::Abs(H.At.Y - Eye.Y) - H.SizeY * 0.5);
			if (Away < 1500.0)
			{
				Near.Add({Away, &H});
			}
		}
	}
	Near.Sort([](const FNear& A, const FNear& B) { return A.Away < B.Away; });
	static const FName Rooms[] = {TEXT("Room0"), TEXT("Room1"), TEXT("Room2"), TEXT("Room3"), TEXT("Room4")}, Spans[] = {TEXT("Span0"), TEXT("Span1"), TEXT("Span2"), TEXT("Span3"), TEXT("Span4")};
	int32 Used = 0;
	auto Keep = [&](const TTHouse::House& Part, double From, double To)
	{
		if (Used < 5)
		{
			Falling->SetVectorParameterValue(Rooms[Used], FLinearColor(static_cast<float>(Part.At.X), static_cast<float>(Part.At.Y), static_cast<float>(Part.SizeX * 0.5 - TTHouse::Wall), static_cast<float>(Part.SizeY * 0.5 - TTHouse::Wall)));
			Falling->SetVectorParameterValue(Spans[Used++], FLinearColor(static_cast<float>(From), static_cast<float>(To), 0.f));
		}
	};
	for (const FNear& N : Near)
	{
		const TTHouse::House& H = *N.House;
		const int32 Low = TTHouse::LowFloors(H.Floors);
		const double Step = TTLogic::SidewalkHeight + Low * TTHouse::Storey;
		Keep(TTHouse::PartOf(H, 0), -100.0, Step - 20.0);
		if (Low < H.Floors && N.Away < 0.0)
		{
			Keep(TTHouse::PartOf(H, Low), Step - 20.0, TTLogic::SidewalkHeight + H.Floors * TTHouse::Storey - 20.0); // a tower is narrower from the step on
		}
	}
	for (; Used < 5; ++Used)
	{
		Falling->SetVectorParameterValue(Rooms[Used], FLinearColor(0.f, 0.f, 0.f, 0.f));
	}
}

void ATTEnvironment::LightLamps(const FVector& Eye)
{
	Lamps.Sort([&Eye](const FVector& A, const FVector& B) { return FVector::DistSquared(A, Eye) < FVector::DistSquared(B, Eye); });
	// A light that is still needed stays where it is, so that nothing flickers.
	TArray<FVector> Open(Lamps.GetData(), FMath::Min(LampLights.Num(), Lamps.Num()));
	TArray<UPointLightComponent*> Free;
	for (UPointLightComponent* Light : LampLights)
	{
		const int32 At = Light->IsVisible() ? Open.IndexOfByPredicate([Light](const FVector& P) { return FVector::DistSquared(P, Light->GetComponentLocation()) < 1.0; }) : INDEX_NONE;
		if (At != INDEX_NONE)
		{
			Open.RemoveAtSwap(At);
		}
		else
		{
			Free.Add(Light);
		}
	}
	for (int32 K = 0; K < Free.Num(); ++K)
	{
		Free[K]->SetVisibility(K < Open.Num());
		if (K < Open.Num())
		{
			Free[K]->SetWorldLocation(Open[K]);
		}
	}
}

void ATTEnvironment::SetTorch(float Glow, bool bCalm)
{
	LastGlow = Glow;
	bLastCalm = bCalm;
	FPostProcessSettings& S = PostProcess->Settings;
	const float Colour = FMath::Lerp(bNight ? 0.72f : 1.09f, 0.74f, Glow);
	S.ColorSaturation = FVector4(Colour, Colour, Colour, 1.f);
	const float Contrast = FMath::Lerp(1.09f, 1.16f, Glow);
	S.ColorContrast = FVector4(Contrast, Contrast, Contrast, 1.f);
	S.VignetteIntensity = FMath::Lerp(0.32f, bCalm ? 0.5f : 0.72f, Glow);
	S.ColorGainHighlights = FMath::Lerp(bNight ? FVector4(1.04f, 1.f, 0.95f, 1.f) : Warm, FVector4(1.08f, 0.97f, 0.78f, 1.f), Glow);
	S.ColorGainShadows = bNight ? FVector4(0.97f, 1.f, 1.05f, 1.f) : Cool;
	S.bOverride_ColorGain = true;
	S.ColorGain = FMath::Lerp(FVector4(1.f, 1.f, 1.f, 1.f), FVector4(1.04f, 0.92f, 0.72f, 1.f), Glow);
	S.bOverride_SceneFringeIntensity = true;
	S.SceneFringeIntensity = bCalm ? 0.f : 2.2f * Glow;
}

void ATTEnvironment::RemoveOtherEnvironmentActors(UWorld* World, const AActor* Keep)
{
	if (!World)
	{
		return;
	}
	TArray<AActor*> ToRemove;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (A == Keep)
		{
			continue;
		}
		if (A->IsA<ADirectionalLight>() || A->IsA<ASkyLight>() || A->IsA<AExponentialHeightFog>())
		{
			ToRemove.Add(A);
			continue;
		}
		if (A->FindComponentByClass<USkyAtmosphereComponent>() != nullptr && !A->IsA<ATTEnvironment>())
		{
			ToRemove.Add(A);
		}
	}
	for (AActor* A : ToRemove)
	{
		A->Destroy();
	}
}
