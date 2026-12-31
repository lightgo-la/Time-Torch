#include "TTBreach.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "TTArt.h"
#include "TTCallLogic.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStepLogic.h"

namespace
{
	/** Houses farther away than this are whole again, some seconds after the last hit. */
	constexpr double MendBeyond = 7000.0, MendAfter = 8.0;
	/** So long a panel waits for the rooms behind it, seconds. */
	constexpr double LongestWait = 6.0;
	/** So far a bullet looks for the other side of a wall. */
	constexpr double Deepest = 130.0;

	/** By material: the colour of the broken edges and of the pieces, how light the dust is (0 = none), how rough it is, and the group of its sounds. */
	struct FStuff
	{
		FLinearColor Edge, Piece;
		float Dust, Rough;
		const TCHAR* Sound;
	};
	const FStuff& StuffOf(ATTBreach::EMatter Matter)
	{
		static const FStuff All[] = {
			{{1.f, 1.f, 1.f}, {0.07f, 0.13f, 0.03f}, 0.f, 0.9f, TEXT("Hedge")},
			{{0.44f, 0.20f, 0.13f}, {0.40f, 0.18f, 0.12f}, 0.42f, 0.95f, TEXT("Brick")},
			{{0.42f, 0.40f, 0.36f}, {0.38f, 0.36f, 0.33f}, 0.48f, 0.95f, TEXT("Brick")},
			{{0.30f, 0.32f, 0.34f}, {0.24f, 0.26f, 0.28f}, 0.25f, 0.35f, TEXT("Metal")},
			{{0.055f, 0.045f, 0.065f}, {0.05f, 0.04f, 0.06f}, 0.14f, 0.18f, TEXT("Glass")},
			{{0.60f, 0.42f, 0.33f}, {0.62f, 0.56f, 0.49f}, 0.62f, 0.95f, TEXT("Brick")},
			{{0.40f, 0.41f, 0.42f}, {0.42f, 0.44f, 0.46f}, 0.5f, 0.9f, TEXT("Glass")},
			{{0.44f, 0.20f, 0.13f}, {0.40f, 0.18f, 0.12f}, 0.42f, 0.95f, TEXT("Brick")},
			{{0.44f, 0.43f, 0.41f}, {0.42f, 0.41f, 0.39f}, 0.55f, 0.95f, TEXT("")},
			{{0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, 0.3f, 0.9f, TEXT("")}};
		return All[static_cast<int32>(Matter)];
	}

	/** What the front of a house is made of. */
	ATTBreach::EMatter MatterOf(const TTHouse::House& H)
	{
		return H.bBase ? ATTBreach::EMatter::Steel : static_cast<ATTBreach::EMatter>(static_cast<int32>(ATTBreach::EMatter::Plaster) + FMath::Clamp(H.Style, 0, 3));
	}

	/** Axes that belong together, each with its size. X follows from the other two. */
	FTransform Axes(const FVector& Y, const FVector& Z, const FVector& Origin, const FVector& Size)
	{
		return FTransform(FMatrix(FVector::CrossProduct(Y, Z), Y, Z, FVector::ZeroVector).ToQuat(), Origin, Size);
	}
}

ATTBreach::ATTBreach()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
}

ATTBreach* ATTBreach::Get(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	return GM ? GM->Breach.Get() : nullptr;
}

ATTCityGenerator* ATTBreach::City() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return GM ? GM->City.Get() : nullptr;
}

ATTMazeMission* ATTBreach::Maze() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return GM ? GM->Mission.Get() : nullptr;
}

int32 ATTBreach::Tier() const
{
	const ATTMazeMission* M = Maze();
	return M ? FMath::Clamp(M->GetLevel() / TTStory::StepsPerTier, 0, TTStory::TierCount - 1) : 0;
}

FLinearColor ATTBreach::ColorOf(EMatter Matter) { return StuffOf(Matter).Piece; }
float ATTBreach::DustOf(EMatter Matter) { return StuffOf(Matter).Dust; }
float ATTBreach::RoughOf(EMatter Matter) { return StuffOf(Matter).Rough; }
const TCHAR* ATTBreach::SoundOf(EMatter Matter) { return StuffOf(Matter).Sound; }

// ---- which wall -------------------------------------------------------------------------------------------

