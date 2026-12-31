#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTBreachLogic.h"
#include "TTCoreLogic.h"
#include "TTHouseLogic.h"
#include "TTTrimLogic.h"
#include "TTMazeLogic.h"
#include "TTStreetLogic.h"
#include "TTCityGenerator.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

namespace TTCity
{
	constexpr double CityEdge = TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5;
	constexpr double WorldEdge = CityEdge + 4000.0;
	constexpr double NorthEdge = TTMaze::NorthWorldEdge;
	constexpr double ShoreX = -WorldEdge + 300.0;
	/** So wide is the beach where the sea is on all sides. */
	constexpr double Coast = 4600.0;
}

/**
 * Builds the whole city at runtime: an 8 x 8 grid of blocks (~490 m x 490 m) with roads, street
 * furniture, buildings and parks between a beach in the south and a skyline in the haze.
 * Layout constants and road-graph maths live in TTCoreLogic.h, the plans of the maps in TTMapLogic.h;
 * what only the ten other maps have is in TTCityMaps.cpp.
 */
UCLASS()
class TIMETORCH_API ATTCityGenerator : public AActor
{
	GENERATED_BODY()

public:
	ATTCityGenerator();

	/** Creates all geometry. Safe to call once, before or after BeginPlay. */
	void Build(int32 Seed = 1337);

	/** While the player looks through a telescope, small things are drawn further away than usual: they are as large as those nearby. */
	void SeeFar(bool bNow);

	/** Sidewalk spot in front of the hospital (respawn after going down). */
	FVector GetHospitalLocation() const;
	/** Sidewalk spot in front of the police station (respawn after arrest). */
	FVector GetStationLocation() const;
	/** Where the player starts. */
	FTransform GetPlayerStart() const;

	/** All houses that can be entered. */
	const std::vector<TTHouse::House>& GetHouses() const { return Homes; }
	/** The three trees that grow in the parks of the map in use. */
	static const TCHAR* TreeName(int32 Which);
	/** Where the light of the street lamps comes from. */
	void GetLamps(TArray<FVector>& Out) const;
	/**
	 * The first two floors of every house are always there. Those above are built for so many houses at a time (ATTHouses decides for which):
	 * two thousand furnished floors would be too much, and from outside nobody sees them.
	 */
	static constexpr int32 OpenHouses = 2;
	static constexpr int32 AlwaysBuilt = 2;
	void BuildFloor(int32 Slot, int32 House, int32 Level);
	/** Those who stand here in the rooms, so that they do not float over the floor. */
	void ShadePeople(const TArray<FVector>& Feet);
	void ClearFloors(int32 Slot);
	/** Height of the floors in the houses. */
	static constexpr double RoomFloor = TTLogic::SidewalkHeight + 6.0;
	/** The light in the houses: less of it at night. */
	void SetRoomLight(float Share);
	/** Is this a wall of a house that may have a window? */
	bool IsFront(const UPrimitiveComponent* Part) const;
	/** The holes in one side of a house: along it from its middle, up from the pavement. bTop: in the narrower part of a tower. */
	struct FHoled
	{
		int32 House = INDEX_NONE, Side = 0, Sign = 1;
		bool bTop = false;
		std::vector<TTBreach::Rect> Holes;
	};
	/** Shows what is left of these fronts, the walls of the rooms behind them, their glass and their signs. All others are whole. */
	void ShowHoles(const TArray<FHoled>& Holed);
	/** Where shots went through the glass: the nearest ones are drawn as broken windows. */
	static constexpr int32 MostBroken = 16;
	void ShowBroken(const TArray<FVector>& Where);

	/** In the grass of a park, not on the pavement around it. */
	static bool IsOnGrass(const TTLogic::Vec2& Where);

private:
	/** The usual drawing distances while the player looks through a telescope. */
	TArray<TPair<TWeakObjectPtr<UInstancedStaticMeshComponent>, FIntPoint>> UsualReach;

