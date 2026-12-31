#include "TTMazeMission.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DateTime.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTBitcoinBox.h"
#include "TTBreach.h"
#include "TTCityGenerator.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
#include "TTRobber.h"
#include "TTZombie.h"
#include "TTZombieLogic.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTVehicle.h"
#include "UObject/ConstructorHelpers.h"

ATTMazeMission::ATTMazeMission()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	// Sign over the entrance, readable from the city side (-X).
	const TTLogic::Vec2 Door(TTMaze::OriginX, TTMaze::DoorY);
	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Root);
	Sign->SetRelativeLocation(FVector(Door.X - 50.0, Door.Y, TTMaze::FloorTop + TTMaze::WallHeight + 140.0 + 68.0));
	Sign->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetWorldSize(90.f);
	Sign->SetText(FText::FromString(TEXT("VAULT MAZE")));
	Sign->SetTextRenderColor(FColor(255, 190, 40));
	// Looked for here, so that the packaged game contains it.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Letters(TT::SignMaterialPath());
	if (Letters.Succeeded())
	{
		Sign->SetTextMaterial(Letters.Object);
	}
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
}

float ATTMazeMission::Now() const
{
	return static_cast<float>(GetWorld()->GetTimeSeconds());
}

void ATTMazeMission::BeginPlay()
{
	Super::BeginPlay();
	BuildStaticGeometry();
	const uint32 Seed = static_cast<uint32>(FDateTime::Now().GetTicks() & 0x7fffffff) | 1u;
	StartRun(Seed);
}

void ATTMazeMission::BuildStaticGeometry()
{
	// Creates the instance layers once; BuildWalls() fills them for the current maze.
	if (bStaticBuilt)
	{
		return;
	}
	bStaticBuilt = true;
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TT::CubePath());
	FloorLayer = TTArt::Layer(this, TEXT("MazeFloor"), Cube, TTArt::Make(this, TEXT("M_Paving"), FLinearColor(0.17f, 0.155f, 0.14f)), true);
	ApronLayer = TTArt::Layer(this, TEXT("MazeApron"), Cube, TTArt::Make(this, TEXT("M_Paving"), FLinearColor(0.33f, 0.32f, 0.3f)), true);
	WallLayer = TTArt::Layer(this, TEXT("MazeWalls"), Cube, TTArt::Make(this, TEXT("M_Concrete"), FLinearColor(0.36f, 0.34f, 0.31f)), true);
	TTArt::FFinish Light;
	Light.Emissive = 2.2f;
	TrimLayer = TTArt::Layer(this, TEXT("MazeTrim"), Cube, TTArt::Make(this, TEXT("M_Solid"), FLinearColor(1.f, 0.5f, 0.08f), Light), false);
	CapLayer = TTArt::Layer(this, TEXT("MazeCaps"), Cube, TTArt::Make(this, TEXT("M_Solid"), FLinearColor(0.06f, 0.055f, 0.05f), {0.45f, 0.6f}), false);
	BollardLayer = TTArt::Layer(this, TEXT("MazeBollards"), TTArt::Mesh(TEXT("SM_Bollard"), TT::CylinderPath()), nullptr, true);
	TrimLayer->SetCastShadow(false);
	RestLayers = {TTArt::Layer(this, TEXT("MazeWallRest"), Cube, WallLayer->GetMaterial(0), true), TTArt::Layer(this, TEXT("MazeCapRest"), Cube, CapLayer->GetMaterial(0), false),
		TTArt::Layer(this, TEXT("MazeTrimRest"), Cube, TrimLayer->GetMaterial(0), false), TTArt::Layer(this, TEXT("MazeCarStops"), Cube, nullptr, true)};
	RestLayers[2]->SetCastShadow(false);
	RestLayers[3]->SetVisibility(false);
	RestLayers[3]->SetCollisionObjectType(ECC_WorldDynamic); // as the car stops of the city
	RestLayers[3]->SetCollisionResponseToAllChannels(ECR_Ignore);
	RestLayers[3]->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	for (int32 K = 0; K < 4; ++K)
	{
		GardenLayers.Add(TTArt::Layer(this, *FString::Printf(TEXT("Garden%d"), K), TTArt::Mesh(K < 3 ? ATTCityGenerator::TreeName(K) : TEXT("SM_Grass")), nullptr, false));
	}
	GardenLayers[3]->SetCastShadow(false);
	GardenLayers[3]->SetAffectDistanceFieldLighting(false);
	GardenLayers[3]->SetCullDistances(3800, 5200);
	UInstancedStaticMeshComponent* Trunks = TTArt::Layer(this, TEXT("Garden_Trunks"), Cube, nullptr, true);
	Trunks->SetVisibility(false);
	Trunks->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GardenLayers.Add(Trunks);

	Shutter = NewObject<UStaticMeshComponent>(this, TEXT("Shutter"));
	Shutter->SetupAttachment(GetRootComponent());
	Shutter->SetStaticMesh(Cube);
	Shutter->SetMaterial(0, TTArt::Make(this, TEXT("M_Solid"), FLinearColor(0.55f, 0.1f, 0.03f), {0.4f, 0.7f}));
	Shutter->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shutter->RegisterComponent();
	AddInstanceComponent(Shutter);
	UpdateShutter();
}

