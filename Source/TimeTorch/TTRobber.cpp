#include "TTRobber.h"
#include "TTBreach.h"
#include "TTGlass.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "TTCallLogic.h"
#include "TTCoverLogic.h"
#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTHouses.h"
#include "TTPoliceOfficer.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTCityGenerator.h"
#include "TTMazeMission.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTHumanAnim.h"
#include "TTShared.h"
#include "TTZombie.h"

#include <algorithm>

namespace
{
	/** So far from the gate the guards still come out. */
	constexpr float GateGround = 1400.f;

	/** A normally distributed number. */
	double NormalDice() { return FMath::Sqrt(-2.0 * FMath::Loge(1.0 - FMath::Min(0.999999, static_cast<double>(FMath::FRand())))) * FMath::Cos(2.0 * UE_DOUBLE_PI * FMath::FRand()); }

	/** The colour of the lights tells the weapon. Red is kept for "it has seen you". */
	FLinearColor GlowFor(TTWeapons::RobberType Type)
	{
		switch (Type)
		{
		case TTWeapons::RobberType::Shotgunner: return FLinearColor(1.f, 0.36f, 0.02f);
		case TTWeapons::RobberType::Rifleman: return FLinearColor(0.1f, 1.f, 0.28f);
		case TTWeapons::RobberType::Rusher: return FLinearColor(0.62f, 0.1f, 1.f);
		case TTWeapons::RobberType::Boss: return FLinearColor(1.f, 0.68f, 0.14f);
		case TTWeapons::RobberType::Sniper: return FLinearColor(1.f, 0.14f, 0.62f);
		case TTWeapons::RobberType::Grenadier: return FLinearColor(0.78f, 0.92f, 0.04f);
		case TTWeapons::RobberType::Shield: return FLinearColor(0.05f, 0.95f, 0.85f);
		case TTWeapons::RobberType::Medic: return FLinearColor(0.9f, 1.f, 0.95f);
		default: return FLinearColor(0.06f, 0.62f, 1.f);
		}
	}
}

ATTRobber::ATTRobber()
{
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	GetCharacterMovement()->MaxWalkSpeed = 170.f;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 600.f, 0.f);
	BodyType = 0;
	ShortSleeves = 0.f;
	bAndroid = true;
	IdleIn = FMath::FRandRange(static_cast<float>(TTCalls::IdleLeast), static_cast<float>(TTCalls::IdleMost));
}

FString ATTRobber::GetVoice() const { return UTF8_TO_TCHAR(TTCalls::BotVoice(static_cast<int>(Type))); }

const TTMind::Mind& ATTRobber::GetMind() const
{
	if (const int32 Level = FTTProwlers::LevelNow(this); Level != MindLevel)
	{
		MindLevel = Level;
		Mind = TTMind::MindFor(Level, IsZombie());
		Hand = TTMind::HandFor(Level, IsZombie());
	}
	return Mind;
}

const TTMind::Hand& ATTRobber::GetHand() const
{
	GetMind();
	return Hand;
}

FVector ATTRobber::About(const FVector& Where) const
{
	const FVector At = Where + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * GetHand().Guess * FMath::Sqrt(FMath::FRand());
	const ATTMazeMission* M = Mission.Get();
	return !M || M->IsInMaze(At) == M->IsInMaze(Where) ? At : Where;
}

void ATTRobber::Watch(APawn* Target, bool bSees, float DeltaSeconds)
{
	if (!Target || !bSees)
	{
		if (SeenSince >= 0.f && Now() - SawAt > TTMind::Blink)
		{
			SeenSince = -1.f;
			BurstLeft = 0;
		}
		return;
	}
	const TTMind::Hand& H = GetHand();
	if (SeenSince < 0.f || Watched.Get() != Target)
	{
		SeenSince = Now();
		Watched = Target;
		Reads = TTLogic::Vec2();
		BurstLeft = 0;
		NextShotTime = FMath::Max(NextShotTime, Now() + static_cast<float>(H.Again) * FMath::FRandRange(0.8f, 1.4f));
	}
	SawAt = Now();
	Waited = 0.f;
	Reads = TTMind::ReadOn(H, Reads, TT::ToVec2(Target->GetVelocity()), DeltaSeconds);
}

float ATTRobber::Sidestep()
{
	if (Now() > SideUntil)
	{
		Side = FMath::RandBool() ? 1.f : -1.f;
		SideUntil = Now() + FMath::FRandRange(static_cast<float>(TTMind::StepLeast), static_cast<float>(TTMind::StepMost));
	}
	return Side;
}

FVector ATTRobber::Swerve(const APawn* Target, float Distance)
{
	const FVector There = Target->GetActorLocation(), Here = GetActorLocation();
	const ATTPlayerCharacter* Player = Cast<ATTPlayerCharacter>(Target);
	const FVector From = (Here - There).GetSafeNormal2D();
	if (Distance < 350.f || !Player || !Player->IsAiming() || FVector::DotProduct(From, Player->GetControlRotation().Vector().GetSafeNormal2D()) < 0.985
		|| !TTMind::IsOneOf(Number + 3, GetHand().Swerve))
	{
		return There;
	}
	return Here + (-From).RotateAngleAxis(43.f * Sidestep(), FVector::UpVector) * 300.0;
}

void ATTRobber::Thud(float Drop)
{
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		const FVector Foot = GetActorLocation() - FVector(0.0, 0.0, 86.0 * GetActorScale3D().Z);
		FX->Play(TEXT("S_Thud"), Foot, 0.4f + 0.4f * FMath::Min(1.f, Drop / 700.f), 1.1f);
		FX->Smoke(Foot, FVector(0.0, 0.0, 20.0), 22.f, 0.7f, 0.32f);
	}
}

void ATTRobber::OnFell(float Drop)
{
	// It hurts them less than the player and never finishes them.
	Health = static_cast<float>(TTMind::AfterFall(Health, MaxHealth, Drop));
	Thud(Drop);
	Flinch(GetActorLocation() + GetActorForwardVector() * 100.0);
}

void ATTRobber::Cry(const TCHAR* What, float Share) const
{
	ATTEffects* FX = Share >= 1.f || FMath::FRand() < Share ? ATTEffects::Get(this) : nullptr;
	if (FX)
	{
		// Two with the same voice do not sound the same.
		FX->Call(GetVoice() + What, GetActorLocation(), 0.93f + (Number * 7 % 15) / 100.f);
	}
}

void ATTRobber::UpdateLights()
{
	const FLinearColor Glow = GlowFor(Type);
	const bool bHunt = State == ETTRobberState::Hunt;
	const bool bOff = State == ETTRobberState::Dead;
	SetMachineLights(bOff ? FLinearColor(0.02f, 0.02f, 0.02f) : Glow, bOff ? FLinearColor(0.02f, 0.02f, 0.02f) : bHunt ? FLinearColor(1.f, 0.02f, 0.01f) : Glow, bOff ? 0.f : bHunt ? 14.f : 7.f);
}

