#pragma once

#include "CoreMinimal.h"
#include "TTProwl.h"
#include "GameFramework/Actor.h"
#include "TTCoreLogic.h"
#include "TTVehicle.h"
#include "TTTrafficManager.generated.h"

class ATTPedestrian;
class ATTZombie;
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
	ATTVehicle* SpawnCarOnLane(bool bPolice, ETTDriveMode Mode, float MinDist, float MaxDist, int32 Quarter = -1);

	/** Spawns a pedestrian (or officer) on a random sidewalk within [MinDist, MaxDist] of the player. Passers-by go to the emptiest block;
	 *  Quarters = officers in every quarter of the city: then the officer goes to the emptiest one. */
	ATTPedestrian* SpawnPedestrian(TSubclassOf<ATTPedestrian> Class, float MinDist, float MaxDist, const std::vector<int>& Quarters = {});

	/** Passers-by in every block (TTLogic::BlockIndex). */
	std::vector<int> CountByBlock() const;

	/** Roughly: inside the player's field of view and not hidden by a building. */
	bool CanPlayerSee(const FVector& Location) const;

	/** Spawns the driver pulled out of a car-jacked vehicle; civilians flee, officers engage. */
	const TArray<TWeakObjectPtr<ATTPedestrian>>& GetPeople() const { return Peds; }
	/** Somebody to be seen on the saddle or in the open seat. */
	void PutRider(ATTVehicle* Vehicle);

	ATTPedestrian* SpawnEjectedDriver(ATTVehicle* Vehicle, const FVector& ThreatLocation);

	/** Makes every pedestrian within Radius run away from Location. */
	void PanicAround(const FVector& Location, float Radius);

	/** Number of living pedestrians/officers within Radius of Location. */
	int32 CountWitnesses(const FVector& Location, float Radius) const;

	const TArray<TWeakObjectPtr<ATTZombie>>& GetZombies() const { return Walkers; }

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 TrafficCars = 22;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 Pedestrians = TTLogic::People;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 MaxParkedCars = 10;

private:
	void SpawnParkedCarsNearStart();
	/** Model: one of TTCar::Id. Null when something stands there. */
	ATTVehicle* SpawnCarAt(const FVector& Location, float Yaw, bool bPolice, int32 Model = TTCar::Sedan);
	void Maintain();
	/** Modes ZOMBIES and BATTLE ROYALE: everybody leaves the streets and cars stand around. */
	void SetEmpty(bool bOn);
	/** Zombies come up around the player. */
	void MaintainZombies();
	void ClearWalkers();
	TArray<TWeakObjectPtr<ATTZombie>> Walkers;
	FTTProwlers Prowlers;
	bool bEmpty = false;
	int32 Walked = 0;
	FVector PlayerLocation() const;
	bool IsNearPlayerView(const FVector& Location, float Radius) const;
	FLinearColor RandomPaint();
	void RandomizeLook(ATTPedestrian* Ped);
	/** Passers-by so far: decides who comes next (TTFolk::RoleOf). */
	int32 PassersBy = 0;

	TArray<TWeakObjectPtr<ATTVehicle>> Cars;
	TArray<TWeakObjectPtr<ATTPedestrian>> Peds;
	FRandomStream Rng;
	float MaintainTimer = 0.f;
};