void ATTMazeMission::DressWalls()
{
	BuildStaticGeometry();
	const int32 Tier = FMath::Clamp(Level / TTStory::StepsPerTier, 0, TTStory::TierCount - 1);
	if (!WallLayer || !CapLayer || !TrimLayer || WallTier == Tier)
	{
		return;
	}
	WallTier = Tier;
	const TTStory::Walls& Walls = TTStory::WallsFor(Level);
	auto Color = [](const double (&C)[3]) { return FLinearColor(static_cast<float>(C[0]), static_cast<float>(C[1]), static_cast<float>(C[2])); };
	UMaterialInterface* Surface = TTArt::Material(*FString::Printf(TEXT("M_Wall%d"), Tier));
	WallLayer->SetMaterial(0, Surface);
	TTArt::FFinish Light;
	Light.Emissive = 2.2f;
	TrimLayer->SetMaterial(0, TTArt::Make(this, TEXT("M_Solid"), Color(Walls.Light), Light));
	// A hedge has leaves on top as well.
	CapLayer->SetMaterial(0, Tier == 0 ? Surface : TTArt::Make(this, TEXT("M_Solid"), Color(Walls.Top), {Tier < 3 ? 0.85f : 0.4f, Tier < 3 ? 0.f : 0.6f}));
	RestLayers[0]->SetMaterial(0, Surface);
	RestLayers[1]->SetMaterial(0, CapLayer->GetMaterial(0));
	RestLayers[2]->SetMaterial(0, TrimLayer->GetMaterial(0));
}

void ATTMazeMission::UpdateShutter()
{
	if (!Shutter)
	{
		return;
	}
	// People fit below it until the last moment.
	const float Left = GetGateLeft();
	const double Top = TTMaze::FloorTop + TTMaze::WallHeight + 140.0;
	const double Bottom = Left < 0.f ? Top - 8.0 : Left <= 0.f ? TTMaze::FloorTop : FMath::Lerp(225.0, Top - 8.0, static_cast<double>(FMath::Clamp(Left / GateTotal, 0.f, 1.f)));
	Shutter->SetWorldLocation(FVector(TTMaze::OriginX + 25.0, TTMaze::DoorY, (Top + Bottom) * 0.5));
	Shutter->SetWorldScale3D(FVector(0.14, TTMaze::CellSize / 100.0, (Top - Bottom) / 100.0));
	Shutter->SetVisibility(Left >= 0.f);
}

void ATTMazeMission::BuildWalls()
{
	BuildStaticGeometry();
	if (!WallLayer || !TrimLayer || !FloorLayer || !ApronLayer || !BollardLayer || !CapLayer)
	{
		return;
	}
	for (UInstancedStaticMeshComponent* L : {WallLayer.Get(), TrimLayer.Get(), FloorLayer.Get(), ApronLayer.Get(), BollardLayer.Get(), CapLayer.Get()})
	{
		L->ClearInstances();
	}
	for (UInstancedStaticMeshComponent* L : RestLayers)
	{
		L->ClearInstances();
	}
	HiddenWalls.Reset();
	Built = Maze.Open;

	using namespace TTMaze;
	auto AddBox = [](UInstancedStaticMeshComponent* L, const FVector& C, const FVector& S)
	{
		L->AddInstance(FTransform(FRotator::ZeroRotator, C, S / 100.0), true);
	};
	AddBox(FloorLayer, FVector(OriginX + Maze.SizeX() * 0.5, DoorY, 0.0), FVector(Maze.SizeX() + 200.0, Maze.SizeY() + 200.0, 2.0 * FloorTop));
	// Concrete apron from the ring road to the entrance (parking area).
	AddBox(ApronLayer, FVector((TTMaze::CityEdge + OriginX) * 0.5, DoorY, 0.0), FVector(OriginX - TTMaze::CityEdge, 3600.0, 2.0 * FloorTop));
	// Gate: two pillars and a beam under the sign.
	const double PillarH = WallHeight + 140.0;
	AddBox(WallLayer, FVector(OriginX, DoorY - CellSize * 0.5 - 40.0, FloorTop + PillarH * 0.5), FVector(80.0, 80.0, PillarH));
	AddBox(WallLayer, FVector(OriginX, DoorY + CellSize * 0.5 + 40.0, FloorTop + PillarH * 0.5), FVector(80.0, 80.0, PillarH));
	AddBox(CapLayer, FVector(OriginX, DoorY, FloorTop + PillarH + 65.0), FVector(90.0, CellSize + 260.0, 130.0));
	AddBox(TrimLayer, FVector(OriginX, DoorY, FloorTop + PillarH + 5.0), FVector(94.0, CellSize + 264.0, 6.0));
	// Bollards: people fit through, cars do not. Nothing in the middle, where everybody runs straight in.
	for (const double Offset : {-90.0, 90.0})
	{
		BollardLayer->AddInstance(FTransform(FVector(OriginX - 70.0, DoorY + Offset, FloorTop)), true);
	}

	// Low walls of concrete to hide behind, wider at their foot, with a line of light.
	Barriers = TTCover::Barriers(Maze);
	for (const TTCover::Barrier& B : Barriers)
	{
		const auto Size = [&B](double Long, double Deep, double High) { return B.bAlongX ? FVector(Long, Deep, High) : FVector(Deep, Long, High); };
		const double Long = TTCover::BarrierLong, Deep = TTCover::BarrierDeep, High = TTCover::BarrierHigh;
		AddBox(ApronLayer, TT::ToVector(B.At, FloorTop + 17.0), Size(Long, Deep, 34.0));
		AddBox(ApronLayer, TT::ToVector(B.At, FloorTop + 34.0 + (High - 34.0) * 0.5), Size(Long, Deep - 20.0, High - 34.0));
		AddBox(TrimLayer, TT::ToVector(B.At, FloorTop + High - 17.0), Size(Long + 2.4, Deep - 17.6, 6.0));
	}

	// The largest maze has more than 7000 pieces, so they are added in one go.
	TArray<FTransform> Walls, Caps, Trims;
	WallNumbers.Init(INDEX_NONE, Maze.W * Maze.H * 4);
	Boxes = WallBoxes(Maze);
	for (const WallBox& W : Boxes)
	{
		if (W.Side >= 0)
		{
			WallNumbers[Maze.Index(W.C) * 4 + W.Side] = Walls.Num();
		}
		auto Piece = [&W](double Z, double Wider, double Height) { return FTransform(FRotator::ZeroRotator, FVector(W.Center.X, W.Center.Y, Z), FVector(W.SizeX + Wider, W.SizeY + Wider, Height) / 100.0); };
		Walls.Add(Piece(FloorTop + WallHeight * 0.5, 0.0, WallHeight));
		// Dark coping and a thin amber light line below it, so corridors stay readable in the shade.
		Caps.Add(Piece(FloorTop + WallHeight + 4.0, 8.0, 14.0));
		Trims.Add(Piece(FloorTop + WallHeight - 34.0, 3.0, 5.0));
	}
	WallLayer->AddInstances(Walls, false, true);
	CapLayer->AddInstances(Caps, false, true);
	TrimLayer->AddInstances(Trims, false, true);
	UE_LOG(LogTimeTorch, Log, TEXT("Maze seed %u: %d wall pieces, box at (%d,%d)"), CurrentSeed, WallLayer->GetInstanceCount(), Maze.Box.I, Maze.Box.J);
}