float ATTRobber::Now() const
{
	return static_cast<float>(GetWorld()->GetTimeSeconds());
}

void ATTRobber::BeginPlay()
{
	Super::BeginPlay();
}

void ATTRobber::Setup(TTWeapons::RobberType InType, const TTMaze::Cell& InHome, ATTMazeMission* InMission, const TTStory::Difficulty& InSkill, int32 InNumber)
{
	Number = InNumber;
	Skill = InSkill;
	Type = InType;
	Home = InHome;
	Mission = InMission;
	const TTWeapons::RobberSpec& Spec = GetSpec();
	MaxHealth = static_cast<float>(Spec.Health * Skill.Health);
	Health = MaxHealth;
	RoundsInMag = TTWeapons::Spec(Spec.Gun).MagSize;
	State = ETTRobberState::Patrol;
	PatrolWait = FMath::FRandRange(0.5f, 3.f);

	// Harder levels send darker machines; the vault guards are black and gold.
	const bool bBoss = Type == TTWeapons::RobberType::Boss;
	PlateColor = bBoss ? FLinearColor(0.035f, 0.035f, 0.04f) : FLinearColor(0.42f, 0.44f, 0.47f) * static_cast<float>(FMath::Clamp(1.45 - 0.75 * Skill.Health, 0.12, 1.0));
	switch (Type)
	{
	case TTWeapons::RobberType::Sniper: PlateColor = FLinearColor(0.17f, 0.19f, 0.17f); break;
	case TTWeapons::RobberType::Grenadier: PlateColor = FLinearColor(0.44f, 0.37f, 0.19f); break;
	case TTWeapons::RobberType::Shield: PlateColor = FLinearColor(0.27f, 0.31f, 0.37f); break;
	case TTWeapons::RobberType::Medic: PlateColor = FLinearColor(0.90f, 0.90f, 0.88f); break;
	default: break;
	}
	if (bAndroid)
	{
		bBossBody = bBoss;
		DressAsMachine(); // every kind has fronts of its own
	}
	else
	{
		UpdateFace();
	}
	UpdateLights();
	switch (Spec.Gun)
	{
	case TTWeapons::Weapon::Knife: SetGun(ETTGunLook::Knife); break;
	case TTWeapons::Weapon::SMG: SetGun(ETTGunLook::SMG); break;
	case TTWeapons::Weapon::Shotgun: SetGun(ETTGunLook::Shotgun); break;
	case TTWeapons::Weapon::Rifle: SetGun(ETTGunLook::Rifle); break;
	case TTWeapons::Weapon::Sniper: SetGun(ETTGunLook::Sniper); break;
	default: SetGun(ETTGunLook::Pistol); break;
	}
	// The whole body grows, so a giant is also easier to hit. It is set down on its feet again.
	const double Size = Skill.Size * (bBoss || (IsZombie() && Type == TTKind::Bloater) ? 1.12 : 1.0);
	SetActorScale3D(FVector(Size));
	AddActorWorldOffset(FVector(0.0, 0.0, 90.0 * (Size - 1.0)));
	Kind.Equip();
}

// ---------------------------------------------------------------------------------------------

void ATTRobber::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (BlowTime >= 0.f && Now() >= BlowTime)
	{
		Land();
	}
	if (!bDead)
	{
		Kind.Update(DeltaSeconds);
	}
	if (!bDead && bAndroid && (IdleIn -= DeltaSeconds) <= 0.f)
	{
		IdleIn = 2.f * FMath::FRandRange(static_cast<float>(TTCalls::IdleLeast), static_cast<float>(TTCalls::IdleMost));
		if (State == ETTRobberState::Patrol && !bWantsAimPose && !IsAsleep())
		{
			Cry(TEXT("Idle"));
		}
	}
	if (IsLeaping())
	{
		return;
	}
	if (!bDead && Heist.IsValid())
	{
		TickCity(DeltaSeconds);
		return;
	}
	if (bDead || !Mission.IsValid())
	{
		return;
	}
	SightTimer -= DeltaSeconds;
	if (SightTimer <= 0.f)
	{
		SightTimer = 0.2f;
		UpdatePerception();
	}
	if (State == ETTRobberState::Hunt)
	{
		TickHunt(DeltaSeconds);
	}
	else
	{
		TickPatrol(DeltaSeconds);
	}
}

// ---- in the city -------------------------------------------------------------------------------

void ATTRobber::SetupInCity(TTWeapons::RobberType InType, ATTHeistQuest* InHeist, const TTStory::Difficulty& InSkill, int32 InNumber)
{
	Setup(InType, TTMaze::Cell(), nullptr, InSkill, InNumber);
	Heist = InHeist;
	Post = GetActorLocation();
}

void ATTRobber::OpenFire()
{
	if (bDead)
	{
		return;
	}
	Alert(Post, Number == 0);
	NextShotTime = Now() + static_cast<float>(GetSpec().ReactionSeconds * Skill.Reaction) * FMath::FRandRange(0.8f, 1.6f);
}

APawn* ATTRobber::FindPrey(float& OutDistance) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	APawn* Best = nullptr;
	float Least = 1e9f;
	auto Try = [&](APawn* Who, float Weight)
	{
		float Distance = 0.f;
		if (Who && CanSeeTarget(Who, Distance) && Distance * Weight < Least)
		{
			Least = Distance * Weight;
			OutDistance = Distance;
			Best = Who;
		}
	};
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (Player && !Player->IsDead() && Heist->IsFiring() && !GM->IsPlayerRespawning())
	{
		APawn* Pawn = GM->GetPlayerPawn();
		Try(Pawn, static_cast<float>(TTQuest::PlayerWeight));
		if (Best != Pawn && Now() < ShooterKnownUntil)
		{
			// Hit from beyond its sight: it goes for the shooter.
			OutDistance = static_cast<float>(FVector::Dist(GetActorLocation(), Pawn->GetActorLocation()));
			return Pawn;
		}
	}
	for (const TWeakObjectPtr<ATTPoliceOfficer>& O : Heist->GetOfficers())
	{
		if (O.IsValid() && !O->IsDead() && !O->IsDown())
		{
			Try(O.Get(), 1.f);
		}
	}
	return Best;
}

