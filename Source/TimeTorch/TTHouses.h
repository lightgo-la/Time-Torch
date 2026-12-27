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
 * The houses while somebody plays: doors that open for everybody on foot, things to find on both floors and the way
 * through the doors and up the stairs. The city generator builds them, the rules are in TTHouseLogic.h.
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
	/** The next point on the way from one place to another: through doors, up and down stairs, round furniture and round the houses. */
	FVector Way(const FVector& From, const FVector& To);
	/** How much of the way to the eye behind somebody is on their side of the walls (TTHouse::EyeShare). */
	double EyeShare(const FVector& Where, const FVector& Eye) const;
	/** All houses are full again. */
	void Clear();

	int32 Num() const { return static_cast<int32>(States.size()); }
	const TTHouse::House& GetHouse(int32 House) const { return States[House].H; }
	TTHouse::Home& HomeOf(int32 House);
	/** Height above the ground floor of the feet of somebody whose middle is at Z. */
	static double AboveGround(double Z);
	/** 0 = shut, 1 = open. */
	float GetDoor(int32 House, int32 Door) const { return States[House].Slide[Door]; }
	/** What lies on the places of a house now; null = nothing. */
	ATTPickup* GetThing(int32 House, int32 Spot) const { return States[House].Things[Spot].Get(); }

private:
	struct FState
	{
		TTHouse::House H;
		std::vector<TTHouse::Door> Doors;
		std::unique_ptr<TTHouse::Home> Home; // made when somebody comes near
		float Slide[2] = {0.f, 0.f};
		bool bWanted[2] = {false, false};
		int32 Leaf = 0;                      // its first door leaf
		int32 Round = 0;
		bool bFilled = false;
		bool bTaken[TTHouse::AllSpots] = {};
		bool bPut[TTHouse::AllSpots] = {};
		TWeakObjectPtr<ATTPickup> Things[TTHouse::AllSpots];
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
