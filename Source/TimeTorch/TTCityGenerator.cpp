#include "TTCityGenerator.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Algo/AnyOf.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTHouseLogic.h"
#include "TTMazeLogic.h"
#include "TTShared.h"
#include "UObject/ConstructorHelpers.h"
#include <algorithm>

using namespace TTCity;

namespace
{
	constexpr double FloorHeight = 340.0;
	/** Furniture stands close to the kerb; people walk along the middle of the pavement (BlockLoop). */
	constexpr double KerbInset = 55.0;

	enum EFacade { Sand, Slate, Brick, Concrete };

	/** Of the walls of a ground floor (TTHouse::Wall) this much is the front, the rest is the wall of the room. */
	constexpr double OuterWall = 18.0;
	/** The front of a house: the walls of its ground floor with holes for the doors, those above it, and the roof. */
	std::vector<TTHouse::Box> ShellOf(const TTHouse::House& H)
	{
		std::vector<TTHouse::Box> All = TTHouse::Walls(H, 0.0, OuterWall, TTHouse::Storey);
		const std::vector<TTHouse::Box> Above = TTHouse::Shell(H, OuterWall);
		All.insert(All.end(), Above.begin(), Above.end());
		return All;
	}
	/** Default of the parameter Light of M_Interior. */
	constexpr float RoomLight = 0.5f;
}

ATTCityGenerator::ATTCityGenerator()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);
	// Looked for here, so that the packaged game contains it.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Letters(TT::SignMaterialPath());
	SignMaterial = Letters.Object;
}

bool ATTCityGenerator::IsOnGrass(const TTLogic::Vec2& Where)
{
	int BI = 0, BJ = 0;
	TTLogic::BlockOf(Where, BI, BJ);
	const TTLogic::Vec2 A = TTLogic::NodePos(TTLogic::Node(BI, BJ)), In = Where - A;
	constexpr double Edge = TTLogic::RoadWidth * 0.5 + TTLogic::SidewalkWidth;
	return TTMap::IsPark(BI, BJ) && In.X > Edge && In.X < TTLogic::Pitch - Edge && In.Y > Edge && In.Y < TTLogic::Pitch - Edge;
}

void ATTCityGenerator::AddBox(UInstancedStaticMeshComponent* Layer, const FVector& Center, const FVector& Size, float Yaw)
{
	Layer->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Center, Size / 100.0), /*bWorldSpace=*/true);
}

void ATTCityGenerator::Place(UInstancedStaticMeshComponent* Layer, const FVector& Where, float Yaw, float Scale)
{
	if (Layer)
	{
		Layer->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Where, FVector(Scale)), true);
	}
}

void ATTCityGenerator::AddBuilding(const FVector& Base, const FVector& Size, int32 Style, const FLinearColor& Color, float LitShare, bool bCollision, const std::vector<TTHouse::Box>* Shell, const TTHouse::House* Of)
{
	UInstancedStaticMeshComponent* Layer = bCollision ? L.Facade : L.Skyline;
	const int32 Number = bCollision ? Facades++ : Layer->GetInstanceCount();
	// Read by M_Facade: it draws floors, windows and the rooms behind them from these numbers.
	const float Data[12] = {
		static_cast<float>(Base.X), static_cast<float>(Base.Y), static_cast<float>(Base.Z),
		static_cast<float>(Size.X), static_cast<float>(Size.Y), static_cast<float>(Size.Z),
		static_cast<float>(Of && Of->bBase ? Of->Pick % 97 : Number % 97) + 1.f, static_cast<float>(Shell ? Style + 8 : Style), LitShare, // 8: there are rooms behind its windows
		 Color.R, Color.G, Color.B};
	// Every part has the numbers of the whole house, so that it looks as if it were one box.
	auto Part = [&](const FVector& Middle, const FVector& Full)
	{
		const int32 Index = Layer->AddInstance(FTransform(FRotator::ZeroRotator, Middle, Full / 100.0), true);
		Layer->SetCustomData(Index, MakeArrayView(Data), false);
		return Index;
	};
	if (!Shell)
	{
		Part(Base + FVector(0, 0, Size.Z * 0.5), Size);
		return;
	}
	for (const TTHouse::Box& B : *Shell)
	{
		const int32 Index = Part(FVector((B.X0 + B.X1) * 0.5, (B.Y0 + B.Y1) * 0.5, TTLogic::SidewalkHeight + (B.Z0 + B.Z1) * 0.5), FVector(B.X1 - B.X0, B.Y1 - B.Y0, B.Z1 - B.Z0));
		NoteFront(Layer, Index, static_cast<int32>(Homes.size()), Base, Base.Z > TTLogic::SidewalkHeight + 1.0); // AddRoom takes this house into the list
	}
}

void ATTCityGenerator::NoteFront(UInstancedStaticMeshComponent* Layer, int32 Index, int32 House, const FVector& Around, bool bTop)
{
	FPart P;
	P.Layer = Layer;
	P.Index = Index;
	Layer->GetInstanceTransform(Index, P.At, true);
	const FVector Middle = P.At.GetLocation() - Around, Half = P.At.GetScale3D() * 50.0;
	if (FMath::Min(Half.X, Half.Y) * 2.0 > TTHouse::Wall || Half.Z * 2.0 < 11.0)
	{
		return; // a roof
	}
	const int32 Side = Half.X < Half.Y ? 0 : 1;
	const double A = Side ? Middle.X : Middle.Y, Wide = Side ? Half.X : Half.Y, Z = P.At.GetLocation().Z - TTLogic::SidewalkHeight;
	P.Space = {A - Wide, A + Wide, Z - Half.Z, Z + Half.Z};
	const size_t At = FrontOf(House, Side, (Side ? Middle.Y : Middle.X) > 0.0 ? 1 : -1, bTop);
	if (Fronts.size() <= At)
	{
		Fronts.resize(At + 8);
	}
	Fronts[At].push_back(P);
}

void ATTCityGenerator::ShowHoles(const TArray<FHoled>& Holed)
{
	std::vector<FPart> Now;
	TArray<FTransform> Left[3];
	TArray<float> Numbers[3];
	for (const FHoled& F : Holed)
	{
		const size_t At = FrontOf(F.House, F.Side, F.Sign, F.bTop);
		if (At >= Fronts.size())
		{
			continue;
		}
		for (const FPart& P : Fronts[At])
		{
			const std::vector<TTBreach::Rect> Rest = TTBreach::Rest(P.Space, F.Holes);
			if (Rest.size() == 1 && Rest[0].A0 == P.Space.A0 && Rest[0].A1 == P.Space.A1 && Rest[0].Z0 == P.Space.Z0 && Rest[0].Z1 == P.Space.Z1)
			{
				continue; // no hole in it
			}
			Now.push_back(P);
			if (P.bHangs)
			{
				continue; // it falls as a whole
			}
			const int32 Kind = P.Layer == L.Facade ? 0 : P.Layer == L.Low.Glass || Algo::AnyOf(L.High, [&P](const FRoomLayers& Open) { return P.Layer == Open.Glass; }) ? 2 : 1;
			const int32 Floats = P.Layer->NumCustomDataFloats;
			for (const TTBreach::Rect& R : Rest)
			{
				FVector Where = P.At.GetLocation(), Size = P.At.GetScale3D();
				(F.Side ? Where.X : Where.Y) += (R.A0 + R.A1 - P.Space.A0 - P.Space.A1) * 0.5;
				(F.Side ? Size.X : Size.Y) = (R.A1 - R.A0) / 100.0;
				Where.Z = TTLogic::SidewalkHeight + (R.Z0 + R.Z1) * 0.5;
				Size.Z = (R.Z1 - R.Z0) / 100.0;
				Left[Kind].Add(FTransform(FRotator::ZeroRotator, Where, Size));
				Numbers[Kind].Append(P.Layer->PerInstanceSMCustomData.GetData() + P.Index * Floats, Floats);
			}
		}
	}
	// An instance without size has no body either.
	TSet<UInstancedStaticMeshComponent*> Changed;
	const auto IsIn = [](const std::vector<FPart>& All, const FPart& P) { return Algo::AnyOf(All, [&P](const FPart& O) { return O.Layer == P.Layer && O.Index == P.Index; }); };
	for (const FPart& P : Hidden)
	{
		if (!IsIn(Now, P))
		{
			P.Layer->UpdateInstanceTransform(P.Index, P.At, true, false, true);
			Changed.Add(P.Layer);
		}
	}
	for (const FPart& P : Now)
	{
		if (!IsIn(Hidden, P))
		{
			P.Layer->UpdateInstanceTransform(P.Index, FTransform(P.At.GetRotation(), P.At.GetLocation(), FVector(1.0e-5)), true, false, true);
			Changed.Add(P.Layer);
		}
	}
	for (UInstancedStaticMeshComponent* Layer : Changed)
	{
		Layer->MarkRenderInstancesDirty();
	}
	Hidden.swap(Now);
	for (int32 Kind = 0; Kind < 3; ++Kind)
	{
		UInstancedStaticMeshComponent* Layer = L.Rest[Kind];
		if (!Layer || (Left[Kind].IsEmpty() && !Layer->GetInstanceCount()))
		{
			continue;
		}
		Layer->ClearInstances();
		if (!Left[Kind].IsEmpty())
		{
			Layer->AddInstances(Left[Kind], false, true);
			const int32 Floats = Layer->NumCustomDataFloats;
			for (int32 K = 0; K < Left[Kind].Num(); ++K)
			{
				Layer->SetCustomData(K, MakeArrayView(Numbers[Kind].GetData() + K * Floats, Floats), false);
			}
		}
		Layer->MarkRenderStateDirty();
	}
}

void ATTCityGenerator::AddRoom(const TTHouse::House& H)
{
	const int32 Number = static_cast<int32>(Homes.size());
	Homes.push_back(H);
	for (int32 Level = 0; Level < FMath::Min(AlwaysBuilt, H.Floors); ++Level)
	{
		AddFloor(L.Low, Number, Level);
	}
	AddGlass(L.Low.Glass, Number, 0, FMath::Min(AlwaysBuilt, H.Floors));
	for (const TTHouse::Door& D : TTHouse::Doors(H))
	{
		Place(L.DoorFrames, TT::ToVector(D.At, TTLogic::SidewalkHeight), static_cast<float>(TT::ToVector(D.Out).Rotation().Yaw), 1.f);
	}
	// No car fits through a door, but a fast one could break through the thin wall beside it.
	AddBox(L.CarStops, TT::ToVector(H.At, TTLogic::SidewalkHeight + TTHouse::Storey * 0.5), FVector(H.SizeX, H.SizeY, TTHouse::Storey));
}

