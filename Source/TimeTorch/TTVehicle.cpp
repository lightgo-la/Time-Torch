#include "TTVehicle.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "Misc/App.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTHumanBase.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTTrafficManager.h"

namespace
{
	UStaticMeshComponent* MakeVisual(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, UStaticMesh* Mesh, const FVector& Loc, const FVector& Scale, const FRotator& Rot = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* C = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(Mesh);
		C->SetRelativeLocation(Loc);
		C->SetRelativeRotation(Rot);
		C->SetRelativeScale3D(Scale);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		return C;
	}

	struct FModel
	{
		const TCHAR* Mesh;
		float FrontX;
		float RearX;
	};
	/** Wheel positions match Scripts/art/meshes.py. */
	const FModel Models[] = {{TEXT("SM_Sedan"), 138.f, -138.f}, {TEXT("SM_Hatch"), 128.f, -122.f}, {TEXT("SM_SUV"), 138.f, -138.f}, {TEXT("SM_Van"), 138.f, -138.f}, {TEXT("SM_Taxi"), 138.f, -138.f}};
}

ATTVehicle::ATTVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetBoxExtent(FVector(220.f, 95.f, 35.f));
	Body->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetSimulatePhysics(true);
	Body->SetGenerateOverlapEvents(true);
	Body->SetNotifyRigidBodyCollision(true);
	Body->SetCanEverAffectNavigation(false);
	Body->SetUseCCD(true);
	Body->SetHiddenInGame(true);
	SetRootComponent(Body);

	// Art has its origin on the ground; at rest the ground is 70 cm below the centre of the body box.
	Shell = MakeVisual(this, Body, TEXT("Shell"), nullptr, FVector(0, 0, -70), FVector(1.f));

	// FL, FR, RL, RR (X forward, Y right)
	WheelLocal[0] = FVector(Spec.HalfWheelBase, -Spec.HalfTrack, Spec.AttachZ);
	WheelLocal[1] = FVector(Spec.HalfWheelBase, Spec.HalfTrack, Spec.AttachZ);
	WheelLocal[2] = FVector(-Spec.HalfWheelBase, -Spec.HalfTrack, Spec.AttachZ);
	WheelLocal[3] = FVector(-Spec.HalfWheelBase, Spec.HalfTrack, Spec.AttachZ);
	const TCHAR* WheelNames[4] = {TEXT("WheelFL"), TEXT("WheelFR"), TEXT("WheelRL"), TEXT("WheelRR")};
	for (int32 I = 0; I < 4; ++I)
	{
		const FVector Loc = WheelLocal[I] - FVector(0, 0, Spec.RestLength * 0.6f);
		Wheels.Add(MakeVisual(this, Body, WheelNames[I], nullptr, Loc, FVector(1.f)));
	}

	LightBar = MakeVisual(this, Shell, TEXT("LightBar"), nullptr, FVector(-12, 0, 143), FVector(1.f));
	LightBarLeft = MakeVisual(this, LightBar, TEXT("LightBarL"), nullptr, FVector(0, -33, 8), FVector(0.17f, 0.42f, 0.09f));
	LightBarRight = MakeVisual(this, LightBar, TEXT("LightBarR"), nullptr, FVector(0, 33, 8), FVector(0.17f, 0.42f, 0.09f));
	for (UStaticMeshComponent* Part : {LightBar.Get(), LightBarLeft.Get(), LightBarRight.Get()})
	{
		Part->SetVisibility(false);
	}

	SirenLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("SirenLight"));
	SirenLight->SetupAttachment(Body);
	SirenLight->SetRelativeLocation(FVector(-25, 0, 130));
	SirenLight->SetIntensity(0.f);
	SirenLight->SetAttenuationRadius(1400.f);
	SirenLight->SetCastShadows(false);
	SirenLight->SetVisibility(false);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Body);
	CameraBoom->SetRelativeLocation(FVector(0, 0, 110));
	CameraBoom->TargetArmLength = 720.f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;
	CameraBoom->bDoCollisionTest = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;
}

void ATTVehicle::BeginPlay()
{
	Super::BeginPlay();
	Body->SetMassOverrideInKg(NAME_None, static_cast<float>(Spec.MassKg), true);
	Body->SetCenterOfMass(FVector(0.f, 0.f, -25.f));
	Body->SetLinearDamping(0.05f);
	Body->SetAngularDamping(0.6f);
	Body->OnComponentBeginOverlap.AddDynamic(this, &ATTVehicle::OnBodyOverlap);
	Body->OnComponentHit.AddDynamic(this, &ATTVehicle::OnBodyHit);

	for (UStaticMeshComponent* W : Wheels)
	{
		W->SetStaticMesh(TTArt::Mesh(TEXT("SM_Wheel"), TT::CylinderPath()));
	}
	LightBar->SetStaticMesh(TTArt::Mesh(TEXT("SM_LightBar")));
	LightBarLeft->SetStaticMesh(TTArt::Mesh(TEXT("SM_Box")));
	LightBarRight->SetStaticMesh(TTArt::Mesh(TEXT("SM_Box")));
	SirenLeftMID = TTArt::Tint(LightBarLeft, 0, FLinearColor(0.3f, 0.f, 0.f));
	SirenRightMID = TTArt::Tint(LightBarRight, 0, FLinearColor(0.f, 0.f, 0.3f));
	SetupLook(bPolice, PaintColor);
}