void ATTRobber::TickCity(float DeltaSeconds)
{
	const TTWeapons::RobberSpec& Spec = GetSpec();
	SightTimer -= DeltaSeconds;
	if (SightTimer <= 0.f)
	{
		SightTimer = 0.2f;
		Prey = FindPrey(TargetDistance);
	}
	APawn* Target = Prey.Get();
	Watch(Target, Target != nullptr, DeltaSeconds);
	bWantsAimPose = Target && Spec.Gun != TTWeapons::Weapon::Knife;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	if (!Target)
	{
		if (Prowl.IsBusy() && Heist->IsFiring() && Prowl.Chase(DeltaSeconds))
		{
			bLost = false;
			return;
		}
		// Whoever has run into a house is looked for there. Later it goes back to the others.
		if (bLost && !Prowl.IsVisiting())
		{
			Prowl.Seek(LastKnown);
		}
		bLost = false;
		if (Prowl.IsVisiting())
		{
			Prowl.Step(DeltaSeconds);
			return;
		}
		if (Heist->IsHosted())
		{
			GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(450.0, Spec.RunSpeed * Skill.Speed));
			ATTTale::Get(this)->Hunt(*this, DeltaSeconds);
			return;
		}
		if (FVector::Dist2D(GetActorLocation(), Post) > 100.f || FMath::Abs(GetActorLocation().Z - Post.Z) > 170.0)
		{
			GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(760.0, Spec.RunSpeed * Skill.Speed));
			Prowl.Go(Post, DeltaSeconds);
		}
		return;
	}
	Prowl.End();
	bLost = Heist->IsFiring();
	LastKnown = Target->GetActorLocation();
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (GM && Target == GM->GetPlayerPawn())
	{
		Prowl.Sees(LastKnown);
	}
	TargetDistance = static_cast<float>(FVector::Dist(GetActorLocation(), Target->GetActorLocation()));
	AimPitch = static_cast<float>((Target->GetActorLocation() - GetActorLocation()).Rotation().Pitch);
	const bool bFaces = FaceTowards(Target->GetActorLocation(), DeltaSeconds);
	if (!Heist->IsFiring())
	{
		return;
	}
	if (Prowl.Withdraw(Target, DeltaSeconds))
	{
		return;
	}
	// Nobody of the campaign stops on the stairs, because the others want to come up, too, nor on the floor below, where one can shoot up the stairwell.
	const ATTHouses* Houses = Heist->IsHosted() ? ATTHouses::Get(this) : nullptr;
	const int32 In = Houses ? Houses->At(GetActorLocation()) : INDEX_NONE;
	const int32 Level = In != INDEX_NONE ? Houses->LevelAt(In, GetActorLocation()) : 0;
	const bool bStairs = In != INDEX_NONE && TargetDistance > 120.f
		&& (FMath::Abs(GetActorLocation().Z - (ATTCityGenerator::RoomFloor + Level * TTHouse::Storey + 96.0)) > 25.0
			|| (Houses->At(LastKnown) == In && Houses->LevelAt(In, LastKnown) != Level));
	const bool bCloser = bStairs || Type == TTWeapons::RobberType::Rusher || (Type == TTWeapons::RobberType::Shotgunner && TargetDistance > 600.f) || TargetDistance > GetFireRange();
	if (bCloser && (Heist->IsHosted() || Prowl.IsStorming() || FVector::Dist2D(Target->GetActorLocation(), Post) < 2600.f + 400.f * GetMind().Search))
	{
		GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(760.0, Spec.RunSpeed * Skill.Speed));
		const bool bSwerves = Type == TTWeapons::RobberType::Rusher && FMath::Abs(Target->GetActorLocation().Z - GetActorLocation().Z) < 100.0;
		Prowl.Go(bSwerves ? Swerve(Target, TargetDistance) : Target->GetActorLocation(), DeltaSeconds);
	}
	else if (GetMind().Weave > 0.0 && Spec.Gun != TTWeapons::Weapon::Knife && Type != TTWeapons::RobberType::Boss)
	{
		Weaves(GetMind().Weave * (BurstLeft > 0 && Skill.Tactics > 0 ? 0.25 : 1.0));
	}
	// As in the maze, only some shoot at a time.
	if (bFaces && Now() >= NextShotTime && TargetDistance <= FMath::Max(GetFireRange(), 200.f)
		&& (Spec.Gun == TTWeapons::Weapon::Knife || !GM || !GM->Mission || GM->Mission->ClaimShot(this, Skill.Shooters)))
	{
		Attack(Target, TargetDistance);
	}
}

float ATTRobber::GetFireRange() const
{
	return static_cast<float>(GetSpec().FireRange) * (GetSpec().Gun == TTWeapons::Weapon::Knife ? 1.f : Prowl.GetReach());
}

void ATTRobber::Weaves(double Speed)
{
	const FVector Way = GetActorRightVector() * Sidestep();
	ATTHouses* Houses = ATTHouses::Get(this);
	const int32 In = Houses ? Houses->At(GetActorLocation()) : INDEX_NONE;
	if (In != INDEX_NONE && !Houses->HomeOf(In).On(Houses->LevelAt(In, GetActorLocation())).Free(TT::ToVec2(GetActorLocation() + Way * 60.0)))
	{
		SideUntil = 0.f;
		return;
	}
	GetCharacterMovement()->bOrientRotationToMovement = false;
	AddMovementInput(Way, static_cast<float>(Speed) / FMath::Max(1.f, GetCharacterMovement()->MaxWalkSpeed));
}

void ATTRobber::CallOut(const FVector& Where)
{
	if (IsRival() || (IsZombie() && !Mission.IsValid()))
	{
		return; // nobody helps them
	}
	for (TActorIterator<ATTRobber> It(GetWorld()); It; ++It)
	{
		ATTRobber* Other = *It;
		if (Other != this && !Other->IsDead() && Other->Mission == Mission && Other->Heist == Heist && !Other->Prowl.IsBusy()
			&& FVector::Dist2D(Other->GetActorLocation(), GetActorLocation()) < Skill.Radio && Other->Prowl.Hear(Where) && !Other->IsHunting())
		{
			Other->Alert(Other->About(Where), false);
		}
	}
}

void ATTRobber::Hear(const FVector& Where)
{
	Alert(Prowl.Hear(Where) && !bTargetVisible ? About(Where) : Where, false);
}

// ---- senses ------------------------------------------------------------------------------------

float ATTRobber::ReachTo(const APawn* Target) const
{
	const FVector To = Target->GetActorLocation() - GetActorLocation();
	const float Bigger = GetCapsuleComponent()->GetScaledCapsuleRadius() - GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	// Arms reach up to somebody on a car, as in the browser edition, but not to a roof, a wall or the next floor.
	const float Above = FMath::Max(0.f, static_cast<float>(FMath::Abs(To.Z)) - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 80.f);
	return FMath::Max(0.f, static_cast<float>(To.Size2D()) - Bigger) + Above;
}

bool ATTRobber::CanSeeTarget(const APawn* Target, float& OutDistance) const
{
	if (!Target)
	{
		return false;
	}
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 60.f * GetActorScale3D().Z);
	const FVector Aim = Target->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	OutDistance = static_cast<float>(FVector::Dist(Eye, Aim));
	const TTWeapons::RobberSpec& Spec = GetSpec();
	// Who crouches is seen later by those who do not look for them.
	const ATTHumanBase* Body = Cast<ATTHumanBase>(Target);
	if (OutDistance > Spec.SightRange * Skill.Sight * Prowl.GetReach() * (Body && Body->IsLow() && !IsHunting() ? (Body->IsFlat() ? TTCover::FlatSeen : TTCover::Seen) : 1.0))
	{
		return false;
	}
	// 150 degree view cone while patrolling; all-round awareness once hunting or at close range.
	if (State == ETTRobberState::Patrol && OutDistance > 400.f)
	{
		const FVector To = (Aim - Eye).GetSafeNormal2D();
		if (FVector::DotProduct(To, GetActorForwardVector()) < FMath::Cos(FMath::DegreesToRadians(75.f)))
		{
			return false;
		}
	}
	return TTGlass::Spots(this, Target);
}

