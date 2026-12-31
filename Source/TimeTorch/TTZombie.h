#pragma once

#include "CoreMinimal.h"
#include "TTRobber.h"
#include "TTZombie.generated.h"

/** What makes somebody whose time has stopped out of a person: also used for the zombies of the battle royale. */
struct FTTStopped
{
	/** Before BeginPlay of the body: the clothes of everybody, but without colour. */
	static void Colour(FLinearColor& Shirt, FLinearColor& Pants, FLinearColor& Skin);
	static void AddEyes(AActor* Body, UStaticMeshComponent* Head, TArray<TObjectPtr<UStaticMeshComponent>>& Eyes);
	static void LightEyes(ATTRobber* Body, const TArray<TObjectPtr<UStaticMeshComponent>>& Eyes, bool bHunts, bool bOff);
	/** Moans, or talks in its sleep while it does not hunt. */
	static void Moan(const ATTRobber* Body);
	static void Claw(const ATTRobber* Body);
};

/** Somebody whose time has stopped (mode ZOMBIES): walks the maze or the empty streets, without a weapon, towards noise and torch light. */
UCLASS()
class TIMETORCH_API ATTZombie : public ATTRobber
{
	GENERATED_BODY()

public:
	ATTZombie();

	virtual void Setup(TTWeapons::RobberType InType, const TTMaze::Cell& InHome, ATTMazeMission* InMission, const TTStory::Difficulty& InSkill, int32 InNumber = 0) override;
	/** One in the city: no maze, walks around its place. */
	void SetupInStreet(TTWeapons::RobberType InType, const TTStory::Difficulty& InSkill, int32 InNumber);
	/** One that comes up in a house and rages there first. */
	void ComeOutOf(int32 House);
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual const TTWeapons::RobberSpec& GetSpec() const override;
	virtual FString GetVoice() const override;
	virtual bool IsGuard() const override { return false; }
	virtual bool HoldsGate() const override { return false; }
	virtual float GetPatrolSpeed() const override { return 95.f; }
	virtual void UpdateLights() override;
	virtual void OnSeen() override;
	virtual void OnLost() override {}
	virtual void OnStrike() override;
	virtual void OnSwitchedOff() override;
	virtual void DropLoot() override;

private:
	void TickStreet(float DeltaSeconds);
	/** Stays where it is now and walks around there. */
	void StayHere() { Post = Goal = GetActorLocation(); }

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;

	bool bStreet = false;
	float LightTimer = 0.f;
	float MoanIn = 0.f;
	FVector Goal = FVector::ZeroVector;
};
