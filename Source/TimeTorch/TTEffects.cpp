#include "TTEffects.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TTArt.h"
#include "TTGameMode.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
#include "TTStoryDirector.h"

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
}

ATTEffects* ATTEffects::Get(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	return GM ? GM->Effects.Get() : nullptr;
}

void ATTEffects::BeginPlay()
{
	Super::BeginPlay();
	auto MakePool = [this](const TCHAR* Name, const TCHAR* Material, int32 Capacity)
	{
		UInstancedStaticMeshComponent* Layer = TTArt::Layer(this, Name, LoadObject<UStaticMesh>(nullptr, TT::SpherePath()), TTArt::Material(Material), false);
		Layer->SetCastShadow(false);
		Layer->SetAffectDynamicIndirectLighting(false);
		Layer->SetAffectDistanceFieldLighting(false);
		Layer->SetNumCustomDataFloats(1);
		TArray<FTransform> Hidden;
		Hidden.Init(FTransform(FQuat::Identity, FVector(0.f, 0.f, -5000.f), FVector(0.0001f)), Capacity);
		Layer->AddInstances(Hidden, false, true);
		return Layer;
	};
	SparkLayer = MakePool(TEXT("Sparks"), TEXT("M_Spark"), MaxSparks);
	SmokeLayer = MakePool(TEXT("Smoke"), TEXT("M_Smoke"), MaxPuffs);

	Attenuation = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& S = Attenuation->Attenuation;
	S.bAttenuate = true;
	S.bSpatialize = true;
	S.AttenuationShape = EAttenuationShape::Sphere;
	S.AttenuationShapeExtents = FVector(350.f);
	S.FalloffDistance = 5200.f;
	S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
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
	// A streak that flies along the shot instead of a solid beam.
	const float Length = FMath::Min(420.f, Distance * 0.6f);
	const float Speed = 24000.f;
	AddSpark(From + Delta / Distance * Length * 0.5f, Delta / Distance * Speed, FMath::Max(0.02f, (Distance - Length) / Speed), 2.2f, Length, 0.f);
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
		AddSpark(Where + Direction * 12.f, Direction * 200.f, 0.045f, 13.f, 34.f, 0.f);
	}
	for (int32 K = 0; K < 4; ++K)
	{
		AddSpark(Where, FMath::VRandCone(Direction, 0.35f) * FMath::FRandRange(500.f, 1100.f), FMath::FRandRange(0.05f, 0.11f), 1.6f, 12.f, 300.f);
	}
	Smoke(Where + Direction * 15.f, Direction * 90.f + FVector(0.f, 0.f, 25.f), 9.f, 0.5f, 0.16f);
}

void ATTEffects::Impact(const FVector& Where, const FVector& Normal, bool bPerson)
{
	const FVector Out = Normal.IsNearlyZero() ? FVector::UpVector : Normal;
	const int32 Count = bPerson ? 12 : 7;
	for (int32 K = 0; K < Count; ++K)
	{
		AddSpark(Where + Out * 2.f, FMath::VRandCone(Out, 1.1f) * FMath::FRandRange(120.f, 520.f), FMath::FRandRange(0.15f, 0.4f), 1.8f, 9.f, 900.f);
	}
	if (!bPerson)
	{
		Smoke(Where + Out * 6.f, Out * 70.f + FVector(0.f, 0.f, 20.f), 11.f, 0.8f, 0.3f);
	}
}