void ATTRobber::UpdatePerception()
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!Target || !Player || Player->IsDead() || GM->IsPlayerRespawning())
	{
		bTargetVisible = false;
		if (State == ETTRobberState::Hunt && (!Player || Player->IsDead()))
		{
			StopHunting();
		}
		return;
	}
	float Dist = 0.f;
	bTargetVisible = !IsAsleep() && CanSeeTarget(Target, Dist);
	TargetDistance = Dist;
	if (bTargetVisible)
	{
		const bool bFirstSight = State != ETTRobberState::Hunt;
		LastKnown = Target->GetActorLocation();
		LastSeenTime = Now();
		Goes = Target->GetVelocity();
		bGoes = true;
		Looked.Reset();
		Prowl.Sees(LastKnown);
		if (bFirstSight)
		{
			// Reaction time before the first shot, then call the others.
			NextShotTime = FMath::Max(NextShotTime, Now() + static_cast<float>(GetSpec().ReactionSeconds * Skill.Reaction) * FMath::FRandRange(0.85f, 1.3f));
			Alert(LastKnown, true);
		}
		if (IsGuard() && GM->Story)
		{
			GM->Story->OnGuard(false);
		}
		if (!bFirstSight && Skill.Tactics > 0 && Mission.IsValid() && Now() - LastReport > 1.f)
		{
			LastReport = Now();
			Mission->ShareSighting(LastKnown, static_cast<float>(Skill.Radio), this);
		}
	}
}

void ATTRobber::Inform(const FVector& Where)
{
	if (bDead)
	{
		return;
	}
	const FVector Heard = About(Where);
	if (State != ETTRobberState::Hunt)
	{
		Alert(Heard, false);
		return;
	}
	if (!bTargetVisible)
	{
		LastKnown = Heard;
	}
	LastSeenTime = Now();
	bGoes = false;
	Looked.Reset();
}

void ATTRobber::StopHunting()
{
	State = ETTRobberState::Patrol;
	PathPoints.Reset();
	Looked.Reset();
	bGoes = bHides = false;
	SetLow(false);
	GetCharacterMovement()->MaxWalkSpeed = GetPatrolSpeed();
	UpdateLights();
}

bool ATTRobber::IsAsleep() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return Mission.IsValid() && GM && GM->Story && GM->Story->IsPractice();
}

void ATTRobber::Alert(const FVector& Where, bool bRadioOthers)
{
	if (bDead || IsAsleep())
	{
		return;
	}
	const bool bWasHunting = State == ETTRobberState::Hunt;
	State = ETTRobberState::Hunt;
	if (!bWasHunting)
	{
		UpdateLights();
		if (bRadioOthers)
		{
			OnSeen();
		}
	}
	LastKnown = Where;
	LastSeenTime = FMath::Max(LastSeenTime, Now());
	if (!bTargetVisible)
	{
		bGoes = false;
	}
	Looked.Reset();
	GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(760.0, GetSpec().RunSpeed * Skill.Speed));
	RepathTimer = 0.f;
	if (bRadioOthers && Mission.IsValid())
	{
		Mission->AlertRobbers(Where, static_cast<float>(Skill.Radio), this, !bWasHunting);
	}
}

void ATTRobber::SetPathTo(const FVector& Goal)
{
	PathPoints.Reset();
	PathIndex = 0;
	ATTMazeMission* M = Mission.Get();
	if (!M)
	{
		return;
	}
	TTMaze::Cell From, To;
	const bool bFromInside = M->CellAt(GetActorLocation(), From);
	const bool bToInside = M->CellAt(Goal, To);
	if (!bFromInside)
	{
		const FVector Door = M->GetEntranceLocation();
		if (!bToInside)
		{
			// The guards stay on the ground in front of the gate.
			PathPoints.Add(HoldsGate() && FVector::Dist2D(Goal, Door) > GateGround ? Door : Goal);
			return;
		}
		// Back through the gate, not against the wall.
		if (FMath::Abs(GetActorLocation().Y - Door.Y) > 120.0)
		{
			PathPoints.Add(Door);
		}
		From = M->GetMaze().Entrance;
		PathPoints.Add(M->CellWorld(From));
	}
	if (!bToInside)
	{
		// Target outside the maze: hold the entrance instead of following into the city.
		To = M->GetMaze().Entrance;
	}
	const std::vector<TTMaze::Cell> Cells = TTMaze::Path(M->GetMaze(), From, To);
	const ATTBreach* Breach = ATTBreach::Get(this);
	for (size_t K = 1; K < Cells.size(); ++K)
	{
		if (Breach)
		{
			Breach->AddGap(Cells[K - 1], Cells[K], M->CellWorld(Cells[K]).Z, PathPoints);
		}
		PathPoints.Add(M->CellWorld(Cells[K]));
	}
	if (bToInside)
	{
		PathPoints.Add(FVector(Goal.X, Goal.Y, GetActorLocation().Z));
	}
}

bool ATTRobber::FollowPath(float DeltaSeconds)
{
	while (PathPoints.IsValidIndex(PathIndex) && FVector::Dist2D(GetActorLocation(), PathPoints[PathIndex]) < 70.f)
	{
		++PathIndex;
	}
	if (!PathPoints.IsValidIndex(PathIndex))
	{
		return true;
	}
	MoveTowards(PathPoints[PathIndex], DeltaSeconds);
	return false;
}

bool ATTRobber::FaceTowards(const FVector& Where, float DeltaSeconds)
{
	const FVector To = (Where - GetActorLocation()).GetSafeNormal2D();
	if (To.IsNearlyZero())
	{
		return true;
	}
	const double Yaw = GetActorRotation().Yaw, Off = FMath::FindDeltaAngleDegrees(Yaw, To.Rotation().Yaw), Most = GetHand().Turn * (Kind.HasShield() ? TTKind::ShieldTurn : 1.0) * DeltaSeconds;
	const double By = FMath::Clamp(Off * FMath::Min(1.0, 12.0 * DeltaSeconds), -Most, Most);
	SetActorRotation(FRotator(0.0, Yaw + By, 0.0));
	return FMath::Abs(Off - By) < (GetSpec().Gun == TTWeapons::Weapon::Knife ? TTMind::FacingBlade : TTMind::Facing);
}