void ATTCityGenerator::AddFloor(const FRoomLayers& To, int32 House, int32 Level)
{
	const TTHouse::House& H = Homes[House];
	const TTHouse::House Part = TTHouse::PartOf(H, Level);
	const double HalfX = Part.SizeX * 0.5 - TTHouse::Wall, HalfY = Part.SizeY * 0.5 - TTHouse::Wall;
	const double Z = TTLogic::SidewalkHeight + Level * TTHouse::Storey, Stand = RoomFloor + Level * TTHouse::Storey;
	enum ESurface { Thing, Wall, Floor, Ceiling }; // as in M_Interior
	auto Note = [&](UInstancedStaticMeshComponent* Layer, const FTransform& Where, ESurface Surface)
	{
		const int32 Index = Layer->AddInstance(Where, true);
		const float Data[9] = {static_cast<float>(H.At.X), static_cast<float>(H.At.Y), static_cast<float>(Z), static_cast<float>(HalfX), static_cast<float>(HalfY),
			static_cast<float>(Surface), static_cast<float>(TTHouse::LookOf(H, Level)), static_cast<float>(House + (Level < AlwaysBuilt ? 0 : Level)),
			Surface == Wall ? static_cast<float>(H.Style + (TTHouse::ShopWindows(H, Level) ? 5 : 1)) : 0.f}; // the windows are those of the front
		Layer->SetCustomData(Index, MakeArrayView(Data), false);
		if (Surface == Wall)
		{
			NoteFront(Layer, Index, House, TT::ToVector(H.At), Level >= TTHouse::LowFloors(H.Floors));
		}
	};
	auto Slab = [&](const TTHouse::Box& B, double Z0, double Z1, ESurface Surface)
	{
		Note(Surface == Wall ? To.Walls : To.Rooms, FTransform(FRotator::ZeroRotator, FVector((B.X0 + B.X1) * 0.5, (B.Y0 + B.Y1) * 0.5, (Z0 + Z1) * 0.5), FVector(B.X1 - B.X0, B.Y1 - B.Y0, Z1 - Z0) / 100.0), Surface);
	};
	const double In = OuterWall + 1.0, Between = 14.0; // the lower part of what is between two floors is a ceiling
	for (const TTHouse::Box& B : TTHouse::Walls(Part, OuterWall, TTHouse::Wall, TTHouse::Ceiling, !Level))
	{
		Slab(B, Z + B.Z0, Z + B.Z1, Wall);
	}
	if (Level)
	{
		for (const TTHouse::Box& B : TTHouse::Slabs(H, Level, In))
		{
			Slab(B, Z - TTHouse::Storey + B.Z0 + Between, Stand, Floor);
		}
	}
	else
	{
		Slab({H.At.X - H.SizeX * 0.5 + In, H.At.X + H.SizeX * 0.5 - In, H.At.Y - H.SizeY * 0.5 + In, H.At.Y + H.SizeY * 0.5 - In, 0, 0}, Z - 4.0, Stand, Floor);
	}
	for (const TTHouse::Box& B : TTHouse::Slabs(H, Level + 1, In, true))
	{
		Slab(B, Z + B.Z0, Level + 1 < H.Floors ? Z + B.Z0 + Between : Z + TTHouse::Storey - 5.0, Ceiling); // the last one reaches up to the roof
	}
	const std::vector<TTHouse::Piece> Pieces = TTHouse::Furniture(H, Level);
	for (const TTHouse::Piece& P : Pieces)
	{
		if (P.What == TTHouse::Thing::Stairs)
		{
			continue;
		}
		Note(To.Furniture[static_cast<int32>(P.What)], FTransform(FRotator(0.f, P.Turn * 90.f, 0.f), TT::ToVector(P.At, Stand)), Thing);
		const TTHouse::Box B = P.Space();
		AddBox(To.Stops, FVector(P.At.X, P.At.Y, Stand + B.Z1 * 0.5), FVector(B.X1 - B.X0, B.Y1 - B.Y0, B.Z1));
		AddShade(To.Shades, FVector(P.At.X, P.At.Y, Stand), (B.X1 - B.X0) * 0.5, (B.Y1 - B.Y0) * 0.5, TTTrim::RoundOf(P.What), TTTrim::ShadeOf(P.What));
	}
	for (const TTTrim::Accent& A : TTTrim::AccentsOf(H, Level, Pieces))
	{
		UInstancedStaticMeshComponent* Layer = To.Decor[static_cast<int32>(A.What)];
		Note(Layer, FTransform(FRotator(0.f, A.Turn * 90.f, 0.f), TT::ToVector(A.At, Stand + A.Up), FVector(A.Deep, A.Wide, A.High)), Thing);
		if (A.Side >= 0)
		{
			// Falls with the wall it hangs on.
			FPart P;
			P.Layer = Layer;
			P.Index = Layer->GetInstanceCount() - 1;
			Layer->GetInstanceTransform(P.Index, P.At, true);
			P.bHangs = true;
			const double Up = Level * TTHouse::Storey + A.Up;
			P.Space = {A.Along - 12.0, A.Along + 12.0, Up - 6.0, Up + 6.0};
			const size_t At = FrontOf(House, A.Side, A.Sign, Level >= TTHouse::LowFloors(H.Floors));
			Fronts.resize(FMath::Max(Fronts.size(), At + 1));
			Fronts[At].push_back(P);
		}
	}
	for (const double SX : {-0.5, 0.5}) for (const double SY : {-0.5, 0.5})
	{
		Place(To.Lamps, FVector(H.At.X + SX * HalfX, H.At.Y + SY * HalfY, Z + TTHouse::Ceiling), 0.f, 1.f);
	}
	// The stairs, from the last floor to the roof: one mesh, a slope below its steps to walk on, and walls at its sides.
	const TTHouse::Flight Up = TTHouse::StairsOf(H, Level);
	Note(To.Furniture[static_cast<int32>(TTHouse::Thing::Stairs)], FTransform(FRotator(0.f, Up.Turn * 90.f, 0.f), TT::ToVector(Up.At, Stand)), Thing);
	const double Long = 2.0 * TTHouse::Flight::HalfLong, Slope = FMath::Atan2(TTHouse::Storey, Long), Thick = 20.0;
	To.Stops->AddInstance(FTransform(FRotator(FMath::RadiansToDegrees(Slope), Up.Turn * 90.0 + 180.0, 0.0),
		TT::ToVector(Up.At, Stand + TTHouse::Storey * 0.5 - Thick * 0.5 / FMath::Cos(Slope)), FVector(Long / FMath::Cos(Slope), 2.0 * TTHouse::Flight::HalfWide, Thick) / 100.0), true);
	for (const TTHouse::Box& B : Up.Rails())
	{
		AddBox(To.Stops, FVector((B.X0 + B.X1) * 0.5, (B.Y0 + B.Y1) * 0.5, Stand + (B.Z0 + B.Z1) * 0.5), FVector(B.X1 - B.X0, B.Y1 - B.Y0, B.Z1 - B.Z0));
	}
}

void ATTCityGenerator::AddShade(UInstancedStaticMeshComponent* Layer, const FVector& Foot, double HalfX, double HalfY, double Round, double Dark)
{
	const FVector Size(2.0 * (HalfX + TTTrim::ShadeSoft), 2.0 * (HalfY + TTTrim::ShadeSoft), 0.4);
	const int32 Index = Layer->AddInstance(FTransform(FRotator::ZeroRotator, Foot + FVector(0.0, 0.0, 2.2), Size / 100.0), true); // above the rugs
	// Read by M_Shade.
	const float Data[4] = {static_cast<float>(HalfX), static_cast<float>(HalfY), static_cast<float>(Round), static_cast<float>(Dark)};
	Layer->SetCustomData(Index, MakeArrayView(Data), false);
}

void ATTCityGenerator::ShadePeople(const TArray<FVector>& Feet)
{
	if (Feet.IsEmpty() && L.Steps->GetInstanceCount() == 0)
	{
		return;
	}
	L.Steps->ClearInstances();
	for (const FVector& F : Feet)
	{
		AddShade(L.Steps, F, 24.0, 24.0, 24.0, 0.55);
	}
	L.Steps->MarkRenderStateDirty();
}

void ATTCityGenerator::AddGlass(UInstancedStaticMeshComponent* Layer, int32 House, int32 From, int32 To)
{
	if (!Layer)
	{
		return;
	}
	const TTHouse::House& H = Homes[House];
	const int32 Low = TTHouse::LowFloors(H.Floors);
	for (int32 Upper = 0; Upper < 2; ++Upper)
	{
		const int32 A = Upper ? FMath::Max(From, Low) : From, B = Upper ? To : FMath::Min(To, Low);
		if (A >= B)
		{
			continue;
		}
		const TTHouse::House Part = TTHouse::PartOf(H, A);
		const double Z0 = TTLogic::SidewalkHeight + A * TTHouse::Storey, Z1 = TTLogic::SidewalkHeight + B * TTHouse::Storey;
		// Read by M_HouseGlass, as by M_Facade.
		const float Data[9] = {static_cast<float>(H.At.X), static_cast<float>(H.At.Y), static_cast<float>(TTLogic::SidewalkHeight + (Upper ? Low * TTHouse::Storey : 0.0)),
			static_cast<float>(Part.SizeX), static_cast<float>(Part.SizeY), 0.f, static_cast<float>(H.Pick % 97), static_cast<float>(H.Style + 8), 0.f};
		for (int32 Side = 0; Side < 2; ++Side) for (const double Sign : {-1.0, 1.0})
		{
			const double Out = Sign * ((Side ? Part.SizeY : Part.SizeX) * 0.5 - 4.0), Long = (Side ? Part.SizeX : Part.SizeY) - 2.0 * TTHouse::Wall;
			const FVector Middle(H.At.X + (Side ? 0.0 : Out), H.At.Y + (Side ? Out : 0.0), (Z0 + Z1) * 0.5);
			const int32 Index = Layer->AddInstance(FTransform(FRotator::ZeroRotator, Middle, FVector(Side ? Long : 1.0, Side ? 1.0 : Long, Z1 - Z0) / 100.0), true);
			Layer->SetCustomData(Index, MakeArrayView(Data), false);
			NoteFront(Layer, Index, House, TT::ToVector(H.At), Upper != 0);
		}
	}
}

void ATTCityGenerator::NoteOpen(int32 Slot, const TTHouse::House* H, int32 Floors)
{
	if (UMaterialParameterCollection* Look = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/TT/Materials/MPC_Map.MPC_Map")))
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, Look, Slot ? TEXT("Open2") : TEXT("Open1"),
			H ? FLinearColor(static_cast<float>(H->At.X), static_cast<float>(H->At.Y), static_cast<float>(TTLogic::SidewalkHeight + Floors * TTHouse::Storey)) : FLinearColor(0.f, 0.f, -1.0e6f));
	}
}

bool ATTCityGenerator::IsFront(const UPrimitiveComponent* Part) const
{
	return Part && (Part == L.Facade || Part == L.Low.Walls || Part == L.Rest[0] || Part == L.Rest[1] || Algo::AnyOf(L.High, [Part](const FRoomLayers& Open) { return Part == Open.Walls; }));
}

void ATTCityGenerator::ShowBroken(const TArray<FVector>& Where)
{
	for (int32 K = 0; GlassMaterial && K < MostBroken; ++K)
	{
		GlassMaterial->SetVectorParameterValue(*FString::Printf(TEXT("Broken%d"), K),
			Where.IsValidIndex(K) ? FLinearColor(static_cast<float>(Where[K].X), static_cast<float>(Where[K].Y), static_cast<float>(Where[K].Z), 1.f) : FLinearColor(0.f, 0.f, 0.f, 0.f));
	}
}

void ATTCityGenerator::BuildFloor(int32 Slot, int32 House, int32 Level)
{
	AddFloor(L.High[Slot], House, Level);
	const FRoomLayers& To = L.High[Slot];
	AddGlass(To.Glass, House, Level, Level + 1);
	NoteOpen(Slot, &Homes[House], Level + 1);
	if (To.Glass)
	{
		To.Glass->MarkRenderStateDirty();
	}
	To.Rooms->MarkRenderStateDirty();
	To.Walls->MarkRenderStateDirty();
	To.Lamps->MarkRenderStateDirty();
	To.Shades->MarkRenderStateDirty();
	for (UInstancedStaticMeshComponent* Piece : To.Decor)
	{
		Piece->MarkRenderStateDirty();
	}
	for (UInstancedStaticMeshComponent* Piece : To.Furniture)
	{
		Piece->MarkRenderStateDirty();
	}
}

