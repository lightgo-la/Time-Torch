#include "TTVehicle.h"
#include "TTGlass.h"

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
#include "TTMapLogic.h"
#include "TTPedestrian.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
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

	/** From the middle of the body down to the ground, when it rests on its springs. */
	constexpr double RideHeight = 70.0;
	/** TTCar::Tyre: the mesh and the radius it is made with. */
	const TCHAR* const TyreMesh[] = {TEXT("SM_Wheel"), TEXT("SM_WheelTruck"), TEXT("SM_WheelBike"), TEXT("SM_WheelScooter"), TEXT("SM_WheelRover")};
	constexpr double TyreRadius[] = {35.0, 50.0, 31.0, 23.0, 42.0};
	/** TTCar::Motor. */
	const TCHAR* const MotorSound[] = {TEXT("S_Engine"), TEXT("S_EngineBike"), TEXT("S_EngineTruck"), TEXT("S_EngineRover")};
	bool IsFirst(int32 Model) { return Model < TTCar::Motorcycle; } // these share the springs of the specification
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

	LightBar->SetStaticMesh(TTArt::Mesh(TEXT("SM_LightBar")));
	LightBarLeft->SetStaticMesh(TTArt::Mesh(TEXT("SM_Box")));
	LightBarRight->SetStaticMesh(TTArt::Mesh(TEXT("SM_Box")));
	SirenLeftMID = TTArt::Tint(LightBarLeft, 0, FLinearColor(0.3f, 0.f, 0.f));
	SirenRightMID = TTArt::Tint(LightBarRight, 0, FLinearColor(0.f, 0.f, 0.3f));
	SetupLook(bPolice, PaintColor, Model);
}

void ATTVehicle::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ATTPedestrian* Who = Rider.Get(); Who && Reason == EEndPlayReason::Destroyed)
	{
		Who->Destroy();
	}
	Super::EndPlay(Reason);
}

void ATTVehicle::SetupLook(bool bInPolice, const FLinearColor& InPaint, int32 InModel, const FLinearColor& LoadPaint)
{
	bPolice = bInPolice;
	const bool bSpace = TTMap::InSpace(TTMap::Chosen());
	Model = bPolice ? TTCar::Police(bSpace) : InModel;
	const TTCar::Kind& Kind = GetKind();
	PaintColor = bPolice ? FLinearColor(0.82f, 0.83f, 0.85f) : Model == TTCar::Taxi ? FLinearColor(0.95f, 0.55f, 0.02f) : InPaint;
	CruiseSpeed = bPolice ? 1000.f : FMath::FRandRange(950.f, 1250.f) * static_cast<float>(Kind.Cruise);
	for (UStaticMeshComponent* Part : {LightBar.Get(), LightBarLeft.Get(), LightBarRight.Get()})
	{
		Part->SetVisibility(bPolice);
	}

	Shell->EmptyOverrideMaterials();
	Shell->SetStaticMesh(TTArt::Mesh(UTF8_TO_TCHAR(Kind.Mesh)));
	PaintMID = TTArt::Tint(Shell, 0, PaintColor);
	if (PaintMID)
	{
		PaintMID->SetScalarParameterValue(TEXT("Seams"), IsFirst(Model) ? 1.f : 0.f);
	}
	if (PaintMID && bPolice)
	{
		PaintMID->SetVectorParameterValue(TEXT("Color2"), FLinearColor(0.01f, 0.03f, 0.13f));
		PaintMID->SetScalarParameterValue(TEXT("Livery"), 1.f);
		PaintMID->SetScalarParameterValue(TEXT("Belt"), IsFirst(Model) ? 0.f : 102.f);
	}
	LightBar->SetRelativeLocation(IsFirst(Model) ? FVector(-12.0, 0.0, 143.0) : FVector(-92.0, 0.0, 236.0));
	SirenLight->SetRelativeLocation(LightBar->GetRelativeLocation() + FVector(-13.0, 0.0, 57.0 - RideHeight));
	FitBody();
	if (TrailerShell)
	{
		if (UMaterialInstanceDynamic* MID = TTArt::Tint(TrailerShell, 0, LoadPaint))
		{
			MID->SetScalarParameterValue(TEXT("Seams"), 0.f);
		}
	}
}

