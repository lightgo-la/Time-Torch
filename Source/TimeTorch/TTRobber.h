#pragma once

#include "CoreMinimal.h"
#include "TTHumanBase.h"
#include "TTMindLogic.h"
#include "TTProwl.h"
#include "TTStoryLogic.h"
#include "TTRobber.generated.h"

class ATTHeistQuest;
class ATTMazeMission;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ETTRobberState : uint8
{
	Patrol, // wander around the home cell
	Hunt,   // chase the last known player position and fight
	Dead,
};

/**
 * Armed machine guarding the Bitcoin maze. Navigates the maze graph (TTMazeLogic), spots the player by
 * line of sight, hears gunshots, radios nearby robbers and fights with its type's weapon.
 */
UCLASS()
class TIMETORCH_API ATTRobber : public ATTHumanBase
{
	GENERATED_BODY()

public:
	ATTRobber();

	virtual void Setup(TTWeapons::RobberType InType, const TTMaze::Cell& InHome, ATTMazeMission* InMission, const TTStory::Difficulty& InSkill, int32 InNumber = 0);

	/** A machine that robs a shop in the city: it has no maze, stays near its place and also fights the police. */
	void SetupInCity(TTWeapons::RobberType InType, ATTHeistQuest* InHeist, const TTStory::Difficulty& InSkill, int32 InNumber);
	/** The fight in the city begins. */
	void OpenFire();

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Die(AController* Killer) override;

	/** Start hunting towards a position (heard a shot, got a radio call, got hit). */
	void Alert(const FVector& Where, bool bRadioOthers);
	/** Another machine sees the player. */
	void Inform(const FVector& Where);

	/** Place in the crew of this maze. */
	int32 GetNumber() const { return Number; }
	/** Begins with this share of its health: the damage of an earlier try. */
	void Wear(float Share) { Health = MaxHealth * FMath::Clamp(Share, 0.05f, 1.f); }
	/** Says something (TTCallLogic.h) with its own voice; Share: how often it does. */
	void Cry(const TCHAR* What, float Share = 1.f) const;
	/** When one falls, another machine that saw it may say something. */
	virtual bool HasKin() const { return !IsRival() && bAndroid; }
	/** The beginning of the names of its recordings: every kind of machine has a voice of its own. */
	virtual FString GetVoice() const;
	/** Hand to body: from skin to skin on the ground, so that a giant reaches as far as the others. */
	float ReachTo(const APawn* Target) const;
	bool IsHunting() const { return State == ETTRobberState::Hunt; }
	/** The arm is up and has not come down yet. */
	bool IsStriking() const { return BlowTime >= 0.f; }
	TTWeapons::RobberType GetType() const { return Type; }
	/** How clever it is on the level that is played (TTMindLogic.h). */
	const TTMind::Mind& GetMind() const;
	/** What it can do with eyes and hands on that level: like a person (TTMindLogic.h). */
	const TTMind::Hand& GetHand() const;
	/** Where it believes that somebody is of whom it has only heard: more or less there. */
	FVector About(const FVector& Where) const;
	/** Somebody whose time has stopped: no plan, no weapon, bare hands. */
	bool IsZombie() const { return bReaches; }
	virtual bool Drags() const override { return bReaches; }
	/** What it does in the houses. */
	FTTProwl Prowl{*this};
	friend class FTTProwl;

protected:
	virtual void BeginPlay() override;
	virtual void OnDamaged(float Amount, AController* EventInstigator, AActor* DamageCauser, bool bKilled) override;
	virtual void OnFell(float Drop) override;
	/** The sound and the dust of it. */
	void Thud(float Drop);

	virtual const TTWeapons::RobberSpec& GetSpec() const { return TTWeapons::Robber(Type); }
	/** Guard machines hold the gate and do not follow into the city. */
	virtual bool HoldsGate() const { return true; }
	/** The one that knows the player and speaks. */
	/** In the part of the tutorial about the weapons the machines at the vault wait. */
	bool IsAsleep() const;
	virtual bool IsGuard() const { return Type == TTWeapons::RobberType::Boss; }
	virtual float GetPatrolSpeed() const { return 170.f; }
	virtual bool IsRival() const { return false; }
	/** What is heard and what is left behind. */
	virtual void OnSeen();
	virtual void OnLost();
	virtual void OnStrike();
	virtual void OnSwitchedOff();
	virtual void DropLoot();