bool ATTBreach::WhichWall(const FHitResult& Hit, int32& Key) const
{
	const UPrimitiveComponent* Part = Hit.GetComponent();
	const FVector At = Hit.ImpactPoint;
	if (!Part)
	{
		return false;
	}
	if (const ATTMazeMission* M = Maze(); M && M->IsWall(Part, Hit.Item))
	{
		// Walls stand on the lines between the cells, posts where the lines meet.
		const TTMaze::Maze& Z = M->GetMaze();
		const double U = (At.X - TTMaze::OriginX) / TTMaze::CellSize, V = (At.Y - Z.MinY()) / TTMaze::CellSize, Half = TTMaze::WallThickness * 0.5;
		const int32 LineI = FMath::RoundToInt32(U), LineJ = FMath::RoundToInt32(V), I = FMath::FloorToInt32(U), J = FMath::FloorToInt32(V);
		const double OffX = FMath::Abs(U - LineI) * TTMaze::CellSize, OffY = FMath::Abs(V - LineJ) * TTMaze::CellSize;
		TTMaze::Cell Cell;
		int32 Dir = 0;
		if (OffX < Half + 1.0 && OffY >= Half)
		{
			Cell = LineI > 0 ? TTMaze::Cell(LineI - 1, J) : TTMaze::Cell(0, J);
			Dir = LineI > 0 ? 0 : 2;
		}
		else if (OffY < Half + 1.0 && OffX >= Half)
		{
			Cell = LineJ > 0 ? TTMaze::Cell(I, LineJ - 1) : TTMaze::Cell(I, 0);
			Dir = LineJ > 0 ? 1 : 3;
		}
		else
		{
			return false;
		}
		if (!M->FindWall(Cell, Dir))
		{
			return false;
		}
		Key = KeyOfMaze(Cell, Dir);
		return true;
	}
	const ATTCityGenerator* C = City();
	const ATTHouses* Houses = ATTHouses::Get(this);
	const int32 House = C && Houses && C->IsFront(Part) ? Houses->At(At, 5.0) : INDEX_NONE;
	if (House == INDEX_NONE)
	{
		return false;
	}
	const TTHouse::House& H = Houses->GetHouse(House);
	const int32 Level = FMath::FloorToInt32((At.Z - TTLogic::SidewalkHeight) / TTHouse::Storey);
	if (Level < 0 || Level >= H.Floors)
	{
		return false;
	}
	const TTHouse::House Part_ = TTHouse::PartOf(H, Level);
	const double X = At.X - H.At.X, Y = At.Y - H.At.Y;
	const auto In = [](double Off, double Half) { return FMath::Abs(Off) > Half - TTHouse::Wall - 1.0 && FMath::Abs(Off) < Half + 2.0; };
	const bool bX = In(X, Part_.SizeX * 0.5), bY = In(Y, Part_.SizeY * 0.5);
	if (bX == bY)
	{
		return false; // a corner, or a roof
	}
	Key = KeyOfHouse(House, bX ? 0 : 1, (bX ? X : Y) > 0.0 ? 1 : -1, Level >= TTHouse::LowFloors(H.Floors));
	return true;
}

ATTBreach::FFace ATTBreach::MakeFace(int32 Key) const
{
	if (const FFace* Known = Faces.Find(Key))
	{
		return *Known;
	}
	FFace F;
	if (Key < 0)
	{
		const TTMaze::Maze& Z = Maze()->GetMaze();
		const int32 Number = -1 - Key, K = Tier();
		F.Dir = Number % 4;
		F.Cell = TTMaze::Cell(Number / 4 / 128, Number / 4 % 128);
		F.Side = F.Dir % 2;
		F.Foot = TT::ToVector(TTMaze::CellCenter(Z, F.Cell) + TTLogic::DirVec(F.Dir) * (TTMaze::CellSize * 0.5), TTMaze::FloorTop);
		F.Thick = TTMaze::WallThickness;
		F.Out = F.Thick * 0.5;
		F.Wide = TTMaze::CellSize;
		F.Full = TTBreach::MazeHealth(K, !Z.InBounds(TTMaze::Maze::Step(F.Cell, F.Dir)));
		F.Soft = TTBreach::MazeSoft(K);
		F.Matter = static_cast<EMatter>(K);
		return F;
	}
	F.House = Key / 8;
	F.Side = Key / 4 % 2;
	F.Sign = Key / 2 % 2 ? 1 : -1;
	F.bTop = Key % 2 != 0;
	const TTHouse::House& H = ATTHouses::Get(this)->GetHouse(F.House);
	const TTHouse::House Part = TTHouse::PartOf(H, F.bTop ? H.Floors : 0);
	F.Foot = TT::ToVector(H.At, TTLogic::SidewalkHeight);
	F.Thick = TTHouse::Wall;
	F.Out = (F.Side ? Part.SizeY : Part.SizeX) * 0.5;
	F.Wide = F.Side ? Part.SizeX : Part.SizeY;
	F.Full = TTBreach::HouseHealth(H.Style);
	F.Soft = TTBreach::HouseSoft(H.Style);
	F.Matter = ::MatterOf(H);
	return F;
}

bool ATTBreach::PanelAt(const FFace& F, const FVector& Where, int32& Level, TTBreach::Panel& Out) const
{
	const double A = FVector::DotProduct(Where - F.Foot, F.Along()), Up = FMath::Max(0.0, Where.Z - F.Foot.Z);
	Level = 0;
	if (F.IsMaze())
	{
		Out = TTBreach::MazePanelAt(A, Up);
		return Out.IsValid();
	}
	const TTHouse::House& H = ATTHouses::Get(this)->GetHouse(F.House);
	const int32 Low = TTHouse::LowFloors(H.Floors);
	Level = FMath::Clamp(FMath::FloorToInt32(Up / TTHouse::Storey), F.bTop ? Low : 0, (F.bTop ? H.Floors : Low) - 1);
	Out = TTBreach::HousePanelAt(F.Wide, A, Up - Level * TTHouse::Storey);
	return Out.IsValid();
}