bool ATTMazeMission::IsWall(const UPrimitiveComponent* Part, int32 Item) const
{
	return Part && ((Part == WallLayer && Item >= 2) || (!RestLayers.IsEmpty() && Part == RestLayers[0]));
}

bool ATTMazeMission::FindWall(TTMaze::Cell& Cell, int32& Dir) const
{
	if (Dir > 1)
	{
		// Every wall inside belongs to the cell before it.
		if (const TTMaze::Cell Next = TTMaze::Maze::Step(Cell, Dir); Maze.InBounds(Next))
		{
			Cell = Next;
			Dir -= 2;
		}
	}
	return Maze.InBounds(Cell) && WallNumbers.IsValidIndex(Maze.Index(Cell) * 4 + Dir) && WallNumbers[Maze.Index(Cell) * 4 + Dir] != INDEX_NONE;
}

void ATTMazeMission::ShowHoles(const TArray<FHoled>& Walls)
{
	if (RestLayers.Num() < 4)
	{
		return;
	}
	using namespace TTMaze;
	TArray<FTransform> Rest[4];
	TArray<int32> Now;
	for (const FHoled& W : Walls)
	{
		const int32 Number = W.Holes.empty() ? INDEX_NONE : WallNumbers[Maze.Index(W.Cell) * 4 + W.Dir];
		if (Number == INDEX_NONE)
		{
			continue;
		}
		Now.Add(Number);
		const bool bAlongY = W.Dir % 2 == 0;
		const FVector Foot = TT::ToVector(CellCenter(Maze, W.Cell) + TTLogic::DirVec(W.Dir) * (CellSize * 0.5), FloorTop);
		const auto Add = [&](int32 Kind, const TTBreach::Rect& R, double Thick)
		{
			const double A = (R.A0 + R.A1) * 0.5, Long = R.A1 - R.A0;
			Rest[Kind].Add(FTransform(FRotator::ZeroRotator, Foot + FVector(bAlongY ? 0.0 : A, bAlongY ? A : 0.0, (R.Z0 + R.Z1) * 0.5), FVector(bAlongY ? Thick : Long, bAlongY ? Long : Thick, R.Z1 - R.Z0) / 100.0));
		};
		for (const TTBreach::Rect& R : TTBreach::Rest({-CellSize * 0.5, CellSize * 0.5, 0.0, WallHeight}, W.Holes))
		{
			Add(0, R, WallThickness);
		}
		// The coping and the light go with the upper row.
		std::vector<TTBreach::Rect> Above;
		for (const TTBreach::Rect& H : W.Holes)
		{
			if (H.Z1 > WallHeight - 1.0)
			{
				Above.push_back({H.A0, H.A1, 0.0, 2.0 * WallHeight});
			}
		}
		for (const TTBreach::Rect& R : TTBreach::Rest({-CellSize * 0.5 - 4.0, CellSize * 0.5 + 4.0, WallHeight - 3.0, WallHeight + 11.0}, Above))
		{
			Add(1, R, WallThickness + 8.0);
		}
		for (const TTBreach::Rect& R : TTBreach::Rest({-CellSize * 0.5 - 1.5, CellSize * 0.5 + 1.5, WallHeight - 36.5, WallHeight - 31.5}, Above))
		{
			Add(2, R, WallThickness + 3.0);
		}
		if (W.bWay)
		{
			Add(3, {-CellSize * 0.5, CellSize * 0.5, 0.0, WallHeight}, WallThickness);
		}
	}
	// The whole ones are built after two pillars, a beam and its light.
	const TPair<UInstancedStaticMeshComponent*, int32> Whole[3] = {{WallLayer.Get(), 2}, {CapLayer.Get(), 1}, {TrimLayer.Get(), 1}};
	const auto Set = [&](int32 Number, bool bShow)
	{
		const WallBox& W = Boxes[Number];
		const double Middle[3] = {FloorTop + WallHeight * 0.5, FloorTop + WallHeight + 4.0, FloorTop + WallHeight - 34.0}, Wider[3] = {0.0, 8.0, 3.0}, High[3] = {WallHeight, 14.0, 5.0};
		for (int32 K = 0; K < 3; ++K)
		{
			const FVector Size = FVector(W.SizeX + Wider[K], W.SizeY + Wider[K], High[K]) / 100.0;
			Whole[K].Key->UpdateInstanceTransform(Number + Whole[K].Value, FTransform(FRotator::ZeroRotator, FVector(W.Center.X, W.Center.Y, Middle[K]), bShow ? Size : FVector(1.0e-5)), true, false, true);
		}
	};
	for (const int32 Number : HiddenWalls)
	{
		if (!Now.Contains(Number))
		{
			Set(Number, true);
		}
	}
	for (const int32 Number : Now)
	{
		if (!HiddenWalls.Contains(Number))
		{
			Set(Number, false);
		}
	}
	if (Now != HiddenWalls)
	{
		for (const TPair<UInstancedStaticMeshComponent*, int32>& Layer : Whole)
		{
			Layer.Key->MarkRenderInstancesDirty();
		}
	}
	HiddenWalls = Now;
	for (int32 K = 0; K < 4; ++K)
	{
		if (!Rest[K].IsEmpty() || RestLayers[K]->GetInstanceCount())
		{
			RestLayers[K]->ClearInstances();
			RestLayers[K]->AddInstances(Rest[K], false, true);
			RestLayers[K]->MarkRenderStateDirty();
		}
	}
}

