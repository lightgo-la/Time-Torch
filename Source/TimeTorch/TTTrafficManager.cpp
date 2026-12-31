#include "TTTrafficManager.h"
#include "TTGlass.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "TimeTorch.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTMapLogic.h"
#include "TTPedestrian.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TTPoliceOfficer.h"
#include "TTShared.h"
#include "TTMazeMission.h"
#include "TTProfile.h"
#include "TTStoryDirector.h"
#include "TTWantedSystem.h"
#include "TTZombie.h"
#include "TTZombieLogic.h"

ATTTrafficManager::ATTTrafficManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
}

void ATTTrafficManager::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(4242);
	SpawnParkedCarsNearStart();
	int32 SpawnedCars = 0;
	for (int32 K = 0; K < TrafficCars; ++K)
	{
		SpawnedCars += SpawnCarOnLane(false, ETTDriveMode::Traffic, 2000.f, 1e9f) ? 1 : 0;
	}
	int32 SpawnedPeds = 0;
	for (int32 K = 0; K < Pedestrians; ++K)
	{
		SpawnedPeds += SpawnPedestrian(ATTPedestrian::StaticClass(), 400.f, 1e9f) ? 1 : 0;
	}
	UE_LOG(LogTimeTorch, Log, TEXT("Traffic: %d cars, %d pedestrians spawned"), SpawnedCars, SpawnedPeds);
}

FVector ATTTrafficManager::PlayerLocation() const
{
	if (const ATTGameMode* GM = ATTGameMode::Get(this))
	{
		if (const APawn* P = GM->GetPlayerPawn())
		{
			return P->GetActorLocation();
		}
	}
	return FVector::ZeroVector;
}

bool ATTTrafficManager::IsNearPlayerView(const FVector& Location, float Radius) const
{
	return FVector::Dist2D(Location, PlayerLocation()) < Radius;
}

bool ATTTrafficManager::CanPlayerSee(const FVector& Location) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return false;
	}
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	const FVector To = Location + FVector(0.f, 0.f, 80.f) - Eye;
	// 90 degree camera plus room for the length of the car.
	if (To.Size2D() > 600.f && FVector::DotProduct(To.GetSafeNormal2D(), Look.Vector().GetSafeNormal2D()) < 0.5f)
	{
		return false;
	}
	return TTGlass::Sees(this, Eye, Location + FVector(0.f, 0.f, 80.f), FCollisionQueryParams(SCENE_QUERY_STAT(TTCarSeen), false));
}

FLinearColor ATTTrafficManager::RandomPaint()
{
	static const FLinearColor Palette[] = {
		FLinearColor(0.55f, 0.04f, 0.04f), FLinearColor(0.05f, 0.12f, 0.45f), FLinearColor(0.02f, 0.02f, 0.02f),
		FLinearColor(0.75f, 0.75f, 0.75f), FLinearColor(0.85f, 0.55f, 0.05f), FLinearColor(0.07f, 0.30f, 0.12f),
		FLinearColor(0.35f, 0.35f, 0.37f), FLinearColor(0.90f, 0.90f, 0.88f), FLinearColor(0.30f, 0.05f, 0.35f),
	};
	return Palette[Rng.RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Palette)) - 1)];
}

void ATTTrafficManager::RandomizeLook(ATTPedestrian* Ped)
{
	if (!Ped || Ped->IsA<ATTPoliceOfficer>())
	{
		return;
	}
	const FLinearColor Shirt = FLinearColor::MakeFromHSV8(static_cast<uint8>(Rng.RandRange(0, 255)), static_cast<uint8>(Rng.RandRange(60, 200)), static_cast<uint8>(Rng.RandRange(90, 230)));
	const FLinearColor Pants = FLinearColor::MakeFromHSV8(static_cast<uint8>(Rng.RandRange(0, 255)), static_cast<uint8>(Rng.RandRange(20, 120)), static_cast<uint8>(Rng.RandRange(30, 120)));
	const float SkinT = Rng.FRand();
	const FLinearColor Skin = FMath::Lerp(FLinearColor(0.68f, 0.46f, 0.34f), FLinearColor(0.17f, 0.09f, 0.05f), SkinT);
	Ped->SetOpenJacket(Rng.FRand() < 0.3f);
	Ped->SetBodyColors(Shirt, Pants, Skin);
	const TTFolk::Role Job = TTFolk::RoleOf(PassersBy++);
	Ped->Become(Job, TTFolk::CharacterOf(Job).Look);
}