UStaticMeshComponent* ATTVehicle::AddPart(USceneComponent* Parent, const TCHAR* Mesh, const FVector& Where, double Scale)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(TTArt::Mesh(Mesh, TT::CylinderPath()));
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Parent);
	Part->SetRelativeLocation(Where);
	Part->SetRelativeScale3D(FVector(Scale));
	Part->RegisterComponent();
	AddInstanceComponent(Part);
	return Part;
}

UBoxComponent* ATTVehicle::AddBox(USceneComponent* Parent, const FVector& Middle, const FVector& Half)
{
	UBoxComponent* Box = NewObject<UBoxComponent>(this);
	Box->BodyInstance.bAutoWeld = false; // its weight and its touch are not those of the body
	Box->SetBoxExtent(Half);
	Box->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);
	Box->SetHiddenInGame(true);
	Box->SetupAttachment(Parent);
	Box->SetRelativeLocation(Middle);
	Box->RegisterComponent();
	AddInstanceComponent(Box);
	return Box;
}

void ATTVehicle::Drop(TObjectPtr<UBoxComponent>& Box)
{
	if (Box)
	{
		RemoveInstanceComponent(Box);
		Box->DestroyComponent();
		Box = nullptr;
	}
}

void ATTVehicle::FitBody()
{
	const TTCar::Kind& K = GetKind();
	const bool bBike = TTCar::IsBike(Model);
	Spec = TTLogic::VehicleSpec();
	Spec.MassKg *= K.Weight;
	Spec.SpringK *= K.Weight;
	Spec.DamperC *= K.Weight;
	Spec.EngineAccel = K.Push * 100.0;
	Spec.ReverseAccel = FMath::Min(350.0, K.Push * 60.0);
	Spec.BrakeAccel = K.Brake * 100.0;
	Spec.HandbrakeAccel *= K.Brake / 14.0;
	Spec.DragCoef = Spec.MassKg * TTCar::Drag(K) / 100.0;
	Spec.WheelRadius = K.Radius;
	Spec.AttachZ = K.Radius - 45.0; // so that every one rests at the same height
	Spec.HalfTrack = bBike ? 45.0 : K.Track;

	WheelX[0] = static_cast<float>(K.Front);
	WheelX[1] = static_cast<float>(K.Rear);
	WheelX[2] = static_cast<float>(K.Rear2);
	// The first five keep the wheel base of the specification; only the look follows the model.
	const double Front = IsFirst(Model) ? Spec.HalfWheelBase : K.Front, Rear = IsFirst(Model) ? -Spec.HalfWheelBase : K.Rear2 != 0.0 ? (K.Rear + K.Rear2) * 0.5 : K.Rear;
	for (int32 I = 0; I < 4; ++I)
	{
		WheelLocal[I] = FVector(I < 2 ? Front : Rear, I % 2 ? Spec.HalfTrack : -Spec.HalfTrack, Spec.AttachZ);
		LastCompression[I] = 0.f;
	}
	Body->SetBoxExtent(FVector(K.Long, K.Wide, 35.0));
	Body->SetMassOverrideInKg(NAME_None, static_cast<float>(Spec.MassKg), true);
	Body->SetCenterOfMass(FVector((Front + Rear) * 0.5, 0.0, bBike ? -40.0 : -25.0));
	CameraBoom->TargetArmLength = static_cast<float>(K.Camera);
	CameraBoom->SetRelativeLocation(FVector(0.0, 0.0, K.Eye - RideHeight));

	// ---- wheels ----
	for (UStaticMeshComponent* Old : Extras)
	{
		if (Old)
		{
			RemoveInstanceComponent(Old);
			Old->DestroyComponent();
		}
	}
	Extras.Reset();
	const int32 Kind = static_cast<int32>(K.Wheels), Axles = K.Rear2 != 0.0 ? 3 : 2;
	const double Scale = K.Radius / TyreRadius[Kind];
	while (Wheels.Num() < Axles * 2)
	{
		Wheels.Add(AddPart(Body, TyreMesh[Kind], FVector::ZeroVector));
	}
	const bool bTwins = K.Wheels == TTCar::Tyre::Truck;
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		Wheels[I]->SetStaticMesh(TTArt::Mesh(TyreMesh[Kind], TT::CylinderPath()));
		Wheels[I]->SetRelativeScale3D(FVector(Scale));
		Wheels[I]->SetVisibility(I < Axles * 2 && !(bBike && I % 2));
		if (bTwins && I >= 2 && I < Axles * 2)
		{
			UStaticMeshComponent* Twin = AddPart(Wheels[I], TyreMesh[Kind], FVector(0.0, -30.0 / Scale, 0.0));
			Twin->SetCullDistance(6000.f);
			Extras.Add(Twin);
		}
	}

	// ---- what stands above ----
	Drop(High);
	Drop(TrailerHigh);
	Drop(TrailerBody);
	TrailerWheels.Reset();
	TrailerShell = nullptr;
	if (K.Driver != TTCar::Seat::Hidden)
	{
		High = AddBox(Shell, FVector(K.HipX + 8.0, K.HipY, K.HipZ + 38.0), FVector(26.0, 26.0, 42.0)); // who sits there
	}
	else if (K.High > 160.0)
	{
		High = AddBox(Body, FVector(0.0, 0.0, (35.0 + K.High - RideHeight) * 0.5), FVector(K.Long * 0.98, K.Wide * 0.96, (K.High - RideHeight - 35.0) * 0.5));
	}
	if (K.Trailer >= 0)
	{
		const TTCar::Load& L = TTCar::Trailers[K.Trailer];
		TrailerYaw = FMath::DegreesToRadians(GetActorRotation().Yaw);
		LastHitch = FVector::ZeroVector;
		TrailerBody = AddBox(Body, FVector::ZeroVector, FVector((L.Tail - L.Skirt) * 0.5, L.Wide, 43.0));
		// This one is touched: cars and people cannot go through it, and it pushes them.
		TrailerBody->SetUsingAbsoluteLocation(true);
		TrailerBody->SetUsingAbsoluteRotation(true);
		TrailerBody->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		TrailerBody->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		TrailerBody->SetGenerateOverlapEvents(true);
		TrailerBody->OnComponentBeginOverlap.AddDynamic(this, &ATTVehicle::OnBodyOverlap);
		TrailerShell = AddPart(TrailerBody, UTF8_TO_TCHAR(L.Mesh), FVector((L.Skirt + L.Tail) * 0.5, 0.0, -78.0));
		Extras.Add(TrailerShell);
		TrailerHigh = AddBox(TrailerShell, FVector((L.Nose - L.Tail) * 0.5, 0.0, (L.Low + L.Roof) * 0.5), FVector((L.Nose + L.Tail) * 0.5, L.Wide, (L.Roof - L.Low) * 0.5));
		for (const double Axle : {L.Axle1, L.Axle2})
		{
			for (const double Side : {-1.0, 1.0})
			{
				UStaticMeshComponent* Wheel = AddPart(TrailerShell, TyreMesh[Kind], FVector(-Axle, Side * K.Track, K.Radius), Scale);
				TrailerWheels.Add(Wheel);
				Extras.Add(Wheel);
				UStaticMeshComponent* Twin = AddPart(Wheel, TyreMesh[Kind], FVector(0.0, -30.0 / Scale, 0.0));
				Twin->SetCullDistance(6000.f);
				Extras.Add(Twin);
			}
		}
		UpdateTrailer(0.f);
	}
}

