#pragma once

#include "CoreMinimal.h"
#include "TTRobber.h"
#include "TTRoyaleLogic.h"
#include "TTRoyale.generated.h"

class ATTPickup;
class ATTRoyale;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class ATTPlayerCharacter;

/** The body of one rival near the player. The rules (TTRoyale::Match) say where it goes and at whom it shoots. */
UCLASS()
class TIMETORCH_API ATTRival : public ATTRobber
{
	GENERATED_BODY()

public:
	void SetupRival(ATTRoyale* InMatch, const TTRoyale::Rival& R, const TTStory::Difficulty& InSkill);
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** The rules let it shoot or strike at the player: here it is decided if it hits. */
	void AttackPlayer(APawn* Target);
	/** It shoots at another one; the rules have already decided about the hit. */
	void ShootAt(const FVector& Where, bool bHit);
	/** For the map: loud ones can be seen. */
	bool IsLoud() const { return Now() - LastShot < 2.f; }
	bool SeesPlayer(const APawn* Target) const;

protected:
	virtual bool IsGuard() const override { return false; }
	virtual bool IsRival() const override { return true; }
	/** The match leaves it for all of them, also for those without a body. */
	virtual void DropLoot() override {}

private:
	TWeakObjectPtr<ATTRoyale> Match;
	virtual void OnFell(float Drop) override;
	float SeeTimer = 0.f;
	float StuckFor = 0.f;
	/** The flight during which it has looked for a place to hide. */
	double Hid = -1.0;
	float LastShot = -100.f;
	/** It looks at the one it fights with. */
	bool bFaces = false;
};

/** One of the people among 1500 rivals: a character with clothes and a voice of its own. Whoever loses goes home in the light of a watch. */
UCLASS()
class TIMETORCH_API ATTPersonRival : public ATTRival
{
	GENERATED_BODY()

public:
	ATTPersonRival();
	/** Which one (TTRoyale::CharacterFor). */
	void Become(int32 InWho);
	int32 GetWho() const { return Who; }
	virtual FString GetVoice() const override;

protected:
	virtual void UpdateLights() override {}
	virtual void OnSeen() override;
	virtual void OnSwitchedOff() override;

private:
	int32 Who = 0;
};

/** One of the zombies of a large match: the same rules, bare hands and the look of the mode ZOMBIES. */
UCLASS()
class TIMETORCH_API ATTStoppedRival : public ATTRival
{
	GENERATED_BODY()

public:
	ATTStoppedRival();
	virtual void Setup(TTWeapons::RobberType InType, const TTMaze::Cell& InHome, ATTMazeMission* InMission, const TTStory::Difficulty& InSkill, int32 InNumber = 0) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual FString GetVoice() const override;

protected:
	virtual void BeginPlay() override;
	virtual const TTWeapons::RobberSpec& GetSpec() const override;
	virtual void UpdateLights() override;
	virtual void OnSeen() override;
	virtual void OnStrike() override;
	virtual void OnSwitchedOff() override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;
	float MoanIn = 0.f;
};

/** The mode BATTLE ROYALE: runs a match in the city, gives a body to every rival near the player, shows the ring and what lies around. */
UCLASS()
class TIMETORCH_API ATTRoyale : public AActor
{
	GENERATED_BODY()

public:
	ATTRoyale();
	virtual void Tick(float DeltaSeconds) override;

	/** Everybody starts again, with the level and the number of rivals from the menu. */
	void Restart();
	bool IsRunning() const { return bOn && !bOver; }
	/** A match is played or has just ended. */
	bool IsOn() const { return bOn; }
	bool IsOver() const { return bOver; }

	void OnPlayerDown();
	/** The player shot. */
	void Noise(const FVector& Where);
	/** The player hits rival Who. */
	void Hurt(int32 Who, float Damage);

	const TTRoyale::Match& GetMatch() const { return Match; }
	TTRoyale::Match& GetMatch() { return Match; }
	ATTRival* GetBody(int32 Who) const { return Bodies.IsValidIndex(Who) ? Bodies[Who].Get() : nullptr; }
	int32 CountBodies() const;
	/** Who of the people has called out their first words (TTScriptLogic.h), a bit for each character. */
	int32 GetCalled() const { return Called; }

	bool IsPlayerOutside() const;
	/** cm to the next circle, and the point where it begins. 0 = inside. */
	float GetWay(const FVector& From, FVector& Out) const;
	FString GetObjectiveText() const;
	/** Rivals for the map; the second list has those that are after the player. */
	void GetContacts(TArray<FVector>& Others, TArray<FVector>& Hunters) const;

private:
	void Begin();
	void Introduce(const ATTPlayerCharacter* Player);
	int32 Called = 0;
	void End();
	void Clear();
	void ChooseBodies();
	void HandleEvents();
	void Happened(const TTRoyale::Happening& E);
	void HurtByRing(float DeltaSeconds);
	void Finish();
	void UpdateRing();
	void Speak(TTRoyale::Moment Moment, bool bInterrupt);
	void LeaveBehind(const TTRoyale::Rival& R);
	/** Shots of those that have no body are heard from afar. */
	void DistantShot(const TTRoyale::Rival& R);

	/** A fence of light near the player, and high pillars all the way around. */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Fence;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Light;

	TTRoyale::Match Match;
	TArray<TWeakObjectPtr<ATTRival>> Bodies;
	FTTProwlers Prowlers;
	TArray<TWeakObjectPtr<ATTPickup>> Things;
	int32 Said[static_cast<int32>(TTRoyale::Moment::Count)] = {};
	bool bOn = false;
	bool bOver = false;
	bool bMenuShown = false;
	bool bClosing = false;
	float ChooseTimer = 0.f;
	float Burn = 0.f;
	float WarnAfter = 0.f;
	double OverAt = 0.0;
};
