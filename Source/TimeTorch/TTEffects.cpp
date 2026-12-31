#include "TTEffects.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TTArt.h"
#include "TTBreach.h"
#include "TTBlastLogic.h"
#include "TTCallLogic.h"
#include "TTCityGenerator.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
#include "TTStepLogic.h"
#include "TTStoryDirector.h"
#include "TTVehicle.h"

ATTEffects::ATTEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(GetRootComponent());
	Flash->SetLightColor(FLinearColor(1.f, 0.62f, 0.25f));
	Flash->SetAttenuationRadius(650.f);
	Flash->SetIntensity(0.f);
	Flash->SetCastShadows(false);
	Flash->SetVisibility(false);

	Burst = CreateDefaultSubobject<UPointLightComponent>(TEXT("Burst"));
	Burst->SetupAttachment(GetRootComponent());
	Burst->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	Burst->SetAttenuationRadius(1800.f);
	Burst->SetIntensity(0.f);
	Burst->SetCastShadows(false);
	Burst->SetVisibility(false);
}

ATTEffects* ATTEffects::Get(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	return GM ? GM->Effects.Get() : nullptr;
}

void ATTEffects::BeginPlay()
{
	Super::BeginPlay();
	auto MakePool = [this](const TCHAR* Name, UMaterialInterface* Material, int32 Capacity, const TCHAR* Shape, int32 Numbers)
	{
		UInstancedStaticMeshComponent* Layer = TTArt::Layer(this, Name, LoadObject<UStaticMesh>(nullptr, Shape), Material, false);
		Layer->SetCastShadow(false);
		Layer->SetAffectDynamicIndirectLighting(false);
		Layer->SetAffectDistanceFieldLighting(false);
		Layer->SetNumCustomDataFloats(Numbers);
		TArray<FTransform> Hidden;
		Hidden.Init(FTransform(FQuat::Identity, FVector(0.f, 0.f, -5000.f), FVector(0.0001f)), Capacity);
		Layer->AddInstances(Hidden, false, true);
		return Layer;
	};
	SparkLayer = MakePool(TEXT("Sparks"), TTArt::Material(TEXT("M_Spark")), MaxSparks, TT::SpherePath(), 1);
	SmokeLayer = MakePool(TEXT("Smoke"), TTArt::Material(TEXT("M_Smoke")), MaxPuffs, TT::SpherePath(), 2);
	PieceLayer = MakePool(TEXT("Pieces"), TTArt::Make(this, TEXT("M_Solid"), FLinearColor(0.55f, 0.68f, 0.70f), {0.08f, 0.f, 0.05f}), MaxPieces, TT::CubePath(), 1);
	DotLayer = MakePool(TEXT("Dots"), TTArt::Material(TEXT("M_Spark")), MaxDots, TT::SpherePath(), 1);
	for (int32 K = 0; K < MaxDots; ++K)
	{
		DotLayer->SetCustomDataValue(K, 0, 0.5f, false);
	}
	StoneLayer = MakePool(TEXT("Stones"), TTArt::Material(TEXT("M_Ruin")), MaxStones, TT::CubePath(), 4);
	PieceLayer->SetVisibility(false);
	DotLayer->SetVisibility(false);
	StoneLayer->SetVisibility(false);

	Attenuation = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& S = Attenuation->Attenuation;
	S.bAttenuate = true;
	S.bSpatialize = true;
	S.AttenuationShape = EAttenuationShape::Sphere;
	S.AttenuationShapeExtents = FVector(350.f);
	S.FalloffDistance = 5200.f;
	S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	FarAttenuation = NewObject<USoundAttenuation>(this);
	FarAttenuation->Attenuation = S;
	FarAttenuation->Attenuation.FalloffDistance = 17000.f;
}

void ATTEffects::AddSpark(const FVector& Where, const FVector& Velocity, float Life, float Size, float Length, float Gravity)
{
	if (Sparks.Num() >= MaxSparks)
	{
		Sparks.RemoveAtSwap(0);
	}
	FParticle& P = Sparks.AddDefaulted_GetRef();
	P.Location = Where;
	P.Velocity = Velocity;
	P.Life = Life;
	P.Size = Size;
	P.Length = Length;
	P.Gravity = Gravity;
}

void ATTEffects::Smoke(const FVector& Where, const FVector& Velocity, float Size, float Life, float Alpha)
{
	if (Puffs.Num() >= MaxPuffs)
	{
		Puffs.RemoveAtSwap(0);
	}
	FParticle& P = Puffs.AddDefaulted_GetRef();
	P.Location = Where;
	P.Velocity = Velocity;
	P.Life = Life;
	P.Size = Size;
	P.Alpha = Alpha;
	P.Growth = Size * 1.6f;
}