	/** What floors are made of. */
	struct FRoomLayers
	{
		UInstancedStaticMeshComponent* Rooms = nullptr;
		UInstancedStaticMeshComponent* Walls = nullptr; // with windows
		UInstancedStaticMeshComponent* Glass = nullptr;
		UInstancedStaticMeshComponent* Stops = nullptr;
		UInstancedStaticMeshComponent* Lamps = nullptr;
		UInstancedStaticMeshComponent* Shades = nullptr; // the soft shadows below the furniture
		UInstancedStaticMeshComponent* Decor[TTTrim::Decors] = {};
		UInstancedStaticMeshComponent* Furniture[static_cast<int32>(TTHouse::Thing::Stairs) + 1] = {};
	};
	static constexpr int32 RoomThings = static_cast<int32>(TTHouse::Thing::Stairs) + 1; // the others only stand on roofs

	/** One instanced component per mesh / material pair. They are kept alive as components of this actor. */
	struct FLayers
	{
		UInstancedStaticMeshComponent* Road = nullptr;
		UInstancedStaticMeshComponent* Grass = nullptr;
		UInstancedStaticMeshComponent* Sand = nullptr;
		UInstancedStaticMeshComponent* Water = nullptr;
		UInstancedStaticMeshComponent* Pavement = nullptr;
		UInstancedStaticMeshComponent* Path = nullptr;
		UInstancedStaticMeshComponent* Kerb = nullptr;
		UInstancedStaticMeshComponent* Yellow = nullptr;
		UInstancedStaticMeshComponent* White = nullptr;
		UInstancedStaticMeshComponent* Facade = nullptr;
		UInstancedStaticMeshComponent* Skyline = nullptr;
		UInstancedStaticMeshComponent* Parapet = nullptr;
		UInstancedStaticMeshComponent* Blocker = nullptr;
		FRoomLayers Low;               // the first two floors of all houses
		FRoomLayers High[OpenHouses]; // the others of the houses that are open now
		UInstancedStaticMeshComponent* Rest[3] = {}; // what is left of broken walls: the front, the wall of the room, the glass
		UInstancedStaticMeshComponent* CarStops = nullptr;
		UInstancedStaticMeshComponent* DoorFrames = nullptr;
		UInstancedStaticMeshComponent* Cross = nullptr;
		UInstancedStaticMeshComponent* Blue = nullptr;
		UInstancedStaticMeshComponent* Trees[3] = {};
		UInstancedStaticMeshComponent* Tuft = nullptr;
		UInstancedStaticMeshComponent* Hedge = nullptr;
		UInstancedStaticMeshComponent* Lamp = nullptr;
		UInstancedStaticMeshComponent* Bench = nullptr;
		UInstancedStaticMeshComponent* Bin = nullptr;
		UInstancedStaticMeshComponent* Hydrant = nullptr;
		UInstancedStaticMeshComponent* Planter = nullptr;
		UInstancedStaticMeshComponent* BusStop = nullptr;
		UInstancedStaticMeshComponent* Trim = nullptr;     // cubes in a colour of their own: walls round the roofs, the houses over the stairs
		UInstancedStaticMeshComponent* TrimSoft = nullptr; // the same, but nobody runs into them
		UInstancedStaticMeshComponent* RoofThings[TTHouse::Things] = {};
		/** The soft shadows below people indoors. */
		UInstancedStaticMeshComponent* Steps = nullptr;
		/** What hangs on the fronts, in the order of TTTrim::Deco. */
		UInstancedStaticMeshComponent* Trims[TTTrim::Decos] = {};
		UInstancedStaticMeshComponent* HutFrame = nullptr;
		UInstancedStaticMeshComponent* RoofPad = nullptr;
		UInstancedStaticMeshComponent* Billboard = nullptr;
		UInstancedStaticMeshComponent* Boards = nullptr;
		UInstancedStaticMeshComponent* Shops = nullptr;
		UInstancedStaticMeshComponent* Posters = nullptr;
		UInstancedStaticMeshComponent* Signal = nullptr;
		UInstancedStaticMeshComponent* Houses[3] = {};
		UInstancedStaticMeshComponent* FarTrees[3] = {};
		UInstancedStaticMeshComponent* OuterRoad = nullptr;
		UInstancedStaticMeshComponent* Field = nullptr;
		// Of the other maps; empty or the same as above in the first city.
		UInstancedStaticMeshComponent* Greens[3] = {}; // trees of parks, woods and lawns
		UInstancedStaticMeshComponent* Paved = nullptr; // ways without cars
		UInstancedStaticMeshComponent* Square = nullptr;
		UInstancedStaticMeshComponent* Yard = nullptr;
		UInstancedStaticMeshComponent* Pond = nullptr; // canals as well
		UInstancedStaticMeshComponent* Ice = nullptr;
		UInstancedStaticMeshComponent* Lava = nullptr;
		UInstancedStaticMeshComponent* Bollard = nullptr;
		UInstancedStaticMeshComponent* QuayRail = nullptr;
		UInstancedStaticMeshComponent* Hull = nullptr; // what containers are made of for everybody who runs into them
		UInstancedStaticMeshComponent* Parts[TTMap::Shapes][2] = {}; // by shape, soft and hard
		UInstancedStaticMeshComponent* Far[6] = {};
	};

