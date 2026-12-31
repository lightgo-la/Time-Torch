#include "TTHeistQuest.h"

#include "Engine/World.h"
#include "TimeTorch.h"
#include "TTEffects.h"
#include "TTErrands.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTMazeMission.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTPoliceOfficer.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTTrafficManager.h"
#include "TTWantedSystem.h"

ATTHeistQuest::ATTHeistQuest()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ATTHeistQuest::BeginPlay()
{
	Super::BeginPlay();
	Quest.Shuffle(static_cast<uint32>(FMath::Rand()));
}

void ATTHeistQuest::OnVaultSecured()
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (bEnabled && !bHosted && GM && GM->Story && !GM->Story->IsExplorer() && !GM->Story->IsCityEmpty() && GM->Story->GetLesson() >= TTStory::Lesson::LeaveCar)
	{
		Quest.VaultSecured();
	}
}

int32 ATTHeistQuest::GetMachinesLeft() const
{
	int32 N = 0;
	for (const TWeakObjectPtr<ATTRobber>& M : Machines)
	{
		N += M.IsValid() && !M->IsDead() ? 1 : 0;
	}
	return N;
}

bool ATTHeistQuest::Excuses(TTLogic::Crime Crime, const FVector& Where) const
{
	if (const ATTTale* Tale = bHosted ? ATTTale::Get(this) : nullptr)
	{
		return Tale->Excuses(Crime, Where);
	}
	return (Quest.Now != TTQuest::Phase::Quiet || GetWorld()->GetTimeSeconds() < ExcusedUntil) && FVector::Dist2D(Where, Spot) < TTQuest::ExcuseRange
		&& (Crime == TTLogic::Crime::ShotsFired || Crime == TTLogic::Crime::Assault || Crime == TTLogic::Crime::CopAssault);
}

bool ATTHeistQuest::IsFree() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!bEnabled || !Pawn || (GM->Errands && GM->Errands->IsBusy()) || !GM->Story || !GM->Story->HasStarted() || !GM->Mission || !GM->Wanted || GM->Wanted->GetWantedLevel() > 0)
	{
		return false;
	}
	const ETTMissionState State = GM->Mission->GetState();
	// Not on the ground in front of the maze, except between two vaults (the gate is where the player comes out), not over the result, and only after the player has learned to drive. A question that was asked may be talked about.
	return (State == ETTMissionState::GoToMaze || State == ETTMissionState::Complete)
		&& (Quest.bBetween || Pawn->GetActorLocation().X < TTLogic::HalfExtent + TTLogic::RoadWidth) && !GM->Story->GetResult()
		&& GM->Story->GetLesson() >= TTStory::Lesson::LeaveCar && !GM->Story->IsPractice() && (IsOffered() || !GM->Story->GetLine());
}

void ATTHeistQuest::Answer(bool bYes)
{
	if (!IsOffered())
	{
		return;
	}
	Finish(Quest.Answer(bYes));
	if (IsActive())
	{
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			GM->ShowMessage(TEXT("HELP THE POLICE - STOP THE MACHINES"), 3.f, FLinearColor(0.45f, 0.65f, 1.f));
		}
	}
}

