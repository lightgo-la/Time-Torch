#include "TTEnvironment.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ATTEnvironment::ATTEnvironment()
{
	PrimaryActorTick.bCanEverTick = false;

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
	Fog->DirectionalInscatteringExponent = 7.f;
	Fog->DirectionalInscatteringLuminance = FLinearColor(0.5f, 0.3f, 0.14f);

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
	Sun->SetRelativeRotation(bOn ? FRotator(-9.f, 38.f, 0.f) : FRotator(-27.f, 38.f, 0.f));
	Sun->SetIntensity(bOn ? 1.1f : 9.f);
	Sun->SetLightColor(bOn ? FLinearColor(0.75f, 0.62f, 0.42f) : FLinearColor(FColor(255, 226, 190)));
	SkyLight->SetIntensity(bOn ? 1.5f : 2.3f);
	Fog->SetFogDensity(bOn ? 0.05f : 0.011f);
	Fog->SetFogHeightFalloff(bOn ? 0.06f : 0.11f);
	Fog->SetFogInscatteringColor(bOn ? FLinearColor(0.035f, 0.045f, 0.035f) : FLinearColor(0.09f, 0.11f, 0.15f));
	Fog->SetDirectionalInscatteringColor(bOn ? FLinearColor(0.12f, 0.08f, 0.03f) : FLinearColor(0.5f, 0.3f, 0.14f));
	SetTorch(LastGlow, bLastCalm); // the colours belong to the mode as well
}

void ATTEnvironment::SetTorch(float Glow, bool bCalm)
{
	LastGlow = Glow;
	bLastCalm = bCalm;
	FPostProcessSettings& S = PostProcess->Settings;
	const float Colour = FMath::Lerp(bNight ? 0.72f : 1.06f, 0.74f, Glow);
	S.ColorSaturation = FVector4(Colour, Colour, Colour, 1.f);
	const float Contrast = FMath::Lerp(1.06f, 1.16f, Glow);
	S.ColorContrast = FVector4(Contrast, Contrast, Contrast, 1.f);
	S.VignetteIntensity = FMath::Lerp(0.32f, bCalm ? 0.5f : 0.72f, Glow);
	S.ColorGainHighlights = FMath::Lerp(FVector4(1.04f, 1.f, 0.95f, 1.f), FVector4(1.08f, 0.97f, 0.78f, 1.f), Glow);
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