	void CreateLayers();
	void BuildGround(FRandomStream& Rng);
	void BuildSkyline(FRandomStream& Rng);
	/** Streets, houses, fields and woods outside the hedge: only to look at. */
	void BuildSuburbs(FRandomStream& Rng);
	/** Beside: what runs along this side. Trees and bus stops need a street. */
	void BuildStreetSide(const FVector& Corner, const FVector& Along, const FVector& Out, double Length, bool bPark, TTMap::Way Beside, uint32 Stop, FRandomStream& Rng);
	void BuildPark(const FVector& Centre, double Inner, double Z, FRandomStream& Rng);
	/** Layers and colours of another map. */
	void DressMap();
	/** Beach, sea or land around another map. */
	void BuildCoast();
	/** Mountains, islands, woods and towers around another map: only to look at. */
	void BuildHorizon(FRandomStream& Rng);
	/** A park with a pond ('L'), a wood ('W'), a square ('S') or a yard ('Y'); C is the middle of the block at the height of the pavement. */
	void BuildGreen(char Letter, const FVector& C, double Inner, FRandomStream& Rng);
	/** The ground of a block with a pond, which is as low as the street. */
	void BuildPondBlock(const FVector& C, double Block);
	/** Streets that are closed for cars: paving, lawn and canals with their bridges. */
	void BuildWays(FRandomStream& Rng);
	void AddPart(const TTMap::Part& P);
	void ScatterGrass(const FVector2D& Min, const FVector2D& Max, float Z, int32 Count, FRandomStream& Rng);