void ATTEffects::Tracer(const FVector& From, const FVector& To, const FLinearColor& Color)
{
	const FVector Delta = To - From;
	const float Distance = static_cast<float>(Delta.Size());
	if (Distance < 40.f)
	{
		return;
	}
	Whizz(From, To);
	// A streak that flies along the shot instead of a solid beam.
	const float Length = FMath::Min(420.f, Distance * 0.6f);
	const float Speed = 24000.f;
	AddSpark(From + Delta / Distance * Length * 0.5f, Delta / Distance * Speed, FMath::Max(0.02f, (Distance - Length) / Speed), 1.5f, Length, 0.f);
}

void ATTEffects::Whizz(const FVector& From, const FVector& To)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const double Time = GetWorld()->GetRealTimeSeconds();
	if (!Player || Player->IsDead() || Player->IsInVehicle() || Time < NextWhizz)
	{
		return;
	}
	const FVector Head = Player->GetActorLocation() + FVector(0.0, 0.0, 65.0);
	const FVector Near = FMath::ClosestPointOnSegment(Head, From, To);
	// Not the own shots, which begin here, and not those that have met the player.
	if (FVector::Dist(Near, Head) < 170.0 && FVector::Dist(Near, From) > 350.0 && FVector::Dist(Near, To) > 120.0)
	{
		NextWhizz = Time + 0.14;
		Play(TEXT("S_Whizz"), Near, 0.8f);
	}
}

void ATTEffects::Glance(const FVector& Where)
{
	const double Time = GetWorld()->GetRealTimeSeconds();
	if (Time >= NextGlance && FMath::FRand() < TTCalls::GlanceShare)
	{
		NextGlance = Time + 0.25;
		Play(TEXT("S_Ricochet"), Where, 0.4f);
	}
}

bool ATTEffects::IsCalm() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const UTTProfile* P = GM && GM->Story ? GM->Story->GetProfile() : nullptr;
	return P && P->bCalmEffects;
}

void ATTEffects::MuzzleFlash(const FVector& Where, const FVector& Direction)
{
	if (!IsCalm())
	{
		Flash->SetWorldLocation(Where + Direction * 25.f);
		Flash->SetVisibility(true);
		FlashTime = 0.06f;
		// A tongue of fire and shorter ones around it, another star for every shot.
		const float Reach = FMath::FRandRange(26.f, 40.f);
		AddSpark(Where + Direction * Reach * 0.4f, Direction * 60.f, 0.05f, 3.6f, Reach, 0.f);
		AddSpark(Where + Direction * 5.f, Direction * 60.f, 0.05f, 4.2f, 13.f, 0.f);
		for (int32 K = 0; K < 5; ++K)
		{
			const FVector Side = FMath::VRandCone(Direction, 1.15f, 1.15f);
			const float Length = FMath::FRandRange(9.f, 20.f);
			AddSpark(Where + Side * Length * 0.45f, Side * 60.f, 0.045f, 1.6f, Length, 0.f);
		}
	}
	for (int32 K = 0; K < 4; ++K)
	{
		AddSpark(Where, FMath::VRandCone(Direction, 0.35f) * FMath::FRandRange(600.f, 1500.f), FMath::FRandRange(0.06f, 0.14f), 0.4f, 11.f, 300.f);
	}
	Smoke(Where + Direction * 15.f, Direction * 90.f + FVector(0.f, 0.f, 25.f), 9.f, 0.5f, 0.16f);
}

void ATTEffects::Impact(const FVector& Where, const FVector& Normal, bool bPerson, const TCHAR* Sound)
{
	// The pellets of one shot are heard as one hit.
	if (const double Time = GetWorld()->GetRealTimeSeconds(); Sound && Time >= NextHit)
	{
		NextHit = Time + 0.05;
		Play(Sound, Where, 0.45f);
	}
	const FVector Out = Normal.IsNearlyZero() ? FVector::UpVector : Normal;
	const int32 Count = bPerson ? 14 : 10;
	for (int32 K = 0; K < Count; ++K)
	{
		AddSpark(Where + Out * 2.f, FMath::VRandCone(Out, 1.1f) * FMath::FRandRange(160.f, 760.f), FMath::FRandRange(0.12f, 0.42f), FMath::FRandRange(0.3f, 0.55f), FMath::FRandRange(6.f, 16.f), 900.f);
	}
	if (!bPerson)
	{
		Smoke(Where + Out * 6.f, Out * 70.f + FVector(0.f, 0.f, 20.f), 11.f, 0.8f, 0.3f);
	}
}

