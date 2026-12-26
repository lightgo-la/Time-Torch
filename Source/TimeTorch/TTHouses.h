#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTHouseLogic.h"
#include <memory>
#include "TTHouses.generated.h"

class ATTCityGenerator;
class ATTPickup;
class UInstancedStaticMeshComponent;

/**
 * The houses while somebody plays: doors that open for everybody on foot, things to find on the ground floors and the way
 * through the doors. The city generator builds them, the rules are in TTHouseLogic.h.
 */
UCLASS()
class TIMETORCH_API ATTHouses : public AActor
{
	GENERATED_BODY()

public:
	ATTHouses();

	static ATTHouses* Get(const UObject* WorldContext);

	/** Takes over the houses of the city and hangs their doors. */
	void Begin(ATTCityGenerator* InCity);
	virtual void Tick(float DeltaSeconds) override;

	/** The house somebody is in, or closer to than More; INDEX_NONE = in none. */
	int32 At(const FVector& Where, double More = 0.0) const;
	/** The next point on the way from one place to another: through doors, round furniture and round the houses. */
	FVector Way(const FVector& From, const FVector& To);
	/** How much of the way to the eye behind somebody is on their side of the walls (TTHouse::EyeShare). */
	double EyeShare(const FVector& Where, const FVector& Eye) const;
	/** All houses are full again. */
	void Clear();

	int32 Num() const { return static_cast<int32>(States.size()); }
	TTHouse::Room& RoomOf(int32 House);
	/** 0 = shut, 1 = open. */
	float GetDoor(int32 House, int32 Door) const { return States[House].Slide[Door]; }
	/** What lies on the places of a house now; null = nothing. */
	ATTPickup* GetThing(int32 House, int32 Spot) const { return States[House].Things[Spot].Get(); }

private:
	struct FState
	{
		TTHouse::House H;
		std::vector<TTHouse::Door> Doors;
		std::unique_ptr<TTHouse::Room> Room; // made when somebody comes near
		float Slide[2] = {0.f, 0.f};
		bool bWanted[2] = {false, false};
		int32 Leaf = 0;                      // its first door leaf
		int32 Round = 0;
		bool bFilled = false;
		bool bTaken[TTHouse::Spots] = {};
		bool bPut[TTHouse::Spots] = {};
		TWeakObjectPtr<ATTPickup> Things[TTHouse::Spots];
		double Left = -1.0e9;
	};

	void SlideDoors(float DeltaSeconds);
	void HangDoor(const FState& S, int32 Door);
	void Fill(FState& S);
	/** Takes its things away; what was collected stays away until the house is filled again. */
	void Empty(FState& S);
	void NoteTaken(FState& S) const;
	/** Tells once that the houses can be entered. */
	void Tell(const FVector& Here);

	UPROPERTY(Transient)
	TObjectPtr<ATTCityGenerator> City;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Leaves;

	std::vector<FState> States;
	std::vector<std::vector<int32>> ByBlock;
	/** The ways between the houses of each block. */
	std::vector<TTHouse::Yard> Yards;
	float LookTimer = 0.f, FillTimer = 0.f;
	bool bTold = false;
	/** What the things depend on: when it changes, the houses are filled anew. */
	int32 Rules = -1;
};
