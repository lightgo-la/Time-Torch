#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTBreachLogic.h"
#include "TTCoverLogic.h"
#include "TTMazeLogic.h"
#include "TTStoryLogic.h"
#include "TTMazeMission.generated.h"

class ATTBitcoinBox;
class ATTPickup;
class ATTPlayerCharacter;
class ATTRobber;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class ETTMissionState : uint8
{
	GoToMaze,  // drive / walk to the maze north of the city
	Searching, // inside, looking for the Bitcoin box
	Escaping,  // carrying the box back to the entrance
	Complete,
};

/**
 * "Bitcoin maze" mission: a walled maze north of the city, regenerated from a new seed every run,
 * guarded by armed machines. Find the box in the deepest cell and carry it out of the entrance. Each vault
 * adds its own job (TTStory::JobFor): key cards, a gate that closes, a coin in three pieces.
 */
UCLASS()
class TIMETORCH_API ATTMazeMission : public AActor
{
	GENERATED_BODY()

public:
	ATTMazeMission();

	virtual void Tick(float DeltaSeconds) override;

	/** Builds a maze from Seed and populates it (robbers, box, supplies). */
	void StartRun(uint32 Seed);
	/** Same maze, fresh box and crew (after the player went down or was arrested). On the top tiers the machines already sent home stay away. */
	void ResetRun();
	/** Like ResetRun, but with the level from the menu: another level has a maze of another size. */
	void RestartRun();

	void OnBoxTaken(ATTPlayerCharacter* Player);
	/** A key card or a piece of the coin was picked up. */
	void OnTokenTaken(ATTPlayerCharacter* Player, const FVector& Where);
	void OnRobberHurt(const ATTRobber* Robber);
	void OnRobberKilled(ATTRobber* Robber);
	/** Gunfire anywhere: robbers within earshot come to investigate. */
	void OnPlayerShot(const FVector& Where, float Far = 2600.f);
	/** A machine sees the player: the others within Radius that are already hunting learn where. */
	void ShareSighting(const FVector& Where, float Radius, const ATTRobber* From);
	/** A crossing on the way the player has to go next (gate, key, box), Steps cells ahead. False = too close. */
	bool FindAmbush(const FVector& Player, int32 Steps, FVector& Out) const;
	/** Radio: robbers within Radius of Where start hunting. */
	void AlertRobbers(const FVector& Where, float Radius, const ATTRobber* Except, bool bAnnounce);

	const TTMaze::Maze& GetMaze() const { return Maze; }
	const UInstancedStaticMeshComponent* GetWalls() const { return WallLayer; }
	/** A wall of the maze, also what is left of a broken one; not the pillars of the gate. */
	bool IsWall(const UPrimitiveComponent* Part, int32 Item) const;
	/** The wall between a cell and the next one, or the one around the maze, was built closed. Cell and Dir become those of its box (TTMaze::WallBoxes). */
	bool FindWall(TTMaze::Cell& Cell, int32& Dir) const;
	/** The holes in one wall. bWay: one can walk through, but no car can drive. */
	struct FHoled
	{
		TTMaze::Cell Cell;
		int32 Dir = 0;
		std::vector<TTBreach::Rect> Holes;
		bool bWay = false;
	};
	void ShowHoles(const TArray<FHoled>& Walls);
	/** The maze has one more way, until CloseWays. */
	void OpenWay(const TTMaze::Cell& Cell, int32 Dir) { Maze.Carve(Cell, Dir); }
	void CloseWays() { Maze.Open = Built; }
	bool IsInMaze(const FVector& Where, float Margin = 0.f) const;
	bool CellAt(const FVector& Where, TTMaze::Cell& OutCell) const;
	FVector CellWorld(const TTMaze::Cell& Cell) const;
	FVector GetEntranceLocation() const;
	/** Low walls to hide behind. */
	const std::vector<TTCover::Barrier>& GetBarriers() const { return Barriers; }