TTBreach::Rect ATTBreach::RectOf(const FFace& F, int32 Level, const TTBreach::Panel& P) const
{
	if (F.IsMaze())
	{
		return TTBreach::MazeRect(P);
	}
	TTBreach::Rect R = TTBreach::HouseRect(F.Wide, P);
	R.Z0 += Level * TTHouse::Storey;
	R.Z1 += Level * TTHouse::Storey;
	return R;
}

FBox ATTBreach::BoxOf(const FFace& F, const TTBreach::Rect& R) const
{
	FBox Box(ForceInit);
	Box += F.At(R.A0, R.Z0, -F.Thick * 0.5);
	Box += F.At(R.A1, R.Z1, F.Thick * 0.5);
	return Box;
}

ATTBreach::EMatter ATTBreach::MatterOf(const FHitResult& Hit) const
{
	const UPrimitiveComponent* Part = Hit.GetComponent();
	if (const ATTMazeMission* M = Maze(); M && Part && (Part == M->GetWalls() || M->IsWall(Part, Hit.Item)))
	{
		return static_cast<EMatter>(Tier());
	}
	const ATTHouses* Houses = ATTHouses::Get(this);
	const int32 House = Part && City() && Houses && City()->IsFront(Part) ? Houses->At(Hit.ImpactPoint, 5.0) : INDEX_NONE;
	return House == INDEX_NONE ? EMatter::None : ::MatterOf(Houses->GetHouse(House));
}

// ---- damage -----------------------------------------------------------------------------------------------

ATTBreach::FStruck ATTBreach::Struck(const FHitResult& Hit, const FVector& Dir, TTWeapons::Weapon Weapon, double Damage, double Share)
{
	FStruck Out;
	int32 Key = 0, Level = 0;
	TTBreach::Panel P;
	if (!WhichWall(Hit, Key))
	{
		return Out;
	}
	const FFace F = MakeFace(Key);
	if (!PanelAt(F, Hit.ImpactPoint, Level, P))
	{
		return Out;
	}
	Out.bWall = true;
	Out.Soft = F.Soft;
	Out.bFell = Harm(Key, Level, P, Damage * TTBreach::WallShare(Weapon) * Share, Hit.ImpactPoint, F.Normal() * (FVector::DotProduct(Dir, F.Normal()) > 0.0 ? -1.0 : 1.0));
	if (const FFace* Known = Share >= 1.0 && !bSaid ? Faces.Find(Key) : nullptr)
	{
		const double* Left = Known->Left.Find(IdOf(Level, P));
		if (ATTGameMode* GM = Left && TTBreach::Stage(*Left) > 0 ? ATTGameMode::Get(this) : nullptr)
		{
			bSaid = true;
			GM->ShowMessage(TEXT("WALLS BREAK - GO ON AND MAKE A WAY"), 2.5f, FLinearColor(1.f, 0.92f, 0.75f));
		}
	}
	return Out;
}

void ATTBreach::Beside(const TArray<TTGlass::FPane>& Panes, TTWeapons::Weapon Weapon, double Damage)
{
	for (const TTGlass::FPane& Q : Panes)
	{
		const TTHouse::House& H = ATTHouses::Get(this)->GetHouse(Q.House);
		const int32 Key = KeyOfHouse(Q.House, Q.Side, Q.Sign, Q.Level >= TTHouse::LowFloors(H.Floors));
		const FFace F = MakeFace(Key);
		int32 Level = 0;
		TTBreach::Panel P;
		if (PanelAt(F, Q.At, Level, P))
		{
			const bool bOutwards = FVector::DotProduct(Q.Beyond - Q.At, F.Normal()) > 0.0;
			Harm(Key, Level, P, Damage * TTBreach::WallShare(Weapon) * TTBreach::Pane, Q.At, F.Normal() * (bOutwards ? -1.0 : 1.0));
		}
	}
}

bool ATTBreach::Harm(int32 Key, int32 Level, const TTBreach::Panel& P, double Damage, const FVector& Where, const FVector& Normal)
{
	FFace& F = Faces.Contains(Key) ? Faces[Key] : Faces.Add(Key, MakeFace(Key));
	const int32 Id = IdOf(Level, P);
	const double Was = F.Left.Contains(Id) ? F.Left[Id] : 1.0;
	if (Damage <= 0.0 || Was <= 0.0)
	{
		return false;
	}
	double Left = Was - Damage / F.Full;
	F.Last = GetWorld()->GetTimeSeconds();
	if (Left <= 0.0 && !F.IsMaze() && !ATTHouses::Get(this)->Peek(F.House, Level))
	{
		// Nobody could see the room behind it: it falls when that is there.
		Left = FMath::Min(Was, 0.01);
		if (!Due.ContainsByPredicate([&](const FDue& D) { return D.Key == Key && IdOf(D.Level, D.At) == Id; }))
		{
			Due.Add({Key, Level, P, Normal, F.Last});
		}
	}
	F.Left.Add(Id, FMath::Max(0.0, Left));
	const int32 Now = TTBreach::Stage(Left);
	if (Now == TTBreach::Stage(Was))
	{
		return false;
	}
	bChanged = true;
	if (Now < 3)
	{
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			FX->Crack(Where, Normal, F.Matter, Now > 1);
		}
		return false;
	}
	Fall(F, Level, P, Normal);
	return true;
}

