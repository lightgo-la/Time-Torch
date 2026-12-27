#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTCoreLogic.h"
#include "TTHouseLogic.h"
#include "TTStreetLogic.h"
#include "TTCityGenerator.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Builds the whole city at runtime: an 8 x 8 grid of blocks (~490 m x 490 m) with roads, street
 * furniture, buildings and parks between a beach in the south and a skyline in the haze.
 * Layout constants and road-graph maths live in TTCoreLogic.h.
 */
UCLASS()
class TIMETORCH_API ATTCityGenerator : public AActor
{
	GENERATED_BODY()

public:
	ATTCityGenerator();

	/** Creates all geometry. Safe to call once, before or after BeginPlay. */
	void Build(int32 Seed = 1337);

	/** Sidewalk spot in front of the hospital (respawn after going down). */
	FVector GetHospitalLocation() const;
	/** Sidewalk spot in front of the police station (respawn after arrest). */
	FVector GetStationLocation() const;
	/** Where the player starts. */
	FTransform GetPlayerStart() const;

	/** All houses that can be entered. */
	const std::vector<TTHouse::House>& GetHouses() const { return Homes; }
	/**
	 * The first two floors of every house are always there. Those above are built for so many houses at a time (ATTHouses decides for which):
	 * two thousand furnished floors would be too much, and from outside nobody sees them.
	 */
	static constexpr int32 OpenHouses = 2;
	static constexpr int32 AlwaysBuilt = 2;
	void BuildFloor(int32 Slot, int32 House, int32 Level);
	void ClearFloors(int32 Slot);
	/** Height of the floors in the houses. */
	static constexpr double RoomFloor = TTLogic::SidewalkHeight + 6.0;
	/** The light in the houses: less of it at night. */
	void SetRoomLight(float Share);

	static constexpr int32 HospitalBlockI = 1;
	static constexpr int32 HospitalBlockJ = 1;
	static constexpr int32 StationBlockI = 6;
	static constexpr int32 StationBlockJ = 6;

	/** Blocks that are parks instead of buildings. */
	static bool IsParkBlock(int32 BI, int32 BJ);
	/** In the grass of a park, not on the pavement around it. */
	static bool IsOnGrass(const TTLogic::Vec2& Where);

private:
	/** What floors are made of. */
	struct FRoomLayers
	{
		UInstancedStaticMeshComponent* Rooms = nullptr;
		UInstancedStaticMeshComponent* Walls = nullptr; // with windows: from the second floor on
		UInstancedStaticMeshComponent* Stops = nullptr;
		UInstancedStaticMeshComponent* Lamps = nullptr;
		UInstancedStaticMeshComponent* Furniture[TTHouse::Things] = {};
	};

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
		UInstancedStaticMeshComponent* RoofUnit = nullptr;
		UInstancedStaticMeshComponent* Billboard = nullptr;
		UInstancedStaticMeshComponent* Boards = nullptr;
		UInstancedStaticMeshComponent* Shops = nullptr;
		UInstancedStaticMeshComponent* Posters = nullptr;
		UInstancedStaticMeshComponent* WaterTank = nullptr;
		UInstancedStaticMeshComponent* Signal = nullptr;
		UInstancedStaticMeshComponent* Houses[3] = {};
		UInstancedStaticMeshComponent* FarTrees[3] = {};
		UInstancedStaticMeshComponent* OuterRoad = nullptr;
		UInstancedStaticMeshComponent* Field = nullptr;
	};

	void CreateLayers();
	void BuildGround(FRandomStream& Rng);
	void BuildSkyline(FRandomStream& Rng);
	/** Streets, houses, fields and woods outside the hedge: only to look at. */
	void BuildSuburbs(FRandomStream& Rng);
	void BuildStreetSide(const FVector& Corner, const FVector& Along, const FVector& Out, double Length, bool bPark, uint32 Stop, FRandomStream& Rng);
	void BuildPark(const FVector& Centre, double Inner, double Z, FRandomStream& Rng);
	void ScatterGrass(const FVector2D& Min, const FVector2D& Max, float Z, int32 Count, FRandomStream& Rng);

	/** Building whose windows are drawn by M_Facade from per-instance data. Base is the centre of its footprint. Shell: the walls and roofs of a house that is hollow, heights above the pavement; it looks as if it were one box. */
	void AddBuilding(const FVector& Base, const FVector& Size, int32 Style, const FLinearColor& Color, float LitShare, bool bCollision, const std::vector<TTHouse::Box>* Shell = nullptr);
	void MakeRoomLayers(FRoomLayers& To, const TCHAR* Name, bool bHigh);
	/** Takes a house into the list and builds its first floors and the frames of its doors. */
	void AddRoom(const TTHouse::House& H);
	/** One floor of a house: inner walls, floor, ceiling, furniture, lamps and the stairs that lead on from it. */
	void AddFloor(const FRoomLayers& To, int32 House, int32 Level);
	/** bUnits: with machinery; not where a tower goes on. */
	void AddRoof(const FVector& Top, double SizeX, double SizeY, int32 Style, FRandomStream& Rng, bool bUnits = true);
	void AddTree(const FVector& Where, float Scale, FRandomStream& Rng);
	void AddSign(const FVector& Where, float Yaw, const TCHAR* Text, float Size, const FColor& Color, float VisibleTo = 0.f);
	/** A drawing on a flat board that looks to Yaw. Glow: how much light of its own it has. */
	static void AddPanel(UInstancedStaticMeshComponent* Layer, const FVector& Where, float Yaw, double Width, double Height, const TTStreet::Cell& Cell, float Glow);
	/** Signs and posters at the shop windows of the two sides to the street, and on some low houses a billboard. */
	void AddShops(const FVector& Base, const TTHouse::House& H);
	static void Place(UInstancedStaticMeshComponent* Layer, const FVector& Where, float Yaw, float Scale);
	/** Adds an axis-aligned box given its centre and full size in cm (unit cube mesh is 100 cm). */
	static void AddBox(UInstancedStaticMeshComponent* Layer, const FVector& Center, const FVector& Size, float Yaw = 0.f);

	/** Centre (X, Y) and half width (Z) of the towers on the skyline. */
	TArray<FVector> Towers;
	FLayers L;
	std::vector<TTHouse::House> Homes;
	/** Buildings so far: the number decides which of its windows are lit. */
	int32 Facades = 0;
	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RoomMaterial;

	/** The same with holes where the windows are. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WindowMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SignMaterial;
};
