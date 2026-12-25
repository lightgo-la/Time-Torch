#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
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
};

/** Floating ammo crate, medkit, key card or piece of the coin; collected by walking into it. */
UCLASS()
class TIMETORCH_API ATTPickup : public AActor
{
	GENERATED_BODY()

public:
	ATTPickup();

	static ATTPickup* SpawnPickup(UWorld* World, const FVector& Location, ETTPickupKind InKind, TTWeapons::Weapon InWeapon, int32 InAmount, float LifeSeconds);

	virtual void Tick(float DeltaSeconds) override;

	ETTPickupKind GetKind() const { return Kind; }
	/** Key cards and pieces of the coin. */
	bool IsToken() const { return Kind == ETTPickupKind::Key || Kind == ETTPickupKind::Piece; }
	TTWeapons::Weapon GetWeapon() const { return Weapon; }

protected:
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void TryCollect(AActor* OtherActor);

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
	FVector BaseLocation = FVector::ZeroVector;
};