void ATTEffects::Hit(const FHitResult& Met, bool bSilent)
{
	const AActor* What = Met.GetActor();
	const ATTBreach* Breach = ATTBreach::Get(this);
	const ETTMatter Matter = Breach ? Breach->MatterOf(Met) : ETTMatter::None;
	if (Matter != ETTMatter::None)
	{
		Chips(Met.ImpactPoint, Met.ImpactNormal, Matter, bSilent);
		return;
	}
	const TCHAR* Sound = HitSound(What);
	if (ATTHouses* Houses = FCString::Strcmp(Sound, TEXT("S_HitWall")) == 0 ? ATTHouses::Get(this) : nullptr; Houses && Houses->IsWood(Met.ImpactPoint))
	{
		Sound = TEXT("S_HitWood");
	}
	Impact(Met.ImpactPoint, Met.ImpactNormal, What && What->IsA<ATTHumanBase>(), bSilent ? nullptr : Sound);
	if (!bSilent && FCString::Strcmp(Sound, TEXT("S_HitBot")) == 0)
	{
		Glance(Met.ImpactPoint);
	}
}

bool ATTEffects::PlayOf(const TCHAR* Name, ETTMatter Matter, const FVector& Where, float Volume)
{
	const FString Own = FString(Name) + ATTBreach::SoundOf(Matter);
	const TCHAR* Found = Take(*Own) ? *Own : Take(Name) ? Name : nullptr;
	if (Found)
	{
		Play(Found, Where, Volume);
	}
	return Found != nullptr;
}

void ATTEffects::Chips(const FVector& Where, const FVector& Normal, ETTMatter Matter, bool bSilent)
{
	const FVector Out = Normal.IsNearlyZero() ? FVector::UpVector : Normal;
	if (const double Time = GetWorld()->GetRealTimeSeconds(); !bSilent && Time >= NextHit)
	{
		NextHit = Time + 0.05;
		if (!PlayOf(TEXT("S_Hit"), Matter, Where, 0.45f))
		{
			Play(TEXT("S_HitWall"), Where, 0.45f);
		}
		if (Matter == ETTMatter::Steel || Matter == ETTMatter::Obsidian || Matter == ETTMatter::Glass)
		{
			Glance(Where);
		}
	}
	const bool bLeaves = Matter == ETTMatter::Hedge;
	if (!bLeaves)
	{
		Impact(Where, Out, false);
	}
	const float Dust = ATTBreach::DustOf(Matter);
	for (int32 K = 0; K < (bLeaves ? 5 : 3); ++K)
	{
		AddStone(Where + Out * 3.f, FMath::VRandCone(Out, 0.9f) * FMath::FRandRange(90.f, 330.f), FMath::FRandRange(1.2f, 3.4f), Matter, -1.0e6f, FMath::FRandRange(0.6f, 1.1f));
	}
	if (Dust > 0.f)
	{
		Smoke(Where + Out * 8.f, Out * 80.f + FVector(0.f, 0.f, 15.f), 15.f, 0.7f, 0.3f);
		Puffs.Last().Tone = FMath::Clamp(1.f - Dust / 0.55f, 0.02f, 0.8f);
	}
}

void ATTEffects::AddStone(const FVector& At, const FVector& Speed, float Size, ETTMatter Matter, float Floor, float Life)
{
	if (Stones.Num() >= MaxStones)
	{
		Stones.RemoveAt(0); // the oldest one
	}
	FStone& S = Stones.AddDefaulted_GetRef();
	S.At = At;
	S.Speed = Speed;
	const bool bLeaf = Matter == ETTMatter::Hedge;
	S.Size = FVector(Size * FMath::FRandRange(0.8f, 1.6f), Size * (bLeaf ? 0.55f : 1.f), Size * (bLeaf ? 0.12f : FMath::FRandRange(0.5f, 1.f)));
	S.Color = ATTBreach::ColorOf(Matter) * FMath::FRandRange(0.75f, 1.2f);
	S.Color.A = ATTBreach::RoughOf(Matter);
	S.Turn = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f);
	S.Spin = FRotator(FMath::FRandRange(-420.f, 420.f), FMath::FRandRange(-420.f, 420.f), 0.f);
	S.Floor = Floor;
	S.Life = Life;
	S.bLight = bLeaf;
}

void ATTEffects::Crack(const FVector& Where, const FVector& Normal, ETTMatter Matter, bool bDeep)
{
	for (int32 K = 0; K < (bDeep ? 7 : 4); ++K)
	{
		AddStone(Where + Normal * 4.f, FMath::VRandCone(Normal, 1.f) * FMath::FRandRange(80.f, 260.f), FMath::FRandRange(2.f, 6.f), Matter, static_cast<float>(Where.Z) - 160.f, FMath::FRandRange(0.8f, 1.4f));
	}
	PlayOf(TEXT("S_Crack"), Matter, Where, bDeep ? 0.9f : 0.7f);
}

