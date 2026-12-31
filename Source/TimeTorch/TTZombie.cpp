#include "TTZombie.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TTArt.h"
#include "TTCallLogic.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTZombieLogic.h"

void FTTStopped::Colour(FLinearColor& Shirt, FLinearColor& Pants, FLinearColor& Skin)
{
	// They have stood outside for a long time.
	const float Grey = FMath::FRandRange(0.06f, 0.24f);
	Shirt = FMath::Lerp(FLinearColor(Grey, Grey, Grey), FLinearColor::MakeFromHSV8(static_cast<uint8>(FMath::RandRange(0, 255)), 150, 110), 0.35f);
	Pants = FLinearColor(0.04f, 0.045f, 0.055f) * FMath::FRandRange(0.6f, 1.8f);
	Skin = FLinearColor(0.27f, 0.33f, 0.24f) * FMath::FRandRange(0.65f, 1.05f);
}

void FTTStopped::AddEyes(AActor* Body, UStaticMeshComponent* Head, TArray<TObjectPtr<UStaticMeshComponent>>& Eyes)
{
	// The light of a stopped clock in the eyes. The head is modelled around a pivot 165 cm up, the eyes sit at (3.15, 6.95, 165.4).
	if (!Head || !Head->GetStaticMesh())
	{
		return;
	}
	for (const float Side : {-1.f, 1.f})
	{
		UStaticMeshComponent* Eye = NewObject<UStaticMeshComponent>(Body);
		Eye->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TT::SpherePath()));
		Eye->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Eye->SetCastShadow(false);
		Eye->MinDrawDistance = 700.f; // closer by the eyes of the face shine themselves
		Eye->SetupAttachment(Head);
		Eye->SetRelativeLocation(FVector(3.15f * Side, 7.35f, 0.4f));
		Eye->SetRelativeScale3D(FVector(0.0215f));
		Eye->SetMaterial(0, TTArt::Make(Body, TEXT("M_Solid"), FLinearColor(1.f, 0.62f, 0.12f), {0.3f, 0.f, 6.f}));
		Eye->RegisterComponent();
		Body->AddInstanceComponent(Eye);
		Eyes.Add(Eye);
	}
}

void FTTStopped::LightEyes(ATTRobber* Body, const TArray<TObjectPtr<UStaticMeshComponent>>& Eyes, bool bHunts, bool bOff)
{
	const FLinearColor Glow = bHunts ? FLinearColor(1.f, 0.05f, 0.02f) : FLinearColor(1.f, 0.62f, 0.12f);
	Body->SetEyeGlow(Glow * (bOff ? 0.02f : bHunts ? 9.f : 4.f));
	for (UStaticMeshComponent* Eye : Eyes)
	{
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Eye->GetMaterial(0)))
		{
			MID->SetVectorParameterValue(TT::ColorParam(), Glow);
			MID->SetScalarParameterValue(TEXT("Emissive"), bHunts ? 14.f : 6.f);
		}
		Eye->SetVisibility(!bOff && Body->GetEyeOut() * Eye->GetRelativeLocation().X <= 0.0);
	}
}

void FTTStopped::Moan(const ATTRobber* Body) { Body->Cry(!Body->IsHunting() && FMath::FRand() < TTCalls::SayShare ? TEXT("Say") : TEXT("Moan")); }
void FTTStopped::Claw(const ATTRobber* Body)
{
	if (ATTEffects* FX = ATTEffects::Get(Body))
	{
		FX->Play(TEXT("S_Claw"), Body->GetActorLocation(), 0.8f, FMath::FRandRange(0.9f, 1.1f));
	}
	Body->Cry(TEXT("Grab"));
}

FString ATTZombie::GetVoice() const { return UTF8_TO_TCHAR(TTCalls::ZombieVoice(BodyType == 1)); }

ATTZombie::ATTZombie()
{
	bAndroid = false;
	bReaches = true;
	BodyType = -1;
	ShortSleeves = -1.f;
	GetCharacterMovement()->MaxWalkSpeed = 95.f;
}

void ATTZombie::BeginPlay()
{
	FTTStopped::Colour(ShirtColor, PantsColor, SkinColor);
	Super::BeginPlay();
	MoanIn = FMath::FRandRange(1.f, 9.f);
	FTTStopped::AddEyes(this, Head, Eyes);
	UpdateLights();
}

const TTWeapons::RobberSpec& ATTZombie::GetSpec() const { return TTZombie::Spec(Type); }

void ATTZombie::Setup(TTWeapons::RobberType InType, const TTMaze::Cell& InHome, ATTMazeMission* InMission, const TTStory::Difficulty& InSkill, int32 InNumber)
{
	Super::Setup(InType, InHome, InMission, InSkill, InNumber);
	SetGun(ETTGunLook::None);
	GetCharacterMovement()->MaxWalkSpeed = GetPatrolSpeed();
	// The special ones are known by their skin: grey, green, yellow.
	const FLinearColor Of = InType == TTKind::Screamer ? FLinearColor(0.42f, 0.44f, 0.52f) : InType == TTKind::Spitter ? FLinearColor(0.20f, 0.42f, 0.12f) : InType == TTKind::Bloater ? FLinearColor(0.38f, 0.40f, 0.16f) : FLinearColor(0.f, 0.f, 0.f, 0.f);
	if (Of.A > 0.f)
	{
		SetBodyColors(ShirtColor, PantsColor, Of * FMath::FRandRange(0.85f, 1.05f));
	}
}