USceneComponent* ATTVehicle::GetSeat() const { return Shell; }

void ATTVehicle::SetRider(ATTPedestrian* Who)
{
	Rider = Who;
	if (Who)
	{
		Who->Ride(this);
	}
}

ATTPedestrian* ATTVehicle::TakeRider()
{
	ATTPedestrian* Who = Rider.Get();
	Rider.Reset();
	if (Who)
	{
		Who->Ride(nullptr);
	}
	return Who;
}

float ATTVehicle::GetFold() const
{
	return TrailerBody ? static_cast<float>(FMath::RadiansToDegrees(FMath::FindDeltaAngleRadians(FMath::DegreesToRadians(static_cast<double>(GetActorRotation().Yaw)), TrailerYaw))) : 0.f;
}

float ATTVehicle::DistanceTo(const FVector& Where) const
{
	const FVector At = GetActorTransform().InverseTransformPositionNoScale(Where), Half = Body->GetUnscaledBoxExtent();
	return static_cast<float>(FVector2D(FMath::Max(0.0, FMath::Abs(At.X) - Half.X), FMath::Max(0.0, FMath::Abs(At.Y) - Half.Y)).Size());
}

void ATTVehicle::UpdateTrailer(float DeltaSeconds)
{
	if (!TrailerBody)
	{
		return;
	}
	const TTCar::Load& L = TTCar::Trailers[GetKind().Trailer];
	const double Yaw = FMath::DegreesToRadians(static_cast<double>(GetActorRotation().Yaw)), Middle = (L.Skirt + L.Tail) * 0.5;
	const FVector Hitch = Body->GetComponentTransform().TransformPositionNoScale(FVector(L.Hitch, 0.0, -RideHeight));
	auto Way = [](double Angle) { return FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0); };
	if (FVector::DistSquared(Hitch, LastHitch) > FMath::Square(400.0))
	{
		TrailerYaw = Yaw; // put down somewhere else
	}
	else if (DeltaSeconds > 0.f)
	{
		const FVector V = Body->GetPhysicsLinearVelocityAtPoint(Hitch), Before = Way(TrailerYaw);
		TrailerYaw = TTCar::Follow(TrailerYaw, V.X, V.Y, FMath::Sin(TrailerYaw), FMath::Cos(TrailerYaw), (L.Axle1 + L.Axle2) * 0.5, DeltaSeconds);
		TrailerYaw = Yaw + FMath::Clamp(FMath::FindDeltaAngleRadians(Yaw, TrailerYaw), -TTCar::MaxFold, TTCar::MaxFold);
		// A wall turns it away, and holds up the truck.
		if (V.SizeSquared2D() > 100.0)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(TTTrailer), false, this);
			Params.MobilityType = EQueryMobilityType::Static;
			const FVector Up(0.0, 0.0, 138.0);
			for (const double Behind : {L.Skirt + L.Wide, Middle, L.Tail - L.Wide})
			{
				const FVector Now = Way(TrailerYaw), From = LastHitch - Before * Behind + Up, To = Hitch - Now * Behind + Up;
				FHitResult Hit;
				if (!GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_PhysicsBody, FCollisionShape::MakeSphere(static_cast<float>(L.Wide - 6.0)), Params))
				{
					continue;
				}
				const FVector Out = Hit.Normal.GetSafeNormal2D();
				const double Deep = Hit.bStartPenetrating ? Hit.PenetrationDepth + 1.0 : FMath::Max(0.0, FVector::DotProduct(Hit.Location - To, Out)) + 0.5;
				const double Along = FVector::DotProduct(Out, Now), Across = FVector::DotProduct(Out, FVector(-Now.Y, Now.X, 0.0));
				TrailerYaw -= Across * Deep / Behind;
				const FVector Moves = Body->GetPhysicsLinearVelocity();
				const double Pull = FVector::DotProduct(Moves, Now);
				if (Pull * Along < 0.0)
				{
					Body->SetPhysicsLinearVelocity(Moves - Now * Pull * FMath::Abs(Along) + Now * Along * FMath::Min(Deep * 4.0, 60.0));
				}
			}
			TrailerYaw = Yaw + FMath::Clamp(FMath::FindDeltaAngleRadians(Yaw, TrailerYaw), -TTCar::MaxFold, TTCar::MaxFold);
		}
	}
	LastHitch = Hitch;
	TrailerBody->SetWorldLocationAndRotation(Hitch - Way(TrailerYaw) * Middle + FVector(0.0, 0.0, 78.0), FRotator(0.0, FMath::RadiansToDegrees(TrailerYaw), 0.0), false, nullptr, ETeleportType::None);
	for (int32 I = 0; I < TrailerWheels.Num(); ++I)
	{
		const bool bLeft = I % 2 == 0;
		TrailerWheels[I]->SetRelativeRotation(FRotator(0.f, bLeft ? 180.f : 0.f, 0.f).Quaternion() * FRotator(bLeft ? WheelSpin[2] : -WheelSpin[2], 0.f, 0.f).Quaternion());
	}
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
	UpdateTrailer(DeltaSeconds);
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
	FVector Loc = GetActorLocation() + Right * (bLeftSide ? -1.0 : 1.0) * (GetKind().Wide + 105.0);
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

		const float TargetSteer = SteerInput * static_cast<float>(TTLogic::MaxSteerDeg(FMath::Abs(FwdSpeed)) * GetKind().Steer / 35.0);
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
		if (TTCar::IsBike(Model))
		{
			// The rider keeps it upright.
			Torque = Rotation.RotateVector(Rotation.UnrotateVector(FVector::CrossProduct(Up, FVector::UpVector) * 60.0 - (Spin - Up * FVector::DotProduct(Spin, Up)) * 6.0) * Inertia);
		}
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

	PlaceWheels(WheelDrop, DeltaSeconds);
}

