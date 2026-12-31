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
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Panic(const FVector& Source, float Seconds = 8.f) override;

	/** Helps at a robbery until it is over; null = back on patrol. */
	void JoinHeist(class ATTHeistQuest* InHeist);
	bool IsAtHeist() const { return Heist.IsValid(); }

	void SetEngaged(bool bInEngaged);
	bool IsEngaged() const { return bEngaged; }
	bool IsOnPatrol() const { return !bEngaged && !Heist.IsValid(); }

	/** True if this officer currently has a clear view of the given actor. */
	bool CanSee(const AActor* Target, float MaxDistance) const;

protected:
	virtual void BeginPlay() override;
	virtual float GetAimPitch() const override { return AimPitch; }
	virtual bool IsAngry() const override { return bEngaged || bWantsAimPose; }
	virtual TTLogic::Crime CrimeFor(bool bKilled) const override { return bKilled ? TTLogic::Crime::CopKilled : TTLogic::Crime::CopAssault; }

	void TickChase(float DeltaSeconds);
	void TickHeist(float DeltaSeconds);
	void ShootAt(APawn* Target, float Accuracy);
	virtual FString CallOf(const FString& Moment) const override;

	TWeakObjectPtr<class ATTHeistQuest> Heist;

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
