#include "TTHouses.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
#include "TTRoyale.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include <algorithm>

namespace
{
	/** Things lie in the houses around the player: put down closer than this, taken away again beyond the second distance. */
	constexpr double PutWithin = 4500.0, TakeBeyond = 6200.0;
	/** Doors open for whoever is this close. */
	constexpr double DoorReach = 260.0;

	int32 BlockAt(double X, double Y)
	{
		const int32 I = FMath::FloorToInt((X + TTLogic::HalfExtent) / TTLogic::Pitch), J = FMath::FloorToInt((Y + TTLogic::HalfExtent) / TTLogic::Pitch);
		return I < 0 || J < 0 || I >= TTLogic::Blocks || J >= TTLogic::Blocks ? INDEX_NONE : I * TTLogic::Blocks + J;
	}
}

ATTHouses::ATTHouses()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

ATTHouses* ATTHouses::Get(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	return GM ? GM->Houses.Get() : nullptr;
}

void ATTHouses::Begin(ATTCityGenerator* InCity)
{
	City = InCity;
	Leaves = TTArt::Layer(this, TEXT("DoorLeaves"), TTArt::Mesh(TEXT("SM_DoorLeaf")), nullptr, false);
	Leaves->SetCullDistances(0, 9000);
	Leaves->SetCastShadow(false);
	Leaves->SetAffectDistanceFieldLighting(false);
	ByBlock.assign(TTLogic::Blocks * TTLogic::Blocks, {});
	const std::vector<TTHouse::House>& All = City->GetHouses();
	States.resize(All.size());
	for (int32 K = 0; K < Num(); ++K)
	{
		FState& S = States[K];
		S.H = All[K];
		S.Doors = TTHouse::Doors(S.H);
		S.Round = FMath::RandRange(0, 999);
		S.Leaf = Leaves->GetInstanceCount();
		for (int32 D = 0; D < static_cast<int32>(S.Doors.size()) * 2; ++D)
		{
			Leaves->AddInstance(FTransform::Identity, true);
		}
		for (int32 D = 0; D < static_cast<int32>(S.Doors.size()); ++D)
		{
			HangDoor(S, D);
		}
		if (const int32 Block = BlockAt(S.H.At.X, S.H.At.Y); Block != INDEX_NONE)
		{
			ByBlock[Block].push_back(K);
		}
	}
	Yards.clear();
	for (const std::vector<int32>& Block : ByBlock)
	{
		std::vector<TTHouse::House> Here;
		for (const int32 K : Block)
		{
			Here.push_back(All[K]);
		}
		Yards.emplace_back(Here);
	}
	Leaves->MarkRenderStateDirty();
	UE_LOG(LogTimeTorch, Log, TEXT("Houses to enter: %d"), Num());
}

TTHouse::Home& ATTHouses::HomeOf(int32 House)
{
	FState& S = States[House];
	if (!S.Home)
	{
		S.Home = std::make_unique<TTHouse::Home>(S.H);
	}
	return *S.Home;
}

double ATTHouses::AboveGround(double Z)
{
	return Z - ATTCityGenerator::RoomFloor - 96.0;
}

int32 ATTHouses::At(const FVector& Where, double More) const
{
	const int32 Block = BlockAt(Where.X, Where.Y);
	if (Block == INDEX_NONE || ByBlock.empty())
	{
		return INDEX_NONE;
	}
	for (const int32 K : ByBlock[Block])
	{
		if (TTHouse::Contains(States[K].H, TT::ToVec2(Where), More))
		{
			return K;
		}
	}
	return INDEX_NONE;
}

FVector ATTHouses::Way(const FVector& From, const FVector& To)
{
	const auto YardAt = [&](double X, double Y) { const int32 Block = BlockAt(X, Y); return Block == INDEX_NONE || Yards.empty() ? nullptr : &Yards[Block]; };
	const int32 Here = At(From), House = Here != INDEX_NONE ? Here : At(To);
	const TTHouse::Yard* Mine = YardAt(From.X, From.Y);
	const TTHouse::Yard* Its = House == INDEX_NONE ? nullptr : YardAt(States[House].H.At.X, States[House].H.At.Y);
	const TTLogic::Vec2 P = TT::ToVec2(From);
	TTLogic::Vec2 Aim = TT::ToVec2(To);
	if (House != INDEX_NONE)
	{
		Aim = HomeOf(House).Next(P, AboveGround(From.Z), Aim, AboveGround(To.Z), Its);
	}
	// On the way to another block: round the houses of this one first.
	if (Mine && Here == INDEX_NONE && Mine != Its)
	{
		Aim = Mine->Way(P, Aim).Next;
	}
	return TT::ToVector(Aim, To.Z);
}