void ATTRobber::TickPatrol(float DeltaSeconds)
{
	bWantsAimPose = false;
	if (IsAsleep())
	{
		return;
	}
	if (PatrolWait > 0.f)
	{
		PatrolWait -= DeltaSeconds;
		return;
	}
	if (PathPoints.Num() == 0 || FollowPath(DeltaSeconds))
	{
		ATTMazeMission* M = Mission.Get();
		if (!PathPoints.IsEmpty() || !M)
		{
			PathPoints.Reset();
			PatrolWait = FMath::FRandRange(1.f, 3.5f);
			return;
		}
		const TTMaze::Maze& Maze = M->GetMaze();
		TTMaze::Cell Goal = Home;
		if (Type == TTWeapons::RobberType::Boss || Number == 1 || Number == 2)
		{
			// The guard stays close to the box and two keep to the way there, counted in steps: the cell behind a wall can be a long walk away.
			const std::vector<TTMaze::Cell> Near = TTMaze::CellsWithin(Maze, Home, 2);
			if (!Near.empty())
			{
				Goal = Near[FMath::RandRange(0, static_cast<int32>(Near.size()) - 1)];
			}
		}
		else
		{
			// The others wander to a random cell around home.
			constexpr int32 Radius = 5;
			Goal = TTMaze::Cell(
				FMath::Clamp(Home.I + FMath::RandRange(-Radius, Radius), 0, Maze.W - 1),
				FMath::Clamp(Home.J + FMath::RandRange(-Radius, Radius), 0, Maze.H - 1));
		}
		SetPathTo(M->CellWorld(Goal));
		GetCharacterMovement()->MaxWalkSpeed = GetPatrolSpeed();
	}
}

void ATTRobber::TickHunt(float DeltaSeconds)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	const TTWeapons::RobberSpec& Spec = GetSpec();
	const TTMind::Mind& Clever = GetMind();
	GetCharacterMovement()->bOrientRotationToMovement = true;
	Watch(Target, bTargetVisible, DeltaSeconds);
	if (Kind.Act(Target, DeltaSeconds) || (!Kind.HasShield() && Hides(DeltaSeconds)))
	{
		return;
	}

	const bool bBlade = Spec.Gun == TTWeapons::Weapon::Knife;
	const float Reach = Target ? bBlade ? ReachTo(Target) : TargetDistance : 0.f;
	const bool bFights = Target && bTargetVisible && Reach <= GetFireRange();
	// Shots from a roof or out of a window: it finds out from where, and answers them.
	if (!bFights && Prowl.IsBusy())
	{
		if (Prowl.Chase(DeltaSeconds))
		{
			LastSeenTime = FMath::Max(LastSeenTime, Now() - 1.f);
			return;
		}
		if (!Prowl.IsBusy() && !bTargetVisible)
		{
			// Back to the others.
			OnLost();
			StopHunting();
			PatrolWait = 0.5f;
			return;
		}
	}
	if (bFights)
	{
		bWantsAimPose = Spec.Gun != TTWeapons::Weapon::Knife;
		AimPitch = static_cast<float>((Target->GetActorLocation() - GetActorLocation()).Rotation().Pitch);
		const bool bFaces = FaceTowards(Target->GetActorLocation(), DeltaSeconds);
		// Shotgunners and rushers keep closing in; shooters hold position, on the hardest levels they come closer as well.
		const FVector There = Target->GetActorLocation();
		bool bAround = false;
		const bool bMayFollow = !HoldsGate() || !Mission.IsValid() || Mission->IsInMaze(There) || FVector::Dist2D(There, Mission->GetEntranceLocation()) < GateGround || Prowl.IsStorming();
		if (bMayFollow && (Type == TTWeapons::RobberType::Rusher || (Type == TTWeapons::RobberType::Shotgunner && TargetDistance > 500.f) || (Type == TTWeapons::RobberType::Shield && !IsZombie() && TargetDistance > 350.f) || (Skill.Tactics > 1 && TargetDistance > 900.f)))
		{
			// Through a hole high up one sees somebody, but nobody walks through it.
			const ATTBreach* Breach = ATTBreach::Get(this);
			const FVector Here = GetActorLocation();
			bAround = Breach && Breach->HasMazeHoles() && Mission.IsValid() && Mission->IsInMaze(Here, 100.f)
				&& GetWorld()->LineTraceTestByObjectType(FVector(Here.X, Here.Y, TTMaze::FloorTop + 70.0), FVector(There.X, There.Y, TTMaze::FloorTop + 70.0), TT::StaticObjects(), FCollisionQueryParams(SCENE_QUERY_STAT(TTSill), false, this));
			if (bAround)
			{
				if ((RepathTimer -= DeltaSeconds) <= 0.f)
				{
					RepathTimer = 0.8f;
					SetPathTo(There);
				}
				FollowPath(DeltaSeconds);
			}
			else
			{
				MoveTowards(bBlade ? Swerve(Target, Reach) : There, DeltaSeconds);
			}
		}
		else if (Clever.Weave > 0.0 && !bBlade && Type != TTWeapons::RobberType::Boss && Type != TTWeapons::RobberType::Sniper && !Kind.HasShield())
		{
			// From side to side between the shots; the good ones stand still for a burst.
			Weaves(Clever.Weave * (BurstLeft > 0 && Skill.Tactics > 0 ? 0.25 : 1.0));
		}
		if (bFaces && Now() >= NextShotTime && (Spec.Gun == TTWeapons::Weapon::Knife || !Mission.IsValid() || Mission->ClaimShot(this, Skill.Shooters)))
		{
			Attack(Target, Reach);
		}
		if (!bAround)
		{
			PathPoints.Reset();
			RepathTimer = 0.f;
		}
		return;
	}

	bWantsAimPose = false;
	// Nobody in sight: a moment to load.
	if (!bBlade && RoundsInMag < TTWeapons::Spec(Spec.Gun).MagSize * GetHand().Early && Now() - LastSeenTime > 1.f && Now() >= NextShotTime)
	{
		Reload();
	}
	if (Gathers(DeltaSeconds))
	{
		return;
	}
	RepathTimer -= DeltaSeconds;
	if (RepathTimer <= 0.f)
	{
		RepathTimer = 0.8f;
		FVector Goal = LastKnown;
		// They think ahead: not to where the player was, but to where the player must be by now.
		if (TTMaze::Cell At; bGoes && Clever.Foresee > 0.0 && Mission.IsValid() && Mission->CellAt(LastKnown + Goes * Clever.Foresee, At))
		{
			LastKnown = Goal = Mission->CellWorld(At);
		}
		bGoes = false;
		if (Looked.IsEmpty() && TTMind::IsOneOf(Number, Clever.Flank) && Type != TTWeapons::RobberType::Rusher && Mission.IsValid())
		{
			Mission->FindAmbush(LastKnown, 4 + Number % 5, Goal);
		}
		SetPathTo(Goal);
	}
	const bool bArrived = FollowPath(DeltaSeconds);
	const float Unseen = Now() - LastSeenTime;
	if (bArrived && Unseen > 1.5f && Unseen < Clever.Memory && Search())
	{
		return;
	}
	// In a crowd not everybody gets to the place where the player was.
	if ((bArrived && Unseen > FMath::Min(10.0, Clever.Memory)) || Unseen > Clever.Memory + 20.0)
	{
		// Lost them: go back to patrolling around home.
		OnLost();
		StopHunting();
		PatrolWait = 1.f;
	}
}

