#include "TTWantedSystem.h"

#include "Engine/World.h"
#include "TimeTorch.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTPoliceOfficer.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTrafficManager.h"
#include "TTVehicle.h"

ATTWantedSystem::ATTWantedSystem()
{
	PrimaryActorTick.bCanEverTick = true;
}

float ATTWantedSystem::Now() const
{
	return GetWorld()->GetTimeSeconds();
}

bool ATTWantedSystem::IsEvading() const
{
	return Level > 0 && Now() - LastSeenTime > 1.5f;
}

float ATTWantedSystem::GetEvadeFraction() const
{
	if (Level <= 0)
	{
		return 0.f;
	}
	return FMath::Clamp(static_cast<float>((Now() - LastSeenTime) / TTLogic::EvadeSeconds(Level)), 0.f, 1.f);
}

void ATTWantedSystem::AdoptOfficer(ATTPoliceOfficer* Officer)
{
	if (!Officer)
	{
		return;
	}
	Officers.AddUnique(Officer);
	Officer->SetEngaged(Level > 0);
}

bool ATTWantedSystem::IsWitnessed(const FVector& Where) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (GM && GM->Traffic && GM->Traffic->CountWitnesses(Where, WitnessRange) > 0)
	{
		return true;
	}
	const float R2 = SightRange * SightRange;
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		if (W.IsValid() && !W->IsDead() && FVector::DistSquared(W->GetActorLocation(), Where) < R2)
		{
			return true;
		}
	}
	for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
	{
		if (W.IsValid() && W->HasAIDriver() && FVector::DistSquared(W->GetActorLocation(), Where) < R2)
		{
			return true;
		}
	}
	return false;
}

void ATTWantedSystem::ReportCrime(TTLogic::Crime Crime, const FVector& Where)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	if (!GM || GM->IsPlayerRespawning() || (GM->Story && (GM->Story->IsExplorer() || GM->Story->IsCityEmpty())))
	{
		return;
	}
	// The walled maze is a lawless zone: nobody outside sees or reports what happens in it.
	if (GM->Mission && GM->Mission->IsInMaze(Where, 300.f))
	{
		return;
	}
	if (GM->Heist && GM->Heist->Excuses(Crime, Where))
	{
		return;
	}
	const bool bWitnessed = IsWitnessed(Where);
	const int32 NewLevel = TTLogic::ApplyCrime(Level, Crime, bWitnessed);
	if (NewLevel > Level)
	{
		SetLevel(NewLevel);
		LastSeenTime = Now();
	}
	else if (Level > 0 && bWitnessed)
	{
		// A fresh, witnessed crime gives your position away again.
		LastSeenTime = Now();
	}
}

void ATTWantedSystem::SetLevel(int32 NewLevel)
{
	NewLevel = FMath::Clamp(NewLevel, 0, TTLogic::MaxWanted);
	if (NewLevel == Level)
	{
		return;
	}
	const bool bRaised = NewLevel > Level;
	Level = NewLevel;
	if (Level == 0)
	{
		return;
	}
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		if (W.IsValid())
		{
			W->SetEngaged(true);
		}
	}
	for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
	{
		if (W.IsValid() && W->HasAIDriver())
		{
			W->SetDriveMode(ETTDriveMode::Pursuit);
		}
	}
	if (bRaised)
	{
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			GM->ShowMessage(FString::Printf(TEXT("WANTED LEVEL %d"), Level), 2.5f, FLinearColor(1.f, 0.35f, 0.2f));
			if (GM->Effects)
			{
				GM->Effects->Play2D(TEXT("S_Alarm"), 0.4f);
			}
			if (GM->Story)
			{
				GM->Story->OnWanted();
			}
		}
		SpawnTimer = 0.f;
	}
}