void ATTMazeMission::BuildGarden()
{
	if (GardenCells == Maze.W || GardenLayers.Num() < 5)
	{
		return;
	}
	GardenCells = Maze.W;
	for (UInstancedStaticMeshComponent* Layer : GardenLayers)
	{
		Layer->ClearInstances();
	}
	FRandomStream Rng(4711);
	TArray<FTransform> Plants[5];
	auto Spot = [&Rng]() { return FVector(TTMaze::OriginX + Rng.FRand() * TTMaze::MaxSize, TTMaze::DoorY + (Rng.FRand() - 0.5) * TTMaze::MaxSize, 0.0); };
	const bool bForest = TTMap::View().Beyond == TTMap::Outside::Forest; // there it covers the whole meadow
	const bool bSpace = TTMap::View().Kind == TTMap::Trees::Rock; // stones, and no grass
	for (int32 K = 0; K < (bForest ? 1500 : 350); ++K)
	{
		const FVector Where = Spot() * FVector(1.0, bForest ? 2.0 * (TTCity::WorldEdge - 600.0) / TTMaze::MaxSize : 1.0, 1.0);
		const double Scale = Rng.FRandRange(0.9f, 1.45f) * (bSpace ? 0.45 : 1.0);
		const FRotator Turn(0.f, Rng.FRandRange(0.f, 360.f), 0.f);
		if (!TTMaze::IsInside(Maze, TT::ToVec2(Where), 700.0))
		{
			Plants[K % 3].Add(FTransform(Turn, Where, FVector(Scale)));
			const double Wide = (bSpace ? 1.1 : 0.36) * Scale, High = bSpace ? 1.05 * Scale : 3.0;
			Plants[4].Add(FTransform(FRotator::ZeroRotator, Where + FVector(0, 0, 50.0 * High), FVector(Wide, Wide, High)));
		}
	}
	for (int32 K = 0; K < (bSpace ? 0 : 7000); ++K)
	{
		const FVector Where = Spot();
		const FTransform At(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Where, FVector(Rng.FRandRange(0.8f, 1.7f)));
		if (!TTMaze::IsInside(Maze, TT::ToVec2(Where), 130.0))
		{
			Plants[3].Add(At);
		}
	}
	for (int32 K = 0; K < 5; ++K)
	{
		GardenLayers[K]->AddInstances(Plants[K], false, true);
	}
	// A larger maze may swallow cars that were left there.
	for (TActorIterator<ATTVehicle> It(GetWorld()); It; ++It)
	{
		if (!It->HasPlayerDriver() && IsInMaze(It->GetActorLocation(), 250.f))
		{
			It->Destroy();
		}
	}
}

int32 ATTMazeMission::MenuLevel() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (GM && GM->Tale && GM->Tale->IsOn())
	{
		return GM->Tale->GetLevel();
	}
	return GM && GM->Story && GM->Story->GetProfile() ? FMath::Clamp<int32>(GM->Story->GetProfile()->Level, 0, TTStory::LevelCount - 1) : TTStory::NormalLevel;
}

void ATTMazeMission::ClearActors()
{
	for (const TWeakObjectPtr<ATTRobber>& R : Robbers)
	{
		if (R.IsValid())
		{
			R->Destroy();
		}
	}
	Robbers.Reset();
	for (const TWeakObjectPtr<ATTPickup>& P : Supplies)
	{
		if (P.IsValid())
		{
			P->Destroy();
		}
	}
	Supplies.Reset();
	for (const TWeakObjectPtr<ATTPickup>& P : Tokens)
	{
		if (P.IsValid())
		{
			P->Destroy();
		}
	}
	Tokens.Reset();
}

