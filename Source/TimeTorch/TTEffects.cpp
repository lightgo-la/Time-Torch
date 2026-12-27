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
#include "TTCallLogic.h"
#include "TTGameMode.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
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
	// A streak that flies along the shot instead of a solid beam.
	const float Length = FMath::Min(420.f, Distance * 0.6f);
	const float Speed = 24000.f;
	AddSpark(From + Delta / Distance * Length * 0.5f, Delta / Distance * Speed, FMath::Max(0.02f, (Distance - Length) / Speed), 1.5f, Length, 0.f);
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
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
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
		// Far away a thin streak would be less than a dot of the screen.
		const float Width = FMath::Max(P.Size, FMath::Min(4.f, static_cast<float>(FVector::Dist(Eye, P.Location)) * 0.0011f)) * 2.f / 100.f;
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
	return Known->Y ? Kept(*FString::Printf(TEXT("%s%d"), Name, Known->Y + 1)) : Kept(Name);
}

void ATTEffects::Play(const TCHAR* Name, const FVector& Where, float Volume, float Pitch, bool bFar)
{
	if (USoundBase* S = Take(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, Where, Volume, Pitch * FMath::FRandRange(0.96f, 1.04f), 0.f, bFar ? FarAttenuation : Attenuation);
	}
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
	if (!Pawn || (Where && FVector::DistSquared(Pawn->GetActorLocation(), *Where) > FMath::Square(TTCalls::Ears)) || (GM->Story && GM->Story->GetLine()))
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