void ATTWantedSystem::OfficerSays(const TCHAR* Group) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Player = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Player || !GM->Effects)
	{
		return;
	}
	const ATTPoliceOfficer* Best = nullptr;
	double Least = TNumericLimits<double>::Max();
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		const double Far = W.IsValid() && !W->IsDead() ? FVector::DistSquared(W->GetActorLocation(), Player->GetActorLocation()) : Least;
		if (Far < Least)
		{
			Least = Far;
			Best = W.Get();
		}
	}
	if (Best)
	{
		GM->Effects->Call(Group, Best->GetActorLocation());
	}
}

void ATTWantedSystem::Clear(bool bAnnounce)
{
	const bool bHadLevel = Level > 0;
	Level = 0;
	ArrestTimer = 0.0;
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		if (W.IsValid())
		{
			W->SetEngaged(false);
		}
	}
	for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
	{
		if (W.IsValid())
		{
			W->bOfficerDeployed = false; // the next chase brings somebody again
			if (W->HasAIDriver())
			{
				W->SetDriveMode(ETTDriveMode::Patrol);
			}
		}
	}
	if (bAnnounce && bHadLevel)
	{
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			GM->ShowMessage(TEXT("You lost the police"), 2.5f, FLinearColor(0.5f, 1.f, 0.5f));
			OfficerSays(TEXT("P_Lost"));
		}
	}
}

void ATTWantedSystem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Officers.RemoveAll([](const TWeakObjectPtr<ATTPoliceOfficer>& W) { return !W.IsValid() || W->IsDead(); });
	PoliceCars.RemoveAll([](const TWeakObjectPtr<ATTVehicle>& W) { return !W.IsValid(); });

	ATTGameMode* GM = ATTGameMode::Get(this);
	if (!GM || GM->IsPlayerRespawning())
	{
		ArrestTimer = 0.0;
		return;
	}

	if (Level > 0 && GM->Story && GM->Story->IsExplorer())
	{
		Clear(false); // no chases there, not even one that has begun
	}
	if (GM->Story && GM->Story->IsCityEmpty())
	{
		// Nobody is on duty any more.
		if (Level > 0)
		{
			Clear(false);
		}
		for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
		{
			W->Destroy();
		}
		for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
		{
			if (!W->HasPlayerDriver())
			{
				W->Destroy();
			}
		}
		Officers.Reset();
		PoliceCars.Reset();
		return;
	}
	if (Level > 0)
	{
		UpdateSight();
		if (Now() - LastSeenTime > TTLogic::EvadeSeconds(Level))
		{
			Clear(true);
		}
		else
		{
			UpdateArrest(DeltaSeconds);
			DeployOfficers();
		}
	}
	MaintainForce(DeltaSeconds);
}

bool ATTWantedSystem::CarCanSee(const ATTVehicle* Car, const AActor* Target) const
{
	if (!Car || !Target || !Car->HasAIDriver())
	{
		return false;
	}
	if (FVector::DistSquared(Car->GetActorLocation(), Target->GetActorLocation()) > SightRange * SightRange)
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPoliceCarSight), false, Car);
	Params.AddIgnoredActor(Target);
	return !GetWorld()->LineTraceSingleByObjectType(Hit, Car->GetActorLocation() + FVector(0, 0, 90),
		Target->GetActorLocation() + FVector(0, 0, 40), TT::StaticObjects(), Params);
}

void ATTWantedSystem::UpdateSight()
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Target)
	{
		return;
	}
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		if (W.IsValid() && W->CanSee(Target, SightRange))
		{
			LastSeenTime = Now();
			return;
		}
	}
	for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
	{
		if (CarCanSee(W.Get(), Target))
		{
			LastSeenTime = Now();
			return;
		}
	}
}