void ATTEffects::TimeBurst(const FVector& Where, int32 Count)
{
	for (int32 K = 0; K < Count; ++K)
	{
		const FVector Offset(FMath::FRandRange(-32.f, 32.f), FMath::FRandRange(-32.f, 32.f), FMath::FRandRange(-75.f, 60.f));
		AddSpark(Where + Offset, FVector(-Offset.Y, Offset.X, 0.f) * 2.2f + FVector(0.f, 0.f, FMath::FRandRange(70.f, 320.f)), FMath::FRandRange(0.6f, 1.5f), FMath::FRandRange(1.6f, 3.6f), 0.f, -60.f);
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
		P.Age += Dt;
		if (P.Age >= P.Life)
		{
			Particles.RemoveAtSwap(K);
			continue;
		}
		P.Velocity.Z -= P.Gravity * Dt;
		P.Location += P.Velocity * Dt;
		P.Size += P.Growth * Dt;
	}
	Layer->SetVisibility(!Particles.IsEmpty());
	TArray<FTransform> Transforms;
	Transforms.SetNum(Capacity);
	TArray<float> Alpha;
	Alpha.SetNumZeroed(Capacity);
	for (int32 K = 0; K < Capacity; ++K)
	{
		if (!Particles.IsValidIndex(K))
		{
			Transforms[K] = FTransform(FQuat::Identity, FVector(0.f, 0.f, -5000.f), FVector(0.0001f));
			continue;
		}
		const FParticle& P = Particles[K];
		const float Left = 1.f - P.Age / P.Life;
		// Engine sphere: 100 cm across.
		const float Width = P.Size * 2.f / 100.f;
		Transforms[K] = FTransform(P.Length > 0.f ? P.Velocity.Rotation() : FRotator::ZeroRotator, P.Location, P.Length > 0.f ? FVector(P.Length / 100.f, Width, Width) : FVector(Width));
		Alpha[K] = P.Alpha * (P.Length > 100.f ? 1.f : Left);
	}
	Layer->BatchUpdateInstancesTransforms(0, Transforms, true, false, true);
	for (int32 K = 0; K < Capacity; ++K)
	{
		Layer->SetCustomDataValue(K, 0, Alpha[K], false);
	}
	Layer->MarkRenderStateDirty();
}

void ATTEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Update(Sparks, SparkLayer, MaxSparks, DeltaSeconds);
	Update(Puffs, SmokeLayer, MaxPuffs, DeltaSeconds);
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

USoundBase* ATTEffects::Take(const TCHAR* Name)
{
	FIntPoint* Known = Takes.Find(Name); // number of takes, the last one played
	if (!Known)
	{
		int32 Count = 1;
		while (Count < 9 && Sound(*FString::Printf(TEXT("%s%d"), Name, Count + 1)))
		{
			++Count;
		}
		Known = &Takes.Add(Name, FIntPoint(Count, 0));
	}
	if (Known->X > 1)
	{
		Known->Y = (Known->Y + FMath::RandRange(1, Known->X - 1)) % Known->X;
	}
	return Known->Y ? Sound(*FString::Printf(TEXT("%s%d"), Name, Known->Y + 1)) : Sound(Name);
}

void ATTEffects::Play(const TCHAR* Name, const FVector& Where, float Volume, float Pitch)
{
	if (USoundBase* S = Take(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, Where, Volume, Pitch * FMath::FRandRange(0.96f, 1.04f), 0.f, Attenuation);
	}
}

void ATTEffects::Call(const TCHAR* Group, int32 Count, const FVector& Where, float Gap)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	const double Time = GetWorld()->GetRealTimeSeconds();
	double& Next = NextOfGroup.FindOrAdd(Group, 0.0);
	if (!Pawn || Time < NextCall || Time < Next || FVector::DistSquared(Pawn->GetActorLocation(), Where) > FMath::Square(3000.f) || (GM->Story && GM->Story->GetLine()))
	{
		return;
	}
	// The machines have the voice of the player.
	FString Voice = Group;
	if (GM->GetPlayerCharacter() && GM->GetPlayerCharacter()->IsMan() && Voice.RemoveFromStart(TEXT("B_")))
	{
		Voice = TEXT("BM_") + Voice;
	}
	LastCall = (LastCall + FMath::RandRange(1, FMath::Max(1, Count - 1))) % Count;
	if (USoundBase* S = Sound(*FString::Printf(TEXT("%s%d"), *Voice, LastCall + 1)))
	{
		const float Pitch = FMath::Lerp(1.f, 0.7f, GM->Story ? GM->Story->GetTorchGlow() : 0.f);
		UGameplayStatics::PlaySoundAtLocation(this, S, Where, 1.f, Pitch * FMath::FRandRange(0.96f, 1.04f), 0.f, Attenuation);
		NextCall = Time + S->GetDuration() / Pitch + 0.5;
		Next = Time + Gap;
	}
}

void ATTEffects::Honk(const FVector& Where)
{
	const double Time = GetWorld()->GetTimeSeconds();
	if (Time >= NextHorn)
	{
		NextHorn = Time + 5.0;
		Play(TEXT("S_Horn"), Where, 0.8f);
	}
}

void ATTEffects::Play2D(const TCHAR* Name, float Volume, float Pitch)
{
	if (USoundBase* S = Take(Name))
	{
		UGameplayStatics::PlaySound2D(this, S, Volume, Pitch);
	}
}