void ATTEffects::Crumble(const FBox& Space, const FVector& Normal, ETTMatter Matter, float Floor)
{
	const float Dust = ATTBreach::DustOf(Matter);
	const bool bLeaves = Matter == ETTMatter::Hedge;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTStone), false);
	for (int32 K = 0; K < (bLeaves ? 18 : 13); ++K)
	{
		const FVector At = FMath::RandPointInBox(Space);
		// Away from the blow, a few to where it came from.
		const FVector Speed = Normal * -FMath::FRandRange(-60.f, 260.f) + FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-40.f, 160.f));
		const FVector Below = At + FVector(Speed.X, Speed.Y, 0.0) * 0.5;
		FHitResult Ground;
		const bool bFound = GetWorld()->LineTraceSingleByObjectType(Ground, Below, Below - FVector(0.0, 0.0, 6000.0), TT::StaticObjects(), Params) && !Ground.bStartPenetrating;
		AddStone(At, Speed, FMath::FRandRange(5.f, 20.f) * (bLeaves ? 0.6f : 1.f), Matter, bFound ? static_cast<float>(Ground.ImpactPoint.Z) : Floor, FMath::FRandRange(5.f, 9.f));
	}
	for (int32 K = 0; Dust > 0.f && K < 6; ++K)
	{
		Smoke(FMath::RandPointInBox(Space), Normal * FMath::FRandRange(-80.f, 120.f) + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-10.f, 35.f)), FMath::FRandRange(35.f, 65.f), FMath::FRandRange(0.9f, 2.f), 0.42f);
		FParticle& P = Puffs.Last();
		P.Growth = 60.f;
		P.Tone = FMath::Clamp(1.f - Dust / 0.55f, 0.02f, 0.8f);
	}
	BurstAt = GetWorld()->GetRealTimeSeconds();
	BurstWhere = Space.GetCenter();
	// A blast opens many at once.
	if (const double Time = GetWorld()->GetRealTimeSeconds(); Time >= NextCrumble)
	{
		NextCrumble = Time + 0.07;
		if (!PlayOf(TEXT("S_Crumble"), Matter, Space.GetCenter(), 1.f))
		{
			Play(TEXT("S_HitWall"), Space.GetCenter(), 0.9f, 0.6f);
		}
	}
}

void ATTEffects::UpdateStones(float Dt)
{
	if (!StoneLayer || (Stones.IsEmpty() && !StoneLayer->IsVisible()))
	{
		return;
	}
	Stones.RemoveAll([Dt](FStone& S) { return (S.Life -= Dt) <= 0.f; });
	TArray<FTransform> Where;
	Where.Init(FTransform(FQuat::Identity, FVector(0.f, 0.f, -5000.f), FVector(0.0001f)), MaxStones);
	for (int32 K = 0; K < Stones.Num(); ++K)
	{
		FStone& S = Stones[K];
		if (!S.bLies)
		{
			S.Speed.Z -= (S.bLight ? 400.f : 980.f) * static_cast<float>(TTRule::Now().Gravity) * Dt;
			S.At += S.Speed * Dt;
			S.Turn += S.Spin * Dt;
			if (const float Low = S.Floor + static_cast<float>(S.Size.Z) * 0.5f; S.At.Z < Low)
			{
				S.At.Z = Low;
				S.bLies = FMath::Abs(S.Speed.Z) < 130.0;
				S.Speed *= FVector(0.45, 0.45, -0.28);
				S.Spin *= 0.4f;
				if (S.bLies)
				{
					S.Turn.Pitch = FMath::RoundToDouble(S.Turn.Pitch / 180.0) * 180.0;
				}
			}
		}
		Where[K] = FTransform(S.Turn, S.At, S.Size * FMath::Min(1.f, S.Life * 2.5f) / 100.0);
	}
	StoneLayer->SetVisibility(!Stones.IsEmpty());
	StoneLayer->BatchUpdateInstancesTransforms(0, Where, true, false, true);
	for (int32 K = 0; K < Stones.Num(); ++K)
	{
		const FLinearColor& C = Stones[K].Color;
		const float Data[4] = {C.R, C.G, C.B, C.A};
		StoneLayer->SetCustomData(K, MakeArrayView(Data), false);
	}
	StoneLayer->MarkRenderStateDirty();
}