void ATTHeistQuest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Player || !Pawn || !GM->Story)
	{
		return;
	}
	if (bHosted)
	{
		return; // see TTTale.cpp
	}
	if (SingleDone)
	{
		if (GetMachinesLeft() == 0)
		{
			const TFunction<void()> Done = MoveTemp(SingleDone);
			SingleDone = nullptr;
			Quest.Leave();
			SendAway();
			Done();
		}
		return; // whether the player is still there is up to the job
	}
	if (GM->Story->IsExplorer() || GM->Story->IsCityEmpty() || Player->IsDead() || GM->IsPlayerRespawning() || (GM->Mission && GM->Mission->IsInMaze(Pawn->GetActorLocation(), Quest.bBetween ? 0.f : 400.f)))
	{
		Finish(Quest.Leave());
		return;
	}
	if (GM->Mission && GM->Mission->GetState() != ETTMissionState::GoToMaze && GM->Mission->GetState() != ETTMissionState::Complete)
	{
		Quest.bBetween = false; // the next vault has begun
	}
	const TTQuest::Event Event = Quest.Update(DeltaSeconds, IsFree(), GetMachinesLeft());
	if (Event == TTQuest::Event::Offered)
	{
		Begin();
	}
	else
	{
		Finish(Event);
	}
	if (Quest.Now == TTQuest::Phase::Quiet)
	{
		return;
	}
	bool bHit = false;
	for (const TWeakObjectPtr<ATTRobber>& M : Machines)
	{
		bHit |= !M.IsValid() || M->IsDead() || M->GetHealth() < M->GetMaxHealth();
	}
	if (bHit)
	{
		Answer(true); // who shoots at them has answered
	}
	if (IsActive() && !bFiring && (bHit || FVector::Dist2D(Pawn->GetActorLocation(), Spot) < TTQuest::FightRange))
	{
		bFiring = true;
		if (GM->Traffic)
		{
			GM->Traffic->PanicAround(Spot, 3000.f);
		}
		for (const TWeakObjectPtr<ATTRobber>& M : Machines)
		{
			if (M.IsValid())
			{
				M->OpenFire();
			}
		}
	}
}

void ATTHeistQuest::Begin()
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	TTQuest::Spot Place;
	if (!Pawn || !TTQuest::FindSpot(TT::ToVec2(Pawn->GetActorLocation()), static_cast<uint32>(FMath::Rand()), Place))
	{
		Quest.Leave();
		return;
	}
	bFiring = false;
	Machines.Reset();
	Officers.Reset();
	Spot = TT::ToVector(Place.At, TTLogic::SidewalkHeight + 96.0);
	Along = FVector(Place.Along.X, Place.Along.Y, 0.0);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ATTEffects* FX = ATTEffects::Get(this);
	const std::vector<TTWeapons::RobberType> Crew = TTQuest::CrewFor(GM->Story->GetVault(), static_cast<uint32>(FMath::Rand()));
	const int32 Level = GM->Mission ? GM->Mission->GetLevel() : TTStory::NormalLevel;
	for (size_t K = 0; K < Crew.size(); ++K)
	{
		const FVector At = Spot + Along * ((static_cast<double>(K) - (static_cast<double>(Crew.size()) - 1.0) * 0.5) * 220.0);
		if (ATTRobber* M = GetWorld()->SpawnActor<ATTRobber>(ATTRobber::StaticClass(), At, (K % 2 ? -Along : Along).Rotation(), Params))
		{
			M->SetupInCity(Crew[K], this, TTStory::ForVault(GM->Story->GetVault(), Level), static_cast<int32>(K));
			Machines.Add(M);
			if (FX)
			{
				FX->TimeBurst(At - FVector(0.f, 0.f, 90.f)); // they come as they go: through time
			}
		}
	}
	for (int32 K = 0; K < TTQuest::Officers; ++K)
	{
		const FVector Side = K ? -Along : Along;
		if (ATTPoliceOfficer* Officer = GetWorld()->SpawnActor<ATTPoliceOfficer>(ATTPoliceOfficer::StaticClass(), Spot + Side * 1400.0, (-Side).Rotation(), Params))
		{
			Officer->JoinHeist(this);
			Officers.Add(Officer);
			if (GM->Wanted)
			{
				GM->Wanted->AdoptOfficer(Officer);
			}
		}
	}
	GM->Story->Say(TTStory::Moment::Heist);
	UE_LOG(LogTimeTorch, Log, TEXT("Robbery: %d machines at %s"), Machines.Num(), *Spot.ToCompactString());
}