ATTVehicle* ATTTrafficManager::SpawnCarAt(const FVector& Location, float Yaw, bool bPolice, int32 Model)
{
	if (const TTCar::Kind& K = TTCar::Of(Model); !bPolice && TTCar::IsLong(Model))
	{
		// The engine only looks whether an ordinary car fits there.
		const double Back = K.Trailer >= 0 ? TTCar::Trailers[K.Trailer].Tail - TTCar::Trailers[K.Trailer].Hitch : K.Long, Half = (Back + K.Long) * 0.5 + 60.0;
		const FQuat Turn = FRotator(0.f, Yaw, 0.f).Quaternion();
		FCollisionObjectQueryParams Things = TT::TrafficObstacleObjects();
		if (GetWorld()->OverlapAnyTestByObjectType(Location + Turn.RotateVector(FVector((K.Long - Back) * 0.5, 0.0, 10.0)), Turn, Things, FCollisionShape::MakeBox(FVector(Half, K.Wide, 30.0))))
		{
			return nullptr;
		}
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
	ATTVehicle* V = GetWorld()->SpawnActor<ATTVehicle>(ATTVehicle::StaticClass(), Location, FRotator(0.f, Yaw, 0.f), Params);
	if (V)
	{
		V->SetupLook(bPolice, RandomPaint(), Model, RandomPaint());
		Cars.Add(V);
	}
	return V;
}

void ATTTrafficManager::PutRider(ATTVehicle* Vehicle)
{
	if (!Vehicle || Vehicle->GetKind().Driver == TTCar::Seat::Hidden || Vehicle->GetRider())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ATTPedestrian* Ped = GetWorld()->SpawnActor<ATTPedestrian>(ATTPedestrian::StaticClass(), Vehicle->GetActorLocation() + FVector(0.0, 0.0, 200.0), Vehicle->GetActorRotation(), Params))
	{
		RandomizeLook(Ped);
		Vehicle->SetRider(Ped);
	}
}

void ATTTrafficManager::SpawnParkedCarsNearStart()
{
	const bool bSpace = TTMap::InSpace(TTMap::Chosen());
	int32 Place = 0;
	// Kerbside cars next to the player's start corner so there is always something to drive: in its street to the south, then in that to the west.
	const TTLogic::Node Centre = TTLogic::NearestNode(TTLogic::NodePos(TTLogic::Node(4, 4)));
	const float Ts[] = {0.3f, 0.52f, 0.74f};
	int32 Streets = 0;
	for (const int32 D : {2, 3, 0, 1})
	{
		if (Streets == 2 || !TTLogic::HasStreet(Centre, D))
		{
			continue;
		}
		const TTLogic::Node Next = TTLogic::Step(Centre, D);
		if (Streets++ == 0)
		{
			for (const float T : Ts)
			{
				SpawnCarAt(TT::ToVector(TTLogic::LanePoint(Centre, Next, T, TTLogic::ParkOffset), 75.0), static_cast<float>(TTLogic::DirYaw(D)), false, TTCar::Parked(bSpace, Place++, Rng.GetUnsignedInt()));
			}
		}
		else
		{
			SpawnCarAt(TT::ToVector(TTLogic::LanePoint(Centre, Next, 0.4, TTLogic::ParkOffset), 75.0), static_cast<float>(TTLogic::DirYaw(D)), false, TTCar::Parked(bSpace, Place++, Rng.GetUnsignedInt()));
		}
	}
}