void ATTCityGenerator::ClearFloors(int32 Slot)
{
	const FRoomLayers& To = L.High[Slot];
	NoteOpen(Slot, nullptr, 0);
	const auto IsGone = [&To](const FPart& P) { return P.Layer == To.Walls || P.Layer == To.Glass || Algo::AnyOf(To.Decor, [&P](const UInstancedStaticMeshComponent* Layer) { return P.Layer == Layer; }); };
	for (std::vector<FPart>& Front : Fronts)
	{
		Front.erase(std::remove_if(Front.begin(), Front.end(), IsGone), Front.end());
	}
	Hidden.erase(std::remove_if(Hidden.begin(), Hidden.end(), IsGone), Hidden.end());
	if (To.Glass)
	{
		To.Glass->ClearInstances();
	}
	To.Rooms->ClearInstances();
	To.Walls->ClearInstances();
	To.Stops->ClearInstances();
	To.Lamps->ClearInstances();
	To.Shades->ClearInstances();
	for (UInstancedStaticMeshComponent* Piece : To.Decor)
	{
		Piece->ClearInstances();
	}
	for (UInstancedStaticMeshComponent* Piece : To.Furniture)
	{
		Piece->ClearInstances();
	}
}

void ATTCityGenerator::SetRoomLight(float Share)
{
	if (RoomMaterial)
	{
		RoomMaterial->SetScalarParameterValue(TEXT("Light"), RoomLight * Share);
		WindowMaterial->SetScalarParameterValue(TEXT("Light"), RoomLight * Share);
	}
}

void ATTCityGenerator::ThrowRoofDice(int32 Style, FRandomStream& Rng)
{
	for (int32 K = 0; K < 9; ++K)
	{
		Rng.FRand();
	}
	if (Style == Brick && Rng.FRand() < 0.6f)
	{
		Rng.FRand();
	}
}

void ATTCityGenerator::AddTrim(const TTHouse::Box& B, double Z, const FLinearColor& Color, double Grow, bool bSolid, bool bDeck)
{
	UInstancedStaticMeshComponent* Layer = bSolid ? L.Trim : L.TrimSoft;
	const FVector Middle((B.X0 + B.X1) * 0.5, (B.Y0 + B.Y1) * 0.5, Z + (B.Z0 + B.Z1) * 0.5), Size(B.X1 - B.X0 + 2.0 * Grow, B.Y1 - B.Y0 + 2.0 * Grow, B.Z1 - B.Z0);
	const int32 Index = Layer->AddInstance(FTransform(FRotator::ZeroRotator, Middle, Size / 100.0), true);
	const float Data[4] = {Color.R, Color.G, Color.B, bDeck ? 2.f : 1.f}; // as in M_Detail
	Layer->SetCustomData(Index, MakeArrayView(Data), false);
}

void ATTCityGenerator::AddRoof(const TTHouse::House& H, const FLinearColor& Color)
{
	using namespace TTHouse;
	auto Shade = [](const FLinearColor& C, float Times, float Plus = 0.f) { return FLinearColor(C.R * Times + Plus, C.G * Times + Plus, C.B * Times + Plus); };
	const FLinearColor Stone = H.bBase ? FLinearColor(0.33f, 0.34f, 0.36f) : H.Style == Slate || H.Style == Concrete ? Shade(Color, 0.55f, 0.06f) : FLinearColor(0.50f, 0.48f, 0.44f);
	const int32 Low = LowFloors(H.Floors);
	const double Z = RoomFloor + H.Floors * Storey;
	// Round every roof runs a low wall with a coping of stone; a cornice below it closes the front.
	for (int32 Level = Low; Level <= H.Floors; Level += FMath::Max(1, H.Floors - Low))
	{
		for (Box B : Rim(Level < H.Floors ? H : PartOf(H, Level)))
		{
			const double Foot = RoomFloor + Level * Storey, Top = B.Z1;
			AddTrim(B, Foot, Shade(Color, 0.92f));
			B.Z0 = Top - 7.0;
			B.Z1 = Top + 1.0;
			AddTrim(B, Foot, Stone, 5.0, false);
			B.Z0 = -26.0;
			B.Z1 = -10.0;
			AddTrim(B, Foot, Stone, 9.0, false);
		}
	}
	// What one walks on, with the opening for the stairs.
	static const FLinearColor Decks[Roofs] = {{0.23f, 0.22f, 0.21f}, {0.17f, 0.17f, 0.175f}, {0.21f, 0.13f, 0.07f}, {0.25f, 0.155f, 0.085f}, {0.20f, 0.17f, 0.15f}, {0.16f, 0.17f, 0.175f}};
	const House Part = PartOf(H, H.Floors);
	const Flight Up = StairsOf(H, H.Floors - 1);
	const Box S = Up.Space();
	const double X = Part.SizeX * 0.5 - 18.0, Y = Part.SizeY * 0.5 - 18.0, CX = H.At.X, CY = H.At.Y;
	for (const Box& B : {Box{CX - X, S.X0, CY - Y, CY + Y, -7.0, 0.0}, Box{S.X1, CX + X, CY - Y, CY + Y, -7.0, 0.0}, Box{S.X0, S.X1, CY - Y, S.Y0, -7.0, 0.0}, Box{S.X0, S.X1, S.Y1, CY + Y, -7.0, 0.0}})
	{
		if (B.X1 - B.X0 > 0.5 && B.Y1 - B.Y0 > 0.5)
		{
			AddTrim(B, Z, Decks[static_cast<int32>(RoofOf(H))], 0.0, true, H.bBase);
		}
	}
	const std::vector<Box> Over = Hut(H);
	for (size_t K = 0; K < Over.size(); ++K)
	{
		AddTrim(Over[K], Z, K < 3 ? Shade(Color, 0.85f, 0.02f) : Stone);
	}
	const FVector Out = (TT::ToVector(Up.Top()) - TT::ToVector(Up.Foot())).GetSafeNormal2D();
	Place(L.HutFrame, TT::ToVector(Up.At, Z) + Out * (Flight::HalfLong + 6.0), static_cast<float>(Out.Rotation().Yaw), 1.f);
	if (RoofOf(H) == Roof::Landing)
	{
		Place(L.RoofPad, TT::ToVector(H.At, Z + 0.4), H.Pick % 2 * 90.f, static_cast<float>(FMath::Min3(1.0, Part.SizeX / 1700.0, Part.SizeY / 1700.0)));
	}
	static const FLinearColor Cloth[4] = {{0.9f, 0.35f, 0.25f}, {0.35f, 0.6f, 0.75f}, {0.85f, 0.65f, 0.3f}, {0.45f, 0.6f, 0.4f}};
	const FLinearColor& Tone = Cloth[H.Pick / 11 % 4];
	const float Data[4] = {Tone.R, Tone.G, Tone.B, 0.f};
	for (const Piece& P : TTHouse::Furniture(H, H.Floors))
	{
		if (P.What == Thing::Stairs)
		{
			continue;
		}
		UInstancedStaticMeshComponent* Layer = L.RoofThings[static_cast<int32>(P.What)];
		Layer->SetCustomData(Layer->AddInstance(FTransform(FRotator(0.f, P.Turn * 90.f, 0.f), TT::ToVector(P.At, Z)), true), MakeArrayView(Data), false);
		const Box B = P.Space();
		AddBox(L.Blocker, FVector(P.At.X, P.At.Y, Z + B.Z1 * 0.5), FVector(B.X1 - B.X0, B.Y1 - B.Y0, B.Z1));
	}
}

void ATTCityGenerator::AddTree(const FVector& Where, float Scale, FRandomStream& Rng, bool bGreen)
{
	Place((bGreen ? L.Greens : L.Trees)[Rng.RandRange(0, 2)], Where, Rng.FRandRange(0.f, 360.f), Scale);
	if (TTMap::View().Kind == TTMap::Trees::Rock) // a boulder, or a plant under its glass
	{
		const double Wide = (bGreen ? 110.0 : 84.0) * Scale, High = (bGreen ? 105.0 : 190.0) * Scale;
		AddBox(L.Blocker, Where + FVector(0, 0, High * 0.5), FVector(Wide, Wide, High));
		return;
	}
	AddBox(L.Blocker, Where + FVector(0, 0, 150), FVector(36.0 * Scale, 36.0 * Scale, 300));
}

int32 ATTCityGenerator::AddPanel(UInstancedStaticMeshComponent* Layer, const FVector& Where, float Yaw, double Width, double Height, const TTStreet::Cell& Cell, float Glow) const
{
	const int32 Index = Layer->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Where, FVector(1.0, Width / 100.0, Height / 100.0)), true);
	// Read by M_Signs and M_Posters: the part of the picture and the light.
	const float Data[5] = {static_cast<float>(Cell.U), static_cast<float>(Cell.V), static_cast<float>(Cell.W), static_cast<float>(Cell.H), Glow * SignLight};
	Layer->SetCustomData(Index, MakeArrayView(Data), false);
	return Index;
}

void ATTCityGenerator::AddTrims(const TTHouse::House& H, const FLinearColor& Color)
{
	using namespace TTTrim;
	const int32 House = static_cast<int32>(Homes.size()) - 1, Low = TTHouse::LowFloors(H.Floors);
	Fronts.resize(FMath::Max(Fronts.size(), static_cast<size_t>(House * 8 + 8)));
	for (const Ornament& O : TrimsOf(H))
	{
		UInstancedStaticMeshComponent* Layer = L.Trims[static_cast<int32>(O.What)];
		const TTHouse::House Part = TTHouse::PartOf(H, O.Level);
		const double Out = O.Sign * (O.Side ? Part.SizeY : Part.SizeX) * 0.5, Foot = O.Level * TTHouse::Storey + O.Up;
		const Shape& Mesh = ShapeOf(O.What);
		FPart P;
		P.At = FTransform(FRotator(0.0, O.Side ? O.Sign * 90.0 : O.Sign > 0 ? 0.0 : 180.0, 0.0),
			FVector(H.At.X + (O.Side ? O.Along : Out), H.At.Y + (O.Side ? Out : O.Along), TTLogic::SidewalkHeight + Foot), FVector(1.0, O.Wide / Mesh.Wide, O.High / Mesh.High));
		P.Layer = Layer;
		P.Index = Layer->AddInstance(P.At, true);
		const Paint Tone = PaintOf(O.Paint, {Color.R, Color.G, Color.B});
		const float Data[4] = {static_cast<float>(Tone.R), static_cast<float>(Tone.G), static_cast<float>(Tone.B), 0.f};
		Layer->SetCustomData(P.Index, MakeArrayView(Data), false);
		if (Stays(O.What))
		{
			continue;
		}
		// Falls as a whole when its middle is gone, see TTTrim::Falls.
		P.bHangs = true;
		P.Space = {O.Along - 12.0, O.Along + 12.0, Foot + O.High * 0.5 - 6.0, Foot + O.High * 0.5 + 6.0};
		Fronts[FrontOf(House, O.Side, O.Sign, O.Level >= Low)].push_back(P);
	}
}