void ATTVehicle::PlaceWheels(const float (&WheelDrop)[4], float DeltaSeconds)
{
	const TTCar::Kind& K = GetKind();
	const bool bBike = TTCar::IsBike(Model);
	FQuat Tilt = FQuat::Identity;
	if (bBike)
	{
		// Into the curve, about the line on which it stands. The body itself stays upright.
		const double Wanted = Body->GetPhysicsAngularVelocityInRadians().Z * GetForwardSpeed() / 980.0;
		Lean = FMath::FInterpTo(Lean, static_cast<float>(FMath::Clamp(Wanted, -0.75, 0.75)), DeltaSeconds, 7.f);
		Tilt = FRotator(0.f, 0.f, FMath::RadiansToDegrees(Lean)).Quaternion();
		Shell->SetRelativeRotation(Tilt);
	}
	for (int32 I = 0; I < Wheels.Num(); ++I)
	{
		if (!Wheels[I] || !Wheels[I]->IsVisible())
		{
			continue;
		}
		const bool bFront = I < 2, bLeft = I % 2 == 0 && !bBike;
		const int32 Ray = FMath::Min(I, 2 + I % 2);
		// The rim faces outside: wheels on the left are turned around and then roll the other way.
		const FQuat Roll = FRotator(bLeft ? WheelSpin[Ray] : -WheelSpin[Ray], 0.f, 0.f).Quaternion();
		const FQuat Turn = FRotator(0.f, (bFront ? SteerAngle : 0.f) + (bLeft ? 180.f : 0.f), 0.f).Quaternion();
		const double Falls = bBike ? (WheelDrop[Ray] + WheelDrop[Ray + 1]) * 0.5 : WheelDrop[Ray];
		const FVector Foot(0.0, 0.0, -RideHeight), At(WheelX[I / 2], bBike ? 0.0 : bLeft ? -K.Track : K.Track, WheelLocal[Ray].Z - Falls);
		Wheels[I]->SetRelativeLocationAndRotation(Foot + Tilt.RotateVector(At - Foot), Tilt * Turn * Roll);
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
		if (USoundBase* Loop = ATTEffects::Sound(MotorSound[static_cast<int32>(GetKind().Sound)]))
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
			const TTCar::Kind& Kind = GetKind();
			const float Shift = Kind.Sound == TTCar::Motor::Truck ? 22.f : 40.f, Gear = FMath::Frac(FMath::Min(Speed, Shift * 3.99f) / Shift);
			const float Turns = Kind.Sound == TTCar::Motor::Electric ? 0.6f + FMath::Min(Speed / 90.f, 1.1f) : 0.7f + Gear * 0.65f + FMath::Min(Speed / 400.f, 0.4f); // electric ones have no gears
			EngineSound->SetPitchMultiplier(Turns * static_cast<float>(Kind.Pitch));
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
		FX->Smoke(GetActorTransform().TransformPosition(FVector(GetKind().Long - 55.0, 0.0, 45.0)), Body->GetPhysicsLinearVelocity() * 0.35f + FVector(0.f, 0.f, 120.f), 20.f + 22.f * Damage, 1.5f, 0.2f + 0.2f * Damage);
	}

	// The brakes of a truck let off their air when it has come to a stop.
	if (GetKind().Sound == TTCar::Motor::Truck)
	{
		if (bRolls && Speed < 2.f)
		{
			FX->Play(TEXT("S_AirBrake"), GetActorLocation(), 0.45f);
		}
		bRolls = Speed > 18.f || (bRolls && Speed >= 2.f);
	}

	SmokeTimer -= DeltaSeconds;
	if (SmokeTimer <= 0.f && RearSlip > 420.f && Wheels.Num() >= 4)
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
	std::vector<int> Exits = TTLogic::ValidExits(LaneTo, InDir < 0 ? 0 : InDir);
	if (TTCar::IsLong(Model) && Exits.size() > 1)
	{
		// To the right it is too narrow for a long one.
		Exits.erase(std::remove(Exits.begin(), Exits.end(), (InDir + 1) % 4), Exits.end());
	}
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
	// Wide ones keep a little nearer to the middle of the road.
	const double Shift = GetKind().Wide > 100.0 ? -30.0 : 0.0;
	auto Kept = [Shift](const TTLogic::Vec2& P, int32 Dir) { const TTLogic::Vec2 D = TTLogic::DirVec(FMath::Max(0, Dir)); return TTLogic::Vec2(P.X - D.Y * Shift, P.Y + D.X * Shift); };
	Route.Add(TT::ToVector(Kept(TTLogic::EntryPoint(LaneFrom, LaneTo), TTLogic::DirBetween(LaneFrom, LaneTo)), Z));
	Route.Add(TT::ToVector(Kept(TTLogic::ExitPoint(LaneTo, NextDir), NextDir), Z));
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
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCarSight), false, this);
	Params.AddIgnoredActor(Target);
	return TTGlass::Sees(this, GetActorLocation() + FVector(0, 0, 80), Target->GetActorLocation() + FVector(0, 0, 40), Params);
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
	const FVector Start = GetActorLocation() + Fwd * (GetKind().Long + 20.0) + FVector(0, 0, 20);
	const FVector End = Start + Fwd * Range;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCarProbe), false, this);
	APawn* PlayerPawn = nullptr;
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		PlayerPawn = GM->GetPlayerPawn();
	}
	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, TT::TrafficObstacleObjects(), FCollisionShape::MakeSphere(static_cast<float>(FMath::Max(60.0, GetKind().Wide + 5.0))), Params);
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