double ATTHouses::EyeShare(const FVector& Where, const FVector& Eye) const
{
	const int32 Here = At(Where), House = Here != INDEX_NONE ? Here : At(Eye, 20.0);
	return House == INDEX_NONE ? 1.0 : TTHouse::EyeShare(States[House].H, TT::ToVec2(Where), TT::ToVec2(Eye));
}

void ATTHouses::HangDoor(const FState& S, int32 Door)
{
	// Two leaves that slide into the walls beside the door. The mesh reaches from 0 to -80 along Y.
	const TTHouse::Door& D = S.Doors[Door];
	const FVector Out = TT::ToVector(D.Out), Along(-Out.Y, Out.X, 0.0), Middle = TT::ToVector(D.At, TTLogic::SidewalkHeight + 5.0) - Out * 12.0;
	const float Yaw = static_cast<float>(Out.Rotation().Yaw);
	const double Side = 82.0 + FMath::SmoothStep(0.f, 1.f, S.Slide[Door]) * 77.0;
	Leaves->UpdateInstanceTransform(S.Leaf + Door * 2, FTransform(FRotator(0.f, Yaw, 0.f), Middle + Along * Side), true, false, true);
	Leaves->UpdateInstanceTransform(S.Leaf + Door * 2 + 1, FTransform(FRotator(0.f, Yaw + 180.f, 0.f), Middle - Along * Side), true, false, true);
}

void ATTHouses::SlideDoors(float DeltaSeconds)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if ((LookTimer -= DeltaSeconds) <= 0.f)
	{
		LookTimer = 0.1f;
		for (FState& S : States)
		{
			S.bWanted[0] = S.bWanted[1] = false;
		}
		const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
		for (TActorIterator<ATTHumanBase> It(GetWorld()); It; ++It)
		{
			if (It->IsDead() || (*It == Player && Player->IsInVehicle()))
			{
				continue;
			}
			const FVector Where = It->GetActorLocation();
			if (AboveGround(Where.Z) > TTHouse::Storey * 0.5)
			{
				continue; // upstairs
			}
			const APlayerController* PC = *It == Player ? GetWorld()->GetFirstPlayerController() : nullptr;
			const TTLogic::Vec2 Eye = TT::ToVec2(PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : Where);
			const int32 Block = BlockAt(Where.X, Where.Y);
			if (Block == INDEX_NONE)
			{
				continue;
			}
			for (const int32 K : ByBlock[Block])
			{
				FState& S = States[K];
				for (int32 D = 0; D < static_cast<int32>(S.Doors.size()); ++D)
				{
					S.bWanted[D] |= FMath::Abs(Where.X - S.Doors[D].At.X) < DoorReach && FMath::Abs(Where.Y - S.Doors[D].At.Y) < DoorReach;
					S.bWanted[D] |= PC && TTHouse::Between(S.Doors[D], TT::ToVec2(Where), Eye);
				}
			}
		}
	}
	bool bMoved = false;
	for (FState& S : States)
	{
		for (int32 D = 0; D < static_cast<int32>(S.Doors.size()); ++D)
		{
			const float Was = S.Slide[D];
			S.Slide[D] = FMath::Clamp(Was + (S.bWanted[D] ? 3.2f : -1.6f) * DeltaSeconds, 0.f, 1.f);
			if (S.Slide[D] == Was)
			{
				continue;
			}
			HangDoor(S, D);
			bMoved = true;
			if (Was == 0.f && GM && GM->Effects)
			{
				GM->Effects->Play(TEXT("S_Door"), TT::ToVector(S.Doors[D].At, 150.0), 0.28f, 1.35f);
			}
		}
	}
	if (bMoved)
	{
		Leaves->MarkRenderInstancesDirty();
	}
}

void ATTHouses::NoteTaken(FState& S) const
{
	for (int32 K = 0; K < TTHouse::AllSpots; ++K)
	{
		if (S.bPut[K] && !S.Things[K].IsValid())
		{
			S.bTaken[K] = true;
			S.bPut[K] = false;
		}
	}
}

void ATTHouses::Empty(FState& S)
{
	NoteTaken(S);
	for (int32 K = 0; K < TTHouse::AllSpots; ++K)
	{
		if (ATTPickup* Thing = S.Things[K].Get())
		{
			Thing->Destroy();
		}
		S.Things[K] = nullptr;
		S.bPut[K] = false;
	}
	S.bFilled = false;
	S.Left = GetWorld()->GetTimeSeconds();
}