void ATTCityGenerator::AddShops(const FVector& Base, const TTHouse::House& H)
{
	const double SizeX = H.SizeX, SizeY = H.SizeY, SignX = H.SignX, SignY = H.SignY;
	const uint32 House = H.Pick;
	const int32 Floors = H.Floors;
	// Side 0 looks along X, side 1 along Y; Along is measured from the middle of the wall.
	auto At = [&](int32 Side, double Along, double Out, double Z) { return Base + (Side ? FVector(Along, SignY * (SizeY * 0.5 + Out), Z) : FVector(SignX * (SizeX * 0.5 + Out), Along, Z)); };
	auto Yaw = [&](int32 Side) { return static_cast<float>(Side ? SignY * 90.0 : SignX > 0 ? 0.0 : 180.0); };
	// Falls with the wall.
	auto Hang = [&](UInstancedStaticMeshComponent* Layer, int32 Side, double Along, double Out, double Z, double Width, double Height, const TTStreet::Cell& Cell, float Glow)
	{
		FPart P;
		P.Layer = Layer;
		P.Index = AddPanel(Layer, At(Side, Along, Out, Z), Yaw(Side), Width, Height, Cell, Glow);
		P.bHangs = true;
		P.Space = {Along - Width * 0.5, Along + Width * 0.5, Z - Height * 0.5, Z + Height * 0.5};
		Layer->GetInstanceTransform(P.Index, P.At, true);
		Fronts[FrontOf(static_cast<int32>(Homes.size()) - 1, Side, Side ? H.SignY : H.SignX, false)].push_back(P);
	};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Width = Side ? SizeX : SizeY;
		const int32 Bays = FMath::Max(1, FMath::RoundToInt(Width / 480.0)); // as in M_Facade
		const double Bay = Width / Bays, Sign = FMath::Min(440.0, Bay - 48.0);
		for (int32 K = 0; K < Bays; ++K)
		{
			const double Along = (K + 0.5) * Bay - Width * 0.5;
			const bool bDoor = K == TTHouse::DoorBay(H, Side);
			if (const int32 Shop = bDoor ? TTHouse::DoorShop(H, Side) : TTStreet::ShopAt(House, Side, K); Shop >= 0)
			{
				Hang(L.Shops, Side, Along, 4.0, 300.0, Sign, Sign / 8.0, TTStreet::ShopCell(Shop), 0.25f);
			}
			else if (const int32 Poster = TTStreet::PosterAt(House, Side, K); Poster >= 0)
			{
				Hang(L.Posters, Side, Along + ((K + Side) & 1 ? 1.0 : -1.0) * Bay * 0.25, 2.0, 144.0, 99.0, 132.0, TTStreet::PosterCell(Poster), 0.12f);
			}
		}
	}
	if (const int32 Board = TTStreet::BoardAt(House, Floors); Board >= 0)
	{
		const int32 Side = TTStreet::BoardSide(House);
		const double Width = FMath::Min(1000.0, (Side ? SizeX : SizeY) * 0.62), Roof = Floors * FloorHeight;
		Place(L.Billboard, At(Side, 0.0, -90.0, Roof), Yaw(Side), static_cast<float>(Width / 1000.0));
		if (TTHouse::Box Space; TTHouse::BoardOn(H, Space))
		{
			AddBox(L.Blocker, FVector((Space.X0 + Space.X1) * 0.5, (Space.Y0 + Space.Y1) * 0.5, Base.Z + Roof + (Space.Z0 + Space.Z1) * 0.5), FVector(Space.X1 - Space.X0, Space.Y1 - Space.Y0, Space.Z1 - Space.Z0));
		}
		AddPanel(L.Boards, At(Side, 0.0, -90.0, Roof + 0.14 * Width + 0.25 * Width), Yaw(Side), Width, Width * 0.5, TTStreet::BoardCell(Board), 0.2f);
	}
}

void ATTCityGenerator::AddSign(const FVector& Where, float Yaw, const TCHAR* Text, float Size, const FColor& Color, float VisibleTo)
{
	UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(this);
	Sign->SetupAttachment(GetRootComponent());
	Sign->SetRelativeLocationAndRotation(Where, FRotator(0.f, Yaw, 0.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->SetWorldSize(Size);
	Sign->SetText(FText::FromString(Text));
	Sign->SetTextRenderColor(Color);
	if (SignMaterial)
	{
		Sign->SetTextMaterial(SignMaterial);
	}
	Sign->SetCullDistance(VisibleTo);
	Sign->SetCastShadow(false);
	Sign->RegisterComponent();
	AddInstanceComponent(Sign);
}

void ATTCityGenerator::MakeRoomLayers(FRoomLayers& To, const TCHAR* Name, bool bHigh)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TT::CubePath());
	const auto Named = [Name](const TCHAR* What) { return FString(Name) + What; };
	To.Rooms = TTArt::Layer(this, *Named(TEXT("Rooms")), Cube, RoomMaterial, true);
	To.Rooms->SetNumCustomDataFloats(9);
	To.Walls = TTArt::Layer(this, *Named(TEXT("Walls")), Cube, WindowMaterial, true);
	To.Walls->SetNumCustomDataFloats(9);
	To.Walls->SetCastShadow(false);
	To.Walls->SetCullDistances(0, bHigh ? 7500 : 9000); // through a hole one sees them from the street
	if (GlassMaterial)
	{
		To.Glass = TTArt::Layer(this, *Named(TEXT("Glass")), Cube, GlassMaterial, false);
		To.Glass->SetNumCustomDataFloats(9);
		To.Glass->SetCastShadow(false);
		To.Glass->SetCullDistances(0, 5500);
		To.Glass->SetAffectDistanceFieldLighting(false);
		To.Glass->SetAffectDynamicIndirectLighting(false);
	}
	To.Stops = TTArt::Layer(this, *Named(TEXT("Stops")), Cube, nullptr, true);
	To.Stops->SetVisibility(false);
	To.Lamps = TTArt::Layer(this, *Named(TEXT("Lamps")), TTArt::HouseMesh(TEXT("SM_InLamp")), nullptr, false);
	static const TCHAR* Pieces[RoomThings] = {TEXT("SM_InShelf"), TEXT("SM_InIsland"), TEXT("SM_InCounter"), TEXT("SM_InTable"), TEXT("SM_InSofa"), TEXT("SM_InCrates"),
		TEXT("SM_InPlant"), TEXT("SM_InBed"), TEXT("SM_InLocker"), TEXT("SM_InStairs")};
	// The rooms have light of their own and are only seen from close by; those above, one house, only from the floors next to them.
	To.Rooms->SetCastShadow(false);
	To.Rooms->SetCullDistances(0, bHigh ? 7500 : 9000);
	To.Lamps->SetCastShadow(false);
	To.Lamps->SetCullDistances(0, bHigh ? 3500 : 6000);
	To.Lamps->SetAffectDistanceFieldLighting(false);
	To.Shades = MakeShades(*Named(TEXT("Shades")));
	static const TCHAR* Accents[TTTrim::Decors] = {TEXT("SM_InRug"), TEXT("SM_InPicture"), TEXT("SM_InPrint"), TEXT("SM_InClock"), TEXT("SM_InRadiator"), TEXT("SM_InCurtain"), TEXT("SM_InBlind"),
		TEXT("SM_InExit"), TEXT("SM_InSwitch"), TEXT("SM_InSocket"), TEXT("SM_InExtinguisher"), TEXT("SM_InVent"), TEXT("SM_InDetector"), TEXT("SM_InMat"), TEXT("SM_InNotice"), TEXT("SM_InPendant")};
	for (int32 K = 0; K < RoomThings + TTTrim::Decors; ++K)
	{
		const bool bAccent = K >= RoomThings;
		const TCHAR* Mesh = bAccent ? Accents[K - RoomThings] : Pieces[K];
		UInstancedStaticMeshComponent* Piece = TTArt::Layer(this, *Named(Mesh), TTArt::HouseMesh(Mesh), RoomMaterial, false);
		(bAccent ? To.Decor[K - RoomThings] : To.Furniture[K]) = Piece;
		Piece->SetNumCustomDataFloats(9);
		Piece->SetCastShadow(false);
		Piece->SetCullDistances(bHigh ? 3000 : 3800, bHigh ? 3500 : 5000);
		Piece->SetAffectDistanceFieldLighting(false);
	}
}

UInstancedStaticMeshComponent* ATTCityGenerator::MakeShades(const TCHAR* Name)
{
	UInstancedStaticMeshComponent* Layer = TTArt::Layer(this, Name, LoadObject<UStaticMesh>(nullptr, TT::CubePath()), TTArt::Material(TEXT("M_Shade")), false);
	Layer->SetNumCustomDataFloats(4);
	Layer->SetCastShadow(false);
	Layer->SetCullDistances(0, 3800);
	Layer->SetAffectDistanceFieldLighting(false);
	Layer->SetAffectDynamicIndirectLighting(false);
	return Layer;
}

