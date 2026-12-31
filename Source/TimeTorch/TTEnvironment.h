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
class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class ATTCityGenerator;

/** Sun, sky, ambient light and fog, all movable so they work with Lumen and no baked lighting. */
UCLASS()
class TIMETORCH_API ATTEnvironment : public AActor
{
	GENERATED_BODY()

public:
	ATTEnvironment();

	/** Removes lights/skies that the loaded map may already contain so there is only one sun. */
	static void RemoveOtherEnvironmentActors(UWorld* World, const AActor* Keep);

	/** Takes over the light, the ground and the weather of the map in use (TTMapLogic.h). The first map stays as the constructor made it. */
	void SetMap(const ATTCityGenerator* InCity);
	virtual void Tick(float DeltaSeconds) override;

	/** Look of slowed time, 0..1: less colour, warm light, darker edges. */
	void SetTorch(float Glow, bool bCalm);
	/** The last light after sunset and mist in the streets (mode ZOMBIES). */
	void SetNight(bool bOn);
	bool IsNight() const { return bNight; }

protected:
	virtual void BeginPlay() override;

	/** Sun, sky and mist. */
	struct FLook
	{
		FRotator Sun = FRotator(-27.f, 38.f, 0.f);
		float Power = 9.f;
		FLinearColor Color = FLinearColor(FColor(255, 226, 190));
		float Sky = 2.3f;
		FLinearColor SkyColor = FLinearColor::White;
		float Fog = 0.011f, Falloff = 0.11f;
		FLinearColor Mist = FLinearColor(0.09f, 0.11f, 0.15f), Glare = FLinearColor(0.40f, 0.31f, 0.21f);
		float Glow = 0.0008f; // how much of the mist shines by itself: light from all sides
	};
	FLook Day;
	/** The colours of the shade and of the light on this map, for the last touch on the picture. */
	FVector4 Cool = FVector4(0.96, 0.99, 1.07, 1.0), Warm = FVector4(1.05, 1.0, 0.94, 1.0);
	void Show(const FLook& Look);
	/** Nothing falls inside the houses around the camera. */
	void KeepRoomsDry(const FVector& Eye);
	/** At night the street lamps closest to the camera light their street. */
	void LightLamps(const FVector& Eye);
	/** The street lamps give light: at night on a map of the night, and dimmer in the mode ZOMBIES. */
	void SwitchLamps();
	/** The Moon and Mars have a sky of their own: without the air of the Earth. */
	void MakeSpaceSky();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SpaceSky;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SpaceLook;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Weather;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Falling;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> LampLights;

	TArray<FVector> Lamps;
	TWeakObjectPtr<const ATTCityGenerator> City;
	float LookAround = 0.f;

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