void ATTVehicle::SetupLook(bool bInPolice, const FLinearColor& InPaint)
{
	bPolice = bInPolice;
	PaintColor = bPolice ? FLinearColor(0.82f, 0.83f, 0.85f) : InPaint;
	CruiseSpeed = bPolice ? 1000.f : FMath::FRandRange(950.f, 1250.f);
	for (UStaticMeshComponent* Part : {LightBar.Get(), LightBarLeft.Get(), LightBarRight.Get()})
	{
		Part->SetVisibility(bPolice);
	}

	// Sedans are the most common; every eighth car is a taxi.
	static const int32 Mix[] = {0, 0, 0, 1, 1, 2, 2, 3};
	const int32 Pick = bPolice ? 0 : (FMath::RandRange(0, 7) == 0 ? 4 : Mix[FMath::RandRange(0, 7)]);
	const FModel& Model = Models[Pick];
	Shell->EmptyOverrideMaterials();
	Shell->SetStaticMesh(TTArt::Mesh(Model.Mesh));
	PaintMID = TTArt::Tint(Shell, 0, Pick == 4 ? FLinearColor(0.95f, 0.55f, 0.02f) : PaintColor);
	if (PaintMID && bPolice)
	{
		PaintMID->SetVectorParameterValue(TEXT("Color2"), FLinearColor(0.01f, 0.03f, 0.13f));
		PaintMID->SetScalarParameterValue(TEXT("Livery"), 1.f);
	}
	// The suspension keeps its own wheel base; only the look follows the model.
	WheelX[0] = Model.FrontX;
	WheelX[1] = Model.RearX;
}

// ---------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------

void ATTVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	ATTPlayerController* PC = Cast<ATTPlayerController>(GetController());
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!PC || !Input)
	{
		UE_LOG(LogTimeTorch, Warning, TEXT("Vehicle input needs ATTPlayerController and EnhancedInputComponent."));
		return;
	}
	PC->EnsureInput();
	Input->BindAction(PC->ThrottleAction, ETriggerEvent::Triggered, this, &ATTVehicle::OnThrottle);
	Input->BindAction(PC->ThrottleAction, ETriggerEvent::Completed, this, &ATTVehicle::OnThrottleReleased);
	Input->BindAction(PC->SteerAction, ETriggerEvent::Triggered, this, &ATTVehicle::OnSteer);
	Input->BindAction(PC->SteerAction, ETriggerEvent::Completed, this, &ATTVehicle::OnSteerReleased);
	Input->BindAction(PC->HandbrakeAction, ETriggerEvent::Started, this, &ATTVehicle::OnHandbrakeStarted);
	Input->BindAction(PC->HandbrakeAction, ETriggerEvent::Completed, this, &ATTVehicle::OnHandbrakeReleased);
	Input->BindAction(PC->InteractAction, ETriggerEvent::Started, this, &ATTVehicle::OnInteract);
	Input->BindAction(PC->LookAction, ETriggerEvent::Triggered, this, &ATTVehicle::OnLook);
	Input->BindAction(PC->LookStickAction, ETriggerEvent::Triggered, this, &ATTVehicle::OnLookStick);
	bHandbrake = false;
}

void ATTVehicle::OnThrottle(const FInputActionValue& Value) { ThrottleInput = FMath::Clamp(Value.Get<float>(), -1.f, 1.f); }
void ATTVehicle::OnThrottleReleased(const FInputActionValue& Value) { ThrottleInput = 0.f; }
void ATTVehicle::OnSteer(const FInputActionValue& Value) { SteerInput = FMath::Clamp(Value.Get<float>(), -1.f, 1.f); }
void ATTVehicle::OnSteerReleased(const FInputActionValue& Value) { SteerInput = 0.f; }
void ATTVehicle::OnHandbrakeStarted(const FInputActionValue& Value) { bHandbrake = true; }
void ATTVehicle::OnHandbrakeReleased(const FInputActionValue& Value) { bHandbrake = false; }

void ATTVehicle::OnInteract(const FInputActionValue& Value)
{
	if (ATTPlayerCharacter* Driver = PlayerDriver.Get())
	{
		Driver->ExitVehicle();
	}
}

void ATTVehicle::OnLook(const FInputActionValue& Value)
{
	if (ATTPlayerController* PC = Cast<ATTPlayerController>(GetController()))
	{
		const FVector2D V = Value.Get<FVector2D>();
		if (!V.IsNearlyZero())
		{
			PC->ApplyLook(V.X * PC->MouseSensitivity, V.Y * PC->MouseSensitivity);
			CameraFreeLookTime = 0.f;
		}
	}
}

void ATTVehicle::OnLookStick(const FInputActionValue& Value)
{
	if (ATTPlayerController* PC = Cast<ATTPlayerController>(GetController()))
	{
		const FVector2D V = Value.Get<FVector2D>();
		const float Dt = static_cast<float>(FApp::GetDeltaTime()); // not slowed down by the torch
		PC->ApplyLook(V.X * PC->StickLookRate * Dt, V.Y * PC->StickLookRate * Dt);
		CameraFreeLookTime = 0.f;
	}
}

void ATTVehicle::UnPossessed()
{
	Super::UnPossessed();
	ThrottleInput = 0.f;
	SteerInput = 0.f;
	bHandbrake = true;
}

void ATTVehicle::SetPlayerDriver(ATTPlayerCharacter* Driver)
{
	PlayerDriver = Driver;
	if (Driver)
	{
		bHasAIDriver = false;
		DriveMode = ETTDriveMode::Parked;
		CameraFreeLookTime = 10.f;
	}
}