void ATTCityGenerator::CreateLayers()
{
	L.Steps = MakeShades(TEXT("Steps"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TT::CubePath());
	auto Solid = [this](const FLinearColor& Color, float Roughness)
	{
		UMaterialInstanceDynamic* Made = TTArt::Make(this, TEXT("M_Solid"), Color, {Roughness});
		Made->SetScalarParameterValue(TEXT("SnowLies"), 1.f); // only seen where there is snow
		return Made;
	};
	const TTMap::Look& View = TTMap::View();
	auto Own = [this](const TCHAR* Mesh) { return TTArt::Layer(this, Mesh, TTArt::Mesh(Mesh), nullptr, false); };

	L.Road = TTArt::Layer(this, TEXT("Road"), Cube, TTArt::Material(TEXT("M_Road")), true);
	L.Grass = TTArt::Layer(this, TEXT("Grass"), Cube, TTArt::Material(TEXT("M_Grass")), true);
	L.Sand = TTArt::Layer(this, TEXT("Sand"), Cube, TTArt::Material(TEXT("M_Sand")), true);
	L.Water = TTArt::Layer(this, TEXT("Water"), Cube, TTArt::Material(TEXT("M_Water")), false);
	L.Pavement = TTArt::Layer(this, TEXT("Pavement"), Cube, TTArt::Make(this, TEXT("M_Paving"), TT::ToColor(View.Pavement)), true);
	L.Path = TTArt::Layer(this, TEXT("Path"), Cube, TTArt::Make(this, TEXT("M_Paving"), TT::ToColor(View.Path)), false);
	L.Kerb = TTArt::Layer(this, TEXT("Kerb"), Cube, Solid(FLinearColor(0.47f, 0.46f, 0.44f), 0.85f), false);
	L.Yellow = TTArt::Layer(this, TEXT("LineYellow"), Cube, TTArt::Make(this, TEXT("M_Marking"), FLinearColor(0.78f, 0.5f, 0.06f)), false);
	L.White = TTArt::Layer(this, TEXT("LineWhite"), Cube, TTArt::Make(this, TEXT("M_Marking"), FLinearColor(0.72f, 0.72f, 0.7f)), false);
	L.Facade = TTArt::Layer(this, TEXT("Facade"), Cube, TTArt::Material(TEXT("M_Facade")), true);
	// The material hides the inner side of the fronts, so that the city is seen through the windows. Nothing moves there: the shadows may stay as they are.
	L.Facade->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Rigid;
	L.Facade->MarkRenderStateDirty();
	L.Skyline = TTArt::Layer(this, TEXT("Skyline"), Cube, TTArt::Material(TEXT("M_Facade")), false);
	L.Parapet = TTArt::Layer(this, TEXT("Parapet"), Cube, Solid(FLinearColor(0.33f, 0.32f, 0.30f), 0.85f), true);
	L.Blocker = TTArt::Layer(this, TEXT("Blocker"), Cube, nullptr, true);
	RoomMaterial = TTArt::Make(this, TEXT("M_Interior"), FLinearColor::White);
	WindowMaterial = TTArt::Make(this, TEXT("M_InteriorWall"), FLinearColor::White);
	if (TTArt::IsAvailable())
	{
		GlassMaterial = TTArt::Make(this, TEXT("M_HouseGlass"), FLinearColor::White);
	}
	MakeRoomLayers(L.Low, TEXT("Low"), false);
	for (int32 K = 0; K < OpenHouses; ++K)
	{
		MakeRoomLayers(L.High[K], K ? TEXT("High2") : TEXT("High1"), true);
		NoteOpen(K, nullptr, 0);
	}
	L.Rest[0] = TTArt::Layer(this, TEXT("FrontRest"), Cube, L.Facade->GetMaterial(0), true);
	L.Rest[0]->SetNumCustomDataFloats(12);
	L.Rest[0]->ShadowCacheInvalidationBehavior = L.Facade->ShadowCacheInvalidationBehavior;
	L.Rest[1] = TTArt::Layer(this, TEXT("WallRest"), Cube, WindowMaterial, true);
	L.Rest[1]->SetNumCustomDataFloats(9);
	L.Rest[1]->SetCastShadow(false);
	L.Rest[1]->SetCullDistances(0, 9000);
	if (L.Low.Glass)
	{
		L.Rest[2] = TTArt::Layer(this, TEXT("GlassRest"), Cube, GlassMaterial, false);
		L.Rest[2]->SetNumCustomDataFloats(9);
		L.Rest[2]->SetCastShadow(false);
		L.Rest[2]->SetCullDistances(0, 5500);
		L.Rest[2]->SetAffectDistanceFieldLighting(false);
		L.Rest[2]->SetAffectDynamicIndirectLighting(false);
	}
	L.CarStops = TTArt::Layer(this, TEXT("CarStops"), Cube, nullptr, true);
	L.DoorFrames = TTArt::Layer(this, TEXT("SM_DoorFrame"), TTArt::HouseMesh(TEXT("SM_DoorFrame")), nullptr, false);
	TTArt::FFinish Glow;
	Glow.Emissive = 1.5f;
	L.Cross = TTArt::Layer(this, TEXT("Cross"), Cube, TTArt::Make(this, TEXT("M_Solid"), FLinearColor(0.85f, 0.03f, 0.03f), Glow), false);
	L.Blue = TTArt::Layer(this, TEXT("Blue"), Cube, TTArt::Make(this, TEXT("M_Solid"), FLinearColor(0.02f, 0.07f, 0.32f), {0.35f}), false);
	// Palms stand in the streets of the desert town and cacti in its parks; everywhere else the same trees grow in both. On the Moon and on Mars plants need a glass, and stones lie in the parks.
	static const TCHAR* Kinds[7][3] = {{TEXT("SM_Tree1"), TEXT("SM_Tree2"), TEXT("SM_Tree3")}, {TEXT("SM_Pine1"), TEXT("SM_Pine2"), nullptr}, {TEXT("SM_Palm1"), TEXT("SM_Palm2"), nullptr},
		{TEXT("SM_Cactus1"), TEXT("SM_Cactus2"), nullptr}, {TEXT("SM_Bare1"), TEXT("SM_Bare2"), nullptr}, {TEXT("SM_Rock1"), TEXT("SM_Rock2"), nullptr}, {TEXT("SM_Pod1"), TEXT("SM_Pod2"), nullptr}};
	const TCHAR* const* Green = Kinds[static_cast<int32>(View.Kind)];
	const TCHAR* const* Street = View.Kind == TTMap::Trees::Cactus ? Kinds[2] : View.Kind == TTMap::Trees::Rock ? Kinds[6] : Green;
	for (int32 K = 0; K < 3; ++K)
	{
		L.Trees[K] = Street[K] ? Own(Street[K]) : L.Trees[0];
		L.Greens[K] = Street == Green ? L.Trees[K] : Green[K] ? Own(Green[K]) : L.Greens[0];
	}
	L.Tuft = Own(TEXT("SM_Grass"));
	const bool bSpace = View.Kind == TTMap::Trees::Rock;
	L.Hedge = Own(bSpace ? TEXT("SM_Stones") : TEXT("SM_Hedge"));
	L.Lamp = Own(TEXT("SM_Lamp"));
	L.Bench = Own(TEXT("SM_Bench"));
	L.Bin = Own(TEXT("SM_Bin"));
	L.Hydrant = Own(TEXT("SM_Hydrant"));
	L.Planter = Own(bSpace ? TEXT("SM_GlassBed") : TEXT("SM_Planter"));
	L.BusStop = Own(TEXT("SM_BusStop"));
	UMaterialInterface* Detail = TTArt::Material(TEXT("M_Detail"));
	auto Detailed = [this, Detail](const TCHAR* Name, UStaticMesh* Mesh, bool bSolid, int32 VisibleTo)
	{
		UInstancedStaticMeshComponent* Layer = TTArt::Layer(this, Name, Mesh, Detail, bSolid);
		Layer->SetNumCustomDataFloats(4);
		Layer->SetCullDistances(VisibleTo * 9 / 10, VisibleTo);
		return Layer;
	};
	L.Trim = Detailed(TEXT("Trim"), Cube, true, 0);
	L.TrimSoft = Detailed(TEXT("TrimSoft"), Cube, false, 60000);
	L.TrimSoft->SetAffectDistanceFieldLighting(false);
	// The order of TTHouse::Thing; only what stands on roofs.
	static const TCHAR* OnRoofs[TTHouse::Things] = {nullptr, nullptr, nullptr, TEXT("SM_RoofTable"), TEXT("SM_InSofa"), nullptr, TEXT("SM_InPlant"), nullptr, nullptr, nullptr,
		TEXT("SM_RoofUnit"), TEXT("SM_WaterTank"), TEXT("SM_RoofSolar"), TEXT("SM_Bench"), TEXT("SM_RoofGarden"), TEXT("SM_RoofDuct"), TEXT("SM_RoofSkylight"), TEXT("SM_RoofMast")};
	for (int32 K = 0; K < TTHouse::Things; ++K)
	{
		if (OnRoofs[K])
		{
			const bool bHigh = K == static_cast<int32>(TTHouse::Thing::Tank) || K == static_cast<int32>(TTHouse::Thing::Mast);
			L.RoofThings[K] = Detailed(*(FString(TEXT("Roof")) + OnRoofs[K]), TTArt::HouseMesh(OnRoofs[K]), false, bHigh ? 0 : 20000);
		}
	}
	// The order of TTTrim::Deco. The last one, the round corner of a house in space, is on no house of the other maps.
	static const TCHAR* OnFronts[TTTrim::Decos] = {TEXT("SM_TrimSill"), TEXT("SM_TrimHood"), TEXT("SM_TrimFlowers"), TEXT("SM_TrimAwning"), TEXT("SM_TrimBlind"), TEXT("SM_TrimPorch"), TEXT("SM_TrimPipe"), TEXT("SM_TrimCooler"),
		TEXT("SM_TrimLamp"), TEXT("SM_TrimEscape"), TEXT("SM_TrimFin"), TEXT("SM_TrimBelt"), TEXT("SM_TrimPier"), TEXT("SM_TrimDish"), TEXT("SM_TrimVent"), TEXT("SM_TrimSpots"), TEXT("SM_TrimStrut")};
	for (int32 K = 0; K < TTTrim::Decos; ++K)
	{
		const bool bSmall = TTTrim::IsSmall(static_cast<TTTrim::Deco>(K));
		L.Trims[K] = Detailed(OnFronts[K] + 3, static_cast<TTTrim::Deco>(K) == TTTrim::Deco::Strut && !bSpace ? Cube : TTArt::HouseMesh(OnFronts[K]), false, bSmall ? 11000 : 26000);
		L.Trims[K]->SetAffectDistanceFieldLighting(false);
		L.Trims[K]->SetAffectDynamicIndirectLighting(false);
	}
	L.HutFrame = Detailed(TEXT("HutFrame"), TTArt::HouseMesh(TEXT("SM_HutFrame")), false, 16000);
	L.RoofPad = Detailed(TEXT("RoofPad"), TTArt::Mesh(TEXT("SM_RoofPad")), false, 60000);
	L.Billboard = Own(TEXT("SM_Billboard"));
	auto Panels = [this](const TCHAR* Name, const TCHAR* Material, int32 VisibleTo)
	{
		UInstancedStaticMeshComponent* Layer = TTArt::Layer(this, Name, TTArt::Mesh(TEXT("SM_Panel")), TTArt::Material(Material), false);
		Layer->SetNumCustomDataFloats(5);
		Layer->SetCullDistances(0, VisibleTo);
		Layer->SetCastShadow(false);
		return Layer;
	};
	L.Boards = Panels(TEXT("Boards"), TEXT("M_Signs"), 0);
	L.Shops = Panels(TEXT("Shops"), TEXT("M_Signs"), 16000);
	L.Posters = Panels(TEXT("Posters"), TEXT("M_Posters"), 9000);
	L.Signal = Own(TEXT("SM_Signal"));
	L.Signal->SetNumCustomDataFloats(2);
	L.Houses[0] = Own(TEXT("SM_House1"));
	L.Houses[1] = Own(TEXT("SM_House2"));
	L.Houses[2] = Own(TEXT("SM_House3"));
	for (int32 K = 0; K < 3; ++K)
	{
		static const TCHAR* LayerNames[] = {TEXT("FarTree1"), TEXT("FarTree2"), TEXT("FarTree3")};
		L.FarTrees[K] = Green[K] ? TTArt::Layer(this, LayerNames[K], TTArt::Mesh(Green[K]), nullptr, false) : L.FarTrees[0];
	}
	L.OuterRoad = TTArt::Layer(this, TEXT("OuterRoad"), Cube, TTArt::Material(TEXT("M_Road")), false);
	L.Field = TTArt::Layer(this, TEXT("Field"), Cube, TTArt::Material(TEXT("M_Field")), false);

	// Custom data layout: see AddBuilding.
	L.Facade->SetNumCustomDataFloats(12);
	L.Skyline->SetNumCustomDataFloats(12);
	// Things you bump into but never see: tree trunks, lamp posts and the edge of the world.
	L.Blocker->SetVisibility(false);
	L.Blocker->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	L.CarStops->SetVisibility(false);
	// Of this type no question about bullets, eyes or wheels asks (TTShared.h).
	L.CarStops->SetCollisionObjectType(ECC_WorldDynamic);
	L.CarStops->SetCollisionResponseToAllChannels(ECR_Ignore);
	L.CarStops->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	L.DoorFrames->SetCullDistances(0, 16000);
	for (UInstancedStaticMeshComponent* Flat : {L.Road, L.Yellow, L.White, L.Path, L.Water, L.Skyline, L.Tuft, L.Grass, L.Sand, L.OuterRoad, L.Field,
		L.FarTrees[0], L.FarTrees[1], L.FarTrees[2]})
	{
		Flat->SetCastShadow(false);
	}
	// Four thousand trees outside: nobody sees their leaves move, but the graphics card would draw all of them twice.
	for (UInstancedStaticMeshComponent* Wood : L.FarTrees)
	{
		Wood->SetEvaluateWorldPositionOffset(false);
	}
	// Flat slabs have useless distance fields: near their edges Lumen would see a wall that is not there.
	for (UInstancedStaticMeshComponent* Slab : {L.Pavement, L.Kerb, L.Path, L.Yellow, L.White, L.Grass, L.Sand, L.Water, L.Tuft, L.Parapet, L.OuterRoad, L.Field, L.FarTrees[0], L.FarTrees[1], L.FarTrees[2]})
	{
		Slab->SetAffectDistanceFieldLighting(false);
	}
	L.Tuft->SetCullDistances(3800, 5200);
	for (UInstancedStaticMeshComponent* Small : {L.Bench, L.Bin, L.Hydrant})
	{
		Small->SetCullDistances(12000, 15000);
	}
}

void ATTCityGenerator::SeeFar(bool bNow)
{
	if (bNow == !UsualReach.IsEmpty())
	{
		return;
	}
	if (bNow)
	{
		ForEachComponent<UInstancedStaticMeshComponent>(false, [this](UInstancedStaticMeshComponent* Layer)
		{
			int32 From = 0, To = 0;
			Layer->GetCullDistances(From, To);
			if (To > 0)
			{
				UsualReach.Add({Layer, FIntPoint(From, To)});
				Layer->SetCullDistances(From * 5 / 2, To * 5 / 2);
			}
		});
		return;
	}
	for (const TPair<TWeakObjectPtr<UInstancedStaticMeshComponent>, FIntPoint>& Was : UsualReach)
	{
		if (Was.Key.IsValid())
		{
			Was.Key->SetCullDistances(Was.Value.X, Was.Value.Y);
		}
	}
	UsualReach.Reset();
}

void ATTCityGenerator::BuildGround(FRandomStream& Rng)
{
	const double Belt = WorldEdge - CityEdge;
	// Roads are simply the gaps between the blocks.
	AddBox(L.Road, FVector(0, 0, -50), FVector(2 * CityEdge, 2 * CityEdge, 100));
	// The north side reaches further: the Bitcoin maze compound sits there (TTMazeLogic.h).
	AddBox(L.Grass, FVector((CityEdge + NorthEdge) * 0.5, 0, -50), FVector(NorthEdge - CityEdge, 2 * WorldEdge, 100));
	AddBox(L.Grass, FVector(0, CityEdge + Belt * 0.5, -50), FVector(2 * CityEdge, Belt, 100));
	AddBox(L.Grass, FVector(0, -CityEdge - Belt * 0.5, -50), FVector(2 * CityEdge, Belt, 100));

	// South: a strip of grass, the beach and the sea.
	const double GrassEnd = -CityEdge - 1100.0;
	AddBox(L.Grass, FVector((GrassEnd - CityEdge) * 0.5, 0, -50), FVector(1100, 2 * WorldEdge, 100));
	const bool bOther = TTMap::Chosen() > 0;
	if (bOther)
	{
		BuildCoast();
	}
	else
	{
		AddBox(L.Sand, FVector((GrassEnd + ShoreX) * 0.5, 0, -51), FVector(GrassEnd - ShoreX, 2 * WorldEdge, 100));
		L.Sand->AddInstance(FTransform(FRotator(5.f, 0.f, 0.f), FVector(ShoreX - 1490, 0, -181), FVector(30.0, 2 * WorldEdge / 100.0 + 800, 1.0)), true);
		AddBox(L.Water, FVector(-WorldEdge - 150000 + 700, 0, -95), FVector(300000, 400000, 100));

		// Land beyond the edge of the world; only seen from far away.
		AddBox(L.Grass, FVector((NorthEdge + 130000) * 0.5 - 20, 0, -58), FVector(130000 - NorthEdge + 40, 260000, 100));
		for (const double Side : {-1.0, 1.0})
		{
			AddBox(L.Grass, FVector((NorthEdge - WorldEdge) * 0.5, Side * (WorldEdge + 60000), -58), FVector(NorthEdge + WorldEdge, 120000 + 40, 100));
		}
	}

	// Invisible walls keep everyone inside; a hedge marks them on land.
	const double WallH = 3000.0;
	AddBox(L.Blocker, FVector(NorthEdge, 0, WallH * 0.5), FVector(200, 2 * WorldEdge + 200, WallH));
	AddBox(L.Blocker, FVector(-WorldEdge, 0, WallH * 0.5), FVector(200, 2 * WorldEdge + 200, WallH));
	for (const double Side : {-1.0, 1.0})
	{
		AddBox(L.Blocker, FVector((NorthEdge - WorldEdge) * 0.5, Side * WorldEdge, WallH * 0.5), FVector(NorthEdge + WorldEdge + 200, 200, WallH));
		for (double X = -CityEdge - 900; X < NorthEdge; X += 290)
		{
			Place(L.Hedge, FVector(X, Side * (WorldEdge - 60), 0), 0.f, 1.5f);
		}
	}
	for (double Y = -WorldEdge + 100; Y < WorldEdge; Y += 290)
	{
		Place(L.Hedge, FVector(NorthEdge - 60, Y, 0), 90.f, 1.5f);
	}

	// Trees in the green belt.
	for (int32 K = 0; K < 270; ++K)
	{
		const double Out = Rng.FRandRange(CityEdge + 500, WorldEdge - 500);
		const double Along = Rng.FRandRange(-CityEdge, CityEdge);
		const FVector Base = K % 3 == 0 ? FVector(Rng.FRandRange(CityEdge + 500, NorthEdge - 400), Along * 1.12, 0) : FVector(Along, K % 3 == 1 ? Out : -Out, 0);
		if (TTMaze::IsInCompound(TT::ToVec2(Base), 300.0) || (Base.X > CityEdge && FMath::Abs(Base.Y) < 2200.0))
		{
			continue; // keep the maze and its approach clear
		}
		if (TTMap::View().Beyond == TTMap::Outside::Desert && K % 4)
		{
			continue; // hardly anything grows there
		}
		AddTree(Base, Rng.FRandRange(0.9f, 1.45f), Rng, true);
	}
	ScatterGrass(FVector2D(CityEdge, -WorldEdge), FVector2D(NorthEdge, WorldEdge), 0.f, 19000, Rng);
	ScatterGrass(FVector2D(GrassEnd, -WorldEdge), FVector2D(-CityEdge, WorldEdge), 0.f, 5200, Rng);
	for (const double Side : {-1.0, 1.0})
	{
		const double A = Side * CityEdge, B = Side * WorldEdge;
		ScatterGrass(FVector2D(-CityEdge, FMath::Min(A, B)), FVector2D(CityEdge, FMath::Max(A, B)), 0.f, 7000, Rng);
	}
}

void ATTCityGenerator::ScatterGrass(const FVector2D& Min, const FVector2D& Max, float Z, int32 Count, FRandomStream& Rng)
{
	TArray<FTransform> Tufts;
	Tufts.Reserve(Count);
	for (int32 K = 0; K < Count * Growth; ++K)
	{
		const FVector Where(Rng.FRandRange(Min.X, Max.X), Rng.FRandRange(Min.Y, Max.Y), Z);
		if (Where.X > CityEdge && (TTMaze::IsInCompound(TT::ToVec2(Where)) || (FMath::Abs(Where.Y) < 1850.0 && Where.X < TTMaze::OriginX + 50.0)))
		{
			continue;
		}
		Tufts.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Where, FVector(Rng.FRandRange(0.8f, 1.7f))));
	}
	L.Tuft->AddInstances(Tufts, false, true);
}

