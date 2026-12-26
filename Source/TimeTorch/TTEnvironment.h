#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTEnvironment.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UVolumetricCloudComponent;

/** Sun, sky, ambient light and fog, all movable so they work with Lumen and no baked lighting. */
UCLASS()
class TIMETORCH_API ATTEnvironment : public AActor
{
	GENERATED_BODY()

public:
	ATTEnvironment();

	/** Removes lights/skies that the loaded map may already contain so there is only one sun. */
	static void RemoveOtherEnvironmentActors(UWorld* World, const AActor* Keep);

	/** Look of slowed time, 0..1: less colour, warm light, darker edges. */
	void SetTorch(float Glow, bool bCalm);
	/** The last light after sunset and mist in the streets (mode ZOMBIES). */
	void SetNight(bool bOn);
	bool IsNight() const { return bNight; }

protected:
	virtual void BeginPlay() override;

	bool bNight = false;
	float LastGlow = 0.f;
	bool bLastCalm = false;

	UPROPERTY(VisibleAnywhere, Category = "Environment")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "Environment")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category = "Environment")
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY(VisibleAnywhere, Category = "Environment")
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY(VisibleAnywhere, Category = "Environment")
	TObjectPtr<UVolumetricCloudComponent> Clouds;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> CloudMaterial;

	UPROPERTY(VisibleAnywhere, Category = "Environment")
	TObjectPtr<UPostProcessComponent> PostProcess;
};