bool ATTVehicle::EjectAIDriver(const FVector& ThreatLocation)
{
	if (!bHasAIDriver)
	{
		return false;
	}
	bHasAIDriver = false;
	DriveMode = ETTDriveMode::Parked;
	ThrottleInput = 0.f;
	SteerInput = 0.f;
	bHandbrake = true;
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		if (GM->Traffic)
		{
			GM->Traffic->SpawnEjectedDriver(this, ThreatLocation);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------------------------

void ATTVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (DeltaSeconds <= 0.f)
	{
		return;
	}
	UpdateAI(DeltaSeconds);
	RunOver();
	UpdatePhysics(DeltaSeconds);
	AutoRight(DeltaSeconds);
	UpdateSiren(DeltaSeconds);
	UpdateEffects(DeltaSeconds);
	if (IsPlayerControlled())
	{
		UpdateCamera(DeltaSeconds);
	}
}

float ATTVehicle::GetForwardSpeed() const
{
	return FVector::DotProduct(Body->GetPhysicsLinearVelocity(), GetActorForwardVector());
}

bool ATTVehicle::IsUpsideDown() const
{
	return GetActorUpVector().Z < 0.35f;
}

FVector ATTVehicle::GetExitLocation(bool bLeftSide) const
{
	const FVector Right = GetActorRightVector();
	FVector Loc = GetActorLocation() + Right * (bLeftSide ? -200.f : 200.f);
	Loc.Z = GetActorLocation().Z + 40.f;
	return Loc;
}

void ATTVehicle::RunOver()
{
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const float Speed = static_cast<float>(Velocity.Size2D());
	if (!PlayerDriver.IsValid() || Speed < 400.f)
	{
		return;
	}
	TArray<FOverlapResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTRunOver), false, this);
	const FVector Ahead = Velocity * 0.06f + Velocity.GetSafeNormal() * 20.f;
	GetWorld()->OverlapMultiByObjectType(Hits, GetActorLocation() + Ahead, GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Body->GetScaledBoxExtent()), Params);
	for (const FOverlapResult& H : Hits)
	{
		ATTRobber* Who = Cast<ATTRobber>(H.GetActor());
		// Who was thrown up already is not hit again before landing.
		if (Who && !Who->IsDead() && !Who->GetCharacterMovement()->IsFalling())
		{
			Who->HitByVehicle(this, Speed);
		}
	}
}

void ATTVehicle::UpdatePhysics(float DeltaSeconds)
{
	if (!Body->IsSimulatingPhysics())
	{
		return;
	}
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTWheel), false, this);
	if (ATTPlayerCharacter* Driver = PlayerDriver.Get())
	{
		Params.AddIgnoredActor(Driver);
	}
	const FCollisionObjectQueryParams Ground = TT::GroundObjects();
	const float RayLength = static_cast<float>(Spec.RestLength + Spec.WheelRadius);

	// The engine divides a long frame into several steps (DefaultEngine.ini), but takes forces only once per frame. The springs are
	// too stiff for that, so the same steps are calculated here in advance and the mean force is handed over. From 30 frames per
	// second on it is one step.
	const UPhysicsSettings* Physics = UPhysicsSettings::Get();
	const float Simulated = FMath::Min(DeltaSeconds, Physics->MaxSubsteps * Physics->MaxSubstepDeltaTime);
	const int32 Steps = FMath::Clamp(FMath::CeilToInt32(Simulated / Physics->MaxSubstepDeltaTime), 1, Physics->MaxSubsteps);
	const float Step = Steps > 1 ? Simulated / Steps : DeltaSeconds;

	const double Mass = FMath::Max(1.f, Body->GetMass());
	const FVector Inertia = Body->GetInertiaTensor().ComponentMax(FVector(1.0));
	const FVector Gravity(0.0, 0.0, World->GetGravityZ());
	const FVector CenterLocal = Body->GetComponentTransform().InverseTransformPositionNoScale(Body->GetCenterOfMass());
	FVector Center = Body->GetCenterOfMass();
	FQuat Rotation = Body->GetComponentQuat();
	FVector Vel = Body->GetPhysicsLinearVelocity();
	FVector Spin = Body->GetPhysicsAngularVelocityInRadians();
	FVector ForceSum = FVector::ZeroVector, TorqueSum = FVector::ZeroVector;
	float WheelDrop[4];
	RearSlip = 0.f;

	for (int32 K = 0; K < Steps; ++K)
	{
		const FTransform T(Rotation, Center - Rotation.RotateVector(CenterLocal));
		const FVector Up = T.GetUnitAxis(EAxis::Z);
		const FVector Fwd = T.GetUnitAxis(EAxis::X);
		const float FwdSpeed = FVector::DotProduct(Vel, Fwd);

		const float TargetSteer = SteerInput * static_cast<float>(TTLogic::MaxSteerDeg(FMath::Abs(FwdSpeed)));
		SteerAngle = FMath::FInterpTo(SteerAngle, TargetSteer, Step, 8.f);

		double Drive = 0.0, Brake = 0.0;
		TTLogic::LongitudinalIntent(Spec, ThrottleInput, FwdSpeed, Drive, Brake);
		if (bHandbrake && FMath::Abs(ThrottleInput) < 0.05f)
		{
			// Parked or handbrake only: hold the car.
			Brake = FMath::Max(Brake, Spec.BrakeAccel * Spec.MassKg * 0.5);
		}

		FHitResult Hits[4];
		bool bHit[4];
		int32 Grounded = 0;
		for (int32 I = 0; I < 4; ++I)
		{
			const FVector Attach = T.TransformPosition(WheelLocal[I]);
			bHit[I] = World->LineTraceSingleByObjectType(Hits[I], Attach, Attach - Up * RayLength, Ground, Params);
			Grounded += bHit[I] ? 1 : 0;
		}

		// Aerodynamic drag.
		FVector Force = -Vel * Vel.Size() * static_cast<float>(Spec.DragCoef);
		FVector Torque = FVector::ZeroVector;
		for (int32 I = 0; I < 4; ++I)
		{
			const bool bFront = I < 2;
			const FVector Attach = T.TransformPosition(WheelLocal[I]);
			float Compression = 0.f;
			WheelDrop[I] = static_cast<float>(Spec.RestLength);
			if (bHit[I])
			{
				Compression = RayLength - Hits[I].Distance;
				WheelDrop[I] = Hits[I].Distance - static_cast<float>(Spec.WheelRadius);
				const float CompressionVel = (Compression - LastCompression[I]) / Step;
				const float Spring = static_cast<float>(TTLogic::SuspensionForce(Compression, CompressionVel, Spec.SpringK, Spec.DamperC));
				const FVector Normal = Hits[I].ImpactNormal;

				FVector WheelFwd = bFront ? Fwd.RotateAngleAxis(SteerAngle, Up) : Fwd;
				WheelFwd = FVector::VectorPlaneProject(WheelFwd, Normal).GetSafeNormal();
				const FVector WheelRight = FVector::CrossProduct(Normal, WheelFwd);
				const FVector PointVel = Vel + FVector::CrossProduct(Spin, Hits[I].ImpactPoint - Center);

				if (!bFront)
				{
					RearSlip = FMath::Max(RearSlip, static_cast<float>(FMath::Abs(FVector::DotProduct(PointVel, WheelRight))));
				}
				const bool bRearHandbrake = bHandbrake && !bFront && FMath::Abs(FwdSpeed) > 100.f;
				TTLogic::TireInput In;
				In.VLong = FVector::DotProduct(PointVel, WheelFwd);
				In.VLat = FVector::DotProduct(PointVel, WheelRight);
				In.NormalLoad = Spring;
				In.Drive = Drive / Grounded;
				In.Brake = Brake / Grounded + (bRearHandbrake ? Spec.HandbrakeAccel * Spec.MassKg * 0.5 : 0.0);
				In.Grip = Spec.Grip * (bRearHandbrake ? Spec.HandbrakeGripScale : 1.0);
				In.Mu = Spec.Mu;
				In.WheelMass = Spec.MassKg / 4.0;
				const TTLogic::TireForce Tire = TTLogic::ComputeTire(In);

				const FVector WheelForce = Normal * Spring + WheelFwd * static_cast<float>(Tire.Long) + WheelRight * static_cast<float>(Tire.Lat);
				Force += WheelForce;
				Torque += FVector::CrossProduct(Attach - Center, WheelForce);
			}
			LastCompression[I] = Compression;
			WheelSpin[I] = FMath::Fmod(WheelSpin[I] + (bHandbrake && !bFront ? 0.f : FMath::RadiansToDegrees(FwdSpeed * Step / static_cast<float>(Spec.WheelRadius))), 360.f);
		}
		ForceSum += Force;
		TorqueSum += Torque;

		if (K + 1 < Steps)
		{
			// Where the body will be at the next step.
			Vel = (Vel + (Force / Mass + Gravity) * Step) * (1.0 - Body->GetLinearDamping() * Step);
			Spin = (Spin + Rotation.RotateVector(Rotation.UnrotateVector(Torque) / Inertia) * Step) * (1.0 - Body->GetAngularDamping() * Step);
			Center += Vel * Step;
			const double Turned = Spin.Size() * Step;
			if (Turned > UE_SMALL_NUMBER)
			{
				Rotation = (FQuat(Spin.GetSafeNormal(), Turned) * Rotation).GetNormalized();
			}
		}
	}
	Body->AddForce(ForceSum / Steps);
	Body->AddTorqueInRadians(TorqueSum / Steps);

	for (int32 I = 0; I < 4; ++I)
	{
		if (Wheels.IsValidIndex(I) && Wheels[I])
		{
			const bool bFront = I < 2;
			const bool bLeft = I % 2 == 0;
			// The rim faces outside: wheels on the left are turned around and then roll the other way.
			const FQuat Roll = FRotator(bLeft ? WheelSpin[I] : -WheelSpin[I], 0.f, 0.f).Quaternion();
			const FQuat Turn = FRotator(0.f, (bFront ? SteerAngle : 0.f) + (bLeft ? 180.f : 0.f), 0.f).Quaternion();
			Wheels[I]->SetRelativeLocationAndRotation(FVector(WheelX[bFront ? 0 : 1], bLeft ? -80.f : 80.f, WheelLocal[I].Z - WheelDrop[I]), Turn * Roll);
		}
	}
}

