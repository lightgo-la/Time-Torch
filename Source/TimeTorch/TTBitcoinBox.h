#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTBitcoinBox.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class USphereComponent;
class UStaticMeshComponent;

/** The mission's prize: a glowing gold chest hidden in the maze's deepest cell. */
UCLASS()
class TIMETORCH_API ATTBitcoinBox : public AActor
{
	GENERATED_BODY()

public:
	ATTBitcoinBox();

	virtual void Tick(float DeltaSeconds) override;

	/** Shows the box and lets the player take it (false = hidden / being carried). */
	void SetAvailable(bool bAvailable);
	/** Closed case with a red light until the key cards were found. */
	void SetLocked(bool bInLocked);
	bool IsAvailable() const { return bIsAvailable; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category = "Box")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Box")
	TObjectPtr<USceneComponent> Visual;

	UPROPERTY(VisibleAnywhere, Category = "Box")
	TObjectPtr<UStaticMeshComponent> Chest;

	UPROPERTY(VisibleAnywhere, Category = "Box")
	TObjectPtr<UStaticMeshComponent> Coin;

	UPROPERTY(VisibleAnywhere, Category = "Box")
	TObjectPtr<UPointLightComponent> Glow;

	/** A beam of light above the walls: it can be seen from the city and from everywhere in the maze. */
	UPROPERTY(VisibleAnywhere, Category = "Box")
	TObjectPtr<UStaticMeshComponent> Beam;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BeamMID;

	bool bIsAvailable = true;
	float Phase = 0.f;
};
