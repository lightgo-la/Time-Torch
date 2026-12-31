#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTBreachLogic.h"
#include "TTGlass.h"
#include "TTBreach.generated.h"

class ATTCityGenerator;
class ATTMazeMission;
class UInstancedStaticMeshComponent;

/** What walls are made of: the five of the maze, then the four of the houses (TTHouse::House::Style). */
enum class ETTMatter : uint8 { Hedge, Brick, Stone, Steel, Obsidian, Plaster, Glass, FrontBrick, Concrete, None };

/**
 * Walls that break: the fronts of all houses and the walls of the maze. What they endure is in TTBreachLogic.h; here are the walls that
 * were hit, their holes, and who goes through them. The city and the maze show what is left of a wall, this actor the broken edges, the
 * cracks and what lies below. Houses are whole again when the player has been away for a while, the maze when time rewinds.
 */
UCLASS()
class TIMETORCH_API ATTBreach : public AActor
{
	GENERATED_BODY()

public:
	ATTBreach();

	static ATTBreach* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaSeconds) override;

	using EMatter = ETTMatter;
	/** What a ray has met, None for everything that does not break. */
	EMatter MatterOf(const FHitResult& Hit) const;
	/** The colour of its pieces, how light its dust is (0 = there is none), and how rough it is. */
	static FLinearColor ColorOf(EMatter Matter);
	static float DustOf(EMatter Matter);
	static float RoughOf(EMatter Matter);
	/** The part of the names of its sounds: Hedge, Metal, Glass, Brick or nothing. */
	static const TCHAR* SoundOf(EMatter Matter);

	/** What a bullet has done to a wall. */
	struct FStruck
	{
		bool bWall = false, bFell = false;
		double Soft = 0.0; // of its material
	};
	/** A bullet has met something. Share: 1 for the player, TTBreach::Others for everybody else. Dir: the way it flies. */
	FStruck Struck(const FHitResult& Hit, const FVector& Dir, TTWeapons::Weapon Weapon, double Damage, double Share = 1.0);
	/** Shots of the player went through windows: the wall around them suffers as well. */
	void Beside(const TArray<TTGlass::FPane>& Panes, TTWeapons::Weapon Weapon, double Damage);
	/** Where a bullet leaves the wall it has met, false when something else is behind it. */
	bool Behind(const FHitResult& Hit, const FVector& Dir, FVector& Out) const;
	/** A grenade or a rocket has burst: every panel close by that the blast can reach. */
	/** How many pieces have fallen out. */
	int32 Blast(TTWeapons::Weapon Weapon, const FVector& Where, double Share = 1.0);

	/** Another maze, all of its walls are new; or the same one from the start. */
	void NewMaze();
	void MendMaze();
	/** A house loses its upper floors: the holes up there close. */
	void Leave(int32 House);
	/** Everything is whole again. */
	void Clear();

	/** Pieces of a wall lie where these feet are: below and beside a hole. Leaves make no noise of their own. */
	bool IsOnRubble(const FVector& Feet) const;

	/** Where a wall of the maze fell, the way from one cell to the next leads through the hole. Adds the points before and behind it. */
	void AddGap(const TTMaze::Cell& From, const TTMaze::Cell& To, double Z, TArray<FVector>& Points) const;
	bool HasMazeHoles() const { return MazeHoles > 0; }

	/** For the tests: panels that are gone, panels that are damaged, and one of them: its share of health, 1 = whole. */
	int32 CountHoles() const;
	int32 CountHurt() const;
	/** Holes that lead to floors which are not there. */
	int32 CountLost() const;
	double GetLeft(const FVector& OnWall) const;
	/** Pieces of ruins that are shown. */
	int32 CountRuins() const;

