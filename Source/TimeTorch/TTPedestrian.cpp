#include "TTPedestrian.h"
#include "TTVehicle.h"

#include "Algo/AnyOf.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TTCallLogic.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTShared.h"
#include "TTPlayerCharacter.h"
#include "TTStoryDirector.h"
#include "TTWantedSystem.h"

ATTPedestrian::ATTPedestrian()
{
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();

	// Cars pass through pedestrians (and report the hit) instead of stopping dead against a capsule.
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	Capsule->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
	Capsule->SetGenerateOverlapEvents(true);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = WalkSpeed;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 360.f, 0.f);
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 250.f;
}

void ATTPedestrian::InitWalk(int32 InBlockI, int32 InBlockJ, int32 StartCorner, bool bInClockwise)
{
	BlockI = FMath::Clamp(InBlockI, 0, TTLogic::Blocks - 1);
	BlockJ = FMath::Clamp(InBlockJ, 0, TTLogic::Blocks - 1);
	Corner = ((StartCorner % 4) + 4) % 4;
	bClockwise = bInClockwise;
	State = ETTPedState::Walk;
	StateTime = 0.f;
	SetTalking(FMath::FRand() < 0.2f ? 0.6f : 0.f); // some are on the phone
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed * FMath::FRandRange(0.85f, 1.15f);
}

void ATTPedestrian::Become(TTFolk::Role InJob, const TTFolk::Dress& Look)
{
	Job = InJob;
	if (const double Pace = TTFolk::CharacterOf(Job).Pace; Pace > 0.0)
	{
		WalkSpeed = static_cast<float>(Pace);
		GetCharacterMovement()->MaxWalkSpeed = WalkSpeed * FMath::FRandRange(0.85f, 1.15f);
	}
	Dress(Look);
}

void ATTPedestrian::BecomeBody(bool bWoman, uint32 Seed, int32 Own)
{
	BodyType = bWoman ? 1 : 0;
	OwnFace = Own;
	FaceSeed = Seed;
	DressBody();
}

void ATTPedestrian::Speaks(float Seconds)
{
	SetTalking(1.f);
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]() { SetTalking(0.f); }), FMath::Max(0.1f, Seconds), false);
}

FString ATTPedestrian::CallOf(const FString& Moment) const
{
	// In a fright some use words that anybody could shout.
	const std::string Voice = Moment == TEXT("Fear") && FMath::FRand() > TTCalls::OwnFear ? TTCalls::BySex("C_Fear", IsWoman()) : std::string();
	return Voice.empty() ? UTF8_TO_TCHAR(TTCalls::StreetVoice(Job, IsWoman()).c_str()) + Moment : FString(UTF8_TO_TCHAR(Voice.c_str()));
}

void ATTPedestrian::Shout(const TCHAR* Moment) const
{
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Call(CallOf(Moment), GetActorLocation());
	}
}

void ATTPedestrian::TickTalk(float DeltaSeconds)
{
	TalkLeft -= DeltaSeconds;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr)
	{
		const float Yaw = static_cast<float>((Player->GetActorLocation() - GetActorLocation()).Rotation().Yaw);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Yaw, 0.f), DeltaSeconds, 7.f));
	}
}

void ATTPedestrian::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead || IsDown() || IsRiding())
	{
		return;
	}
	if (TalkLeft > 0.f && State != ETTPedState::Flee)
	{
		TickTalk(DeltaSeconds);
		return;
	}
	StateTime += DeltaSeconds;
	switch (State)
	{
	case ETTPedState::Walk:
		TickWalk(DeltaSeconds);
		break;
	case ETTPedState::Idle:
		if (StateTime > 3.f)
		{
			State = ETTPedState::Walk;
			StateTime = 0.f;
		}
		break;
	case ETTPedState::Flee:
		TickFlee(DeltaSeconds);
		break;
	default:
		break;
	}
}