void ATTEffects::Blast(const FVector& Where, float Radius)
{
	BurstAt = GetWorld()->GetRealTimeSeconds();
	BurstWhere = Where;
	const float R = Radius / 100.f;
	auto Puff = [this](const FVector& At, const FVector& Velocity, float Size, float Growth, float Life, float Alpha, float Tone, float Wait)
	{
		Smoke(At, Velocity, Size, Life, Alpha);
		FParticle& P = Puffs.Last();
		P.Growth = Growth;
		P.Tone = Tone;
		P.Wait = Wait;
	};
	// Fire first, then dark smoke out of it, and dust along the ground.
	for (int32 K = 0; K < 22; ++K)
	{
		const FVector Dir = FMath::VRandCone(FVector::UpVector, 1.7f);
		Puff(Where + Dir * FMath::FRandRange(10.f, 24.f * R), Dir * FMath::FRandRange(90.f, 420.f) + FVector(0.f, 0.f, 60.f), FMath::FRandRange(35.f, 70.f), FMath::FRandRange(130.f, 260.f), FMath::FRandRange(0.28f, 0.6f), 1.f, 2.f, FMath::FRandRange(0.f, 0.05f));
	}
	for (int32 K = 0; K < 20; ++K)
	{
		const FVector Dir = FMath::VRandCone(FVector::UpVector, 1.4f);
		Puff(Where + Dir * FMath::FRandRange(20.f, 30.f * R), Dir * FMath::FRandRange(40.f, 190.f) + FVector(0.f, 0.f, 95.f), FMath::FRandRange(50.f, 90.f), FMath::FRandRange(60.f, 120.f), FMath::FRandRange(1.6f, 3.2f), 0.62f, 1.f, FMath::FRandRange(0.08f, 0.3f));
	}
	for (int32 K = 0; K < 14; ++K)
	{
		const float Turn = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Dir(FMath::Cos(Turn), FMath::Sin(Turn), 0.1f);
		Puff(Where + Dir * 60.f, Dir * FMath::FRandRange(260.f, 620.f), FMath::FRandRange(35.f, 60.f), 110.f, FMath::FRandRange(0.7f, 1.3f), 0.34f, 0.f, 0.f);
	}
	for (int32 K = 0; K < 70; ++K)
	{
		AddSpark(Where, FMath::VRandCone(FVector::UpVector, 1.5f) * FMath::FRandRange(500.f, 2100.f), FMath::FRandRange(0.25f, 0.9f), FMath::FRandRange(0.6f, 1.6f), FMath::FRandRange(14.f, 46.f), 980.f * static_cast<float>(TTRule::Now().Gravity));
	}
	const bool bCalm = IsCalm();
	Burst->SetWorldLocation(Where + FVector(0.f, 0.f, 90.f));
	Burst->SetAttenuationRadius(Radius * 3.f);
	BurstTime = bCalm ? 0.f : 0.5f;
	Play(TEXT("S_Blast"), Where, 1.f, 1.f, true);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr; Player && !bCalm)
	{
		const float Far = static_cast<float>(FVector::Dist(Player->GetActorLocation(), Where));
		Player->Shake(FMath::Square(FMath::Clamp(1.f - Far / static_cast<float>(TTBlast::Shake), 0.f, 1.f)));
	}
}

void ATTEffects::Trail(const FVector& Where, const FVector& Direction)
{
	Smoke(Where, Direction * 60.f + FMath::VRand() * 25.f, 12.f, 0.9f, 0.3f);
	AddSpark(Where, Direction * 500.f, 0.05f, 4.5f, 46.f, 0.f);
}

void ATTEffects::Glass(const FVector& Where, const FVector& Out, float HalfWidth, float HalfHeight)
{
	const FVector Along(-Out.Y, Out.X, 0.0);
	for (int32 K = 0; K < 26; ++K)
	{
		if (Pieces.Num() >= MaxPieces)
		{
			Pieces.RemoveAtSwap(0);
		}
		FParticle& P = Pieces.AddDefaulted_GetRef();
		P.Location = Where + Along * FMath::FRandRange(-0.6f, 0.6f) * HalfWidth + FVector(0.f, 0.f, FMath::FRandRange(-0.6f, 0.6f) * HalfHeight);
		P.Velocity = Out * FMath::FRandRange(-190.f, 150.f) + Along * FMath::FRandRange(-90.f, 90.f) + FVector(0.f, 0.f, FMath::FRandRange(-60.f, 130.f));
		P.Life = FMath::FRandRange(0.7f, 1.2f);
		P.Size = FMath::FRandRange(1.6f, 5.5f);
		P.Gravity = 980.f * static_cast<float>(TTRule::Now().Gravity);
		P.Length = FMath::FRandRange(200.f, 700.f); // how fast it turns
	}
	if (const double Time = GetWorld()->GetRealTimeSeconds(); Time >= NextGlass)
	{
		NextGlass = Time + 0.08;
		Play(TEXT("S_Glass"), Where, 0.8f);
	}
}

void ATTEffects::Knock(const FVector& Where, float Loud)
{
	if (const double Time = GetWorld()->GetRealTimeSeconds(); Time >= NextKnock)
	{
		NextKnock = Time + 0.06;
		Play(TEXT("S_Knock"), Where, 0.25f + 0.6f * Loud);
	}
}