void ATTBreach::Fall(FFace& F, int32 Level, const TTBreach::Panel& P, const FVector& Normal)
{
	FHole Hole{Level, P, RectOf(F, Level, P)};
	F.Holes.Add(Hole);
	if (F.IsMaze())
	{
		NotePassage(F);
	}
	else
	{
		ATTHouses::Get(this)->BreakPanes(F.House, Level, F.Side, F.Sign, Hole.Space.A0, Hole.Space.A1, Hole.Space.Z0, Hole.Space.Z1);
	}
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Crumble(BoxOf(F, Hole.Space), Normal, F.Matter, static_cast<float>(F.IsMaze() ? TTMaze::FloorTop : ATTCityGenerator::RoomFloor + Level * TTHouse::Storey));
	}
	Remark(F, BoxOf(F, Hole.Space).GetCenter());
}

void ATTBreach::Remark(const FFace& F, const FVector& Middle) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (F.IsMaze())
	{
		ATTRobber* Best = nullptr;
		double Least = TTCalls::WallRange;
		for (TActorIterator<ATTRobber> It(GetWorld()); It; ++It)
		{
			if (const double Far = FVector::Dist2D(It->GetActorLocation(), Middle); Far < Least && !It->IsDead() && It->HasKin())
			{
				Least = Far;
				Best = *It;
			}
		}
		if (Best)
		{
			Best->Cry(TEXT("Wall"));
		}
	}
	else if (GM && GM->Folk)
	{
		GM->Folk->WallFell(F.House);
	}
	if (Player && GM->Effects && !Player->IsDead() && !Player->IsInVehicle() && FVector::Dist2D(Player->GetActorLocation(), Middle) < TTCalls::BreakRange && FMath::FRand() < TTCalls::BreakShare)
	{
		GM->Effects->CallOwn(TEXT("Break"));
	}
}

bool ATTBreach::IsOnRubble(const FVector& Feet) const
{
	for (const TPair<int32, FFace>& Pair : Faces)
	{
		const FFace& F = Pair.Value;
		const FVector Off = Feet - F.Foot;
		if (F.Holes.IsEmpty() || F.Matter == EMatter::Hedge || FMath::Abs(FVector::DotProduct(Off, F.Normal()) - F.Middle()) > TTSteps::RubbleReach)
		{
			continue;
		}
		const double A = FVector::DotProduct(Off, F.Along());
		if (F.Holes.ContainsByPredicate([&](const FHole& H) { return A > H.Space.A0 - 60.0 && A < H.Space.A1 + 60.0 && FMath::Abs(Off.Z - (F.IsMaze() ? 0.0 : H.Level * TTHouse::Storey)) < 80.0; }))
		{
			return true;
		}
	}
	return false;
}

bool ATTBreach::Behind(const FHitResult& Hit, const FVector& Dir, FVector& Out) const
{
	int32 Key = 0;
	if (!WhichWall(Hit, Key))
	{
		return false;
	}
	const FFace F = MakeFace(Key);
	const double Off = FVector::DotProduct(Hit.ImpactPoint - F.Foot, F.Normal()) - F.Middle(), Speed = FVector::DotProduct(Dir, F.Normal());
	if (FMath::Abs(Speed) < 1.0e-3)
	{
		return false; // along the wall
	}
	const double Way = ((Speed > 0.0 ? 0.5 : -0.5) * F.Thick - Off) / Speed;
	if (Way < -1.0 || Way > Deepest)
	{
		return false;
	}
	Out = Hit.ImpactPoint + Dir * (FMath::Max(0.0, Way) + 2.0);
	if (!F.IsMaze() && FMath::FloorToInt32((Out.Z - F.Foot.Z) / TTHouse::Storey) >= ATTHouses::Get(this)->GetFloorsBuilt(F.House))
	{
		return false; // there is nothing in this house so far up
	}
	return !GetWorld()->OverlapAnyTestByObjectType(Out, FQuat::Identity, TT::StaticObjects(), FCollisionShape::MakeSphere(1.f));
}