ATTVehicle* ATTTrafficManager::SpawnCarOnLane(bool bPolice, ETTDriveMode Mode, float MinDist, float MaxDist, int32 Quarter)
{
	const FVector P = PlayerLocation();
	int32 Trailers = 0;
	for (const TWeakObjectPtr<ATTVehicle>& W : Cars)
	{
		Trailers += W.IsValid() && W->GetKind().Trailer >= 0 ? 1 : 0;
	}
	const bool bSpace = TTMap::InSpace(TTMap::Chosen());
	const int32 Model = bPolice ? TTCar::Police(bSpace) : TTCar::Pick(bSpace, Rng.GetUnsignedInt(), Trailers < TTCar::MaxLong);
	const TTCar::Kind& Kind = TTCar::Of(Model);
	for (int32 Attempt = 0; Attempt < 40; ++Attempt)
	{
		const TTLogic::Node A(Rng.RandRange(0, TTLogic::GridLines - 1), Rng.RandRange(0, TTLogic::GridLines - 1));
		const int32 D = Rng.RandRange(0, 3);
		const TTLogic::Node B = TTLogic::Step(A, D);
		if (!TTLogic::HasStreet(A, D))
		{
			continue;
		}
		const FVector Loc = TT::ToVector(TTLogic::LanePoint(A, B, Kind.Trailer >= 0 ? Rng.FRandRange(0.45f, 0.72f) : Rng.FRandRange(0.25f, 0.75f), Kind.Wide > 100.0 ? TTLogic::LaneOffset - 30.0 : TTLogic::LaneOffset), 75.0);
		const float Dist = FVector::Dist2D(Loc, P);
		int32 BI = 0, BJ = 0;
		TTLogic::BlockOf(TT::ToVec2(Loc), BI, BJ);
		if (Dist < MinDist || Dist > MaxDist || (Quarter >= 0 && Attempt < 30 && TTLogic::QuarterOf(BI, BJ) != Quarter))
		{
			continue;
		}
		// Not out of nothing before the eyes of the player, as long as there is another place.
		if (Attempt < 30 && Dist < 12000.f && CanPlayerSee(Loc))
		{
			continue;
		}
		if (ATTVehicle* V = SpawnCarAt(Loc, static_cast<float>(TTLogic::DirYaw(D)), bPolice, Model))
		{
			V->StartLaneDriving(Mode, A, B);
			PutRider(V);
			return V;
		}
	}
	return nullptr;
}

std::vector<int> ATTTrafficManager::CountByBlock() const
{
	std::vector<int> Counts(TTLogic::Blocks * TTLogic::Blocks, 0);
	for (const TWeakObjectPtr<ATTPedestrian>& W : Peds)
	{
		if (W.IsValid() && !W->IsDead())
		{
			int32 BI = 0, BJ = 0;
			TTLogic::BlockOf(TT::ToVec2(W->GetActorLocation()), BI, BJ);
			++Counts[TTLogic::BlockIndex(BI, BJ)];
		}
	}
	return Counts;
}

ATTPedestrian* ATTTrafficManager::SpawnPedestrian(TSubclassOf<ATTPedestrian> Class, float MinDist, float MaxDist, const std::vector<int>& Quarters)
{
	if (!*Class)
	{
		return nullptr;
	}
	const FVector P = PlayerLocation();
	const bool bPasserBy = !Class->IsChildOf(ATTPoliceOfficer::StaticClass());
	std::vector<int> Counts = bPasserBy ? CountByBlock() : Quarters;
	for (int32 Attempt = 0; Attempt < 40; ++Attempt)
	{
		int32 BI = Rng.RandRange(0, TTLogic::Blocks - 1);
		int32 BJ = Rng.RandRange(0, TTLogic::Blocks - 1);
		if (!Counts.empty())
		{
			// Too near to the player: the next try goes somewhere else.
			const int32 Area = TTLogic::EmptiestArea(Counts, Rng.GetUnsignedInt());
			++Counts[Area];
			constexpr int32 Half = TTLogic::Blocks / 2;
			BI = bPasserBy ? Area / TTLogic::Blocks : BI % Half + (Area >> 1) * Half;
			BJ = bPasserBy ? Area % TTLogic::Blocks : BJ % Half + (Area & 1) * Half;
		}
		const int32 C = Rng.RandRange(0, 3);
		const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(BI, BJ);
		const TTLogic::Vec2 Spot = Loop[C] + (Loop[(C + 1) % 4] - Loop[C]) * Rng.FRandRange(0.1f, 0.9f);
		const FVector Loc = TT::ToVector(Spot, TTLogic::SidewalkHeight + 96.0);
		const float Dist = FVector::Dist2D(Loc, P);
		if (Dist < MinDist || Dist > MaxDist || (Attempt < 30 && Dist < 8000.f && CanPlayerSee(Loc)))
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		ATTPedestrian* Ped = GetWorld()->SpawnActor<ATTPedestrian>(Class, Loc, FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Params);
		if (!Ped)
		{
			continue;
		}
		Ped->InitWalk(BI, BJ, (C + 1) % 4, Rng.FRand() < 0.5f);
		RandomizeLook(Ped);
		if (!Ped->IsA<ATTPoliceOfficer>())
		{
			Peds.Add(Ped);
		}
		return Ped;
	}
	return nullptr;
}