bool ATTVehicle::HasRoomBehindCrossing() const
{
	const TTCar::Kind& K = GetKind();
	const double Need = (K.Trailer >= 0 ? TTCar::Trailers[K.Trailer].Tail - TTCar::Trailers[K.Trailer].Hitch : K.Long) + K.Long + 100.0;
	const FVector Dir = TT::ToVector(TTLogic::DirVec(NextDir)), Exit = Route.Last() + FVector(0.0, 0.0, 20.0);
	TArray<FOverlapResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCarRoom), false, this);
	FCollisionObjectQueryParams Cars(ECC_PhysicsBody);
	Cars.AddObjectTypesToQuery(ECC_Vehicle);
	GetWorld()->OverlapMultiByObjectType(Hits, Exit + Dir * (Need * 0.5 - 100.0), Dir.ToOrientationQuat(), Cars, FCollisionShape::MakeBox(FVector(Need * 0.5 + 100.0, 110.0, 30.0)), Params);
	return !Hits.ContainsByPredicate([](const FOverlapResult& H) { const ATTVehicle* Car = Cast<ATTVehicle>(H.GetActor()); return Car && Car->GetVelocity().Size() < 300.f; });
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
			const float More = static_cast<float>(FMath::Max(0.0, GetKind().Long - 220.0)); // the front bumper stops before the line
			if (Light != TTLogic::Light::Green && ToCrossing > (Light == TTLogic::Light::Yellow ? 1300.f : 430.f) + More)
			{
				TargetSpeed = FMath::Min(TargetSpeed, FMath::Max(0.f, (ToCrossing - 560.f - More) * 0.9f));
				bWaitsAtLight = ToCrossing < 4200.f;
			}
			else if (TTCar::IsLong(Model) && ToCrossing > 340.f + More && ToCrossing < 1600.f + More && !HasRoomBehindCrossing())
			{
				// A long one waits until there is room for all of it on the other side.
				TargetSpeed = FMath::Min(TargetSpeed, FMath::Max(0.f, (ToCrossing - 560.f - More) * 0.9f));
				bWaitsAtLight = true;
			}
		}

		if (const AActor* Obstacle = PassObstacle.Get())
		{
			PassTime -= DeltaSeconds;
			GetRouteLine(LineStart, LineDir, LineLength);
			const FVector To = Obstacle->GetActorLocation() - Pos;
			const ATTVehicle* Other = Cast<ATTVehicle>(Obstacle);
			const double Back = GetKind().Trailer >= 0 ? TTCar::Trailers[GetKind().Trailer].Tail - TTCar::Trailers[GetKind().Trailer].Hitch : GetKind().Long;
			const bool bBehind = FVector::DotProduct(To, Fwd) < -10.0 - Back - (Other ? Other->GetKind().Long : 220.0);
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
			GM->Effects->Honk(GetActorLocation(), GetKind().Sound == TTCar::Motor::Truck ? TEXT("S_HornTruck") : GetKind().Sound == TTCar::Motor::Bike ? TEXT("S_HornBike") : TEXT("S_Horn"));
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
	// Nothing is around who sits in the open.
	if (ATTPlayerCharacter* Driver = PlayerDriver.Get(); Driver && Bump > 800.f && GetKind().Driver != TTCar::Seat::Hidden && GetWorld()->GetTimeSeconds() - LastHumanHitTime > 0.4f)
	{
		LastHumanHitTime = GetWorld()->GetTimeSeconds();
		const ATTGameMode* GM = ATTGameMode::Get(this);
		if (!GM || !GM->Story || !GM->Story->IsExplorer())
		{
			Driver->TakeDamage(FMath::Min(40.f, (Bump - 800.f) * 0.04f), FDamageEvent(), nullptr, OtherActor);
		}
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
	Damage = FMath::Min(1.f, Damage + Amount / static_cast<float>(GetKind().Tough));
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
		Driver->TakeDamage(Applied * static_cast<float>(GetKind().Cover), DamageEvent, EventInstigator, DamageCauser);
	}
	else if (bHasAIDriver && !bPolice && EventInstigator && EventInstigator->IsPlayerController())
	{
		// Civilians bail out when shot at.
		const FVector From = EventInstigator->GetPawn() ? EventInstigator->GetPawn()->GetActorLocation() : GetActorLocation();
		EjectAIDriver(From);
	}
	return Applied;
}