void ATTCityGenerator::BuildSkyline(FRandomStream& Rng)
{
	// Towers in the haze on the three land sides.
	for (int32 K = 0; K < 260; ++K)
	{
		const double Angle = FMath::DegreesToRadians(Rng.FRandRange(-112.f, 112.f));
		const double Far = Rng.FRandRange(50000.f, 92000.f);
		FVector Base(FMath::Cos(Angle) * Far, FMath::Sin(Angle) * Far, -8);
		if (Base.X < NorthEdge + 4000.0 && FMath::Abs(Base.Y) < WorldEdge + 4000.0)
		{
			Base.X += NorthEdge + 4000.0 - CityEdge; // not on the ground of the largest maze
		}
		const double H = FMath::Square(Rng.FRandRange(1.f, 2.6f)) * 2600.0;
		const int32 Style = Rng.RandRange(0, 3);
		const float Shade = Rng.FRandRange(0.26f, 0.5f);
		const double TowerX = Rng.FRandRange(1800.f, 4200.f), TowerY = Rng.FRandRange(1800.f, 4200.f);
		Towers.Add(FVector(Base.X, Base.Y, FMath::Max(TowerX, TowerY) * 0.5));
		AddBuilding(Base, FVector(TowerX, TowerY, FMath::RoundToDouble(H / FloorHeight) * FloorHeight), Style, FLinearColor(Shade, Shade * 0.97f, Shade * 0.93f), 0.25f, false);
	}
}

void ATTCityGenerator::BuildSuburbs(FRandomStream& Rng)
{
	// Beyond the hedge nobody can walk, but everybody can look: streets with houses, fields and woods up to the skyline.
	const double Reach = 24000.0, Step = 4200.0;
	auto Outside = [](const FVector& P, double Margin) { return P.X > NorthEdge + Margin || P.X < -WorldEdge - Margin || FMath::Abs(P.Y) > WorldEdge + Margin; };
	const double X0 = -CityEdge, X1 = NorthEdge + Reach, Y1 = WorldEdge + Reach;
	auto Plant = [this](UInstancedStaticMeshComponent* Layer, const FVector& P, float Yaw, float Scale, double Radius)
	{
		for (const FVector& T : Towers)
		{
			if (FMath::Abs(P.X - T.X) < T.Z + Radius && FMath::Abs(P.Y - T.Y) < T.Z + Radius)
			{
				return; // a tower stands there
			}
		}
		Place(Layer, P, Yaw, Scale);
	};
	// A wide grid of country roads.
	for (double Y = -Y1; Y <= Y1; Y += Step)
	{
		const bool bBeside = FMath::Abs(Y) > WorldEdge + 300.0;
		const double From = bBeside ? X0 : NorthEdge + 150.0;
		AddBox(L.OuterRoad, FVector((From + X1) * 0.5, Y, -6), FVector(X1 - From, 620, 8));
	}
	for (double X = X0 + 700.0; X <= X1; X += Step)
	{
		if (X > NorthEdge + 300.0)
		{
			AddBox(L.OuterRoad, FVector(X, 0, -5), FVector(620, 2 * Y1, 8));
			continue;
		}
		for (const double Side : {-1.0, 1.0})
		{
			AddBox(L.OuterRoad, FVector(X, Side * (WorldEdge + 150.0 + Reach * 0.5), -5), FVector(620, Reach, 8));
		}
	}
	// What lies between the roads.
	for (double X = X0 + 700.0; X < X1; X += Step)
	{
		for (double Y = -Y1; Y < Y1; Y += Step)
		{
			const FVector C(X + Step * 0.5, Y + Step * 0.5, -8);
			if (!Outside(C, Step * 0.5 + 200.0))
			{
				// Too close to the edge for houses: a few trees.
				for (int32 K = 0; K < 14; ++K)
				{
					const FVector P = C + FVector(Rng.FRandRange(-1900.f, 1900.f), Rng.FRandRange(-1900.f, 1900.f), 0);
					if (Outside(P, 250.0))
					{
						Plant(L.FarTrees[K % 3], P, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.8f, 1.4f), 250.0);
					}
				}
				continue;
			}
			const float Kind = Rng.FRand();
			if (Kind < 0.62f)
			{
				// Houses on all four sides, each with its front to the road.
				for (int32 Side = 0; Side < 4; ++Side)
				{
					const FVector Out = FRotator(0.f, 90.f * Side, 0.f).Vector(), Along(-Out.Y, Out.X, 0);
					for (int32 K = -1; K <= 1; ++K)
					{
						if (Rng.FRand() < 0.14f || (K != 0 && Side % 2))
						{
							continue;
						}
						const FVector P = C + Out * (Step * 0.5 - 1050.0) + Along * (K * 1150.0 + Rng.FRandRange(-60.f, 60.f));
						Plant(L.Houses[Rng.RandRange(0, 2)], P, static_cast<float>(Out.Rotation().Yaw) - 90.f, Rng.FRandRange(0.85f, 1.1f), 950.0);
					}
				}
				for (int32 K = 0; K < 9; ++K)
				{
					Plant(L.FarTrees[K % 3], C + FVector(Rng.FRandRange(-1750.f, 1750.f), Rng.FRandRange(-1750.f, 1750.f), 0), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.6f, 1.1f), 250.0);
				}
			}
			else if (Kind < 0.82f)
			{
				const int32 Index = L.Field->AddInstance(FTransform(FRotator::ZeroRotator, C + FVector(0, 0, 4), FVector(Step - 800, Step - 800, 10) / 100.0), true);
				(void)Index;
				for (double T = -Step * 0.5 + 450; T < Step * 0.5 - 400; T += 520)
				{
					Plant(L.FarTrees[Rng.RandRange(0, 2)], C + FVector(T, Step * 0.5 - 420, 0), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.5f, 0.8f), 250.0);
				}
			}
			else
			{
				for (int32 K = 0; K < 34; ++K)
				{
					Plant(L.FarTrees[Rng.RandRange(0, 2)], C + FVector(Rng.FRandRange(-1750.f, 1750.f), Rng.FRandRange(-1750.f, 1750.f), 0), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.9f, 1.6f), 250.0);
				}
			}
		}
	}
}