	void TickPatrol(float DeltaSeconds);
	void TickHunt(float DeltaSeconds);
	/** Nobody is where the player was: into the cells around it, one after the other. */
	bool Search();
	/** Not one after the other into somebody's fire: around the last corner they wait for each other, with the weapon up, and then come together. True while it waits. */
	bool Gathers(float DeltaSeconds);
	/** Badly hurt, or with an empty weapon: around a corner for a moment, once in a while. True while it does that. */
	bool Hides(float DeltaSeconds);
	void TickCity(float DeltaSeconds);
	/** Who the machine in the city fights: the nearest one it sees, the player or an officer. */
	APawn* FindPrey(float& OutDistance) const;
	void UpdatePerception();
	bool CanSeeTarget(const APawn* Target, float& OutDistance) const;
	void SetPathTo(const FVector& Goal);
	/** Walks the current path; returns true when it is finished. */
	bool FollowPath(float DeltaSeconds);
	void Attack(APawn* Target, float Distance);
	void Reload();
	/** Eyes like those of a person: whoever comes back into view has to be found first, and a movement has to be read before a shot can lead it. */
	void Watch(APawn* Target, bool bSees, float DeltaSeconds);
	/** To one side for a while (-1 or 1), then perhaps to the other: never in time with anything. */
	float Sidestep();
	/** The way to somebody; the better ones without a gun do not run straight into an aim. */
	FVector Swerve(const APawn* Target, float Distance);
	/** A blow lands a moment after the arm went up: whoever has stepped back by then is not hit. */
	void Land();
	void StopHunting();
	/** Turns as fast as a person can. True when it looks there well enough to shoot or to strike. */
	bool FaceTowards(const FVector& Where, float DeltaSeconds);
	float Now() const;

	virtual float GetAimPitch() const override { return AimPitch; }
	/** Visor: the colour of the weapon while it patrols, red while it hunts, off when it is down. */
	virtual void UpdateLights();

	FTimerHandle SendHomeTimer;
	/** Until it talks to itself on patrol. */
	float IdleIn = 0.f;
	float AimPitch = 0.f;
	TWeakObjectPtr<ATTMazeMission> Mission;
	TWeakObjectPtr<ATTHeistQuest> Heist;
	TWeakObjectPtr<APawn> Prey;
	FVector Post = FVector::ZeroVector;
	TTStory::Difficulty Skill;
	TTWeapons::RobberType Type = TTWeapons::RobberType::Thug;
	TTMaze::Cell Home;
	/** Place in the crew: on the harder levels every second one cuts off the way instead of following. */
	int32 Number = 0;
	float LastReport = -1000.f;
	ETTRobberState State = ETTRobberState::Patrol;

	TArray<FVector> PathPoints;
	int32 PathIndex = 0;
	FVector LastKnown = FVector::ZeroVector;
	float LastSeenTime = -1000.f;
	/** In a robbery: until then this machine knows where the shots come from, also from far away. */
	float ShooterKnownUntil = -1000.f;
	bool bTargetVisible = false;
	/** Which way the player went when it saw them last. */
	FVector Goes = FVector::ZeroVector;
	bool bGoes = false;
	/** The cells of the maze it has looked at since. */
	TArray<TTMaze::Cell> Looked;
	bool bHides = false;
	float HideUntil = 0.f, BraveUntil = 0.f;
	/** In a robbery: the prey it has lost. */
	bool bLost = false;
	mutable int32 MindLevel = INDEX_NONE;
	mutable TTMind::Mind Mind;
	mutable TTMind::Hand Hand;
	/** Whom it has in sight, since when, and what it makes of the movement; see Watch() and Attack(). */
	TWeakObjectPtr<APawn> Watched;
	float SeenSince = -1.f;
	float SawAt = -1000.f;
	TTLogic::Vec2 Reads;
	int32 BurstLeft = 0, BurstSize = 0;
	float Side = 1.f, SideUntil = 0.f;
	/** So long it has waited for the others. */
	float Waited = 0.f;
	/** The arm that has gone up. */
	TWeakObjectPtr<APawn> BlowAt;
	float BlowTime = -1.f, BlowDamage = 0.f;
	float TargetDistance = 0.f;
	float SightTimer = 0.f;
	float RepathTimer = 0.f;
	float PatrolWait = 0.f;
	float NextShotTime = 0.f;
	int32 RoundsInMag = 0;
};