ATTPedestrian* ATTTrafficManager::SpawnEjectedDriver(ATTVehicle* Vehicle, const FVector& ThreatLocation)
{
	if (!Vehicle)
	{
		return nullptr;
	}
	const bool bPolice = Vehicle->IsPolice();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	UClass* Class = bPolice ? ATTPoliceOfficer::StaticClass() : ATTPedestrian::StaticClass();
	// Driver side is the left; the player usually stands there, so use the passenger side.
	const FVector Loc = Vehicle->GetExitLocation(false) + FVector(0.f, 0.f, 60.f);
	ATTPedestrian* Ped = Vehicle->TakeRider();
	const bool bKnown = Ped != nullptr; // who was seen on it
	if (bKnown)
	{
		Ped->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Ped->SetActorLocationAndRotation(Loc, FRotator(0.f, Vehicle->GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Ped->SetActorEnableCollision(true);
		Ped->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	else
	{
		Ped = GetWorld()->SpawnActor<ATTPedestrian>(Class, Loc, Vehicle->GetActorRotation(), Params);
	}
	if (!Ped)
	{
		return nullptr;
	}
	int32 BI = 0, BJ = 0;
	TTLogic::BlockOf(TT::ToVec2(Loc), BI, BJ);
	Ped->InitWalk(BI, BJ, 0, Rng.FRand() < 0.5f);
	if (ATTPoliceOfficer* Officer = Cast<ATTPoliceOfficer>(Ped))
	{
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			if (GM->Wanted)
			{
				GM->Wanted->AdoptOfficer(Officer);
			}
		}
	}
	else
	{
		if (!bKnown)
		{
			RandomizeLook(Ped);
		}
		Peds.Add(Ped);
		Ped->Panic(ThreatLocation, 10.f);
	}
	return Ped;
}

void ATTTrafficManager::PanicAround(const FVector& Location, float Radius)
{
	const float R2 = Radius * Radius;
	for (const TWeakObjectPtr<ATTZombie>& Z : Walkers)
	{
		if (Z.IsValid() && FVector::DistSquared2D(Z->GetActorLocation(), Location) < R2)
		{
			Z->Hear(Location); // these come to the noise
		}
	}
	for (const TWeakObjectPtr<ATTPedestrian>& Weak : Peds)
	{
		ATTPedestrian* Ped = Weak.Get();
		if (Ped && !Ped->IsDead() && FVector::DistSquared2D(Ped->GetActorLocation(), Location) < R2)
		{
			Ped->Panic(Location, 8.f);
		}
	}
	if (ATTFolk* Folk = ATTFolk::Get(this))
	{
		Folk->PanicAround(Location, Radius);
	}
}

int32 ATTTrafficManager::CountWitnesses(const FVector& Location, float Radius) const
{
	const ATTFolk* Folk = ATTFolk::Get(this);
	int32 Count = Folk ? Folk->CountWitnesses(Location, Radius) : 0;
	const float R2 = Radius * Radius;
	for (const TWeakObjectPtr<ATTPedestrian>& Weak : Peds)
	{
		const ATTPedestrian* Ped = Weak.Get();
		if (Ped && !Ped->IsDead() && FVector::DistSquared2D(Ped->GetActorLocation(), Location) < R2)
		{
			++Count;
		}
	}
	return Count;
}

void ATTTrafficManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (const bool bWanted = GM && GM->Story && GM->Story->IsCityEmpty(); bWanted != bEmpty)
	{
		SetEmpty(bWanted);
	}
	const bool bZombies = GM && GM->Story && GM->Story->IsZombies();
	if (!bZombies && !Walkers.IsEmpty())
	{
		ClearWalkers();
	}
	if (bZombies)
	{
		TArray<ATTRobber*> Around;
		for (const TWeakObjectPtr<ATTZombie>& Z : Walkers)
		{
			if (Z.IsValid())
			{
				Around.Add(Z.Get());
			}
		}
		Prowlers.Update(this, DeltaSeconds, Around, [](const ATTRobber& One) { return !One.IsHunting(); });
	}
	MaintainTimer -= DeltaSeconds;
	if (MaintainTimer <= 0.f)
	{
		MaintainTimer = 1.f;
		if (bZombies)
		{
			MaintainZombies();
		}
		else if (!bEmpty)
		{
			Maintain();
		}
	}
}

void ATTTrafficManager::ClearWalkers()
{
	for (const TWeakObjectPtr<ATTZombie>& W : Walkers)
	{
		if (W.IsValid())
		{
			W->Destroy();
		}
	}
	Walkers.Reset();
}

void ATTTrafficManager::SetEmpty(bool bOn)
{
	bEmpty = bOn;
	for (const TWeakObjectPtr<ATTPedestrian>& W : Peds)
	{
		if (W.IsValid())
		{
			W->Destroy();
		}
	}
	Peds.Reset();
	if (!bOn)
	{
		return;
	}
	for (int32 K = Cars.Num() - 1; K >= 0; --K)
	{
		ATTVehicle* V = Cars[K].Get();
		if (V && V->HasAIDriver())
		{
			V->Destroy();
			Cars.RemoveAtSwap(K);
		}
	}
	// Cars that were left where they stopped, with those that are parked anyway.
	int32 Left = 0;
	for (const TWeakObjectPtr<ATTVehicle>& W : Cars)
	{
		Left += W.IsValid() && !W->HasPlayerDriver() ? 1 : 0;
	}
	for (int32 Attempt = 0; Attempt < 80 && Left < MaxParkedCars; ++Attempt)
	{
		const TTLogic::Node A(Rng.RandRange(0, TTLogic::GridLines - 1), Rng.RandRange(0, TTLogic::GridLines - 1));
		const int32 D = Rng.RandRange(0, 3);
		const TTLogic::Node B = TTLogic::Step(A, D);
		if (TTLogic::HasStreet(A, D))
		{
			const FVector At = TT::ToVector(TTLogic::LanePoint(A, B, Rng.FRandRange(0.25f, 0.75f), TTLogic::ParkOffset), 75.0);
			Left += !IsNearPlayerView(At, 1200.f) && SpawnCarAt(At, static_cast<float>(TTLogic::DirYaw(D)), false, TTCar::Pick(TTMap::InSpace(TTMap::Chosen()), Rng.GetUnsignedInt(), false)) ? 1 : 0;
		}
	}
}

void ATTTrafficManager::MaintainZombies()
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const FVector P = PlayerLocation();
	const bool bAway = !GM || GM->IsPlayerRespawning() || (GM->Mission && GM->Mission->IsInMaze(P));
	for (int32 K = Walkers.Num() - 1; K >= 0; --K)
	{
		ATTZombie* Z = Walkers[K].Get();
		if (Z && !Z->IsDead() && !bAway && FVector::Dist2D(Z->GetActorLocation(), P) < TTZombie::StreetLeaves)
		{
			continue;
		}
		if (Z && !Z->IsDead())
		{
			Z->Destroy();
		}
		Walkers.RemoveAtSwap(K);
	}
	if (bAway)
	{
		return;
	}
	const TTStory::Difficulty Skill = TTZombie::SkillFor(GM->Story->GetVault(), GM->Mission ? GM->Mission->GetLevel() : GM->Story->GetProfile()->Level);
	for (int32 Attempt = 0, New = 0; Attempt < 60 && New < 3 && Walkers.Num() < TTZombie::InTheStreets; ++Attempt)
	{
		// Every third one comes up inside a house.
		FVector Room;
		int32 House = INDEX_NONE;
		if (Walked % TTMind::InsideEvery == 1 && Attempt < 6 && FTTProwlers::Hideout(this, Room, House))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
			if (ATTZombie* Z = GetWorld()->SpawnActor<ATTZombie>(ATTZombie::StaticClass(), Room, FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Params))
			{
				Z->SetupInStreet(TTZombie::KindFor(Walked, GM->Story->GetVault(), FTTProwlers::LevelNow(this)), Skill, Walked);
				Z->ComeOutOf(House);
				++Walked;
				++New;
				Walkers.Add(Z);
			}
			continue;
		}
		const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(Rng.RandRange(0, TTLogic::Blocks - 1), Rng.RandRange(0, TTLogic::Blocks - 1));
		const int32 C = Rng.RandRange(0, 3);
		const FVector Loc = TT::ToVector(Loop[C] + (Loop[(C + 1) % 4] - Loop[C]) * Rng.FRandRange(0.1f, 0.9f), TTLogic::SidewalkHeight + 96.0);
		const float Dist = FVector::Dist2D(Loc, P);
		if (Dist < TTZombie::StreetNear || Dist > TTZombie::StreetFar || (Dist < 4500.f && CanPlayerSee(Loc)))
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
		if (ATTZombie* Z = GetWorld()->SpawnActor<ATTZombie>(ATTZombie::StaticClass(), Loc, FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Params))
		{
			Z->SetupInStreet(TTZombie::KindFor(Walked, GM->Story->GetVault(), FTTProwlers::LevelNow(this)), Skill, Walked);
			++Walked;
			++New;
			Walkers.Add(Z);
		}
	}
}