int32 ATTBreach::Blast(TTWeapons::Weapon Weapon, const FVector& Where, double Share)
{
	const double Reach = TTBreach::BlastReach(Weapon);
	const FVector Eye = Where + FVector(0.0, 0.0, 25.0);
	struct FMet
	{
		int32 Key, Level;
		TTBreach::Panel P;
		double Damage;
		FVector At, Normal;
	};
	TArray<FMet> Met;
	const auto Look = [&](int32 Key, int32 Level, int32 Columns)
	{
		const FFace F = MakeFace(Key);
		for (int32 Column = 0; Column < Columns; ++Column) for (int32 Row = 0; Row < TTBreach::Rows; ++Row)
		{
			TTBreach::Panel P;
			P.Column = Column;
			P.Row = Row;
			if (const double* Left = F.Left.Find(IdOf(Level, P)); Left && *Left <= 0.0)
			{
				continue;
			}
			const FBox Box = BoxOf(F, RectOf(F, Level, P));
			const FVector At = Box.ExpandBy(FVector(0.0, 0.0, -2.0)).GetClosestPointTo(Eye), Way = At - Eye;
			const double Far = Way.Size();
			if (Far >= Reach)
			{
				continue;
			}
			FHitResult Hit;
			int32 Other = 0;
			// Nothing else may be between.
			if (Far > 5.0 && TTGlass::Trace(this, Hit, Eye, At, TT::StaticObjects(), FCollisionQueryParams(SCENE_QUERY_STAT(TTBlastWall), false)) && Hit.Distance < Far - 30.0 && !(WhichWall(Hit, Other) && Other == Key))
			{
				continue;
			}
			Met.Add({Key, Level, P, TTBreach::BlastOnWall(Weapon, Far) * Share, At, F.Normal() * (FVector::DotProduct(Way, F.Normal()) > 0.0 ? -1.0 : 1.0)});
		}
	};
	if (const ATTMazeMission* M = Reach > 0.0 ? Maze() : nullptr; M && M->IsInMaze(Where, static_cast<float>(Reach)))
	{
		const TTMaze::Maze& Z = M->GetMaze();
		const int32 I0 = FMath::FloorToInt32((Where.X - TTMaze::OriginX) / TTMaze::CellSize), J0 = FMath::FloorToInt32((Where.Y - Z.MinY()) / TTMaze::CellSize);
		TSet<int32> Seen;
		for (int32 I = I0 - 1; I <= I0 + 1; ++I) for (int32 J = J0 - 1; J <= J0 + 1; ++J) for (int32 D = 0; D < 4; ++D)
		{
			TTMaze::Cell Cell(I, J);
			int32 Dir = D;
			if (!Z.InBounds(Cell) || !M->FindWall(Cell, Dir) || Seen.Contains(KeyOfMaze(Cell, Dir)))
			{
				continue;
			}
			Seen.Add(KeyOfMaze(Cell, Dir));
			Look(KeyOfMaze(Cell, Dir), 0, TTBreach::MazeColumns);
		}
	}
	const ATTHouses* Houses = Reach > 0.0 ? ATTHouses::Get(this) : nullptr;
	for (int32 K = 0; Houses && K < Houses->Num(); ++K)
	{
		const TTHouse::House& H = Houses->GetHouse(K);
		if (!TTHouse::Contains(H, TT::ToVec2(Where), Reach))
		{
			continue;
		}
		const int32 Mine = FMath::FloorToInt32((Eye.Z - TTLogic::SidewalkHeight) / TTHouse::Storey);
		for (int32 Level = FMath::Max(0, Mine - 1); Level <= FMath::Min(H.Floors - 1, Mine + 1); ++Level) for (int32 Side = 0; Side < 2; ++Side) for (const int32 Sign : {-1, 1})
		{
			const TTHouse::House Part = TTHouse::PartOf(H, Level);
			Look(KeyOfHouse(K, Side, Sign, Level >= TTHouse::LowFloors(H.Floors)), Level, TTBreach::ColumnsOf(Side ? Part.SizeX : Part.SizeY));
		}
	}
	int32 Fell = 0;
	for (const FMet& One : Met)
	{
		Fell += Harm(One.Key, One.Level, One.P, One.Damage, One.At, One.Normal) ? 1 : 0;
	}
	return Fell;
}

// ---- holes ------------------------------------------------------------------------------------------------

bool ATTBreach::Carved(const FFace& F, int32 Column) const
{
	int32 Rows = 0;
	for (const FHole& H : F.Holes)
	{
		Rows += H.At.Column == Column && H.At.Row < TTBreach::WalkRows ? 1 : 0;
	}
	return Rows >= TTBreach::WalkRows;
}

void ATTBreach::NotePassage(FFace& F)
{
	F.Gaps.Reset();
	for (int32 Column = 0; Column < TTBreach::MazeColumns; ++Column)
	{
		if (Carved(F, Column))
		{
			F.Gaps.Add(Column);
		}
	}
	if (ATTMazeMission* M = F.Gaps.IsEmpty() ? nullptr : Maze(); M && !M->GetMaze().IsOpen(F.Cell, F.Dir))
	{
		M->OpenWay(F.Cell, F.Dir);
	}
}