void ATTWantedSystem::UpdateArrest(float DeltaSeconds)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Player || !Target || Player->IsDead())
	{
		ArrestTimer = 0.0;
		return;
	}
	const bool bInVehicle = Player->IsInVehicle();
	const float Speed = Target->GetVelocity().Size();
	const bool bSlow = bInVehicle ? Speed < 120.f : Speed < 200.f;
	const float Reach = static_cast<float>(TTLogic::ArrestRadius) + (bInVehicle ? 170.f : 0.f);

	bool bOfficerClose = false;
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		if (W.IsValid() && W->IsEngaged() &&
			FVector::Dist2D(W->GetActorLocation(), Target->GetActorLocation()) < Reach &&
			FMath::Abs(W->GetActorLocation().Z - Target->GetActorLocation().Z) < 220.f)
		{
			bOfficerClose = true;
			break;
		}
	}
	if (bOfficerClose && bSlow)
	{
		ArrestTimer += DeltaSeconds;
		if (ArrestTimer >= TTLogic::ArrestSeconds)
		{
			ArrestTimer = 0.0;
			OfficerSays(TEXT("P_Got"));
			if (GM->Effects)
			{
				GM->Effects->Play2D(TEXT("S_Cuffs"), 0.8f);
			}
			GM->OnPlayerArrested(Player);
		}
	}
	else
	{
		ArrestTimer = FMath::Max(0.0, ArrestTimer - DeltaSeconds * 2.0);
	}
}

void ATTWantedSystem::DeployOfficers()
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Target || !GM->Traffic)
	{
		return;
	}
	const bool bPlayerOnFoot = Cast<ATTVehicle>(Target) == nullptr;
	const TTLogic::PoliceQuota Quota = TTLogic::QuotaFor(Level);
	for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
	{
		ATTVehicle* Car = W.Get();
		if (!Car || Car->bOfficerDeployed || !Car->HasAIDriver() || !bPlayerOnFoot)
		{
			continue;
		}
		if (Officers.Num() >= FMath::Max(PatrolOfficers, Quota.Officers) + 4)
		{
			return;
		}
		if (FVector::Dist2D(Car->GetActorLocation(), Target->GetActorLocation()) < 1600.f && FMath::Abs(Car->GetForwardSpeed()) < 250.f)
		{
			// An officer jumps out of the stopped car (the car keeps its driver).
			Car->bOfficerDeployed = true;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			ATTPoliceOfficer* Officer = GetWorld()->SpawnActor<ATTPoliceOfficer>(ATTPoliceOfficer::StaticClass(),
				Car->GetExitLocation(false) + FVector(0, 0, 60), Car->GetActorRotation(), Params);
			if (Officer)
			{
				int32 BI = 0, BJ = 0;
				TTLogic::BlockOf(TT::ToVec2(Officer->GetActorLocation()), BI, BJ);
				Officer->InitWalk(BI, BJ, 0, true);
				AdoptOfficer(Officer);
			}
		}
	}
}

std::vector<int> ATTWantedSystem::CountByQuarter() const
{
	std::vector<int> Counts(TTLogic::Quarters, 0);
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		if (W.IsValid() && !W->IsAtHeist())
		{
			int32 BI = 0, BJ = 0;
			TTLogic::BlockOf(TT::ToVec2(W->GetActorLocation()), BI, BJ);
			++Counts[TTLogic::QuarterOf(BI, BJ)];
		}
	}
	return Counts;
}

