#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include "TTCarLogic.h"
#include "TTCoreLogic.h"
#include "TTVehicle.generated.h"

class UAudioComponent;
class UBoxComponent;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class ATTPedestrian;
class ATTPlayerCharacter;

UENUM(BlueprintType)
enum class ETTDriveMode : uint8
{
	Parked,   // nobody at the wheel, handbrake on
	Traffic,  // follows lanes, random turns
	Patrol,   // police car cruising like traffic
	Pursuit,  // police car chasing the player
};

/**
 * Everything that drives (TTCarLogic.h): a physics box with four raycast wheels (suspension + clamped tyre forces from
 * TTCoreLogic). The same pawn is used for player driving, civilian traffic and police cars. Something on two wheels stands
 * on four rays as well and only looks as if it leans; the trailer of a truck is a second body that rolls after its hitch.
 */
UCLASS()
class TIMETORCH_API ATTVehicle : public APawn
{
	GENERATED_BODY()

public:
	ATTVehicle();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void UnPossessed() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Starts AI driving along the lane from intersection From to To. */
	void StartLaneDriving(ETTDriveMode Mode, const TTLogic::Node& From, const TTLogic::Node& To);
	void SetDriveMode(ETTDriveMode Mode);
	ETTDriveMode GetDriveMode() const { return DriveMode; }

	/** Kind (TTCar::Id), paint, siren lights and police behaviour. Call right after spawning. LoadPaint: of a trailer. */
	void SetupLook(bool bPolice, const FLinearColor& Paint, int32 InModel = TTCar::Sedan, const FLinearColor& LoadPaint = FLinearColor(0.05f, 0.12f, 0.45f));
	int32 GetModel() const { return Model; }
	const TTCar::Kind& GetKind() const { return TTCar::Of(Model); }
	const FLinearColor& GetPaint() const { return PaintColor; }
	/** On a saddle or in the open the driver is somebody to be seen; the same person is thrown out later. */
	void SetRider(ATTPedestrian* Who);
	ATTPedestrian* GetRider() const { return Rider.Get(); }
	ATTPedestrian* TakeRider();
	/** Its frame on the ground, in which who rides sits. */
	USceneComponent* GetSeat() const;
	/** The front wheels, in degrees to the right. */
	float GetSteer() const { return SteerAngle; }
	/** How far the trailer stands across, in degrees. */
	float GetFold() const;
	/** From the outline of the body, in cm. */
	float DistanceTo(const FVector& Where) const;
	bool IsPolice() const { return bPolice; }

	bool HasAIDriver() const { return bHasAIDriver; }
	void SetHasAIDriver(bool bValue) { bHasAIDriver = bValue; }
	/** Removes the NPC driver (car-jacking); spawns them as a fleeing pedestrian. Returns true if there was one. */
	bool EjectAIDriver(const FVector& ThreatLocation);

	bool HasPlayerDriver() const { return PlayerDriver.IsValid(); }
	ATTPlayerCharacter* GetPlayerDriver() const { return PlayerDriver.Get(); }
	void SetPlayerDriver(ATTPlayerCharacter* Driver);

	FVector GetExitLocation(bool bLeftSide) const;
	float GetForwardSpeed() const;
	float GetSpeedKmh() const { return FMath::Abs(GetForwardSpeed()) * 0.036f; }
	bool IsUpsideDown() const;
	float GetStuckTime() const { return StuckTime; }
	/** Seconds since an AI-driven car last got five metres further. */
	float GetJamTime() const { return JamTime; }

	/** 0 = new, 1 = wreck. Only the looks: dents, scratches and smoke. */
	float GetDamage() const { return Damage; }
	bool WaitsAtLight() const { return bWaitsAtLight; }

	bool bOfficerDeployed = false;

	/** Seconds this car has been on its side / roof. */
	float FlippedTime = 0.f;

protected:
	virtual void BeginPlay() override;

	// Input (player)
	void OnThrottle(const FInputActionValue& Value);
	void OnThrottleReleased(const FInputActionValue& Value);
	void OnSteer(const FInputActionValue& Value);
	void OnSteerReleased(const FInputActionValue& Value);
	void OnHandbrakeStarted(const FInputActionValue& Value);
	void OnHandbrakeReleased(const FInputActionValue& Value);
	void OnInteract(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);

	/** Machines and zombies block cars. Who stands in front of a fast one is hit a moment before, so that the car does not stop as at a post. */
	void RunOver();
	void UpdatePhysics(float DeltaSeconds);
	void UpdateAI(float DeltaSeconds);
	void UpdateCamera(float DeltaSeconds);
	void UpdateSiren(float DeltaSeconds);
	void UpdateEffects(float DeltaSeconds);
	void AddDamage(float Amount);
	void AutoRight(float DeltaSeconds);