void ATTVehicle::AutoRight(float DeltaSeconds)
{
	if (IsUpsideDown())
	{
		FlippedTime += DeltaSeconds;
	}
	else
	{
		FlippedTime = 0.f;
	}
	// The player's car flips back on its wheels after a short wait (AI cars are recycled instead).
	if (FlippedTime > 2.5f && PlayerDriver.IsValid() && Body->GetPhysicsLinearVelocity().Size() < 300.f)
	{
		const FVector Loc = GetActorLocation() + FVector(0.f, 0.f, 120.f);
		SetActorLocationAndRotation(Loc, FRotator(0.f, GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		FlippedTime = 0.f;
	}
}

void ATTVehicle::UpdateCamera(float DeltaSeconds)
{
	CameraFreeLookTime += DeltaSeconds;
	// A wider view at speed, a jolt after a crash; neither with calm effects.
	const ATTEffects* FX = ATTEffects::Get(this);
	const bool bCalm = FX && FX->IsCalm();
	JoltTime += DeltaSeconds;
	const float View = bCalm ? 90.f : 90.f + 13.f * FMath::Clamp((FMath::Abs(GetForwardSpeed()) - 800.f) / 2700.f, 0.f, 1.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, View, DeltaSeconds, 3.f));
	Camera->SetRelativeRotation(FRotator(0.f, 0.f, bCalm ? 0.f : JoltRoll * FMath::Exp(-JoltTime * 6.f) * FMath::Cos(JoltTime * 28.f)));
	AController* C = GetController();
	if (!C || CameraFreeLookTime < 1.5f)
	{
		return;
	}
	// Recentre behind the car once the player stops looking around.
	const float Speed = GetForwardSpeed();
	if (FMath::Abs(Speed) < 150.f)
	{
		return;
	}
	const float CarYaw = GetActorRotation().Yaw + (Speed < 0.f ? 180.f : 0.f);
	const FRotator Current = C->GetControlRotation();
	const FRotator Desired(-12.f, CarYaw, 0.f);
	C->SetControlRotation(FMath::RInterpTo(Current, Desired, DeltaSeconds, 2.5f));
}

void ATTVehicle::UpdateSiren(float DeltaSeconds)
{
	if (!bPolice)
	{
		return;
	}
	const bool bActive = DriveMode == ETTDriveMode::Pursuit && (bHasAIDriver || PlayerDriver.IsValid());
	if (!bActive)
	{
		if (SirenLight->IsVisible())
		{
			SirenLight->SetVisibility(false);
			if (SirenLeftMID) SirenLeftMID->SetVectorParameterValue(TT::ColorParam(), FLinearColor(0.3f, 0.f, 0.f));
			if (SirenRightMID) SirenRightMID->SetVectorParameterValue(TT::ColorParam(), FLinearColor(0.f, 0.f, 0.3f));
		}
		return;
	}
	const bool bWasRed = FMath::Fmod(SirenPhase, 0.5f) < 0.25f;
	const ATTEffects* FX = ATTEffects::Get(this);
	if (!FX || !FX->IsCalm())
	{
		SirenPhase += DeltaSeconds; // with calm effects the light stays on one colour
	}
	const bool bRed = FMath::Fmod(SirenPhase, 0.5f) < 0.25f;
	if (bRed == bWasRed && SirenLight->IsVisible())
	{
		return;
	}
	SirenLight->SetVisibility(true);
	SirenLight->SetIntensity(9000.f);
	SirenLight->SetLightColor(bRed ? FLinearColor(1.f, 0.05f, 0.05f) : FLinearColor(0.1f, 0.2f, 1.f));
	if (SirenLeftMID) SirenLeftMID->SetVectorParameterValue(TT::ColorParam(), bRed ? FLinearColor(4.f, 0.1f, 0.1f) : FLinearColor(0.2f, 0.f, 0.f));
	if (SirenRightMID) SirenRightMID->SetVectorParameterValue(TT::ColorParam(), bRed ? FLinearColor(0.f, 0.f, 0.2f) : FLinearColor(0.2f, 0.4f, 4.f));
}

void ATTVehicle::UpdateEffects(float DeltaSeconds)
{
	ATTEffects* FX = ATTEffects::Get(this);
	if (!FX)
	{
		return;
	}
	const bool bPlayer = PlayerDriver.IsValid();
	const float Speed = GetSpeedKmh();
	const float Throttle = FMath::Abs(ThrottleInput);
	// Only the player's own engine is audible; the city loop covers the traffic.
	if (bPlayer && !EngineSound)
	{
		if (USoundBase* Loop = ATTEffects::Sound(TEXT("S_Engine")))
		{
			EngineSound = UGameplayStatics::SpawnSoundAttached(Loop, Body, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 0.f);
		}
	}
	if (EngineSound)
	{
		if (!bPlayer)
		{
			EngineSound->Stop();
			EngineSound->DestroyComponent();
			EngineSound = nullptr;
		}
		else
		{
			// Four gears: the pitch climbs and drops back at every shift.
			const float Gear = FMath::Frac(FMath::Min(Speed, 159.f) / 40.f);
			EngineSound->SetPitchMultiplier(0.7f + Gear * 0.65f + FMath::Min(Speed / 400.f, 0.4f));
			EngineSound->SetVolumeMultiplier(0.28f + 0.22f * Throttle);
		}
	}
	const bool bSiren = bPolice && SirenLight->IsVisible();
	if (bSiren && !SirenSound)
	{
		if (USoundBase* Loop = ATTEffects::Sound(TEXT("S_Siren")))
		{
			SirenSound = UGameplayStatics::SpawnSoundAttached(Loop, Body, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 0.4f, 1.f, FMath::FRand(), FX->GetAttenuation());
		}
	}
	else if (!bSiren && SirenSound)
	{
		SirenSound->Stop();
		SirenSound->DestroyComponent();
		SirenSound = nullptr;
	}

	// A battered engine smokes. The car keeps driving: there is no getting stranded.
	HoodTimer -= DeltaSeconds;
	if (Damage > 0.55f && HoodTimer <= 0.f)
	{
		HoodTimer = FMath::Lerp(0.32f, 0.12f, (Damage - 0.55f) / 0.45f);
		FX->Smoke(GetActorTransform().TransformPosition(FVector(165.f, 0.f, 45.f)), Body->GetPhysicsLinearVelocity() * 0.35f + FVector(0.f, 0.f, 120.f), 20.f + 22.f * Damage, 1.5f, 0.2f + 0.2f * Damage);
	}

	SmokeTimer -= DeltaSeconds;
	if (SmokeTimer <= 0.f && RearSlip > 420.f && Wheels.Num() == 4)
	{
		SmokeTimer = 0.05f;
		const FVector Drift = Body->GetPhysicsLinearVelocity() * 0.15f + FVector(0.f, 0.f, 40.f);
		for (int32 I = 2; I < 4; ++I)
		{
			FX->Smoke(Wheels[I]->GetComponentLocation() - FVector(0.f, 0.f, 25.f), Drift, 24.f, 1.1f, 0.28f);
		}
		if (bPlayer && GetWorld()->GetTimeSeconds() - CrashSoundTime > 0.5f)
		{
			CrashSoundTime = GetWorld()->GetTimeSeconds();
			FX->Play(TEXT("S_Skid"), GetActorLocation(), 0.4f);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// AI driving
// ---------------------------------------------------------------------------------------------

void ATTVehicle::StartLaneDriving(ETTDriveMode Mode, const TTLogic::Node& From, const TTLogic::Node& To)
{
	DriveMode = Mode;
	bHasAIDriver = true;
	bHandbrake = false;
	LaneFrom = From;
	LaneTo = To;
	ChooseNextDir();
	BuildLaneRoute();
}

void ATTVehicle::SetDriveMode(ETTDriveMode Mode)
{
	if (Mode == DriveMode)
	{
		return;
	}
	const bool bWasPursuit = DriveMode == ETTDriveMode::Pursuit;
	DriveMode = Mode;
	Route.Reset();
	RouteIndex = 0;
	RepathTimer = 0.f;
	if ((Mode == ETTDriveMode::Traffic || Mode == ETTDriveMode::Patrol) && bWasPursuit)
	{
		ResumeLaneFromHere();
	}
	else if (Mode == ETTDriveMode::Traffic || Mode == ETTDriveMode::Patrol)
	{
		BuildLaneRoute();
	}
}

void ATTVehicle::ChooseNextDir()
{
	const int32 InDir = TTLogic::DirBetween(LaneFrom, LaneTo);
	const std::vector<int> Exits = TTLogic::ValidExits(LaneTo, InDir < 0 ? 0 : InDir);
	// Prefer going straight half of the time so traffic spreads through the city.
	for (int Dir : Exits)
	{
		if (Dir == InDir && FMath::FRand() < 0.5f)
		{
			NextDir = Dir;
			return;
		}
	}
	NextDir = Exits[FMath::RandRange(0, static_cast<int32>(Exits.size()) - 1)];
}

void ATTVehicle::BuildLaneRoute()
{
	const double Z = GetActorLocation().Z;
	Route.Reset();
	Route.Add(TT::ToVector(TTLogic::EntryPoint(LaneFrom, LaneTo), Z));
	Route.Add(TT::ToVector(TTLogic::ExitPoint(LaneTo, NextDir), Z));
	RouteIndex = 0;
}

void ATTVehicle::AdvanceLane()
{
	const TTLogic::Node NewTo = TTLogic::Step(LaneTo, NextDir);
	if (TTLogic::HasStreet(LaneTo, NextDir))
	{
		LaneFrom = LaneTo;
		LaneTo = NewTo;
	}
	else
	{
		std::swap(LaneFrom, LaneTo);
	}
	ChooseNextDir();
	BuildLaneRoute();
}

void ATTVehicle::ResumeLaneFromHere()
{
	const FVector Fwd = GetActorForwardVector();
	int32 Heading = 0;
	float Best = -2.f;
	for (int32 D = 0; D < 4; ++D)
	{
		const float Dot = FVector::DotProduct(Fwd, TT::ToVector(TTLogic::DirVec(D)));
		if (Dot > Best)
		{
			Best = Dot;
			Heading = D;
		}
	}
	TTLogic::Node Ahead = TTLogic::NearestNode(TT::ToVec2(GetActorLocation() + Fwd * (TTLogic::Pitch * 0.5)));
	TTLogic::Node Behind = TTLogic::Step(Ahead, TTLogic::Opposite(Heading));
	if (!TTLogic::HasStreet(Ahead, TTLogic::Opposite(Heading)))
	{
		for (int32 D = 0; D < 4; ++D)
		{
			if (TTLogic::HasStreet(Ahead, D))
			{
				Behind = TTLogic::Step(Ahead, D);
				break;
			}
		}
	}
	LaneFrom = Behind;
	LaneTo = Ahead;
	ChooseNextDir();
	BuildLaneRoute();
}

void ATTVehicle::BuildPursuitRoute(const FVector& Target)
{
	const FVector Pos = GetActorLocation();
	const TTLogic::Node Start = TTLogic::NearestNode(TT::ToVec2(Pos + GetActorForwardVector() * (TTLogic::Pitch * 0.4)));
	const TTLogic::Node Goal = TTLogic::NearestNode(TT::ToVec2(Target));
	Route.Reset();
	for (const TTLogic::Vec2& W : TTLogic::RouteWaypoints(Start, Goal))
	{
		Route.Add(TT::ToVector(W, Pos.Z));
	}
	Route.Add(FVector(Target.X, Target.Y, Pos.Z));
	RouteIndex = 0;
}

bool ATTVehicle::HasLineOfSightTo(const AActor* Target) const
{
	if (!Target)
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCarSight), false, this);
	Params.AddIgnoredActor(Target);
	return !GetWorld()->LineTraceSingleByObjectType(Hit, GetActorLocation() + FVector(0, 0, 80), Target->GetActorLocation() + FVector(0, 0, 40),
		TT::StaticObjects(), Params);
}

void ATTVehicle::GetRouteLine(FVector& OutStart, FVector& OutDir, float& OutLength) const
{
	const FVector End = Route[RouteIndex];
	OutStart = RouteIndex > 0 ? Route[RouteIndex - 1] : TT::ToVector(TTLogic::ExitPoint(LaneFrom, FMath::Max(0, TTLogic::DirBetween(LaneFrom, LaneTo))), End.Z);
	OutDir = (End - OutStart).GetSafeNormal2D();
	OutLength = FVector::Dist2D(OutStart, End);
}

bool ATTVehicle::IsStandingObstacle(const AActor* Other) const
{
	if (const ATTVehicle* Car = Cast<ATTVehicle>(Other))
	{
		// A car with a driver normally moves on (queue, crossing); after a while it counts as a wreck.
		return Car->GetVelocity().Size() < 60.f && (!Car->bHasAIDriver || Car->JamTime > 15.f);
	}
	if (Cast<ATTPlayerCharacter>(Other))
	{
		return Other->GetVelocity().Size() < 60.f && JamTime > 6.f;
	}
	return false;
}

void ATTVehicle::StartPassing(AActor* Obstacle, float Distance)
{
	PassObstacle = Obstacle;
	PassTime = 14.f;
	if (Distance < 700.f)
	{
		// Too close to steer around it: back off first.
		ReverseTime = 1.4f;
	}
}

float ATTVehicle::ProbeObstacle(float Range, bool bIgnorePlayer, AActor** OutObstacle) const
{
	const FVector Fwd = GetActorForwardVector();
	const FVector Start = GetActorLocation() + Fwd * 240.f + FVector(0, 0, 20);
	const FVector End = Start + Fwd * Range;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCarProbe), false, this);
	APawn* PlayerPawn = nullptr;
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		PlayerPawn = GM->GetPlayerPawn();
	}
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, TT::TrafficObstacleObjects(), FCollisionShape::MakeSphere(100.f), Params);
	float Closest = -1.f;
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Other = Hit.GetActor();
		if (!Other || Other == this)
		{
			continue;
		}
		if (bIgnorePlayer && PlayerPawn && Other == PlayerPawn)
		{
			continue;
		}
		if (const ATTHumanBase* Human = Cast<ATTHumanBase>(Other))
		{
			if (Human->IsDead() || Human->IsHidden())
			{
				continue;
			}
		}
		if (const ATTVehicle* Car = Cast<ATTVehicle>(Other))
		{
			const FVector OtherVel = Car->GetVelocity();
			const float Along = FVector::DotProduct(OtherVel.GetSafeNormal(), Fwd);
			// Cross traffic or oncoming cars in their own lane: ignore unless very close (prevents deadlocks).
			if (OtherVel.Size() > 150.f && Along < 0.5f && Hit.Distance > 450.f)
			{
				continue;
			}
		}
		if (Other == PassObstacle.Get() && Other->IsA<ATTVehicle>())
		{
			continue;
		}
		if (Closest < 0.f || Hit.Distance < Closest)
		{
			Closest = Hit.Distance;
			if (OutObstacle)
			{
				*OutObstacle = Hit.GetActor();
			}
		}
	}
	return Closest;
}