void ATTCityGenerator::BuildStreetSide(const FVector& Corner, const FVector& Along, const FVector& Out, double Length, bool bPark, TTMap::Way Beside, uint32 Stop, FRandomStream& Rng)
{
	// Corner is the kerb corner of the block; Along runs along the kerb; Out points at the road.
	const float OutYaw = static_cast<float>(Out.Rotation().Yaw);
	const FVector Line = Corner - Out * KerbInset + FVector(0, 0, TTLogic::SidewalkHeight);
	auto At = [&](double T) { return Line + Along * T; };

	for (const double T : {0.22, 0.78})
	{
		Place(L.Lamp, At(Length * T), OutYaw, 1.f);
		AddBox(L.Blocker, At(Length * T) + FVector(0, 0, 150), FVector(24, 24, 300));
	}
	for (const double T : {0.36, 0.5, 0.64})
	{
		if (Rng.FRand() < 0.8f && (Beside == TTMap::Way::Street || Beside == TTMap::Way::Canal)) // the others have trees of their own
		{
			AddTree(At(Length * T) + Along * Rng.FRandRange(-60.f, 60.f), Rng.FRandRange(0.62f, 0.8f), Rng);
			AddBox(L.Path, At(Length * T) + FVector(0, 0, 0.4), FVector(120, 120, 2));
		}
	}
	Place(L.Bin, At(Length * 0.22 + 130), Rng.FRandRange(0.f, 360.f), 1.f);
	if (Rng.FRand() < 0.45f)
	{
		Place(L.Hydrant, At(Length * 0.86), OutYaw, 1.f);
	}
	if (Rng.FRand() < 0.2f && Beside == TTMap::Way::Street)
	{
		const FVector Middle = At(Length * 0.71) - Out * 25.0;
		Place(L.BusStop, Middle, OutYaw, 1.f);
		// The light box at its end: a poster on both faces.
		for (int32 Face = 0; Face < 2; ++Face)
		{
			AddPanel(L.Posters, Middle + Along * (Face ? 203.2 : 184.8) + FVector(0, 0, 128), static_cast<float>((Face ? Along : -Along).Rotation().Yaw), 108.0, 144.0, TTStreet::PosterCell(TTStreet::StopPoster(Stop, Face)), 0.9f);
		}
	}
	if (bPark)
	{
		return;
	}
	// In front of the buildings: benches and planters with their back to the wall.
	const FVector Wall = Corner - Out * (TTLogic::SidewalkWidth + 5.0) + FVector(0, 0, TTLogic::SidewalkHeight);
	for (const double T : {0.3, 0.7})
	{
		if (Rng.FRand() < 0.5f)
		{
			Place(L.Bench, Wall + Along * (Length * T), OutYaw, 1.f);
		}
	}
}

void ATTCityGenerator::BuildPark(const FVector& Centre, double Inner, double Z, FRandomStream& Rng)
{
	AddBox(L.Grass, Centre + FVector(0, 0, Z + 2), FVector(Inner, Inner, 4));
	// Two crossing paths with a round plaza, hedges around the lawn with gaps at the paths.
	AddBox(L.Path, Centre + FVector(0, 0, Z + 4), FVector(Inner + 60, 260, 3));
	AddBox(L.Path, Centre + FVector(0, 0, Z + 4), FVector(260, Inner + 60, 3));
	AddBox(L.Path, Centre + FVector(0, 0, Z + 4.2), FVector(760, 760, 3), 45.f);
	Place(L.Planter, Centre + FVector(0, 0, Z + 5), 45.f, 1.5f);
	if (TTMap::View().Kind != TTMap::Trees::Rock) // the bed under the glass has its own plants
	{
		Place(L.Greens[0], Centre + FVector(0, 0, Z + 60), 0.f, 0.75f);
	}
	const double Half = Inner * 0.5 - 45;
	for (double T = 230; T < Half; T += 190)
	{
		for (const double S : {-1.0, 1.0})
		{
			for (const double E : {-1.0, 1.0})
			{
				Place(L.Hedge, Centre + FVector(S * T, E * Half, Z + 3), 0.f, 1.f);
				Place(L.Hedge, Centre + FVector(E * Half, S * T, Z + 3), 90.f, 1.f);
			}
		}
	}
	for (int32 K = 0; K < 4; ++K)
	{
		const FVector Dir = FRotator(0.f, 90.f * K, 0.f).Vector(), Side(-Dir.Y, Dir.X, 0);
		Place(L.Bench, Centre + Dir * 900 + Side * 185 + FVector(0, 0, Z + 3), static_cast<float>((-Side).Rotation().Yaw), 1.f);
		Place(L.Bench, Centre + Dir * 1300 - Side * 185 + FVector(0, 0, Z + 3), static_cast<float>(Side.Rotation().Yaw), 1.f);
	}
	for (int32 K = 0; K < 22; ++K)
	{
		const double X = Rng.FRandRange(290.f, static_cast<float>(Half) - 160.f) * (K & 1 ? 1 : -1);
		const double Y = Rng.FRandRange(290.f, static_cast<float>(Half) - 160.f) * (K & 2 ? 1 : -1);
		if (FMath::Abs(X) + FMath::Abs(Y) > 900)
		{
			AddTree(Centre + FVector(X, Y, Z + 3), Rng.FRandRange(0.85f, 1.3f), Rng, true);
		}
	}
	for (const double SX : {-1.0, 1.0})
	{
		for (const double SY : {-1.0, 1.0})
		{
			const FVector2D A(Centre.X + SX * 150, Centre.Y + SY * 150), B(Centre.X + SX * Half, Centre.Y + SY * Half);
			ScatterGrass(FVector2D(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y)), FVector2D(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y)), static_cast<float>(Z + 4), 900, Rng);
		}
	}
}