void ATTWantedSystem::MaintainForce(float DeltaSeconds)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	if (!GM || !GM->Traffic)
	{
		return;
	}
	const APawn* Target = GM->GetPlayerPawn();
	const FVector P = Target ? Target->GetActorLocation() : FVector::ZeroVector;
	const TTLogic::PoliceQuota Quota = TTLogic::QuotaFor(Level);
	const int32 OfficerTarget = FMath::Max(PatrolOfficers, Quota.Officers);
	const int32 CarTarget = Quota.Cars;

	int32 OnPatrol = 0;
	for (const int N : CountByQuarter())
	{
		OnPatrol += N;
	}

	// Calm down: send extra units away once they are out of sight, also when a quarter has more than its share.
	if (Level == 0)
	{
		const bool bTooMany = OnPatrol > OfficerTarget;
		const int32 Full = TTLogic::CrowdedArea(CountByQuarter(), bTooMany ? 1 : 2);
		for (int32 K = Officers.Num() - 1; K >= 0 && (bTooMany || Full >= 0); --K)
		{
			int32 BI = 0, BJ = 0;
			const FVector At = Officers[K]->GetActorLocation();
			TTLogic::BlockOf(TT::ToVec2(At), BI, BJ);
			if (!Officers[K]->IsAtHeist() && (Full < 0 || TTLogic::QuarterOf(BI, BJ) == Full) && FVector::Dist2D(At, P) > 6000.f && !GM->Traffic->CanPlayerSee(At))
			{
				Officers[K]->Destroy();
				Officers.RemoveAtSwap(K);
				return;
			}
		}
		int32 Driving = 0;
		for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
		{
			Driving += W.IsValid() && W->HasAIDriver() ? 1 : 0;
		}
		for (int32 K = PoliceCars.Num() - 1; K >= 0 && PoliceCars.Num() > CarTarget; --K)
		{
			// An empty one goes first or last, but it does not take the place of one that drives.
			ATTVehicle* Car = PoliceCars[K].Get();
			if (Car && !Car->HasPlayerDriver() && (!Car->HasAIDriver() || Driving > CarTarget) && FVector::Dist2D(Car->GetActorLocation(), P) > 6000.f && !GM->Traffic->CanPlayerSee(Car->GetActorLocation()))
			{
				Driving -= Car->HasAIDriver() ? 1 : 0;
				Car->Destroy();
				PoliceCars.RemoveAtSwap(K);
			}
		}
	}

	// Reinforcements arrive one unit at a time.
	SpawnTimer -= DeltaSeconds;
	if (SpawnTimer > 0.f)
	{
		return;
	}
	SpawnTimer = Level > 0 ? 1.5f : 1.f;

	int32 ActiveCars = 0;
	std::vector<int> CarQuarters(TTLogic::Quarters, 0);
	for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
	{
		if (W.IsValid() && W->HasAIDriver())
		{
			++ActiveCars;
			int32 BI = 0, BJ = 0;
			TTLogic::BlockOf(TT::ToVec2(W->GetActorLocation()), BI, BJ);
			++CarQuarters[TTLogic::QuarterOf(BI, BJ)];
		}
	}
	if (ActiveCars < CarTarget)
	{
		const float MinDist = Level > 0 ? 5000.f : 3000.f;
		const float MaxDist = Level > 0 ? 11000.f : 1e9f;
		if (ATTVehicle* Car = GM->Traffic->SpawnCarOnLane(true, Level > 0 ? ETTDriveMode::Pursuit : ETTDriveMode::Patrol, MinDist, MaxDist,
			Level > 0 ? -1 : TTLogic::EmptiestArea(CarQuarters, static_cast<uint32>(FMath::Rand()))))
		{
			PoliceCars.Add(Car);
		}
		return;
	}
	if (OnPatrol < OfficerTarget)
	{
		const float MinDist = Level > 0 ? 2500.f : 2000.f;
		const float MaxDist = Level > 0 ? 6000.f : 1e9f;
		if (ATTPedestrian* Ped = GM->Traffic->SpawnPedestrian(ATTPoliceOfficer::StaticClass(), MinDist, MaxDist, Level > 0 ? std::vector<int>() : CountByQuarter()))
		{
			AdoptOfficer(Cast<ATTPoliceOfficer>(Ped));
		}
	}
}

void ATTWantedSystem::GetPoliceLocations(TArray<FVector>& OutOfficers, TArray<FVector>& OutCars) const
{
	for (const TWeakObjectPtr<ATTPoliceOfficer>& W : Officers)
	{
		if (W.IsValid())
		{
			OutOfficers.Add(W->GetActorLocation());
		}
	}
	for (const TWeakObjectPtr<ATTVehicle>& W : PoliceCars)
	{
		if (W.IsValid())
		{
			OutCars.Add(W->GetActorLocation());
		}
	}
}