private:
	struct FHole
	{
		int32 Level = 0;
		TTBreach::Panel At;
		TTBreach::Rect Space; // from the middle of the wall and from its foot
	};
	/** One side of a house, or a wall of the maze between two posts. */
	struct FFace
	{
		int32 House = INDEX_NONE; // or of the maze:
		TTMaze::Cell Cell;
		int32 Dir = 0;
		int32 Side = 0, Sign = 1; // 0 looks along X, 1 along Y
		bool bTop = false;        // the narrower part of a tower
		FVector Foot = FVector::ZeroVector;
		double Thick = 40.0, Out = 20.0, Wide = 420.0, Full = 100.0, Soft = 1.0;
		EMatter Matter = EMatter::None;
		TMap<int32, double> Left; // by panel: its share of health
		TArray<FHole> Holes;
		TArray<int32> Gaps;       // columns one can walk through
		double Last = 0.0;

		bool IsMaze() const { return House == INDEX_NONE; }
		FVector Normal() const { return Side ? FVector(0.0, 1.0, 0.0) : FVector(1.0, 0.0, 0.0); }
		FVector Along() const { return Side ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 1.0, 0.0); }
		/** From the middle of the wall. */
		double Middle() const { return IsMaze() ? 0.0 : Sign * (Out - Thick * 0.5); }
		FVector At(double A, double Z, double Off = 0.0) const { return Foot + Along() * A + Normal() * (Middle() + Off) + FVector(0.0, 0.0, Z); }
	};
	static int32 IdOf(int32 Level, const TTBreach::Panel& P) { return Level * 1024 + P.Column * 4 + P.Row; }
	static int32 KeyOfMaze(const TTMaze::Cell& Cell, int32 Dir) { return -1 - ((Cell.I * 128 + Cell.J) * 4 + Dir); }
	static int32 KeyOfHouse(int32 House, int32 Side, int32 Sign, bool bTop) { return House * 8 + Side * 4 + (Sign > 0 ? 2 : 0) + (bTop ? 1 : 0); }

	/** The wall that was met, 0 when it is none that breaks. */
	bool WhichWall(const FHitResult& Hit, int32& Key) const;
	FFace MakeFace(int32 Key) const;
	/** The panel at a place of a wall; none at corners and posts. */
	bool PanelAt(const FFace& F, const FVector& Where, int32& Level, TTBreach::Panel& Out) const;
	TTBreach::Rect RectOf(const FFace& F, int32 Level, const TTBreach::Panel& P) const;
	FBox BoxOf(const FFace& F, const TTBreach::Rect& R) const;
	/** Returns true when the panel falls. Normal: to the side the damage came from. */
	bool Harm(int32 Key, int32 Level, const TTBreach::Panel& P, double Damage, const FVector& Where, const FVector& Normal);
	void Fall(FFace& F, int32 Level, const TTBreach::Panel& P, const FVector& Normal);
	/** Who says something about a wall that has just fallen: the keeper of the house or the nearest machine, and the player. */
	void Remark(const FFace& F, const FVector& Middle) const;
	void Mend(int32 Key, TFunctionRef<bool(int32)> Keep);
	void NotePassage(FFace& F);
	bool Carved(const FFace& F, int32 Column) const;
	/** Tells the city and the maze what is left, and puts edges, cracks and rubble in place. */
	void Show();
	void Ruin(const FFace& F);
	void MakeLayers();
	int32 Tier() const;

	ATTCityGenerator* City() const;
	ATTMazeMission* Maze() const;

	enum ERuin { Jag, Shard, Twig, Crack1, Crack2, Rubble, RuinKinds };
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> RuinLayers;

	TArray<FTransform> Put[RuinKinds];
	TArray<FLinearColor> Tints[RuinKinds];

	TMap<int32, FFace> Faces;
	/** Panels high up that fall as soon as the rooms behind them are there. */
	struct FDue
	{
		int32 Key = 0, Level = 0;
		TTBreach::Panel At;
		FVector Normal = FVector::ZeroVector;
		double Since = 0.0;
	};
	TArray<FDue> Due;
	int32 MazeHoles = 0;
	bool bChanged = false, bSaid = false;
	float Wait = 0.f;
};
