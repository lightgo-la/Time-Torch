#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTCoreLogic.h"
#include "TTWantedSystem.generated.h"

class ATTPoliceOfficer;
class ATTVehicle;

/**
 * Wanted level 0-3. Crimes raise it (rules in TTCoreLogic), police that can see the player keep it
 * alive, staying out of sight long enough clears it. Owns the police force: patrols at level 0,
 * reinforcements and pursuit above, arrests at close range.
 */
UCLASS()
class TIMETORCH_API ATTWantedSystem : public AActor
{
	GENERATED_BODY()

public:
	ATTWantedSystem();

	virtual void Tick(float DeltaSeconds) override;

	void ReportCrime(TTLogic::Crime Crime, const FVector& Where);
	/** The nearest officer says something. */
	void OfficerSays(const TCHAR* Moment) const;
	void Clear(bool bAnnounce);

	int32 GetWantedLevel() const { return Level; }
	/** True while no officer has seen the player for a moment (HUD flashes the stars). */
	bool IsEvading() const;
	/** 0..1 progress towards losing the police. */
	float GetEvadeFraction() const;
	/** 0..1 progress of an arrest in progress. */
	float GetArrestFraction() const { return static_cast<float>(ArrestTimer / TTLogic::ArrestSeconds); }

	/** Takes control of an officer spawned elsewhere (e.g. the driver of a stolen police car). */
	void AdoptOfficer(ATTPoliceOfficer* Officer);

	/** Officers on patrol in every quarter of the city; those at a robbery do not count. */
	std::vector<int> CountByQuarter() const;

	bool IsWitnessed(const FVector& Where) const;

	/** Police positions for the minimap: officers then cars. */
	void GetPoliceLocations(TArray<FVector>& OutOfficers, TArray<FVector>& OutCars) const;
	const TArray<TWeakObjectPtr<ATTPoliceOfficer>>& GetOfficers() const { return Officers; }

	UPROPERTY(EditAnywhere, Category = "Police")
	int32 PatrolOfficers = TTLogic::Patrol;

	UPROPERTY(EditAnywhere, Category = "Police")
	float SightRange = 5000.f;

	UPROPERTY(EditAnywhere, Category = "Police")
	float WitnessRange = 4000.f;

private:
	void SetLevel(int32 NewLevel);
	void UpdateSight();
	void UpdateArrest(float DeltaSeconds);
	void MaintainForce(float DeltaSeconds);
	void DeployOfficers();
	bool CarCanSee(const ATTVehicle* Car, const AActor* Target) const;
	float Now() const;

	int32 Level = 0;
	float LastSeenTime = -1000.f;
	double ArrestTimer = 0.0;
	float SpawnTimer = 0.f;

	TArray<TWeakObjectPtr<ATTPoliceOfficer>> Officers;
	TArray<TWeakObjectPtr<ATTVehicle>> PoliceCars;
};