void ATTHeistQuest::Single(const FVector& Where, TFunction<void()> OnDone)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	Finish(Quest.Leave());
	Quest.Now = TTQuest::Phase::Active;
	Spot = Where;
	Along = FVector::ForwardVector;
	bFiring = true;
	SingleDone = MoveTemp(OnDone);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const TTWeapons::RobberType Type = TTQuest::CrewFor(GM->Story->GetVault(), static_cast<uint32>(FMath::Rand()))[1];
	if (ATTRobber* M = GetWorld()->SpawnActor<ATTRobber>(ATTRobber::StaticClass(), Where, (Pawn->GetActorLocation() - Where).GetSafeNormal2D().Rotation(), Params))
	{
		M->SetupInCity(Type, this, TTStory::ForVault(GM->Story->GetVault(), GM->Mission ? GM->Mission->GetLevel() : TTStory::NormalLevel), 0);
		M->OpenFire();
		Machines.Add(M);
	}
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->TimeBurst(Where - FVector(0.f, 0.f, 90.f));
	}
}

void ATTHeistQuest::EndSingle()
{
	if (SingleDone)
	{
		SingleDone = nullptr;
		Quest.Leave();
		SendAway();
	}
}

void ATTHeistQuest::Host(bool bOn)
{
	Finish(Quest.Leave());
	SingleDone = nullptr;
	SendAway();
	bHosted = bFiring = bOn;
}

ATTRobber* ATTHeistQuest::Send(TTWeapons::RobberType Type, const FVector& Where, const TTStory::Difficulty& Skill, int32 Number)
{
	const APawn* Pawn = ATTGameMode::Get(this)->GetPlayerPawn();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ATTRobber* M = GetWorld()->SpawnActor<ATTRobber>(ATTRobber::StaticClass(), Where, (Pawn->GetActorLocation() - Where).GetSafeNormal2D().Rotation(), Params);
	if (M)
	{
		M->SetupInCity(Type, this, Skill, Number);
		M->OpenFire();
		Machines.Add(M);
	}
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->TimeBurst(Where - FVector(0.f, 0.f, 90.f));
	}
	return M;
}

void ATTHeistQuest::SendAway()
{
	for (const TWeakObjectPtr<ATTRobber>& M : Machines)
	{
		if (M.IsValid() && !M->IsDead())
		{
			if (ATTEffects* FX = ATTEffects::Get(this))
			{
				FX->TimeBurst(M->GetActorLocation() - FVector(0.f, 0.f, 90.f));
				FX->Play(TEXT("S_SendHome"), M->GetActorLocation(), 0.8f);
			}
			M->Destroy();
		}
	}
	Machines.Reset();
	for (const TWeakObjectPtr<ATTPoliceOfficer>& O : Officers)
	{
		if (O.IsValid())
		{
			O->JoinHeist(nullptr); // back on patrol; the wanted system sends away who is too many
		}
	}
	Officers.Reset();
	bFiring = bHosted;
	ExcusedUntil = GetWorld()->GetTimeSeconds() + 5.0;
}

void ATTHeistQuest::Finish(TTQuest::Event Event)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	if (Event == TTQuest::Event::None || !GM)
	{
		return;
	}
	SendAway();
	if (Event == TTQuest::Event::Won)
	{
		if (ATTPlayerCharacter* Player = GM->GetPlayerCharacter())
		{
			Player->Resupply();
		}
		if (GM->Story) // the loot: something to put on, beside what the machines have dropped
		{
			ATTPickup::SpawnClothes(GetWorld(), Spot + Along * 55.0 - FVector(0.0, 0.0, 46.0), GM->Story->ChooseItem(), 120.f);
		}
		if (GM->Folk)
		{
			GM->Folk->Earn(TTFolk::ForRobbery, true);
		}
		GM->ShowMessage(FString::Printf(TEXT("ROBBERY STOPPED: +$%d, HEALTH, TORCH AND AMMO"), TTFolk::ForRobbery), 3.5f, FLinearColor(0.5f, 1.f, 0.5f));
		if (GM->Story)
		{
			GM->Story->OnHeistWon();
		}
	}
	else if (Event == TTQuest::Event::Lost)
	{
		if (!GM->IsPlayerRespawning())
		{
			GM->ShowMessage(TEXT("THE ROBBERS ESCAPED"), 3.f, FLinearColor(1.f, 0.45f, 0.3f));
		}
		if (GM->Story)
		{
			GM->Story->Say(TTStory::Moment::HeistLost);
		}
	}
}