bool ATTRobber::Gathers(float DeltaSeconds)
{
	const ATTMazeMission* M = Mission.Get();
	const int32 Team = GetMind().Team;
	const double Far = FVector::Dist2D(LastKnown, GetActorLocation());
	if (Team < 2 || !M || !Looked.IsEmpty() || Waited > TTMind::GatherSeconds || Far > TTMind::GatherFar || Far < TTMind::GatherNear)
	{
		return false;
	}
	int32 Here = 1, Coming = 0;
	for (const TWeakObjectPtr<ATTRobber>& Weak : M->GetRobbers())
	{
		const ATTRobber* O = Weak.Get();
		if (O && O != this && !O->IsDead() && O->IsHunting())
		{
			if (FVector::Dist2D(O->GetActorLocation(), GetActorLocation()) < TTMind::GatherHere)
			{
				++Here;
			}
			else if (FVector::Dist2D(O->GetActorLocation(), LastKnown) < TTMind::GatherComing)
			{
				++Coming;
			}
		}
	}
	if (Here >= Team || Coming == 0)
	{
		return false;
	}
	Waited += DeltaSeconds;
	bWantsAimPose = GetSpec().Gun != TTWeapons::Weapon::Knife;
	AimPitch = 0.f;
	FaceTowards(LastKnown, DeltaSeconds);
	return true;
}

bool ATTRobber::Search()
{
	const ATTMazeMission* M = Mission.Get();
	TTMaze::Cell At;
	if (!M || !M->CellAt(LastKnown, At))
	{
		return false;
	}
	if (Looked.IsEmpty())
	{
		Looked.Add(At);
	}
	if (Looked.Num() > GetMind().Search)
	{
		return false;
	}
	std::vector<TTMaze::Cell> Near = TTMaze::CellsWithin(M->GetMaze(), At, 3);
	Near.erase(std::remove_if(Near.begin(), Near.end(), [this](const TTMaze::Cell& C) { return Looked.ContainsByPredicate([&C](const TTMaze::Cell& O) { return O.I == C.I && O.J == C.J; }); }), Near.end());
	if (Near.empty())
	{
		return false;
	}
	const TTMaze::Cell C = Near[FMath::RandRange(0, static_cast<int32>(Near.size()) - 1)];
	Looked.Add(C);
	LastKnown = M->CellWorld(C);
	RepathTimer = 0.8f;
	SetPathTo(LastKnown);
	return true;
}

bool ATTRobber::Hides(float DeltaSeconds)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	const ATTMazeMission* M = Mission.Get();
	const TTMind::Mind& Clever = GetMind();
	if (!Target || !M)
	{
		bHides = false;
		return false;
	}
	const FVector There = Target->GetActorLocation();
	if (!bHides)
	{
		TTMaze::Cell At, Its;
		if (Clever.Cover <= 0.0 || GetSpec().Gun == TTWeapons::Weapon::Knife || Type == TTWeapons::RobberType::Boss || !bTargetVisible || (Health > Clever.Cover * MaxHealth && RoundsInMag > 0) || Now() < BraveUntil || !M->CellAt(GetActorLocation(), At))
		{
			return false;
		}
		BraveUntil = Now() + static_cast<float>(TTMind::CoverAgain);
		const bool bIn = M->CellAt(There, Its);
		const TTMaze::Maze& Maze = M->GetMaze();
		const std::vector<int> Way = TTMaze::Distances(Maze, At);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCover), false, this);
		Params.AddIgnoredActor(Target);
		int32 Least = MAX_int32;
		TTMaze::Cell Best;
		for (const TTMaze::Cell& C : TTMaze::CellsWithin(Maze, At, 4))
		{
			const int32 Far = Way[Maze.Index(C)];
			if (Far > 0 && Far < Least && !(bIn && C.I == Its.I && C.J == Its.J) && !TTGlass::Sees(this, There + FVector(0.0, 0.0, 60.0), M->CellWorld(C) + FVector(0.0, 0.0, 40.0), Params))
			{
				Least = Far;
				Best = C;
			}
		}
		// Or behind one of the low walls, crouched, when that is nearer and there is a straight way. The head of a giant looks over it.
		const TTCover::Barrier* Wall = nullptr;
		double Near = FMath::Min(TTCover::BarrierNear, Least == MAX_int32 ? 1e9 : Least * TTMaze::CellSize);
		const FVector Here = GetActorLocation(), Eye = There + FVector(0.0, 0.0, 60.0), Foot = Here - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		for (const TTCover::Barrier& B : M->GetBarriers())
		{
			const FVector P = TT::ToVector(B.Behind(TT::ToVec2(There)), Foot.Z);
			if (const double Far = FVector::Dist2D(P, Here); Far < Near && FVector::Dist2D(P, There) > 250.0 && !TTGlass::Sees(this, Eye, P + FVector(0.0, 0.0, TTCover::LowMarks[0] * GetActorScale3D().Z), Params)
				&& TTGlass::Sees(this, Here + FVector(0.0, 0.0, 50.0), P + FVector(0.0, 0.0, 140.0), Params))
			{
				Near = Far;
				Wall = &B;
			}
		}
		if (!Wall && Least == MAX_int32)
		{
			return false;
		}
		bHides = true;
		bHidesLow = Wall != nullptr;
		if (ATTEffects* FX = RoundsInMag <= 0 ? ATTEffects::Get(this) : nullptr)
		{
			FX->Play(ATTEffects::ReloadOf(GetSpec().Gun), GetActorLocation(), 0.5f);
		}
		HideUntil = Now() + static_cast<float>(TTMind::CoverSeconds) + (Wall ? static_cast<float>(Near / TTMaze::CellSize) : Least) * 1.2f;
		if (Wall)
		{
			PathPoints.Reset();
			PathIndex = 0;
			for (const TTLogic::Vec2& P : Wall->WayBehind(Maze, TT::ToVec2(Here), TT::ToVec2(There)))
			{
				PathPoints.Add(TT::ToVector(P, Here.Z));
			}
		}
		else
		{
			SetPathTo(M->CellWorld(Best));
		}
		bWantsAimPose = false;
	}
	if (Now() > HideUntil)
	{
		bHides = false;
		SetLow(false);
		RoundsInMag = TTWeapons::Spec(GetSpec().Gun).MagSize;
		RepathTimer = 0.f;
		PathPoints.Reset();
		return false;
	}
	// The last steps are exact: otherwise the shoulder looks out.
	const bool bThere = FollowPath(DeltaSeconds);
	if (bThere && bHidesLow && !IsLow() && !PathPoints.IsEmpty() && FVector::Dist2D(GetActorLocation(), PathPoints.Last()) > 25.0)
	{
		MoveTowards(PathPoints.Last(), DeltaSeconds);
	}
	else if (bThere)
	{
		SetLow(bHidesLow);
		FaceTowards(There, DeltaSeconds);
		HideUntil = FMath::Min(HideUntil, Now() + static_cast<float>(TTMind::CoverSeconds));
	}
	return true;
}