	void AdvanceLane();
	void BuildPursuitRoute(const FVector& Target);
	/** Distance to the closest obstacle in the driving direction, or -1. */
	float ProbeObstacle(float Range, bool bIgnorePlayer, AActor** OutObstacle = nullptr) const;
	/** Line of the route that is being driven right now: start, direction and length. */
	void GetRouteLine(FVector& OutStart, FVector& OutDir, float& OutLength) const;
	/** True for something that will not drive on by itself, so waiting behind it makes no sense. */
	bool IsStandingObstacle(const AActor* Other) const;
	void StartPassing(AActor* Obstacle, float Distance);
	/** Whether nothing stands where a long one goes after the crossing. */
	bool HasRoomBehindCrossing() const;
	bool HasLineOfSightTo(const AActor* Target) const;

	UFUNCTION()
	void OnBodyOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UBoxComponent> Body;

	/** Painted body, glass, lamps and trim in one mesh. */
	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UStaticMeshComponent> Shell;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UStaticMeshComponent> LightBar;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UStaticMeshComponent> LightBarLeft;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UStaticMeshComponent> LightBarRight;

	UPROPERTY(VisibleAnywhere, Category = "Vehicle")
	TObjectPtr<UPointLightComponent> SirenLight;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> EngineSound;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SirenSound;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SirenLeftMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SirenRightMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PaintMID;

	float Damage = 0.f;
	float HoodTimer = 0.f;
	/** Stands at (or rolls towards) a red light. */
	bool bWaitsAtLight = false;

	TTLogic::VehicleSpec Spec;
	int32 Model = TTCar::Sedan;
	/** Measures of the body, springs, wheels and trailer of the kind. */
	void FitBody();
	void PlaceWheels(const float (&WheelDrop)[4], float DeltaSeconds);
	void UpdateTrailer(float DeltaSeconds);
	UStaticMeshComponent* AddPart(USceneComponent* Parent, const TCHAR* Mesh, const FVector& Where, double Scale = 1.0);
	UBoxComponent* AddBox(USceneComponent* Parent, const FVector& Middle, const FVector& Half);
	void Drop(TObjectPtr<UBoxComponent>& Box);
	/** What stands higher than the body itself (a load, a rider): only bullets and looks meet it. */
	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> High;
	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> TrailerBody;
	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> TrailerHigh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> TrailerShell;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TrailerWheels;
	/** The second tyres next to those at the back of a truck, and everything else that is only looks. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Extras;
	double TrailerYaw = 0.0;
	FVector LastHitch = FVector::ZeroVector;
	/** How far it leans into the curve (rad), only on two wheels. */
	float Lean = 0.f;
	TWeakObjectPtr<ATTPedestrian> Rider;
	bool bRolls = false;

	FVector WheelLocal[4];
	float LastCompression[4] = {0, 0, 0, 0};
	float WheelSpin[4] = {0, 0, 0, 0};
	/** Where the current model has its axles. */
	float WheelX[3] = {138.f, -138.f, 0.f};
	/** Sideways speed of the sliding rear wheels, cm/s. */
	float RearSlip = 0.f;

	// Driver inputs (player or AI), all in [-1, 1]
	float ThrottleInput = 0.f;
	float SteerInput = 0.f;
	bool bHandbrake = true;
	float SteerAngle = 0.f;

	bool bPolice = false;
	/** Seconds until the next puff of tyre smoke. */
	float SmokeTimer = 0.f;
	float CrashSoundTime = -10.f;
	FLinearColor PaintColor = FLinearColor(0.6f, 0.1f, 0.1f);
	bool bHasAIDriver = false;
	TWeakObjectPtr<ATTPlayerCharacter> PlayerDriver;

	// AI state
	ETTDriveMode DriveMode = ETTDriveMode::Parked;
	TTLogic::Node LaneFrom;
	TTLogic::Node LaneTo;
	int32 NextDir = 0;
	TArray<FVector> Route;
	int32 RouteIndex = 0;
	float RepathTimer = 0.f;
	float StuckTime = 0.f;
	float ReverseTime = 0.f;
	FVector JamAnchor = FVector::ZeroVector;
	float JamTime = 0.f;
	/** Standing car or person that is being driven around, and how long to keep trying. */
	TWeakObjectPtr<AActor> PassObstacle;
	float PassTime = 0.f;
	float CruiseSpeed = 1100.f;
	float SirenPhase = 0.f;

	// Camera: seconds since the player last moved the mouse; after that the camera recentres.
	float CameraFreeLookTime = 10.f;
	float LastHumanHitTime = -10.f;
	/** Roll of the camera after a crash in degrees, and its age. */
	float JoltRoll = 0.f;
	float JoltTime = 10.f;

	void ChooseNextDir();
	void BuildLaneRoute();
	/** Re-derives LaneFrom/LaneTo from the current position and heading (after a pursuit). */
	void ResumeLaneFromHere();
};
