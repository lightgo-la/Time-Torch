#pragma once

#include "CoreMinimal.h"
#include "TTPedestrian.h"
#include "TTPoliceOfficer.generated.h"

/**
 * Police on foot. Patrols like a pedestrian; once engaged it chases the player, tries to
 * arrest at wanted level 1 and opens fire from level 2.
 */
UCLASS()
class TIMETORCH_API ATTPoliceOfficer : public ATTPedestrian
{
	GENERATED_BODY()

public:
	ATTPoliceOfficer();

	virtual void Tick(float DeltaSeconds) override;
	virtual void Panic(const FVector& Source, float Seconds = 8.f) override;

	void SetEngaged(bool bInEngaged);
	bool IsEngaged() const { return bEngaged; }

	/** True if this officer currently has a clear view of the given actor. */
	bool CanSee(const AActor* Target, float MaxDistance) const;

protected:
	virtual void BeginPlay() override;
	virtual float GetAimPitch() const override { return AimPitch; }
	virtual TTLogic::Crime CrimeFor(bool bKilled) const override { return bKilled ? TTLogic::Crime::CopKilled : TTLogic::Crime::CopAssault; }

	void TickChase(float DeltaSeconds);
	void ShootAt(APawn* Target);

	bool bEngaged = false;
	float NextShotTime = 0.f;
	float AimPitch = 0.f;

	UPROPERTY(EditAnywhere, Category = "Police")
	float ShootRange = 2200.f;

	UPROPERTY(EditAnywhere, Category = "Police")
	float ShotDamage = 7.f;

	UPROPERTY(EditAnywhere, Category = "Police")
	float HitChance = 0.45f;
};