void ATTRobber::OnStrike()
{
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(TEXT("S_Slash"), GetActorLocation(), 0.8f);
	}
}

void ATTRobber::Reload()
{
	const TTWeapons::WeaponSpec& WSpec = TTWeapons::Spec(GetSpec().Gun);
	RoundsInMag = WSpec.MagSize;
	BurstLeft = 0;
	const float Seconds = static_cast<float>(WSpec.ReloadSeconds * FMath::Max(0.6, Skill.Cadence));
	NextShotTime = Now() + Seconds;
	PlayAction(ETTAction::Reload, Seconds);
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(ATTEffects::ReloadOf(GetSpec().Gun), GetActorLocation(), 0.5f);
	}
}

void ATTRobber::Land()
{
	APawn* Target = BlowAt.Get();
	BlowTime = -1.f;
	const ATTHumanBase* Body = Cast<ATTHumanBase>(Target);
	// Hands do not reach into a car.
	if (bDead || !Target || (Body ? Body->IsDead() : IsZombie()) || ReachTo(Target) > TTWeapons::Spec(GetSpec().Gun).Range + TTMind::Lunge || !TTGlass::Spots(this, Target))
	{
		return;
	}
	FHitResult Hit;
	Hit.ImpactPoint = Target->GetActorLocation();
	UGameplayStatics::ApplyPointDamage(Target, BlowDamage, GetActorForwardVector(), Hit, GetController(), this, UDamageType::StaticClass());
}

void ATTRobber::Attack(APawn* Target, float Distance, const FVector* At)
{
	const TTWeapons::RobberSpec& RSpec = GetSpec();
	const TTWeapons::WeaponSpec& WSpec = TTWeapons::Spec(RSpec.Gun);
	UWorld* World = GetWorld();
	const float Damage = static_cast<float>(WSpec.Damage * RSpec.DamageScale * Skill.Damage);
	const TTMind::Hand& H = GetHand();

	if (WSpec.MagSize == 0)
	{
		// Melee.
		if (Distance <= WSpec.Range)
		{
			NextShotTime = Now() + static_cast<float>(FMath::Max(H.Raise + 0.25, WSpec.Interval * Skill.Cadence));
			PlayAction(ETTAction::Strike, 0.8f);
			OnStrike();
			BlowAt = Target;
			BlowDamage = Damage * static_cast<float>(H.Blow);
			BlowTime = Now() + static_cast<float>(H.Raise);
		}
		return;
	}

	if (RoundsInMag <= 0)
	{
		Reload();
		return;
	}
	if (Kind.Aims(At ? *At : TTGlass::Aim(this, Target).To))
	{
		return; // first a beam
	}
	--RoundsInMag;
	if (BurstLeft <= 0)
	{
		BurstLeft = BurstSize = TTMind::BurstFor(H, WSpec, Distance / GetFireRange());
	}
	const int32 Shot = BurstSize - BurstLeft--;
	NextShotTime = Now() + static_cast<float>(TTMind::NextRound(WSpec, Skill.Cadence, BurstSize, BurstLeft, FMath::FRandRange(0.8f, 1.3f)));

	const FVector Grip = GetActorLocation() + (GetActorForwardVector() * 55.0 + FVector(0.0, 0.0, 40.0)) * GetActorScale3D().Z;
	const TTGlass::FAim Line = At ? TTGlass::FAim{Grip, *At} : TTGlass::Aim(this, Target);
	const FVector Muzzle = Line.From;
	// Like a hand: behind somebody who changes direction, wide at first, surer after a moment.
	const TTLogic::Vec2 Off = At ? TTLogic::Vec2() : TTMind::Beside(H, Reads, TT::ToVec2(Target->GetVelocity()));
	const double Wander = Kind.IsSure() ? 0.25 : TTMind::WanderFor(H, RSpec.Accuracy * Skill.Accuracy, SeenSince >= 0.f ? Now() - SeenSince : 1.0, Shot, GetVelocity().Size2D());
	FRotator Aim = (Line.To + FVector(Off.X, Off.Y, 0.0) - Muzzle).Rotation();
	Aim.Yaw += Wander * NormalDice();
	Aim.Pitch += TTMind::Upright * Wander * NormalDice();
	const double Wide = WSpec.Pellets > 1 ? 0.5 * WSpec.SpreadDeg : 0.0;
	ATTEffects* FX = ATTEffects::Get(this);
	ShowShot();
	if (FX)
	{
		static const TCHAR* Shots[] = {TEXT("S_Pistol"), TEXT("S_SMG"), TEXT("S_Shotgun"), TEXT("S_Rifle")};
		FX->Play(RSpec.Gun == TTWeapons::Weapon::Sniper ? TEXT("S_Sniper") : Shots[FMath::Clamp(static_cast<int32>(RSpec.Gun), 0, 3)], Muzzle, 0.75f, 0.92f);
	}
	Cry(TEXT("Fire"), static_cast<float>(TTCalls::FireShare));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTRobberShot), false, this);
	for (int32 P = 0; P < WSpec.Pellets; ++P)
	{
		const FVector Dir = FRotator(Aim.Pitch + Wide * NormalDice(), Aim.Yaw + Wide * NormalDice(), 0.0).Vector();
		const FVector End = Muzzle + Dir * static_cast<float>(WSpec.Range);
		FHitResult Hit;
		const bool bHit = TTGlass::Shot(this, Hit, Muzzle, End, Params);
		if (FX)
		{
			FX->Tracer(GetMuzzleLocation(), bHit ? FVector(Hit.ImpactPoint) : End, FLinearColor(3.f, 0.4f, 0.2f));
			if (bHit)
			{
				FX->Hit(Hit, Hit.GetActor() && Hit.GetActor()->IsA<ATTPlayerCharacter>());
			}
		}
		if (ATTBreach* Breach = bHit ? ATTBreach::Get(this) : nullptr)
		{
			Breach->Struck(Hit, Dir, RSpec.Gun, Damage, TTBreach::Others);
		}
		if (bHit && Hit.GetActor() && !Hit.GetActor()->IsA<ATTRobber>())
		{
			UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, Dir, Hit, GetController(), this, UDamageType::StaticClass());
		}
	}
}

// ---------------------------------------------------------------------------------------------

