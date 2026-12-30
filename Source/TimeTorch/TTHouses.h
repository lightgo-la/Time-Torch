#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTGlass.h"
#include "TTHouseLogic.h"
#include <memory>
#include "TTHouses.generated.h"

class ATTCityGenerator;
class ATTPickup;
class UInstancedStaticMeshComponent;

/**
 * The houses while somebody plays: doors that open for everybody on foot, things to find on every floor and the way
 * through the doors and up the stairs. The city generator builds them, the rules are in TTHouseLogic.h. The floors from the
 * third on are built when the player comes into a house, and stay until another house needs their place.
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
	/** The window that somebody jumps through who goes in this direction; only on floors that are there. */
	/** Is that something that stands in a room, and not a wall? */
	bool IsWood(const FVector& Where);
	bool LeapAt(const FVector& Where, const FVector& Dir, TTHouse::Leap& Out, int32& House);
	/** Where the eye of somebody is who leans out of a window upstairs or over the edge of a roof. */
	bool LeanAt(const FVector& Where, const FVector& Dir, FVector& Eye);
	/** The place in front of the nearest door of a house. */
	FVector DoorOf(int32 House, const FVector& From) const;
	/** The last floor that is there now, counted from the ground; the roof is the one after the last. */
	int32 GetHighest(int32 House) const;
	/** The window at which a ray has met a wall, if it comes out on the other side of the same one. Beyond: where it does. */
	bool Through(const FHitResult& Hit, const FVector& Dir, FVector& Beyond, TTGlass::FPane& Pane) const;
	/** Glass breaks when the first shot goes through; it is whole again when the player has been away. */
	void Shatter(const TArray<TTGlass::FPane>& Panes);
	/** The same for a shot that is known only by its two ends. */
	void GlassOn(const FVector& From, const FVector& To);
	/** All windows closer than this to a blast. */
	void ShatterAround(const FVector& Where, double Reach);
	int32 GetBroken() const { return Broken.Num(); }
	/** Somebody looks through a hole into a floor high up: it will be built. True when it is there already. */
	bool Peek(int32 House, int32 Level);
	/** The glass in a part of a front falls out: along it from its middle, up from the pavement. */
	void BreakPanes(int32 House, int32 Level, int32 Side, int32 Sign, double A0, double A1, double Z0, double Z1);
	/** These windows have glass again: those of one side for which it is true. */
	void NewPanes(int32 House, int32 Side, int32 Sign, TFunctionRef<bool(int32)> OnFloor);
	/** All houses are full again. */
	void Clear();

	int32 Num() const { return static_cast<int32>(States.size()); }
	const TTHouse::House& GetHouse(int32 House) const { return States[House].H; }
	TTHouse::Home& HomeOf(int32 House);
	/** Height above the ground floor of the feet of somebody whose middle is at Z. */
	static double AboveGround(double Z);
	/** The floor of a house that somebody is on, 0 = the ground floor, as many as there are floors = the roof. */
	int32 LevelAt(int32 House, const FVector& Where) const;
	/** So many floors of a house are there now. */
	int32 GetFloorsBuilt(int32 House) const;
	/** All floors of a house at once. */
	void Open(int32 House);
	/** 0 = shut, 1 = open. */
	float GetDoor(int32 House, int32 Door) const { return States[House].Slide[Door]; }
	/** What lies on the places of a house now; null = nothing. */
	ATTPickup* GetThing(int32 House, int32 Spot) const { return Spot < static_cast<int32>(States[House].Things.size()) ? States[House].Things[Spot].Get() : nullptr; }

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
		// By place, from the ground up.
		std::vector<uint8> Taken, Put;
		std::vector<TWeakObjectPtr<ATTPickup>> Things;
		std::vector<uint8> Floors; // where things lie now
		double Left = -1.0e9;
	};

	void SlideDoors(float DeltaSeconds);
	void HangDoor(const FState& S, int32 Door);
	void Fill(FState& S);
	/** Takes its things away; what was collected stays away until the house is filled again. */
	void Empty(FState& S);
	/** The same for one of its floors. */
	void FillFloor(FState& S, int32 Level);
	void EmptyFloor(FState& S, int32 Level);
	/** Builds the floors of the house the player is in, or looks into, a few in every picture. */
	void BuildFloors(int32 House, int32 UpTo = MAX_int32);
	/** Who is still up there in a house that loses its upper floors goes on at the foot of the stairs. */
	void SendDown(int32 House) const;
	void NoteTaken(FState& S) const;
	void ShowBroken();
	/** Soft shadows below those who are in the rooms close by. */
	void ShadePeople(const FVector& Here);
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
	/** The houses whose upper floors are there. */
	struct FOpen
	{
		int32 House = INDEX_NONE, Built = 0;
		double Used = 0.0;
	};
	FOpen OpenNow[2];
	int32 PeekHouse = INDEX_NONE, PeekFloors = 0;
	/** Windows without glass. */
	TArray<TTGlass::FPane> Broken;
	bool bBrokenShown = false;
	float LookTimer = 0.f, FillTimer = 0.f;
	bool bTold = false;
	/** What the things depend on: when it changes, the houses are filled anew. */
	int32 Rules = -1;
};