void ATTMazeMission::Populate()
{
	ClearActors();
	UWorld* World = GetWorld();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	const ATTGameMode* GM = ATTGameMode::Get(this);
	const int32 Vault = GM && GM->Story ? GM->Story->GetVault() : 1;
	Job = TTStory::JobFor(Vault);
	// During a battle royale the vault stays shut: no coin, no machines, nothing to find.
	const bool bSleeps = GM && GM->Story && GM->Story->IsRoyale();
	TokensTotal = bSleeps ? 0 : Job.Keys + Job.Pieces;
	TokensTaken = 0;
	bBoxTaken = false;
	GateEnd = 0.f;
	UpdateShutter();

	// The prize.
	const FVector BoxLoc = TT::ToVector(TTMaze::CellCenter(Maze, Maze.Box), TTMaze::FloorTop + 45.0);
	if (!Box)
	{
		Box = World->SpawnActor<ATTBitcoinBox>(ATTBitcoinBox::StaticClass(), BoxLoc, FRotator::ZeroRotator, Params);
	}
	if (Box)
	{
		Box->SetActorLocation(BoxLoc);
		Box->SetAvailable(false);
		Box->SetLocked(Job.Keys > 0);
	}

	// What else has to be found.
	const std::vector<TTMaze::Cell> TokenCells = TTStory::PlaceTokens(Maze, TokensTotal);
	for (const TTMaze::Cell& C : TokenCells)
	{
		const FVector Loc = TT::ToVector(TTMaze::CellCenter(Maze, C), TTMaze::FloorTop + 70.0);
		if (ATTPickup* P = ATTPickup::SpawnPickup(World, Loc, Job.Keys > 0 ? ETTPickupKind::Key : ETTPickupKind::Piece, TTWeapons::Weapon::Pistol, 1, 0.f))
		{
			Tokens.Add(P);
		}
	}

	// The crew.
	const bool bExplorer = GM && GM->Story && (GM->Story->IsExplorer() || bSleeps);
	const bool bZombies = GM && GM->Story && GM->Story->IsZombies();
	const std::vector<TTWeapons::RobberType> Roster = bExplorer ? std::vector<TTWeapons::RobberType>() : bZombies ? TTZombie::Horde(Vault, Level)
		: GM && GM->Tale && GM->Tale->IsOn() ? TTTale::VaultCrewOf(GM->Tale->GetAct(), TTStory::Crew(Vault, Level)) : TTStory::Crew(Vault, Level);
	const TTStory::Difficulty Skill = bZombies ? TTZombie::SkillFor(Vault, Level) : TTStory::ForVault(Vault, Level);
	const std::vector<TTMaze::Cell> Spots = TTMaze::PlaceRobbers(Maze, static_cast<int>(Roster.size()), CurrentSeed);
	RobbersTotal = static_cast<int32>(FMath::Min(Spots.size(), Roster.size()));
	for (size_t K = 0; K < Spots.size() && K < Roster.size(); ++K)
	{
		if (SentHome.Contains(static_cast<int32>(K)))
		{
			continue;
		}
		const FVector Loc = CellWorld(Spots[K]);
		ATTRobber* R = World->SpawnActor<ATTRobber>(bZombies ? ATTZombie::StaticClass() : ATTRobber::StaticClass(), Loc, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Params);
		if (R)
		{
			R->Setup(Roster[K], Spots[K], this, Skill, static_cast<int32>(K));
			if (const float* Left = Worn.Find(static_cast<int32>(K)))
			{
				R->Wear(*Left);
			}
			Robbers.Add(R);
		}
	}
	std::vector<TTMaze::Cell> Stops = TokenCells;
	if (Job.Pieces > 0)
	{
		Stops.push_back(Maze.Box); // any order
	}
	Par = static_cast<float>(TTStory::ParSeconds(TTStory::TourSteps(Maze, Stops, &Maze.Box), bZombies ? TTStory::ForVault(Vault, Level).Robbers : RobbersTotal, Level, TokensTotal));

	// Supplies in dead ends.
	const std::vector<TTMaze::Cell> SupplyCells = TTMaze::PlaceSupplies(Maze, TTStory::SuppliesFor(Level));
	for (size_t K = 0; K < SupplyCells.size() && !bExplorer; ++K)
	{
		if (std::find(TokenCells.begin(), TokenCells.end(), SupplyCells[K]) != TokenCells.end())
		{
			continue;
		}
		const TTWeapons::Supply& S = TTWeapons::InMaze(static_cast<int32>(K));
		const FVector Loc = TT::ToVector(TTMaze::CellCenter(Maze, SupplyCells[K]), TTMaze::FloorTop + 45.0);
		if (ATTPickup* P = ATTPickup::SpawnPickup(World, Loc, S.bHealth ? ETTPickupKind::Health : ETTPickupKind::Ammo, S.Gun, S.Amount, 0.f))
		{
			Supplies.Add(P);
		}
	}
	// Something to put on lies in every maze, away from what the player has to find.
	for (int32 K = 0; K < 40 && !bSleeps; ++K)
	{
		const TTMaze::Cell C{FMath::RandRange(0, Maze.W - 1), FMath::RandRange(0, Maze.H - 1)};
		const FVector Loc = TT::ToVector(TTMaze::CellCenter(Maze, C), TTMaze::FloorTop + 45.0);
		if (std::find(TokenCells.begin(), TokenCells.end(), C) == TokenCells.end() && std::find(SupplyCells.begin(), SupplyCells.end(), C) == SupplyCells.end() && FVector::Dist2D(Loc, Box ? Box->GetActorLocation() : Loc + FVector(9999.f)) > 500.0)
		{
			if (const ATTGameMode* Mode = ATTGameMode::Get(this); Mode && Mode->Story)
			{
				if (ATTPickup* P = ATTPickup::SpawnClothes(World, Loc, Mode->Story->ChooseItem(), 0.f))
				{
					Supplies.Add(P);
				}
			}
			break;
		}
	}
	State = ETTMissionState::GoToMaze;
	RunStart = 0.f;
	if (Box && !bSleeps)
	{
		Box->SetAvailable(true); // last: it may be touched at once
	}
}