	/** Building whose windows are drawn by M_Facade from per-instance data. Base is the centre of its footprint. Shell: the walls and roofs of a house that is hollow, heights above the pavement; it looks as if it were one box. */
	void AddBuilding(const FVector& Base, const FVector& Size, int32 Style, const FLinearColor& Color, float LitShare, bool bCollision, const std::vector<TTHouse::Box>* Shell = nullptr, const TTHouse::House* Of = nullptr);
	void MakeRoomLayers(FRoomLayers& To, const TCHAR* Name, bool bHigh);
	/** Takes a house into the list and builds its first floors and the frames of its doors. */
	void AddRoom(const TTHouse::House& H);
	/** One floor of a house: inner walls, floor, ceiling, furniture, lamps and the stairs that lead on from it. */
	void AddFloor(const FRoomLayers& To, int32 House, int32 Level);
	/** The glass of the windows on the floors From to To - 1. */
	void AddGlass(UInstancedStaticMeshComponent* Layer, int32 House, int32 From, int32 To);
	/** Remembers which box belongs to which side of a house. */
	void NoteFront(UInstancedStaticMeshComponent* Layer, int32 Index, int32 House, const FVector& Around, bool bTop);
	/** Tells the materials up to which floor the rooms of an open house are there. */
	void NoteOpen(int32 Slot, const TTHouse::House* H, int32 Floors);
	/** The roof of a house in the colour of its front: the low wall round it, the house over the stairs and what stands there (TTHouse::Furniture). */
	void AddRoof(const TTHouse::House& H, const FLinearColor& Color);
	/** A cube of M_Detail. */
	void AddTrim(const TTHouse::Box& B, double Z, const FLinearColor& Color, double Grow = 0.0, bool bSolid = true, bool bDeck = false);
	/** Roofs once were furnished by chance. The dice are still thrown, so that all that is built after them stays where it was. */
	static void ThrowRoofDice(int32 Style, FRandomStream& Rng);
	/** bGreen: not in a street. */
	void AddTree(const FVector& Where, float Scale, FRandomStream& Rng, bool bGreen = false);
	void AddSign(const FVector& Where, float Yaw, const TCHAR* Text, float Size, const FColor& Color, float VisibleTo = 0.f);
	/** A drawing on a flat board that looks to Yaw. Glow: how much light of its own it has. */
	int32 AddPanel(UInstancedStaticMeshComponent* Layer, const FVector& Where, float Yaw, double Width, double Height, const TTStreet::Cell& Cell, float Glow) const;
	/** Signs and posters at the shop windows of the two sides to the street, and on some low houses a billboard. */
	void AddShops(const FVector& Base, const TTHouse::House& H);
	/** A soft shadow on the floor: no lamp in the rooms throws one. */
	void AddShade(UInstancedStaticMeshComponent* Layer, const FVector& Foot, double HalfX, double HalfY, double Round, double Dark);
	UInstancedStaticMeshComponent* MakeShades(const TCHAR* Name);
	/** Sills, awnings, drain pipes and so on, on all sides of the house that AddRoom has just taken into the list. */
	void AddTrims(const TTHouse::House& H, const FLinearColor& Color);
	static void Place(UInstancedStaticMeshComponent* Layer, const FVector& Where, float Yaw, float Scale);
	/** Adds an axis-aligned box given its centre and full size in cm (unit cube mesh is 100 cm). */
	static void AddBox(UInstancedStaticMeshComponent* Layer, const FVector& Center, const FVector& Size, float Yaw = 0.f);

	/** Centre (X, Y) and half width (Z) of the towers on the skyline. */
	TArray<FVector> Towers;
	FLayers L;
	std::vector<TTHouse::House> Homes;
	/** An instance that is a part of one side of a house, or hangs on it. */
	struct FPart
	{
		UInstancedStaticMeshComponent* Layer = nullptr;
		int32 Index = 0;
		FTransform At;
		TTBreach::Rect Space; // as in FHoled
		bool bHangs = false;
	};
	/** By house, side, sign and part of the tower. */
	std::vector<std::vector<FPart>> Fronts;
	static size_t FrontOf(int32 House, int32 Side, int32 Sign, bool bTop) { return static_cast<size_t>(House * 8 + Side * 4 + (Sign > 0 ? 2 : 0) + (bTop ? 1 : 0)); }
	/** The parts that are not shown because a hole is in them. */
	std::vector<FPart> Hidden;
	/** Buildings so far: the number decides which of its windows are lit. */
	int32 Facades = 0;
	/** So much of the grass of the first city grows on this map. */
	float Growth = 1.f;
	/** Signs and shop windows shine more where it is night. */
	float SignLight = 1.f;
	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RoomMaterial;

	/** The same with holes where the windows are. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WindowMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GlassMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SignMaterial;
};