void ATTBreach::AddGap(const TTMaze::Cell& From, const TTMaze::Cell& To, double Z, TArray<FVector>& Points) const
{
	const ATTMazeMission* M = MazeHoles > 0 ? Maze() : nullptr;
	for (int32 D = 0; M && D < 4; ++D)
	{
		if (TTMaze::Maze::Step(From, D) != To)
		{
			continue;
		}
		TTMaze::Cell Cell = From;
		int32 Dir = D;
		const FFace* F = M->FindWall(Cell, Dir) ? Faces.Find(KeyOfMaze(Cell, Dir)) : nullptr;
		if (!F || F->Gaps.IsEmpty())
		{
			return;
		}
		if (const double Off = TTBreach::GapAlong(F->Gaps.Contains(1) ? 1 : F->Gaps[0]); FMath::Abs(Off) > 1.0)
		{
			const FVector Middle = F->Foot + F->Along() * Off, Way = TT::ToVector(TTLogic::DirVec(D)) * 85.0;
			for (const FVector& P : {Middle - Way, Middle + Way})
			{
				Points.Add(FVector(P.X, P.Y, Z));
			}
		}
		return;
	}
}

// ---- whole again ------------------------------------------------------------------------------------------

void ATTBreach::Mend(int32 Key, TFunctionRef<bool(int32)> Keep)
{
	FFace* F = Faces.Find(Key);
	if (!F)
	{
		return;
	}
	F->Holes.RemoveAll([&](const FHole& H) { return !Keep(H.Level); });
	for (auto It = F->Left.CreateIterator(); It; ++It)
	{
		if (!Keep(It.Key() / 1024))
		{
			It.RemoveCurrent();
		}
	}
	Due.RemoveAll([&](const FDue& D) { return D.Key == Key && !Keep(D.Level); });
	if (ATTHouses* Houses = F->IsMaze() ? nullptr : ATTHouses::Get(this))
	{
		Houses->NewPanes(F->House, F->Side, F->Sign, [&](int32 Level) { return !Keep(Level); });
	}
	bChanged = true;
	if (F->Left.IsEmpty())
	{
		Faces.Remove(Key);
	}
}

void ATTBreach::NewMaze()
{
	for (auto It = Faces.CreateIterator(); It; ++It)
	{
		if (It.Value().IsMaze())
		{
			It.RemoveCurrent();
			bChanged = true;
		}
	}
	if (bChanged)
	{
		Show();
	}
}

void ATTBreach::MendMaze()
{
	if (ATTMazeMission* M = Maze())
	{
		M->CloseWays();
	}
	NewMaze();
}

void ATTBreach::Leave(int32 House)
{
	TArray<int32> Keys;
	for (const TPair<int32, FFace>& F : Faces)
	{
		if (F.Value.House == House)
		{
			Keys.Add(F.Key);
		}
	}
	for (const int32 Key : Keys)
	{
		Mend(Key, [](int32 Level) { return Level < ATTCityGenerator::AlwaysBuilt; });
	}
	if (!Keys.IsEmpty())
	{
		Show();
	}
}

void ATTBreach::Clear()
{
	for (auto It = Faces.CreateIterator(); It; ++It)
	{
		if (!It.Value().IsMaze())
		{
			It.RemoveCurrent();
			bChanged = true;
		}
	}
	Due.RemoveAll([](const FDue& D) { return D.Key >= 0; });
}

void ATTBreach::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTHouses* Houses = ATTHouses::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Houses)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 K = Due.Num() - 1; K >= 0; --K)
	{
		const FDue D = Due[K];
		const FFace* F = Faces.Find(D.Key);
		const bool bThere = F && Houses->GetFloorsBuilt(F->House) > D.Level;
		if (bThere || !F || Now - D.Since > LongestWait)
		{
			Due.RemoveAt(K);
		}
		if (bThere)
		{
			Harm(D.Key, D.Level, D.At, 1.0e6, F->At((RectOf(*F, D.Level, D.At).A0 + RectOf(*F, D.Level, D.At).A1) * 0.5, RectOf(*F, D.Level, D.At).Z0), D.Normal);
		}
	}
	if (const FFace* First = Due.IsEmpty() ? nullptr : Faces.Find(Due[0].Key))
	{
		ATTHouses::Get(this)->Peek(First->House, Due[0].Level); // a blast between two towers opens both, one after the other
	}
	if (Pawn && (Wait -= DeltaSeconds) <= 0.f)
	{
		Wait = 0.5f;
		TArray<int32> Far;
		for (const TPair<int32, FFace>& F : Faces)
		{
			if (!F.Value.IsMaze() && Now - F.Value.Last > MendAfter && FVector::Dist2D(F.Value.Foot, Pawn->GetActorLocation()) > MendBeyond)
			{
				Far.Add(F.Key);
			}
		}
		for (const int32 Key : Far)
		{
			Mend(Key, [](int32) { return false; });
		}
	}
	if (bChanged)
	{
		Show();
	}
}

// ---- what one sees ----------------------------------------------------------------------------------------

void ATTBreach::MakeLayers()
{
	if (!RuinLayers.IsEmpty())
	{
		return;
	}
	static const TCHAR* Names[RuinKinds] = {TEXT("SM_RuinJag"), TEXT("SM_RuinShard"), TEXT("SM_RuinTwig"), TEXT("SM_RuinCrack1"), TEXT("SM_RuinCrack2"), TEXT("SM_RuinRubble")};
	for (const TCHAR* Name : Names)
	{
		UInstancedStaticMeshComponent* Layer = TTArt::Layer(this, Name, TTArt::Mesh(Name), TTArt::Material(TEXT("M_Ruin")), false);
		Layer->SetNumCustomDataFloats(4);
		Layer->SetCullDistances(0, 9000);
		Layer->SetAffectDistanceFieldLighting(false);
		RuinLayers.Add(Layer);
	}
	RuinLayers[Crack1]->SetCastShadow(false);
	RuinLayers[Crack2]->SetCastShadow(false);
}

