#pragma once

#include "CoreMinimal.h"
#include "TTRobber.h"
#include "TTZombie.generated.h"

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
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual const TTWeapons::RobberSpec& GetSpec() const override;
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

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;

	bool bStreet = false;
	float LightTimer = 0.f;
	float MoanIn = 0.f;
	FVector Goal = FVector::ZeroVector;
};
