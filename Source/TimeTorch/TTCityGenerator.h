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

	/** All houses with a ground floor that can be entered. */
	const std::vector<TTHouse::House>& GetHouses() const { return Homes; }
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

private:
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
		UInstancedStaticMeshComponent* Rooms = nullptr;
		UInstancedStaticMeshComponent* Stops = nullptr;
		UInstancedStaticMeshComponent* CarStops = nullptr;
		UInstancedStaticMeshComponent* DoorFrames = nullptr;
		UInstancedStaticMeshComponent* RoomLamps = nullptr;
		UInstancedStaticMeshComponent* Furniture[TTHouse::Things] = {};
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

	/** Building whose windows are drawn by M_Facade from per-instance data. Base is the centre of its footprint. Hollow: only the walls of its ground floor, with holes for the doors. */
	void AddBuilding(const FVector& Base, const FVector& Size, int32 Style, const FLinearColor& Color, float LitShare, bool bCollision, const TTHouse::House* Hollow = nullptr);
	/** The ground floor of a house: inner walls, floor, ceiling, furniture, door frames. */
	void AddRoom(const FVector& Base, const TTHouse::House& H);
	void AddRoof(const FVector& Top, double SizeX, double SizeY, int32 Style, FRandomStream& Rng);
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

	UPROPERTY()
	TObjectPtr<UMaterialInterface> SignMaterial;
};
