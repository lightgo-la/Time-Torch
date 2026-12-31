#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTBlastLogic.h"
#include "TTBlast.generated.h"

class ATTHumanBase;
class ATTPlayerCharacter;

/**
 * A grenade or a rocket on its way. How it flies and whom it hurts is in TTBlastLogic.h, what it meets on the way
 * comes from the world: walls, floors, cars and people. Windows let it through and break.
 */
UCLASS()
class TIMETORCH_API ATTBlast : public AActor
{
	GENERATED_BODY()

public:
	ATTBlast();

	/** Aim: a unit vector. */
	static ATTBlast* Launch(ATTPlayerCharacter* By, TTWeapons::Weapon Weapon, const FVector& From, const FVector& Aim);
	/** One that a machine has thrown: it hurts the others, not its own crew. Share: so much of it reaches the player; Strength: of the throw. */
	static ATTBlast* LaunchFor(ATTHumanBase* By, TTWeapons::Weapon Weapon, const FVector& From, const FVector& Aim, double Share, double Strength = 1.0);
	/** Points on the way of a grenade that is thrown now. */
	static void FindWay(const ATTPlayerCharacter* By, const FVector& From, const FVector& Aim, TArray<FVector>& Out);

	virtual void Tick(float DeltaSeconds) override;

	TTWeapons::Weapon GetWeapon() const { return Weapon; }

private:
	/** One step. Quiet: only walls are in the way, and nobody hears it. Returns true when it has met something and bursts on touch. */
	static bool Move(const UObject* WorldContext, TTBlast::Flight& F, TTWeapons::Weapon Weapon, double Dt, const FCollisionQueryParams& Params, bool bQuiet);
	static void Knock(const UObject* WorldContext, TTBlast::Flight& F, const TTBlast::Kind& K, const FVector& Normal, bool bQuiet);
	/** Everybody around is hurt, unless a wall is between. */
	void Burst();

	UPROPERTY(VisibleAnywhere, Category = "Blast")
	TObjectPtr<UStaticMeshComponent> Body;

	static ATTBlast* Spawn(UWorld* World, TTWeapons::Weapon Weapon, const FVector& From, const FVector& Aim);

	TWeakObjectPtr<ATTPlayerCharacter> Owner_;
	/** Or a machine. */
	TWeakObjectPtr<ATTHumanBase> Foe;
	bool bOfFoe = false;
	double FoeShare = 1.0;
	TTWeapons::Weapon Weapon = TTWeapons::Weapon::Grenade;
	TTBlast::Flight Flying;
	float Turned = 0.f;
};