void ATTHouses::Clear()
{
	for (FState& S : States)
	{
		if (S.bFilled)
		{
			Empty(S);
		}
		for (bool& bTaken : S.bTaken)
		{
			bTaken = false;
		}
		S.Round += 7;
	}
	FillTimer = 0.f;
}

void ATTHouses::Fill(FState& S)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const bool bAnyTaken = std::any_of(std::begin(S.bTaken), std::end(S.bTaken), [](bool b) { return b; });
	if (bAnyTaken && GetWorld()->GetTimeSeconds() - S.Left > TTHouse::RefillSeconds)
	{
		std::fill(std::begin(S.bTaken), std::end(S.bTaken), false);
		++S.Round;
	}
	S.bFilled = true;
	const TTHouse::Home& Home = HomeOf(static_cast<int32>(&S - States.data()));
	const bool bArmed = !GM->Story->IsExplorer(), bRoyale = GM->Royale->IsOn();
	for (int32 K = 0; K < TTHouse::AllSpots; ++K)
	{
		const bool bUp = K >= TTHouse::Spots;
		const std::vector<TTLogic::Vec2>& Lie = bUp ? Home.High.Lie : Home.Low.Lie;
		const int32 Place = bUp ? K - TTHouse::Spots : K;
		if (Place >= static_cast<int32>(Lie.size()))
		{
			continue;
		}
		if (S.bTaken[K])
		{
			continue;
		}
		const TTHouse::Loot L = TTHouse::LootAt(S.H, K, S.Round, bArmed, bRoyale, GM->Story->GetProfile()->Level);
		const FVector Where = TT::ToVector(Lie[Place], ATTCityGenerator::RoomFloor + 50.0 + (bUp ? TTHouse::Storey : 0.0));
		ATTPickup* Thing = nullptr;
		switch (L.What)
		{
		case TTHouse::Find::Rounds:
			Thing = ATTPickup::SpawnPickup(GetWorld(), Where, ETTPickupKind::Ammo, L.Gun, L.Amount, 0.f);
			break;
		case TTHouse::Find::Medkit:
			Thing = ATTPickup::SpawnPickup(GetWorld(), Where, ETTPickupKind::Health, L.Gun, L.Amount, 0.f);
			break;
		case TTHouse::Find::Clothes:
			Thing = ATTPickup::SpawnClothes(GetWorld(), Where, GM->Story->ChooseItem(), 0.f);
			break;
		case TTHouse::Find::Cash:
			Thing = ATTPickup::SpawnPickup(GetWorld(), Where, ETTPickupKind::Cash, L.Gun, L.Amount, 0.f);
			break;
		default:
			break;
		}
		if (Thing)
		{
			Thing->LiesIndoors();
			S.Things[K] = Thing;
			S.bPut[K] = true;
		}
	}
}

void ATTHouses::Tell(const FVector& Here)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	if (bTold || !Player || Player->IsDead() || Player->IsInVehicle() || GM->GetPlayTime() < 12.f || GM->GetMessageAlpha() > 0.f || At(Here, 350.0) == INDEX_NONE)
	{
		return;
	}
	bTold = true;
	GM->ShowMessage(GM->Story->IsExplorer() ? TEXT("THE HOUSES ARE OPEN: CLOTHES INSIDE") : TEXT("THE HOUSES ARE OPEN: SUPPLIES INSIDE"), 3.f, FLinearColor(1.f, 0.85f, 0.55f));
}

void ATTHouses::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Pawn || !GM->Story || !GM->Royale || !GM->Story->GetProfile() || States.empty())
	{
		return;
	}
	SlideDoors(DeltaSeconds);
	if ((FillTimer -= DeltaSeconds) > 0.f)
	{
		return;
	}
	FillTimer = 0.4f;
	const int32 Now = GM->Story->GetProfile()->Level * 4 + (GM->Story->IsExplorer() ? 2 : 0) + (GM->Royale->IsOn() ? 1 : 0);
	if (Now != Rules)
	{
		Rules = Now;
		Clear();
	}
	City->SetRoomLight(GM->Story->IsZombies() ? 0.62f : 1.f);
	const FVector Here = Pawn->GetActorLocation();
	for (FState& S : States)
	{
		const double Away = FVector::Dist2D(Here, TT::ToVector(S.H.At));
		if (S.bFilled)
		{
			NoteTaken(S);
			if (Away > TakeBeyond)
			{
				Empty(S);
			}
		}
		else if (Away < PutWithin)
		{
			Fill(S);
		}
	}
	Tell(Here);
}