void ATTCityGenerator::Build(int32 Seed)
{
	if (bBuilt)
	{
		return;
	}
	bBuilt = true;
	CreateLayers();
	const bool bOther = TTMap::Chosen() > 0;
	const TTMap::Look& View = TTMap::View();
	if (bOther)
	{
		DressMap();
	}

	FRandomStream Rng(Seed);
	auto Rand = [&Rng](double Min, double Max) { return (double)Rng.FRandRange((float)Min, (float)Max); };
	const double RW = TTLogic::RoadWidth;
	const double SW = TTLogic::SidewalkWidth;
	const double SH = TTLogic::SidewalkHeight;
	BuildGround(Rng);
	FRandomStream Outer(Seed + 17); // its own numbers, so that the city itself stays the same
	if (bOther)
	{
		BuildHorizon(Outer);
	}
	else
	{
		BuildSkyline(Rng);
		BuildSuburbs(Outer);
	}

	static const FLinearColor Tints[4][3] = {
		{FLinearColor(0.56f, 0.48f, 0.37f), FLinearColor(0.62f, 0.57f, 0.50f), FLinearColor(0.50f, 0.36f, 0.27f)},
		{FLinearColor(0.16f, 0.18f, 0.21f), FLinearColor(0.10f, 0.12f, 0.14f), FLinearColor(0.23f, 0.22f, 0.21f)},
		{FLinearColor(0.34f, 0.13f, 0.08f), FLinearColor(0.42f, 0.20f, 0.12f), FLinearColor(0.27f, 0.15f, 0.11f)},
		{FLinearColor(0.52f, 0.51f, 0.48f), FLinearColor(0.42f, 0.43f, 0.43f), FLinearColor(0.60f, 0.56f, 0.49f)}};
	// On the Moon and on Mars every house is made of the modules of a base.
	const bool bBase = TTMap::InSpace(TTMap::Chosen()), bMars = View.Beyond == TTMap::Outside::Mars;
	auto Hull = [bMars](const TTHouse::House& H, const FLinearColor& Elsewhere)
	{
		const TTTrim::Paint P = TTTrim::HullOf(H, bMars);
		return H.bBase ? FLinearColor(P.R, P.G, P.B) : Elsewhere;
	};

	for (int32 BI = 0; BI < TTLogic::Blocks; ++BI)
	{
		for (int32 BJ = 0; BJ < TTLogic::Blocks; ++BJ)
		{
			const TTLogic::Vec2 A = TTLogic::NodePos(TTLogic::Node(BI, BJ));
			const TTLogic::Vec2 B = TTLogic::NodePos(TTLogic::Node(BI + 1, BJ + 1));
			const double X0 = A.X + RW * 0.5, X1 = B.X - RW * 0.5;
			const double Y0 = A.Y + RW * 0.5, Y1 = B.Y - RW * 0.5;
			const FVector C((X0 + X1) * 0.5, (Y0 + Y1) * 0.5, 0);
			const double Block = X1 - X0;
			const char Letter = TTMap::BlockAt(BI, BJ);
			if (Letter == 'L' && View.Snow < 0.5)
			{
				BuildPondBlock(C, Block);
			}
			else
			{
				AddBox(L.Pavement, FVector(C.X, C.Y, SH * 0.5), FVector(Block, Block, SH));
			}
			for (const double S : {-1.0, 1.0})
			{
				AddBox(L.Kerb, FVector(C.X, C.Y + S * (Block * 0.5 - 9), SH * 0.5 + 0.6), FVector(Block + 4, 22, SH));
				AddBox(L.Kerb, FVector(C.X + S * (Block * 0.5 - 9), C.Y, SH * 0.5 + 0.7), FVector(22, Block + 4, SH));
			}
			const double IX0 = X0 + SW, IY0 = Y0 + SW;
			const double Inner = Block - 2 * SW; // 3800
			const bool bPark = TTMap::IsPark(BI, BJ), bOpen = bPark || Letter == 'S' || Letter == 'Y';
			BuildStreetSide(FVector(X1, Y0, 0), FVector(0, 1, 0), FVector(1, 0, 0), Block, bOpen, TTMap::WayAt(BI + 1, BJ, false), TTLogic::Hash(BI * 8 + BJ, 0, 5), Rng);
			BuildStreetSide(FVector(X1, Y1, 0), FVector(-1, 0, 0), FVector(0, 1, 0), Block, bOpen, TTMap::WayAt(BI, BJ + 1, true), TTLogic::Hash(BI * 8 + BJ, 1, 5), Rng);
			BuildStreetSide(FVector(X0, Y1, 0), FVector(0, -1, 0), FVector(-1, 0, 0), Block, bOpen, TTMap::WayAt(BI, BJ, false), TTLogic::Hash(BI * 8 + BJ, 2, 5), Rng);
			BuildStreetSide(FVector(X0, Y0, 0), FVector(1, 0, 0), FVector(0, -1, 0), Block, bOpen, TTMap::WayAt(BI, BJ, true), TTLogic::Hash(BI * 8 + BJ, 3, 5), Rng);

			if (Letter == 'H')
			{
				AddBox(L.Grass, FVector(C.X, C.Y, SH + 2), FVector(Inner, Inner, 4));
				AddBox(L.Path, FVector(C.X + 1650, C.Y, SH + 4), FVector(700, 900, 3));
				const double Hgt = 7 * FloorHeight;
				TTHouse::House H;
				H.At = TTLogic::Vec2(C.X, C.Y);
				H.SizeX = 3000;
				H.SizeY = 2600;
				H.SignY = 0;
				H.Pick = 11;
				H.Floors = 7;
				H.bHospital = true;
				H.Style = Concrete;
				H.bBase = bBase;
				const FLinearColor Tint = Hull(H, FLinearColor(0.78f, 0.79f, 0.78f));
				const std::vector<TTHouse::Box> Shell = ShellOf(H);
				AddBuilding(FVector(C.X, C.Y, SH), FVector(H.SizeX, H.SizeY, Hgt), Concrete, Tint, 0.7f, true, &Shell, &H);
				AddRoom(H);
				AddRoof(H, Tint);
				AddTrims(H, Tint);
				ThrowRoofDice(Concrete, Rng);
				// Red cross on the +X facade, facing the road.
				const FVector Face(C.X + 1506, C.Y, SH + 1980);
				AddBox(L.Parapet, Face - FVector(2, 0, 0), FVector(8, 820, 820));
				AddBox(L.Cross, Face + FVector(6, 0, 0), FVector(14, 620, 200));
				AddBox(L.Cross, Face + FVector(6, 0, 0), FVector(14, 200, 620));
				AddBox(L.Blue, FVector(C.X + 1620, C.Y, SH + 305), FVector(260, 900, 40));
				AddSign(FVector(C.X + 1754, C.Y, SH + 355), 0.f, TEXT("CITY HOSPITAL"), 95.f, FColor(235, 240, 245));
				continue;
			}
			if (Letter == 'C')
			{
				const double Hgt = 4 * FloorHeight;
				TTHouse::House H;
				H.At = TTLogic::Vec2(C.X, C.Y);
				H.SizeX = 3200;
				H.SizeY = 3000;
				H.SignX = -1;
				H.SignY = 0;
				H.Pick = 12;
				H.Floors = 4;
				H.bStation = true;
				H.Style = Concrete;
				H.bBase = bBase;
				const FLinearColor Tint = Hull(H, FLinearColor(0.35f, 0.41f, 0.5f));
				const std::vector<TTHouse::Box> Shell = ShellOf(H);
				AddBuilding(FVector(C.X, C.Y, SH), FVector(H.SizeX, H.SizeY, Hgt), Concrete, Tint, 0.7f, true, &Shell, &H);
				AddRoom(H);
				AddRoof(H, Tint);
				AddTrims(H, Tint);
				ThrowRoofDice(Concrete, Rng);
				AddBox(L.Blue, FVector(C.X - 1606, C.Y, SH + Hgt - 120), FVector(16, 1900, 190));
				AddBox(L.Blue, FVector(C.X - 1700, C.Y, SH + 305), FVector(220, 1000, 40));
				AddSign(FVector(C.X - 1618, C.Y, SH + Hgt - 120), 180.f, TEXT("POLICE"), 150.f, FColor(235, 240, 250));
				continue;
			}
			if (Letter == 'L' || Letter == 'W' || Letter == 'S' || Letter == 'Y')
			{
				BuildGreen(Letter, FVector(C.X, C.Y, SH), Inner, Rng);
				continue;
			}
			if (bPark)
			{
				BuildPark(C, Inner, SH, Rng);
				continue;
			}
			auto LitShare = [&]() { return bOther ? Rng.FRandRange(static_cast<float>(View.LitFrom), static_cast<float>(View.LitTo)) : Rng.FRandRange(0.2f, 0.45f); };
			if (Letter == 'B')
			{
				const TTHouse::House H = TTHouse::HallOf(BI, BJ);
				const int32 Style = TTMap::StyleFor(H.Floors, H.Pick);
				const double Hgt = H.Floors * FloorHeight;
				const FVector Base(H.At.X, H.At.Y, SH);
				const std::vector<TTHouse::Box> Shell = ShellOf(H);
				const FLinearColor Tint = Hull(H, TT::ToColor(TTMap::WallFor(H.Pick)) * Rng.FRandRange(0.88f, 1.1f));
				AddBuilding(Base, FVector(H.SizeX, H.SizeY, Hgt), Style, Tint, LitShare(), true, &Shell, &H);
				AddRoof(H, Tint);
				ThrowRoofDice(Style, Rng);
				AddRoom(H);
				AddShops(Base, H);
				AddTrims(H, Tint);
				continue;
			}

			// 2 x 2 building lots. Downtown (near the centre) is taller.
			const double DistFromCentre = FVector2D(C.X, C.Y).Size();
			const double Downtown = FMath::Max(0.0, 1.0 - DistFromCentre / 13000.0);
			const double Lot = Inner * 0.5;
			for (int32 LI = 0; LI < 2; ++LI)
			{
				for (int32 LJ = 0; LJ < 2; ++LJ)
				{
					const double MarginX = Rand(50, 170);
					const double MarginY = Rand(50, 170);
					const double FX = Lot - 2 * MarginX;
					const double FY = Lot - 2 * MarginY;
					const FVector Base(IX0 + Lot * (LI + 0.5), IY0 + Lot * (LJ + 0.5), SH);
					const uint32 Pick = TTLogic::Hash(BI * 2 + LI, BJ * 2 + LJ, Seed);
					const int32 Floors = Letter == '#' ? FMath::Clamp(FMath::RoundToInt(Rand(3, 14) * (1.0 + 2.2 * Downtown)), 2, 42) : TTMap::FloorsFor(Letter, Pick, Rng.FRand());
					// Glass and concrete for towers, brick and plaster for low houses.
					const int32 Style = bOther ? TTMap::StyleFor(Floors, Pick) : Floors > 16 ? (Pick % 3 == 0 ? Concrete : Slate) : (Floors > 9 ? static_cast<int32>(Pick % 4) : (Pick % 3 == 0 ? Sand : (Pick % 3 == 1 ? Brick : Concrete)));
					const FLinearColor Wall = (bOther ? TT::ToColor(TTMap::WallFor(Pick)) : Tints[Style][(Pick / 7) % 3]) * Rng.FRandRange(0.88f, 1.1f);
					const double Hgt = Floors * FloorHeight;
					TTHouse::House H;
					H.At = TTLogic::Vec2(Base.X, Base.Y);
					H.SizeX = FX;
					H.SizeY = FY;
					H.SignX = LI ? 1 : -1;
					H.SignY = LJ ? 1 : -1;
					H.Pick = Pick;
					H.Floors = Floors;
					H.Style = Style;
					H.bBase = bBase;
					const FLinearColor Tint = Hull(H, Wall);
					const std::vector<TTHouse::Box> Shell = ShellOf(H);
					if (const int32 Low = TTHouse::LowFloors(Floors); Low < Floors)
					{
						// Towers step back once.
						const double LowH = Low * FloorHeight;
						const TTHouse::House Tip = TTHouse::PartOf(H, Low);
						const std::vector<TTHouse::Box> TipShell = TTHouse::Shell(H, OuterWall, true);
						AddBuilding(Base, FVector(FX, FY, LowH), Style, Tint, LitShare(), true, &Shell, &H);
						ThrowRoofDice(Slate, Rng);
						AddBuilding(Base + FVector(0, 0, LowH), FVector(Tip.SizeX, Tip.SizeY, Hgt - LowH), Style, Tint, LitShare(), true, &TipShell, &H);
						ThrowRoofDice(Style, Rng);
					}
					else
					{
						AddBuilding(Base, FVector(FX, FY, Hgt), Style, Tint, LitShare(), true, &Shell, &H);
						ThrowRoofDice(Style, Rng);
					}
					AddRoom(H);
					AddRoof(H, Tint);
					AddShops(Base, H);
					AddTrims(H, Tint);
				}
			}
		}
	}

	// Road markings and crosswalks.
	const double SegLen = TTLogic::Pitch - RW - 400;
	for (int32 Line = 0; Line < TTLogic::GridLines; ++Line)
	{
		for (int32 K = 0; K + 1 < TTLogic::GridLines; ++K)
		{
			// Segment along X at Y = line, and along Y at X = line.
			const TTLogic::Vec2 AX = TTLogic::NodePos(TTLogic::Node(K, Line));
			const TTLogic::Vec2 BX = TTLogic::NodePos(TTLogic::Node(K + 1, Line));
			const FVector MidX((AX.X + BX.X) * 0.5, AX.Y, 1);
			if (TTMap::WayAt(K, Line, true) == TTMap::Way::Street)
			{
				AddBox(L.Yellow, MidX, FVector(SegLen, 20, 2));
				AddBox(L.White, MidX + FVector(0, RW * 0.5 - 60, 0), FVector(SegLen, 14, 2));
				AddBox(L.White, MidX - FVector(0, RW * 0.5 - 60, 0), FVector(SegLen, 14, 2));
			}

			const TTLogic::Vec2 AY = TTLogic::NodePos(TTLogic::Node(Line, K));
			const TTLogic::Vec2 BY = TTLogic::NodePos(TTLogic::Node(Line, K + 1));
			const FVector MidY(AY.X, (AY.Y + BY.Y) * 0.5, 1);
			if (TTMap::WayAt(Line, K, false) == TTMap::Way::Street)
			{
				AddBox(L.Yellow, MidY, FVector(20, SegLen, 2));
				AddBox(L.White, MidY + FVector(RW * 0.5 - 60, 0, 0), FVector(14, SegLen, 2));
				AddBox(L.White, MidY - FVector(RW * 0.5 - 60, 0, 0), FVector(14, SegLen, 2));
			}
		}
	}
	for (int32 I = 0; I < TTLogic::GridLines; ++I)
	{
		for (int32 J = 0; J < TTLogic::GridLines; ++J)
		{
			const TTLogic::Node N(I, J);
			const FVector P = TT::ToVector(TTLogic::NodePos(N), 1);
			for (int32 D = 0; D < 4; ++D)
			{
				if (!TTLogic::HasStreet(N, D))
				{
					continue;
				}
				const FVector Dir = TT::ToVector(TTLogic::DirVec(D));
				const FVector Right = TT::ToVector(TTLogic::RightOf(TTLogic::DirVec(D)));
				const FVector Centre = P + Dir * (RW * 0.5 + 220);
				const bool bAlongX = (D % 2) == 0;
				if (TTLogic::HasSignal(N))
				{
					// On the corner to the right of the drivers who come from this arm; its arm reaches over their lane.
					const FVector Corner = P + Dir * (RW * 0.5 + 70) - Right * (RW * 0.5 + 70) + FVector(0, 0, SH - 1);
					const int32 Index = L.Signal->AddInstance(FTransform(FRotator(0.f, static_cast<float>(Dir.Rotation().Yaw), 0.f), Corner), true);
					const float Data[2] = {static_cast<float>(TTLogic::SignalOffset(N)), static_cast<float>(D % 2)};
					L.Signal->SetCustomData(Index, MakeArrayView(Data), false);
					AddBox(L.Blocker, Corner + FVector(0, 0, 150), FVector(22, 22, 300));
				}
				for (int32 S = 0; S < 7; ++S)
				{
					const double Across = -RW * 0.5 + 160 + S * ((RW - 320) / 6.0);
					AddBox(L.White, Centre + Right * Across, bAlongX ? FVector(320, 80, 2) : FVector(80, 320, 2));
				}
			}
		}
	}

	if (bOther)
	{
		BuildWays(Rng);
		for (const TTMap::Part& P : TTMap::Parts())
		{
			AddPart(P);
		}
	}

	TArray<UInstancedStaticMeshComponent*> All;
	GetComponents(All);
	int32 Instances = 0;
	for (UInstancedStaticMeshComponent* Layer : All)
	{
		Instances += Layer->GetInstanceCount();
		Layer->MarkRenderStateDirty();
	}
	UE_LOG(LogTimeTorch, Log, TEXT("City built: %s, %d layers, %d instances, %d houses"), UTF8_TO_TCHAR(TTMap::Now().Name), All.Num(), Instances, static_cast<int32>(Homes.size()));
}

FVector ATTCityGenerator::GetHospitalLocation() const
{
	int32 BI = 0, BJ = 0;
	TTMap::Find('H', BI, BJ);
	const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(BI, BJ);
	return TT::ToVector(Loop[2], TTLogic::SidewalkHeight + 100.0);
}

FVector ATTCityGenerator::GetStationLocation() const
{
	int32 BI = 0, BJ = 0;
	TTMap::Find('C', BI, BJ);
	const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(BI, BJ);
	return TT::ToVector(Loop[0], TTLogic::SidewalkHeight + 100.0);
}

FTransform ATTCityGenerator::GetPlayerStart() const
{
	// Sidewalk corner of block (3,3) next to the central intersection.
	const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(3, 3);
	return FTransform(FRotator(0, 0, 0), TT::ToVector(Loop[2], TTLogic::SidewalkHeight + 100.0));
}
