#include "TTHouses.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTBreach.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
#include "TTRoyale.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include <algorithm>

namespace
{
	/** Things lie in the houses around the player: put down closer than this, taken away again beyond the second distance. */
	constexpr double PutWithin = 4500.0, TakeBeyond = 6200.0;
	/** Doors open for whoever is this close. */
	constexpr double DoorReach = 260.0;
	/** So many floors are built in one picture; things lie so many floors above and below the player. */
	constexpr int32 FloorsAtOnce = 2, ThingsNear = 1;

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
	Leaves = TTArt::Layer(this, TEXT("DoorLeaves"), TTArt::HouseMesh(TEXT("SM_DoorLeaf")), nullptr, false);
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
		S.Taken.assign(TTHouse::SpotsIn(S.H), 0);
		S.Put = S.Taken;
		S.Things.resize(S.Taken.size());
		S.Floors.assign(FMath::Max(1, S.H.Floors) + 1, 0); // and the roof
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

int32 ATTHouses::LevelAt(int32 House, const FVector& Where) const
{
	return FMath::Clamp(FMath::FloorToInt32(AboveGround(Where.Z) / TTHouse::Storey + 0.5), 0, FMath::Max(1, States[House].H.Floors));
}

int32 ATTHouses::GetHighest(int32 House) const
{
	const int32 Built = GetFloorsBuilt(House);
	return Built >= States[House].H.Floors ? States[House].H.Floors : Built - 1;
}

bool ATTHouses::IsWood(const FVector& Where)
{
	const int32 House = At(Where);
	const double Up = Where.Z - ATTCityGenerator::RoomFloor; // of the hole, not of somebody
	const int32 Level = FMath::FloorToInt32(Up / TTHouse::Storey);
	return House != INDEX_NONE && Level >= 0 && Level < States[House].H.Floors && HomeOf(House).On(Level).OnWood(TT::ToVec2(Where), Up - Level * TTHouse::Storey);
}

bool ATTHouses::LeapAt(const FVector& Where, const FVector& Dir, TTHouse::Leap& Out, int32& House)
{
	House = At(Where);
	House = House == INDEX_NONE ? At(Where, TTHouse::LeapReach) : House;
	if (House == INDEX_NONE || Dir.SizeSquared2D() < 1.0e-6)
	{
		return false;
	}
	Out = HomeOf(House).LeapAt(TT::ToVec2(Where), AboveGround(Where.Z), TT::ToVec2(Dir.GetSafeNormal2D()));
	return Out.bGo && Out.Level < GetFloorsBuilt(House);
}

bool ATTHouses::LeanAt(const FVector& Where, const FVector& Dir, FVector& Eye)
{
	const int32 House = At(Where);
	TTLogic::Vec2 Over;
	double Up = 0.0;
	if (House == INDEX_NONE || Dir.SizeSquared2D() < 1.0e-6 || !HomeOf(House).LeanAt(TT::ToVec2(Where), AboveGround(Where.Z), TT::ToVec2(Dir.GetSafeNormal2D()), Over, Up))
	{
		return false;
	}
	Eye = TT::ToVector(Over, ATTCityGenerator::RoomFloor + Up);
	return true;
}

FVector ATTHouses::DoorOf(int32 House, const FVector& From) const
{
	const FState& S = States[House];
	FVector Best = TT::ToVector(S.H.At, From.Z);
	double Least = 1.0e18;
	for (const TTHouse::Door& D : S.Doors)
	{
		const FVector Outside = TT::ToVector(D.Outside(), TTLogic::SidewalkHeight + 96.0);
		if (const double Far = FVector::DistSquared2D(Outside, From); Far < Least)
		{
			Least = Far;
			Best = Outside;
		}
	}
	return Best;
}

int32 ATTHouses::GetFloorsBuilt(int32 House) const
{
	for (const FOpen& O : OpenNow)
	{
		if (O.House == House)
		{
			return O.Built;
		}
	}
	return FMath::Min(ATTCityGenerator::AlwaysBuilt, States[House].H.Floors);
}

void ATTHouses::SendDown(int32 House) const
{
	const TTHouse::Flight Up = TTHouse::StairsOf(States[House].H);
	for (TActorIterator<ATTHumanBase> It(GetWorld()); It; ++It)
	{
		const FVector Where = It->GetActorLocation();
		const int32 Level = LevelAt(House, Where);
		// The roofs are always there.
		if (!It->IsPlayerControlled() && Level >= ATTCityGenerator::AlwaysBuilt && Level < States[House].H.Floors && TTHouse::Contains(TTHouse::PartOf(States[House].H, Level), TT::ToVec2(Where)))
		{
			It->SetActorLocation(TT::ToVector(Up.Foot(), ATTCityGenerator::RoomFloor + 98.0), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

bool ATTHouses::Peek(int32 House, int32 Level)
{
	if (GetFloorsBuilt(House) > Level)
	{
		return true;
	}
	PeekFloors = FMath::Min(States[House].H.Floors, FMath::Max(Level + 2, House == PeekHouse ? PeekFloors : 0));
	PeekHouse = House;
	return false;
}

void ATTHouses::BuildFloors(int32 Inside, int32 UpTo)
{
	if (Inside == INDEX_NONE || States[Inside].H.Floors <= ATTCityGenerator::AlwaysBuilt)
	{
		return;
	}
	static_assert(UE_ARRAY_COUNT(OpenNow) == ATTCityGenerator::OpenHouses);
	int32 Slot = INDEX_NONE;
	for (int32 K = 0; K < ATTCityGenerator::OpenHouses; ++K)
	{
		if (OpenNow[K].House == Inside)
		{
			Slot = K;
		}
	}
	if (Slot == INDEX_NONE)
	{
		// In place of the one where the player was last the longest time ago.
		Slot = 0;
		for (int32 K = 1; K < ATTCityGenerator::OpenHouses; ++K)
		{
			if (OpenNow[K].Used < OpenNow[Slot].Used)
			{
				Slot = K;
			}
		}
		if (OpenNow[Slot].House != INDEX_NONE)
		{
			if (ATTBreach* Breach = ATTBreach::Get(this))
			{
				Breach->Leave(OpenNow[Slot].House);
			}
			SendDown(OpenNow[Slot].House);
			City->ClearFloors(Slot);
		}
		OpenNow[Slot].House = Inside;
		OpenNow[Slot].Built = ATTCityGenerator::AlwaysBuilt;
	}
	FOpen& O = OpenNow[Slot];
	O.Used = FPlatformTime::Seconds();
	for (int32 K = 0; K < FloorsAtOnce && O.Built < FMath::Min(UpTo, States[Inside].H.Floors); ++K)
	{
		City->BuildFloor(Slot, Inside, O.Built++);
	}
}

void ATTHouses::Open(int32 House)
{
	while (GetFloorsBuilt(House) < States[House].H.Floors)
	{
		BuildFloors(House);
	}
}

double ATTHouses::EyeShare(const FVector& Where, const FVector& Eye) const
{
	const int32 Here = At(Where), House = Here != INDEX_NONE ? Here : At(Eye, 20.0);
	return House == INDEX_NONE || AboveGround(Where.Z) > (States[House].H.Floors - 0.5) * TTHouse::Storey ? 1.0 : // nothing stands around a roof
		 TTHouse::EyeShare(TTHouse::PartOf(States[House].H, LevelAt(House, Where)), TT::ToVec2(Where), TT::ToVec2(Eye));
}

bool ATTHouses::Through(const FHitResult& Hit, const FVector& Dir, FVector& Beyond, TTGlass::FPane& Pane) const
{
	const FVector& Meets = Hit.ImpactPoint;
	const int32 Side = FMath::Abs(Hit.ImpactNormal.X) > 0.9 ? 0 : FMath::Abs(Hit.ImpactNormal.Y) > 0.9 ? 1 : INDEX_NONE;
	const int32 House = Side == INDEX_NONE || !City || !City->IsFront(Hit.GetComponent()) ? INDEX_NONE : At(Meets, 5.0);
	if (House == INDEX_NONE)
	{
		return false;
	}
	const TTHouse::House& H = States[House].H;
	const int32 Level = FMath::FloorToInt32((Meets.Z - TTLogic::SidewalkHeight) / TTHouse::Storey);
	if (Level < 0 || Level >= GetFloorsBuilt(House)) // the rooms behind the windows of the others are only painted
	{
		return false;
	}
	const TTHouse::House Part = TTHouse::PartOf(H, Level);
	const double From = Side ? Meets.Y - H.At.Y : Meets.X - H.At.X, Half = (Side ? Part.SizeY : Part.SizeX) * 0.5, Along = Side ? Dir.Y : Dir.X;
	const int32 Sign = From > 0.0 ? 1 : -1;
	if (FMath::Abs(Along) < 1.0e-3 || FMath::Abs(From) > Half + 2.0 || FMath::Abs(From) < Half - TTHouse::Wall - 2.0)
	{
		return false; // the frame of a door, or a wall of the narrower part of a tower
	}
	const double Way = (Sign * (Along * Sign < 0.0 ? Half - TTHouse::Wall : Half) - From) / Along;
	Beyond = Meets + Dir * (FMath::Max(0.0, Way) + 0.5);
	const auto PaneOf = [&](const FVector& Where)
	{
		return TTHouse::PaneAt(H, Level, Side, Side ? Where.X - H.At.X : Where.Y - H.At.Y, Where.Z - TTLogic::SidewalkHeight - Level * TTHouse::Storey);
	};
	const int32 Number = PaneOf(Meets);
	if (Number < 0 || PaneOf(Beyond) != Number)
	{
		return false;
	}
	Pane = {House, Level, Side, Sign, Number, Meets};
	return true;
}

void ATTHouses::Shatter(const TArray<TTGlass::FPane>& Panes)
{
	for (const TTGlass::FPane& P : Panes)
	{
		if (Broken.ContainsByPredicate([&P](const TTGlass::FPane& O) { return O.IsSame(P); }))
		{
			continue;
		}
		Broken.Add(P);
		bBrokenShown = false;
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			const TTHouse::Glass G = TTHouse::PaneOf(States[P.House].H, TTHouse::GlassOf(States[P.House].H, P.Level, P.Side), P.Pane);
			FX->Glass(P.At, P.Out(), static_cast<float>(FMath::Min(G.Half, 120.0)), static_cast<float>((G.Z1 - G.Z0) * 0.5));
		}
	}
}

void ATTHouses::BreakPanes(int32 House, int32 Level, int32 Side, int32 Sign, double A0, double A1, double Z0, double Z1)
{
	TArray<TTGlass::FPane> Panes;
	const TTHouse::House Part = TTHouse::PartOf(States[House].H, Level);
	const TTHouse::Glass Front = TTHouse::GlassOf(States[House].H, Level, Side);
	const double Out = Sign * (Side ? Part.SizeY : Part.SizeX) * 0.5, Up = Level * TTHouse::Storey;
	for (int32 Pane = 0; Pane < Front.Bays; ++Pane)
	{
		const TTHouse::Glass G = TTHouse::PaneOf(States[House].H, Front, Pane);
		const double Along = G.Mid;
		if (Along + G.Half > A0 && Along - G.Half < A1 && Up + G.Z1 > Z0 && Up + G.Z0 < Z1 && TTHouse::PaneAt(States[House].H, Level, Side, Along + G.Half * 0.5, (G.Z0 + G.Z1) * 0.5) == Pane)
		{
			Panes.Add({House, Level, Side, Sign, Pane, FVector(Part.At.X + (Side ? Along : Out), Part.At.Y + (Side ? Out : Along), TTLogic::SidewalkHeight + Up + (G.Z0 + G.Z1) * 0.5)});
		}
	}
	Shatter(Panes);
}

void ATTHouses::NewPanes(int32 House, int32 Side, int32 Sign, TFunctionRef<bool(int32)> OnFloor)
{
	if (Broken.RemoveAll([&](const TTGlass::FPane& P) { return P.House == House && P.Side == Side && P.Sign == Sign && OnFloor(P.Level); }) > 0)
	{
		bBrokenShown = false;
	}
}

void ATTHouses::GlassOn(const FVector& From, const FVector& To)
{
	FHitResult Hit;
	TArray<TTGlass::FPane> Panes;
	TTGlass::Trace(this, Hit, From, To, TT::StaticObjects(), FCollisionQueryParams(SCENE_QUERY_STAT(TTGlass), false), &Panes);
	Shatter(Panes);
}

void ATTHouses::ShatterAround(const FVector& Where, double Reach)
{
	TArray<TTGlass::FPane> Panes;
	for (int32 K = 0; K < Num(); ++K)
	{
		const TTHouse::House& H = States[K].H;
		if (!TTHouse::Contains(H, TT::ToVec2(Where), Reach))
		{
			continue;
		}
		for (int32 Level = 0; Level < GetFloorsBuilt(K); ++Level) for (int32 Side = 0; Side < 2; ++Side) for (const int32 Sign : {-1, 1})
		{
			const TTHouse::House Part = TTHouse::PartOf(H, Level);
			const TTHouse::Glass Front = TTHouse::GlassOf(H, Level, Side);
			const double Out = Sign * (Side ? Part.SizeY : Part.SizeX) * 0.5, Z = TTLogic::SidewalkHeight + Level * TTHouse::Storey + (Front.Z0 + Front.Z1) * 0.5;
			for (int32 Pane = 0; Pane < Front.Bays; ++Pane)
			{
				const TTHouse::Glass G = TTHouse::PaneOf(H, Front, Pane);
				const double Along = G.Mid;
				const FVector At(H.At.X + (Side ? Along : Out), H.At.Y + (Side ? Out : Along), Z);
				if (FVector::DistSquared(At, Where) < Reach * Reach && TTHouse::PaneAt(H, Level, Side, Along + G.Half * 0.5, (G.Z0 + G.Z1) * 0.5) == Pane)
				{
					Panes.Add({K, Level, Side, Sign, Pane, At});
				}
			}
		}
	}
	Shatter(Panes);
}

void ATTHouses::ShowBroken()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!City || !PC || !PC->PlayerCameraManager || (Broken.IsEmpty() && bBrokenShown))
	{
		return;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	TArray<FVector> Near;
	for (const TTGlass::FPane& P : Broken)
	{
		Near.Add(P.At);
	}
	Near.Sort([&Eye](const FVector& A, const FVector& B) { return FVector::DistSquared(A, Eye) < FVector::DistSquared(B, Eye); });
	City->ShowBroken(Near);
	bBrokenShown = true;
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
				GM->Effects->Play(TEXT("S_Slide"), TT::ToVector(S.Doors[D].At, 150.0), 0.5f);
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
	for (size_t K = 0; K < S.Things.size(); ++K)
	{
		if (S.Put[K] && !S.Things[K].IsValid())
		{
			S.Taken[K] = 1;
			S.Put[K] = 0;
		}
	}
}

void ATTHouses::EmptyFloor(FState& S, int32 Level)
{
	for (int32 K = TTHouse::FirstSpot(Level); K < TTHouse::FirstSpot(Level + 1); ++K)
	{
		if (ATTPickup* Thing = S.Things[K].Get())
		{
			Thing->Destroy();
		}
		S.Things[K] = nullptr;
		S.Put[K] = 0;
	}
	S.Floors[Level] = 0;
}

void ATTHouses::Empty(FState& S)
{
	NoteTaken(S);
	for (int32 Level = 0; Level < static_cast<int32>(S.Floors.size()); ++Level)
	{
		if (S.Floors[Level])
		{
			EmptyFloor(S, Level);
		}
	}
	S.bFilled = false;
	S.Left = GetWorld()->GetTimeSeconds();
	// New glass as well.
	const int32 House = static_cast<int32>(&S - States.data());
	if (Broken.RemoveAll([House](const TTGlass::FPane& P) { return P.House == House; }) > 0)
	{
		bBrokenShown = false;
	}
}

void ATTHouses::Clear()
{
	for (FState& S : States)
	{
		if (S.bFilled)
		{
			Empty(S);
		}
		std::fill(S.Taken.begin(), S.Taken.end(), static_cast<uint8>(0));
		S.Round += 7;
	}
	Broken.Reset();
	bBrokenShown = false;
	FillTimer = 0.f;
	if (ATTBreach* Breach = ATTBreach::Get(this))
	{
		Breach->Clear();
	}
}

void ATTHouses::Fill(FState& S)
{
	const bool bAnyTaken = std::any_of(S.Taken.begin(), S.Taken.end(), [](uint8 b) { return b != 0; });
	if (bAnyTaken && GetWorld()->GetTimeSeconds() - S.Left > TTHouse::RefillSeconds)
	{
		std::fill(S.Taken.begin(), S.Taken.end(), static_cast<uint8>(0));
		++S.Round;
	}
	S.bFilled = true;
	for (int32 Level = 0; Level < FMath::Min(ATTCityGenerator::AlwaysBuilt, S.H.Floors); ++Level)
	{
		FillFloor(S, Level);
	}
}

void ATTHouses::FillFloor(FState& S, int32 Level)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	S.Floors[Level] = 1;
	const std::vector<TTLogic::Vec2>& Lie = HomeOf(static_cast<int32>(&S - States.data())).On(Level).Lie;
	const bool bArmed = !GM->Story->IsExplorer(), bRoyale = GM->Royale->IsOn();
	for (int32 K = TTHouse::FirstSpot(Level); K < TTHouse::FirstSpot(Level + 1); ++K)
	{
		const int32 Place = K - TTHouse::FirstSpot(Level);
		if (Place >= static_cast<int32>(Lie.size()) || S.Taken[K])
		{
			continue;
		}
		const TTHouse::Loot Found = TTHouse::LootAt(S.H, K, S.Round, bArmed, bRoyale, GM->Story->GetProfile()->Level);
		const FVector Where = TT::ToVector(Lie[Place], ATTCityGenerator::RoomFloor + 50.0 + Level * TTHouse::Storey);
		if (GM->Tale && GM->Tale->IsOn() && GM->Tale->Holds(Where))
		{
			continue;
		}
		ATTPickup* Thing = nullptr;
		switch (Found.What)
		{
		case TTHouse::Find::Rounds:
			Thing = ATTPickup::SpawnPickup(GetWorld(), Where, ETTPickupKind::Ammo, Found.Gun, Found.Amount, 0.f);
			break;
		case TTHouse::Find::Medkit:
			Thing = ATTPickup::SpawnPickup(GetWorld(), Where, ETTPickupKind::Health, Found.Gun, Found.Amount, 0.f);
			break;
		case TTHouse::Find::Clothes:
			Thing = ATTPickup::SpawnClothes(GetWorld(), Where, GM->Story->ChooseItem(), 0.f);
			break;
		case TTHouse::Find::Cash:
			Thing = ATTPickup::SpawnPickup(GetWorld(), Where, ETTPickupKind::Cash, Found.Gun, Found.Amount, 0.f);
			break;
		case TTHouse::Find::Good:
			Thing = ATTPickup::SpawnGood(GetWorld(), Where, static_cast<TTBag::Good>(Found.Which), 0.f);
			break;
		default:
			break;
		}
		if (Thing)
		{
			Thing->LiesIndoors();
			S.Things[K] = Thing;
			S.Put[K] = 1;
		}
	}
}

void ATTHouses::Tell(const FVector& Here)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	bTold |= GM->Story->IsLearning(); // the tutorial says it
	if (bTold || !Player || Player->IsDead() || Player->IsInVehicle() || GM->GetPlayTime() < 12.f || GM->GetMessageAlpha() > 0.f || At(Here, 350.0) == INDEX_NONE)
	{
		return;
	}
	bTold = true;
	GM->ShowMessage(GM->Story->IsExplorer() ? TEXT("THE HOUSES ARE OPEN: CLOTHES INSIDE") : TEXT("THE HOUSES ARE OPEN: SUPPLIES INSIDE"), 3.f, FLinearColor(1.f, 0.85f, 0.55f));
}

void ATTHouses::ShadePeople(const FVector& Here)
{
	TArray<FVector> Feet;
	for (TActorIterator<ATTHumanBase> It(GetWorld()); It && Feet.Num() < 40; ++It)
	{
		const FVector P = It->GetActorLocation();
		if (FMath::Abs(P.X - Here.X) > 2600.0 || FMath::Abs(P.Y - Here.Y) > 2600.0 || It->IsHidden() || It->IsInAir() || At(P) == INDEX_NONE)
		{
			continue;
		}
		Feet.Add(P - FVector(0.0, 0.0, It->GetSimpleCollisionHalfHeight() + 1.0));
	}
	City->ShadePeople(Feet);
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
	const FVector Here = Pawn->GetActorLocation();
	const int32 Inside = At(Here);
	BuildFloors(Inside);
	if (PeekHouse != INDEX_NONE)
	{
		if (GetFloorsBuilt(PeekHouse) < PeekFloors)
		{
			BuildFloors(PeekHouse, PeekFloors);
		}
		else
		{
			PeekHouse = INDEX_NONE;
		}
	}
	if (!bBrokenShown)
	{
		ShowBroken();
	}
	ShadePeople(Here);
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
	ShowBroken(); // others may be the nearest now
	City->SetRoomLight(GM->Story->IsZombies() ? 0.62f : 1.f);
	for (FState& S : States)
	{
		const double Away = FVector::Dist2D(Here, TT::ToVector(S.H.At));
		if (S.bFilled)
		{
			NoteTaken(S);
			if (Away > TakeBeyond)
			{
				Empty(S);
				continue;
			}
			// Higher up things lie only around the player.
			const bool bIn = Inside != INDEX_NONE && &S == &States[Inside];
			const int32 Mine = bIn ? LevelAt(Inside, Here) : 0;
			for (int32 Level = ATTCityGenerator::AlwaysBuilt; Level <= S.H.Floors; ++Level)
			{
				const int32 Off = bIn ? FMath::Abs(Level - Mine) : MAX_int32;
				if (!S.Floors[Level] && Off <= ThingsNear)
				{
					FillFloor(S, Level);
				}
				else if (S.Floors[Level] && Off > ThingsNear + 1)
				{
					EmptyFloor(S, Level);
				}
			}
		}
		else if (Away < PutWithin)
		{
			Fill(S);
		}
	}
	Tell(Here);
}