	ETTMissionState GetState() const { return State; }
	bool IsCarryingBox() const { return State == ETTMissionState::Escaping; }
	FString GetObjectiveText() const;
	const TTStory::Job& GetJob() const { return Job; }
	/** Key cards or pieces that are still in the maze. */
	int32 GetTokensLeft() const { return TokensTotal - TokensTaken; }
	/** Where they are, the next one first; then the box. */
	TArray<FVector> GetGoals(const FVector& From) const;
	/** Distance to the next thing to find in metres, or -1 when nothing is being looked for. */
	int32 GetSignal(const FVector& From) const;
	/** Machines for the map: all that are near up to the level where they work together, from there on only those that hunt the player. */
	void GetContacts(const FVector& From, TArray<FVector>& Out) const;
	/** World seconds until the gate is shut, or -1 when it stays open. */
	float GetGateLeft() const;
	/** Only a few machines shoot at the same time; the others move up and wait for their turn. */
	bool ClaimShot(const ATTRobber* Robber, int32 Limit);
	/** For the tests: moves the moment at which the gate is shut. */
	void SetGateLeft(float Seconds);
	int32 GetRobbersAlive() const;
	const TArray<TWeakObjectPtr<ATTRobber>>& GetRobbers() const { return Robbers; }
	int32 GetRobbersTotal() const { return RobbersTotal; }
	/** Seconds since entering the maze this run (0 before). */
	float GetRunSeconds() const;
	/** The player has been there since this maze was built. Going down does not wipe the map. */
	bool WasSeen(const TTMaze::Cell& C) const { return Maze.InBounds(C) && SeenCells.IsValidIndex(Maze.Index(C)) && SeenCells[Maze.Index(C)]; }
	int32 GetBitcoinsSecured() const { return Secured; }
	/** Time a good run needs in this maze. */
	float GetParSeconds() const { return Par; }
	/** Level of the current run; a change in the menu counts from the next run. */
	int32 GetLevel() const { return Level; }

protected:
	virtual void BeginPlay() override;

private:
	void BuildStaticGeometry();
	/** Gives the walls the look of the tier: hedge, brick, stone, steel or obsidian. */
	void DressWalls();
	void BuildWalls();
	/** What is left of broken walls, with their coping and their light; and what keeps cars out of the holes. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> RestLayers;
	/** By cell and side: its number among the walls, -1 where there is a passage. */
	TArray<int32> WallNumbers;
	std::vector<TTCover::Barrier> Barriers;
	std::vector<TTMaze::WallBox> Boxes;
	TArray<int32> HiddenWalls;
	/** The passages the maze was built with. */
	std::vector<uint8_t> Built;
	int32 WallTier = INDEX_NONE;
	void Populate();
	void BuildGarden();
	int32 MenuLevel() const;
	void ClearActors();
	void TakeCoin();
	void UpdateShutter();
	float Now() const;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> CapLayer;

	int32 Level = TTStory::NormalLevel;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> WallLayer;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> TrimLayer;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> FloorLayer;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> ApronLayer;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> BollardLayer;

	/** Trees and grass on the ground that a smaller maze leaves free. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> GardenLayers;

	int32 GardenCells = 0;

	UPROPERTY(VisibleAnywhere, Category = "Mission")
	TObjectPtr<UTextRenderComponent> Sign;

	/** Comes down while the gate closes. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Shutter;

	UPROPERTY(Transient)
	TObjectPtr<ATTBitcoinBox> Box;

	TArray<TWeakObjectPtr<ATTRobber>> Robbers;
	TMap<TWeakObjectPtr<const ATTRobber>, float> Shooters;
	TArray<TWeakObjectPtr<ATTPickup>> Supplies;
	TArray<TWeakObjectPtr<ATTPickup>> Tokens;

	TTStory::Job Job = TTStory::JobFor(1);
	int32 TokensTotal = 0;
	int32 TokensTaken = 0;
	bool bBoxTaken = false;
	float Par = 0.f;
	/** World time at which the gate is shut; 0 = it is not closing. */
	float GateEnd = 0.f;
	float GateTotal = 1.f;

	TTMaze::Maze Maze;
	TArray<bool> SeenCells;
	/** Numbers of the machines that stay away after a rewind (TTStory::StaysHome). */
	TSet<int32> SentHome;
	/** What the others have left of their health (0 to 1), by the same rule: a vault guard must not be whole again after every try. */
	TMap<int32, float> Worn;
	uint32 CurrentSeed = 1;
	ETTMissionState State = ETTMissionState::GoToMaze;
	int32 RobbersTotal = 0;
	float RunStart = 0.f;
	float CompleteTime = 0.f;
	float LastAnnounce = -100.f;
	int32 Secured = 0;
	bool bStaticBuilt = false;
};