void ATTTrafficManager::Maintain()
{
	const FVector P = PlayerLocation();

	// Pedestrians: forget the dead (their bodies disappear on their own), keep the population up.
	Peds.RemoveAll([](const TWeakObjectPtr<ATTPedestrian>& W) { return !W.IsValid() || W->IsDead(); });

	int32 Driving = 0;
	int32 Parked = 0;
	for (int32 K = Cars.Num() - 1; K >= 0; --K)
	{
		ATTVehicle* V = Cars[K].Get();
		if (!V)
		{
			Cars.RemoveAtSwap(K);
			continue;
		}
		if (V->HasPlayerDriver())
		{
			continue;
		}
		const bool bFar = FVector::Dist2D(V->GetActorLocation(), P) > 6000.f;
		const bool bLost = V->GetActorLocation().Z < -2000.f;
		const bool bBroken = V->FlippedTime > 4.f || V->GetStuckTime() > 25.f;
		const bool bAbandoned = !V->HasAIDriver();
		bool bRemove = bLost;
		if (!V->IsPolice() && bFar)
		{
			// Recycle wrecks and stuck cars out of sight, and cap the number of parked/abandoned cars.
			bRemove |= bBroken;
			bRemove |= bAbandoned && Parked >= MaxParkedCars;
		}
		// A car that cannot get out of a jam disappears as soon as the player looks away, also close by.
		bRemove |= !bAbandoned && V->GetJamTime() > 30.f && V->GetDriveMode() != ETTDriveMode::Pursuit
			&& FVector::Dist2D(V->GetActorLocation(), P) > 1200.f && !CanPlayerSee(V->GetActorLocation());
		if (bRemove)
		{
			V->Destroy();
			Cars.RemoveAtSwap(K);
			continue;
		}
		if (bAbandoned)
		{
			++Parked;
		}
		else if (!V->IsPolice())
		{
			++Driving;
		}
	}

	for (int32 K = 0; K < 2 && Driving < TrafficCars; ++K)
	{
		Driving += SpawnCarOnLane(false, ETTDriveMode::Traffic, 5000.f, 1e9f) ? 1 : 0;
	}
	// Who ran away stays there: one at a time leaves a crowded block when nobody looks, and the next one comes to an empty block.
	if (const int32 Full = TTLogic::CrowdedArea(CountByBlock(), 3); Full >= 0)
	{
		const int32 Leaves = Peds.IndexOfByPredicate([&](const TWeakObjectPtr<ATTPedestrian>& W)
		{
			int32 BI = 0, BJ = 0;
			TTLogic::BlockOf(TT::ToVec2(W->GetActorLocation()), BI, BJ);
			return TTLogic::BlockIndex(BI, BJ) == Full && !W->IsDown() && FVector::Dist2D(W->GetActorLocation(), P) > 3500.f && !CanPlayerSee(W->GetActorLocation());
		});
		if (Leaves != INDEX_NONE)
		{
			Peds[Leaves]->Destroy();
			Peds.RemoveAtSwap(Leaves);
		}
	}
	for (int32 K = 0; K < 3 && Peds.Num() < Pedestrians; ++K)
	{
		SpawnPedestrian(ATTPedestrian::StaticClass(), 3500.f, 1e9f);
	}
}
