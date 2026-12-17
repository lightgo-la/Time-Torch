#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTVehicle.h"
#include "TTTrafficManager.generated.h"

class ATTPedestrian;
class ATTPoliceOfficer;

/**
 * Keeps the city alive: spawns and recycles civilian traffic, parked cars and pedestrians,
 * and offers spawn helpers to the wanted system.
 */
UCLASS()
class TIMETORCH_API ATTTrafficManager : public AActor
{
	GENERATED_BODY()

public:
	ATTTrafficManager();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Spawns a car on a random lane whose distance from the player is within [MinDist, MaxDist]. */
	ATTVehicle* SpawnCarOnLane(bool bPolice, ETTDriveMode Mode, float MinDist, float MaxDist);

	/** Spawns a pedestrian (or officer) on a random sidewalk within [MinDist, MaxDist] of the player. */
	ATTPedestrian* SpawnPedestrian(TSubclassOf<ATTPedestrian> Class, float MinDist, float MaxDist);

	/** Spawns the driver pulled out of a car-jacked vehicle; civilians flee, officers engage. */
	ATTPedestrian* SpawnEjectedDriver(ATTVehicle* Vehicle, const FVector& ThreatLocation);

	/** Makes every pedestrian within Radius run away from Location. */
	void PanicAround(const FVector& Location, float Radius);

	/** Number of living pedestrians/officers within Radius of Location. */
	int32 CountWitnesses(const FVector& Location, float Radius) const;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 TrafficCars = 22;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 Pedestrians = 48;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 MaxParkedCars = 10;

private:
	void SpawnParkedCarsNearStart();
	ATTVehicle* SpawnCarAt(const FVector& Location, float Yaw, bool bPolice);
	void Maintain();
	FVector PlayerLocation() const;
	bool IsNearPlayerView(const FVector& Location, float Radius) const;
	/** Roughly: inside the player's field of view and not hidden by a building. */
	bool CanPlayerSee(const FVector& Location) const;
	FLinearColor RandomPaint();
	void RandomizeLook(ATTPedestrian* Ped);

	TArray<TWeakObjectPtr<ATTVehicle>> Cars;
	TArray<TWeakObjectPtr<ATTPedestrian>> Peds;
	FRandomStream Rng;
	float MaintainTimer = 0.f;
};