void ATTVehicle::UpdateAI(float DeltaSeconds)
{
	if (IsPlayerControlled() || PlayerDriver.IsValid())
	{
		return;
	}
	if (!bHasAIDriver || DriveMode == ETTDriveMode::Parked)
	{
		ThrottleInput = 0.f;
		SteerInput = 0.f;
		bHandbrake = true;
		return;
	}
	bHandbrake = false;

	const FVector Pos = GetActorLocation();
	const FVector Fwd = GetActorForwardVector();
	const float Speed = GetForwardSpeed();
	float TargetSpeed = CruiseSpeed;
	FVector Target = Pos + Fwd * 1000.f;

	ATTGameMode* GM = ATTGameMode::Get(this);
	APawn* PlayerPawn = GM ? GM->GetPlayerPawn() : nullptr;

	if (DriveMode == ETTDriveMode::Pursuit && PlayerPawn)
	{
		const FVector PlayerLoc = PlayerPawn->GetActorLocation();
		const float Dist = FVector::Dist2D(Pos, PlayerLoc);
		RepathTimer -= DeltaSeconds;
		if (Dist < 3200.f && HasLineOfSightTo(PlayerPawn))
		{
			Target = PlayerLoc;
			const bool bPlayerOnFoot = Cast<ATTVehicle>(PlayerPawn) == nullptr;
			const float StopDist = bPlayerOnFoot ? 700.f : 300.f;
			TargetSpeed = FMath::Clamp((Dist - StopDist) * 1.2f, 0.f, 2600.f);
			RepathTimer = 0.f;
		}
		else
		{
			if (RepathTimer <= 0.f || !Route.IsValidIndex(RouteIndex))
			{
				BuildPursuitRoute(PlayerLoc);
				RepathTimer = 1.5f;
			}
			while (Route.IsValidIndex(RouteIndex) && FVector::Dist2D(Pos, Route[RouteIndex]) < 450.f)
			{
				++RouteIndex;
			}
			Target = Route.IsValidIndex(RouteIndex) ? Route[RouteIndex] : PlayerLoc;
			TargetSpeed = 2200.f;
			if (Route.IsValidIndex(RouteIndex + 1))
			{
				const FVector A = (Route[RouteIndex] - Pos).GetSafeNormal2D();
				const FVector B = (Route[RouteIndex + 1] - Route[RouteIndex]).GetSafeNormal2D();
				if (FVector::DotProduct(A, B) < 0.7f && FVector::Dist2D(Pos, Route[RouteIndex]) < 2200.f)
				{
					TargetSpeed = 850.f;
				}
			}
		}
	}
	else
	{
		if (DriveMode == ETTDriveMode::Pursuit)
		{
			// No player to chase (respawning): just cruise.
			SetDriveMode(bPolice ? ETTDriveMode::Patrol : ETTDriveMode::Traffic);
		}
		if (!Route.IsValidIndex(RouteIndex))
		{
			AdvanceLane();
		}
		FVector LineStart, LineDir;
		float LineLength = 0.f;
		GetRouteLine(LineStart, LineDir, LineLength);
		// Reached: close to the point, or level with it while driving around something.
		const float Left = LineLength - static_cast<float>(FVector::DotProduct(Pos - LineStart, LineDir));
		if (FVector::Dist2D(Pos, Route[RouteIndex]) < 420.f || (PassObstacle.IsValid() && Left < 250.f))
		{
			++RouteIndex;
			if (!Route.IsValidIndex(RouteIndex))
			{
				AdvanceLane();
			}
		}
		Target = Route[RouteIndex];
		const bool bTurnAhead = NextDir != TTLogic::DirBetween(LaneFrom, LaneTo);
		if (bTurnAhead && (RouteIndex == 1 || FVector::Dist2D(Pos, Target) < 1800.f))
		{
			TargetSpeed = 520.f;
		}

		// Red light: the first waypoint of a lane is the edge of the crossing.
		bWaitsAtLight = false;
		if (RouteIndex == 0)
		{
			GetRouteLine(LineStart, LineDir, LineLength);
			const float ToCrossing = LineLength - static_cast<float>(FVector::DotProduct(Pos - LineStart, LineDir));
			const TTLogic::Light Light = TTLogic::SignalFor(LaneTo, TTLogic::DirBetween(LaneFrom, LaneTo), GetWorld()->GetTimeSeconds());
			if (Light != TTLogic::Light::Green && ToCrossing > (Light == TTLogic::Light::Yellow ? 1300.f : 430.f))
			{
				TargetSpeed = FMath::Min(TargetSpeed, FMath::Max(0.f, (ToCrossing - 560.f) * 0.9f));
				bWaitsAtLight = ToCrossing < 4200.f;
			}
		}

		if (const AActor* Obstacle = PassObstacle.Get())
		{
			PassTime -= DeltaSeconds;
			GetRouteLine(LineStart, LineDir, LineLength);
			const FVector To = Obstacle->GetActorLocation() - Pos;
			const bool bBehind = FVector::DotProduct(To, Fwd) < -450.f;
			if (PassTime <= 0.f || bBehind || To.Size2D() > 3000.f || Obstacle->GetVelocity().Size() > 300.f)
			{
				PassObstacle.Reset();
			}
			else
			{
				// Shifted just over the centre line: clear of the obstacle and still clear of oncoming cars.
				const FVector LeftDir(LineDir.Y, -LineDir.X, 0.f);
				const float Along = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(Pos - LineStart, LineDir)));
				Target = LineStart + LineDir * (Along + 650.f) + LeftDir * 400.f;
				TargetSpeed = FMath::Min(TargetSpeed, Obstacle->IsA<ATTHumanBase>() ? 280.f : 550.f);
			}
		}
	}

	float Steer = static_cast<float>(TTLogic::SteerTowards(TT::ToVec2(Pos), TT::ToVec2(Fwd), TT::ToVec2(Target)));

	if (FVector::Dist2D(JamAnchor, Pos) > 500.f || (bWaitsAtLight && DriveMode != ETTDriveMode::Pursuit))
	{
		JamAnchor = Pos;
		JamTime = 0.f;
	}
	else
	{
		JamTime += DeltaSeconds;
	}

	AActor* Ahead = nullptr;
	const float Probe = ProbeObstacle(FMath::Clamp(FMath::Abs(Speed) * 1.2f, 450.f, 2600.f), DriveMode == ETTDriveMode::Pursuit, &Ahead);
	if (Probe >= 0.f && DriveMode != ETTDriveMode::Pursuit && ReverseTime <= 0.f && Ahead != PassObstacle.Get() && IsStandingObstacle(Ahead))
	{
		StartPassing(Ahead, Probe);
	}
	if (Probe >= 0.f)
	{
		TargetSpeed = FMath::Min(TargetSpeed, FMath::Max(0.f, Probe - 300.f));
	}

	// Unstick: reverse briefly when blocked by something the probe cannot see (kerb, building, wreck).
	if (ReverseTime > 0.f)
	{
		ReverseTime -= DeltaSeconds;
		ThrottleInput = -0.8f;
		SteerInput = -Steer;
		return;
	}
	const bool bWantsToMove = !bWaitsAtLight && (TargetSpeed > 300.f || (Probe >= 0.f && CruiseSpeed > 300.f));
	if (bWantsToMove && FMath::Abs(Speed) < 60.f)
	{
		const float Before = StuckTime;
		StuckTime += DeltaSeconds;
		if (Before < 2.f && StuckTime >= 2.f && !bPolice && Probe >= 0.f && GM && Ahead && Ahead == GM->GetPlayerPawn() && GM->Effects)
		{
			GM->Effects->Honk(GetActorLocation());
		}
		const bool bBlockedByCar = Probe >= 0.f;
		if ((!bBlockedByCar && StuckTime > 2.5f) || StuckTime > 9.f)
		{
			ReverseTime = 1.6f;
			StuckTime = bBlockedByCar ? StuckTime : 0.f;
		}
	}
	else if (FMath::Abs(Speed) > 200.f)
	{
		StuckTime = 0.f;
	}

	ThrottleInput = static_cast<float>(TTLogic::ThrottleForSpeed(TargetSpeed, Speed));
	SteerInput = Steer;
}