void ATTEffects::ShowWay(const TArray<FVector>& Points)
{
	if (!DotLayer || (Points.IsEmpty() && !DotLayer->IsVisible()))
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	TArray<FTransform> Dots;
	Dots.Init(FTransform(FQuat::Identity, FVector(0.f, 0.f, -5000.f), FVector(0.0001f)), MaxDots);
	for (int32 K = 0; K < FMath::Min(Points.Num(), MaxDots); ++K)
	{
		// The last one shows where it comes to lie.
		const double Size = (K + 1 == Points.Num() ? 2.6 : 1.0) * FMath::Max(3.5, FVector::Dist(Eye, Points[K]) * 0.0055);
		Dots[K] = FTransform(FQuat::Identity, Points[K], FVector(Size * 2.0 / 100.0));
	}
	DotLayer->SetVisibility(!Points.IsEmpty());
	DotLayer->BatchUpdateInstancesTransforms(0, Dots, true, true, true);
}

void ATTEffects::TimeBurst(const FVector& Where, int32 Count)
{
	for (int32 K = 0; K < Count; ++K)
	{
		const FVector Offset(FMath::FRandRange(-32.f, 32.f), FMath::FRandRange(-32.f, 32.f), FMath::FRandRange(-75.f, 60.f));
		AddSpark(Where + Offset, FVector(-Offset.Y, Offset.X, 0.f) * 2.2f + FVector(0.f, 0.f, FMath::FRandRange(70.f, 320.f)), FMath::FRandRange(0.6f, 1.5f), FMath::FRandRange(0.35f, 0.8f), FMath::FRandRange(3.f, 7.f), -60.f);
	}
}

void ATTEffects::Update(TArray<FParticle>& Particles, UInstancedStaticMeshComponent* Layer, int32 Capacity, float Dt)
{
	if (!Layer || (Particles.IsEmpty() && !Layer->IsVisible()))
	{
		return;
	}
	for (int32 K = Particles.Num() - 1; K >= 0; --K)
	{
		FParticle& P = Particles[K];
		if (P.Wait > 0.f)
		{
			P.Wait -= Dt;
			continue;
		}
		P.Age += Dt;
		if (P.Age >= P.Life)
		{
			Particles.RemoveAtSwap(K);
			continue;
		}
		P.Velocity.Z -= P.Gravity * Dt;
		if (P.Tone > 0.f)
		{
			P.Velocity *= FMath::Exp(-3.f * Dt); // the air holds it back
		}
		P.Location += P.Velocity * Dt;
		P.Size += P.Growth * Dt * (P.Tone > 0.f ? 1.f - 0.7f * P.Age / P.Life : 1.f);
	}
	Layer->SetVisibility(!Particles.IsEmpty());
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	TArray<FTransform> Transforms;
	Transforms.SetNum(Capacity);
	TArray<float> Alpha, Tone;
	Alpha.SetNumZeroed(Capacity);
	Tone.SetNumZeroed(Capacity);
	for (int32 K = 0; K < Capacity; ++K)
	{
		if (!Particles.IsValidIndex(K) || Particles[K].Wait > 0.f)
		{
			Transforms[K] = FTransform(FQuat::Identity, FVector(0.f, 0.f, -5000.f), FVector(0.0001f));
			continue;
		}
		const FParticle& P = Particles[K];
		const float Left = 1.f - P.Age / P.Life;
		if (Layer == PieceLayer)
		{
			const float Turn = P.Age * P.Length;
			Transforms[K] = FTransform(FRotator(Turn, K * 47.f + Turn * 0.6f, Turn * 1.3f), P.Location, FVector(P.Size, P.Size * 0.7f, 0.35f) * FMath::Min(1.f, Left * 4.f) / 100.f);
			continue;
		}
		// Engine sphere: 100 cm across.
		// Far away a thin streak would be less than a dot of the screen.
		const float Width = FMath::Max(P.Size, FMath::Min(4.f, static_cast<float>(FVector::Dist(Eye, P.Location)) * 0.0011f)) * 2.f / 100.f;
		Transforms[K] = FTransform(P.Length > 0.f ? P.Velocity.Rotation() : FRotator::ZeroRotator, P.Location, P.Length > 0.f ? FVector(P.Length / 100.f, Width, Width) : FVector(Width));
		Alpha[K] = P.Alpha * (P.Length > 100.f ? 1.f : Left);
		// Fire turns into smoke while it burns out.
		Tone[K] = P.Tone > 1.f ? 1.f + Left : P.Tone;
	}
	Layer->BatchUpdateInstancesTransforms(0, Transforms, true, false, true);
	for (int32 K = 0; K < Capacity; ++K)
	{
		Layer->SetCustomDataValue(K, 0, Alpha[K], false);
		if (Layer == SmokeLayer)
		{
			Layer->SetCustomDataValue(K, 1, Tone[K], false);
		}
	}
	Layer->MarkRenderStateDirty();
}

void ATTEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Update(Sparks, SparkLayer, MaxSparks, DeltaSeconds);
	Update(Puffs, SmokeLayer, MaxPuffs, DeltaSeconds);
	Update(Pieces, PieceLayer, MaxPieces, DeltaSeconds);
	UpdateStones(DeltaSeconds);
	for (int32 K = Waiting.Num() - 1; K >= 0; --K)
	{
		if ((Waiting[K].Wait -= DeltaSeconds) <= 0.f)
		{
			const FLater L = Waiting[K];
			Waiting.RemoveAt(K);
			Play(*L.Name, L.Where, L.Volume);
		}
	}
	if (BurstTime > 0.f)
	{
		BurstTime -= DeltaSeconds;
		Burst->SetVisibility(BurstTime > 0.f);
		Burst->SetIntensity(FMath::Square(FMath::Max(0.f, BurstTime / 0.5f)) * 160000.f);
	}
	if (FlashTime > 0.f)
	{
		FlashTime -= DeltaSeconds;
		Flash->SetIntensity(FMath::Max(0.f, FlashTime / 0.06f) * 9000.f);
		if (FlashTime <= 0.f)
		{
			Flash->SetVisibility(false);
		}
	}
}

USoundBase* ATTEffects::Sound(const TCHAR* Name)
{
	const FString Package = FString::Printf(TEXT("/Game/TT/Audio/%s"), Name);
	const FString Path = FString::Printf(TEXT("%s.%s"), *Package, Name);
	if (USoundBase* Found = FindObject<USoundBase>(nullptr, *Path))
	{
		return Found;
	}
	return FPackageName::DoesPackageExist(Package) ? LoadObject<USoundBase>(nullptr, *Path) : nullptr;
}

USoundBase* ATTEffects::Kept(const TCHAR* Name)
{
	if (const TObjectPtr<USoundBase>* Known = KnownSounds.Find(Name))
	{
		return *Known;
	}
	return KnownSounds.Add(Name, Sound(Name));
}

USoundBase* ATTEffects::Take(const TCHAR* Name)
{
	FIntPoint* Known = Takes.Find(Name); // number of takes, the last one played
	if (!Known)
	{
		int32 Count = 1;
		while (Count < 9 && Kept(*FString::Printf(TEXT("%s%d"), Name, Count + 1)))
		{
			++Count;
		}
		Known = &Takes.Add(Name, FIntPoint(Count, 0));
	}
	if (Known->X > 1)
	{
		Known->Y = (Known->Y + FMath::RandRange(1, Known->X - 1)) % Known->X;
	}
	return Kept(Name) && Known->Y ? Kept(*FString::Printf(TEXT("%s%d"), Name, Known->Y + 1)) : Kept(Name);
}

void ATTEffects::Play(const TCHAR* Name, const FVector& Where, float Volume, float Pitch, bool bFar)
{
	if (USoundBase* S = Take(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, Where, Volume, Pitch * FMath::FRandRange(0.96f, 1.04f), 0.f, bFar ? FarAttenuation : Attenuation);
	}
}

void ATTEffects::Tread(const TCHAR* Step, const FVector& Foot, float Volume)
{
	if (const double Time = GetWorld()->GetRealTimeSeconds(); Time >= NextTread)
	{
		NextTread = Time + TTSteps::Gap;
		Play(Step, Foot, Volume);
	}
}

const char* ATTEffects::GroundAt(const FVector& Where, const FVector& Foot) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (const ATTBreach* Breach = ATTBreach::Get(this); Breach && Breach->IsOnRubble(Foot))
	{
		return TTSteps::Rubble;
	}
	if (GM && GM->Mission && GM->Mission->IsInMaze(Where))
	{
		return TTSteps::InMaze(GM->Mission->GetLevel() / TTStory::StepsPerTier);
	}
	if (const int32 House = GM && GM->Houses ? GM->Houses->At(Where) : INDEX_NONE; House != INDEX_NONE)
	{
		const TTHouse::House& H = GM->Houses->GetHouse(House);
		return GM->Houses->LevelAt(House, Where) >= H.Floors ? TTSteps::Outside(TTMap::Now(), false) : TTSteps::InHouse(TTHouse::KindOf(H));
	}
	return TTSteps::Outside(TTMap::Now(), ATTCityGenerator::IsOnGrass(TT::ToVec2(Where)));
}

void ATTEffects::PlayLater(const TCHAR* Name, const FVector& Where, float Wait, float Volume) { Waiting.Add({Name, Where, Wait, Volume}); }

void ATTEffects::Shell(const FVector& Ground, TTWeapons::Weapon Weapon)
{
	const double Time = GetWorld()->GetRealTimeSeconds();
	if (TTBlast::Is(Weapon) || Time < NextShell)
	{
		return;
	}
	NextShell = Time + 0.14;
	const bool bShotgun = Weapon == TTWeapons::Weapon::Shotgun;
	PlayLater(bShotgun ? TEXT("S_ShellShot") : TEXT("S_Shell"), Ground, bShotgun ? 0.75f : 0.45f, 0.3f);
}