float ATTRobber::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// No friendly fire inside the crew.
	if (DamageCauser && DamageCauser->IsA<ATTRobber>())
	{
		return 0.f;
	}
	if (!bDead && Kind.HasShield())
	{
		const APawn* Shooter = EventInstigator ? EventInstigator->GetPawn() : nullptr;
		const FVector From = DamageEvent.IsOfType(FPointDamageEvent::ClassID) ? -FVector(static_cast<const FPointDamageEvent&>(DamageEvent).ShotDirection)
			: DamageCauser || Shooter ? ((DamageCauser ? DamageCauser->GetActorLocation() : Shooter->GetActorLocation()) - GetActorLocation()).GetSafeNormal() : -GetActorForwardVector();
		DamageAmount = Kind.Through(DamageAmount, From);
		if (DamageAmount <= 0.f)
		{
			// Nothing got through, but now it knows.
			if (Shooter)
			{
				Alert(bTargetVisible ? Shooter->GetActorLocation() : About(Shooter->GetActorLocation()), true);
			}
			return 0.f;
		}
	}
	if (HoldsAt > 0.f)
	{
		DamageAmount = FMath::Min(DamageAmount, FMath::Max(0.f, Health - HoldsAt));
	}
	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void ATTRobber::OnDamaged(float Amount, AController* EventInstigator, AActor* DamageCauser, bool bKilled)
{
	if (bKilled)
	{
		return;
	}
	Cry(TEXT("Hurt"), static_cast<float>(TTCalls::HurtShare));
	if (ATTMazeMission* M = Mission.Get())
	{
		M->OnRobberHurt(this);
	}
	const APawn* Shooter = EventInstigator ? EventInstigator->GetPawn() : nullptr;
	const FVector From = Shooter ? Shooter->GetActorLocation() : GetActorLocation();
	const bool bFromHouse = Shooter && Shooter->IsPlayerControlled() && Prowl.Struck(From);
	if (Heist.IsValid() && Shooter && Shooter->IsPlayerControlled())
	{
		ShooterKnownUntil = bFromHouse ? ShooterKnownUntil : Now() + 6.f;
		SightTimer = 0.f;
	}
	Alert(bTargetVisible || !Shooter ? From : About(From), true);
}

void ATTRobber::Die(AController* Killer)
{
	if (bDead)
	{
		return;
	}
	Super::Die(Killer);
	State = ETTRobberState::Dead;
	bWantsAimPose = false;
	Gun->SetVisibility(false);
	UpdateLights();
	OnSwitchedOff();
	Kind.Fall();
	if (ATTFolk* Folk = Killer && Killer->IsPlayerController() ? ATTFolk::Get(this) : nullptr)
	{
		Folk->Earn(TTFolk::ForMachine, true);
		ATTStoryDirector* Story = ATTGameMode::Get(this)->Story;
		Story->Note(&TTLesson::Deeds::Beaten);
		Story->Count(IsRival() ? TTFeat::Count::Rivals : IsA<ATTZombie>() ? TTFeat::Count::Zombies : TTFeat::Count::Machines);
		Story->Count(TTFeat::Count::Guards, IsGuard() && !IsA<ATTZombie>() ? 1 : 0);
		Story->Count(TTFeat::Count::Specials, !IsRival() && Type >= TTWeapons::RobberType::Sniper ? 1 : 0);
		Story->Count(TTFeat::Count::Far, Killer->GetPawn() && FVector::Dist(Killer->GetPawn()->GetActorLocation(), GetActorLocation()) >= TTFeat::FarShot ? 1 : 0);
	}
	// Nothing is left lying around: the torch sends the machine back to its own time.
	GetWorldTimerManager().SetTimer(SendHomeTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			FX->TimeBurst(GetActorLocation() - FVector(0.f, 0.f, 45.f * GetActorScale3D().Z));
			FX->Play(TEXT("S_SendHome"), GetActorLocation(), 0.8f);
		}
		SetActorHiddenInGame(true);
	}), 1.6f, false);
	SetLifeSpan(6.f);

	DropLoot();
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story && IsGuard())
	{
		GM->Story->OnGuard(true);
	}
	if (ATTMazeMission* M = Mission.Get())
	{
		M->OnRobberKilled(this);
	}
	if (AController* C = GetController())
	{
		C->UnPossess();
		C->Destroy();
	}
}

void ATTRobber::OnSeen()
{
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(TEXT("S_BotAlert"), GetActorLocation(), 0.6f, FMath::FRandRange(0.9f, 1.1f));
	}
	Cry(TEXT("Seen"));
}

void ATTRobber::OnLost()
{
	Cry(TEXT("Lost"));
}

void ATTRobber::OnSwitchedOff()
{
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(TEXT("S_BotDown"), GetActorLocation(), 0.8f, FMath::FRandRange(0.9f, 1.1f));
		// Its own last words, or those of another machine that saw it.
		if (HasKin() && FMath::FRand() < TTCalls::KinShare)
		{
			for (TActorIterator<ATTRobber> It(GetWorld()); It; ++It)
			{
				if (*It != this && !It->IsDead() && It->HasKin() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < TTCalls::KinRange)
				{
					It->Cry(TEXT("Kin"));
					break;
				}
			}
		}
		Cry(TEXT("Down"));
		FX->Impact(GetActorLocation() + FVector(0.f, 0.f, 30.f), GetActorForwardVector(), false);
	}
}

/** Ammo for its gun (which also unlocks it), or a medkit. */
void ATTRobber::DropLoot()
{
	const TTWeapons::Weapon W = GetSpec().Gun;
	const FVector Drop = GetActorLocation() + FVector(0.f, 0.f, 50.f - 90.f * GetActorScale3D().Z);
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->MaybeDropClothes(Drop + FVector(-90.f, 0.f, 0.f));
	}
	if (W == TTWeapons::Weapon::Knife)
	{
		ATTPickup::SpawnPickup(GetWorld(), Drop, ETTPickupKind::Health, W, 40, 120.f);
	}
	else if (W == TTWeapons::Weapon::Pistol)
	{
		// Its rounds are of no use, the pistol never runs out: something for the next weapon, once the player has it.
		const ATTGameMode* GM = ATTGameMode::Get(this);
		const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
		if (Player && Player->OwnsWeapon(TTWeapons::Weapon::SMG))
		{
			ATTPickup::SpawnPickup(GetWorld(), Drop, ETTPickupKind::Ammo, TTWeapons::Weapon::SMG, 15, 120.f);
		}
	}
	else
	{
		const int32 Rounds = TTWeapons::Spec(W).MagSize * (Type == TTWeapons::RobberType::Boss ? 3 : 1);
		ATTPickup::SpawnPickup(GetWorld(), Drop, ETTPickupKind::Ammo, W, Rounds, 120.f);
		if (Type == TTWeapons::RobberType::Boss)
		{
			ATTPickup::SpawnPickup(GetWorld(), Drop + FVector(90.f, 0.f, 0.f), ETTPickupKind::Health, W, 60, 120.f);
			ATTPickup::SpawnPickup(GetWorld(), Drop + FVector(0.f, -90.f, 0.f), ETTPickupKind::Ammo, TTWeapons::Weapon::Bazooka, 1, 120.f);
		}
	}
}