// ---------------------------------------------------------------------------------------------
// Collisions and damage
// ---------------------------------------------------------------------------------------------

void ATTVehicle::OnBodyOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ATTHumanBase* Human = Cast<ATTHumanBase>(OtherActor);
	if (!Human || Human->IsDead() || Human == PlayerDriver.Get())
	{
		return;
	}
	const float Speed = Body->GetPhysicsLinearVelocity().Size();
	if (Speed > 250.f)
	{
		Human->HitByVehicle(this, Speed);
	}
}

void ATTVehicle::OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float Bump = static_cast<float>(NormalImpulse.Size() / Spec.MassKg);
	if (Bump > 250.f)
	{
		AddDamage(FMath::Clamp(Bump / 5000.f, 0.03f, 0.3f));
	}
	if (Bump > 250.f && PlayerDriver.IsValid() && GetWorld()->GetTimeSeconds() - CrashSoundTime > 0.25f)
	{
		CrashSoundTime = GetWorld()->GetTimeSeconds();
		JoltRoll = (FMath::RandBool() ? 1.f : -1.f) * FMath::Clamp(Bump / 500.f, 0.5f, 3.f);
		JoltTime = 0.f;
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			FX->Play(TEXT("S_Crash"), Hit.ImpactPoint, FMath::Clamp(Bump / 1200.f, 0.3f, 1.f));
			FX->Impact(Hit.ImpactPoint, Hit.ImpactNormal, false);
		}
	}
	// The player's capsule blocks cars (passers-by only overlap them, RunOver looks after the machines), so player hits arrive here.
	ATTPlayerCharacter* Player = Cast<ATTPlayerCharacter>(OtherActor);
	if (!Player || Player->IsDead() || Player->IsInVehicle())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastHumanHitTime < 0.6f)
	{
		return;
	}
	const float Speed = Body->GetPhysicsLinearVelocity().Size();
	if (Speed > 400.f)
	{
		LastHumanHitTime = Now;
		Player->HitByVehicle(this, Speed * 0.5f);
	}
}

void ATTVehicle::AddDamage(float Amount)
{
	Damage = FMath::Min(1.f, Damage + Amount);
	if (PaintMID)
	{
		PaintMID->SetScalarParameterValue(TEXT("Damage"), Damage);
	}
}

float ATTVehicle::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	AddDamage(Applied * 0.002f);
	if (ATTPlayerCharacter* Driver = PlayerDriver.Get())
	{
		// Bodywork absorbs part of the hit.
		Driver->TakeDamage(Applied * 0.6f, DamageEvent, EventInstigator, DamageCauser);
	}
	else if (bHasAIDriver && !bPolice && EventInstigator && EventInstigator->IsPlayerController())
	{
		// Civilians bail out when shot at.
		const FVector From = EventInstigator->GetPawn() ? EventInstigator->GetPawn()->GetActorLocation() : GetActorLocation();
		EjectAIDriver(From);
	}
	return Applied;
}
