#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTBagLogic.h"
#include "TTMazeLogic.h"
#include "TTPickup.generated.h"

class UPointLightComponent;
class USphereComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class ETTPickupKind : uint8
{
	Ammo,   // also unlocks the weapon
	Health,
	Key,    // opens the case with the coin
	Piece,  // part of the broken coin
	Clothes, // something to put on
	Cash,    // for the shops
	Good,    // for the bag
};

/** Floating ammo crate, medkit, key card or piece of the coin; collected by walking into it. */
UCLASS()
class TIMETORCH_API ATTPickup : public AActor
{
	GENERATED_BODY()

public:
	ATTPickup();

	static ATTPickup* SpawnPickup(UWorld* World, const FVector& Location, ETTPickupKind InKind, TTWeapons::Weapon InWeapon, int32 InAmount, float LifeSeconds, int32 InItem = 0, bool bPutDown = false);

	/** A clothing item (its number in TTWardrobeLogic.h). bPutDown: the player has just put it there and has to step away before it can be taken again. */
	static ATTPickup* SpawnClothes(UWorld* World, const FVector& Location, int32 InItem, float LifeSeconds, bool bPutDown = false);

	/** Something for the bag. bPutDown: as above. */
	static ATTPickup* SpawnGood(UWorld* World, const FVector& Location, TTBag::Good Good, float LifeSeconds, bool bPutDown = false);

	/** In a house: its light stays in the room and ends when nobody is near. */
	void LiesIndoors();

	virtual void Tick(float DeltaSeconds) override;

	int32 GetItem() const { return Item; }

	ETTPickupKind GetKind() const { return Kind; }
	/** Key cards and pieces of the coin. */
	bool IsToken() const { return Kind == ETTPickupKind::Key || Kind == ETTPickupKind::Piece; }
	TTWeapons::Weapon GetWeapon() const { return Weapon; }

protected:
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void TryCollect(AActor* OtherActor);
	void CollectAtOnce();
	/** For the tutorial. */
	void NoteTaken() const;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<UStaticMeshComponent> Crate;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<UPointLightComponent> Glow;

	ETTPickupKind Kind = ETTPickupKind::Ammo;
	TTWeapons::Weapon Weapon = TTWeapons::Weapon::Pistol;
	int32 Amount = 0;
	float Phase = 0.f;
	float RetryIn = 0.f;
	int32 Item = 0;
	/** Middle of the mesh, which hangs around the place where it is worn. */
	FVector Middle = FVector::ZeroVector;
	bool bWaitsForDistance = false;
	FVector BaseLocation = FVector::ZeroVector;
};