void ATTMazeMission::StartRun(uint32 Seed)
{
	CurrentSeed = Seed;
	Level = MenuLevel();
	const double Start = FPlatformTime::Seconds();
	Maze = TTStory::MazeFor(Seed, Level);
	SeenCells.Init(false, Maze.W * Maze.H);
	SentHome.Reset();
	Worn.Reset();
	// A larger maze may reach to where the player stands.
	if (const ATTGameMode* GM = ATTGameMode::Get(this))
	{
		ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
		if (Player && !Player->IsDead() && !GM->IsPlayerRespawning() && IsInMaze(GM->GetPlayerPawn()->GetActorLocation(), 150.f))
		{
			Player->RespawnAt(GetEntranceLocation(), 0.f);
		}
	}
	DressWalls();
	BuildWalls();
	if (ATTBreach* Breach = ATTBreach::Get(this))
	{
		Breach->NewMaze();
	}
	BuildGarden();
	Populate();
	UE_LOG(LogTimeTorch, Log, TEXT("%s: %d x %d cells and %d machines in %.0f ms"), UTF8_TO_TCHAR(TTStory::LevelFor(Level).Name), Maze.W, Maze.H, RobbersTotal, (FPlatformTime::Seconds() - Start) * 1000.0);
}

void ATTMazeMission::RestartRun()
{
	if (Level != MenuLevel())
	{
		StartRun(CurrentSeed);
		return;
	}
	SentHome.Reset();
	Worn.Reset();
	ResetRun();
}

void ATTMazeMission::ResetRun()
{
	if (ATTBreach* Breach = ATTBreach::Get(this))
	{
		Breach->MendMaze();
	}
	Populate();
}

// ---------------------------------------------------------------------------------------------

bool ATTMazeMission::IsInMaze(const FVector& Where, float Margin) const
{
	return TTMaze::IsInside(Maze, TT::ToVec2(Where), Margin);
}

bool ATTMazeMission::CellAt(const FVector& Where, TTMaze::Cell& OutCell) const
{
	return TTMaze::WorldToCell(Maze, TT::ToVec2(Where), OutCell);
}

FVector ATTMazeMission::CellWorld(const TTMaze::Cell& Cell) const
{
	return TT::ToVector(TTMaze::CellCenter(Maze, Cell), TTMaze::FloorTop + 95.0);
}

FVector ATTMazeMission::GetEntranceLocation() const
{
	return TT::ToVector(TTMaze::EntranceOutside(), TTMaze::FloorTop + 95.0);
}

int32 ATTMazeMission::GetRobbersAlive() const
{
	int32 Alive = 0;
	for (const TWeakObjectPtr<ATTRobber>& R : Robbers)
	{
		Alive += (R.IsValid() && !R->IsDead()) ? 1 : 0;
	}
	return Alive;
}

float ATTMazeMission::GetRunSeconds() const
{
	if (State == ETTMissionState::Searching || State == ETTMissionState::Escaping)
	{
		return Now() - RunStart;
	}
	if (State == ETTMissionState::Complete)
	{
		return CompleteTime - RunStart;
	}
	return 0.f;
}

float ATTMazeMission::GetGateLeft() const
{
	return GateEnd > 0.f ? FMath::Max(0.f, GateEnd - Now()) : -1.f;
}

bool ATTMazeMission::ClaimShot(const ATTRobber* Robber, int32 Limit)
{
	constexpr float Turn = 2.2f;
	const float T = Now();
	for (auto It = Shooters.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || It.Key()->IsDead() || It.Value() < T)
		{
			It.RemoveCurrent();
		}
	}
	if (!Shooters.Contains(Robber))
	{
		if (Shooters.Num() >= Limit)
		{
			return false;
		}
		// A turn lasts a moment, then somebody else may shoot.
		Shooters.Add(Robber, T + Turn);
	}
	return true;
}

void ATTMazeMission::SetGateLeft(float Seconds)
{
	if (GateEnd > 0.f)
	{
		GateEnd = Now() + Seconds;
	}
}

TArray<FVector> ATTMazeMission::GetGoals(const FVector& From) const
{
	TArray<FVector> Out;
	for (const TWeakObjectPtr<ATTPickup>& P : Tokens)
	{
		if (P.IsValid() && !P->IsActorBeingDestroyed())
		{
			Out.Add(P->GetActorLocation());
		}
	}
	if (!bBoxTaken && (Out.IsEmpty() || Job.Pieces > 0))
	{
		Out.Add(CellWorld(Maze.Box));
	}
	Out.Sort([&From](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, From) < FVector::DistSquared2D(B, From); });
	return Out;
}

int32 ATTMazeMission::GetSignal(const FVector& From) const
{
	if (State != ETTMissionState::Searching)
	{
		return -1;
	}
	const TArray<FVector> Goals = GetGoals(From);
	return Goals.IsEmpty() ? -1 : FMath::RoundToInt(FVector::Dist2D(Goals[0], From) / 100.0);
}

void ATTMazeMission::GetContacts(const FVector& From, TArray<FVector>& Out) const
{
	constexpr double Range = 4500.0;
	const bool bAll = TTStory::LevelFor(Level).Tactics == 0;
	for (const TWeakObjectPtr<ATTRobber>& Weak : Robbers)
	{
		const ATTRobber* R = Weak.Get();
		if (R && !R->IsDead() && (bAll || R->IsHunting()) && FVector::DistSquared2D(R->GetActorLocation(), From) <= FMath::Square(Range))
		{
			Out.Add(R->GetActorLocation());
		}
	}
}