void ATTBreach::Show()
{
	bChanged = false;
	MakeLayers();
	for (int32 K = 0; K < RuinKinds; ++K)
	{
		Put[K].Reset();
		Tints[K].Reset();
	}
	TArray<ATTCityGenerator::FHoled> Fronts;
	TArray<ATTMazeMission::FHoled> Walls;
	for (const TPair<int32, FFace>& Pair : Faces)
	{
		const FFace& F = Pair.Value;
		Ruin(F);
		if (F.Holes.IsEmpty())
		{
			continue;
		}
		std::vector<TTBreach::Rect> Holes;
		for (const FHole& H : F.Holes)
		{
			Holes.push_back(H.Space);
		}
		if (F.IsMaze())
		{
			Walls.Add({F.Cell, F.Dir, Holes, !F.Gaps.IsEmpty()});
		}
		else
		{
			Fronts.Add({F.House, F.Side, F.Sign, F.bTop, Holes});
		}
	}
	MazeHoles = Walls.Num();
	if (ATTCityGenerator* C = City())
	{
		C->ShowHoles(Fronts);
	}
	if (ATTMazeMission* M = Maze())
	{
		M->ShowHoles(Walls);
	}
	for (int32 K = 0; K < RuinKinds; ++K)
	{
		UInstancedStaticMeshComponent* Layer = RuinLayers[K];
		if (Put[K].IsEmpty() && !Layer->GetInstanceCount())
		{
			continue;
		}
		Layer->ClearInstances();
		Layer->AddInstances(Put[K], false, true);
		for (int32 N = 0; N < Put[K].Num(); ++N)
		{
			const FLinearColor& C = Tints[K][N];
			const float Data[4] = {C.R, C.G, C.B, C.A};
			Layer->SetCustomData(N, MakeArrayView(Data), false);
		}
		Layer->MarkRenderStateDirty();
	}
}