void ATTPedestrian::TickWalk(float DeltaSeconds)
{
	const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(BlockI, BlockJ);
	const FVector Target = TT::ToVector(Loop[Corner], GetActorLocation().Z);
	if (MoveTowards(Target, DeltaSeconds) < 90.f)
	{
		Corner = (Corner + (bClockwise ? 3 : 1)) % 4;
		if (FMath::FRand() < 0.15f)
		{
			State = ETTPedState::Idle;
			StateTime = 0.f;
		}
	}
}

void ATTPedestrian::TickFlee(float DeltaSeconds)
{
	if (StateTime > 8.f)
	{
		ResumeWalkingNearby();
		return;
	}
	FVector Away = GetActorLocation() - FleeFrom;
	Away.Z = 0.f;
	if (Away.IsNearlyZero())
	{
		Away = GetActorForwardVector();
	}
	MoveTowards(GetActorLocation() + Away.GetSafeNormal() * 500.f, DeltaSeconds);
}

void ATTPedestrian::Panic(const FVector& Source, float Seconds)
{
	if (bDead)
	{
		return;
	}
	if (const ATTEffects* FX = State != ETTPedState::Flee ? ATTEffects::Get(this) : nullptr)
	{
		Shout(FX->HasJustBurst(GetActorLocation()) ? TEXT("Boom") : TEXT("Fear"));
	}
	ScaredAt = State != ETTPedState::Flee ? static_cast<float>(GetWorld()->GetTimeSeconds()) : ScaredAt;
	FleeFrom = Source;
	TalkLeft = 0.f;
	State = ETTPedState::Flee;
	StateTime = 8.f - Seconds; // below 0 for a long fright
	SetTalking(1.f); // calls out
	GetCharacterMovement()->MaxWalkSpeed = RunSpeed * FMath::FRandRange(0.85f, 1.1f);
}

void ATTPedestrian::ResumeWalkingNearby()
{
	int32 BI = 0, BJ = 0;
	TTLogic::BlockOf(TT::ToVec2(GetActorLocation()), BI, BJ);
	const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(BI, BJ);
	int32 Closest = 0;
	double Best = 1e18;
	for (int32 K = 0; K < 4; ++K)
	{
		const double D = (Loop[K] - TT::ToVec2(GetActorLocation())).Length();
		if (D < Best)
		{
			Best = D;
			Closest = K;
		}
	}
	InitWalk(BI, BJ, Closest, FMath::RandBool());
}

float ATTPedestrian::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (ATTVehicle* On = GetRide())
	{
		On->EjectAIDriver(DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation()); // thrown off first
	}
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (GM && GM->Story && GM->Story->IsExplorer())
	{
		Panic(DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation(), 6.f);
		return 0.f;
	}
	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void ATTPedestrian::OnDamaged(float Amount, AController* EventInstigator, AActor* DamageCauser, bool bKilled)
{
	const bool bByPlayer = EventInstigator && EventInstigator->IsPlayerController();
	if (bByPlayer)
	{
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			if (GM->Wanted)
			{
				const bool bVehicle = DamageCauser && DamageCauser->IsA<APawn>() && !DamageCauser->IsA<ATTHumanBase>();
				const TTLogic::Crime C = (bVehicle && bKilled && CrimeFor(true) == TTLogic::Crime::Murder) ? TTLogic::Crime::HitPedestrian : CrimeFor(bKilled);
				GM->Wanted->ReportCrime(C, GetActorLocation());
			}
		}
	}
	FleeFrom = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation();
	Shout(bKilled ? TEXT("Down") : TEXT("Hurt"));
	if (!bKilled)
	{
		Panic(DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation(), 10.f);
	}
}

void ATTPedestrian::OnGotUp()
{
	Panic(FleeFrom, 10.f);
}

void ATTPedestrian::Die(AController* Killer)
{
	if (bDead)
	{
		return;
	}
	Super::Die(Killer);
	SetTalking(0.f);
	State = ETTPedState::Dead;
	SetLifeSpan(25.f);
	if (AController* C = GetController())
	{
		C->UnPossess();
		C->Destroy();
	}
}