FString ATTMazeMission::GetObjectiveText() const
{
	switch (State)
	{
	case ETTMissionState::GoToMaze: return TEXT("Go to the VAULT MAZE north of the city");
	case ETTMissionState::Searching:
		if (Job.Keys > 0)
		{
			return GetTokensLeft() > 0 ? FString::Printf(TEXT("Find the key cards (%d of %d)"), TokensTaken, TokensTotal) : FString(TEXT("The case is open - find the Bitcoin box"));
		}
		if (Job.Pieces > 0)
		{
			return FString::Printf(TEXT("Find the pieces of the coin (%d of %d)"), TokensTaken + (bBoxTaken ? 1 : 0), TokensTotal + 1);
		}
		return TEXT("Find the Bitcoin box");
	case ETTMissionState::Escaping:
		if (GetGateLeft() >= 0.f)
		{
			return FString::Printf(TEXT("The gate closes in %d s - get out!"), FMath::CeilToInt(GetGateLeft()));
		}
		return TEXT("Carry the coin out through the gate");
	default: return TEXT("Coin secured - the next vault is about to open");
	}
}

// ---------------------------------------------------------------------------------------------

void ATTMazeMission::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Pawn || GM->IsPlayerRespawning() || (GM->Story && GM->Story->IsRoyale()))
	{
		return;
	}
	const bool bInside = IsInMaze(Pawn->GetActorLocation());
	TTMaze::Cell Here;
	if (CellAt(Pawn->GetActorLocation(), Here) && SeenCells.IsValidIndex(Maze.Index(Here)))
	{
		SeenCells[Maze.Index(Here)] = true;
	}

	switch (State)
	{
	case ETTMissionState::GoToMaze:
		if (bInside)
		{
			State = ETTMissionState::Searching;
			RunStart = Now();
			GM->ShowMessage(UTF8_TO_TCHAR(Job.Brief), 3.5f, FLinearColor(1.f, 0.7f, 0.15f));
			if (GM->Story)
			{
				GM->Story->OnVaultEntered();
			}
		}
		break;
	case ETTMissionState::Escaping:
		UpdateShutter();
		if (bInside && GetGateLeft() == 0.f)
		{
			GM->OnGateShut();
		}
		else if (!bInside)
		{
			GateEnd = 0.f;
			UpdateShutter();
			State = ETTMissionState::Complete;
			CompleteTime = Now();
			++Secured;
			const float T = CompleteTime - RunStart;
			if (GM->Story)
			{
				GM->Story->OnSecured(T, GetParSeconds(), RobbersTotal - GetRobbersAlive(), RobbersTotal);
			}
			if (GM->Heist)
			{
				GM->Heist->OnVaultSecured();
			}
		}
		break;
	case ETTMissionState::Complete:
		if (!bInside && Now() - CompleteTime > 7.f && !(GM->Tale && GM->Tale->IsOn()))
		{
			StartRun(CurrentSeed * 747796405u + 2891336453u);
			GM->ShowMessage(TEXT("A NEW VAULT HAS OPENED"), 3.f, FLinearColor(1.f, 0.7f, 0.15f));
			if (GM->Story)
			{
				GM->Story->OnVaultOpened();
			}
		}
		break;
	default:
		break;
	}
}

void ATTMazeMission::OnBoxTaken(ATTPlayerCharacter* Player)
{
	if (!Player || !Box || !Box->IsAvailable())
	{
		return;
	}
	ATTGameMode* GM = ATTGameMode::Get(this);
	if (Job.Keys > 0 && GetTokensLeft() > 0)
	{
		if (GM)
		{
			GM->ShowMessage(TEXT("LOCKED - A KEY CARD IS MISSING"), 2.5f, FLinearColor(1.f, 0.35f, 0.2f));
		}
		return;
	}
	if (State == ETTMissionState::GoToMaze)
	{
		RunStart = Now();
		State = ETTMissionState::Searching;
	}
	Box->SetAvailable(false);
	bBoxTaken = true;
	if (Job.Pieces > 0 && GetTokensLeft() > 0)
	{
		if (GM)
		{
			GM->ShowMessage(FString::Printf(TEXT("PIECE %d OF %d"), TokensTaken + 1, TokensTotal + 1), 2.5f, FLinearColor(1.f, 0.75f, 0.2f));
			GM->Story->OnToken(TTStory::Moment::Piece);
		}
		AlertRobbers(Box->GetActorLocation(), 2600.f, nullptr, false);
		return;
	}
	TakeCoin();
}

void ATTMazeMission::OnTokenTaken(ATTPlayerCharacter* Player, const FVector& Where)
{
	if (State == ETTMissionState::GoToMaze)
	{
		RunStart = Now();
		State = ETTMissionState::Searching;
	}
	if (State != ETTMissionState::Searching)
	{
		return;
	}
	++TokensTaken;
	const bool bKey = Job.Keys > 0;
	if (!bKey && bBoxTaken && GetTokensLeft() == 0)
	{
		TakeCoin();
		return;
	}
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		const bool bOpen = bKey && GetTokensLeft() == 0;
		const int32 Number = TokensTaken + (bBoxTaken ? 1 : 0);
		GM->ShowMessage(bOpen ? FString(TEXT("THE CASE IS OPEN")) : bKey ? FString::Printf(TEXT("KEY CARD %d OF %d"), Number, TokensTotal)
			: FString::Printf(TEXT("PIECE %d OF %d"), Number, TokensTotal + 1), 2.5f, FLinearColor(1.f, 0.75f, 0.2f));
		GM->Story->OnToken(bOpen ? TTStory::Moment::Unlocked : bKey ? TTStory::Moment::Key : TTStory::Moment::Piece);
	}
	if (Box && bKey && GetTokensLeft() == 0)
	{
		Box->SetLocked(false);
	}
	AlertRobbers(Where, 1800.f, nullptr, false);
}