void ATTBreach::Ruin(const FFace& F)
{
	const FStuff& Stuff = StuffOf(F.Matter);
	const FVector Up = FVector::UpVector, N = F.Normal(), Along = F.Along();
	const auto Add = [this](ERuin Kind, const FTransform& Where, const FLinearColor& Tint, float Rough) { Put[Kind].Add(Where); Tints[Kind].Add(FLinearColor(Tint.R, Tint.G, Tint.B, Rough)); };
	const ERuin Edge = F.Matter == EMatter::Hedge ? Twig : F.Matter == EMatter::Steel || F.Matter == EMatter::Obsidian ? Shard : Jag;
	const auto Gone = [&F](int32 Level, int32 Column, int32 Row) { return F.Holes.ContainsByPredicate([=](const FHole& H) { return H.Level == Level && H.At.Column == Column && H.At.Row == Row; }); };

	// Is there a wall at this place of the whole one? Not where a door is.
	double Top = TTMaze::WallHeight;
	std::vector<TTHouse::Door> Doors;
	if (!F.IsMaze())
	{
		const TTHouse::House& H = ATTHouses::Get(this)->GetHouse(F.House);
		Top = (F.bTop ? H.Floors : TTHouse::LowFloors(H.Floors)) * TTHouse::Storey;
		for (const TTHouse::Door& D : F.bTop ? std::vector<TTHouse::Door>() : TTHouse::Doors(H))
		{
			if (D.Side == F.Side && (F.Side ? D.Out.Y : D.Out.X) * F.Sign > 0.0)
			{
				Doors.push_back(D);
			}
		}
	}
	const auto Solid = [&](double A, double Z)
	{
		for (const TTHouse::Door& D : Doors)
		{
			if (FMath::Abs(A - D.Along) < TTHouse::DoorWidth * 0.5 && Z < TTHouse::DoorHeight)
			{
				return false;
			}
		}
		return FMath::Abs(A) < F.Wide * 0.5 && Z > 0.0 && Z < Top;
	};

	for (const TPair<int32, double>& Pair : F.Left)
	{
		const int32 Stage = TTBreach::Stage(Pair.Value);
		if (Stage != 1 && Stage != 2)
		{
			continue;
		}
		TTBreach::Panel P;
		const int32 Level = Pair.Key / 1024;
		P.Column = Pair.Key % 1024 / 4;
		P.Row = Pair.Key % 4;
		const TTBreach::Rect R = RectOf(F, Level, P);
		const double Turn = FMath::Fmod(P.Column * 2.4 + P.Row * 1.7 + Level, UE_DOUBLE_TWO_PI), Size = FMath::Min(1.12, (R.A1 - R.A0) / 124.0);
		for (const double Face : {-1.0, 1.0})
		{
			const FVector Y = FVector::CrossProduct(Up, N * Face);
			Add(Stage == 2 ? Crack2 : Crack1, Axes(Y * FMath::Cos(Turn) + Up * FMath::Sin(Turn), Up * FMath::Cos(Turn) - Y * FMath::Sin(Turn), F.At((R.A0 + R.A1) * 0.5, (R.Z0 + R.Z1) * 0.5, Face * (F.Thick * 0.5 + 0.4)), FVector(1.0, Size, Size)),
				FLinearColor::White, 0.95f);
		}
	}

	struct FPile
	{
		double A = 0.0;
		int32 Level = 0, Column = 0, Count = 0;
	};
	TMap<int32, FPile> Piles;
	for (const FHole& H : F.Holes)
	{
		const TTBreach::Rect& R = H.Space;
		const double A = (R.A0 + R.A1) * 0.5, Z = (R.Z0 + R.Z1) * 0.5, Wide = R.A1 - R.A0, High = R.Z1 - R.Z0;
		const auto Strip = [&](double SA, double SZ, const FVector& Way, const FVector& Into, double Long) { Add(Edge, Axes(Way, Into, F.At(SA, SZ), FVector(F.Thick * 1.04, Long, 100.0) / 100.0), Stuff.Edge, Stuff.Rough); };
		const int32 C = H.At.Column, Row = H.At.Row;
		if (!Gone(H.Level, C - 1, Row) && Solid(R.A0 - 3.0, Z))
		{
			Strip(R.A0, Z, Up, Along, High);
		}
		if (!Gone(H.Level, C + 1, Row) && Solid(R.A1 + 3.0, Z))
		{
			Strip(R.A1, Z, Up, -Along, High);
		}
		if (Row > 0 && !Gone(H.Level, C, Row - 1) && Solid(A, R.Z0 - 3.0))
		{
			Strip(A, R.Z0, Along, Up, Wide);
		}
		if (Row + 1 < TTBreach::Rows ? !Gone(H.Level, C, Row + 1) && Solid(A, R.Z1 + 3.0) : !F.IsMaze())
		{
			Strip(A, R.Z1, Along, -Up, Wide);
		}
		FPile& Pile = Piles.FindOrAdd(H.Level * 1024 + C);
		Pile.A = A;
		Pile.Level = H.Level;
		Pile.Column = C;
		++Pile.Count;
	}
	for (const TPair<int32, FPile>& Pair : Piles)
	{
		const FPile& P = Pair.Value;
		for (const int32 Side : {-1, 1})
		{
			const bool bInside = F.IsMaze() || Side != F.Sign;
			if (!bInside && P.Level)
			{
				continue; // it fell to the street
			}
			FVector Where = F.At(P.A, 0.0, Side * (F.Thick * 0.5 + 28.0 + 10.0 * (P.Column % 3)));
			Where.Z = F.IsMaze() ? TTMaze::FloorTop + 0.5 : bInside ? ATTCityGenerator::RoomFloor + P.Level * TTHouse::Storey + 0.5 : TTLogic::SidewalkHeight + 0.5;
			const double Size = 0.42 + 0.17 * P.Count;
			Add(Rubble, FTransform(FRotator(0.0, FMath::RadiansToDegrees(P.Column * 2.1 + Side), 0.0), Where, FVector(Size)), F.Matter == EMatter::Hedge ? FLinearColor(0.11f, 0.17f, 0.06f) : Stuff.Edge, Stuff.Rough);
		}
	}
}

int32 ATTBreach::CountHoles() const
{
	int32 Count = 0;
	for (const TPair<int32, FFace>& F : Faces)
	{
		Count += F.Value.Holes.Num();
	}
	return Count;
}

int32 ATTBreach::CountHurt() const
{
	int32 Count = 0;
	for (const TPair<int32, FFace>& F : Faces)
	{
		Count += F.Value.Left.Num();
	}
	return Count;
}

int32 ATTBreach::CountLost() const
{
	int32 Count = 0;
	for (const TPair<int32, FFace>& F : Faces)
	{
		for (const FHole& Hole : F.Value.Holes)
		{
			Count += !F.Value.IsMaze() && Hole.Level >= ATTHouses::Get(this)->GetFloorsBuilt(F.Value.House) ? 1 : 0;
		}
	}
	return Count;
}

int32 ATTBreach::CountRuins() const
{
	int32 Count = 0;
	for (const UInstancedStaticMeshComponent* Layer : RuinLayers)
	{
		Count += Layer->GetInstanceCount();
	}
	return Count;
}

double ATTBreach::GetLeft(const FVector& OnWall) const
{
	double Best = 1.0;
	for (const TPair<int32, FFace>& F : Faces)
	{
		int32 Level = 0;
		TTBreach::Panel P;
		if (FMath::Abs(FVector::DotProduct(OnWall - F.Value.Foot, F.Value.Normal()) - F.Value.Middle()) <= F.Value.Thick * 0.5 + 2.0 && PanelAt(F.Value, OnWall, Level, P))
		{
			if (const double* Left = F.Value.Left.Find(IdOf(Level, P)))
			{
				Best = FMath::Min(Best, *Left);
			}
		}
	}
	return Best;
}