const TCHAR* ATTEffects::ReloadOf(TTWeapons::Weapon Weapon)
{
	static const TCHAR* All[TTWeapons::PlayerWeaponCount] = {TEXT("S_Reload"), TEXT("S_ReloadSMG"), TEXT("S_ReloadShotgun"), TEXT("S_ReloadRifle"), TEXT("S_ReloadGrenade"), TEXT("S_ReloadBazooka"), TEXT("S_ReloadSniper")};
	return All[FMath::Clamp(static_cast<int32>(Weapon), 0, TTWeapons::PlayerWeaponCount - 1)];
}

bool ATTEffects::IsRadioBusy() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return !bOverRadio && GM && GM->Story && GM->Story->GetLine();
}

void ATTEffects::Forget()
{
	LastOfGroup.Reset();
	NextOfGroup.Reset();
	Takes.Reset();
	for (double& Next : NextCall)
	{
		Next = 0.0;
	}
}

bool ATTEffects::HasJustBurst(const FVector& Where) const
{
	return GetWorld()->GetRealTimeSeconds() - BurstAt < TTCalls::BoomFor && FVector::Dist2D(Where, BurstWhere) < TTCalls::BoomReach;
}

void ATTEffects::Call(const FString& Group, const FVector& Where, float Pitch) { SayOne(Group, &Where, Pitch); }

void ATTEffects::CallOwn(const TCHAR* Moment)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (FCString::Strcmp(Moment, TEXT("Down")) == 0)
	{
		NextCall[2] = 0.0; // nothing is more important
	}
	SayOne((Player && Player->IsMan() ? TEXT("HM_") : TEXT("H_")) + FString(Moment), nullptr, 1.f);
}

void ATTEffects::SayOne(const FString& Group, const FVector* Where, float Pitch)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Pawn || (Where && FVector::DistSquared(Pawn->GetActorLocation(), *Where) > FMath::Square(TTCalls::Ears)) || IsRadioBusy())
	{
		return;
	}
	// Machines with a pistol have the voice of the player.
	const bool bMan = GM->GetPlayerCharacter() && GM->GetPlayerCharacter()->IsMan();
	const FString Name = bMan && Group.StartsWith(TEXT("B_"), ESearchCase::CaseSensitive) ? TEXT("BM_") + Group.RightChop(2) : Group;
	const TTCalls::Group* G = TTCalls::Find(TCHAR_TO_UTF8(*Name));
	const double Time = GetWorld()->GetRealTimeSeconds();
	double& Free = NextCall[G ? TTCalls::ChannelOf(G->Name) : 0];
	double& Next = NextOfGroup.FindOrAdd(Name, 0.0);
	if (!G || Time < Free || Time < Next)
	{
		return;
	}
	int32& Last = LastOfGroup.FindOrAdd(Name, FMath::RandRange(0, G->Count - 1));
	Last = (Last + FMath::RandRange(1, FMath::Max(1, G->Count - 1))) % G->Count;
	if (USoundBase* S = Sound(*FString::Printf(TEXT("%s%d"), *Name, Last + 1)))
	{
		const float Rate = Pitch * FMath::Lerp(1.f, 0.7f, GM->Story ? GM->Story->GetTorchGlow() : 0.f) * FMath::FRandRange(0.97f, 1.03f);
		if (Where)
		{
			UGameplayStatics::PlaySoundAtLocation(this, S, *Where, 1.f, Rate, 0.f, Attenuation);
		}
		else
		{
			UGameplayStatics::PlaySound2D(this, S, 0.7f, Rate);
		}
		Free = Time + S->GetDuration() / Rate + 0.4;
		Next = Time + G->Gap;
	}
}

void ATTEffects::Hush(float Seconds)
{
	for (double& Next : NextCall)
	{
		Next = FMath::Max(Next, GetWorld()->GetRealTimeSeconds() + Seconds);
	}
}

const TCHAR* ATTEffects::HitSound(const AActor* What)
{
	const ATTHumanBase* Body = Cast<ATTHumanBase>(What);
	return Body && !Body->IsMachine() ? TEXT("S_HitCoat") : Body || (What && What->IsA<ATTVehicle>()) ? TEXT("S_HitBot") : TEXT("S_HitWall");
}

void ATTEffects::Honk(const FVector& Where, const TCHAR* Horn)
{
	const double Time = GetWorld()->GetTimeSeconds();
	if (Time >= NextHorn)
	{
		NextHorn = Time + 5.0;
		Play(Horn, Where, 0.8f);
	}
}

void ATTEffects::Play2D(const TCHAR* Name, float Volume, float Pitch)
{
	if (USoundBase* S = Take(Name))
	{
		UGameplayStatics::PlaySound2D(this, S, Volume, Pitch);
	}
}