void ATTMazeMission::TakeCoin()
{
	State = ETTMissionState::Escaping;
	const ATTGameMode* Rules = ATTGameMode::Get(this);
	const APawn* Pawn = Rules ? Rules->GetPlayerPawn() : nullptr;
	const float Held = Rules && Rules->Tale && Rules->Tale->IsOn() ? static_cast<float>(TTTale::GateHeld(Rules->Tale->GetAct())) : 1.f;
	if (Job.bGateCloses)
	{
		TTMaze::Cell At;
		const TTMaze::Cell From = Pawn && CellAt(Pawn->GetActorLocation(), At) ? At : Maze.Box;
		GateTotal = Held * static_cast<float>(TTStory::GateSeconds(static_cast<int32>(TTMaze::Path(Maze, From, Maze.Entrance).size()), Level));
		GateEnd = Now() + GateTotal;
		UpdateShutter();
	}
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		GM->ShowMessage(Held > 1.f ? TEXT("THE OLD GUARD HOLDS THE GATE - GET OUT!") : TEXT("YOU HAVE THE COIN - GET OUT!"), 3.f, FLinearColor(1.f, 0.75f, 0.2f));
		if (GM->Story)
		{
			GM->Story->OnBoxTaken();
		}
	}
	AlertRobbers(Pawn ? Pawn->GetActorLocation() : CellWorld(Maze.Box), static_cast<float>(TTStory::CoinAlarm(Job, Level)), nullptr, false);
}

/** Does what the player does to a machine now outlast the next rewind? */
static bool Lasts(const ATTMazeMission* Mission, int32 Level)
{
	const ATTGameMode* Mode = ATTGameMode::Get(Mission);
	return TTStory::StaysHome(Level, Mode && Mode->Story ? Mode->Story->GetRewinds() : 0);
}

void ATTMazeMission::OnRobberHurt(const ATTRobber* Robber)
{
	if (Robber && Lasts(this, Level))
	{
		Worn.Add(Robber->GetNumber(), Robber->GetHealth() / Robber->GetMaxHealth());
	}
}

void ATTMazeMission::OnRobberKilled(ATTRobber* Robber)
{
	if (Robber && Lasts(this, Level))
	{
		SentHome.Add(Robber->GetNumber());
	}
	if (GetRobbersAlive() == 0)
	{
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			GM->ShowMessage(GM->Story && GM->Story->IsZombies() ? TEXT("THE MAZE IS QUIET") : TEXT("ALL GUARD MACHINES ARE DOWN"), 2.5f, FLinearColor(0.6f, 1.f, 0.6f));
		}
	}
}

void ATTMazeMission::OnPlayerShot(const FVector& Where, float Far)
{
	if (IsInMaze(Where, 1500.f))
	{
		AlertRobbers(Where, Far, nullptr, true);
	}
}

void ATTMazeMission::ShareSighting(const FVector& Where, float Radius, const ATTRobber* From)
{
	for (const TWeakObjectPtr<ATTRobber>& Weak : Robbers)
	{
		ATTRobber* R = Weak.Get();
		if (R && R != From && !R->IsDead() && FVector::DistSquared2D(R->GetActorLocation(), Where) <= FMath::Square(Radius))
		{
			R->Inform(Where);
		}
	}
}

bool ATTMazeMission::FindAmbush(const FVector& Player, int32 Steps, FVector& Out) const
{
	TTMaze::Cell At, To = Maze.Box;
	if (!CellAt(Player, At))
	{
		return false;
	}
	if (State == ETTMissionState::Escaping)
	{
		To = Maze.Entrance;
	}
	else
	{
		const TArray<FVector> Goals = GetGoals(Player);
		if (!Goals.IsEmpty())
		{
			CellAt(Goals[0], To);
		}
	}
	const std::vector<TTMaze::Cell> Way = TTMaze::Path(Maze, At, To);
	if (Way.size() < 4)
	{
		return false;
	}
	// The first crossing from there on: they come from a side.
	size_t K = FMath::Min<size_t>(static_cast<size_t>(FMath::Max(3, Steps)), Way.size() - 1);
	while (K + 1 < Way.size() && Maze.OpenCount(Way[K]) < 3)
	{
		++K;
	}
	Out = CellWorld(Way[K]);
	return true;
}

void ATTMazeMission::AlertRobbers(const FVector& Where, float Radius, const ATTRobber* Except, bool bAnnounce)
{
	int32 Alerted = 0;
	const float R2 = Radius * Radius;
	for (const TWeakObjectPtr<ATTRobber>& Weak : Robbers)
	{
		ATTRobber* R = Weak.Get();
		if (!R || R == Except || R->IsDead() || R->IsHunting())
		{
			continue;
		}
		if (FVector::DistSquared2D(R->GetActorLocation(), Where) <= R2)
		{
			R->Alert(R->About(Where), false);
			++Alerted;
		}
	}
	if (bAnnounce && (Alerted > 0 || Except) && Now() - LastAnnounce > 8.f)
	{
		LastAnnounce = Now();
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			GM->ShowMessage(GM->Story && GM->Story->IsZombies() ? TEXT("THEY HAVE NOTICED YOU") : TEXT("THE MACHINES HAVE DETECTED YOU"), 2.f, FLinearColor(1.f, 0.3f, 0.2f));
		}
	}
}