void ATTZombie::SetupInStreet(TTWeapons::RobberType InType, const TTStory::Difficulty& InSkill, int32 InNumber)
{
	Setup(InType, TTMaze::Cell(), nullptr, InSkill, InNumber);
	bStreet = true;
	Post = Goal = GetActorLocation();
}

void ATTZombie::ComeOutOf(int32 House)
{
	if (const ATTHouses* Houses = ATTHouses::Get(this))
	{
		Post = Goal = Houses->DoorOf(House, GetActorLocation());
		Prowl.Start(House);
	}
}

void ATTZombie::UpdateLights()
{
	FTTStopped::LightEyes(this, Eyes, State == ETTRobberState::Hunt, State == ETTRobberState::Dead);
}

void ATTZombie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	if (bDead || !Target || (!bStreet && !Mission.IsValid()))
	{
		return;
	}
	LightTimer -= DeltaSeconds;
	if (LightTimer <= 0.f)
	{
		LightTimer = 0.25f;
		if (State != ETTRobberState::Hunt && GM->Story && GM->Story->GetTorchGlow() > 0.5f && !GM->IsPlayerRespawning()
			&& FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) < TTZombie::LightCalls)
		{
			Alert(Target->GetActorLocation(), false);
		}
	}
	if (bStreet)
	{
		TickStreet(DeltaSeconds);
	}
	// The arms go up when they come near.
	bWantsAimPose = Prowl.IsRaging() || (State == ETTRobberState::Hunt && FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) < 1000.f);
	AimPitch = 0.f;
	MoanIn -= DeltaSeconds;
	if (MoanIn <= 0.f)
	{
		MoanIn = FMath::FRandRange(5.f, 14.f);
		FTTStopped::Moan(this);
	}
}

void ATTZombie::TickStreet(float DeltaSeconds)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	APawn* Target = GM->GetPlayerPawn();
	if (IsLeaping())
	{
		return;
	}
	SightTimer -= DeltaSeconds;
	if (SightTimer <= 0.f)
	{
		SightTimer = 0.2f;
		UpdatePerception();
	}
	// Shots out of a house: first more or less there, and when it knows from where, up the stairs.
	if (!bTargetVisible && Prowl.IsBusy())
	{
		if (Prowl.Chase(DeltaSeconds))
		{
			return;
		}
		if (!Prowl.IsBusy())
		{
			StopHunting();
			StayHere();
		}
	}
	if (State == ETTRobberState::Hunt)
	{
		const float Distance = ReachTo(Target);
		Prowl.End();
		if (Kind.Act(Target, DeltaSeconds))
		{
			return;
		}
		const bool bFaces = FaceTowards(LastKnown, DeltaSeconds);
		if (bTargetVisible && Distance <= GetSpec().FireRange)
		{
			// The player inside a car cannot be reached.
			if (bFaces && Now() >= NextShotTime && Cast<ATTPlayerCharacter>(Target))
			{
				Attack(Target, Distance);
			}
			return;
		}
		// Where they were nobody is any more: it looks around in the house, or gives up.
		const bool bSwerves = bTargetVisible && FMath::Abs(LastKnown.Z - GetActorLocation().Z) < 100.0;
		const float Left = Prowl.Go(bSwerves ? Swerve(Target, Distance) : LastKnown, DeltaSeconds), Lost = Now() - LastSeenTime;
		if (Lost > GetMind().Memory || (Lost > 1.5f && Left < 120.f && FMath::Abs(LastKnown.Z - GetActorLocation().Z) < 170.0))
		{
			const FVector Was = LastKnown;
			StopHunting();
			if (!Prowl.Seek(Was))
			{
				StayHere();
			}
		}
		return;
	}
	if (Prowl.IsVisiting())
	{
		if (!Prowl.Step(DeltaSeconds))
		{
			StayHere();
			GetCharacterMovement()->MaxWalkSpeed = GetPatrolSpeed();
		}
		return;
	}
	if (PatrolWait > 0.f)
	{
		PatrolWait -= DeltaSeconds;
		return;
	}
	if (MoveTowards(Goal, DeltaSeconds) < 90.f || AvoidTime > 0.f)
	{
		AvoidTime = 0.f; // a wall: somewhere else
		PatrolWait = FMath::FRandRange(0.5f, 5.f);
		Goal = Post + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(150.f, 700.f);
	}
}

void ATTZombie::OnSeen()
{
	Cry(TEXT("Seen"));
}

void ATTZombie::OnStrike()
{
	Recoil = 1.f;
	FTTStopped::Claw(this);
}

void ATTZombie::OnSwitchedOff()
{
	Cry(TEXT("Down"));
}

void ATTZombie::DropLoot()
{
	const TTZombie::Loot L = TTZombie::LootOf(Number, Type);
	const FVector Drop = GetActorLocation() + FVector(0.f, 0.f, 50.f - 90.f * GetActorScale3D().Z);
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->MaybeDropClothes(Drop + FVector(-90.f, 0.f, 0.f));
	}
	if (L.Amount > 0)
	{
		ATTPickup::SpawnPickup(GetWorld(), Drop, L.bHealth ? ETTPickupKind::Health : ETTPickupKind::Ammo, L.Gun, L.Amount, 120.f);
	}
	if (Type == TTWeapons::RobberType::Boss)
	{
		ATTPickup::SpawnPickup(GetWorld(), Drop + FVector(90.f, 0.f, 0.f), ETTPickupKind::Health, L.Gun, 60, 120.f);
	}
}
