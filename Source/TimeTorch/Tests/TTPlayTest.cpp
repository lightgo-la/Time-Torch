// Plays the real game world: traffic, driving, the maze mission, robbers, police and respawning.
// Needs a running game, so it is run with Scripts/play_test.ps1 (UnrealEditor -game), not in the editor.
#include "Misc/AutomationTest.h"

#include "Audio.h"
#include "AudioDevice.h"
#include "Engine/DamageEvents.h"
#include "Algo/AnyOf.h"
#include "Engine/OverlapResult.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "UObject/UObjectIterator.h"
#include "Sound/SoundBase.h"
#include "TTArt.h"
#include "TTBitcoinBox.h"
#include "TTBlast.h"
#include "TTBreach.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTEnvironment.h"
#include "TTErrands.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTGlass.h"
#include "TTHeistQuest.h"
#include "TTHouses.h"
#include "TTHumanAnim.h"
#include "TTMazeMission.h"
#include "TTPedestrian.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTPoliceOfficer.h"
#include "TTProfile.h"
#include "TTRobber.h"
#include "TTCallLogic.h"
#include "TTHUD.h"
#include "TTRoyale.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTStreetLogic.h"
#include "TTTrafficManager.h"
#include "TTVehicle.h"
#include "TTWantedSystem.h"
#include "TTZombie.h"
#include "TTZombieLogic.h"
#include "DynamicRHI.h"
#include "Scalability.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UWorld* FindGameWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.World() && Context.World()->IsGameWorld() && ATTGameMode::Get(Context.World()))
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** A list of steps; each runs its Begin once, then waits Seconds of game time, then runs its End. */
	struct FStep
	{
		FString Name;
		TFunction<void()> Begin;
		float Seconds = 0.f;
		TFunction<void()> End;
	};

	struct FPlay : public TSharedFromThis<FPlay>
	{
		FAutomationTestBase* Test = nullptr;
		UWorld* World = nullptr;
		ATTGameMode* GM = nullptr;
		TArray<FStep> Steps;
		int32 Index = 0;
		bool bBegun = false;
		double StepStart = 0.0;
		/** Menus pause the world, so their test counts real seconds. */
		bool bRealTime = false;
		double Clock() const { return bRealTime ? FPlatformTime::Seconds() : World->GetTimeSeconds(); }

		TMap<TWeakObjectPtr<ATTVehicle>, FVector> CarStart;
		TMap<TWeakObjectPtr<ATTPedestrian>, FVector> PedStart;
		TWeakObjectPtr<ATTVehicle> Car;
		FVector Mark = FVector::ZeroVector;
		float HealthMark = 0.f;
		float LowestHealth = 0.f;
		TSet<uint32> Known; // see KnowPeople

		int32 CountPeds() const
		{
			int32 N = 0;
			for (TActorIterator<ATTPedestrian> It(World); It; ++It) N += It->IsDead() ? 0 : 1;
			return N;
		}
		/** Everybody who is in the city now, to tell later who is new. */
		void KnowPeople()
		{
			Known.Reset();
			for (TActorIterator<ATTPedestrian> It(World); It; ++It) Known.Add(It->GetUniqueID());
		}
		/** New people near a place. The city fills its streets only far away from the player. */
		int32 CountNewPeople(const FVector& Where, float Range) const
		{
			int32 N = 0;
			for (TActorIterator<ATTPedestrian> It(World); It; ++It) N += !It->IsDead() && !Known.Contains(It->GetUniqueID()) && FVector::Dist2D(It->GetActorLocation(), Where) < Range ? 1 : 0;
			return N;
		}

		ATTPlayerCharacter* Player() const { return GM->GetPlayerCharacter(); }

		void Key(const FKey& K, EInputEvent Event) const
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(K, Event, Event == IE_Pressed ? 1.f : 0.f));
			}
		}

		/** A stick or trigger position; it stays there until the next call, as on a real gamepad. */
		void Axis(const FKey& K, float Value) const
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, K, Value, 0.016f, 1, 0u));
			}
		}

		void Teleport(const FVector& Where, float Yaw = 0.f) const
		{
			Player()->SetActorLocationAndRotation(Where, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			Player()->GetCharacterMovement()->StopMovementImmediately();
			World->GetFirstPlayerController()->SetControlRotation(FRotator(0.f, Yaw, 0.f));
		}

		void Check(const TCHAR* What, bool bOk, const FString& Detail) const
		{
			UE_LOG(LogTemp, Display, TEXT("PLAYTEST %s: %s (%s)"), bOk ? TEXT("ok  ") : TEXT("FAIL"), What, *Detail);
			Test->TestTrue(FString::Printf(TEXT("%s (%s)"), What, *Detail), bOk);
		}

		/** The test goes on in another world after a journey to another map. */
		bool bTravels = false;

		/** Returns true when all steps are done. */
		bool Tick()
		{
			if (bTravels)
			{
				UWorld* Now = FindGameWorld();
				if (!Now || !ATTGameMode::Get(Now)->GetPlayerCharacter())
				{
					return false;
				}
				World = Now;
				GM = ATTGameMode::Get(Now);
			}
			if (!Steps.IsValidIndex(Index))
			{
				return true;
			}
			FStep& Step = Steps[Index];
			if (!bBegun)
			{
				bBegun = true;
				StepStart = Clock();
				if (Step.Begin) Step.Begin();
			}
			if (Clock() - StepStart < Step.Seconds)
			{
				return false;
			}
			if (Step.End) Step.End();
			++Index;
			bBegun = false;
			return false;
		}
	};
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTTPlayCommand, TSharedPtr<FPlay>, Play);
bool FTTPlayCommand::Update() { return Play->Tick(); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTPlayTest, "TimeTorch.Play.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTPlayTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World))
	{
		return false;
	}
	P->GM = ATTGameMode::Get(P->World);
	if (!TestNotNull(TEXT("player character"), P->Player()))
	{
		return false;
	}
	FPlay* S = P.Get();
	// Nothing may interrupt the scripted part; the combat step turns damage on.
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;

	// ---- taking control ----------------------------------------------------------------------
	S->Steps.Add({TEXT("first click"), [S]() { S->Key(EKeys::LeftMouseButton, IE_Pressed); }, 0.5f, [S]()
	{
		S->Key(EKeys::LeftMouseButton, IE_Released);
		const int32 Mag = S->Player()->GetAmmo(TTWeapons::Weapon::Pistol).Mag;
		S->Check(TEXT("the click that takes control does not fire"), Mag == 12 && S->GM->Wanted->GetWantedLevel() == 0, FString::Printf(TEXT("%d rounds"), Mag));
		S->Mark.X = S->World->GetFirstPlayerController()->GetControlRotation().Yaw;
		S->World->GetFirstPlayerController()->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::MouseX, 100.f, 0.016f, 1, 0u));
	}});
	S->Steps.Add({TEXT("look"), nullptr, 0.5f, [S]()
	{
		const ATTPlayerController* PC = Cast<ATTPlayerController>(S->World->GetFirstPlayerController());
		const float Turned = FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - S->Mark.X);
		S->Check(TEXT("mouse turns the view by MouseSensitivity per count"), FMath::IsNearlyEqual(Turned, 100.f * PC->MouseSensitivity, 0.5f), FString::Printf(TEXT("%.1f degrees for 100 counts"), Turned));
	}});

	// ---- the Time Torch ----------------------------------------------------------------------
	S->Steps.Add({TEXT("torch"), [S]() { S->Key(EKeys::Q, IE_Pressed); }, 0.4f, [S]()
	{
		const float World = S->World->GetWorldSettings()->GetEffectiveTimeDilation();
		const float Own = World * S->Player()->CustomTimeDilation;
		S->Check(TEXT("holding Q slows the world, the player less"), FMath::IsNearlyEqual(World, 0.32f, 0.02f) && FMath::IsNearlyEqual(Own, 0.8f, 0.03f), FString::Printf(TEXT("world %.2f, player %.2f"), World, Own));
		S->Check(TEXT("the torch burns fuel"), S->GM->Story->GetTorch().Fuel < 0.95, FString::Printf(TEXT("%.2f left"), S->GM->Story->GetTorch().Fuel));
		S->Key(EKeys::Q, IE_Released);
	}});
	S->Steps.Add({TEXT("torch off"), nullptr, 0.8f, [S]()
	{
		S->Check(TEXT("time runs normally again"), S->World->GetWorldSettings()->GetEffectiveTimeDilation() > 0.99f && S->Player()->CustomTimeDilation < 1.01f, FString());
	}});

	// ---- the city is alive -----------------------------------------------------------------
	S->Steps.Add({TEXT("traffic"), [S]()
	{
		for (TActorIterator<ATTVehicle> It(S->World); It; ++It)
		{
			if (It->HasAIDriver()) S->CarStart.Add(*It, It->GetActorLocation());
		}
		for (TActorIterator<ATTPedestrian> It(S->World); It; ++It) S->PedStart.Add(*It, It->GetActorLocation());
	}, 25.f, [S]()
	{
		S->Check(TEXT("player stands on the ground"), S->Player()->GetCharacterMovement()->IsMovingOnGround(), S->Player()->GetActorLocation().ToCompactString());
		int32 Moved = 0, Flipped = 0, Fallen = 0;
		for (const auto& Pair : S->CarStart)
		{
			const ATTVehicle* V = Pair.Key.Get();
			if (!V) continue;
			Moved += FVector::Dist2D(V->GetActorLocation(), Pair.Value) > 1000.f ? 1 : 0;
			Flipped += V->IsUpsideDown() ? 1 : 0;
			Fallen += V->GetActorLocation().Z < -100.f ? 1 : 0;
		}
		S->Check(TEXT("cars drive"), S->CarStart.Num() >= 20 && Moved >= S->CarStart.Num() * 3 / 4, FString::Printf(TEXT("%d of %d moved 10 m"), Moved, S->CarStart.Num()));
		S->Check(TEXT("cars stay upright on the road"), Flipped == 0 && Fallen == 0, FString::Printf(TEXT("%d flipped, %d fallen"), Flipped, Fallen));
		int32 Walked = 0, PedsFallen = 0, PedsDead = 0;
		for (const auto& Pair : S->PedStart)
		{
			const ATTPedestrian* V = Pair.Key.Get();
			if (!V) continue;
			Walked += FVector::Dist2D(V->GetActorLocation(), Pair.Value) > 300.f ? 1 : 0;
			PedsFallen += V->GetActorLocation().Z < -100.f ? 1 : 0;
			PedsDead += V->IsDead() ? 1 : 0;
		}
		S->Check(TEXT("pedestrians walk"), S->PedStart.Num() >= 40 && Walked >= S->PedStart.Num() * 3 / 4 && PedsFallen == 0, FString::Printf(TEXT("%d of %d walked 3 m, %d fallen"), Walked, S->PedStart.Num(), PedsFallen));
		S->Check(TEXT("traffic does not run people over by itself"), PedsDead <= 2, FString::Printf(TEXT("%d dead"), PedsDead));
	}});

	// ---- driving, with real key presses on the empty grass strip south of the city -----------
	S->Steps.Add({TEXT("enter car"), [S]()
	{
		for (TActorIterator<ATTVehicle> It(S->World); It; ++It)
		{
			if (!It->HasAIDriver() && !It->IsPolice() && It->GetModel() <= TTCar::Taxi) { S->Car = *It; break; }
		}
		if (!S->Car.IsValid()) return;
		const double X = -(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 300.0);
		S->Car->SetActorLocationAndRotation(FVector(X, -22000.0, 90.0), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		S->Teleport(FVector(X + 250.0, -22000.0, 120.0));
	}, 1.5f, [S]()
	{
		S->Key(EKeys::F, IE_Pressed);
	}});
	S->Steps.Add({TEXT("accelerate"), [S]() { S->Key(EKeys::F, IE_Released); S->Key(EKeys::W, IE_Pressed); }, 7.f, [S]()
	{
		const ATTVehicle* V = S->Car.Get();
		S->Check(TEXT("F puts the player in the car"), V && V->GetPlayerDriver() == S->Player(), V ? V->GetName() : TEXT("no parked car"));
		if (!V) return;
		S->Check(TEXT("W accelerates"), V->GetSpeedKmh() > 80.f && V->GetSpeedKmh() < 200.f, FString::Printf(TEXT("%.0f km/h after 7 s"), V->GetSpeedKmh()));
		S->Check(TEXT("car tracks straight"), FMath::Abs(FRotator::NormalizeAxis(V->GetActorRotation().Yaw - 90.f)) < 6.f && !V->IsUpsideDown(), FString::Printf(TEXT("yaw %.1f"), V->GetActorRotation().Yaw));
		S->Key(EKeys::W, IE_Released);
		S->Key(EKeys::S, IE_Pressed);
	}});
	S->Steps.Add({TEXT("brake"), nullptr, 2.f, [S]()
	{
		S->Key(EKeys::S, IE_Released);
		S->Key(EKeys::SpaceBar, IE_Pressed);
	}});
	S->Steps.Add({TEXT("stop"), nullptr, 2.f, [S]()
	{
		S->Check(TEXT("brakes stop the car"), S->Car.IsValid() && S->Car->GetSpeedKmh() < 15.f, FString::Printf(TEXT("%.0f km/h"), S->Car.IsValid() ? S->Car->GetSpeedKmh() : -1.f));
		S->Key(EKeys::SpaceBar, IE_Released);
		S->Key(EKeys::F, IE_Pressed);
	}});
	S->Steps.Add({TEXT("leave car"), [S]() { S->Key(EKeys::F, IE_Released); }, 1.5f, [S]()
	{
		const float Dist = S->Car.IsValid() ? FVector::Dist2D(S->Player()->GetActorLocation(), S->Car->GetActorLocation()) : -1.f;
		S->Check(TEXT("F leaves the car"), !S->Player()->IsInVehicle() && S->Player()->GetCharacterMovement()->IsMovingOnGround() && Dist > 100.f && Dist < 500.f, FString::Printf(TEXT("%.0f cm from the car"), Dist));
	}});

	// ---- gamepad, on the same empty strip -----------------------------------------------------
	// The browser reports the triggers only as axes (never as button presses), so only the axes are used here.
	S->Steps.Add({TEXT("left stick"), [S]()
	{
		S->Mark = S->Player()->GetActorLocation();
		S->World->GetFirstPlayerController()->SetControlRotation(FRotator(0.f, 90.f, 0.f));
		S->Axis(EKeys::Gamepad_LeftY, 1.f);
	}, 1.f, [S]()
	{
		S->Axis(EKeys::Gamepad_LeftY, 0.f);
		const FVector Moved = S->Player()->GetActorLocation() - S->Mark;
		S->Check(TEXT("gamepad: left stick walks forward"), Moved.Y > 200.f, Moved.ToCompactString());
		S->Axis(EKeys::Gamepad_RightX, 1.f);
	}});
	S->Steps.Add({TEXT("right stick"), nullptr, 0.5f, [S]()
	{
		S->Axis(EKeys::Gamepad_RightX, 0.f);
		const float Turned = FRotator::NormalizeAxis(S->World->GetFirstPlayerController()->GetControlRotation().Yaw - 90.f);
		S->Check(TEXT("gamepad: right stick turns right"), Turned > 20.f, FString::Printf(TEXT("%.0f degrees"), Turned));
		S->Key(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed);
	}});
	S->Steps.Add({TEXT("A"), nullptr, 0.3f, [S]()
	{
		S->Key(EKeys::Gamepad_FaceButton_Bottom, IE_Released);
		S->Check(TEXT("gamepad: A jumps"), S->Player()->GetCharacterMovement()->IsFalling(), FString::Printf(TEXT("%.0f cm/s up"), S->Player()->GetVelocity().Z));
		S->Axis(EKeys::Gamepad_LeftTriggerAxis, 1.f);
	}});
	S->Steps.Add({TEXT("LT"), nullptr, 1.2f, [S]()
	{
		S->Check(TEXT("gamepad: LT aims"), S->Player()->IsAiming(), FString());
		S->Axis(EKeys::Gamepad_RightTriggerAxis, 1.f);
	}});
	S->Steps.Add({TEXT("RT"), nullptr, 0.6f, [S]()
	{
		const int32 Mag = S->Player()->GetAmmo(TTWeapons::Weapon::Pistol).Mag;
		S->Check(TEXT("gamepad: holding RT fires the pistol once"), Mag == 11, FString::Printf(TEXT("%d rounds"), Mag));
		S->Axis(EKeys::Gamepad_RightTriggerAxis, 0.f);
		S->Axis(EKeys::Gamepad_LeftTriggerAxis, 0.f);
		S->Key(EKeys::Gamepad_FaceButton_Left, IE_Pressed);
	}});
	S->Steps.Add({TEXT("X"), nullptr, 3.f, [S]()
	{
		S->Key(EKeys::Gamepad_FaceButton_Left, IE_Released);
		const int32 Mag = S->Player()->GetAmmo(TTWeapons::Weapon::Pistol).Mag;
		S->Check(TEXT("gamepad: X reloads, LT released stops aiming"), Mag == 12 && !S->Player()->IsAiming(), FString::Printf(TEXT("%d rounds"), Mag));
		if (S->Car.IsValid()) S->Teleport(S->Car->GetExitLocation(true) + FVector(0.f, 0.f, 60.f));
	}});
	S->Steps.Add({TEXT("to car"), nullptr, 0.7f, [S]() { S->Key(EKeys::Gamepad_FaceButton_Top, IE_Pressed); }});
	S->Steps.Add({TEXT("Y"), nullptr, 0.5f, [S]()
	{
		S->Key(EKeys::Gamepad_FaceButton_Top, IE_Released);
		S->Check(TEXT("gamepad: Y enters the car"), S->Player()->IsInVehicle(), FString());
		S->Axis(EKeys::Gamepad_RightTriggerAxis, 1.f);
	}});
	S->Steps.Add({TEXT("drive"), nullptr, 3.f, [S]()
	{
		S->Check(TEXT("gamepad: RT accelerates"), S->Car.IsValid() && S->Car->GetSpeedKmh() > 40.f, FString::Printf(TEXT("%.0f km/h"), S->Car.IsValid() ? S->Car->GetSpeedKmh() : -1.f));
		S->Mark.X = S->Car.IsValid() ? S->Car->GetActorRotation().Yaw : 0.f;
		S->Axis(EKeys::Gamepad_LeftX, 0.6f);
	}});
	S->Steps.Add({TEXT("steer"), nullptr, 0.8f, [S]()
	{
		S->Axis(EKeys::Gamepad_LeftX, 0.f);
		S->Axis(EKeys::Gamepad_RightTriggerAxis, 0.f);
		S->Axis(EKeys::Gamepad_LeftTriggerAxis, 1.f);
		const float Turned = S->Car.IsValid() ? FRotator::NormalizeAxis(S->Car->GetActorRotation().Yaw - S->Mark.X) : 0.f;
		S->Check(TEXT("gamepad: left stick steers right"), Turned > 5.f, FString::Printf(TEXT("%.0f degrees"), Turned));
	}});
	S->Steps.Add({TEXT("LT brake"), nullptr, 1.5f, [S]()
	{
		S->Axis(EKeys::Gamepad_LeftTriggerAxis, 0.f);
		S->Key(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed);
	}});
	S->Steps.Add({TEXT("handbrake"), nullptr, 1.5f, [S]()
	{
		S->Key(EKeys::Gamepad_FaceButton_Bottom, IE_Released);
		S->Check(TEXT("gamepad: LT and A stop the car"), S->Car.IsValid() && S->Car->GetSpeedKmh() < 15.f, FString::Printf(TEXT("%.0f km/h"), S->Car.IsValid() ? S->Car->GetSpeedKmh() : -1.f));
		S->Key(EKeys::Gamepad_FaceButton_Top, IE_Pressed);
	}});
	S->Steps.Add({TEXT("Y out"), nullptr, 0.7f, [S]()
	{
		S->Key(EKeys::Gamepad_FaceButton_Top, IE_Released);
		S->Check(TEXT("gamepad: Y leaves the car"), !S->Player()->IsInVehicle(), FString());
		S->GM->Wanted->Clear(false);
	}});

	// ---- car-jacking: step into the lane, the driver stops, pull them out --------------------
	// Not every moment has a car on a straight road: look again every second.
	S->Steps.Add({TEXT("no car yet"), [S]() { S->Car.Reset(); }, 0.f, nullptr});
	auto FindCar = [S]()
	{
		if (S->Car.IsValid())
		{
			S->Steps[S->Index].Seconds = 0.f;
			return;
		}
		for (TActorIterator<ATTVehicle> It(S->World); It; ++It)
		{
			if (!It->HasAIDriver() || It->IsPolice() || It->GetModel() > TTCar::Taxi || It->GetSpeedKmh() < 15.f) continue;
			// On a straight piece of road, so that it really drives up to the player.
			// Not while it drives round something: then it looks past the place where it is going.
			const FVector Nose = It->GetActorForwardVector();
			if (FMath::Max(FMath::Abs(Nose.X), FMath::Abs(Nose.Y)) < 0.999) continue;
			const FVector Ahead = It->GetActorLocation() + It->GetActorForwardVector() * 1500.f;
			const TTLogic::Vec2 Node = TTLogic::NodePos(TTLogic::NearestNode(TT::ToVec2(Ahead)));
			const TTLogic::Vec2 NodeHere = TTLogic::NodePos(TTLogic::NearestNode(TT::ToVec2(It->GetActorLocation())));
			if (FVector::Dist2D(Ahead, TT::ToVector(Node)) < 1300.f || FVector::Dist2D(It->GetActorLocation(), TT::ToVector(NodeHere)) < 1000.f) continue;
			S->Car = *It;
			UE_LOG(LogTemp, Display, TEXT("STOP A CAR: at %s, heading %s, %.0f km/h"), *It->GetActorLocation().ToCompactString(), *Nose.ToCompactString(), It->GetSpeedKmh());
			S->Teleport(FVector(Ahead.X, Ahead.Y, 120.f), It->GetActorRotation().Yaw + 180.f);
			S->Steps[S->Index].Seconds = 0.f;
			break;
		}
	};
	for (int32 K = 0; K < 20; ++K)
	{
		S->Steps.Add({TEXT("look for a car"), FindCar, 1.f, nullptr});
	}
	S->Steps.Add({TEXT("stop a car"), nullptr, 4.f, [S]()
	{
		const ATTVehicle* V = S->Car.Get();
		S->Check(TEXT("a driver stops for the player"), V && V->HasAIDriver() && V->GetSpeedKmh() < 5.f, V ? FString::Printf(TEXT("%.0f km/h, %.0f cm away"), V->GetSpeedKmh(), FVector::Dist2D(V->GetActorLocation(), S->Player()->GetActorLocation())) : TEXT("no car found"));
		if (!V) return;
		S->Teleport(V->GetExitLocation(true) + FVector(0.f, 0.f, 60.f));
		S->KnowPeople();
	}});
	S->Steps.Add({TEXT("at the door"), nullptr, 0.4f, [S]() { S->Key(EKeys::F, IE_Pressed); }});
	S->Steps.Add({TEXT("jack"), nullptr, 0.5f, [S]()
	{
		S->Key(EKeys::F, IE_Released);
		const ATTVehicle* V = S->Car.Get();
		S->Check(TEXT("F takes the car from its driver"), V && V->GetPlayerDriver() == S->Player() && !V->HasAIDriver(), FString());
		const int32 Thrown = V ? S->CountNewPeople(V->GetActorLocation(), 1200.f) : 0;
		S->Check(TEXT("the driver is thrown out"), Thrown == 1, FString::Printf(TEXT("%d new people next to the car"), Thrown));
		S->Check(TEXT("stealing it in front of people is a crime"), S->GM->Wanted->GetWantedLevel() >= 1, FString::Printf(TEXT("level %d"), S->GM->Wanted->GetWantedLevel()));
		S->Mark = S->Player()->GetActorLocation();
		S->Key(EKeys::W, IE_Pressed);
	}});
	S->Steps.Add({TEXT("get away"), nullptr, 2.5f, [S]()
	{
		S->Key(EKeys::W, IE_Released);
		const float Gone = S->Car.IsValid() ? FVector::Dist2D(S->Car->GetActorLocation(), S->Mark) : 0.f;
		S->Check(TEXT("the stolen car drives"), Gone > 500.f, FString::Printf(TEXT("%.0f cm"), Gone));
		S->Player()->ExitVehicle();
		S->GM->Wanted->Clear(false);
	}});

	// ---- maze mission ------------------------------------------------------------------------
	S->Steps.Add({TEXT("enter maze"), [S]()
	{
		// They have been patrolling for about 40 s by now.
		int32 GuardSteps = -1;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			TTMaze::Cell C;
			if (It->GetType() == TTWeapons::RobberType::Boss && S->GM->Mission->CellAt(It->GetActorLocation(), C))
			{
				GuardSteps = static_cast<int32>(TTMaze::Path(S->GM->Mission->GetMaze(), C, S->GM->Mission->GetMaze().Box).size()) - 1;
			}
		}
		S->Check(TEXT("the guard stays near the box"), GuardSteps >= 0 && GuardSteps <= 3, FString::Printf(TEXT("%d steps away"), GuardSteps));
		// The box and the pickups have invisible touch spheres; bullets have to pass through them.
		FHitResult Hit;
		const FVector BoxAt = S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box) - FVector(0.f, 0.f, 50.f);
		const bool bHitBox = S->World->LineTraceSingleByObjectType(Hit, BoxAt + FVector(150.f, 0.f, 0.f), BoxAt - FVector(150.f, 0.f, 0.f), TT::ShotObjects())
			&& Hit.GetActor() && Hit.GetActor()->IsA<ATTBitcoinBox>(); // a robber may stand in the line
		S->Check(TEXT("bullets pass the touch sphere of the box"), !bHitBox, Hit.GetActor() ? Hit.GetActor()->GetName() : TEXT("no hit"));
		S->Check(TEXT("robbers guard the maze"), S->GM->Mission->GetRobbersAlive() == TTStory::ForVault(1).Robbers, FString::FromInt(S->GM->Mission->GetRobbersAlive()));
		S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Entrance));
	}, 2.f, [S]()
	{
		S->Check(TEXT("mission starts inside the maze"), S->GM->Mission->GetState() == ETTMissionState::Searching, S->GM->Mission->GetObjectiveText());
		TArray<FVector> Contacts;
		S->GM->Mission->GetContacts(S->Player()->GetActorLocation(), Contacts);
		S->Check(TEXT("the map keeps the corridors walked, not the others"), S->GM->Mission->WasSeen(S->GM->Mission->GetMaze().Entrance) && !S->GM->Mission->WasSeen(S->GM->Mission->GetMaze().Box), FString());
		S->Check(TEXT("the map shows a machine near the gate"), Contacts.Num() > 0, FString::Printf(TEXT("%d on the map"), Contacts.Num()));
		S->Check(TEXT("the marker leads to the box"), S->GM->Mission->GetSignal(S->Player()->GetActorLocation()) > 0, FString::FromInt(S->GM->Mission->GetSignal(S->Player()->GetActorLocation())));
	}});
	S->Steps.Add({TEXT("shoot in maze"), [S]()
	{
		// Next to the guard of the box, so that the shot is heard.
		S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box) + FVector(160.f, 160.f, 0.f));
		// The box is taken by touch; that is checked further down with a fresh run.
		S->Key(EKeys::LeftMouseButton, IE_Pressed);
	}, 1.f, [S]()
	{
		S->Key(EKeys::LeftMouseButton, IE_Released);
		int32 Hunting = 0;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It) Hunting += It->IsHunting() ? 1 : 0;
		const int32 Mag = S->Player()->GetAmmo(TTWeapons::Weapon::Pistol).Mag;
		S->Check(TEXT("later clicks fire"), Mag == 11, FString::Printf(TEXT("%d rounds"), Mag));
		S->Check(TEXT("robbers react"), Hunting > 0, FString::Printf(TEXT("%d hunting"), Hunting));
		S->HealthMark = S->Player()->GetHealth();
		S->Player()->SetCanBeDamaged(true);
	}});
	// Looked at all the time: the player can go down and be back at full health before the fight step ends.
	S->LowestHealth = 1e9f;
	for (int32 K = 0; K < 48; ++K)
	{
		S->Steps.Add({TEXT("fight"), nullptr, 0.25f, [S]()
		{
			S->LowestHealth = FMath::Min(S->LowestHealth, S->Player()->GetHealth());
		}});
	}
	S->Steps.Add({TEXT("after the fight"), nullptr, 0.f, [S]()
	{
		S->Check(TEXT("robbers hurt the player"), S->LowestHealth < S->HealthMark, FString::Printf(TEXT("%.0f -> %.0f"), S->HealthMark, S->LowestHealth));
		if (!S->Player()->IsDead() && !S->GM->IsPlayerRespawning())
		{
			S->Player()->SetCanBeDamaged(true);
			S->Player()->TakeDamage(10000.f, FDamageEvent(), nullptr, nullptr);
		}
	}});
	S->Steps.Add({TEXT("rewind"), nullptr, 3.5f, [S]()
	{
		const float Dist = FVector::Dist2D(S->Player()->GetActorLocation(), S->GM->Mission->GetEntranceLocation());
		S->Check(TEXT("going down in the maze rewinds to its gate"), !S->Player()->IsDead() && Dist < 600.f && S->Player()->GetHealth() > 100.f, FString::Printf(TEXT("%.0f cm away, health %.0f"), Dist, S->Player()->GetHealth()));
		S->Check(TEXT("maze run is reset"), S->GM->Mission->GetState() == ETTMissionState::GoToMaze && S->GM->Mission->GetRobbersAlive() == TTStory::ForVault(1).Robbers && S->GM->Story->GetRewinds() >= 1, FString::Printf(TEXT("%d robbers, %d rewinds"), S->GM->Mission->GetRobbersAlive(), S->GM->Story->GetRewinds()));
		S->Player()->SetCanBeDamaged(false);
	}});
	S->Steps.Add({TEXT("take box"), [S]() { S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box)); }, 1.5f, [S]()
	{
		S->Check(TEXT("touching the box takes it"), S->GM->Mission->IsCarryingBox(), S->GM->Mission->GetObjectiveText());
		S->Teleport(S->GM->Mission->GetEntranceLocation());
	}});
	S->Steps.Add({TEXT("escape"), nullptr, 1.5f, [S]()
	{
		S->Check(TEXT("leaving with the box completes the mission"), S->GM->Mission->GetState() == ETTMissionState::Complete && S->GM->Mission->GetBitcoinsSecured() == 1, FString::FromInt(S->GM->Mission->GetBitcoinsSecured()));
		const FTTResult* R = S->GM->Story->GetResult();
		S->Check(TEXT("the result card shows a rank, the rewind costs the S"), R && R->Vault == 1 && R->Score > 0 && R->Rank != TTStory::Rank::None && R->Rank != TTStory::Rank::S,
			R ? FString::Printf(TEXT("rank %s, %d points, %.1f s of %.1f s"), UTF8_TO_TCHAR(TTStory::RankName(R->Rank)), R->Score, R->Seconds, R->Par) : TEXT("no card"));
	}});
	S->Steps.Add({TEXT("new maze"), nullptr, 8.f, [S]()
	{
		S->Check(TEXT("the next vault opens with a bigger crew"), S->GM->Mission->GetState() == ETTMissionState::GoToMaze && S->GM->Story->GetVault() == 2 && S->GM->Mission->GetRobbersAlive() == TTStory::ForVault(2).Robbers, FString::Printf(TEXT("vault %d, %d robbers"), S->GM->Story->GetVault(), S->GM->Mission->GetRobbersAlive()));
	}});

	// ---- the other jobs ----------------------------------------------------------------------
	auto ToToken = [S]()
	{
		for (TActorIterator<ATTPickup> It(S->World); It; ++It)
		{
			if (It->IsToken() && !It->IsActorBeingDestroyed())
			{
				S->Teleport(It->GetActorLocation() + FVector(0.f, 0.f, 30.f));
				return;
			}
		}
	};
	auto ToBox = [S]() { S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box)); };
	auto ToGate = [S]() { S->Teleport(S->GM->Mission->GetEntranceLocation()); };
	auto Text = [S]() { return S->GM->Mission->GetObjectiveText(); };
	auto Next = [S, ToGate, Text](int32 Vault)
	{
		S->Steps.Add({TEXT("bring it out"), ToGate, 1.f, [S, Text, Vault]()
		{
			S->Check(*FString::Printf(TEXT("vault %d is done"), Vault), S->GM->Mission->GetState() == ETTMissionState::Complete && S->GM->Story->GetResult() && S->GM->Story->GetResult()->Vault == Vault, Text());
		}});
		S->Steps.Add({TEXT("next vault"), nullptr, 8.f, [S, Text, Vault]()
		{
			S->Check(TEXT("the next vault is open"), S->GM->Mission->GetState() == ETTMissionState::GoToMaze && S->GM->Story->GetVault() == Vault + 1 && S->GM->Mission->GetGateLeft() < 0.f, Text());
		}});
	};
	S->Steps.Add({TEXT("2: locked"), [S, ToBox]() { S->Player()->SetCanBeDamaged(false); ToBox(); }, 1.5f, [S, Text]()
	{
		S->Check(TEXT("the case is locked without the key cards"), !S->GM->Mission->IsCarryingBox() && S->GM->Mission->GetTokensLeft() == 2, Text());
		S->Check(TEXT("the signal points to a key card"), S->GM->Mission->GetSignal(S->Player()->GetActorLocation()) > 0, FString::FromInt(S->GM->Mission->GetSignal(S->Player()->GetActorLocation())));
	}});
	S->Steps.Add({TEXT("2: first key"), ToToken, 1.2f, [S, Text]() { S->Check(TEXT("one key card taken"), S->GM->Mission->GetTokensLeft() == 1, Text()); }});
	S->Steps.Add({TEXT("2: second key"), ToToken, 1.2f, [S, Text]() { S->Check(TEXT("both key cards taken"), S->GM->Mission->GetTokensLeft() == 0 && !S->GM->Mission->IsCarryingBox(), Text()); }});
	S->Steps.Add({TEXT("2: coin"), ToBox, 1.2f, [S, Text]() { S->Check(TEXT("now the case opens"), S->GM->Mission->IsCarryingBox() && S->GM->Mission->GetGateLeft() < 0.f, Text()); }});
	Next(2);
	S->Steps.Add({TEXT("3: coin"), ToBox, 1.2f, [S, Text]()
	{
		S->Check(TEXT("taking the coin starts the gate"), S->GM->Mission->IsCarryingBox() && S->GM->Mission->GetGateLeft() > 10.f, Text());
		S->GM->Mission->SetGateLeft(0.5f);
	}});
	S->Steps.Add({TEXT("3: too late"), nullptr, 4.5f, [S, Text]()
	{
		const float Dist = FVector::Dist2D(S->Player()->GetActorLocation(), S->GM->Mission->GetEntranceLocation());
		S->Check(TEXT("a shut gate rewinds the run"), S->GM->Mission->GetState() == ETTMissionState::GoToMaze && Dist < 600.f && S->GM->Story->GetVault() == 3 && S->GM->Story->GetRewinds() == 1 && S->GM->Mission->GetGateLeft() < 0.f,
			FString::Printf(TEXT("%.0f cm, %d rewinds, %s"), Dist, S->GM->Story->GetRewinds(), *Text()));
		S->Player()->SetCanBeDamaged(false);
	}});
	S->Steps.Add({TEXT("3: again"), ToBox, 1.2f, [S, Text]() { S->Check(TEXT("the coin is back in its case"), S->GM->Mission->IsCarryingBox(), Text()); }});
	Next(3);
	S->Steps.Add({TEXT("4: the case first"), ToBox, 1.2f, [S, Text]() { S->Check(TEXT("a piece is not yet the coin"), !S->GM->Mission->IsCarryingBox() && S->GM->Mission->GetTokensLeft() == 2, Text()); }});
	S->Steps.Add({TEXT("4: piece"), ToToken, 1.2f, [S, Text]() { S->Check(TEXT("two of three"), !S->GM->Mission->IsCarryingBox() && S->GM->Mission->GetTokensLeft() == 1, Text()); }});
	S->Steps.Add({TEXT("4: last piece"), ToToken, 1.2f, [S, Text]() { S->Check(TEXT("the last piece completes the coin"), S->GM->Mission->IsCarryingBox(), Text()); }});
	Next(4);
	S->Steps.Add({TEXT("5: key"), ToToken, 1.2f, [S, Text]() { S->Check(TEXT("one key card is enough here"), S->GM->Mission->GetTokensLeft() == 0, Text()); }});
	S->Steps.Add({TEXT("5: coin"), ToBox, 1.2f, [S, Text]() { S->Check(TEXT("and the gate closes"), S->GM->Mission->IsCarryingBox() && S->GM->Mission->GetGateLeft() > 10.f, Text()); }});
	Next(5);
	S->Steps.Add({TEXT("harder machines"), [S]()
	{
		S->GM->Story->GetProfile()->Level = TTStory::LevelCount - 1;
		S->GM->RestartVault();
	}, 1.5f, [S]()
	{
		int32 Bosses = 0;
		float Strongest = 0.f, Tallest = 0.f;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				Bosses += It->GetType() == TTWeapons::RobberType::Boss ? 1 : 0;
				Strongest = FMath::Max(Strongest, It->GetHealth());
				Tallest = FMath::Max(Tallest, 2.f * It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			}
		}
		S->Check(TEXT("MASTER 5: the largest maze, five vault guards, dozens of giants"), S->GM->Mission->GetMaze().W == TTMaze::MaxCells && Bosses == 5 && FMath::IsNearlyEqual(Strongest, static_cast<float>(TTWeapons::Robber(TTWeapons::RobberType::Boss).Health * TTStory::LevelFor(24).Health), 1.f) && Tallest > 290.f && S->GM->Mission->GetRobbersAlive() >= 54, FString::Printf(TEXT("%d cells, %d guards, %.0f health, %.0f cm, %d machines"), S->GM->Mission->GetMaze().W, Bosses, Strongest, Tallest, S->GM->Mission->GetRobbersAlive()));
		// Where most of them are in earshot: how many stand near the box is up to the maze.
		FVector Best = S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box);
		int32 Most = -1;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			int32 Near = 0;
			for (TActorIterator<ATTRobber> Other(S->World); Other; ++Other)
			{
				Near += !Other->IsActorBeingDestroyed() && FVector::Dist2D(Other->GetActorLocation(), It->GetActorLocation()) < 2200.0 ? 1 : 0;
			}
			if (!It->IsActorBeingDestroyed() && Near > Most)
			{
				Most = Near;
				Best = It->GetActorLocation();
			}
		}
		TTMaze::Cell At;
		S->GM->Mission->CellAt(Best, At);
		S->Teleport(S->GM->Mission->CellWorld(At) + FVector(120.f, 0.f, 0.f));
	}});
	for (int32 K = 0; K < 4; ++K)
	{
		S->Steps.Add({TEXT("make noise"), [S]() { S->Key(EKeys::LeftMouseButton, IE_Pressed); }, 0.3f, [S]() { S->Key(EKeys::LeftMouseButton, IE_Released); }});
		S->Steps.Add({TEXT("between shots"), nullptr, 0.3f, nullptr});
	}
	S->Steps.Add({TEXT("they work together"), nullptr, 4.f, [S]()
	{
		int32 Hunting = 0;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It) Hunting += It->IsHunting() ? 1 : 0;
		S->Check(TEXT("a group comes"), Hunting >= 3, FString::Printf(TEXT("%d hunting"), Hunting));
		// What is switched off on the top tiers stays off after a rewind, but not after a fresh start.
		ATTMazeMission* Mission = S->GM->Mission;
		const int32 Total = Mission->GetRobbersTotal();
		int32 Sent = 0;
		for (TActorIterator<ATTRobber> It(S->World); It && Sent < 2; ++It)
		{
			if (!It->IsDead() && !It->IsActorBeingDestroyed())
			{
				It->TakeDamage(1e6f, FDamageEvent(), nullptr, nullptr);
				++Sent;
			}
		}
		const int32 Left = Mission->GetRobbersAlive();
		Mission->ResetRun();
		S->Check(TEXT("machines sent home stay away after a rewind"), Sent == 2 && Left <= Total - 2 && Mission->GetRobbersAlive() == Left && Mission->GetRobbersTotal() == Total, FString::Printf(TEXT("%d of %d left"), Mission->GetRobbersAlive(), Total));
		Mission->RestartRun();
		S->Check(TEXT("a restarted vault has its whole crew"), Mission->GetRobbersAlive() == Total, FString::Printf(TEXT("%d of %d"), Mission->GetRobbersAlive(), Total));
		S->GM->Story->GetProfile()->Level = TTStory::NormalLevel;
		S->Teleport(S->GM->City->GetPlayerStart().GetLocation());
		S->GM->Story->ApplyMode();
	}});

	// ---- people are spread over the map --------------------------------------------------------
	S->Steps.Add({TEXT("spread"), [S]()
	{
		S->Teleport(S->GM->City->GetPlayerStart().GetLocation());
		S->GM->Wanted->Clear(false);
	}, 6.f, [S]()
	{
		const std::vector<int> People = S->GM->Traffic->CountByBlock(), Police = S->GM->Wanted->CountByQuarter();
		int32 Empty = 0, Most = 0, All = 0;
		FString Quarters;
		for (const int N : People) { Empty += N == 0 ? 1 : 0; Most = FMath::Max(Most, N); All += N; }
		bool bEven = true;
		for (const int N : Police) { bEven &= N == 1; Quarters += FString::FromInt(N) + TEXT(" "); }
		S->Check(TEXT("passers-by are spread over the blocks"), All >= 60 && Empty <= 16 && Most <= 5, FString::Printf(TEXT("%d people, %d of 64 blocks empty, at most %d in one"), All, Empty, Most));
		S->Check(TEXT("an officer walks in every quarter"), bEven, Quarters);
	}});

	// ---- side quest ----------------------------------------------------------------------------
	auto Ask = [S]()
	{
		S->GM->Heist->bEnabled = true;
		S->GM->Heist->StartNow();
	};
	S->Steps.Add({TEXT("silence"), nullptr, 12.f, nullptr}); // the radio has to be quiet
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Shot = [S, Folder](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({Name, nullptr, 0.3f, [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }});
		S->Steps.Add({Name, nullptr, 0.3f, nullptr});
	};
	S->Steps.Add({TEXT("robbery"), Ask, 1.f, [S]()
	{
		const ATTHeistQuest* H = S->GM->Heist;
		const float Away = FVector::Dist2D(H->GetSpot(), S->Player()->GetActorLocation());
		S->Check(TEXT("a robbery: the player is asked"), H->IsOffered() && H->GetMachinesLeft() >= 3 && H->GetOfficers().Num() == 2 && Away > 5900.f && Away < 13100.f, FString::Printf(TEXT("%d machines, %.0f cm away"), H->GetMachinesLeft(), Away));
		S->Key(EKeys::N, IE_Pressed);
		S->Key(EKeys::N, IE_Released);
		S->Check(TEXT("N: they leave"), !H->IsOffered() && !H->IsActive() && H->GetMachines().Num() == 0, FString());
	}});
	S->Steps.Add({TEXT("silence"), nullptr, 12.f, nullptr});
	S->Steps.Add({TEXT("robbery again"), Ask, 1.f, nullptr});
	Shot(TEXT("robbery_question"));
	S->Steps.Add({TEXT("the answer"), nullptr, 0.1f, [S]()
	{
		S->Key(EKeys::Gamepad_DPad_Up, IE_Pressed);
		S->Key(EKeys::Gamepad_DPad_Up, IE_Released);
		S->Check(TEXT("gamepad: up accepts"), S->GM->Heist->IsActive(), FString());
	}});
	S->Steps.Add({TEXT("they wait"), nullptr, 2.f, [S]()
	{
		const ATTHeistQuest* H = S->GM->Heist;
		S->Check(TEXT("nobody shoots before the player is there"), H->IsActive() && !H->IsFiring(), FString());
		// Across the street, in sight of the machines.
		const FVector Spot = H->GetSpot(), Along = (H->GetOfficers()[0]->GetActorLocation() - Spot).GetSafeNormal2D(), Out(-Along.Y, Along.X, 0.0);
		const bool bRoad = TTLogic::IsOnRoad(TTLogic::Vec2(Spot.X + Out.X * 600.0, Spot.Y + Out.Y * 600.0));
		S->Teleport(Spot + Out * (bRoad ? 1100.0 : -1100.0) + FVector(0.f, 0.f, 20.f), static_cast<float>((bRoad ? -Out : Out).Rotation().Yaw));
		S->Player()->SetCanBeDamaged(true);
		S->HealthMark = S->Player()->GetHealth();
		S->Key(EKeys::LeftMouseButton, IE_Pressed);
	}});
	S->Steps.Add({TEXT("the fight"), nullptr, 0.2f, [S]() { S->Key(EKeys::LeftMouseButton, IE_Released); }});
	Shot(TEXT("robbery_fight"));
	// Five machines can bring somebody down who stands still: from the first hits on the player is safe.
	for (int32 K = 0; K < 14; ++K) S->Steps.Add({TEXT("the fight goes on"), nullptr, 0.25f, [S]()
	{
		if (S->Player()->GetHealth() < S->HealthMark) S->Player()->SetCanBeDamaged(false);
	}});
	S->Steps.Add({TEXT("the fight so far"), nullptr, 0.f, [S]()
	{
		const ATTHeistQuest* H = S->GM->Heist;
		float Lost = 0.f;
		for (const TWeakObjectPtr<ATTPoliceOfficer>& O : H->GetOfficers()) Lost += O.IsValid() ? O->GetMaxHealth() - O->GetHealth() : 0.f;
		const float Hurt = S->HealthMark - S->Player()->GetHealth();
		S->Check(TEXT("machines, police and player fight"), H->IsFiring() && Lost + Hurt > 0.f, FString::Printf(TEXT("officers lost %.0f, the player %.0f, %d machines left"), Lost, Hurt, H->GetMachinesLeft()));
		S->Check(TEXT("shots for the police are no crime"), S->GM->Wanted->GetWantedLevel() == 0, FString::FromInt(S->GM->Wanted->GetWantedLevel()));
		for (const TWeakObjectPtr<ATTRobber>& M : H->GetMachines())
		{
			if (M.IsValid() && !M->IsDead()) M->Die(nullptr);
		}
	}});
	S->Steps.Add({TEXT("robbery stopped"), nullptr, 0.5f, [S]()
	{
		const ATTHeistQuest* H = S->GM->Heist;
		S->Check(TEXT("the robbery is stopped, the player gets the reward"), H->GetStopped() == 1 && !H->IsActive() && S->Player()->GetHealth() >= S->Player()->GetMaxHealth() - 1.f && S->GM->Story->GetTorch().Fuel > 0.95,
			FString::Printf(TEXT("%d stopped, health %.0f"), H->GetStopped(), S->Player()->GetHealth()));
		int32 Loot = 0; // with luck a machine lost something as well
		for (TActorIterator<ATTPickup> It(S->World); It; ++It) Loot += It->GetKind() == ETTPickupKind::Clothes && FVector::Dist2D(It->GetActorLocation(), H->GetSpot()) < 100.0;
		S->Check(TEXT("something to put on lies there"), Loot >= 1, FString::FromInt(Loot));
		S->Check(TEXT("the last shots of the helper are no crime either"), H->Excuses(TTLogic::Crime::ShotsFired, H->GetSpot()) && H->Excuses(TTLogic::Crime::CopAssault, H->GetSpot()), FString());
		S->GM->Heist->bEnabled = false;
		S->Player()->SetCanBeDamaged(false);
	}});
	S->Steps.Add({TEXT("silence"), nullptr, 10.f, [S]() { S->Check(TEXT("later they are"), !S->GM->Heist->Excuses(TTLogic::Crime::ShotsFired, S->GM->Heist->GetSpot()), FString()); }});
	S->Steps.Add({TEXT("between two vaults"), [S]()
	{
		// Right in front of the gate, with the coin: soon there is an alarm. After one vault in three there is none.
		ATTHeistQuest* H = S->GM->Heist;
		H->bEnabled = true;
		for (int32 K = 0; K < 60 && !H->IsBetweenVaults(); ++K) H->OnVaultSecured();
		S->Teleport(S->GM->Mission->GetEntranceLocation(), 180.f);
	}, 7.f, [S]()
	{
		const ATTHeistQuest* H = S->GM->Heist;
		const float Away = FVector::Dist2D(H->GetSpot(), S->Player()->GetActorLocation());
		S->Check(TEXT("a robbery on the way to the next vault"), H->IsOffered() && H->IsBetweenVaults() && H->GetMachinesLeft() >= 3 && Away > 5900.f && Away < 13100.f && S->Player()->GetActorLocation().X > TTLogic::HalfExtent + TTLogic::RoadWidth,
			FString::Printf(TEXT("%d machines, %.0f cm away"), H->GetMachinesLeft(), Away));
	}});
	Shot(TEXT("robbery_between"));
	S->Steps.Add({TEXT("no"), nullptr, 0.1f, [S]()
	{
		S->Key(EKeys::N, IE_Pressed);
		S->Key(EKeys::N, IE_Released);
		S->Check(TEXT("N: the way is free again"), !S->GM->Heist->IsOffered() && !S->GM->Heist->IsBetweenVaults() && S->GM->Heist->GetMachines().Num() == 0, FString());
		S->GM->Heist->bEnabled = false;
	}});

	// ---- police ------------------------------------------------------------------------------
	S->Steps.Add({TEXT("wanted"), [S]()
	{
		S->Teleport(S->GM->City->GetPlayerStart().GetLocation());
		S->GM->Wanted->ReportCrime(TTLogic::Crime::CopKilled, S->Player()->GetActorLocation());
		S->GM->Wanted->ReportCrime(TTLogic::Crime::CopKilled, S->Player()->GetActorLocation());
		S->Check(TEXT("attacking officers raises the level to 3"), S->GM->Wanted->GetWantedLevel() == 3, FString::FromInt(S->GM->Wanted->GetWantedLevel()));
		S->HealthMark = S->Player()->GetHealth();
		S->Player()->SetCanBeDamaged(true);
	}, 25.f, [S]()
	{
		TArray<FVector> Officers, Cars;
		S->GM->Wanted->GetPoliceLocations(Officers, Cars);
		float Nearest = 1e9f;
		for (const FVector& L : Officers) Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(L, S->Player()->GetActorLocation())));
		for (const FVector& L : Cars) Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(L, S->Player()->GetActorLocation())));
		// Down or arrested counts as well: then the force has already done its job.
		const bool bCaught = S->GM->IsPlayerRespawning() || S->Player()->IsDead() || S->GM->Wanted->GetWantedLevel() == 0;
		S->Check(TEXT("police arrive in force"), bCaught || (Cars.Num() >= 2 && Officers.Num() >= 2 && Nearest < 3000.f), FString::Printf(TEXT("%d cars, %d officers, nearest %.0f cm%s"), Cars.Num(), Officers.Num(), Nearest, bCaught ? TEXT(", player caught") : TEXT("")));
		S->Check(TEXT("police stop a player who stands still"), bCaught || S->Player()->GetHealth() < S->HealthMark, FString::Printf(TEXT("health %.0f"), S->Player()->GetHealth()));
	}});

	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Menus, age question, tutorial and explorer mode, driven with key presses like a new player.
// Needs sound (no -nosound) and -SkipIntro. Records what the game really sends to the speakers: -RadioWav=FILE.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTVoiceTest, "TimeTorch.Voice.Radio",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTVoiceTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;

	TSet<FString> Ids;
	FString Missing;
	for (int32 M = 0; M < static_cast<int32>(TTStory::Moment::Count); ++M)
	{
		for (int32 N = 2 * TTStory::Turns; N < (2 * TTStory::Chapters + 4) * TTStory::Turns; ++N)
		{
			const int32 K = N / TTStory::Turns;
			for (const TTStory::Line& L : TTStory::Lines(static_cast<TTStory::Moment>(M), K / 2, K % 2 == 1, N % TTStory::Turns))
			{
				for (int32 Who = 0; Who < 4; ++Who)
				{
					const FString Id = UTF8_TO_TCHAR(TTHero::Say(L, Who & 1 ? "Zoe" : TTHero::DefaultName, Who > 1).Id.c_str());
					if (Ids.Contains(Id)) continue;
					Ids.Add(Id);
					const USoundBase* Sound = ATTEffects::Sound(*(TEXT("VO_") + Id));
					if (!Sound || Sound->GetDuration() < 1.f || Sound->GetDuration() > 15.f) Missing += Id + TEXT(" ");
				}
			}
		}
	}
	for (int32 K = 0; K < static_cast<int32>(TTStory::Lesson::Done); ++K)
	{
		const FString Id = UTF8_TO_TCHAR(TTStory::SpokenFor(static_cast<TTStory::Lesson>(K)).Id);
		if (Id.IsEmpty()) continue;
		Ids.Add(Id);
		if (!ATTEffects::Sound(*(TEXT("VO_") + Id))) Missing += Id + TEXT(" ");
	}
	for (int32 M = 0; M < static_cast<int32>(TTStory::Moment::Count); ++M)
	{
		for (int32 V = 1; V <= 17; ++V)
		{
			for (const TTStory::Line& L : TTZombie::OwnLines(static_cast<TTStory::Moment>(M), V))
			{
				for (int32 Who = 0; Who < 2; ++Who)
				{
					const FString Id = UTF8_TO_TCHAR(TTHero::Say(L, TTHero::DefaultName, Who > 0).Id.c_str());
					if (!Ids.Contains(Id) && !ATTEffects::Sound(*(TEXT("VO_") + Id))) Missing += Id + TEXT(" ");
					Ids.Add(Id);
				}
			}
		}
	}
	for (int32 M = 0; M < static_cast<int32>(TTRoyale::Moment::Count); ++M)
	{
		for (int32 Turn = 0; Turn < 12; ++Turn)
		{
			for (const TTStory::Line& L : TTRoyale::LinesFor(static_cast<TTRoyale::Moment>(M), Turn))
			{
				for (int32 Who = 0; Who < 4; ++Who)
				{
					const FString Id = UTF8_TO_TCHAR(TTHero::Say(L, Who & 1 ? "Zoe" : TTHero::DefaultName, Who > 1).Id.c_str());
					if (!Ids.Contains(Id) && !ATTEffects::Sound(*(TEXT("VO_") + Id))) Missing += Id + TEXT(" ");
					Ids.Add(Id);
				}
			}
		}
	}
	S->Check(TEXT("every radio line has a recording"), Missing.IsEmpty() && Ids.Num() > 30, FString::Printf(TEXT("%d lines, missing: %s"), Ids.Num(), Missing.IsEmpty() ? TEXT("none") : *Missing));

	FString NoCall;
	int32 Calls = 0;
	for (const TTCalls::Group& Group : TTCalls::All())
	{
		for (int32 K = 1; K <= Group.Count; ++K, ++Calls)
		{
			const FString Name = FString(UTF8_TO_TCHAR(Group.Name.c_str())) + FString::FromInt(K);
			const USoundBase* Sound = ATTEffects::Sound(*Name);
			if (!Sound || Sound->GetDuration() < 0.15f || Sound->GetDuration() > 6.5f) NoCall += Name + TEXT(" ");
		}
	}
	S->Check(TEXT("machines, zombies, people, police and passers-by have their calls"), NoCall.IsEmpty() && Calls > 300, FString::Printf(TEXT("%d calls, missing: %s"), Calls, NoCall.IsEmpty() ? TEXT("none") : *NoCall));
	FString NoSound;
	for (const TCHAR* Name : {TEXT("S_Claw"), TEXT("M_Still"), TEXT("S_UIMove"), TEXT("S_UIPick"), TEXT("S_Door"), TEXT("S_Horn"), TEXT("S_Horn2"), TEXT("S_HitBot"), TEXT("S_HitWall"), TEXT("S_HitCoat"), TEXT("S_Thud"), TEXT("S_Empty"), TEXT("S_Select"), TEXT("S_Alarm"), TEXT("S_Cuffs"), TEXT("S_Slide"), TEXT("S_Cloth"), TEXT("S_RingWarn"), TEXT("S_Lose"), TEXT("S_Champion"), TEXT("S_Freeze"), TEXT("S_Grass"), TEXT("S_Wood"),
		TEXT("S_HitBrick3"), TEXT("S_HitHedge3"), TEXT("S_HitMetal3"), TEXT("S_HitGlass2"), TEXT("S_Crack2"), TEXT("S_CrackBrick2"), TEXT("S_CrackMetal2"), TEXT("S_CrackGlass2"), TEXT("S_CrackHedge2"), TEXT("S_Crumble2"), TEXT("S_CrumbleBrick3"), TEXT("S_CrumbleMetal2"), TEXT("S_CrumbleGlass2"), TEXT("S_CrumbleHedge2"),
		TEXT("S_ReloadSMG"), TEXT("S_ReloadShotgun"), TEXT("S_ReloadRifle"), TEXT("S_ReloadGrenade"), TEXT("S_ReloadBazooka"), TEXT("S_Sniper2"), TEXT("S_Bolt"), TEXT("S_ReloadSniper"), TEXT("S_Scope"), TEXT("S_Shell3"), TEXT("S_ShellShot"), TEXT("S_Ricochet3"), TEXT("S_Whizz3"), TEXT("S_Slash2"), TEXT("S_Jump2"), TEXT("S_Land2"),
		TEXT("S_Tile3"), TEXT("S_Steel3"), TEXT("S_Snow3"), TEXT("S_Sand3"), TEXT("S_Rubble3"), TEXT("S_CarDoor"), TEXT("S_CarStart"), TEXT("S_City1"), TEXT("S_City5"),
		TEXT("S_BotStep3"), TEXT("S_Drag3"), TEXT("S_Smash3"), TEXT("S_HitWood3"), TEXT("S_Fall"), TEXT("S_LandHard2"), TEXT("A_Roof"), TEXT("S_Wet3"), TEXT("S_Shutter"), TEXT("S_TorchLow"), TEXT("S_Drop"), TEXT("S_No"), TEXT("S_Dead1"), TEXT("S_Dead5")})
	{
		if (!ATTEffects::Sound(Name)) NoSound += FString(Name) + TEXT(" ");
	}
	S->Check(TEXT("doors, horns, menus and the air of the vault have sounds"), NoSound.IsEmpty(), NoSound);
	bool bLoops = true, bTogether = true;
	const USoundBase* Vault = ATTEffects::Sound(TEXT("M_Vault"));
	for (const TCHAR* Name : {TEXT("M_City"), TEXT("M_Vault"), TEXT("M_Chase"), TEXT("M_Escape")})
	{
		const USoundWave* Music = Cast<USoundWave>(ATTEffects::Sound(Name));
		bLoops &= Music && Music->bLooping;
		bTogether &= Music && Vault && (Name == FString(TEXT("M_City")) || FMath::Abs(Music->Duration - Cast<USoundWave>(Vault)->Duration) < 0.0005f);
	}
	S->Check(TEXT("the music goes on without an end"), bLoops, TEXT(""));
	FString Ends;
	for (const TCHAR* Name : {TEXT("M_Still"), TEXT("M_Title"), TEXT("M_Royale"), TEXT("M_Final"), TEXT("M_Wanted"), TEXT("M_Horde"), TEXT("M_Hospital"), TEXT("M_Station"), TEXT("A_City"), TEXT("A_Vault"), TEXT("A_Hospital"), TEXT("A_Station"), TEXT("A_Office"), TEXT("A_Still"), TEXT("A_Hedge"), TEXT("A_Steel"), TEXT("A_Deep"), TEXT("S_RingBurn"), TEXT("S_Heart")})
	{
		const USoundWave* Piece = Cast<USoundWave>(ATTEffects::Sound(Name));
		if (!Piece || !Piece->bLooping) Ends += FString(Name) + TEXT(" ");
	}
	S->Check(TEXT("so do the pieces of the modes and the air of the places"), Ends.IsEmpty(), Ends);
	S->Check(TEXT("the pieces of the vault are equally long"), bTogether, TEXT(""));
	FString NoTake;
	for (const TPair<const TCHAR*, int32>& Group : {TPair<const TCHAR*, int32>(TEXT("S_Step"), 4), {TEXT("S_Pistol"), 3}, {TEXT("S_SMG"), 3}, {TEXT("S_Shotgun"), 3}, {TEXT("S_Rifle"), 3}})
	{
		TSet<USoundBase*> Heard;
		USoundBase* Last = nullptr;
		for (int32 K = 0; K < 60; ++K)
		{
			USoundBase* Take = S->GM->Effects->Take(Group.Key);
			if (!Take || Take == Last) NoTake += FString(Group.Key) + TEXT(" ");
			Heard.Add(Last = Take);
		}
		if (Heard.Num() != Group.Value) NoTake += FString::Printf(TEXT("%s: %d takes "), Group.Key, Heard.Num());
	}
	S->Check(TEXT("steps and shots change"), NoTake.IsEmpty(), NoTake);

	S->Steps.Add({TEXT("record the radio"), [S]()
	{
		FAudioDevice* Audio = S->World->GetAudioDeviceRaw();
		S->Check(TEXT("the game has sound"), Audio != nullptr, TEXT(""));
		if (!Audio) return;
		Audio->StartRecording(nullptr, 75.f);
		S->GM->Story->Say(TTStory::Moment::Intro, true);
		S->GM->Story->Say(TTStory::Moment::Ending);
	}, 60.f, [S]()
	{
		FAudioDevice* Audio = S->World->GetAudioDeviceRaw();
		if (!Audio) return;
		S->Check(TEXT("all lines were spoken in time"), S->GM->Story->GetLine() == nullptr, TEXT(""));
		float Channels = 0.f, Rate = 0.f;
		const Audio::FAlignedFloatBuffer& Samples = Audio->StopRecording(nullptr, Channels, Rate);
		TArray<uint8> Pcm, File;
		float Peak = 0.f;
		for (const float V : Samples)
		{
			Peak = FMath::Max(Peak, FMath::Abs(V));
			const int16 I = static_cast<int16>(FMath::Clamp(V, -1.f, 1.f) * 32767.f);
			Pcm.Append(reinterpret_cast<const uint8*>(&I), sizeof(I));
		}
		S->Check(TEXT("something was heard"), Peak > 0.05f, FString::Printf(TEXT("peak %.2f, %d samples, %.0f channels, %.0f Hz"), Peak, Samples.Num(), Channels, Rate));
		FString Path;
		if (FParse::Value(FCommandLine::Get(), TEXT("RadioWav="), Path) && Channels > 0.f)
		{
			SerializeWaveFile(File, Pcm.GetData(), Pcm.Num(), static_cast<int32>(Channels), static_cast<int32>(Rate));
			S->Check(TEXT("the recording was saved"), FFileHelper::SaveArrayToFile(File, *Path), Path);
		}
		S->Check(TEXT("the city has its music"), S->GM->Story->GetTrack() == TTStory::Track::City, TEXT(""));
	}});

	// The guard of the vault sees the player, speaks, is switched off and speaks again. Then the coin.
	TSharedRef<TArray<FString>> Heard = MakeShared<TArray<FString>>();
	TSharedRef<FIntPoint> Chase = MakeShared<FIntPoint>(0, 0); // quarter seconds: hunted, and with the music of the chase
	auto Listen = [S, Heard, Chase]()
	{
		const bool bHunted = S->GM->Story->IsHunted();
		Chase->X += bHunted ? 1 : 0;
		// In some mazes the guard stands next to the box and the player takes the coin: then it is the music of the way out.
		Chase->Y += bHunted && S->GM->Story->GetTrack() == (S->GM->Mission->IsCarryingBox() ? TTStory::Track::Escape : TTStory::Track::Chase) ? 1 : 0;
		const FTTRadioLine* Line = S->GM->Story->GetLine();
		if (Line && (Heard->IsEmpty() || Heard->Last() != Line->Id)) Heard->Add(Line->Id);
	};
	S->Steps.Add({TEXT("meet the guard"), [S]()
	{
		S->Player()->SetCanBeDamaged(false);
		S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Entrance));
	}, 1.f, [S]()
	{
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			if (It->GetType() == TTWeapons::RobberType::Boss) S->Teleport(It->GetActorLocation() + It->GetActorForwardVector() * 160.f + FVector(0.f, 0.f, 20.f));
		}
	}});
	for (int32 K = 0; K < 56; ++K) S->Steps.Add({TEXT("listen"), nullptr, 0.25f, Listen});
	S->Steps.Add({TEXT("switch the guard off"), nullptr, 0.f, [S, Heard, Chase]()
	{
		S->Check(TEXT("the guard speaks to the player"), Heard->Contains(TEXT("Guard1")), FString::Join(*Heard, TEXT(" ")));
		S->Check(TEXT("being hunted brings the chase"), Chase->X > 0 && Chase->Y >= Chase->X - 4,
			FString::Printf(TEXT("hunted %d of 56, chase music %d, hunted at the end: %d"), Chase->X, Chase->Y, S->GM->Story->IsHunted() ? 1 : 0));
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			if (It->GetType() == TTWeapons::RobberType::Boss) It->TakeDamage(10000.f, FDamageEvent(), S->World->GetFirstPlayerController(), S->Player());
		}
	}});
	for (int32 K = 0; K < 12; ++K) S->Steps.Add({TEXT("listen"), nullptr, 0.25f, Listen});
	S->Steps.Add({TEXT("take the coin"), [S, Heard]()
	{
		S->Check(TEXT("and once more when it is switched off"), Heard->Contains(TEXT("GuardDown")), FString::Join(*Heard, TEXT(" ")));
		S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box));
	}, 1.5f, [S]()
	{
		S->Check(TEXT("the way out has its own music"), S->GM->Mission->IsCarryingBox() && S->GM->Story->GetTrack() == TTStory::Track::Escape, S->GM->Mission->GetObjectiveText());
	}});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// Needs -NewProfile. With -Shots=FOLDER it also saves a picture of every screen.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTMenuTest, "TimeTorch.Menu.Flow",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTMenuTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	P->bRealTime = true;
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	if (!TestNotNull(TEXT("player controller"), PC)) return false;
	S->Player()->SetCanBeDamaged(false);

	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	auto Type = [Tap](int32 Year)
	{
		static const FKey Digits[10] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
		for (const TCHAR C : FString::FromInt(Year)) Tap(Digits[C - TEXT('0')]);
	};
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const TCHAR* Name, float Wait = 0.6f)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({Name, nullptr, Wait, [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), false, false); }});
		S->Steps.Add({Name, nullptr, 0.4f, nullptr});
	};
	auto Robbers = [S]() { int32 N = 0; for (TActorIterator<ATTRobber> It(S->World); It; ++It) N += It->IsDead() ? 0 : 1; return N; };
	auto Choose = [PC](const FString& Label) { PC->Menu.Selected = PC->Menu.Items.IndexOfByPredicate([&Label](const FTTMenuItem& I) { return I.Label == Label; }); };
	const int32 ThisYear = FDateTime::Now().GetYear();

	Do(TEXT("start"), 1.5f, nullptr, [=]()
	{
		S->Check(TEXT("a new player is asked for the age first"), PC->Menu.GetScreen() == ETTScreen::Age, FString());
		S->Check(TEXT("until then nobody is armed"), S->GM->Story->IsExplorer() && Robbers() == 0 && S->Player()->IsUnarmed(), FString::Printf(TEXT("%d robbers"), Robbers()));
		S->Check(TEXT("no year is suggested"), PC->Menu.Year.IsEmpty(), PC->Menu.Year);
		Tap(EKeys::Escape);
		S->Check(TEXT("Esc does not skip the question"), PC->Menu.GetScreen() == ETTScreen::Age, FString());
		PC->Menu.Selected = 2;
		Tap(EKeys::Enter);
		S->Check(TEXT("an empty answer is not accepted"), PC->Menu.GetScreen() == ETTScreen::Age && !PC->Menu.Note.IsEmpty(), PC->Menu.Note);
	});
	Shot(TEXT("m1_age"), 4.f);
	Do(TEXT("young"), 0.2f, nullptr, [=]()
	{
		Type(ThisYear);
		PC->Menu.Selected = 2;
		Tap(EKeys::Enter);
		S->Check(TEXT("this year is a slip and is asked again"), PC->Menu.GetScreen() == ETTScreen::Age, FString());
		Type(ThisYear - 12);
		PC->Menu.Selected = 0;
		const FString Region = UTF8_TO_TCHAR(S->GM->Story->GetProfile()->GetRegion().Code);
		for (int32 K = 0; K < 3; ++K) Tap(EKeys::Enter); // year, region, continue
		S->Check(TEXT("Enter leads through the question and keeps the region"), PC->Menu.GetScreen() == ETTScreen::Advice && Region == UTF8_TO_TCHAR(S->GM->Story->GetProfile()->GetRegion().Code), Region);
		S->Check(TEXT("a 12-year-old gets explorer mode"), PC->Menu.GetScreen() == ETTScreen::Advice && S->GM->Story->IsExplorer() && S->GM->Story->GetProfile()->GetAudience() == TTStory::Audience::Younger, FString());
		S->Check(TEXT("the year is forgotten"), PC->Menu.Year.IsEmpty(), PC->Menu.Year);
	});
	Shot(TEXT("m2_advice_young"));
	Do(TEXT("character"), 0.6f, [=]() { Tap(EKeys::Enter); }, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		S->Check(TEXT("then the player says who they are"), PC->Menu.GetScreen() == ETTScreen::Hero && Who->HeroName == TTHero::DefaultName && !Who->bMan && !S->Player()->IsMan(), Who->HeroName);
	});
	Shot(TEXT("h1_woman"), 1.2f);
	Do(TEXT("a man"), 0.2f, nullptr, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		Tap(EKeys::D);
		S->Check(TEXT("the character changes at once"), Who->bMan && S->Player()->IsMan() && Who->HeroName == TTHero::DefaultName, FString());
		Tap(EKeys::Down);
		Tap(EKeys::Right);
		S->Check(TEXT("the arrows suggest names"), Who->HeroName == TTHero::Names[1], Who->HeroName);
		for (const FKey& K : {EKeys::W, EKeys::A, EKeys::D, EKeys::E, EKeys::X, EKeys::BackSpace}) Tap(K);
		S->Check(TEXT("letters write a new name"), Who->HeroName == TEXT("Wade"), Who->HeroName);
	});
	Shot(TEXT("h2_man"), 1.2f);
	Do(TEXT("korean"), 0.2f, nullptr, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		Tap(EKeys::Down);
		Tap(EKeys::Right);
		PC->Menu.Open(ETTScreen::Hero); // a new visit starts a new name
		PC->Menu.Selected = 1;
		for (const FKey& K : {EKeys::A, EKeys::L, EKeys::S, EKeys::W, EKeys::N, EKeys::S}) Tap(K);
		S->Check(TEXT("a Korean name on the usual keys"), Who->HeroName == TEXT("\uBBFC\uC900"), Who->HeroName);
	});
	Shot(TEXT("h3_korean"), 1.2f);
	// The wardrobe: everything can be tried on, what is not earned comes off again.
	auto Pick = [=](int32 Slot, int32 Choice)
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		PC->Menu.Selected = PC->Menu.Items.IndexOfByPredicate([Slot](const FTTMenuItem& I) { return I.Label == UTF8_TO_TCHAR(TTWardrobe::SlotName(Slot)); });
		for (int32 K = 0; K < 20 && Who->GetLook(Slot) != Choice; ++K) Tap(EKeys::Right);
		return Who->GetLook(Slot) == Choice;
	};
	// In the character window a tile puts a thing on, and takes it off again.
	auto PutTile = [=](int32 Slot, int32 Choice)
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		const int32 Tile = Choice > 0 ? Choice : Who->GetLook(Slot);
		PC->Menu.Selected = PC->Menu.Items.IndexOfByPredicate([=](const FTTMenuItem& I) { return I.Slot == Slot && I.Choice == Tile; });
		if (Who->GetLook(Slot) != Choice) Tap(EKeys::Enter);
		return Who->GetLook(Slot) == Choice;
	};
	Do(TEXT("wardrobe"), 0.3f, [=]() { PC->Menu.Selected = 3; Tap(EKeys::Enter); }, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		S->Check(TEXT("the wardrobe opens, without weapons for younger players"), PC->Menu.GetScreen() == ETTScreen::Wardrobe && PC->Menu.Items.Num() == 9, FString::FromInt(PC->Menu.Items.Num()));
		const FString Face = S->Player()->GetHeadName();
		S->Check(TEXT("another face, hair and clothes"), Pick(TTWardrobe::Face, 2) && Pick(TTWardrobe::Hair, 1) && Pick(TTWardrobe::Skin, 4) && Pick(TTWardrobe::Outfit, TTWardrobe::Suit) && Pick(TTWardrobe::Top, 5)
			&& Pick(TTWardrobe::Trousers, 2) && S->Player()->GetHeadName() != Face, S->Player()->GetHeadName());
	});
	Shot(TEXT("w1_suit"), 1.2f);
	Do(TEXT("wardrobe"), 0.2f, nullptr, [=]()
	{
		bool bOpen = true;
		S->Check(TEXT("earned clothes can be tried on"), Pick(TTWardrobe::Outfit, TTWardrobe::Keeper) && S->Player()->GetPiping() == 2 && !PC->Menu.HowToEarn(TEXT("OUTFIT"), bOpen).IsEmpty() && !bOpen
			&& PC->Menu.Items[TTWardrobe::Outfit].Value.Contains(TEXT("LOCKED")), PC->Menu.HowToEarn(TEXT("OUTFIT"), bOpen));
		Pick(TTWardrobe::Top, 9);
	});
	Shot(TEXT("w2_keeper"), 1.2f);
	Do(TEXT("wardrobe"), 0.2f, nullptr, [=]() { Pick(TTWardrobe::Outfit, TTWardrobe::Courier); });
	Shot(TEXT("w3_courier"), 1.2f);
	Do(TEXT("wardrobe"), 0.2f, nullptr, [=]() { Pick(TTWardrobe::Outfit, TTWardrobe::Runner); Pick(TTWardrobe::Top, 4); });
	Shot(TEXT("w4_runner"), 1.2f);
	Do(TEXT("wardrobe"), 0.2f, nullptr, [=]()
	{
		UTTProfile* Who = S->GM->Story->GetProfile();
		Tap(EKeys::Escape);
		S->Check(TEXT("what is not earned comes off, the rest stays"), PC->Menu.GetScreen() == ETTScreen::Hero && Who->GetLook(TTWardrobe::Outfit) == 0 && Who->GetLook(TTWardrobe::Hair) == 1 && S->Player()->GetPiping() == 0,
			FString::FromInt(Who->GetLook(TTWardrobe::Outfit)));
		Who->VaultsCleared = 3;
		PC->Menu.Selected = 3;
		Tap(EKeys::Enter);
		Pick(TTWardrobe::Outfit, TTWardrobe::Courier);
		// Things to put on have a page of their own.
		PC->Menu.Selected = PC->Menu.Items.IndexOfByPredicate([](const FTTMenuItem& I) { return I.Label == FTTMenu::ThingsLabel(); });
		Tap(EKeys::Enter);
		S->Check(TEXT("a page for hats and bags"), PC->Menu.GetScreen() == ETTScreen::Things && PC->Menu.Items.Num() == TTWardrobe::ItemCount + 2 && PutTile(TTWardrobe::Cap, 6) && PutTile(TTWardrobe::Glasses, 2) && PutTile(TTWardrobe::Neck, 1)
			&& PutTile(TTWardrobe::Vest, 2) && PutTile(TTWardrobe::Gloves, 2) && PutTile(TTWardrobe::Shoes, 1) && S->Player()->GetWornCount() == 4, FString::FromInt(S->Player()->GetWornCount()));
	});
	Shot(TEXT("w5_front"), 1.2f);
	Do(TEXT("wardrobe"), 0.2f, nullptr, [=]() { PutTile(TTWardrobe::Vest, 1); PutTile(TTWardrobe::Cap, 8); PutTile(TTWardrobe::Glasses, 3); PutTile(TTWardrobe::Neck, 3); });
	Shot(TEXT("w6_front"), 1.2f);
	Do(TEXT("wardrobe"), 0.2f, nullptr, [=]() { PutTile(TTWardrobe::Vest, 3); PutTile(TTWardrobe::Cap, 9); PutTile(TTWardrobe::Neck, 0); PutTile(TTWardrobe::Glasses, 1); PutTile(TTWardrobe::Back, 1); });
	Shot(TEXT("w7_back"), 1.2f);
	Do(TEXT("wardrobe"), 0.2f, nullptr, [=]()
	{
		UTTProfile* Who = S->GM->Story->GetProfile();
		Who->FoundItems = 1 << 10; // only the backpack is owned
		Tap(EKeys::Escape);
		S->Check(TEXT("what was not found comes off, the backpack stays"), PC->Menu.GetScreen() == ETTScreen::Wardrobe && S->Player()->GetWornCount() == 1 && Who->GetLook(TTWardrobe::Back) == 1 && Who->GetLook(TTWardrobe::Cap) == 0, FString::FromInt(S->Player()->GetWornCount()));
		Tap(EKeys::Escape);
		S->Check(TEXT("earned clothes stay on"), Who->GetLook(TTWardrobe::Outfit) == TTWardrobe::Courier && S->Player()->GetPiping() == 1, FString());
		Who->VaultsCleared = 0;
		Who->FoundItems = 0;
		Who->CheckLook();
		S->GM->Story->ApplyHero();
	});
	Do(TEXT("title"), 0.2f, [=]()
	{
		for (int32 K = 0; K < 2; ++K) // the page was opened a second time
		{
			PC->Menu.Selected = 4;
			Tap(EKeys::Enter);
		}
	}, [=]()
	{
		S->Check(TEXT("the choice is kept"), S->GM->Story->GetProfile()->bHeroChosen, FString());
		S->Check(TEXT("then comes the title"), PC->Menu.GetScreen() == ETTScreen::Title, FString());
		PC->Menu.Open(ETTScreen::Settings);
		bool bOffered = false;
		for (const FTTMenuItem& I : PC->Menu.Items) bOffered |= I.Label.Contains(TEXT("EXPLORER"));
		S->Check(TEXT("younger players cannot switch explorer mode off"), !bOffered, FString());
		Tap(EKeys::Escape);
		Choose(TEXT("START"));
		Tap(EKeys::Enter);
	});
	Do(TEXT("young plays"), 2.5f, nullptr, [=]()
	{
		S->Check(TEXT("START starts the game"), S->GM->Story->HasStarted() && !PC->Menu.IsOpen(), FString());
		S->GM->Wanted->ReportCrime(TTLogic::Crime::CopKilled, S->Player()->GetActorLocation());
		S->Check(TEXT("explorer: no weapons, robbers or police"), S->Player()->IsUnarmed() && Robbers() == 0 && S->GM->Wanted->GetWantedLevel() == 0, FString());
		const int32 Mag = S->Player()->GetAmmo(TTWeapons::Weapon::Pistol).Mag;
		Tap(EKeys::LeftMouseButton);
		Tap(EKeys::LeftMouseButton);
		S->Check(TEXT("explorer: clicks do not fire"), S->Player()->GetAmmo(TTWeapons::Weapon::Pistol).Mag == Mag, FString());
	});
	Do(TEXT("the radio"), 0.2f, nullptr, [=]()
	{
		const FTTRadioLine* L = S->GM->Story->GetLine();
		S->Check(TEXT("the radio calls the player by the name"), L && L->Text.Contains(TEXT("\uBBFC\uC900")) && L->Id == TEXT("Intro1_N"), L ? L->Id : FString(TEXT("silence")));
	});
	Shot(TEXT("m3_explorer"), 1.f);
	Do(TEXT("change in the pause"), 0.4f, [=]()
	{
		Tap(EKeys::Escape);
		PC->Menu.Open(ETTScreen::Hero);
		Tap(EKeys::Left);
		PC->Menu.Selected = 1;
		for (int32 K = 0; K < 9; ++K) Tap(EKeys::BackSpace);
	}, nullptr);
	Shot(TEXT("h4_pause"), 0.4f);
	Do(TEXT("back in the game"), 0.4f, [=]() { Tap(EKeys::Escape); Tap(EKeys::Escape); }, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		S->Check(TEXT("also later, and an empty name is Ember"), !PC->Menu.IsOpen() && !S->Player()->IsMan() && Who->HeroName == TTHero::DefaultName, Who->HeroName);
	});
	// The same session for a grown-up player.
	Do(TEXT("adult"), 0.2f, nullptr, [=]()
	{
		S->GM->Story->GetProfile()->SetAudience(TTStory::Audience::Unknown);
		PC->Menu.Open(ETTScreen::Age);
		Type(1990);
		Tap(EKeys::Down); Tap(EKeys::Down);
		Tap(EKeys::Enter);
		S->Check(TEXT("an adult gets the full game"), PC->Menu.GetScreen() == ETTScreen::Advice && !S->GM->Story->IsExplorer() && Robbers() == TTStory::ForVault(1).Robbers, FString::Printf(TEXT("%d robbers"), Robbers()));
	});
	Shot(TEXT("m4_advice"));
	Do(TEXT("back to title"), 0.2f, [=]() { Tap(EKeys::Enter); }, nullptr);
	Shot(TEXT("m5_title"));
	Do(TEXT("master"), 0.2f, nullptr, [=]()
	{
		Choose(FTTMenu::DifficultyLabel());
		constexpr int32 Last = TTStory::LevelCount - 1;
		for (int32 K = TTStory::NormalLevel; K < Last; ++K) Tap(EKeys::Right);
		S->Check(TEXT("MASTER 5 brings the whole crew"), S->GM->Story->GetProfile()->Level == Last && Robbers() == TTStory::ForVault(1, Last).Robbers && S->GM->Mission->GetMaze().W == TTStory::LevelFor(Last).Cells, FString::Printf(TEXT("level %d, %d robbers"), S->GM->Story->GetProfile()->Level, Robbers()));
	});
	Shot(TEXT("m5_level"));
	Do(TEXT("normal"), 0.2f, nullptr, [=]()
	{
		Choose(FTTMenu::DifficultyLabel());
		for (int32 K = 0; K < TTStory::LevelCount - 1; ++K) Tap(EKeys::Left);
		S->Check(TEXT("BEGINNER 1 has a small crew"), S->GM->Story->GetProfile()->Level == 0 && Robbers() == 3 && S->GM->Mission->GetMaze().W == TTStory::LevelFor(0).Cells, FString::Printf(TEXT("%d robbers"), Robbers()));
		for (int32 K = 0; K < TTStory::NormalLevel; ++K) Tap(EKeys::Right);
		S->Check(TEXT("back to NORMAL 1"), S->GM->Story->GetProfile()->Level == TTStory::NormalLevel && Robbers() == TTStory::ForVault(1).Robbers, FString::Printf(TEXT("%d robbers"), Robbers()));
	});
	Do(TEXT("modes"), 0.2f, nullptr, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		Choose(FTTMenu::ModeLabel());
		Tap(EKeys::Right);
		S->Check(TEXT("ZOMBIES is the second mode"), Who->IsZombies() && !Who->IsRoyale(), FString());
		Choose(FTTMenu::ModeLabel());
	});
	Shot(TEXT("r0_zombies"), 2.5f);
	Do(TEXT("modes"), 0.2f, nullptr, [=]()
	{
		Tap(EKeys::Right);
		Choose(FTTMenu::ModeLabel());
	});
	Shot(TEXT("r0_royale"));
	Do(TEXT("modes"), 0.2f, nullptr, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		S->Check(TEXT("BATTLE ROYALE the third"), Who->IsRoyale() && !Who->IsZombies() && PC->Menu.Items.ContainsByPredicate([](const FTTMenuItem& I) { return I.Label == TEXT("START THE MATCH"); }), FString());
		Choose(FTTMenu::CrowdLabel());
		Tap(EKeys::Right);
		S->Check(TEXT("50, 100, 150, 200, 300, 500, 1000 or 1500 rivals"), Who->RoyaleCrowd == 100, FString::FromInt(Who->RoyaleCrowd));
		for (int32 K = 0; K < TTRoyale::CrowdCount - 2; ++K) Tap(EKeys::Right);
		S->Check(TEXT("1500 is the most"), Who->RoyaleCrowd == 1500, FString::FromInt(Who->RoyaleCrowd));
	});
	Shot(TEXT("r0_title"));
	Do(TEXT("back to the heist"), 0.2f, nullptr, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		Choose(FTTMenu::CrowdLabel());
		Tap(EKeys::Right);
		Choose(FTTMenu::ModeLabel());
		Tap(EKeys::Right);
		S->Check(TEXT("and around to the heist"), !Who->IsRoyale() && !Who->IsZombies() && Who->RoyaleCrowd == 50 && Robbers() == TTStory::ForVault(1).Robbers, FString::Printf(TEXT("%d robbers"), Robbers()));
	});
	Do(TEXT("objective"), 0.2f, nullptr, [=]()
	{
		S->Check(TEXT("the first objective leads to the maze"), S->GM->Mission->GetObjectiveText() == TEXT("Go to the VAULT MAZE north of the city"), S->GM->Mission->GetObjectiveText());
	});
	Do(TEXT("ratings"), 0.2f, [=]() { PC->Menu.Open(ETTScreen::Ratings); }, nullptr);
	Shot(TEXT("m6_ratings"));
	Do(TEXT("credits"), 0.2f, [=]() { Tap(EKeys::Escape); PC->Menu.Open(ETTScreen::Credits); }, [=]()
	{
		S->Check(TEXT("the credits open"), PC->Menu.GetScreen() == ETTScreen::Credits && PC->Menu.Items.Num() == (S->GM->Story->IsExplorer() ? 1 : 4) && PC->Menu.Items.Last().Label == TEXT("BACK"), FString::FromInt(PC->Menu.Items.Num()));
	});
	Shot(TEXT("m6_credits"));
	Do(TEXT("controls"), 0.2f, [=]() { Tap(EKeys::Escape); PC->Menu.Open(ETTScreen::Controls); }, nullptr);
	Shot(TEXT("m7_controls"));
	Do(TEXT("settings"), 0.2f, [=]() { Tap(EKeys::Escape); PC->Menu.Open(ETTScreen::Settings); }, [=]()
	{
		const float Before = S->GM->Story->GetProfile()->Volume;
		Tap(EKeys::Left);
		S->Check(TEXT("left lowers the volume"), FMath::IsNearlyEqual(S->GM->Story->GetProfile()->Volume, Before - 0.1f, 0.01f), FString::Printf(TEXT("%.1f -> %.1f"), Before, S->GM->Story->GetProfile()->Volume));
		// Point at the second row and click its right half.
		const FBox2D Rect = PC->Menu.Items[1].Rect;
		const float Music = S->GM->Story->GetProfile()->MusicVolume;
		PC->Menu.Pointer = FVector2D(Rect.Min.X + Rect.GetSize().X * 0.9, Rect.GetCenter().Y);
		PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::MouseX, 1.f, 0.016f, 1, 0u));
		Tap(EKeys::LeftMouseButton);
		S->Check(TEXT("a click on the right arrow raises the music"), S->GM->Story->GetProfile()->MusicVolume > Music, FString::Printf(TEXT("%.1f -> %.1f"), Music, S->GM->Story->GetProfile()->MusicVolume));
	});
	Shot(TEXT("m8_settings"));
	Do(TEXT("picture quality"), 0.2f, nullptr, [=]()
	{
		UTTProfile* Profile = S->GM->Story->GetProfile();
		const int32 Row = PC->Menu.Items.IndexOfByPredicate([](const FTTMenuItem& I) { return I.Label == TEXT("PICTURE"); });
		const bool bThere = Row != INDEX_NONE && Profile->Picture == TTPicture::Auto && PC->Menu.Items[Row].Value.StartsWith(TEXT("AUTO ("));
		S->Check(TEXT("the picture can be chosen, and AUTO is the first choice"), bThere, FString());
		if (!bThere)
		{
			return;
		}
		PC->Menu.Selected = Row;
		bool bAll = true;
		FString Seen;
		for (int32 K = 0; K < TTPicture::Count; ++K)
		{
			Tap(EKeys::Right);
			const Scalability::FQualityLevels Now = Scalability::GetQualityLevels();
			bAll &= Profile->Picture == K && PC->Menu.Items[Row].Value == UTF8_TO_TCHAR(TTPicture::Qualities[K].Name)
				&& FMath::IsNearlyEqual(Now.ResolutionQuality, static_cast<float>(TTPicture::Qualities[K].Sharpness), 0.6f) && Now.GlobalIlluminationQuality == TTPicture::Qualities[K].Light && Now.ShadowQuality == TTPicture::Qualities[K].Shadows;
			Seen += FString::Printf(TEXT("%s %.0f %d %d  "), *PC->Menu.Items[Row].Value, Now.ResolutionQuality, Now.GlobalIlluminationQuality, Now.ShadowQuality);
		}
		S->Check(TEXT("every quality reaches the engine"), bAll, Seen);
		Tap(EKeys::Right);
		S->Check(TEXT("after the finest one comes AUTO again"), Profile->Picture == TTPicture::Auto, FString());
		PC->Menu.Selected = 0;
	});
	Do(TEXT("calm effects"), 0.2f, nullptr, [=]()
	{
		ATTEffects* FX = ATTEffects::Get(S->World);
		const UPointLightComponent* Light = FX->FindComponentByClass<UPointLightComponent>();
		UTTProfile* Profile = S->GM->Story->GetProfile();
		Profile->bCalmEffects = true;
		FX->MuzzleFlash(S->Player()->GetActorLocation(), FVector::ForwardVector);
		const bool bCalmDark = !Light->IsVisible();
		Profile->bCalmEffects = false;
		FX->MuzzleFlash(S->Player()->GetActorLocation(), FVector::ForwardVector);
		S->Check(TEXT("calm effects switch the muzzle flash off"), bCalmDark && Light->IsVisible(), FString());
	});
	Do(TEXT("play"), 0.5f, [=]() { Tap(EKeys::Escape); Choose(TEXT("START")); Tap(EKeys::Enter); }, [=]()
	{
		S->Check(TEXT("the tutorial starts with looking around"), S->GM->Story->GetLesson() == TTStory::Lesson::Look && !S->World->IsPaused(), FString());
	});
	Shot(TEXT("m9_lesson"), 2.5f);
	Do(TEXT("look"), 0.4f, [=]() { for (int32 K = 0; K < 10; ++K) PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::MouseX, 40.f, 0.016f, 1, 0u)); }, [=]()
	{
		S->Check(TEXT("looking ends the first lesson"), S->GM->Story->GetLesson() == TTStory::Lesson::Move, FString::FromInt(static_cast<int32>(S->GM->Story->GetLesson())));
		S->Key(EKeys::W, IE_Pressed);
	});
	Do(TEXT("walk"), 1.6f, nullptr, [=]()
	{
		S->Check(TEXT("walking ends the second"), S->GM->Story->GetLesson() == TTStory::Lesson::Sprint, FString());
		S->Key(EKeys::LeftShift, IE_Pressed);
	});
	Do(TEXT("run"), 1.6f, nullptr, [=]()
	{
		S->Key(EKeys::W, IE_Released);
		S->Key(EKeys::LeftShift, IE_Released);
		S->Check(TEXT("running ends the third"), S->GM->Story->GetLesson() == TTStory::Lesson::Torch, FString());
		S->Key(EKeys::Q, IE_Pressed);
	});
	Shot(TEXT("n1_torch"), 0.5f);
	Do(TEXT("burn"), 1.6f, nullptr, [=]()
	{
		S->Key(EKeys::Q, IE_Released);
		S->Check(TEXT("the torch ends the fourth"), S->GM->Story->GetLesson() == TTStory::Lesson::EnterCar, FString());
	});
	Do(TEXT("pause"), 0.3f, [=]() { Tap(EKeys::Escape); }, [=]()
	{
		S->Check(TEXT("Esc pauses"), S->World->IsPaused() && PC->Menu.GetScreen() == ETTScreen::Pause, FString());
	});
	Shot(TEXT("n2_pause"));
	Do(TEXT("level later"), 0.2f, nullptr, [=]()
	{
		S->GM->Story->GetProfile()->Level = 15;
		S->Check(TEXT("a run keeps its level"), S->GM->Mission->GetLevel() == TTStory::NormalLevel && Robbers() == TTStory::ForVault(1).Robbers && S->GM->Mission->GetMaze().W == TTMaze::NormalCells, FString());
	});
	Do(TEXT("restart vault"), 1.f, [=]() { Choose(TEXT("RESTART THE VAULT")); Tap(EKeys::Enter); }, [=]()
	{
		const float Dist = FVector::Dist2D(S->Player()->GetActorLocation(), S->GM->Mission->GetEntranceLocation());
		S->Check(TEXT("RESTART THE VAULT goes to the gate"), !S->World->IsPaused() && Dist < 300.f, FString::Printf(TEXT("%.0f cm"), Dist));
		S->Check(TEXT("the restarted run has the new level"), S->GM->Mission->GetLevel() == 15 && Robbers() == TTStory::ForVault(1, 15).Robbers && S->GM->Mission->GetMaze().W == TTStory::LevelFor(15).Cells, FString::Printf(TEXT("%d robbers"), Robbers()));
		S->Check(TEXT("being at the maze skips the car lessons"), S->GM->Story->GetLesson() == TTStory::Lesson::Aim, FString::FromInt(static_cast<int32>(S->GM->Story->GetLesson())));
	});
	Shot(TEXT("n3_gate"), 0.5f);
	Do(TEXT("vault"), 1.5f, [=]() { S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box)); }, [=]()
	{
		S->Check(TEXT("the coin ends the lesson about it"), S->GM->Story->GetLesson() == TTStory::Lesson::Escape, FString::FromInt(static_cast<int32>(S->GM->Story->GetLesson())));
		S->Teleport(S->GM->Mission->GetEntranceLocation());
	});
	Do(TEXT("done"), 1.f, nullptr, [=]()
	{
		S->Check(TEXT("bringing it out ends the tutorial"), S->GM->Story->GetLesson() == TTStory::Lesson::Done && S->GM->Story->GetProfile()->bTutorialDone, FString());
		S->Check(TEXT("and the part about the city follows"), S->GM->Story->GetPart() == TTLesson::Chapter::City && S->GM->Story->GetStep() == TTLesson::Step::GoInside && TTLesson::IsFinished(S->GM->Story->GetProfile()->Lessons, TTLesson::Chapter::Heist), FString::FromInt(S->GM->Story->GetProfile()->Lessons));
		S->Check(TEXT("progress is counted"), S->GM->Story->GetVault() == 2 && S->GM->Story->GetResult() && S->GM->Story->GetProfile()->BestScore > 0, FString::FromInt(S->GM->Story->GetProfile()->BestScore));
	});
	Shot(TEXT("n4_result"));
	Do(TEXT("share"), 0.4f, [=]() { Tap(EKeys::T); }, [=]()
	{
		S->Check(TEXT("T shares the result"), PC->Menu.GetScreen() == ETTScreen::Share && PC->Menu.Items.Num() == 6, FString::FromInt(PC->Menu.Items.Num()));
		Tap(EKeys::Enter);
		S->Check(TEXT("the text is ready to be posted"), PC->Menu.Shared.StartsWith(TEXT("https://x.com/intent/post?text=I%20brought")) && PC->Menu.Shared.Contains(TEXT("vault%201%20in")), PC->Menu.Shared);
	});
	Shot(TEXT("s1_share"));
	Do(TEXT("save the picture"), 1.5f, [=]()
	{
		PC->Menu.Selected = 4;
		Tap(EKeys::Enter);
	}, [=]()
	{
		const int64 Size = IFileManager::Get().FileSize(*PC->Menu.Shared);
		S->Check(TEXT("the picture is saved"), Size > 50000, FString::Printf(TEXT("%s, %lld bytes"), *PC->Menu.Shared, Size));
	});
	Do(TEXT("share as a child"), 0.2f, [=]()
	{
		Tap(EKeys::Escape);
		S->GM->Story->GetProfile()->SetAudience(TTStory::Audience::Younger);
		Tap(EKeys::Escape);
		Choose(TEXT("SHARE THE LAST RESULT"));
		Tap(EKeys::Enter);
	}, [=]()
	{
		S->Check(TEXT("younger players get the picture, but no networks"), PC->Menu.GetScreen() == ETTScreen::Share && PC->Menu.Items.Num() == 2, FString::FromInt(PC->Menu.Items.Num()));
	});
	Shot(TEXT("s2_young"));
	// Whoever gave a wrong year can answer again: the title says how, and the settings do it.
	Do(TEXT("ask again"), 0.3f, [=]()
	{
		UTTProfile* Who = S->GM->Story->GetProfile();
		Who->MusicVolume = 0.2f;
		PC->Menu.Open(ETTScreen::Settings);
		S->Check(TEXT("no other mode for younger players"), !PC->Menu.Items.ContainsByPredicate([](const FTTMenuItem& I) { return I.Label == FTTMenu::ModeLabel(); }), FString());
		Choose(FTTMenu::DeleteLabel());
		Tap(EKeys::Enter);
		S->Check(TEXT("nothing is deleted at the first press"), PC->Menu.GetScreen() == ETTScreen::Settings && Who->VaultsCleared > 0 && PC->Menu.Items[PC->Menu.Selected].Label == FTTMenu::SureLabel(), PC->Menu.Items[PC->Menu.Selected].Label);
		Choose(TEXT("RADIO SUBTITLES"));
		Tap(EKeys::Enter);
		Choose(FTTMenu::DeleteLabel());
		S->Check(TEXT("something else in between takes it back"), PC->Menu.Selected != INDEX_NONE && Who->VaultsCleared > 0, FString::FromInt(PC->Menu.Selected));
	}, nullptr);
	Shot(TEXT("d1_delete"));
	Do(TEXT("delete"), 0.5f, [=]() { Choose(FTTMenu::DeleteLabel()); Tap(EKeys::Enter); Tap(EKeys::Enter); }, [=]()
	{
		const UTTProfile* Who = S->GM->Story->GetProfile();
		S->Check(TEXT("after the second press the year is asked again"), PC->Menu.GetScreen() == ETTScreen::Age && Who->GetAudience() == TTStory::Audience::Unknown && PC->Menu.Year.IsEmpty(), FString());
		S->Check(TEXT("results and settings are as in a new game"), Who->VaultsCleared == 0 && Who->BestScore == 0 && Who->bSubtitles && FMath::IsNearlyEqual(Who->MusicVolume, 0.5f) && Who->HeroName == TTHero::DefaultName, FString::Printf(TEXT("%d vaults, music %.1f"), Who->VaultsCleared, Who->MusicVolume));
		S->Check(TEXT("until then nobody is armed again"), S->GM->Story->IsExplorer() && Robbers() == 0, FString::Printf(TEXT("%d robbers"), Robbers()));
		Type(ThisYear - 9);
		Tap(EKeys::Down); Tap(EKeys::Down);
		Tap(EKeys::Enter);
		PC->Menu.Open(ETTScreen::Title);
	});
	Shot(TEXT("d2_young"));
	Do(TEXT("full game"), 0.5f, [=]()
	{
		UTTProfile* Who = S->GM->Story->GetProfile();
		Who->SetAudience(TTStory::Audience::OldEnough);
		Who->bExplorer = true;
		PC->Menu.Open(ETTScreen::Title);
		Choose(FTTMenu::FullGameLabel());
		Tap(EKeys::Enter);
	}, [=]()
	{
		S->Check(TEXT("the title leads back to the full game"), !S->GM->Story->IsExplorer() && PC->Menu.Items.ContainsByPredicate([](const FTTMenuItem& I) { return I.Label == FTTMenu::ModeLabel(); })
			&& !PC->Menu.Items.ContainsByPredicate([](const FTTMenuItem& I) { return I.Label == FTTMenu::FullGameLabel(); }), FString::FromInt(PC->Menu.Items.Num()));
	});

	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The tutorial after the first vault: every part from its page, step by step with the keys of a player. With -SkipIntro; -Shots=<folder>: also pictures.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTLessonTest, "TimeTorch.Lessons.Parts",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTLessonTest::RunTest(const FString& Parameters)
{
	using Chapter = TTLesson::Chapter;
	using Step = TTLesson::Step;
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	P->bRealTime = true; // the pages pause the world
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	ATTStoryDirector* Story = S->GM->Story;
	UTTProfile* Who = Story->GetProfile();
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	const FVector Street = S->Player()->GetActorLocation();
	const float Ahead = static_cast<float>(S->Player()->GetActorRotation().Yaw);
	struct FNotes { int32 House = INDEX_NONE; int32 Money = 0; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }, 0.5f, nullptr});
	};
	auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	auto Choose = [PC](const FString& Label) { PC->Menu.Selected = PC->Menu.Items.IndexOfByPredicate([&Label](const FTTMenuItem& I) { return I.Label == Label; }); return PC->Menu.Selected != INDEX_NONE; };
	auto Has = [PC](const FString& Label) { return PC->Menu.Items.ContainsByPredicate([&Label](const FTTMenuItem& I) { return I.Label == Label; }); };
	auto TitleOf = [](Chapter C) { return FString(UTF8_TO_TCHAR(TTLesson::TextFor(C).Title)); };
	auto Now = [Story]() { return Story->GetPart() == Chapter::Count ? FString(TEXT("nothing")) : FString(UTF8_TO_TCHAR(TTLesson::TextFor(Story->GetStep()).Title)); };
	auto Is = [=](const TCHAR* What, Step Which) { S->Check(What, Story->GetPart() != Chapter::Count && Story->GetStep() == Which, Now()); };
	/** From the pause menu, with the keys. */
	auto Begin = [=](Chapter C)
	{
		Do(TEXT("the page"), 0.3f, [=]() { Tap(EKeys::Escape); Choose(FTTMenu::TutorialLabel()); Tap(EKeys::Enter); }, [=]()
		{
			S->Check(TEXT("the tutorial has a page"), PC->Menu.GetScreen() == ETTScreen::Tutorial && PC->Menu.Items.Num() == TTLesson::Chapters + 1 && S->World->IsPaused(), FString::FromInt(PC->Menu.Items.Num()));
		});
		if (C == Chapter::City) Shot(TEXT("l_page"));
		Do(TEXT("the part"), 1.f, [=]() { N->Money = Who->Money; if (Choose(TitleOf(C))) Tap(EKeys::Enter); }, [=]()
		{
			S->Check(*(TitleOf(C) + TEXT(" begins")), Story->GetPart() == C && Story->GetPartStep() == 0 && Story->IsLearning() && !S->World->IsPaused(), Now());
		});
	};
	auto Finished = [=](Chapter C)
	{
		S->Check(*(TitleOf(C) + TEXT(" is finished and paid")), Story->GetPart() == Chapter::Count && TTLesson::IsFinished(Who->Lessons, C) && Who->Money >= N->Money + TTLesson::Prize, FString::Printf(TEXT("%s, $%d, before $%d"), *Now(), Who->Money, N->Money));
	};
	auto Enter = [=]()
	{
		const TTHouse::Post Post = TTHouse::KeeperAt(All[N->House]);
		S->Teleport(TT::ToVector(Post.Front, 115.0), static_cast<float>(TT::ToVector(Post.At - Post.Front).Rotation().Yaw));
	};
	/** Somebody who is switched off by the player. */
	auto Beat = [=](TFunction<bool(ATTRobber*)> Fits)
	{
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			if (!It->IsDead() && Fits(*It))
			{
				FDamageEvent Event;
				It->TakeDamage(1e5f, Event, PC, S->Player());
				return;
			}
		}
	};

	double Least = 1e12;
	for (int32 K = 0; K < static_cast<int32>(All.size()); ++K)
	{
		const double Away = FVector::Dist2D(TT::ToVector(All[K].At), Street);
		if (static_cast<int32>(TTHouse::KindOf(All[K])) == 0 && Away < Least) { Least = Away; N->House = K; }
	}
	Do(TEXT("nothing by itself"), 1.f, nullptr, [=]()
	{
		S->Check(TEXT("whoever knows everything is left alone"), Story->GetPart() == Chapter::Count && !Story->IsTeaching(), Now());
		Who->Lessons = TTLesson::Finish(0, Chapter::Heist);
	});

	// ---- the city
	Begin(Chapter::City);
	Do(TEXT("the marker"), 0.6f, nullptr, [=]()
	{
		const FVector* Goal = Story->GetPartGoal();
		S->Check(TEXT("a marker shows the next door"), Goal && FVector::Dist2D(*Goal, S->Player()->GetActorLocation()) < 12000.0, Goal ? Goal->ToCompactString() : TEXT("none"));
	});
	Shot(TEXT("l_city"));
	Do(TEXT("inside"), 2.f, Enter, [=]()
	{
		Is(TEXT("a house is entered"), Step::Climb);
		const FVector* Goal = Story->GetPartGoal();
		S->Check(TEXT("the marker shows the stairs"), Goal && S->GM->Houses->At(*Goal) == N->House, Goal ? Goal->ToCompactString() : TEXT("none"));
	});
	Shot(TEXT("l_stairs"));
	Do(TEXT("upstairs"), 2.f, [=]() { S->Teleport(TT::ToVector(TTHouse::StairsOf(All[N->House]).Top(), 115.0 + TTHouse::Storey)); }, [=]() { Is(TEXT("the next floor"), Step::Take); });
	Do(TEXT("a thing"), 2.f, [=]()
	{
		const FVector* Goal = Story->GetPartGoal();
		// A floor may be empty; then the marker shows another one of this house, never the neighbours.
		int32 Here = 0;
		for (TActorIterator<ATTPickup> It(S->World); It; ++It) Here += !It->IsToken() && S->GM->Houses->At(It->GetActorLocation()) == N->House && S->GM->Houses->LevelAt(N->House, It->GetActorLocation()) == 1 ? 1 : 0;
		const int32 Level = Goal ? S->GM->Houses->LevelAt(N->House, *Goal) : -1;
		S->Check(TEXT("the marker shows a thing in this house, on this floor if there is one"), Goal && S->GM->Houses->At(*Goal) == N->House && (Level == 1 || Here == 0), FString::Printf(TEXT("%s, floor %d, %d things on this one"), Goal ? *Goal->ToCompactString() : TEXT("none"), Level, Here));
		if (Goal) S->Teleport(FVector(Goal->X, Goal->Y, 115.0 + Level * TTHouse::Storey));
	}, [=]() { Is(TEXT("a thing is taken"), Step::Talk); });
	// Guests walk about: next to one of them once more just before the key.
	auto Beside = [=]()
	{
		for (const TWeakObjectPtr<ATTGuest>& G : S->GM->Folk->GetPeople())
		{
			if (G.IsValid() && G->GetTask() == ETTTask::Guest && G->GetHouse() == N->House && G->GetLevel() == 1)
			{
				S->Teleport(G->GetActorLocation() + FVector(110.0, 0.0, 0.0), 180.f);
				return;
			}
		}
	};
	Do(TEXT("next to somebody"), 1.4f, Beside, nullptr);
	Do(TEXT("next to somebody"), 0.15f, Beside, nullptr);
	Do(TEXT("a talk"), 0.4f, [=]() { Tap(EKeys::F); }, [=]() { Is(TEXT("F talks"), Step::Shop); });
	Do(TEXT("the counter"), 1.4f, Enter, [=]()
	{
		const FVector* Goal = Story->GetPartGoal();
		S->Check(TEXT("the marker shows the counter"), Goal && FVector::Dist2D(*Goal, S->Player()->GetActorLocation()) < 200.0, Goal ? Goal->ToCompactString() : TEXT("none"));
		Tap(EKeys::F);
	});
	Do(TEXT("the shop"), 0.4f, nullptr, [=]() { S->Check(TEXT("the shop opens"), PC->Menu.GetScreen() == ETTScreen::Shop, FString()); Tap(EKeys::Escape); });
	Do(TEXT("the bag"), 1.4f, nullptr, [=]() { Is(TEXT("a shop is visited"), Step::Bag); Tap(EKeys::I); });
	Do(TEXT("the bag"), 0.4f, nullptr, [=]() { S->Check(TEXT("the items open"), PC->Menu.GetScreen() == ETTScreen::Bag, FString()); Tap(EKeys::Escape); });
	Do(TEXT("character"), 1.4f, nullptr, [=]() { Is(TEXT("the bag was open"), Step::Dress); Tap(EKeys::C); });
	Do(TEXT("things"), 0.4f, nullptr, [=]() { S->Check(TEXT("the character window opens"), PC->Menu.GetScreen() == ETTScreen::Things, FString()); Tap(EKeys::Escape); });
	Do(TEXT("photo"), 1.4f, nullptr, [=]() { Is(TEXT("the character window was open"), Step::Photo); Tap(EKeys::V); });
	Do(TEXT("click"), 1.2f, [=]() { if (Choose(TEXT("TAKE THE PHOTO"))) Tap(EKeys::Enter); }, [=]() { Tap(EKeys::Escape); Tap(EKeys::Escape); });
	Do(TEXT("the city is known"), 1.6f, nullptr, [=]() { Finished(Chapter::City); S->Check(TEXT("the weapons do not begin by themselves"), Story->GetPart() == Chapter::Count, Now()); });
	Shot(TEXT("l_done"));

	// ---- the weapons
	Begin(Chapter::Weapons);
	auto Awake = [S]() { int32 Hunting = 0; for (TActorIterator<ATTRobber> It(S->World); It; ++It) Hunting += !It->IsDead() && It->IsHunting(); return Hunting; };
	Do(TEXT("asleep"), 2.5f, [=]() { S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Entrance), 0.f); }, [=]()
	{
		S->Check(TEXT("nobody at the gate moves"), Story->IsPractice() && Awake() == 0, FString::Printf(TEXT("%d awake"), Awake()));
		S->Teleport(S->GM->Mission->GetEntranceLocation(), 0.f);
		Tap(EKeys::One); // whatever was found in the house before: a shotgun or a sniper rifle is too slow for these three shots
		S->Key(EKeys::RightMouseButton, IE_Pressed);
	});
	Do(TEXT("aim"), 1.4f, nullptr, [=]() { Is(TEXT("the right mouse button aims"), Step::Fire); });
	Shot(TEXT("l_weapons"));
	for (int32 K = 0; K < 3; ++K) Do(TEXT("fire"), 0.5f, [=]() { Tap(EKeys::LeftMouseButton); }, nullptr);
	Do(TEXT("reload"), 0.4f, nullptr, [=]() { Is(TEXT("three shots"), Step::Reload); S->Check(TEXT("they sleep through the shots"), Awake() == 0, FString::Printf(TEXT("%d awake"), Awake())); Tap(EKeys::R); });
	Do(TEXT("change"), 1.4f, nullptr, [=]() { Is(TEXT("R reloads"), Step::Change); Tap(EKeys::Two); });
	Do(TEXT("awake"), 1.6f, nullptr, [=]()
	{
		S->Key(EKeys::RightMouseButton, IE_Released);
		Is(TEXT("another weapon"), Step::Beat);
		S->Check(TEXT("now they are awake"), Awake() > 0, FString::Printf(TEXT("%d awake"), Awake()));
	});
	Do(TEXT("one off"), 1.4f, [=]() { Beat([](ATTRobber*) { return true; }); }, [=]() { Finished(Chapter::Weapons); });

	// ---- the zombies
	Begin(Chapter::Zombies);
	Do(TEXT("light"), 2.2f, [=]() { S->Check(TEXT("with their mode"), Story->IsZombies(), FString()); S->Teleport(Street, Ahead); S->Key(EKeys::Q, IE_Pressed); }, [=]() { S->Key(EKeys::Q, IE_Released); Is(TEXT("the light burns"), Step::Away); });
	Shot(TEXT("l_zombies"));
	Do(TEXT("run"), 5.5f, [=]() { S->Key(EKeys::W, IE_Pressed); S->Key(EKeys::LeftShift, IE_Pressed); }, [=]() { S->Key(EKeys::W, IE_Released); S->Key(EKeys::LeftShift, IE_Released); Is(TEXT("away from them"), Step::Noise); });
	Do(TEXT("noise"), 1.4f, [=]() { Tap(EKeys::LeftMouseButton); }, [=]() { Is(TEXT("one shot"), Step::Rest); });
	Do(TEXT("rest"), 1.4f, [=]() { Beat([](ATTRobber* R) { return R->IsA<ATTZombie>(); }); }, [=]() { Finished(Chapter::Zombies); });

	// ---- the battle royale
	Begin(Chapter::Royale);
	// A weapon that lies in a house: whoever takes it is under cover as well.
	Do(TEXT("a weapon"), 1.6f, [=]()
	{
		const FVector* Goal = Story->GetPartGoal();
		S->Check(TEXT("a match, and the marker shows a weapon"), S->GM->Royale->IsOn() && Goal, Goal ? Goal->ToCompactString() : TEXT("none"));
		if (Goal) S->Teleport(FVector(Goal->X, Goal->Y, S->Player()->GetActorLocation().Z));
	}, [=]() { S->Check(TEXT("a better weapon"), Story->GetPart() == Chapter::Royale && (Story->GetStep() == Step::Cover || Story->GetStep() == Step::Ring), Now()); });
	Shot(TEXT("l_royale"));
	// When the house stands in the ring the next step may be over as well.
	Do(TEXT("cover"), 1.6f, Enter, [=]() { S->Check(TEXT("a house is cover"), Story->GetPart() == Chapter::Royale && (Story->GetStep() == Step::Ring || Story->GetStep() == Step::Win), Now()); });
	Do(TEXT("the ring"), 1.6f, [=]() { S->Teleport(TT::ToVector(S->GM->Royale->GetMatch().Circle.NextMiddle, 115.0)); }, [=]() { Is(TEXT("inside the ring"), Step::Win); });
	Do(TEXT("next to one"), 1.f, [=]()
	{
		for (const TTRoyale::Rival& R : S->GM->Royale->GetMatch().Rivals)
		{
			if (R.Health > 0.0) { S->Teleport(TT::ToVector(R.At, 115.0) + FVector(500.0, 0.0, 0.0), 180.f); break; }
		}
	}, nullptr);
	Do(TEXT("one of them"), 1.4f, [=]() { Beat([](ATTRobber* R) { return R->IsA<ATTRival>(); }); }, [=]() { Finished(Chapter::Royale); });

	// ---- skipping, and younger players
	Do(TEXT("back to the heist"), 0.6f, [=]() { Who->bZombies = Who->bRoyale = false; Who->Lessons = TTLesson::Finish(0, Chapter::Heist); Story->ApplyModeIfChanged(); }, [=]() { Is(TEXT("what is new begins by itself"), Step::GoInside); });
	Do(TEXT("skip"), 0.6f, [=]() { Tap(EKeys::Escape); S->Check(TEXT("it can be skipped"), Has(TEXT("SKIP THE TUTORIAL")) && !Has(FTTMenu::TutorialLabel()), FString()); Choose(TEXT("SKIP THE TUTORIAL")); Tap(EKeys::Enter); }, [=]()
	{
		S->Check(TEXT("for good, and only in this mode"), Story->GetPart() == Chapter::Count && TTLesson::IsSettled(Who->Lessons, Chapter::City) && !TTLesson::IsFinished(Who->Lessons, Chapter::City) && !TTLesson::IsSettled(Who->Lessons, Chapter::Zombies), FString::FromInt(Who->Lessons));
	});
	Do(TEXT("explorer"), 0.4f, [=]() { Who->bExplorer = true; Story->ApplyModeIfChanged(); Tap(EKeys::Escape); Choose(FTTMenu::TutorialLabel()); Tap(EKeys::Enter); }, [=]()
	{
		S->Check(TEXT("explorers learn about the vault and the city"), PC->Menu.GetScreen() == ETTScreen::Tutorial && PC->Menu.Items.Num() == 3 && Has(TitleOf(Chapter::City)) && !Has(TitleOf(Chapter::Weapons)), FString::FromInt(PC->Menu.Items.Num()));
		Who->bExplorer = false;
		PC->Menu.Close();
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The mode ZOMBIES: maze and city, there and back. Options as for the menu test, with -SkipIntro.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTZombieTest, "TimeTorch.Zombies.Mode",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTZombieTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({Name, nullptr, 0.1f, [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }});
		S->Steps.Add({Name, nullptr, 0.4f, nullptr});
	};
	auto Count = [S](bool bZombies) { int32 N = 0; for (TActorIterator<ATTRobber> It(S->World); It; ++It) N += !It->IsDead() && It->IsA<ATTZombie>() == bZombies ? 1 : 0; return N; };
	auto Driving = [S]() { int32 N = 0; for (TActorIterator<ATTVehicle> It(S->World); It; ++It) N += It->HasAIDriver() ? 1 : 0; return N; };
	auto InStreets = [S]() { int32 N = 0; for (const TWeakObjectPtr<ATTZombie>& Z : S->GM->Traffic->GetZombies()) N += Z.IsValid() && !Z->IsDead() ? 1 : 0; return N; };
	/** The nearest living one in the maze. */
	auto Nearest = [S](TTWeapons::RobberType Type)
	{
		ATTZombie* Best = nullptr;
		for (TActorIterator<ATTZombie> It(S->World); It; ++It)
		{
			if (!It->IsDead() && It->GetType() == Type && S->GM->Mission->IsInMaze(It->GetActorLocation(), 0.f)
				&& (!Best || FVector::DistSquared2D(It->GetActorLocation(), S->GM->Mission->GetEntranceLocation()) < FVector::DistSquared2D(Best->GetActorLocation(), S->GM->Mission->GetEntranceLocation()))) Best = *It;
		}
		return Best;
	};
	UTTProfile* Who = S->GM->Story->GetProfile();
	TSharedPtr<TWeakObjectPtr<ATTZombie>> One = MakeShared<TWeakObjectPtr<ATTZombie>>();

	Do(TEXT("heist"), 2.f, nullptr, [=]()
	{
		S->Check(TEXT("the heist has machines, traffic and people"), Count(false) > 0 && Count(true) == 0 && Driving() > 10 && S->CountPeds() > 20, FString::Printf(TEXT("%d machines, %d cars, %d people"), Count(false), Driving(), S->CountPeds()));
		Who->bZombies = true;
		S->GM->Story->ApplyMode();
	});
	Do(TEXT("zombies"), 8.f, nullptr, [=]()
	{
		const int32 Wanted = TTZombie::SkillFor(1, S->GM->Mission->GetLevel()).Robbers;
		S->Check(TEXT("a horde instead of the machines"), Count(false) == 0 && Count(true) - InStreets() == Wanted, FString::Printf(TEXT("%d machines, %d zombies in the maze, %d wanted"), Count(false), Count(true) - InStreets(), Wanted));
		S->Check(TEXT("nobody else is in the streets"), Driving() == 0 && S->CountPeds() == 0 && S->GM->Environment->IsNight(), FString::Printf(TEXT("%d cars, %d people"), Driving(), S->CountPeds()));
		S->Check(TEXT("zombies walk in the city"), InStreets() >= 5 && InStreets() <= TTZombie::InTheStreets, FString::FromInt(InStreets()));
		S->Player()->SetCanBeDamaged(true);
	});
	Shot(TEXT("z1_city"));
	Do(TEXT("noise"), 2.5f, [=]()
	{
		ATTZombie* Z = nullptr;
		for (const TWeakObjectPtr<ATTZombie>& W : S->GM->Traffic->GetZombies()) if (W.IsValid() && !W->IsDead()) Z = W.Get();
		if (!Z) return;
		*One = Z;
		Z->SetActorLocation(S->Player()->GetActorLocation() + S->Player()->GetActorForwardVector() * 700.f, false, nullptr, ETeleportType::TeleportPhysics);
		S->HealthMark = S->Player()->GetHealth();
		S->GM->Traffic->PanicAround(S->Player()->GetActorLocation(), 3500.f);
	}, [=]()
	{
		S->Check(TEXT("a shot calls them"), One->IsValid() && (*One)->IsHunting(), FString());
	});
	Shot(TEXT("z2_near"));
	Do(TEXT("bare hands"), 6.f, nullptr, [=]()
	{
		S->Check(TEXT("one hears how they drag their feet"), S->GM->Effects->WasPlayed(TEXT("S_Drag")), FString());
		S->Check(TEXT("they hurt with bare hands"), S->Player()->GetHealth() < S->HealthMark, FString::Printf(TEXT("%.0f to %.0f"), S->HealthMark, S->Player()->GetHealth()));
		S->Player()->SetCanBeDamaged(false);
		if (One->IsValid())
		{
			FDamageEvent Event;
			(*One)->TakeDamage(5000.f, Event, S->World->GetFirstPlayerController(), S->Player());
		}
	});
	Do(TEXT("sent home"), 3.f, nullptr, [=]()
	{
		S->Check(TEXT("who is beaten goes home in sparks"), !One->IsValid() || ((*One)->IsDead() && (*One)->IsHidden()), FString());
		// In front of a slow one in the maze, seen from behind.
		ATTZombie* Z = Nearest(TTWeapons::RobberType::Thug);
		*One = Z;
		if (Z) S->Teleport(Z->GetActorLocation() - Z->GetActorForwardVector() * 450.f, Z->GetActorRotation().Yaw);
	});
	Do(TEXT("torch"), 1.2f, [=]() { S->Key(EKeys::Q, IE_Pressed); }, [=]()
	{
		S->Key(EKeys::Q, IE_Released);
		S->Check(TEXT("the light of the torch calls them"), One->IsValid() && (*One)->IsHunting(), FString());
	});
	Shot(TEXT("z3_maze"));
	Do(TEXT("giant"), 0.7f, [=]()
	{
		if (ATTZombie* Z = Nearest(TTWeapons::RobberType::Boss)) S->Teleport(S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box), (Z->GetActorLocation() - S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box)).Rotation().Yaw);
	}, [=]() { S->Check(TEXT("the giant is next to the coin"), Nearest(TTWeapons::RobberType::Boss) != nullptr, FString()); });
	Shot(TEXT("z4_giant"));
	Do(TEXT("out"), 1.5f, [=]() { S->Teleport(S->GM->Mission->GetEntranceLocation()); }, [=]()
	{
		const FTTResult* R = S->GM->Story->GetResult();
		S->Check(TEXT("the coin wakes them up, the best heist stays"), R && R->bZombies && Who->BestScore == 0, FString::Printf(TEXT("best %d"), Who->BestScore));
	});
	Shot(TEXT("z5_result"));
	Do(TEXT("back"), 9.f, [=]()
	{
		Who->bZombies = false;
		S->GM->Story->ApplyMode();
	}, [=]()
	{
		S->Check(TEXT("back in the heist: machines, traffic, people, daylight"), Count(true) == 0 && Driving() > 3 && S->CountPeds() > 10 && !S->GM->Environment->IsNight(), FString::Printf(TEXT("%d zombies, %d cars, %d people"), Count(true), Driving(), S->CountPeds()));
	});
	Do(TEXT("young"), 2.f, [=]()
	{
		Who->bZombies = true;
		Who->SetAudience(TTStory::Audience::Younger);
		S->GM->Story->ApplyMode();
	}, [=]()
	{
		S->Check(TEXT("never for younger players"), S->GM->Story->IsExplorer() && !S->GM->Story->IsZombies() && Count(true) == 0, FString());
	});

	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The walls of the maze on every tier: hedge, brick, stone, steel, obsidian. Options as for the zombies.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTWallTest, "TimeTorch.Walls.Tiers",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTWallTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), nullptr, 0.1f, [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }});
		S->Steps.Add({TEXT("picture"), nullptr, 0.4f, nullptr});
	};
	for (int32 Tier = 0; Tier < TTStory::TierCount; ++Tier)
	{
		S->Steps.Add({TEXT("tier"), [S, Tier]()
		{
			S->GM->Story->GetProfile()->Level = static_cast<uint8>(Tier * TTStory::StepsPerTier);
			S->GM->RestartVault();
			S->Teleport(S->GM->Mission->GetEntranceLocation() + FVector(-1100.f, 0.f, 100.f));
		}, 4.f, [S, Tier]()
		{
			const UInstancedStaticMeshComponent* Walls = S->GM->Mission->GetWalls();
			const UMaterialInterface* Surface = Walls ? Walls->GetMaterial(0) : nullptr;
			const FString Name = Surface ? Surface->GetName() : TEXT("nothing");
			S->Check(TEXT("every tier has its own walls"), Name == FString::Printf(TEXT("M_Wall%d"), Tier) && Walls->GetInstanceCount() > 20, FString::Printf(TEXT("%s, %d pieces, %s"), *Name, Walls ? Walls->GetInstanceCount() : 0, UTF8_TO_TCHAR(TTStory::WallsFor(S->GM->Mission->GetLevel()).Maze)));
		}});
		Shot(FString::Printf(TEXT("w%d_gate"), Tier));
		S->Steps.Add({TEXT("inside"), [S]()
		{
			for (TActorIterator<ATTRobber> It(S->World); It; ++It) It->SetActorHiddenInGame(true);
			// Along the first corridor.
			const TTMaze::Maze& Maze = S->GM->Mission->GetMaze();
			const FVector Here = S->GM->Mission->CellWorld(Maze.Entrance);
			const std::vector<TTMaze::Cell> Way = TTMaze::Path(Maze, Maze.Entrance, Maze.Box);
			const FVector Next = S->GM->Mission->CellWorld(Way[FMath::Min<size_t>(2, Way.size() - 1)]);
			S->Teleport(Here, static_cast<float>((Next - Here).Rotation().Yaw) + 14.f);
		}, 3.f, nullptr});
		Shot(FString::Printf(TEXT("w%d_in"), Tier));
	}
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Shop signs, posters, billboards and the icons of the HUD. Options as for the zombies.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTStreetTest, "TimeTorch.Street.Signs",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTStreetTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);

	// What hangs in the city, by the name of its layer.
	TMap<FString, UInstancedStaticMeshComponent*> Layers;
	for (TActorIterator<ATTCityGenerator> It(S->World); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> All(*It);
		for (UInstancedStaticMeshComponent* C : All) Layers.Add(C->GetName(), C);
	}
	struct FKind { const TCHAR* Name; const TCHAR* Material; int32 Least, Drawn; };
	for (const FKind& K : {FKind{TEXT("Shops"), TEXT("M_Signs"), 300, TTStreet::Shops}, FKind{TEXT("Boards"), TEXT("M_Signs"), 20, TTStreet::Boards}, FKind{TEXT("Posters"), TEXT("M_Posters"), 200, TTStreet::Posters}})
	{
		const UInstancedStaticMeshComponent* C = Layers.FindRef(K.Name);
		const FString Surface = C && C->GetMaterial(0) ? C->GetMaterial(0)->GetName() : FString();
		const int32 Count = C ? C->GetInstanceCount() : 0;
		TSet<FVector2D> Seen;
		int32 Loose = 0;
		for (int32 I = 0; I < Count; ++I)
		{
			const float* Data = &C->PerInstanceSMCustomData[I * 5];
			Seen.Add(FVector2D(Data[0], Data[1]));
			FTransform Where;
			C->GetInstanceTransform(I, Where, true);
			const FVector Out = Where.GetRotation().GetForwardVector(), At = Where.GetLocation();
			// Signs and posters are on a wall; billboards stand on their legs, and nobody runs into a bus stop.
			FHitResult Hit;
			if (K.Drawn != TTStreet::Boards && Data[4] < 0.5f && !S->World->LineTraceSingleByChannel(Hit, At + Out * 5.0, At - Out * 30.0, ECC_Visibility))
			{
				++Loose;
				UE_LOG(LogTemp, Display, TEXT("PLAYTEST in the air: %s %d at %s, looks to %s"), K.Name, I, *At.ToString(), *Out.ToString());
			}
		}
		S->Check(*FString::Printf(TEXT("%s hang in the streets, every drawing is used"), K.Name), Count >= K.Least && Surface == K.Material && Seen.Num() == K.Drawn && Loose == 0,
			FString::Printf(TEXT("%d with %d drawings, %s, %d in the air"), Count, Seen.Num(), *Surface, Loose));
	}
	// In the editor a picture that has just been made is still being packed for some seconds.
	S->Steps.Add({TEXT("pictures"), []() { TTArt::Picture(TEXT("T_Modes")); }, 3.f, [S]()
	{
#if WITH_EDITOR
		for (const TCHAR* Name : {TEXT("T_Icons"), TEXT("T_Modes")}) if (UTexture2D* Made = TTArt::Picture(Name)) Made->BlockOnAnyAsyncBuild();
#endif
		const UTexture2D* Icons = TTArt::Picture(TEXT("T_Icons"));
		const UTexture2D* Modes = TTArt::Picture(TEXT("T_Modes"));
		S->Check(TEXT("the pictures for the HUD are there in full"), Icons && Modes && Icons->GetSizeX() == 1024 && Icons->GetSizeY() == 1024 && Modes->GetSizeX() == 1024 && Modes->GetSizeY() == 2048,
			Icons && Modes ? FString::Printf(TEXT("%d x %d, %d x %d"), Icons->GetSizeX(), Icons->GetSizeY(), Modes->GetSizeX(), Modes->GetSizeY()) : FString(TEXT("missing")));
	}});

	ACameraActor* Eye = S->World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
	Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
	/** In front of a panel: how far, how far to the side, and how high the eye is above the ground (or, below zero, above the panel). */
	auto View = [S, Eye, Folder, &Layers](const TCHAR* Name, const TCHAR* Layer, bool bLit, double Far, double Aside, double Height)
	{
		const UInstancedStaticMeshComponent* C = Layers.FindRef(Layer);
		if (!C) return;
		FTransform Best;
		double Least = 1e12;
		for (int32 I = 0; I < C->GetInstanceCount(); ++I)
		{
			FTransform Where;
			C->GetInstanceTransform(I, Where, true);
			const double Range = FVector::Dist2D(Where.GetLocation(), S->Player()->GetActorLocation());
			if ((C->PerInstanceSMCustomData[I * 5 + 4] > 0.5f) == bLit && Range < Least) { Least = Range; Best = Where; }
		}
		const FVector At = Best.GetLocation(), Out = Best.GetRotation().GetForwardVector(), Right = Best.GetRotation().GetRightVector();
		FVector From = At + Out * Far + Right * Aside;
		From.Z = Height;
		S->Steps.Add({TEXT("view"), [S, Eye, From, At]()
		{
			Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
			S->World->GetFirstPlayerController()->SetViewTarget(Eye);
		}, 3.f, [Folder, Name]() { if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); }});
		S->Steps.Add({TEXT("picture"), nullptr, 0.4f, nullptr});
	};
	View(TEXT("t_shop.png"), TEXT("Shops"), false, 900.0, 260.0, 190.0);
	View(TEXT("t_window.png"), TEXT("Posters"), false, 420.0, -160.0, 170.0);
	View(TEXT("t_stop.png"), TEXT("Posters"), true, 460.0, 200.0, 170.0);
	View(TEXT("t_board.png"), TEXT("Boards"), false, 2300.0, 900.0, 180.0);
	S->Steps.Add({TEXT("weapon"), [S]()
	{
		S->World->GetFirstPlayerController()->SetViewTarget(S->Player());
		S->Player()->GiveAmmo(TTWeapons::Weapon::SMG, 60);
	}, 0.7f, [S, Folder]()
	{
		S->Check(TEXT("a new weapon shows its icon"), S->GM->GetMessageWeapon() == 1 && S->GM->GetMessageThing() == INDEX_NONE && S->GM->GetMessageAlpha() > 0.f, S->GM->GetMessage());
		if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / TEXT("t_weapon.png"), true, false);
	}});
	S->Steps.Add({TEXT("thing"), nullptr, 1.5f, [S]() { S->GM->ShowFound(TEXT("YOU PUT ON: TOP HAT"), 3.f, FLinearColor(0.93f, 0.72f, 1.f), 2); }});
	S->Steps.Add({TEXT("thing"), nullptr, 0.5f, [S, Folder]()
	{
		S->Check(TEXT("a thing shows its icon"), S->GM->GetMessageThing() == 2 && S->GM->GetMessageWeapon() == INDEX_NONE, S->GM->GetMessage());
		if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / TEXT("t_thing.png"), true, false);
	}});
	S->Steps.Add({TEXT("thing"), nullptr, 0.5f, [S]()
	{
		S->GM->ShowMessage(TEXT("ANOTHER"), 1.f);
		S->Check(TEXT("another message shows none"), S->GM->GetMessageThing() == INDEX_NONE && S->GM->GetMessageWeapon() == INDEX_NONE, S->GM->GetMessage());
	}});
	S->Steps.Add({TEXT("picture"), nullptr, 0.4f, nullptr});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The ground floors of the houses: every door and every place can be walked to, doors open, things are found once,
// the police come in, cars stay outside. -Shots=<folder>: also pictures of every kind of room.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTHouseTest, "TimeTorch.Houses.Inside",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTHouseTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTHouses* H = S->GM->Houses;
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); }, 0.4f, nullptr});
	};
	struct FNotes { int32 House = INDEX_NONE; FVector Spot = FVector::ZeroVector; float Widest = 0.f; double Nearest = 1e9; int32 Rounds = 0; int32 Highest = 0; TWeakObjectPtr<ATTPoliceOfficer> Officer; TWeakObjectPtr<ATTPedestrian> Walker; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();

	// The whole city: somebody fits through every door and onto every place, and the walls hold.
	{
		int32 Shut = 0, Full = 0, Open = 0, Doors = 0, Spots = 0;
		const FCollisionShape Body = FCollisionShape::MakeCapsule(38.f, 88.f);
		const double Z = ATTCityGenerator::RoomFloor + 92.0;
		for (int32 K = 0; K < H->Num(); ++K)
		{
			FHitResult Hit;
			for (const TTHouse::Door& D : TTHouse::Doors(All[K]))
			{
				++Doors;
				if (S->World->SweepSingleByObjectType(Hit, TT::ToVector(D.Outside(), Z), TT::ToVector(D.Inside(), Z), FQuat::Identity, TT::StaticObjects(), Body))
				{
					++Shut;
					UE_LOG(LogTemp, Display, TEXT("PLAYTEST shut: house %d, side %d, %s at %s"), K, D.Side, *GetNameSafe(Hit.GetComponent()), *Hit.ImpactPoint.ToString());
				}
				// Beside the door there is a wall, for bullets as well.
				const TTLogic::Vec2 Along(-D.Out.Y, D.Out.X);
				for (const double Side : {-130.0, 130.0})
				{
					Open += !S->World->LineTraceSingleByObjectType(Hit, TT::ToVector(D.Outside() + Along * Side, Z), TT::ToVector(D.Inside() + Along * Side, Z), TT::ShotObjects());
				}
			}
			for (const TTLogic::Vec2& At : TTHouse::SpotsOf(All[K], TTHouse::Furniture(All[K])))
			{
				++Spots;
				Full += S->World->OverlapAnyTestByObjectType(TT::ToVector(At, Z), FQuat::Identity, TT::StaticObjects(), Body);
			}
		}
		S->Check(TEXT("every house has a ground floor"), H->Num() == 202 && Spots > H->Num() * 2, FString::Printf(TEXT("%d houses, %d doors, %d places"), H->Num(), Doors, Spots));
		S->Check(TEXT("somebody fits through every door"), Shut == 0, FString::FromInt(Shut));
		S->Check(TEXT("nothing stands on the places"), Full == 0, FString::FromInt(Full));
		S->Check(TEXT("the walls beside the doors hold"), Open == 0, FString::FromInt(Open));
	}

	// All other floors of every house: nothing stands in the way on the stairs and on the places, the floors carry, walls and ceilings are closed.
	{
		int32 Blocked = 0, Full = 0, Holes = 0, Gaps = 0, Spots = 0, Floors = 0, Most = 0;
		double Slowest = 0.0, Together = 0.0;
		const FCollisionShape Body = FCollisionShape::MakeCapsule(34.f, 84.f);
		for (int32 K = 0; K < H->Num(); ++K)
		{
			const double Began = FPlatformTime::Seconds();
			H->Open(K);
			const double Took = 1000.0 * (FPlatformTime::Seconds() - Began);
			Slowest = FMath::Max(Slowest, Took);
			Together += Took;
			Most = FMath::Max(Most, All[K].Floors);
			for (int32 Level = 1; Level < All[K].Floors; ++Level)
			{
				++Floors;
				const double Z = ATTCityGenerator::RoomFloor + Level * TTHouse::Storey;
				const TTHouse::Flight Up = TTHouse::StairsOf(All[K], Level - 1);
				for (int32 Step = -1; Step <= 11; ++Step)
				{
					const TTLogic::Vec2 At = Up.At + Up.Front() * (TTHouse::Flight::HalfLong * (1.0 - Step * 0.2));
					Blocked += S->World->OverlapAnyTestByObjectType(TT::ToVector(At, Z - TTHouse::Storey + Up.Rise(At) + 84.0 + 32.0), FQuat::Identity, TT::StaticObjects(), Body);
				}
				FHitResult Hit;
				for (const TTLogic::Vec2& At : TTHouse::SpotsOf(All[K], TTHouse::Furniture(All[K], Level), Level))
				{
					++Spots;
					Full += S->World->OverlapAnyTestByObjectType(TT::ToVector(At, Z + 92.0), FQuat::Identity, TT::StaticObjects(), Body);
					Holes += !S->World->LineTraceSingleByObjectType(Hit, TT::ToVector(At, Z + 60.0), TT::ToVector(At, Z - 60.0), TT::StaticObjects()) || FMath::Abs(Hit.ImpactPoint.Z - Z) > 4.0;
				}
				// Bullets go neither through the walls nor through the last ceiling.
				const TTHouse::House Part = TTHouse::PartOf(All[K], Level);
				for (const FVector& Out : {FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0)})
				{
					const FVector From = TT::ToVector(All[K].At, Z + 240.0) + FVector(Out.X * (Part.SizeX * 0.5 - 45.0), Out.Y * (Part.SizeY * 0.5 - 45.0), 0.0);
					Gaps += !S->World->LineTraceSingleByObjectType(Hit, From, From + Out * 90.0, TT::ShotObjects());
				}
				const FVector Middle = TT::ToVector(All[K].At, Z + 250.0);
				Gaps += Level + 1 == All[K].Floors && !S->World->LineTraceSingleByObjectType(Hit, Middle, Middle + FVector(0, 0, 120.0), TT::ShotObjects());
			}
		}
		S->Check(TEXT("every floor of every house has its places"), Floors > 1500 && Spots == Floors * TTHouse::SpotsUp, FString::Printf(TEXT("%d floors above the ground floors, the highest house has %d; %d places; a house is built in %.1f ms, the slowest in %.1f"), Floors, Most, Spots, Together / H->Num(), Slowest));
		S->Check(TEXT("nothing stands on the stairs"), Blocked == 0, FString::FromInt(Blocked));
		S->Check(TEXT("nothing stands on the places upstairs"), Full == 0, FString::FromInt(Full));
		S->Check(TEXT("the floors upstairs carry"), Holes == 0, FString::FromInt(Holes));
		S->Check(TEXT("walls and roofs are closed"), Gaps == 0, FString::FromInt(Gaps));
	}

	auto DoorOf = [N, S](int32 K) { return TTHouse::Doors(S->GM->City->GetHouses()[N->House])[K]; };
	Do(TEXT("in front of a door"), 1.5f, [=]()
	{
		// The nearest house where something lies.
		double Least = 1e12;
		for (int32 K = 0; K < H->Num(); ++K)
		{
			const double Away = FVector::Dist2D(TT::ToVector(All[K].At), S->Player()->GetActorLocation());
			if (Away < Least && All[K].Floors >= 5 && All[K].Floors <= 14 && (H->GetThing(K, 0) || H->GetThing(K, 1) || H->GetThing(K, 2))) { Least = Away; N->House = K; }
		}
		for (int32 K = 0; K < H->Num() && N->House == INDEX_NONE; ++K) if (All[K].Floors >= 5 && All[K].Floors <= 14) N->House = K;
		const TTHouse::Door D = DoorOf(0);
		S->Teleport(TT::ToVector(D.At + D.Out * 420.0, 115.0), static_cast<float>(TT::ToVector(D.Out * -1.0).Rotation().Yaw));
	}, [=]()
	{
		S->Check(TEXT("the door is shut while nobody is there"), H->GetDoor(N->House, 0) == 0.f, FString::SanitizeFloat(H->GetDoor(N->House, 0)));
	});
	Shot(TEXT("h_door.png"));
	Do(TEXT("walk in"), 1.15f, [=]() { S->Key(EKeys::W, IE_Pressed); }, [=]() { N->Widest = H->GetDoor(N->House, 0); });
	Shot(TEXT("h_enter.png"));
	Do(TEXT("walk in"), 0.7f, nullptr, [=]()
	{
		S->Key(EKeys::W, IE_Released);
		const FVector At = S->Player()->GetActorLocation(), Eye = S->World->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
		S->Check(TEXT("the door opened"), N->Widest > 0.9f, FString::SanitizeFloat(N->Widest));
		S->Check(TEXT("the player is inside, on the floor"), H->At(At) == N->House && FMath::Abs(At.Z - S->Player()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - ATTCityGenerator::RoomFloor) < 8.0, At.ToString());
		S->Check(TEXT("the door does not shut in front of the camera"), !TTHouse::Between(DoorOf(0), TT::ToVec2(At), TT::ToVec2(Eye)) || H->GetDoor(N->House, 0) > 0.9f, FString::SanitizeFloat(H->GetDoor(N->House, 0)));
		S->Check(TEXT("the camera has come in too"), H->At(Eye) == N->House, FString::Printf(TEXT("player %s, camera %s"), *At.ToCompactString(), *Eye.ToCompactString()));
		S->Check(TEXT("the camera stays below the ceiling"), Eye.Z < TTLogic::SidewalkHeight + TTHouse::Ceiling, Eye.ToString());
	});
	Shot(TEXT("h_inside.png"));
	Do(TEXT("take a thing"), 0.6f, [=]()
	{
		for (int32 K = 0; K < TTHouse::Spots; ++K)
		{
			if (const ATTPickup* Thing = H->GetThing(N->House, K))
			{
				N->Rounds = K;
				N->Spot = Thing->GetActorLocation();
				FDamageEvent Hurt;
				S->Player()->SetCanBeDamaged(true);
				S->Player()->TakeDamage(30.f, Hurt, nullptr, nullptr); // so that a medkit is used
				S->Player()->SetCanBeDamaged(false);
				S->Teleport(FVector(N->Spot.X, N->Spot.Y, 115.0), 0.f);
				return;
			}
		}
	}, [=]()
	{
		S->Check(TEXT("a thing in the house is taken"), !N->Spot.IsZero() && !H->GetThing(N->House, N->Rounds), N->Spot.ToString());
	});
	Do(TEXT("it stays away"), 1.5f, nullptr, [=]() { S->Check(TEXT("and does not come back at once"), !H->GetThing(N->House, N->Rounds), FString()); });
	Shot(TEXT("h_room.png"));

	// Up the stairs on foot, with the key only.
	Do(TEXT("before the stairs"), 0.5f, [=]()
	{
		const TTHouse::Flight Up = TTHouse::StairsOf(All[N->House]);
		S->Teleport(TT::ToVector(Up.Foot(), 115.0), static_cast<float>(TT::ToVector(Up.Front() * -1.0).Rotation().Yaw));
	}, nullptr);
	Shot(TEXT("h_stairs.png"));
	Do(TEXT("up"), 1.1f, [=]() { S->Key(EKeys::W, IE_Pressed); }, nullptr);
	Shot(TEXT("h_climb.png"));
	Do(TEXT("up"), 0.9f, nullptr, [=]()
	{
		S->Key(EKeys::W, IE_Released);
		const FVector At = S->Player()->GetActorLocation(), Eye = S->World->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
		S->Check(TEXT("the player walked up the stairs"), H->At(At) == N->House && FMath::Abs(ATTHouses::AboveGround(At.Z) - TTHouse::Storey) < 8.0, FString::Printf(TEXT("%.0f cm above the ground floor"), ATTHouses::AboveGround(At.Z)));
		S->Check(TEXT("the camera stays below the ceiling upstairs"), Eye.Z < TTLogic::SidewalkHeight + TTHouse::Storey * 2.0, Eye.ToString());
	});
	Shot(TEXT("h_upstairs.png"));
	Do(TEXT("take a thing upstairs"), 0.6f, [=]()
	{
		N->Spot = FVector::ZeroVector;
		N->Rounds = TTHouse::Spots;
		const std::vector<TTLogic::Vec2> Lie = TTHouse::SpotsOf(All[N->House], TTHouse::Furniture(All[N->House], 1), 1);
		N->Spot = TT::ToVector(Lie[0], ATTCityGenerator::RoomFloor + TTHouse::Storey + 95.0);
		for (int32 K = TTHouse::FirstSpot(1); K < TTHouse::FirstSpot(2); ++K)
		{
			if (const ATTPickup* Thing = H->GetThing(N->House, K))
			{
				N->Rounds = K;
				S->Check(TEXT("things lie on the floor upstairs"), FMath::Abs(Thing->GetActorLocation().Z - ATTCityGenerator::RoomFloor - TTHouse::Storey) < 100.0, Thing->GetActorLocation().ToString());
				N->Spot = Thing->GetActorLocation();
				N->Spot.Z = ATTCityGenerator::RoomFloor + TTHouse::Storey + 95.0;
			}
		}
		FDamageEvent Hurt;
		S->Player()->SetCanBeDamaged(true);
		S->Player()->TakeDamage(30.f, Hurt, nullptr, nullptr);
		S->Player()->SetCanBeDamaged(false);
		S->Teleport(N->Spot, 0.f);
	}, [=]()
	{
		S->Check(TEXT("a thing upstairs is taken"), !H->GetThing(N->House, N->Rounds), N->Spot.ToString());
	});

	// On foot to the last floor, along the way that everybody takes, with the key only.
	Do(TEXT("before the second flight"), 0.5f, [=]()
	{
		const TTHouse::Flight Up = TTHouse::StairsOf(All[N->House], 1);
		S->Teleport(TT::ToVector(Up.Foot(), ATTCityGenerator::RoomFloor + TTHouse::Storey + 95.0), static_cast<float>(TT::ToVector(Up.Front() * -1.0).Rotation().Yaw));
	}, [=]()
	{
		S->Check(TEXT("all floors are there"), H->GetFloorsBuilt(N->House) == All[N->House].Floors, FString::Printf(TEXT("%d of %d"), H->GetFloorsBuilt(N->House), All[N->House].Floors));
	});
	Shot(TEXT("h_second_flight.png"));
	S->Steps.Add({TEXT("go"), [=]() { S->Key(EKeys::W, IE_Pressed); N->Rounds = 0; }, 0.05f, nullptr});
	for (int32 K = 0; K < 500; ++K)
	{
		S->Steps.Add({TEXT("climb"), [=]()
		{
			const FVector At = S->Player()->GetActorLocation();
			const int32 Last = All[N->House].Floors - 1;
			const FVector Aim = TT::ToVector(H->HomeOf(N->House).On(Last).Lie[0], ATTCityGenerator::RoomFloor + Last * TTHouse::Storey + 96.0);
			if (N->Rounds || (FVector::Dist2D(At, Aim) < 80.0 && FMath::Abs(At.Z - Aim.Z) < 40.0)) { if (!N->Rounds) { N->Rounds = K + 1; S->Key(EKeys::W, IE_Released); } return; }
			S->World->GetFirstPlayerController()->SetControlRotation(FRotator(-8.f, static_cast<float>((H->Way(At, Aim) - At).Rotation().Yaw), 0.f));
		}, 0.08f, nullptr});
	}
	Do(TEXT("up there"), 0.6f, nullptr, [=]()
	{
		S->Key(EKeys::W, IE_Released);
		const FVector At = S->Player()->GetActorLocation(), Eye = S->World->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
		const int32 Last = All[N->House].Floors - 1;
		S->Check(TEXT("the player walked up to the last floor"), N->Rounds > 0 && H->LevelAt(N->House, At) == Last && FMath::Abs(ATTHouses::AboveGround(At.Z) - Last * TTHouse::Storey) < 8.0, FString::Printf(TEXT("on floor %d of %d after %.0f s, %s"), H->LevelAt(N->House, At) + 1, Last + 1, N->Rounds * 0.08, *At.ToCompactString()));
		S->Check(TEXT("the camera is in the room"), H->At(Eye) == N->House && H->LevelAt(N->House, Eye - FVector(0, 0, 60)) == Last && Eye.Z < TTLogic::SidewalkHeight + Last * TTHouse::Storey + TTHouse::Ceiling, Eye.ToCompactString());
		int32 Things = 0, People = 0;
		for (int32 K = TTHouse::FirstSpot(Last - 1); K < TTHouse::SpotsIn(All[N->House]); ++K) Things += H->GetThing(N->House, K) != nullptr;
		for (const TWeakObjectPtr<ATTGuest>& G : S->GM->Folk->GetPeople()) People += G.IsValid() && G->GetHouse() == N->House && G->GetLevel() >= Last - 2;
		S->Check(TEXT("things lie up there"), Things > 0, FString::Printf(TEXT("%d things, %d people"), Things, People));
	});
	Shot(TEXT("h_last_floor.png"));
	Do(TEXT("on the fourth floor"), 0.8f, [=]() { S->Teleport(TT::ToVector(H->HomeOf(N->House).On(3).Lie[0], ATTCityGenerator::RoomFloor + 3 * TTHouse::Storey + 95.0), 0.f); }, nullptr);
	Shot(TEXT("h_fourth_floor.png"));

	// The police come in and up the stairs, to a player who stands there.
	Do(TEXT("a crime"), 0.5f, [=]()
	{
		for (TActorIterator<ATTPoliceOfficer> It(S->World); It && !N->Officer.IsValid(); ++It)
		{
			// One who walks by, eight metres in front of the door.
			const TTHouse::Door D = TTHouse::Doors(All[N->House])[0];
			if (!It->IsDead() && It->TeleportTo(TT::ToVector(D.Outside() + D.Out * 800.0, 120.0), FRotator::ZeroRotator)) N->Officer = *It;
		}
	}, nullptr);
	const TSharedPtr<FString> Trail = MakeShared<FString>();
	for (int32 K = 0; K < 45; ++K)
	{
		Do(TEXT("they come"), 1.f, [=]() { if (N->Nearest > 900.0) S->GM->Wanted->ReportCrime(TTLogic::Crime::ShotsFired, S->Player()->GetActorLocation()); }, [=]()
		{
			N->Highest = FMath::Max(N->Highest, S->GM->Wanted->GetWantedLevel());
			if (N->Officer.IsValid()) { const FVector O = N->Officer->GetActorLocation(); *Trail += FString::Printf(TEXT("%.0f %.0f %.0f%s, "), O.X, O.Y, O.Z, N->Officer->IsDead() ? TEXT(" dead") : TEXT("")); }
			for (TActorIterator<ATTPoliceOfficer> It(S->World); It; ++It)
			{
				if (!It->IsDead() && H->At(It->GetActorLocation()) == N->House && ATTHouses::AboveGround(It->GetActorLocation().Z) > 3 * TTHouse::Storey - 60.0) N->Nearest = FMath::Min(N->Nearest, FVector::Dist2D(It->GetActorLocation(), S->Player()->GetActorLocation()));
			}
			if (S->GM->IsPlayerRespawning()) N->Nearest = FMath::Min(N->Nearest, 100.0);
		});
	}
	Do(TEXT("they were there"), 0.1f, nullptr, [=]()
	{
		S->Check(TEXT("the police come into the house and up to the fourth floor"), N->Nearest < 900.0, FString::Printf(TEXT("nearest %.0f cm, wanted level %d, the one outside went %s"), N->Nearest, N->Highest, **Trail));
		S->GM->Wanted->Clear(false);
	});

	// The upper floors go when two other houses have been visited. Who was up there is not lost.
	TSharedPtr<TArray<int32>> Others = MakeShared<TArray<int32>>();
	for (int32 K = 0; K < H->Num() && Others->Num() < 2; ++K) if (All[K].Floors > 18) Others->Add(K);
	for (int32 K = 0; K < 2; ++K)
	{
		Do(TEXT("another house"), 1.2f, [=]()
		{
			if (!K) for (TActorIterator<ATTPedestrian> It(S->World); It; ++It) if (!It->IsDead() && !It->IsA<ATTGuest>() && !It->IsA<ATTPoliceOfficer>()) // the police run up and down and jump
			{
				N->Walker = *It;
				It->SetActorLocation(TT::ToVector(H->HomeOf(N->House).On(4).Lie[0], ATTCityGenerator::RoomFloor + 4 * TTHouse::Storey + 95.0), false, nullptr, ETeleportType::TeleportPhysics);
				break;
			}
			const int32 Last = All[(*Others)[K]].Floors - 1;
			H->Open((*Others)[K]);
			S->Teleport(TT::ToVector(H->HomeOf((*Others)[K]).On(Last).Lie[0], ATTCityGenerator::RoomFloor + Last * TTHouse::Storey + 95.0), 0.f);
		}, [=]()
		{
			const FVector At = S->Player()->GetActorLocation();
			S->Check(TEXT("the last floor of a tower carries"), H->LevelAt((*Others)[K], At) == All[(*Others)[K]].Floors - 1, FString::Printf(TEXT("floor %d of %d"), H->LevelAt((*Others)[K], At) + 1, All[(*Others)[K]].Floors));
		});
		Shot(K ? TEXT("h_tower2.png") : TEXT("h_tower1.png"));
	}
	Do(TEXT("the first one is shut"), 0.3f, nullptr, [=]()
	{
		S->Check(TEXT("only two houses have their upper floors"), H->GetFloorsBuilt(N->House) == 2 && H->GetFloorsBuilt((*Others)[0]) > 18 && H->GetFloorsBuilt((*Others)[1]) > 18, FString::FromInt(H->GetFloorsBuilt(N->House)));
		const ATTPedestrian* Who = N->Walker.Get();
		S->Check(TEXT("who was up there is downstairs now"), !Who || Who->IsDead() || ATTHouses::AboveGround(Who->GetActorLocation().Z) < TTHouse::Storey * 1.2, Who ? FString::Printf(TEXT("%s, state %d, leaps %d, %.0f %.0f from the middle of the house, half of it there is %.0f %.0f"), *Who->GetActorLocation().ToCompactString(), static_cast<int32>(Who->GetState()), Who->IsLeaping(), Who->GetActorLocation().X - All[N->House].At.X, Who->GetActorLocation().Y - All[N->House].At.Y,
			TTHouse::PartOf(All[N->House], 4).SizeX * 0.5, TTHouse::PartOf(All[N->House], 4).SizeY * 0.5) : FString(TEXT("gone")));
	});

	// A fast car does not break in.
	Do(TEXT("a car at the door"), 2.5f, [=]()
	{
		for (TActorIterator<ATTVehicle> It(S->World); It && !S->Car.IsValid(); ++It) if (!It->HasAIDriver() && !It->IsPolice() && It->GetModel() <= TTCar::Taxi && !It->IsActorBeingDestroyed()) S->Car = *It;
		if (!S->Car.IsValid()) return;
		const TTHouse::Door D = DoorOf(0);
		const FVector In = TT::ToVector(D.Out * -1.0);
		S->Teleport(TT::ToVector(D.At + D.Out * 900.0 + TTLogic::Vec2(-D.Out.Y, D.Out.X) * 700.0, 115.0), static_cast<float>(In.Rotation().Yaw));
		S->Car->SetActorLocationAndRotation(TT::ToVector(D.At + D.Out * 700.0, 110.0), In.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		Cast<UPrimitiveComponent>(S->Car->GetRootComponent())->SetPhysicsLinearVelocity(In * 3500.0);
	}, [=]()
	{
		const FVector At = S->Car.IsValid() ? S->Car->GetActorLocation() : FVector::ZeroVector;
		S->Check(TEXT("a car stays outside"), S->Car.IsValid() && H->At(At) == INDEX_NONE, At.ToString());
	});
	Shot(TEXT("h_car.png"));

	Do(TEXT("far away"), 2.f, [=]() { S->Teleport(TT::ToVector(TTLogic::NodePos(TTLogic::Node(0, 0)) + TTLogic::Vec2(420.0, 420.0), 115.0), 45.f); }, [=]()
	{
		int32 Left = 0, Here = 0;
		for (int32 K = 0; K < H->Num(); ++K) for (int32 Spot = 0; Spot < TTHouse::SpotsIn(All[K]); ++Spot) if (const ATTPickup* Thing = H->GetThing(K, Spot))
		{
			++Here;
			Left += FVector::Dist2D(Thing->GetActorLocation(), S->Player()->GetActorLocation()) > 8000.0;
		}
		S->Check(TEXT("things lie only in the houses around the player"), Left == 0 && Here > 0, FString::Printf(TEXT("%d here, %d far away"), Here, Left));
	});
	// The police leave through the same door: it shuts as soon as nobody stands there any more.
	TSharedPtr<TArray<FString>> Seen = MakeShared<TArray<FString>>();
	for (int32 K = 0; K < 12; ++K)
	{
		Do(TEXT("nobody at the door"), 1.f, nullptr, [=]()
		{
			FString There;
			for (TActorIterator<ATTHumanBase> It(S->World); It; ++It)
			{
				if (!It->IsDead() && ATTHouses::AboveGround(It->GetActorLocation().Z) < TTHouse::Storey * 0.5 && FVector::Dist2D(It->GetActorLocation(), TT::ToVector(DoorOf(0).At)) < 450.0) There += It->GetClass()->GetName() + TEXT(" ");
			}
			Seen->Add(FString::Printf(TEXT("%.1f %s"), H->GetDoor(N->House, 0), *There));
			// Shut at least once, and never open for nobody.
			if (There.IsEmpty() && H->GetDoor(N->House, 0) == 0.f) N->Widest = 0.f;
			if (K == 11) S->Check(TEXT("the door shut again"), N->Widest == 0.f, FString::Join(*Seen, TEXT(", ")));
		});
	}

	// Every kind of room, from beside its door.
	if (!Folder.IsEmpty())
	{
		ACameraActor* Eye = S->World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
		Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
		static const TCHAR* Names[TTHouse::Kinds] = {TEXT("h_kind0.png"), TEXT("h_kind1.png"), TEXT("h_kind2.png"), TEXT("h_kind3.png"), TEXT("h_kind4.png"), TEXT("h_kind5.png")};
		for (int32 Kind = 0; Kind < TTHouse::Kinds; ++Kind)
		{
			for (int32 K = 0; K < H->Num(); ++K)
			{
				if (static_cast<int32>(TTHouse::KindOf(All[K])) != Kind) continue;
				Do(TEXT("view"), 2.5f, [=]()
				{
					const TTHouse::Door D = TTHouse::Doors(All[K])[0];
					const FVector From = TT::ToVector(D.Inside() - D.Out * 10.0, 200.0);
					S->Teleport(TT::ToVector(D.Outside() + D.Out * 200.0, 115.0), 0.f);
					Eye->SetActorLocationAndRotation(From, (TT::ToVector(All[K].At, 120.0) - From).Rotation());
					S->World->GetFirstPlayerController()->SetViewTarget(Eye);
				}, nullptr);
				Shot(Names[Kind]);
				break;
			}
		}
		static const TCHAR* Upper[TTHouse::UpperFloors] = {TEXT("h_up0.png"), TEXT("h_up1.png"), TEXT("h_up2.png"), TEXT("h_up3.png"), TEXT("h_up4.png"), TEXT("h_up5.png"), TEXT("h_up6.png"), TEXT("h_up7.png")};
		int32 Tall = INDEX_NONE;
		for (int32 K = 0; K < H->Num() && Tall == INDEX_NONE; ++K) if (All[K].Floors >= 12 && All[K].Floors <= 18) Tall = K;
		for (int32 Look = 0; Look < TTHouse::UpperFloors && Tall != INDEX_NONE; ++Look)
		{
			for (int32 Level = 2; Level < 10; ++Level)
			{
				if (TTHouse::UpperFloor(All[Tall], Level) != Look) continue;
				Do(TEXT("view"), 1.5f, [=]()
				{
					H->Open(Tall);
					const double Z = ATTCityGenerator::RoomFloor + Level * TTHouse::Storey;
					S->Teleport(TT::ToVector(H->HomeOf(Tall).On(Level).Lie[0], Z + 95.0), 0.f);
					const TTHouse::Flight Up = TTHouse::StairsOf(All[Tall], Level);
					const FVector From = TT::ToVector(All[Tall].At * 2.0 - Up.At, Z + 205.0) + TT::ToVector(Up.Front() * 480.0);
					Eye->SetActorLocationAndRotation(From, (TT::ToVector(All[Tall].At, Z + 95.0) - From).Rotation());
					S->World->GetFirstPlayerController()->SetViewTarget(Eye);
				}, nullptr);
				Shot(Upper[Look]);
				break;
			}
		}
	}
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// People with a task: a keeper at every kind of counter, guests, passers-by who talk, musicians, shops and money.
// -Shots=<folder>: also pictures.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTFolkTest, "TimeTorch.Folk.Shops",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTFolkTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	P->bRealTime = true; // the shop pauses the world
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	ATTFolk* Folk = S->GM->Folk;
	UTTProfile* Who = S->GM->Story->GetProfile();
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); }, 0.5f, nullptr});
	};
	auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	struct FNotes { int32 House[TTHouse::Kinds]; TWeakObjectPtr<ATTPedestrian> Person; TWeakObjectPtr<ATTGuest> Guest; FVector At = FVector::ZeroVector; int32 Money = 0; float Health = 0.f; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	for (int32 Kind = 0; Kind < TTHouse::Kinds; ++Kind)
	{
		N->House[Kind] = INDEX_NONE;
		double Least = 1e12;
		for (int32 K = 0; K < static_cast<int32>(All.size()); ++K)
		{
			const double Away = FVector::Dist2D(TT::ToVector(All[K].At), S->Player()->GetActorLocation());
			if (static_cast<int32>(TTHouse::KindOf(All[K])) == Kind && Away < Least) { Least = Away; N->House[Kind] = K; }
		}
	}
	const auto Enter = [=](int32 Kind)
	{
		const TTHouse::Post Post = TTHouse::KeeperAt(All[N->House[Kind]]);
		S->Teleport(TT::ToVector(Post.Front, 115.0), static_cast<float>(TT::ToVector(Post.At - Post.Front).Rotation().Yaw));
	};
	const auto Choose = [=](TTFolk::Ware What) -> bool
	{
		const std::vector<TTFolk::Offer> Offers = Folk->GetOffers();
		for (int32 K = 0; K < static_cast<int32>(Offers.size()); ++K)
		{
			if (Offers[K].What == What && PC->Menu.Items.IsValidIndex(K)) { PC->Menu.Selected = K; return true; }
		}
		return false;
	};
	/** Buys with the key, as a player does. */
	const auto Buy = [=](TTFolk::Ware What, const TCHAR* Name, TFunction<bool()> Works)
	{
		Do(Name, 0.4f, [=]() { N->Money = Who->Money; if (Choose(What)) Tap(EKeys::Enter); }, [=]()
		{
			S->Check(Name, Who->Money < N->Money && Works(), FString::Printf(TEXT("$%d, before $%d: %s"), Who->Money, N->Money, *PC->Menu.Note));
		});
	};

	Do(TEXT("money"), 0.5f, [=]() { Who->Money = 500; }, nullptr);
	for (int32 Kind = 0; Kind < TTHouse::Kinds; ++Kind)
	{
		Do(TEXT("at the counter"), 3.f, [=]() { Enter(Kind); }, [=]()
		{
			const ATTGuest* Keeper = Folk->GetKeeper();
			const FTTRadioLine* Line = Folk->GetLine();
			const TTFolk::Keeper& Words = TTFolk::KeeperOf(static_cast<TTHouse::Kind>(Kind));
			int32 Below = 0, Above = 0, Wrong = 0;
			for (const TWeakObjectPtr<ATTGuest>& G : Folk->GetPeople())
			{
				if (!G.IsValid() || G->GetHouse() != N->House[Kind]) continue;
				Below += G->GetTask() == ETTTask::Guest && G->GetLevel() == 0;
				Above += G->GetTask() == ETTTask::Guest && G->GetLevel() == 1;
				Wrong += S->GM->Houses->At(G->GetActorLocation()) != N->House[Kind] || FMath::Abs(ATTHouses::AboveGround(G->GetActorLocation().Z) - G->GetLevel() * TTHouse::Storey) > 14.0;
			}
			const FString Place = UTF8_TO_TCHAR(Words.Place);
			S->Check(*(Place + TEXT(": a keeper behind the counter")), Keeper && Keeper->GetHouse() == N->House[Kind], Keeper ? Keeper->GetActorLocation().ToCompactString() : TEXT("nobody"));
			S->Check(*(Place + TEXT(": the keeper says hello")), Line && Line->Text.Len() > 5 && Line->Speaker == UTF8_TO_TCHAR(Words.Title), Line ? Line->Text : FString(TEXT("silence")));
			S->Check(*(Place + TEXT(": guests on both floors, on their feet")), Below == TTFolk::Guests(static_cast<TTHouse::Kind>(Kind), 0) && Above == TTFolk::Guests(static_cast<TTHouse::Kind>(Kind), 1) && Wrong == 0, FString::Printf(TEXT("%d and %d, %d wrong"), Below, Above, Wrong));
			S->Check(*(Place + TEXT(": the key is offered, the music plays")), !Folk->GetPrompt(false).IsEmpty() && !Folk->GetMusic().IsEmpty(), Folk->GetPrompt(false) + TEXT(", ") + Folk->GetMusic());
		});
		Shot(FString::Printf(TEXT("k_keeper%d.png"), Kind));
		Do(TEXT("the shop opens"), 0.6f, [=]() { Tap(EKeys::F); }, [=]()
		{
			S->Check(TEXT("F opens the shop"), PC->Menu.GetScreen() == ETTScreen::Shop && PC->Menu.Items.Num() >= 3 && S->World->IsPaused(), FString::Printf(TEXT("%d lines"), PC->Menu.Items.Num()));
		});
		Shot(FString::Printf(TEXT("k_shop%d.png"), Kind));
		switch (static_cast<TTHouse::Kind>(Kind))
		{
		case TTHouse::Kind::Shop:
		{
			TSharedPtr<int32> Item = MakeShared<int32>(INDEX_NONE);
			Do(TEXT("try on"), 0.4f, [=]() { if (Choose(TTFolk::Ware::Clothes)) { *Item = PC->Menu.Items[PC->Menu.Selected].Thing; PC->Menu.Frame(); } }, [=]()
			{
				const TTWardrobe::Place Where = TTWardrobe::PlaceOf(FMath::Max(0, *Item));
				S->Check(TEXT("the player tries it on, it is not theirs yet"), *Item >= 0 && Who->GetLook(Where.Slot) == Where.Choice && !(Who->FoundItems >> *Item & 1), FString::FromInt(*Item));
			});
			Shot(TEXT("k_try.png"));
			Buy(TTFolk::Ware::Clothes, TEXT("clothes are bought"), [=]() { return *Item >= 0 && (Who->FoundItems >> *Item & 1) != 0; });
			Shot(TEXT("k_bought.png"));
			Do(TEXT("leave"), 0.4f, [=]() { Tap(EKeys::Escape); }, [=]()
			{
				const TTWardrobe::Place Where = TTWardrobe::PlaceOf(FMath::Max(0, *Item));
				S->Check(TEXT("and stay on"), !PC->Menu.IsOpen() && Who->GetLook(Where.Slot) == Where.Choice, FString::FromInt(Who->GetLook(Where.Slot)));
			});
			break;
		}
		case TTHouse::Kind::Cafe:
			Buy(TTFolk::Ware::Coffee, TEXT("a coffee goes into the bag"), [=]() { return Folk->GetQuick() == 0.f && S->GM->Bag.Count(TTBag::Good::Coffee) == 1; });
			Do(TEXT("drink"), 0.2f, [=]() { S->GM->Bag.Use(TTBag::Good::Coffee); }, [=]() { S->Check(TEXT("a coffee makes faster"), Folk->GetQuick() > 60.f && S->GM->Bag.GetAll() == 0, FString::SanitizeFloat(Folk->GetQuick())); });
			Do(TEXT("no money"), 0.4f, [=]() { N->Money = Who->Money; Who->Money = 1; if (Choose(TTFolk::Ware::Coffee)) Tap(EKeys::Enter); }, [=]()
			{
				S->Check(TEXT("without money nothing is sold"), Who->Money == 1 && !PC->Menu.Note.IsEmpty(), PC->Menu.Note);
				Who->Money = N->Money;
			});
			break;
		case TTHouse::Kind::Store:
			Buy(TTFolk::Ware::Rounds, TEXT("rounds are bought"), []() { return true; });
			Do(TEXT("rich"), 0.1f, [=]() { Who->Money = 900; }, nullptr);
			Buy(TTFolk::Ware::Upgrade, TEXT("a longer wick is bought"), [=]() { return TTFolk::StepOf(Who->Upgrades, TTFolk::Wick) == 1; });
			break;
		case TTHouse::Kind::Hospital:
			Do(TEXT("hurt"), 0.1f, [=]() { FDamageEvent Hurt; S->Player()->SetCanBeDamaged(true); S->Player()->TakeDamage(50.f, Hurt, nullptr, nullptr); }, nullptr);
			Buy(TTFolk::Ware::Treatment, TEXT("a treatment heals"), [=]() { return S->Player()->GetHealth() >= S->Player()->GetMaxHealth(); });
			Buy(TTFolk::Ware::Pills, TEXT("painkillers halve the damage"), [=]()
			{
				if (!S->GM->Bag.Use(TTBag::Good::Pills)) return false; // they were in the bag
				FDamageEvent Hurt;
				const float Had = S->Player()->GetHealth();
				S->Player()->TakeDamage(20.f, Hurt, nullptr, nullptr);
				S->Player()->SetCanBeDamaged(false);
				return FMath::IsNearlyEqual(Had - S->Player()->GetHealth(), 10.f, 0.5f);
			});
			break;
		case TTHouse::Kind::Station:
			Do(TEXT("wanted"), 0.1f, [=]() { S->GM->Wanted->ReportCrime(TTLogic::Crime::ShotsFired, S->Player()->GetActorLocation()); }, nullptr);
			Do(TEXT("the police calm down"), 0.4f, [=]() { N->Money = Who->Money = 900; if (Choose(TTFolk::Ware::Police)) Tap(EKeys::Enter); }, [=]()
			{
				S->Check(TEXT("the police forget for money"), S->GM->Wanted->GetWantedLevel() == 0, PC->Menu.Note);
			});
			Do(TEXT("rich"), 0.1f, [=]() { Who->Money = 900; }, nullptr);
			Buy(TTFolk::Ware::Upgrade, TEXT("a better vest is bought"), [=]() { return TTFolk::StepOf(Who->Upgrades, TTFolk::Vest) == 1; });
			break;
		default:
			break;
		}
		Do(TEXT("leave"), 0.4f, [=]() { if (PC->Menu.IsOpen()) Tap(EKeys::F); }, [=]()
		{
			S->Check(TEXT("the shop closes, the game goes on"), !PC->Menu.IsOpen() && !S->World->IsPaused(), FString());
		});
	}

	Do(TEXT("bought for good"), 0.5f, nullptr, [=]()
	{
		S->Check(TEXT("the torch burns longer, and there is more health"), S->GM->Story->GetTorch().BurnScale < 0.95 && FMath::IsNearlyEqual(S->Player()->GetMaxHealth(), static_cast<float>(TTStory::LevelFor(S->Player()->GetLevel()).Own) + 10.f),
			FString::Printf(TEXT("%.2f, %.0f"), S->GM->Story->GetTorch().BurnScale, S->Player()->GetMaxHealth()));
	});

	// A noise: the keeper hides, the guests run, and everything calms down again.
	Do(TEXT("a noise"), 1.f, [=]() { Enter(1); }, nullptr);
	Do(TEXT("a noise"), 1.f, [=]() { S->GM->Traffic->PanicAround(S->Player()->GetActorLocation(), 2500.f); }, [=]()
	{
		S->Check(TEXT("nobody sells while people are afraid"), !Folk->GetKeeper(), FString());
	});
	Do(TEXT("calm"), 9.f, nullptr, [=]() { S->Check(TEXT("then the shop is open again"), Folk->GetKeeper() != nullptr, FString()); });

	// Money lies about.
	Do(TEXT("cash"), 0.6f, [=]()
	{
		N->Money = Who->Money;
		ATTPickup::SpawnPickup(S->World, S->Player()->GetActorLocation(), ETTPickupKind::Cash, TTWeapons::Weapon::Pistol, 25, 0.f);
	}, [=]() { S->Check(TEXT("cash is picked up"), Who->Money == N->Money + 25, FString::Printf(TEXT("$%d, before $%d"), Who->Money, N->Money)); });

	// Passers-by.
	Do(TEXT("somebody in the street"), 1.f, [=]()
	{
		TSet<int32> Roles;
		double Least = 1e12;
		for (const TWeakObjectPtr<ATTPedestrian>& One : S->GM->Traffic->GetPeople())
		{
			if (!One.IsValid() || One->IsDead()) continue;
			Roles.Add(static_cast<int32>(One->GetJob()));
			const double Away = FVector::Dist2D(One->GetActorLocation(), S->Player()->GetActorLocation());
			if (One->GetJob() == TTFolk::Role::Tourist && One->GetState() == ETTPedState::Walk && Away < Least) { Least = Away; N->Person = One; }
		}
		S->Check(TEXT("different people in the streets"), Roles.Num() >= 5, FString::FromInt(Roles.Num()));
		if (N->Person.IsValid())
		{
			const FVector Ahead = N->Person->GetActorForwardVector();
			S->Teleport(N->Person->GetActorLocation() + Ahead * 420.0 + FVector(0, 0, 10), static_cast<float>((-Ahead).Rotation().Yaw));
		}
	}, nullptr);
	Do(TEXT("talk"), 0.5f, [=]()
	{
		if (N->Person.IsValid())
		{
			const FVector To = (N->Person->GetActorLocation() - S->Player()->GetActorLocation()).GetSafeNormal2D();
			S->Teleport(N->Person->GetActorLocation() - To * 150.0 + FVector(0, 0, 10), static_cast<float>(To.Rotation().Yaw));
		}
	}, [=]()
	{
		const FString Prompt = Folk->GetPrompt(false);
		const ATTPedestrian* Neighbour = Folk->GetNeighbour();
		Folk->Use(false);
		S->Check(TEXT("a passer-by talks"), Neighbour && Prompt == TEXT("Talk") && Neighbour->IsTalking() && Folk->GetLine(), Folk->GetLine() ? Folk->GetLine()->Speaker + TEXT(": ") + Folk->GetLine()->Text : FString(TEXT("nothing")));
		N->Person = const_cast<ATTPedestrian*>(Neighbour);
		N->At = Neighbour ? Neighbour->GetActorLocation() : FVector::ZeroVector;
	});
	Shot(TEXT("k_talk.png"));
	Do(TEXT("stays"), 1.f, nullptr, [=]() { S->Check(TEXT("and stands still meanwhile"), N->Person.IsValid() && FVector::Dist2D(N->Person->GetActorLocation(), N->At) < 60.0, FString()); });
	const TSharedRef<int32> Waited = MakeShared<int32>(0);
	S->Steps.Add({TEXT("the talk ends"), nullptr, 0.2f, [=]()
	{
		if (S->GM->Talks.IsAsking()) S->GM->Talks.Choose(S->GM->Talks.GetAnswers().Num() - 1); // they wait for an answer: the last one is the goodbye
		if (N->Person.IsValid() && N->Person->IsTalking() && ++*Waited < 125) --S->Index; // some have a lot to say
	}});
	Do(TEXT("walks on"), 4.f, nullptr, [=]() { S->Check(TEXT("and walks on"), N->Person.IsValid() && !N->Person->IsTalking() && (N->Person->IsDead() || FVector::Dist2D(N->Person->GetActorLocation(), N->At) > 60.0),
		N->Person.IsValid() ? FString::Printf(TEXT("talks %d, state %d, %.0f cm on, the player %.0f cm away"), N->Person->IsTalking(), static_cast<int32>(N->Person->GetState()), FVector::Dist2D(N->Person->GetActorLocation(), N->At), FVector::Dist2D(N->Person->GetActorLocation(), S->Player()->GetActorLocation())) : FString(TEXT("gone"))); });

	// A musician in front of a park.
	Do(TEXT("music"), 3.f, [=]()
	{
		double Least = 1e12;
		TTHouse::Post Best;
		for (int32 I = 0; I < TTLogic::Blocks; ++I) for (int32 J = 0; J < TTLogic::Blocks; ++J)
		{
			if (!TTMap::IsOpenGround(I, J)) continue;
			const TTHouse::Post Post = TTFolk::BuskerAt(I, J);
			const double Away = FVector::Dist2D(TT::ToVector(Post.At), S->Player()->GetActorLocation());
			if (Away < Least) { Least = Away; Best = Post; }
		}
		const FVector To = TT::ToVector(Best.At - Best.Front).GetSafeNormal2D();
		S->Teleport(TT::ToVector(Best.At, 115.0) - To * 260.0, static_cast<float>(To.Rotation().Yaw));
	}, [=]()
	{
		for (const TWeakObjectPtr<ATTGuest>& G : Folk->GetPeople()) if (G.IsValid() && G->GetTask() == ETTTask::Busker && FVector::Dist2D(G->GetActorLocation(), S->Player()->GetActorLocation()) < 600.0) N->Guest = G;
		S->Check(TEXT("a musician plays in front of a park"), N->Guest.IsValid() && N->Guest->IsPlaying(), N->Guest.IsValid() ? N->Guest->GetActorLocation().ToCompactString() : TEXT("nobody"));
	});
	Shot(TEXT("k_busker.png"));
	Do(TEXT("the houses behind the player"), 0.5f, nullptr, [=]()
	{
		int32 Far = 0;
		for (const TWeakObjectPtr<ATTGuest>& G : Folk->GetPeople()) Far += G.IsValid() && FVector::Dist2D(G->GetActorLocation(), S->Player()->GetActorLocation()) > 10000.0;
		S->Check(TEXT("nobody waits in the houses far away"), Far == 0 && Folk->Num() <= 20, FString::Printf(TEXT("%d people, %d far away"), Folk->Num(), Far));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The six side jobs: somebody waits, the player asks, says yes and does it; and the city behind the windows of upper floors.
// -Shots=<folder>: also pictures.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTErrandTest, "TimeTorch.Errands.Jobs",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTErrandTest::RunTest(const FString& Parameters)
{
	using namespace TTErrand;
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	P->bRealTime = true; // a photo pauses the world
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	ATTErrands* E = S->GM->Errands;
	ATTFolk* Folk = S->GM->Folk;
	UTTProfile* Who = S->GM->Story->GetProfile();
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	auto Do = [S](const FString& Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); }, 0.5f, nullptr});
	};
	auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	struct FNotes { int32 Money = 0; double Left = 0.0; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	/** In front of somebody, face to face. */
	const auto Meet = [=](const FVector& Person, const FVector& Ahead, double Far = 130.0) { S->Teleport(Person + Ahead.GetSafeNormal2D() * Far + FVector(0, 0, 6), static_cast<float>((-Ahead).Rotation().Yaw)); };
	/** Beside a place, on its floor, a step towards the middle of the house. */
	const auto Go = [=](const Place& To, double Beside)
	{
		if (To.House >= 0) S->GM->Houses->Open(To.House);
		const FVector At = ATTErrands::Spot(To), In = To.House >= 0 ? (TT::ToVector(All[To.House].At, At.Z) - At).GetSafeNormal2D() : FVector(1, 0, 0);
		S->Teleport(At + In * Beside + FVector(0, 0, 100), static_cast<float>((-In).Rotation().Yaw));
	};
	const auto Seen = [](const UObject* Thing, const TCHAR* Name) { return Thing && Thing->GetName() == Name; };

	Do(TEXT("assets"), 0.2f, [=]() { Who->Money = 100; }, [=]()
	{
		S->Check(TEXT("the shapes and the material with windows are there"), Seen(TTArt::Mesh(TEXT("SM_Page")), TEXT("SM_Page")) && Seen(TTArt::Mesh(TEXT("SM_Beacon")), TEXT("SM_Beacon")) && Seen(TTArt::Mesh(TEXT("SM_Bomb")), TEXT("SM_Bomb"))
			&& Seen(TTArt::Material(TEXT("M_InteriorWall")), TEXT("M_InteriorWall")), FString());
		int32 Silent = 0;
		for (int32 K = 0; K < Kinds; ++K) for (const TCHAR* Part : {TEXT("Ask"), TEXT("Ty"), TEXT("No")}) Silent += !ATTEffects::Sound(*(FString(UTF8_TO_TCHAR(WordsOf(static_cast<Kind>(K)).Voice)) + Part));
		for (const TCHAR* Name : {TEXT("E_Top1"), TEXT("E_Top2"), TEXT("E_Top3"), TEXT("E_Top4"), TEXT("E_Hat1"), TEXT("E_Hat2"), TEXT("E_Hat3"), TEXT("E_Extra1"), TEXT("E_Extra2"), TEXT("E_Handed"), TEXT("E_WrongW"), TEXT("E_WrongM"), TEXT("B_Found"),
			TEXT("S_Beep"), TEXT("S_Paper"), TEXT("S_Ticking"), TEXT("M_Song1"), TEXT("M_Song2"), TEXT("M_Song3"), TEXT("M_Song4")}) Silent += !ATTEffects::Sound(Name);
		S->Check(TEXT("every voice and sound is there"), Silent == 0, FString::FromInt(Silent));
	});

	// Somebody waits, the player asks and says no; the same job is still there, and then yes.
	const auto Ask = [=](Kind K, bool bFirst)
	{
		const FString Name = UTF8_TO_TCHAR(WordsOf(K).Name);
		Do(Name, 1.f, [=]() { N->Money = Who->Money; E->StartNow(K); }, [=]()
		{
			const double Far = FVector::Dist2D(TT::ToVector(E->GetPost().At), S->Player()->GetActorLocation());
			S->Check(*(Name + TEXT(": somebody waits and is on the map")), E->IsPosted() && E->GetBoard().Which == K && E->GetMarks().Num() == 1, FString::Printf(TEXT("%.0f m away, %d marks"), Far / 100.0, E->GetMarks().Num()));
		});
		Do(Name, 2.5f, [=]() { const TTHouse::Post& At = E->GetPost(); Meet(TT::ToVector(At.At, 110.0), TT::ToVector(At.Front - At.At)); }, [=]()
		{
			S->Check(*(Name + TEXT(": the use key asks")), Folk->GetPrompt(false) == FString(TEXT("Ask: ")) + Name, Folk->GetPrompt(false));
		});
		Shot(FString::Printf(TEXT("e_%d_giver.png"), static_cast<int32>(K)));
		if (bFirst)
		{
			Do(Name, 0.4f, [=]() { Tap(EKeys::F); }, nullptr);
			Do(Name, 0.5f, [=]() { Tap(EKeys::N); }, [=]() { S->Check(TEXT("who says no may come back"), E->IsPosted() && Who->Money == N->Money, FString()); });
			Do(Name, 7.f, nullptr, nullptr); // until they have finished talking
		}
		Do(Name, 1.f, [=]() { Tap(EKeys::F); }, [=]()
		{
			const FTTRadioLine* Line = Folk->GetLine();
			S->Check(*(Name + TEXT(": the question, and the words of who needs help")), E->IsAsked() && Line && Line->Text == UTF8_TO_TCHAR(WordsOf(K).Ask) && !S->GM->Story->GetLine(), Line ? Line->Text : FString(TEXT("silence")));
		});
		Shot(FString::Printf(TEXT("e_%d_ask.png"), static_cast<int32>(K)));
		Do(Name, 0.4f, [=]() { Tap(EKeys::Y); }, [=]()
		{
			int32 Bars = -1;
			S->Check(*(Name + TEXT(": the clock runs")), E->IsActive() && E->GetSecondsLeft() > 8.f, FString::Printf(TEXT("%.0f s: %s"), E->GetSecondsLeft(), *E->GetStatus(Bars)));
		});
		Shot(FString::Printf(TEXT("e_%d_start.png"), static_cast<int32>(K)));
	};
	const auto Won = [=](Kind K)
	{
		const FString Name = UTF8_TO_TCHAR(WordsOf(K).Name);
		Do(Name, 0.5f, nullptr, [=]()
		{
			S->Check(*(Name + TEXT(": done, and paid")), !E->IsActive() && E->GetBoard().Done[static_cast<int32>(K)] == 1 && Who->Money >= N->Money + WordsOf(K).Pay && E->GetPlaces().IsEmpty(), FString::Printf(TEXT("$%d, before $%d"), Who->Money, N->Money));
		});
		Shot(FString::Printf(TEXT("e_%d_done.png"), static_cast<int32>(K)));
		Do(Name, 6.f, nullptr, nullptr);
	};

	Ask(Kind::Parcel, true);
	Do(TEXT("parcel"), 2.f, [=]() { Go(E->GetGoal(), 120.0); }, nullptr);
	Won(Kind::Parcel);
	// The city behind a window: the middle of a wall that is not next to the stairs.
	for (int32 K = 0; K < 4 && !Folder.IsEmpty(); ++K)
	{
		Do(TEXT("window"), 1.5f, [=]()
		{
			const TTHouse::House& H = All[E->GetGoal().House];
			const TTHouse::House Part = TTHouse::PartOf(H, E->GetGoal().Level);
			const TTLogic::Vec2 Out(K == 0 ? 1.0 : K == 1 ? -1.0 : 0.0, K == 2 ? 1.0 : K == 3 ? -1.0 : 0.0);
			const FVector Wall = ATTErrands::Spot({E->GetGoal().House, E->GetGoal().Level, H.At + TTLogic::Vec2(Out.X * Part.SizeX, Out.Y * Part.SizeY) * 0.5});
			S->Teleport(Wall - TT::ToVector(Out) * 260.0 + FVector(0, 0, 100), static_cast<float>(TT::ToVector(Out).Rotation().Yaw));
		}, nullptr);
		Shot(FString::Printf(TEXT("e_window%d.png"), K));
	}

	Ask(Kind::Photo, false);
	Do(TEXT("photo"), 1.f, [=]() { Tap(EKeys::V); }, [=]() { S->Check(TEXT("V opens the camera"), PC->Menu.GetScreen() == ETTScreen::Photo, FString()); });
	Do(TEXT("photo"), 1.5f, [=]() { Tap(EKeys::Enter); }, nullptr);
	Do(TEXT("photo"), 1.f, [=]() { PC->Menu.Close(); }, [=]()
	{
		S->Check(TEXT("a real photo without the sight says what is missing"), E->IsActive() && S->GM->GetMessage().Contains(UTF8_TO_TCHAR(E->GetSight().Name)), S->GM->GetMessage());
	});
	Do(TEXT("photo"), 0.6f, [=]()
	{
		const Sight& What = E->GetSight();
		const std::vector<TTHouse::Post> Near = PostsAround(What.At, What.Half + 1200.0, What.Reach * 0.8);
		const TTHouse::Post& At = Near[NearestOf(Near, What.At)];
		const float Yaw = static_cast<float>(TT::ToVector(What.At - At.Front).Rotation().Yaw);
		S->Teleport(TT::ToVector(At.Front, 110.0), Yaw);
		E->TakePicture(Yaw + 180.f, 0);
	}, [=]() { S->Check(TEXT("a picture to the other side does not count"), E->IsActive() && S->GM->GetMessage().StartsWith(TEXT("TURN")), S->GM->GetMessage()); });
	Do(TEXT("photo"), 0.6f, [=]() { E->TakePicture(static_cast<float>((TT::ToVector(E->GetSight().At) - S->Player()->GetActorLocation()).Rotation().Yaw), 0); }, [=]()
	{
		int32 Bars = 0;
		S->Check(TEXT("the first picture counts"), E->IsActive() && S->GM->GetMessage().StartsWith(TEXT("ONE")) && E->GetMarks().IsEmpty(), E->GetStatus(Bars));
	});
	Do(TEXT("photo"), 0.6f, [=]() { E->TakePicture(0.f, HighFloor - 1); }, [=]() { S->Check(TEXT("the second one has to be from high up"), E->IsActive() && S->GM->GetMessage().StartsWith(TEXT("HIGHER")), S->GM->GetMessage()); });
	Do(TEXT("photo"), 0.6f, [=]() { E->TakePicture(0.f, HighFloor); }, nullptr);
	Won(Kind::Photo);

	Ask(Kind::Signal, false);
	Do(TEXT("signal"), 1.f, nullptr, [=]() { int32 Bars = -1; E->GetStatus(Bars); N->Left = Bars; S->Check(TEXT("a transmitter is heard, not seen on the map"), Bars >= 0 && Bars < SignalBars && E->GetMarks().IsEmpty(), FString::FromInt(Bars)); });
	Do(TEXT("signal"), 1.f, [=]() { S->GM->Heist->bEnabled = true; S->GM->Heist->StartNow(); }, [=]()
	{
		S->Check(TEXT("no robbery comes in between"), S->GM->Heist->IsQuiet() && E->IsActive(), FString());
		S->GM->Heist->bEnabled = false;
	});
	Do(TEXT("signal"), 1.f, [=]() { Go(E->GetPlaces()[0], 330.0); }, [=]() { int32 Bars = -1; E->GetStatus(Bars); S->Check(TEXT("beside it all bars are lit"), !E->IsActive() || Bars == SignalBars, FString::FromInt(Bars)); });
	Shot(TEXT("e_2_beacon.png"));
	Do(TEXT("signal"), 1.f, [=]() { if (E->IsActive()) Go(E->GetPlaces()[0], 100.0); }, nullptr);
	Won(Kind::Signal);

	Ask(Kind::Disguise, false);
	for (int32 K = 0; K < Witnesses; ++K)
	{
		Do(TEXT("witness"), 0.8f, [=]() { if (const ATTGuest* G = E->GetHelper(Suspects + K)) Meet(G->GetActorLocation(), G->GetActorForwardVector()); }, [=]()
		{
			S->Check(TEXT("a witness can be asked"), Folk->GetPrompt(false) == TEXT("Ask: who was it?"), Folk->GetPrompt(false));
		});
		Do(TEXT("witness"), 0.6f, [=]() { Tap(EKeys::F); }, [=]()
		{
			int32 Bars = 0;
			const FString Text = E->GetStatus(Bars), Clue = UTF8_TO_TCHAR(ClueOf(E->GetParty().Looks[E->GetParty().Machine], E->GetParty().Clues[K]).Short);
			S->Check(TEXT("and tells what they saw"), Text.Contains(Clue) && E->GetMarks().Num() == Witnesses - 1 - K, Text);
		});
		if (K == 0) Shot(TEXT("e_3_witness.png"));
	}
	Do(TEXT("suspect"), 0.8f, [=]() { if (const ATTGuest* G = E->GetHelper((E->GetParty().Machine + 1) % Suspects)) Meet(G->GetActorLocation(), G->GetActorForwardVector()); }, nullptr);
	Shot(TEXT("e_3_suspect.png"));
	Do(TEXT("suspect"), 0.6f, [=]() { N->Left = E->GetSecondsLeft(); Tap(EKeys::F); }, [=]() { S->Check(TEXT("the wrong one costs time"), E->IsActive() && !E->IsFighting() && E->GetSecondsLeft() < N->Left - 28.0, FString::Printf(TEXT("%.0f s, before %.0f"), E->GetSecondsLeft(), N->Left)); });
	Do(TEXT("suspect"), 0.8f, [=]() { if (const ATTGuest* G = E->GetHelper(E->GetParty().Machine)) Meet(G->GetActorLocation(), G->GetActorForwardVector()); }, nullptr);
	Shot(TEXT("e_3_machine.png"));
	Do(TEXT("suspect"), 0.8f, [=]() { Tap(EKeys::F); }, [=]()
	{
		S->Check(TEXT("the right one is a machine and fights"), E->IsFighting() && S->GM->Heist->GetMachinesLeft() == 1 && !S->GM->Heist->IsActive() && S->GM->Heist->IsFiring() && E->GetSecondsLeft() > 60.f, FString::Printf(TEXT("%.0f s"), E->GetSecondsLeft()));
	});
	Shot(TEXT("e_3_fight.png"));
	Do(TEXT("suspect"), 1.f, [=]()
	{
		FDamageEvent Hit;
		for (const TWeakObjectPtr<ATTRobber>& M : S->GM->Heist->GetMachines()) if (M.IsValid()) M->TakeDamage(9999.f, Hit, PC, S->Player());
	}, [=]() { S->Check(TEXT("then there is no robbery left"), S->GM->Heist->IsQuiet() && S->GM->Wanted->GetWantedLevel() == 0, FString::FromInt(S->GM->Wanted->GetWantedLevel())); });
	Won(Kind::Disguise);

	Ask(Kind::Bombs, false);
	for (int32 K = 0; K < TTErrand::Bombs; ++K)
	{
		Do(TEXT("bomb"), 0.7f, [=]() { if (E->IsActive()) Go(E->GetPlaces()[0], 130.0); }, [=]() { int32 Bars = 0; S->Check(TEXT("beside a bomb the player has to stand still"), E->IsActive() && E->GetStatus(Bars) == TEXT("Stand still..."), E->GetStatus(Bars)); });
		if (K < 2) Shot(FString::Printf(TEXT("e_4_bomb%d.png"), K));
		Do(TEXT("bomb"), 1.8f, nullptr, [=]() { S->Check(TEXT("then it is stopped"), K + 1 == TTErrand::Bombs ? !E->IsActive() : S->GM->GetMessage().StartsWith(FString::Printf(TEXT("%d OF"), K + 1)), S->GM->GetMessage()); });
	}
	Won(Kind::Bombs);

	Ask(Kind::Score, false);
	Do(TEXT("song"), 0.6f, nullptr, [=]() { S->Check(TEXT("only the guitar plays"), Folk->GetMusic() == TEXT("M_Song1") && E->GetPlaces().Num() == Pages && E->GetMarks().Num() == Pages, Folk->GetMusic()); });
	for (int32 K = 0; K < Pages; ++K)
	{
		Do(TEXT("page"), 0.5f, [=]() { if (E->IsActive()) Go(E->GetPlaces()[0], 300.0); }, nullptr);
		if (K == 0) Shot(TEXT("e_5_page.png"));
		Do(TEXT("page"), 1.f, [=]() { if (E->IsActive() && E->GetPlaces().Num() == Pages - K) Go(E->GetPlaces()[0], 80.0); }, [=]()
		{
			S->Check(TEXT("with every page an instrument joins in"), Folk->GetMusic() == FString::Printf(TEXT("M_Song%d"), K + 2), Folk->GetMusic());
		});
	}
	Won(Kind::Score);
	Do(TEXT("song"), 1.f, nullptr, [=]() { S->Check(TEXT("from now on the musicians know the song"), E->KnowsSong(), FString()); });

	// Nobody waits where there are no people, and the job ends when the player leaves the city.
	Do(TEXT("leave"), 1.f, [=]() { E->StartNow(Kind::Parcel); }, [=]() { S->Check(TEXT("the next one waits"), E->IsPosted(), FString()); });
	Do(TEXT("leave"), 0.6f, [=]() { S->Teleport(S->GM->Mission->GetEntranceLocation() + FVector(1200.0, 0.0, 120.0)); }, [=]() { S->Check(TEXT("in the vault there are no side jobs"), !E->IsPosted() && E->GetMarks().IsEmpty(), FString()); });
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The mode BATTLE ROYALE: a whole match in the city, the end of it, the next one and back. Options as for the zombies.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTRoyaleTest, "TimeTorch.Royale.Mode",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTRoyaleTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	P->bRealTime = true; // the menu at the end pauses the world
	S->Player()->SetCanBeDamaged(false);
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({Name, nullptr, 0.1f, [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }});
		S->Steps.Add({Name, nullptr, 0.4f, nullptr});
	};
	auto Driving = [S]() { int32 N = 0; for (TActorIterator<ATTVehicle> It(S->World); It; ++It) N += It->HasAIDriver() ? 1 : 0; return N; };
	auto Others = [S]() { int32 N = 0; for (TActorIterator<ATTRobber> It(S->World); It; ++It) N += !It->IsDead() && !It->IsA<ATTRival>() ? 1 : 0; return N; };
	ATTRoyale* Royale = S->GM->Royale;
	UTTProfile* Who = S->GM->Story->GetProfile();
	// -Crowd=500: the same with another number of rivals.
	int32 Crowd = 100;
	FParse::Value(FCommandLine::Get(), TEXT("Crowd="), Crowd);
	struct FNotes { TArray<FVector> At; int32 Alive = 0, Moved = 0, Wrong = 0, Most = 0; float Health = 0.f; double Frame = 0.0; int32 Frames = 0; bool bFollows = false; FString Told; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	auto Face = [S, Royale](float Distance)
	{
		// In front of the nearest body, on its side of the walls.
		ATTRival* Best = nullptr;
		const FVector At = S->Player()->GetActorLocation();
		for (TActorIterator<ATTRival> It(S->World); It; ++It) if (!It->IsDead() && (!Best || FVector::Dist2D(It->GetActorLocation(), At) < FVector::Dist2D(Best->GetActorLocation(), At))) Best = *It;
		if (Best)
		{
			const FVector Front = Best->GetActorLocation() + Best->GetActorForwardVector() * Distance;
			S->Teleport(FVector(Front.X, Front.Y, At.Z), (Best->GetActorLocation() - Front).Rotation().Yaw);
		}
		return Best;
	};

	Do(TEXT("the first frames are slow"), 6.f, nullptr, nullptr);
	Do(TEXT("begin"), 4.f, [=]()
	{
		Who->bRoyale = true;
		Who->RoyaleCrowd = Crowd;
		S->GM->Story->ApplyMode();
	}, [=]()
	{
		const TTRoyale::Match& M = Royale->GetMatch();
		S->Check(TEXT("all rivals and nobody else"), Royale->IsRunning() && M.Alive == Crowd && Others() == 0 && Driving() == 0 && S->CountPeds() == 0, FString::Printf(TEXT("%d left, %d machines, %d cars, %d people"), M.Alive, Others(), Driving(), S->CountPeds()));
		S->Check(TEXT("daylight, no police, the vault is shut"), !S->GM->Environment->IsNight() && S->GM->Mission->GetGoals(FVector::ZeroVector).Num() <= 1 && !S->GM->Heist->IsOffered(), FString());
		S->Check(TEXT("no Time Torch"), S->GM->Story->GetTorchGlow() == 0.f && !S->GM->Story->GetTorch().bLit, FString());
		bool bLucky = false; // with many rivals many weapons lie around, now and then one at the start
		for (const TTRoyale::Supply& Lies : M.Supplies) bLucky |= !Lies.bHealth && (Lies.At - M.PlayerAt).Length() < 200.0;
		S->Check(TEXT("one pistol"), S->Player()->OwnsWeapon(TTWeapons::Weapon::Pistol) && (bLucky || !S->Player()->OwnsWeapon(TTWeapons::Weapon::SMG)), bLucky ? TEXT("and what lies at the start") : TEXT(""));
		S->Check(TEXT("on the ground at the start"), FVector::Dist2D(S->Player()->GetActorLocation(), TT::ToVector(M.PlayerAt)) < 200.f && S->Player()->GetActorLocation().Z < 160.f, S->Player()->GetActorLocation().ToString());
		int32 Things = 0;
		for (TActorIterator<ATTPickup> It(S->World); It; ++It) ++Things;
		S->Check(TEXT("weapons lie around"), Things >= TTRoyale::SuppliesFor(M.Level, Crowd) - 3, FString::FromInt(Things));
		S->Check(TEXT("who is near has a body"), Royale->CountBodies() > 0 && Royale->CountBodies() <= TTRoyale::BodiesFor(Crowd), FString::FromInt(Royale->CountBodies()));
		int32 Stopped = 0, Folk = 0, Dressed = 0;
		for (TActorIterator<ATTStoppedRival> It(S->World); It; ++It) ++Stopped;
		for (TActorIterator<ATTPersonRival> It(S->World); It; ++It)
		{
			++Folk;
			const TTFolk::Dress& Look = TTRoyale::CharacterFor(It->GetWho()).Look;
			Dressed += !It->IsMachine() && It->GetVoice() == FString::Printf(TEXT("R%d_"), It->GetWho()) && (It->GetWho() == M.Rivals[It->GetNumber()].Who) && Look.Who > 0;
		}
		S->Check(TEXT("500 people only among 1500, each a character with a voice of its own"), TTRoyale::PeopleFor(Crowd) == (Crowd >= 1500 ? 500 : 0) && (Crowd >= 1500) == (Folk > 0) && Dressed == Folk, FString::Printf(TEXT("%d bodies, %d right"), Folk, Dressed));
		S->Check(TEXT("zombies only from a thousand on, and then 500"), M.Zombies == TTRoyale::ZombiesFor(Crowd) && (Crowd >= 1000) == (M.Zombies == 500) && (M.Zombies > 0) == (Stopped > 0), FString::Printf(TEXT("%d of %d, %d bodies"), M.Zombies, M.Alive, Stopped));
		S->Key(EKeys::Q, IE_Pressed); // held while they walk
		N->At.Reset();
		for (const TTRoyale::Rival& R : M.Rivals) N->At.Add(TT::ToVector(R.At));
	});
	Shot(TEXT("r1_start"));
	Do(TEXT("they walk"), 9.f, nullptr, [=]()
	{
		S->Check(TEXT("the torch does not burn, the world runs on"), !S->GM->Story->GetTorch().bLit && S->GM->Story->GetTorchGlow() == 0.f && UGameplayStatics::GetGlobalTimeDilation(S->World) == 1.f, FString());
		S->Key(EKeys::Q, IE_Released);
		int32 Moved = 0, Bodies = 0, Gone = 0;
		for (const TTRoyale::Rival& R : Royale->GetMatch().Rivals)
		{
			const bool bMoved = N->At.IsValidIndex(R.Number) && FVector::Dist2D(TT::ToVector(R.At), N->At[R.Number]) > 300.0;
			Moved += bMoved;
			Bodies += R.bHeld;
			Gone += R.bHeld && bMoved;
		}
		if (Crowd >= 1500) S->Check(TEXT("some of the people have called out who they are"), Royale->GetCalled() != 0 && FMath::CountBits64(static_cast<uint64>(Royale->GetCalled())) <= TTScript::IntroMost, FString::Printf(TEXT("%x"), Royale->GetCalled()));
		S->Check(TEXT("nobody keeps a shop during the match"), S->GM->Folk->Num() == 0 && S->GM->Folk->GetPrompt(false).IsEmpty(), FString::FromInt(S->GM->Folk->Num()));
		S->Check(TEXT("everybody walks, with a body and without"), Moved * 10 > Crowd * 7 && Gone * 2 > Bodies, FString::Printf(TEXT("%d of %d moved, %d of %d with a body"), Moved, Crowd, Gone, Bodies));
	});
	Do(TEXT("the first shot"), 1.2f, [=]()
	{
		ATTRival* R = Face(700.f);
		N->Alive = Royale->GetMatch().PlayerOut;
		if (R)
		{
			FDamageEvent Event;
			R->TakeDamage(1.f, Event, PC, S->Player());
			N->Moved = R->GetNumber();
		}
		S->Check(TEXT("who is hit turns on the player"), R && Royale->GetMatch().Rivals[N->Moved].Target == TTRoyale::Player, FString());
	}, [=]()
	{
		N->bFollows = false;
	});
	// By the rules it fights whom it sees: the player, or somebody else when that one is nearer or the player is behind a corner. Without anybody it searches where
	// it saw the player last, and when it is badly hurt it runs away. The rules decide a few times a second, so it is asked more than once.
	for (int32 K = 0; K < 4; ++K)
	{
		Do(TEXT("whom it fights"), 0.3f, nullptr, [=]()
		{
			const TTRoyale::Match& M = Royale->GetMatch();
			const TTRoyale::Rival& R = M.Rivals[N->Moved];
			const ATTRival* Body = Royale->GetBody(N->Moved);
			const bool bPlayer = R.Target == TTRoyale::Player, bBody = Body && Body->IsHunting() == bPlayer;
			const double Far = (M.PlayerAt - R.At).Length(), Other = R.Target >= 0 ? (M.Rivals[R.Target].At - R.At).Length() : -1.0;
			N->bFollows |= R.bDead || (bBody && (bPlayer || (R.Target >= 0 ? !R.bSeesPlayer || Other < Far * 1.5 : R.HeardUntil > M.Time || R.FleeUntil > M.Time)));
			N->Told = FString::Printf(TEXT("target %d, player %.0f cm, other %.0f cm, sees the player %d, searches %.1f s, runs away %.1f s, health %.0f of %.0f"), R.Target, Far, Other,
				R.bSeesPlayer ? 1 : 0, R.HeardUntil - M.Time, R.FleeUntil - M.Time, R.Health, R.MaxHealth);
		});
	}
	Do(TEXT("whom it fights"), 0.f, nullptr, [=]()
	{
		S->Check(TEXT("and fights the player or somebody else it sees, searches or runs away"), N->bFollows, N->Told);
	});
	Shot(TEXT("r2_near"));
	Do(TEXT("it goes down"), 0.5f, [=]()
	{
		if (ATTRival* R = Royale->GetBody(N->Moved))
		{
			FDamageEvent Event;
			R->TakeDamage(5000.f, Event, PC, S->Player());
		}
	}, [=]() { S->Check(TEXT("a rival of the player counts"), Royale->GetMatch().PlayerOut == N->Alive + 1 && Royale->GetMatch().Rivals[N->Moved].bDead, FString::FromInt(Royale->GetMatch().PlayerOut)); });
	Shot(TEXT("r3_down"));
	// Whoever was hit may fall or find somebody nearer in a crowd. So: how long somebody was after the player, and with how many shots.
	struct FWatch { int32 After = 0, Seen = 0, Shots = 0, Calls = 0, Quiet = 0; double Nearest = 1e9, Above = 0.0; FString By; TMap<int32, double> Next; };
	TSharedPtr<FWatch> W = MakeShared<FWatch>();
	Do(TEXT("they shoot"), 0.25f, [=]()
	{
		S->Player()->SetCanBeDamaged(true);
		N->Health = S->Player()->GetHealth();
		if (ATTRival* R = Face(650.f)) { FDamageEvent Event; R->TakeDamage(1.f, Event, PC, S->Player()); }
	}, nullptr);
	for (int32 K = 0; K < 120; ++K)
	{
		Do(TEXT("they shoot"), 0.25f, nullptr, [=]()
		{
			if (Royale->IsOver() || S->Player()->GetHealth() < N->Health)
			{
				S->Player()->SetCanBeDamaged(false); // one hit is enough: the result menu would pause the next match
				return;
			}
			int32 After = 0, Seen = 0;
			for (const TTRoyale::Rival& R : Royale->GetMatch().Rivals)
			{
				if (R.bDead || R.Target != TTRoyale::Player) continue;
				// From far away most shots miss: only somebody within twelve metres is sure to hit sooner or later.
				const ATTRival* Body = Royale->GetBody(R.Number);
				const double Away = Body ? FVector::Dist2D(Body->GetActorLocation(), S->Player()->GetActorLocation()) : 1e9;
				if (Away < W->Nearest)
				{
					W->Nearest = Away;
					W->Above = S->Player()->GetActorLocation().Z - Body->GetActorLocation().Z;
					W->By = Body->GetClass()->GetName() + TEXT(" ") + FString::FromInt(static_cast<int32>(R.Type));
				}
				After += Away < 1200.0;
				Seen += R.bSeesPlayer;
				double& Next = W->Next.FindOrAdd(R.Number, R.NextShot);
				W->Shots += R.NextShot > Next;
				Next = R.NextShot;
			}
			W->After += After > 0;
			W->Seen += Seen > 0;
			W->Quiet = After ? 0 : W->Quiet + 1;
			if (W->Quiet < 12) return;
			W->Quiet = 0;
			++W->Calls;
			if (ATTRival* R = Face(650.f)) { FDamageEvent Event; R->TakeDamage(1.f, Event, PC, S->Player()); }
		});
	}
	Do(TEXT("they shoot"), 0.1f, nullptr, [=]()
	{
		S->Check(TEXT("they hurt the player"), S->Player()->GetHealth() < N->Health || Royale->IsOver(),
			FString::Printf(TEXT("%.0f to %.0f; before the first hit: close to the player %.1f s, in sight %.1f s, %d shots or reloads, nearest %.0f cm (%s, the player %.0f cm above), called again %d times"), N->Health, S->Player()->GetHealth(), W->After * 0.25, W->Seen * 0.25, W->Shots, W->Nearest, *W->By, W->Above, W->Calls));
	});
	if (FParse::Param(FCommandLine::Get(), TEXT("RoyaleStart")))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
		return true;
	}
	// Fast forward: the player watches from inside the ring and cannot be hurt.
	Do(TEXT("again"), 1.f, [=]()
	{
		S->Player()->SetCanBeDamaged(false);
		Royale->Restart();
	}, [=]() { S->Check(TEXT("a new match"), Royale->GetMatch().Alive >= Crowd - 2 && Royale->GetMatch().Time < 3.0 && Royale->GetMatch().PlayerOut == 0, FString()); });
	for (int32 K = 0; K < 12; ++K)
	{
		Do(TEXT("the match"), 5.f, [=]()
		{
			UGameplayStatics::SetGlobalTimeDilation(S->World, 6.f);
			const TTRoyale::Ring& R = Royale->GetMatch().Circle;
			if (Royale->IsRunning() && (TT::ToVec2(S->Player()->GetActorLocation()) - R.NextMiddle).Length() > R.NextRadius * 0.8)
			{
				const int32 I = TTRoyale::NearestLine(R.NextMiddle.X), J = TTRoyale::NearestLine(R.NextMiddle.Y);
				S->Teleport(TT::ToVector(TTRoyale::Corner(I, J), 112.0));
			}
		}, [=]()
		{
			for (TActorIterator<ATTRival> It(S->World); It; ++It) N->Wrong += It->GetActorLocation().Z < -50.0 || It->GetActorLocation().Z > 900.0;
			N->Most = FMath::Max(N->Most, Royale->CountBodies());
			UE_LOG(LogTemp, Display, TEXT("ROYALE %.0f s, ring %.0f m, %d left, %d bodies"), Royale->GetMatch().Time, Royale->GetMatch().Circle.Radius / 100.0, Royale->GetMatch().Alive, Royale->CountBodies());
		});
		if (K == 6) Shot(TEXT("r4_late"));
	}
	Do(TEXT("the ring"), 0.4f, [=]()
	{
		UGameplayStatics::SetGlobalTimeDilation(S->World, 1.f);
		S->Check(TEXT("the ring and the others leave few"), Royale->GetMatch().Alive <= (Crowd > 100 ? Crowd * 2 / 3 : 12) && Royale->GetMatch().Time > 200.0, FString::Printf(TEXT("%d left after %.0f s"), Royale->GetMatch().Alive, Royale->GetMatch().Time));
		S->Check(TEXT("all bodies stayed in the streets"), N->Wrong == 0 && N->Most <= TTRoyale::BodiesFor(Crowd), FString::Printf(TEXT("%d wrong, %d at most"), N->Wrong, N->Most));
	}, nullptr);
	Do(TEXT("win"), 1.5f, [=]()
	{
		if (Royale->IsOver()) return;
		TTRoyale::Match& M = Royale->GetMatch();
		for (TTRoyale::Rival& R : M.Rivals) if (!R.bDead) M.Hurt(R.Number, 1e6, TTRoyale::Player);
	}, [=]()
	{
		const FTTResult* R = S->GM->Story->GetResult();
		S->Check(TEXT("the last one standing has won"), Royale->IsOver() && R && R->bRoyale && R->Place == 1 && R->Rank == TTStory::Rank::S && R->Score > 0, R ? R->Title() : FString());
		const int32 Slot = Who->RoyaleSlot(Crowd, Royale->GetMatch().Level);
		S->Check(TEXT("the best result is kept, the heist is not touched"), Who->RoyaleBest[Slot] == 1 && R && Who->RoyaleScores[Slot] == R->Score && Who->BestScore == 0, FString());
		S->Check(TEXT("the result can be shared"), S->GM->Story->GetShareable() && FString(UTF8_TO_TCHAR(R->ShareWords().c_str())).StartsWith(FString::Printf(TEXT("I was the last one standing out of %d in the battle royale on "), Crowd + 1)), R ? FString(UTF8_TO_TCHAR(R->ShareWords().c_str())) : FString());
	});
	Shot(TEXT("r5_won"));
	Do(TEXT("the menu"), 17.f, nullptr, [=]() { S->Check(TEXT("then comes the menu"), PC->Menu.GetScreen() == ETTScreen::Match && PC->Menu.Items[0].Label == TEXT("PLAY AGAIN"), FString::FromInt(static_cast<int32>(PC->Menu.GetScreen()))); });
	Shot(TEXT("r6_menu"));
	Do(TEXT("play again"), 1.5f, [=]() { S->Key(EKeys::Enter, IE_Pressed); S->Key(EKeys::Enter, IE_Released); }, [=]()
	{
		S->Check(TEXT("PLAY AGAIN starts the next match"), Royale->IsRunning() && !PC->Menu.IsOpen() && Royale->GetMatch().Alive >= Crowd - 2 && !S->Player()->IsDead(), FString::Printf(TEXT("%d left"), Royale->GetMatch().Alive));
	});
	Do(TEXT("outside"), 2.f, [=]()
	{
		// Straight to the third stage, at the edge of the city.
		S->Player()->SetCanBeDamaged(true);
		TTRoyale::Match& M = Royale->GetMatch();
		M.Time = 205.0;
		M.Circle = TTRoyale::RingAt(M.Time, M.Crowd, M.Final);
		S->Teleport(TT::ToVector(TTRoyale::Corner(M.Final.X > 0 ? 0 : TTRoyale::Corners - 1, 8), 112.0));
		N->Health = S->Player()->GetHealth();
	}, [=]()
	{
		S->Check(TEXT("outside the ring it hurts"), Royale->IsPlayerOutside() && S->Player()->GetHealth() < N->Health - 3.f && Royale->GetObjectiveText().StartsWith(TEXT("GET INTO THE RING")), FString::Printf(TEXT("%.0f to %.0f, %s"), N->Health, S->Player()->GetHealth(), *Royale->GetObjectiveText()));
	});
	Shot(TEXT("r7_outside"));
	Do(TEXT("down"), 2.f, [=]() { FDamageEvent Event; S->Player()->TakeDamage(1000.f, Event, nullptr, nullptr); }, [=]()
	{
		const FTTResult* R = S->GM->Story->GetResult();
		S->Check(TEXT("one life: the place is known at once"), S->Player()->IsDead() && Royale->IsOver() && !S->GM->IsPlayerRespawning() && R && R->Place > 1 && R->Place >= Royale->GetMatch().Alive + 1, R ? R->Title() : FString());
	});
	Shot(TEXT("r8_out"));
	Do(TEXT("back"), 9.f, [=]()
	{
		Who->bRoyale = false;
		S->GM->Story->ApplyMode();
		S->Player()->SetCanBeDamaged(false);
	}, [=]()
	{
		S->Check(TEXT("back in the heist: machines, traffic, people, two weapons, a living player"), !Royale->IsOn() && !S->GM->Story->GetResult() && Others() > 0 && Royale->CountBodies() == 0 && Driving() > 3 && S->CountPeds() > 10 && !S->Player()->IsDead() && S->Player()->OwnsWeapon(TTWeapons::Weapon::SMG),
			FString::Printf(TEXT("%d machines, %d cars, %d people"), Others(), Driving(), S->CountPeds()));
	});
	Do(TEXT("young"), 2.f, [=]()
	{
		Who->bRoyale = true;
		Who->SetAudience(TTStory::Audience::Younger);
		S->GM->Story->ApplyMode();
	}, [=]() { S->Check(TEXT("never for younger players"), S->GM->Story->IsExplorer() && !S->GM->Story->IsRoyale() && !Royale->IsOn(), FString()); });

	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// What was broken in 1.0.8 and has to stay repaired: mode changes at the wrong moment, giants, cars, coming back.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTRepairTest, "TimeTorch.Repairs.All",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTRepairTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	P->bRealTime = true;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	ATTRoyale* Royale = S->GM->Royale;
	ATTMazeMission* Mission = S->GM->Mission;
	ATTStoryDirector* Story = S->GM->Story;
	UTTProfile* Who = Story->GetProfile();
	struct FNotes { TWeakObjectPtr<ATTRobber> Foe; TWeakObjectPtr<ATTPedestrian> Person; TWeakObjectPtr<ATTPickup> Kit; float Number = 0.f; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	auto Hurt = [S](float Amount)
	{
		FDamageEvent Event;
		S->Player()->SetCanBeDamaged(true);
		S->Player()->TakeDamage(Amount, Event, nullptr, nullptr);
		S->Player()->SetCanBeDamaged(false);
	};
	auto Mode = [Who, Story](bool bZombies, bool bRoyale)
	{
		Who->bZombies = bZombies;
		Who->bRoyale = bRoyale;
		Story->ApplyMode();
	};
	const double Strip = -(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 300.0);
	Do(TEXT("the first frames are slow"), 6.f, nullptr, nullptr);

	Do(TEXT("fire"), 0.6f, [=]()
	{
		GEngine->SetMaxFPS(20.f);
		S->Teleport(FVector(Strip, -22000.0, 120.0), 180.f);
		S->Key(EKeys::Two, IE_Pressed);
		S->Key(EKeys::Two, IE_Released);
	}, nullptr);
	Do(TEXT("fire"), 1.5f, [=]() { S->Key(EKeys::LeftMouseButton, IE_Pressed); S->Key(EKeys::LeftMouseButton, IE_Released); S->Key(EKeys::LeftMouseButton, IE_Pressed); N->Number = static_cast<float>(S->Player()->GetAmmo(TTWeapons::Weapon::SMG).Mag); }, [=]()
	{
		S->Key(EKeys::LeftMouseButton, IE_Released);
		GEngine->SetMaxFPS(0.f);
		const int32 Shots = FMath::RoundToInt32(N->Number) - S->Player()->GetAmmo(TTWeapons::Weapon::SMG).Mag;
		S->Check(TEXT("20 pictures per second: the SMG fires as fast as it should"), Shots >= 17 && Shots <= 23, FString::Printf(TEXT("%d shots in 1.5 s, 20 expected"), Shots));
		S->GM->Wanted->Clear(false);
	});
	Do(TEXT("medkit"), 0.6f, [=]() { Who->Bag = TTBag::Most; N->Kit = ATTPickup::SpawnPickup(S->World, S->Player()->GetActorLocation(), ETTPickupKind::Health, TTWeapons::Weapon::Pistol, 50, 0.f); }, [=]()
	{
		S->Check(TEXT("nobody needs a medkit with full health and a full bag"), N->Kit.IsValid(), FString());
		Hurt(60.f);
	});
	Do(TEXT("medkit"), 0.8f, nullptr, [=]() { S->Check(TEXT("whoever stands on it and is hurt takes it"), !N->Kit.IsValid() && S->Player()->GetHealth() > S->Player()->GetMaxHealth() - 15.f, FString::Printf(TEXT("%.0f health"), S->Player()->GetHealth())); });

	Do(TEXT("chase"), 0.5f, [=]() { for (int32 K = 0; K < 6; ++K) S->GM->Wanted->ReportCrime(TTLogic::Crime::CopAssault, S->Player()->GetActorLocation()); }, [=]()
	{
		N->Number = static_cast<float>(S->GM->Wanted->GetWantedLevel());
		Who->bExplorer = true;
		Story->ApplyMode();
	});
	Do(TEXT("explorer"), 0.5f, nullptr, [=]()
	{
		S->Check(TEXT("explorer mode ends a chase"), N->Number > 0.f && S->GM->Wanted->GetWantedLevel() == 0, FString::Printf(TEXT("level %.0f before"), N->Number));
		S->Teleport(Mission->CellWorld(Mission->GetMaze().Box) + FVector(150.f, 0.f, 0.f));
	});
	Do(TEXT("in the maze"), 1.f, nullptr, [=]()
	{
		const bool bRuns = Mission->GetState() != ETTMissionState::GoToMaze;
		Who->bExplorer = false;
		Story->ApplyMode();
		S->Check(TEXT("another mode begins at the gate"), bRuns && !Mission->IsInMaze(S->Player()->GetActorLocation()) && Mission->GetState() == ETTMissionState::GoToMaze, S->Player()->GetActorLocation().ToCompactString());
	});

	Do(TEXT("parked at the gate"), 1.f, [=]()
	{
		for (TActorIterator<ATTVehicle> It(S->World); It; ++It) if (!It->HasAIDriver() && !It->IsPolice() && It->GetModel() <= TTCar::Taxi) { S->Car = *It; break; }
		if (S->Car.IsValid()) S->Car->SetActorLocationAndRotation(Mission->GetEntranceLocation() + FVector(-60.f, 0.f, 0.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		S->Teleport(Mission->GetEntranceLocation() + FVector(-1500.f, 0.f, 20.f));
	}, [=]()
	{
		S->Mark = S->Car.IsValid() ? S->Car->GetActorLocation() : FVector::ZeroVector;
		S->GM->RestartVault();
	});
	Do(TEXT("parked at the gate"), 1.f, nullptr, [=]()
	{
		const FVector At = S->Player()->GetActorLocation();
		S->Check(TEXT("nobody comes back inside a parked car"), S->Car.IsValid() && !S->World->EncroachingBlockingGeometry(S->Player(), At + FVector(0.f, 0.f, 4.f), FRotator::ZeroRotator) && FVector::Dist2D(S->Car->GetActorLocation(), S->Mark) < 60.f && FVector::Dist2D(At, Mission->GetEntranceLocation()) < 800.f, FString::Printf(TEXT("%.0f cm from the gate, the car moved %.0f cm"), FVector::Dist2D(At, Mission->GetEntranceLocation()), S->Car.IsValid() ? FVector::Dist2D(S->Car->GetActorLocation(), S->Mark) : -1.f));
	});
	Do(TEXT("beside the wall"), 1.2f, [=]()
	{
		// The driver's door touches the outer wall.
		const TTMaze::Maze& Maze = Mission->GetMaze();
		const FVector Last = Mission->CellWorld(TTMaze::Cell(5, Maze.H - 1));
		if (S->Car.IsValid()) S->Car->SetActorLocationAndRotation(FVector(Last.X, Last.Y + TTMaze::CellSize * 0.5 + 20.0 + 95.0 + 12.0, 90.0), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
		if (S->Car.IsValid()) S->Player()->EnterVehicle(S->Car.Get());
	}, [=]()
	{
		const bool bIn = S->Player()->IsInVehicle();
		S->Player()->ExitVehicle();
		S->Check(TEXT("nobody gets out through the wall of the maze"), bIn && !Mission->IsInMaze(S->Player()->GetActorLocation()), S->Player()->GetActorLocation().ToCompactString());
	});

	// ---- what was repaired for 1.0.11
	Do(TEXT("shotgun"), 0.6f, [=]()
	{
		S->Teleport(FVector(Strip, -22000.0, 120.0), 180.f);
		S->Player()->GiveAmmo(TTWeapons::Weapon::Shotgun, 6);
		S->Key(EKeys::Three, IE_Pressed);
		S->Key(EKeys::Three, IE_Released);
	}, nullptr);
	Do(TEXT("shotgun"), 0.1f, [=]() { N->Number = static_cast<float>(S->Player()->GetAmmo(TTWeapons::Weapon::Shotgun).Mag); S->Key(EKeys::LeftMouseButton, IE_Pressed); S->Key(EKeys::LeftMouseButton, IE_Released); }, nullptr);
	Do(TEXT("shotgun"), 0.1f, [=]() { S->Key(EKeys::One, IE_Pressed); S->Key(EKeys::One, IE_Released); }, nullptr);
	Do(TEXT("shotgun"), 0.3f, [=]() { S->Key(EKeys::Three, IE_Pressed); S->Key(EKeys::Three, IE_Released); }, nullptr);
	Do(TEXT("shotgun"), 0.1f, [=]() { S->Key(EKeys::LeftMouseButton, IE_Pressed); S->Key(EKeys::LeftMouseButton, IE_Released); }, [=]()
	{
		const int32 Shots = FMath::RoundToInt32(N->Number) - S->Player()->GetAmmo(TTWeapons::Weapon::Shotgun).Mag;
		S->Check(TEXT("changing the weapon does not shorten the pause after a shot"), Shots == 1, FString::Printf(TEXT("%d shots"), Shots));
		S->Check(TEXT("rounds for the pistol are not taken: it never runs out"), !S->Player()->GiveAmmo(TTWeapons::Weapon::Pistol, 12), FString());
		S->GM->Wanted->Clear(false);
		Who->FoundItems = 0;
		N->Kit = ATTPickup::SpawnClothes(S->World, S->Player()->GetActorLocation() - FVector(0.f, 0.f, 46.f), 0, 60.f, false);
		S->Check(TEXT("something to wear at the feet of the player is taken at once"), !N->Kit.IsValid() && Who->FoundItems == 1, FString::FromInt(Who->FoundItems));
	});
	Do(TEXT("slow time"), 1.4f, [=]() { UGameplayStatics::SetGlobalTimeDilation(S->World, 0.2f); S->GM->ShowMessage(TEXT("TEST"), 1.f, FLinearColor::White); }, [=]()
	{
		S->Check(TEXT("a message does not stay longer while the time is slow"), S->GM->GetMessageAlpha() == 0.f, FString::Printf(TEXT("%.2f"), S->GM->GetMessageAlpha()));
		UGameplayStatics::SetGlobalTimeDilation(S->World, 1.f);
	});

	Do(TEXT("knocked down"), 0.9f, [=]()
	{
		float Least = 1e9f;
		N->Person.Reset();
		for (TActorIterator<ATTPedestrian> It(S->World); It; ++It)
		{
			const float Far = static_cast<float>(FVector::Dist2D(It->GetActorLocation(), S->Player()->GetActorLocation()));
			if (!It->IsDead() && !It->IsDown() && Far < Least) { Least = Far; N->Person = *It; }
		}
		if (!N->Person.IsValid()) return;
		const FVector At = N->Person->GetActorLocation();
		S->Teleport(At + FVector(-420.f, 0.f, 20.f), 0.f); // in the picture, so that the body really moves
		N->Person->KnockDown(At + FVector(-100.f, 0.f, 0.f), 0.8f);
		S->Mark = At;
	}, nullptr);
	Do(TEXT("knocked down"), 0.35f, nullptr, [=]()
	{
		const float Moved = N->Person.IsValid() ? static_cast<float>(FVector::Dist2D(N->Person->GetActorLocation(), S->Mark)) : -1.f;
		S->Check(TEXT("who gets up does not slide over the street"), N->Person.IsValid() && N->Person->IsDown() && Moved >= 0.f && Moved < 5.f, FString::Printf(TEXT("%.0f cm"), Moved));
	});
	Do(TEXT("knocked down"), 3.f, nullptr, [=]()
	{
		const float Moved = N->Person.IsValid() ? static_cast<float>(FVector::Dist2D(N->Person->GetActorLocation(), S->Mark)) : -1.f;
		S->Check(TEXT("and then runs away"), N->Person.IsValid() && !N->Person->IsDown() && Moved > 60.f, FString::Printf(TEXT("%.0f cm"), Moved));
	});

	auto Guard = [S, Mission, N](const FVector& Where)
	{
		N->Foe.Reset();
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			if (!It->IsDead() && It->GetType() != TTWeapons::RobberType::Boss && !It->IsA<ATTZombie>() && (!N->Foe.IsValid() || It->GetType() == TTWeapons::RobberType::Rusher)) N->Foe = *It;
		}
		if (N->Foe.IsValid()) N->Foe->SetActorLocation(Where, false, nullptr, ETeleportType::TeleportPhysics);
	};
	Do(TEXT("at the gate"), 5.f, [=]()
	{
		const FVector Door = Mission->GetEntranceLocation();
		Guard(Door + FVector(-500.f, 0.f, 10.f));
		S->Teleport(Door + FVector(-3200.f, 0.f, 20.f), 0.f);
		if (N->Foe.IsValid()) N->Foe->Alert(S->Player()->GetActorLocation(), false);
	}, [=]()
	{
		const float Out = N->Foe.IsValid() ? static_cast<float>(FVector::Dist2D(N->Foe->GetActorLocation(), Mission->GetEntranceLocation())) : -1.f;
		S->Check(TEXT("guard machines hold the gate and do not follow into the city"), Out >= 0.f && Out < 1700.f, FString::Printf(TEXT("%.0f cm from the gate"), Out));
	});
	Do(TEXT("beside the gate"), 7.f, [=]()
	{
		// Behind the corner of the wall: the straight way to the coin is closed.
		S->Teleport(FVector(Strip, -22000.0, 120.0), 180.f);
		Guard(Mission->GetEntranceLocation() + FVector(-150.f, 1100.f, 10.f));
		if (N->Foe.IsValid()) N->Foe->Alert(Mission->CellWorld(Mission->GetMaze().Box), false);
	}, [=]()
	{
		S->Check(TEXT("a guard machine outside goes back through the gate"), N->Foe.IsValid() && Mission->IsInMaze(N->Foe->GetActorLocation()), N->Foe.IsValid() ? N->Foe->GetActorLocation().ToCompactString() : FString());
	});

	Do(TEXT("larger maze"), 0.3f, [=]()
	{
		Who->Level = 0;
		Mission->StartRun(77);
		const TTMaze::Maze& Small = Mission->GetMaze();
		const FVector Last = Mission->CellWorld(TTMaze::Cell(6, Small.H - 1));
		S->Teleport(FVector(Last.X, Last.Y + TTMaze::CellSize * 0.5 + 300.0, 120.0));
	}, [=]()
	{
		const bool bOutside = !Mission->IsInMaze(S->Player()->GetActorLocation());
		Who->Level = 24;
		Mission->StartRun(78);
		S->Check(TEXT("a larger maze does not grow around the player"), bOutside && !Mission->IsInMaze(S->Player()->GetActorLocation()), S->Player()->GetActorLocation().ToCompactString());
		Who->Level = 5;
		Mission->StartRun(79);
		S->Teleport(Mission->CellWorld(Mission->GetMaze().Entrance));
	});
	Do(TEXT("second chance"), 0.3f, nullptr, [=]()
	{
		// The same machine goes down in every try; from the third one on it stays away.
		S->GM->Story->ClearRewinds();
		FString Seen, Wounds;
		bool bRight = true, bWorn = true;
		auto Boss = [S]() -> ATTRobber*
		{
			for (TActorIterator<ATTRobber> It(S->World); It; ++It) if (It->GetType() == TTWeapons::RobberType::Boss && It->GetNumber() == 0 && !It->IsDead() && !It->IsActorBeingDestroyed()) return *It;
			return nullptr;
		};
		for (int32 Try = 0; Try < 4; ++Try)
		{
			if (ATTRobber* B = Boss()) B->TakeDamage(40.f, FDamageEvent(), PC, S->Player());
			const int32 Before = Mission->GetRobbersAlive();
			Guard(Mission->CellWorld(Mission->GetMaze().Entrance));
			if (N->Foe.IsValid()) N->Foe->TakeDamage(100000.f, FDamageEvent(), PC, S->Player());
			const int32 Down = Mission->GetRobbersAlive();
			S->GM->Story->OnRewind();
			Mission->ResetRun();
			const int32 After = Mission->GetRobbersAlive();
			bRight &= Down == Before - 1 && After == (Try < TTStory::RewindsUntilHelp ? Before : Before - 1);
			Seen += FString::Printf(TEXT("%d>%d>%d "), Before, Down, After);
			const float Lost = Boss() ? Boss()->GetMaxHealth() - Boss()->GetHealth() : -1.f;
			bWorn &= FMath::IsNearlyEqual(Lost, 40.f * FMath::Max(0, Try + 1 - TTStory::RewindsUntilHelp), 0.1f);
			Wounds += FString::Printf(TEXT("%.0f "), Lost);
		}
		S->GM->Story->ClearRewinds();
		S->Check(TEXT("from the third try on a machine that goes down stays down"), bRight, Seen);
		S->Check(TEXT("from the third try on the vault guard keeps its damage"), bWorn, Wounds);
		Mission->RestartRun();
		S->Check(TEXT("a restarted vault has a whole vault guard"), Boss() && Boss()->GetHealth() == Boss()->GetMaxHealth(), Boss() ? FString::SanitizeFloat(Boss()->GetHealth()) : FString());
		Mission->StartRun(79);
		S->Teleport(Mission->CellWorld(Mission->GetMaze().Entrance));
	});
	Do(TEXT("looking through the modes"), 0.6f, nullptr, [=]()
	{
		auto Next = [PC]() { for (FTTMenuItem& I : PC->Menu.Items) if (I.Label == FTTMenu::ModeLabel()) { const TFunction<void(int32)> Act = I.Act; Act(1); break; } };
		const bool bRuns = Mission->GetState() == ETTMissionState::Searching;
		PC->Menu.Open(ETTScreen::Settings);
		Next(); PC->Menu.Open(ETTScreen::Settings);
		Next(); PC->Menu.Open(ETTScreen::Settings);
		Next();
		PC->Menu.Close();
		S->Check(TEXT("who only looks through the modes keeps the vault"), bRuns && !Who->IsZombies() && !Who->IsRoyale() && Mission->GetState() == ETTMissionState::Searching, FString());
		PC->Menu.Open(ETTScreen::Settings);
		Next();
		const bool bWaits = Mission->GetState() == ETTMissionState::Searching;
		PC->Menu.Close();
		S->Check(TEXT("a new mode begins when the menu closes"), bWaits && Who->IsZombies() && Mission->GetState() == ETTMissionState::GoToMaze, FString());
	});

	Do(TEXT("run over"), 1.f, [=]()
	{
		Mode(true, false);
		// The traffic may have cleared away the car of the steps before.
		for (TActorIterator<ATTVehicle> It(S->World); It && !S->Car.IsValid(); ++It) if (!It->HasAIDriver() && !It->IsPolice() && It->GetModel() <= TTCar::Taxi && !It->IsActorBeingDestroyed()) S->Car = *It;
		if (S->Car.IsValid()) S->Car->SetActorLocationAndRotation(FVector(Strip, -22000.0, 90.0), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		S->Teleport(FVector(Strip + 260.0, -22000.0, 120.0));
	}, [=]()
	{
		if (S->Car.IsValid()) S->Player()->EnterVehicle(S->Car.Get());
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTZombie* Z = S->World->SpawnActor<ATTZombie>(ATTZombie::StaticClass(), FVector(Strip, -17500.0, 100.0), FRotator(0.f, -90.f, 0.f), Params);
		Z->SetupInStreet(TTWeapons::RobberType::Boss, TTZombie::SkillFor(1, 5), 900);
		N->Foe = Z;
		S->Key(EKeys::W, IE_Pressed);
	});
	Do(TEXT("run over"), 5.5f, nullptr, [=]()
	{
		S->Key(EKeys::W, IE_Released);
		const bool bDown = !N->Foe.IsValid() || N->Foe->IsDead();
		S->Check(TEXT("a fast car runs a zombie over and goes on"), bDown && S->Car.IsValid() && S->Car->GetSpeedKmh() > 50.f, FString::Printf(TEXT("%s, %.0f km/h"), bDown ? TEXT("down") : TEXT("stands"), S->Car.IsValid() ? S->Car->GetSpeedKmh() : -1.f));
		S->Player()->ExitVehicle();
	});

	Do(TEXT("giant"), 1.f, [=]()
	{
		Who->Level = 24;
		S->Teleport(FVector(Strip, -22000.0, 120.0));
		S->GM->RestartVault();
	}, [=]()
	{
		for (TActorIterator<ATTZombie> It(S->World); It; ++It)
		{
			if (!It->IsDead() && It->GetType() == TTWeapons::RobberType::Boss && Mission->IsInMaze(It->GetActorLocation())) { N->Foe = *It; break; }
		}
		if (!N->Foe.IsValid()) return;
		// Next to it, on the open side of its cell.
		const TTMaze::Maze& Maze = Mission->GetMaze();
		TTMaze::Cell Home;
		Mission->CellAt(N->Foe->GetActorLocation(), Home);
		const std::vector<TTMaze::Cell> Way = TTMaze::Path(Maze, Home, Maze.Entrance);
		const FVector To = (Mission->CellWorld(Way[FMath::Min<size_t>(1, Way.size() - 1)]) - N->Foe->GetActorLocation()).GetSafeNormal2D();
		for (TActorIterator<ATTZombie> It(S->World); It; ++It) if (*It != N->Foe.Get()) It->Destroy();
		S->Teleport(N->Foe->GetActorLocation() + To * 160.0, static_cast<float>((-To).Rotation().Yaw));
		N->Number = S->Player()->GetHealth();
		S->Player()->SetCanBeDamaged(true);
	});
	Do(TEXT("giant"), 2.5f, nullptr, [=]()
	{
		S->Player()->SetCanBeDamaged(false);
		S->Check(TEXT("a giant of MASTER 5 reaches who stands in front of it"), N->Foe.IsValid() && (S->Player()->IsDead() || S->Player()->GetHealth() < N->Number), FString::Printf(TEXT("%.0f to %.0f, size %.2f"), N->Number, S->Player()->GetHealth(), N->Foe.IsValid() ? N->Foe->GetActorScale3D().Z : 0.0));
	});
	Do(TEXT("back at the gate"), 4.f, nullptr, nullptr);

	Do(TEXT("in the air"), 0.1f, [=]() { Who->Level = 5; Mode(false, false); S->Teleport(FVector(Strip, -20000.0, 520.0)); }, [=]() { Hurt(1000.f); });
	Do(TEXT("in the air"), 1.3f, nullptr, [=]()
	{
		S->Check(TEXT("who goes down in the air falls to the ground"), S->Player()->IsDead() && S->Player()->GetActorLocation().Z < 130.0 && S->Player()->GetActorLocation().Z > 60.0, FString::Printf(TEXT("%.0f cm up"), S->Player()->GetActorLocation().Z));
		// And now, while the player is on the way back: the other mode.
		N->Number = S->GM->IsPlayerRespawning() ? 1.f : 0.f;
		Who->Level = 24;
		Who->RoyaleCrowd = 500;
		Mode(false, true);
	});
	Do(TEXT("match"), 0.5f, nullptr, [=]() { S->Mark = S->Player()->GetActorLocation(); });
	Do(TEXT("match"), 4.5f, nullptr, [=]()
	{
		S->Check(TEXT("a match that begins during a respawn keeps the player"), N->Number > 0.f && Royale->IsRunning() && !S->GM->IsPlayerRespawning() && !S->Player()->IsDead() && FVector::Dist2D(S->Player()->GetActorLocation(), S->Mark) < 300.f && S->Player()->InputEnabled(), FString::Printf(TEXT("%.0f cm away"), FVector::Dist2D(S->Player()->GetActorLocation(), S->Mark)));
		// The level of the match counts, also when the vault still has another one.
		Who->Level = 0;
		Royale->Restart();
	});
	Do(TEXT("recovery"), 0.3f, nullptr, [=]()
	{
		S->Check(TEXT("a match begins with the full health of its level"), S->Player()->GetMaxHealth() == static_cast<float>(TTStory::LevelFor(0).Own) && S->Player()->GetHealth() == S->Player()->GetMaxHealth(), FString::Printf(TEXT("%.0f of %.0f"), S->Player()->GetHealth(), S->Player()->GetMaxHealth()));
		Hurt(120.f);
		UGameplayStatics::SetGlobalTimeDilation(S->World, 8.f);
	});
	Do(TEXT("recovery"), 4.5f, nullptr, [=]()
	{
		UGameplayStatics::SetGlobalTimeDilation(S->World, 1.f);
		S->Check(TEXT("health recovers as far as the level of the match says"), Mission->GetLevel() == 24 && S->Player()->GetHealth() > 0.9f * S->Player()->GetMaxHealth(), FString::Printf(TEXT("%.0f of %.0f"), S->Player()->GetHealth(), S->Player()->GetMaxHealth()));
		const int32 Slot = Who->RoyaleSlot(500, 3);
		Story->OnMatchOver(300, 500, 1, 3, 60.f);
		const int32 First = Who->RoyaleBest[Slot];
		Story->OnMatchOver(256, 500, 1, 3, 60.f);
		S->Check(TEXT("places above 255 are kept as they are"), First == 300 && Who->RoyaleBest[Slot] == 256, FString::Printf(TEXT("%d, then %d"), First, Who->RoyaleBest[Slot]));
		Mode(false, false);
	});
	Do(TEXT("card"), 0.5f, nullptr, [=]()
	{
		S->Check(TEXT("the card of a match does not stay in another mode"), !Royale->IsOn() && !Story->GetResult(), FString());
		Who->VaultsCleared = 7;
		Who->TotalScore = Who->BestScore = 900;
		Who->FoundItems = 5;
		Who->ForgetPlayer();
		S->Check(TEXT("on a shared screen the next player starts from the beginning"), Who->VaultsCleared == 0 && Who->TotalScore == 0 && Who->FoundItems == 0 && Who->RoyaleBest[Who->RoyaleSlot(500, 3)] == 0 && Who->GetAudience() == TTStory::Audience::Unknown, FString());
		Who->SetAudience(TTStory::Audience::OldEnough);
		Story->ApplyMode();
		// Large text: everything stays above the keys. For the eye.
		Who->TextScale = 1.5f;
		Who->Level = 20;
		PC->Menu.Open(ETTScreen::Settings);
		for (int32 K = 0; K < PC->Menu.Items.Num(); ++K) if (PC->Menu.Items[K].Label == FTTMenu::DifficultyLabel()) PC->Menu.Selected = K;
	});
	if (!Folder.IsEmpty())
	{
		Do(TEXT("picture"), 0.3f, nullptr, [Folder]() { FScreenshotRequest::RequestScreenshot(Folder / TEXT("f_settings.png"), true, false); });
		Do(TEXT("picture"), 0.5f, nullptr, [=]()
		{
			Who->TextScale = 1.5f;
			Who->bRoyale = true;
			PC->Menu.Open(ETTScreen::Title);
			PC->Menu.Selected = 1;
		});
		Do(TEXT("picture"), 0.3f, nullptr, [Folder]() { FScreenshotRequest::RequestScreenshot(Folder / TEXT("f_title.png"), true, false); });
		Do(TEXT("picture"), 0.5f, nullptr, nullptr);
	}
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The body does what happens: reloading, being hit, striking, landing, standing on a kerb. The camera answers without moving the aim.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTMotionTest, "TimeTorch.Motion.All",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTMotionTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	APlayerController* PC = P->World->GetFirstPlayerController();
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	UTTProfile* Who = S->GM->Story->GetProfile();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [Folder](const TCHAR* Name) { if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); };
	auto Body = [](const ATTHumanBase* Who) { return Cast<UTTHumanAnim>(Who->GetMesh()->GetAnimInstance()); };
	auto Hand = [S]() { return S->Player()->GetActorTransform().InverseTransformPosition(S->Player()->GetMesh()->GetSocketLocation(TEXT("hand_l"))); };
	// A second camera beside the player; the player goes on as before.
	TSharedPtr<TWeakObjectPtr<ACameraActor>> Side = MakeShared<TWeakObjectPtr<ACameraActor>>();
	auto Look = [S, PC, Side](const FVector& From, const FVector& At)
	{
		if (!Side->IsValid())
		{
			*Side = S->World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
			(*Side)->GetCameraComponent()->SetFieldOfView(50.f);
			(*Side)->GetCameraComponent()->SetConstraintAspectRatio(false);
		}
		const FTransform Me = S->Player()->GetActorTransform();
		const FVector Eye = Me.TransformPosition(From);
		(*Side)->SetActorLocationAndRotation(Eye, (Me.TransformPosition(At) - Eye).Rotation());
		PC->SetViewTarget(Side->Get());
	};
	auto Back = [S, PC]() { PC->SetViewTarget(S->Player()); };
	const FVector Beside(60.f, 230.f, 45.f), Chest(20.f, 0.f, 25.f);
	const double Strip = -(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 300.0);
	TSharedPtr<TWeakObjectPtr<ATTZombie>> Foe = MakeShared<TWeakObjectPtr<ATTZombie>>();

	Do(TEXT("the first frames are slow"), 4.f, nullptr, [=]() { S->Teleport(FVector(Strip, -22000.0, 120.0), 180.f); S->Key(EKeys::Two, IE_Pressed); S->Key(EKeys::Two, IE_Released); });
	Do(TEXT("aim"), 1.f, [=]() { S->Key(EKeys::RightMouseButton, IE_Pressed); S->Key(EKeys::RightMouseButton, IE_Released); S->Key(EKeys::RightMouseButton, IE_Pressed); }, nullptr);
	Do(TEXT("fire"), 0.12f, [=]() { S->Mark = FVector(1.0, 0.0, 0.0); S->Key(EKeys::LeftMouseButton, IE_Pressed); S->Key(EKeys::LeftMouseButton, IE_Released); S->Key(EKeys::LeftMouseButton, IE_Pressed); Shot(TEXT("m_fire0.png")); }, nullptr);
	for (int32 K = 0; K < 20; ++K)
	{
		Do(TEXT("fire"), 0.02f, nullptr, [=]()
		{
			// The worst agreement of view and aim, the widest roll and zoom of this burst.
			FVector Eye; FRotator View;
			PC->GetPlayerViewPoint(Eye, View);
			S->Mark.X = FMath::Min(S->Mark.X, FVector::DotProduct(View.Vector(), PC->GetControlRotation().Vector()));
			S->Mark.Y = FMath::Max(S->Mark.Y, FMath::Abs(View.Roll));
			S->Mark.Z = FMath::Max(S->Mark.Z, FMath::Abs(PC->PlayerCameraManager->GetFOVAngle() - 90.0));
			if (K == 6) Shot(TEXT("m_fire1.png"));
			if (K == 14) Shot(TEXT("m_fire2.png"));
		});
	}
	Do(TEXT("fire"), 0.05f, nullptr, [=]() { S->Check(TEXT("the camera feels a shot and still looks at the same point"), S->Mark.X > 0.99999 && S->Mark.Y > 0.03 && S->Mark.Z > 0.05, FString::Printf(TEXT("%.6f, roll %.2f, zoom %.2f degrees"), S->Mark.X, S->Mark.Y, S->Mark.Z)); });
	Do(TEXT("calm"), 0.5f, [=]() { Who->bCalmEffects = true; }, [=]()
	{
		FVector Eye; FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		S->Check(TEXT("calm effects: the camera stays still"), FMath::Abs(View.Roll) < 0.001 && FMath::IsNearlyEqual(PC->PlayerCameraManager->GetFOVAngle(), 90.f, 0.01f), FString::Printf(TEXT("roll %.3f"), View.Roll));
		Who->bCalmEffects = false;
		S->Key(EKeys::LeftMouseButton, IE_Released);
	});
	Do(TEXT("reload"), 0.7f, [=]() { S->GM->Wanted->Clear(false); S->Mark = Hand(); Look(Beside, Chest); S->Key(EKeys::R, IE_Pressed); S->Key(EKeys::R, IE_Released); }, [=]()
	{
		const float Moved = static_cast<float>(FVector::Dist(Hand(), S->Mark));
		S->Check(TEXT("the left hand fetches the magazine"), S->Player()->IsReloading() && Body(S->Player())->GetUpperWeight() > 0.95f && Moved > 8.f, FString::Printf(TEXT("moved %.0f cm"), Moved));
		Shot(TEXT("m_reload.png"));
	});
	Do(TEXT("reload"), 0.4f, nullptr, [=]() { Shot(TEXT("m_reload2.png")); });
	Do(TEXT("other weapon"), 0.4f, [=]() { S->Key(EKeys::One, IE_Pressed); S->Key(EKeys::One, IE_Released); }, [=]() { S->Check(TEXT("another weapon ends the reloading"), !S->Player()->IsReloading() && Body(S->Player())->GetUpperWeight() < 0.05f, FString::Printf(TEXT("%.2f"), Body(S->Player())->GetUpperWeight())); });

	Do(TEXT("zombie"), 1.2f, [=]()
	{
		Who->bZombies = true;
		S->GM->Story->ApplyMode();
	}, [=]()
	{
		S->Teleport(FVector(Strip, -22000.0, 120.0), 180.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTZombie* Z = S->World->SpawnActor<ATTZombie>(ATTZombie::StaticClass(), FVector(Strip - 130.0, -22000.0, 110.0), FRotator::ZeroRotator, Params);
		Z->SetupInStreet(static_cast<TTWeapons::RobberType>(0), TTZombie::SkillFor(1, 5), 900);
		*Foe = Z;
		S->Player()->SetCanBeDamaged(true);
		S->HealthMark = 0.f;
		Look(FVector(70.f, 300.f, 45.f), FVector(65.f, 0.f, 20.f));
	});
	for (int32 K = 0; K < 30; ++K)
	{
		Do(TEXT("zombie"), 0.1f, nullptr, [=]()
		{
			if (Foe->IsValid() && Body(Foe->Get())->GetUpperWeight() > 0.9f && Body(S->Player())->IsFlinching() && S->HealthMark == 0.f)
			{
				S->HealthMark = 1.f;
				Shot(TEXT("m_strike.png"));
			}
		});
	}
	Do(TEXT("zombie"), 0.2f, nullptr, [=]()
	{
		S->Check(TEXT("a zombie strikes and the player flinches"), S->HealthMark > 0.f, FString());
		if (const ATTZombie* Z = Foe->Get())
		{
			// Where it stands when it strikes in a battle royale: the player on the ground, on a car and on the next floor.
			const FVector Was = S->Player()->GetActorLocation(), Near = Z->GetActorLocation() + FVector(110.0, 0.0, 0.0);
			float Far[3];
			for (int32 K = 0; K < 3; ++K)
			{
				S->Player()->SetActorLocation(Near + FVector(0.0, 0.0, K == 0 ? 0.0 : K == 1 ? 150.0 : 340.0), false, nullptr, ETeleportType::TeleportPhysics);
				Far[K] = Z->ReachTo(S->Player());
			}
			S->Player()->SetActorLocation(Was, false, nullptr, ETeleportType::TeleportPhysics);
			const float Range = static_cast<float>(TTWeapons::Spec(TTWeapons::Weapon::Knife).Range);
			S->Check(TEXT("it reaches up to a car, but not to the next floor"), Far[0] <= Range && Far[1] <= Range && Far[2] > Range, FString::Printf(TEXT("%.0f, %.0f and %.0f of %.0f cm"), Far[0], Far[1], Far[2], Range));
		}
		S->Player()->SetCanBeDamaged(false);
		if (Foe->IsValid()) Foe->Get()->Destroy();
		Who->bZombies = false;
		S->GM->Story->ApplyMode();
	});

	// The twelve characters of the largest battle royale, six at a time in front of the camera.
	TSharedPtr<TArray<TWeakObjectPtr<ATTPersonRival>>> Cast6 = MakeShared<TArray<TWeakObjectPtr<ATTPersonRival>>>();
	for (int32 Row = 0; Row < 2; ++Row)
	{
		Do(TEXT("characters"), 1.2f, [=]()
		{
			S->Teleport(FVector(Strip, -22000.0, 120.0), 90.f);
		}, [=]()
		{
			const FTransform Me = S->Player()->GetActorTransform();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			for (int32 K = 0; K < 6; ++K)
			{
				ATTPersonRival* One = S->World->SpawnActor<ATTPersonRival>(ATTPersonRival::StaticClass(), Me.TransformPosition(FVector(560.0, (K - 2.5) * 78.0, 0.0)), Me.Rotator() + FRotator(0.f, 180.f, 0.f), Params);
				One->SetActorTickEnabled(false);
				One->Become(Row * 6 + K);
				Cast6->Add(One);
			}
			Look(FVector(60.f, 0.f, 40.f), FVector(560.f, 0.f, 5.f));
		});
		Do(TEXT("characters"), 1.5f, nullptr, [=]() { Shot(Row ? TEXT("m_cast2.png") : TEXT("m_cast1.png")); });
		Do(TEXT("characters"), 0.4f, nullptr, [=]()
		{
			int32 Dressed = 0;
			TSet<FString> Voices;
			for (const TWeakObjectPtr<ATTPersonRival>& One : *Cast6)
			{
				if (!One.IsValid()) continue;
				Dressed += !One->IsMachine() && One->GetWho() / 6 == Row && One->GetMesh()->GetSkeletalMeshAsset() ? 1 : 0;
				Voices.Add(One->GetVoice());
				One->Destroy();
			}
			S->Check(TEXT("six characters stand there, each with a voice of its own"), Dressed == 6 && Voices.Num() == 6, FString::Printf(TEXT("%d dressed, %d voices"), Dressed, Voices.Num()));
			Cast6->Reset();
			Back();
		});
	}

	// On a kerb: one foot 15 cm lower than the other.
	Do(TEXT("kerb"), 1.6f, [=]()
	{
		S->Key(EKeys::RightMouseButton, IE_Released);
		S->Teleport(FVector(-TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 2.0, -TTLogic::HalfExtent + 3000.0, 120.0), 90.f);
		Look(FVector(260.f, 60.f, -25.f), FVector(0.f, 0.f, -45.f));
	}, [=]()
	{
		const FVector2f Feet = S->Player()->GetFeet();
		const USkeletalMeshComponent* Mesh = S->Player()->GetMesh();
		const double Apart = FMath::Abs(Mesh->GetSocketLocation(TEXT("foot_l")).Z - Mesh->GetSocketLocation(TEXT("foot_r")).Z);
		S->Check(TEXT("on a kerb each foot stands on its own ground"), FMath::Abs(Feet.X - Feet.Y) > 10.f && Apart > 9.0, FString::Printf(TEXT("ground %.1f and %.1f cm, feet %.1f cm apart"), Feet.X, Feet.Y, Apart));
		Shot(TEXT("m_kerb.png"));
	});
	Do(TEXT("jump"), 0.2f, [=]() { S->Teleport(FVector(Strip, -22000.0, 120.0), 180.f); }, [=]() { Look(FVector(40.f, 330.f, 10.f), FVector(0.f, 0.f, 0.f)); S->Key(EKeys::SpaceBar, IE_Pressed); S->Key(EKeys::SpaceBar, IE_Released); });
	Do(TEXT("jump"), 0.3f, nullptr, [=]() { Shot(TEXT("m_jump.png")); S->Mark.Z = S->Player()->GetMesh()->GetSocketLocation(TEXT("pelvis")).Z; });
	Do(TEXT("jump"), 0.93f, nullptr, [=]() { Shot(TEXT("m_land.png")); });
	Do(TEXT("jump"), 1.f, nullptr, [=]() { S->Check(TEXT("back on both feet after a jump"), !S->Player()->GetCharacterMovement()->IsFalling(), FString()); Back(); S->Teleport(FVector(Strip, -22000.0, 120.0), 0.f); });
	// Weapons in every colour, held up beside the camera.
	for (int32 K = 0; K < 13; ++K)
	{
		static const FKey Keys[TTWeapons::PlayerWeaponCount] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven};
		static const int32 Colors[13] = {0, 0, 0, 0, 5, 5, 6, 6, 0, 0, 5, 0, 5};
		static const int32 Guns[13] = {0, 1, 2, 3, 0, 1, 1, 3, 4, 5, 5, 6, 6};
		Do(TEXT("weapons"), 0.5f, [=]()
		{
			for (int32 G = 0; G < TTWeapons::PlayerWeaponCount; ++G) S->Player()->GiveAmmo(static_cast<TTWeapons::Weapon>(G), 10);
			Who->Look[TTWardrobe::Gun] = static_cast<uint8>(Colors[K]);
			S->GM->Story->ApplyHero();
			S->Key(Keys[Guns[K]], IE_Pressed);
			S->Key(Keys[Guns[K]], IE_Released);
			S->Key(EKeys::RightMouseButton, IE_Pressed);
			Look(FVector(75.f, 150.f, 62.f), FVector(48.f, 0.f, 40.f));
		}, [=]()
		{
			const FVector Tip = S->Player()->GetMuzzleLocation() - S->Player()->GetActorLocation();
			if (Guns[K] == 4) S->Check(TEXT("a grenade is held up beside the head"), Tip.Size2D() < 75.0 && Tip.Z > 40.0 && Tip.Z < 110.0, Tip.ToString());
			else S->Check(TEXT("the barrel ends in front of the player"), Tip.Size2D() > 35.0 && Tip.Size2D() < (Guns[K] == 6 ? 175.0 : 130.0), Tip.ToString());
			if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("g%d.png"), K), false, false);
		});
	}
	Do(TEXT("weapons"), 0.3f, nullptr, [=]() { Who->CheckLook(); S->GM->Story->ApplyHero(); S->Key(EKeys::RightMouseButton, IE_Released); Back(); });
	// Clothing items: every one of them is found, worn, seen from both sides and put down again.
	for (int32 K = 0; K < 6; ++K)
	{
		static const int32 Sets[6][6] = {{0, 4, 7, 10, 16, 19}, {1, 5, 8, 14, 17, 20}, {2, 9, 6, 13, 18, 21}, {3, 4, 12, 15, 16, 19}, {0, 6, 11, 17, 20, 7}, {1, 13, 10, 8, 18, 21}};
		Do(TEXT("clothes"), 0.7f, [=]()
		{
			Who->Look[TTWardrobe::Cap] = Who->Look[TTWardrobe::Glasses] = Who->Look[TTWardrobe::Neck] = Who->Look[TTWardrobe::Back] = Who->Look[TTWardrobe::Vest] = 0;
			for (const int32 Item : Sets[K]) S->GM->Story->PutOn(Item);
			K % 2 ? Look(FVector(-190.f, 110.f, 45.f), FVector(0.f, 0.f, 5.f)) : Look(FVector(200.f, 60.f, 30.f), FVector(0.f, 0.f, 0.f));
		}, [=]()
		{
			int32 Shapes = 0;
			for (const int32 Item : Sets[K]) Shapes += TTWardrobe::PlaceOf(Item).Slot < TTWardrobe::Gloves ? 1 : 0;
			S->Check(TEXT("what was found is worn"), S->Player()->GetWornCount() == Shapes && S->Player()->GetGloveColor().A > 0.f, FString::Printf(TEXT("%d of %d"), S->Player()->GetWornCount(), Shapes));
			if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("k%d.png"), K), false, false);
		});
	}
	Do(TEXT("clothes"), 0.7f, [=]()
	{
		Back();
		S->Key(EKeys::G, IE_Pressed);
		S->Key(EKeys::G, IE_Released);
	}, [=]()
	{
		int32 Lying = 0, Streets = 0;
		for (TActorIterator<ATTPickup> It(S->World); It; ++It)
		{
			if (It->GetKind() != ETTPickupKind::Clothes) continue;
			++Streets;
			Lying += It->GetItem() == 21 && FVector::Dist2D(It->GetActorLocation(), S->Player()->GetActorLocation()) < 200.0 ? 1 : 0;
		}
		S->Check(TEXT("G puts the last item on the ground, and it stays there"), Lying == 1 && Who->GetLook(TTWardrobe::Shoes) == 0 && !(Who->FoundItems >> 21 & 1), FString::FromInt(Lying));
		S->Check(TEXT("clothes lie in the streets and in the maze"), Streets >= TTWardrobe::InCity, FString::FromInt(Streets));
		if (Folder.IsEmpty()) return;
		for (int32 K = 0; K < 18; ++K)
		{
			static const int32 Row[18] = {0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16, 19, 20};
			const FVector Ahead = S->Player()->GetActorForwardVector(), Side = S->Player()->GetActorRightVector();
			ATTPickup::SpawnClothes(S->World, S->Player()->GetActorLocation() + Ahead * (260.f + 110.f * (K / 6)) + Side * (110.f * (K % 6) - 275.f) - FVector(0.f, 0.f, 45.f), Row[K], 1.6f);
		}
	});
	Do(TEXT("clothes"), 0.6f, nullptr, [=]() { if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / TEXT("k6.png"), false, false); });
	Do(TEXT("clothes"), 1.6f, nullptr, nullptr);
	const TSharedRef<FVector> Was = MakeShared<FVector>();
	Do(TEXT("clothes"), 0.5f, [=]() { *Was = S->Player()->GetActorLocation(); S->Player()->SetActorLocation(*Was - S->Player()->GetActorForwardVector() * 500.f); }, [=]() { S->Player()->SetActorLocation(*Was + S->Player()->GetActorForwardVector() * 100.f); });
	Do(TEXT("clothes"), 0.5f, nullptr, [=]()
	{
		S->Check(TEXT("whoever comes back can put it on again"), Who->GetLook(TTWardrobe::Shoes) == 3, FString::FromInt(Who->GetLook(TTWardrobe::Shoes)));
		S->Player()->SetActorLocation(*Was);
		for (int32 N = 0; N < 12; ++N) { S->Key(EKeys::G, IE_Pressed); S->Key(EKeys::G, IE_Released); }
		S->Check(TEXT("everything can be put down"), S->Player()->GetWornCount() == 0 && TTWardrobe::SlotToEmpty(Who->Look, -1) < 0, FString::FromInt(S->Player()->GetWornCount()));
		for (TActorIterator<ATTPickup> It(S->World); It; ++It) if (It->GetKind() == ETTPickupKind::Clothes && FVector::Dist2D(It->GetActorLocation(), *Was) < 400.0) It->Destroy();
		Who->FoundItems = 0;
	});
	Do(TEXT("torch"), 0.9f, [=]() { S->Key(EKeys::Q, IE_Pressed); }, [=]() { Shot(TEXT("m_torch.png")); });
	Do(TEXT("torch"), 0.3f, nullptr, [=]() { S->Key(EKeys::Q, IE_Released); });
	Do(TEXT("cars"), 1.5f, [=]()
	{
		for (TActorIterator<ATTVehicle> It(S->World); It; ++It) if (!It->HasAIDriver() && !It->IsPolice() && It->GetModel() <= TTCar::Taxi) { S->Car = *It; break; }
		if (S->Car.IsValid()) S->Car->SetActorLocationAndRotation(FVector(Strip + 500.0, -21800.0, 90.0), FRotator(0.f, 60.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		S->Teleport(FVector(Strip, -22300.0, 120.0), 40.f);
	}, [=]() { Shot(TEXT("m_car.png")); });
	Do(TEXT("picture"), 0.5f, nullptr, nullptr);
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// They strike like people: first they turn round, then the arm goes up, and whoever steps back in time is not hit.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTHandsTest, "TimeTorch.Hands.All",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTHandsTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	UTTProfile* Who = S->GM->Story->GetProfile();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	const double Strip = -(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 300.0);
	const FVector Place(Strip, -22000.0, 120.0);
	struct FFight { TWeakObjectPtr<ATTZombie> Foe; double Began = 0.0, Arm = -1.0, Hit = -1.0, Gone = -1.0; float Health = 0.f; };
	TSharedPtr<FFight> F = MakeShared<FFight>();
	Do(TEXT("zombies"), 4.f, [=]() { Who->bZombies = true; S->GM->Story->ApplyMode(); S->Teleport(Place, 180.f); }, nullptr);
	for (int32 Turn = 0; Turn < 2; ++Turn)
	{
		const bool bDodges = Turn == 1;
		Do(TEXT("one zombie"), 0.02f, [=]()
		{
			*F = FFight();
			S->Teleport(Place, 180.f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			// It looks away from the player.
			ATTZombie* Z = S->World->SpawnActor<ATTZombie>(ATTZombie::StaticClass(), Place + FVector(-130.0, 0.0, -10.0), FRotator(0.f, 180.f, 0.f), Params);
			Z->SetupInStreet(TTWeapons::RobberType::Thug, TTZombie::SkillFor(1, 5), 900);
			Z->Alert(S->Player()->GetActorLocation(), false);
			F->Foe = Z;
			F->Began = S->World->GetTimeSeconds();
			S->Player()->SetCanBeDamaged(true);
			F->Health = S->Player()->GetHealth();
		}, nullptr);
		for (int32 K = 0; K < 160; ++K)
		{
			Do(TEXT("one zombie"), 0.02f, nullptr, [=]()
			{
				const double Now = S->World->GetTimeSeconds();
				if (!F->Foe.IsValid() || (F->Hit >= 0.0 && !bDodges)) return;
				if (F->Arm < 0.0 && F->Foe->IsStriking())
				{
					F->Arm = Now;
					F->Health = S->Player()->GetHealth();
					if (bDodges)
					{
						S->Player()->SetActorLocation(Place + FVector(450.0, 0.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
						F->Gone = Now;
					}
				}
				if (F->Arm >= 0.0 && F->Hit < 0.0 && (!bDodges || Now < F->Gone + 0.7) && S->Player()->GetHealth() < F->Health - 1.f) F->Hit = Now;
			});
		}
		Do(TEXT("one zombie"), 0.05f, nullptr, [=]()
		{
			S->Player()->SetCanBeDamaged(false);
			if (!F->Foe.IsValid()) { S->Check(TEXT("there is a zombie"), false, FString()); return; }
			const TTMind::Hand& H = F->Foe->GetHand();
			const double Round = (180.0 - TTMind::FacingBlade) / H.Turn;
			if (!bDodges)
			{
				S->Check(TEXT("it has to turn round before it strikes"), F->Arm - F->Began > 0.85 * Round, FString::Printf(TEXT("%.2f s, %.2f s to turn"), F->Arm - F->Began, Round));
				S->Check(TEXT("the blow lands a moment after the arm went up"), F->Hit - F->Arm > 0.6 * H.Raise && F->Hit - F->Arm < H.Raise + 0.5, FString::Printf(TEXT("%.2f s, %.2f s to raise it"), F->Hit - F->Arm, H.Raise));
			}
			else S->Check(TEXT("whoever steps back in time is not hit"), F->Arm >= 0.0 && F->Hit < 0.0, FString::Printf(TEXT("arm %.2f, hit %.2f"), F->Arm, F->Hit));
			F->Foe->Destroy();
		});
	}
	Do(TEXT("the others"), 6.f, [=]() { Who->bZombies = false; S->GM->Story->ApplyMode(); }, [=]()
	{
		// Who only hears of the player goes more or less there, and stays in the maze.
		ATTRobber* R = nullptr;
		for (TActorIterator<ATTRobber> It(S->World); It && !R; ++It) if (!It->IsDead() && !It->IsA<ATTZombie>()) R = *It;
		if (!R) { S->Check(TEXT("there is a machine"), false, FString()); return; }
		const FVector Where = S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box);
		double Far = 0.0;
		bool bIn = true;
		for (int32 K = 0; K < 200; ++K)
		{
			const FVector At = R->About(Where);
			Far = FMath::Max(Far, FVector::Dist2D(At, Where));
			bIn &= S->GM->Mission->IsInMaze(At);
		}
		S->Check(TEXT("a call says only roughly where the player is"), bIn && Far > 0.7 * R->GetHand().Guess && Far <= R->GetHand().Guess + 1.0, FString::Printf(TEXT("%.0f of %.0f cm"), Far, R->GetHand().Guess));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The character window in the middle of the game: putting on, taking off, putting down, and the camera. -Shots=FOLDER keeps pictures.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTCharacterTest, "TimeTorch.Character.Window",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTCharacterTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	P->bRealTime = true; // the window pauses the world
	FPlay* S = P.Get();
	APlayerController* PC = P->World->GetFirstPlayerController();
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	UTTProfile* Who = S->GM->Story->GetProfile();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [Folder](const TCHAR* Name) { if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); };
	auto Body = [](const ATTHumanBase* Human) { return Cast<UTTHumanAnim>(Human->GetMesh()->GetAnimInstance()); };
	Do(TEXT("the first frames are slow"), 5.f, nullptr, nullptr);
	// The character window, opened while running.
	auto Tap = [S](const FKey& Key) { S->Key(Key, IE_Pressed); S->Key(Key, IE_Released); };
	ATTPlayerController* Hero = Cast<ATTPlayerController>(PC);
	auto Faces = [S, PC]()
	{
		FVector Eye; FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		return FVector::DotProduct(S->Player()->GetActorForwardVector(), (Eye - S->Player()->GetActorLocation()).GetSafeNormal2D());
	};
	auto Seen = [S, PC]()
	{
		FVector Eye; FRotator View; FHitResult Hit;
		PC->GetPlayerViewPoint(Eye, View);
		return !S->World->LineTraceSingleByObjectType(Hit, Eye, S->Player()->GetActorLocation() + FVector(0.f, 0.f, 40.f), TT::StaticObjects()) && FVector::Dist(Eye, S->Player()->GetActorLocation()) > 100.0;
	};
	Do(TEXT("character window"), 0.6f, [=]()
	{
		Who->FoundItems = 1 << 0 | 1 << 10 | 1 << 19;
		S->Key(EKeys::W, IE_Pressed);
	}, [=]()
	{
		S->Mark = FVector(S->Player()->GetActorRotation().Yaw, 0.0, 0.0);
		Tap(EKeys::C);
		S->Key(EKeys::W, IE_Released);
	});
	Do(TEXT("character window"), 0.8f, nullptr, [=]()
	{
		S->Check(TEXT("C opens the character window and the game waits"), S->World->IsPaused() && Hero->Menu.GetScreen() == ETTScreen::Things, FString());
		S->Check(TEXT("the player stands still and looks into the camera"), Faces() > 0.9 && Seen() && Body(S->Player())->Pose.Speed == 0.f, FString::Printf(TEXT("%.2f"), Faces()));
		Tap(EKeys::Enter);
		S->Check(TEXT("a tile puts on what was found"), Who->GetLook(TTWardrobe::Cap) == 6 && S->Player()->GetWornCount() == 1, FString::FromInt(Who->GetLook(TTWardrobe::Cap)));
		Shot(TEXT("n_front.png"));
	});
	Do(TEXT("character window"), 0.4f, nullptr, [=]()
	{
		for (int32 K = 0; K < 3; ++K) Tap(EKeys::Down);
		Tap(EKeys::Enter);
		S->Check(TEXT("the player turns round for a bag"), Who->GetLook(TTWardrobe::Back) == 1 && Faces() < -0.5, FString::Printf(TEXT("%.2f"), Faces()));
		Shot(TEXT("n_back.png"));
	});
	Do(TEXT("character window"), 0.4f, nullptr, [=]()
	{
		Tap(EKeys::Right);
		Tap(EKeys::Enter);
		S->Check(TEXT("what was not found can be tried on"), Who->GetLook(TTWardrobe::Back) == 2 && !Hero->Menu.Items[Hero->Menu.Selected].bOwned, FString::FromInt(Who->GetLook(TTWardrobe::Back)));
		for (int32 K = 0; K < 3; ++K) Tap(EKeys::Down);
		Tap(EKeys::Left);
		Tap(EKeys::Enter);
		const bool bOn = Who->GetLook(TTWardrobe::Shoes) == 1;
		Tap(EKeys::Enter);
		const bool bOff = Who->GetLook(TTWardrobe::Shoes) == 0 && (Who->FoundItems >> 19 & 1);
		S->Check(TEXT("choosing it again takes it off, and it stays with the player"), bOn && bOff, FString::Printf(TEXT("%d %d"), bOn, bOff));
		Tap(EKeys::Enter);
		Tap(EKeys::G);
		int32 Lying = 0;
		for (TActorIterator<ATTPickup> It(S->World); It; ++It) Lying += It->GetKind() == ETTPickupKind::Clothes && It->GetItem() == 19 && FVector::Dist2D(It->GetActorLocation(), S->Player()->GetActorLocation()) < 200.0 ? 1 : 0;
		S->Check(TEXT("G in the window puts it on the ground"), Lying == 1 && Who->GetLook(TTWardrobe::Shoes) == 0 && !(Who->FoundItems >> 19 & 1) && Hero->Menu.IsOpen(), FString::FromInt(Lying));
		Tap(EKeys::C);
		S->Check(TEXT("C closes it, and everything is as before"), !S->World->IsPaused() && !Hero->Menu.IsOpen() && PC->GetViewTarget() == S->Player()
			&& FMath::Abs(FRotator::NormalizeAxis(S->Player()->GetActorRotation().Yaw - S->Mark.X)) < 2.0, FString::Printf(TEXT("%.1f %.1f"), S->Player()->GetActorRotation().Yaw, S->Mark.X));
		S->Check(TEXT("own things stay on, what was tried on does not"), Who->GetLook(TTWardrobe::Cap) == 6 && Who->GetLook(TTWardrobe::Back) == 1 && S->Player()->GetWornCount() == 2, FString::FromInt(S->Player()->GetWornCount()));
	});
	// In the narrow ways of a maze the camera finds a place as well.
	for (int32 K = 0; K < 4; ++K)
	{
		Do(TEXT("character window"), 0.5f, [=]()
		{
			const TTMaze::Maze& M = S->GM->Mission->GetMaze();
			const TTMaze::Cell Cells[4] = {M.Entrance, {1, 1}, {M.W - 2, 1}, {M.W / 2 | 1, M.H / 2 | 1}};
			S->Teleport(S->GM->Mission->CellWorld(Cells[K]) + FVector(0.f, 0.f, 20.f), 90.f * K);
		}, [=]() { Tap(EKeys::C); });
		Do(TEXT("character window"), 0.4f, nullptr, [=]()
		{
			S->Check(TEXT("the player is seen between the walls"), Hero->Menu.GetScreen() == ETTScreen::Things && Seen() && Faces() > 0.9, FString::Printf(TEXT("%.2f"), Faces()));
			Shot(*FString::Printf(TEXT("n_maze%d.png"), K));
		});
		Do(TEXT("character window"), 0.3f, nullptr, [=]() { Tap(EKeys::Escape); });
	}
	Do(TEXT("picture"), 0.5f, nullptr, nullptr);
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The bag: what lies around goes in or is used at once, the keys, the window, putting down, and the other modes. With -Shots=<folder>: also pictures.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTBagTest, "TimeTorch.Character.Bag",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTBagTest::RunTest(const FString& Parameters)
{
	using Good = TTBag::Good;
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	P->bRealTime = true; // the window pauses the world
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	ATTStoryDirector* Story = S->GM->Story;
	UTTProfile* Who = Story->GetProfile();
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	struct FNotes { TWeakObjectPtr<ATTPickup> Thing; float Health = 0.f; FVector At = FVector::ZeroVector; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }, 0.5f, nullptr});
	};
	auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	auto Choose = [PC](Good G) { PC->Menu.Selected = PC->Menu.Items.IndexOfByPredicate([G](const FTTMenuItem& I) { return I.Slot >= FTTMenu::BagRow && I.Slot < FTTMenu::BagRow + 2 && I.Choice == static_cast<int32>(G); }); return PC->Menu.Selected != INDEX_NONE; };
	auto Lay = [=](Good G) { N->Thing = ATTPickup::SpawnGood(S->World, S->Player()->GetActorLocation(), G, 0.f); };
	auto Hurt = [S](float Amount)
	{
		FDamageEvent Event;
		S->Player()->SetCanBeDamaged(true);
		S->Player()->TakeDamage(Amount, Event, nullptr, nullptr);
		S->Player()->SetCanBeDamaged(false);
	};
	auto Say = [=]() { return FString::Printf(TEXT("bag %x, health %.0f of %.0f, %s"), S->GM->Bag.GetAll(), S->Player()->GetHealth(), S->Player()->GetMaxHealth(), *S->GM->GetMessage()); };

	Do(TEXT("the first frames are slow"), 5.f, [=]() { N->At = S->Player()->GetActorLocation(); Who->Bag = 0; Who->FoundItems |= 1 << TTBag::Backpack; }, nullptr);
	Do(TEXT("a kit"), 0.5f, [=]() { Lay(Good::Kit); }, [=]()
	{
		S->Check(TEXT("with full health a kit goes into the bag"), !N->Thing.IsValid() && S->GM->Bag.Count(Good::Kit) == 1 && Who->Bag == S->GM->Bag.GetAll() && S->GM->GetMessageGood() == static_cast<int32>(Good::Kit), Say());
	});
	Shot(TEXT("b_found"));
	Do(TEXT("hurt"), 0.5f, [=]() { Hurt(40.f); N->Health = S->Player()->GetHealth(); Lay(Good::Kit); }, [=]()
	{
		S->Check(TEXT("whoever is hurt uses it at once"), !N->Thing.IsValid() && S->GM->Bag.Count(Good::Kit) == 1 && S->Player()->GetHealth() > N->Health + 30.f, Say());
	});
	Do(TEXT("full"), 0.2f, [=]() { S->Player()->Heal(500.f); Who->Bag = 0x000003; Lay(Good::Kit); }, nullptr);
	Do(TEXT("full"), 0.5f, nullptr, [=]()
	{
		S->Check(TEXT("there is room for three"), N->Thing.IsValid() && S->GM->Bag.Count(Good::Kit) == 3 && S->GM->Bag.GetRoom() == 3 && S->GM->GetMessage().Contains(TEXT("ALREADY")), Say());
		Who->Look[TTWardrobe::Back] = static_cast<uint8>(TTWardrobe::PlaceOf(TTBag::Backpack).Choice);
		Story->ApplyHero();
	});
	Do(TEXT("backpack"), 0.6f, nullptr, [=]() { S->Check(TEXT("and with the backpack for five"), !N->Thing.IsValid() && S->GM->Bag.Count(Good::Kit) == 4 && S->GM->Bag.GetRoom() == 5, Say()); });
	Do(TEXT("H"), 0.3f, [=]() { S->GM->Effects->Forget(); Tap(EKeys::H); }, [=]() { S->Check(TEXT("H does nothing at full health"), S->GM->Bag.Count(Good::Kit) == 4 && S->GM->Effects->WasPlayed(TEXT("S_No")), Say()); });
	Do(TEXT("H"), 0.3f, [=]() { Hurt(70.f); N->Health = S->Player()->GetHealth(); Tap(EKeys::H); }, [=]() { S->Check(TEXT("H uses a kit"), S->GM->Bag.Count(Good::Kit) == 3 && S->Player()->GetHealth() >= N->Health + 49.f, Say()); });
	Do(TEXT("H"), 0.3f, [=]() { S->Player()->Heal(500.f); Who->Bag = 0x111113; Hurt(35.f); N->Health = S->Player()->GetHealth(); Tap(EKeys::Gamepad_DPad_Up); }, [=]()
	{
		S->Check(TEXT("on the pad as well, and the sandwich when it is enough"), S->GM->Bag.Count(Good::Kit) == 3 && S->GM->Bag.Count(Good::Meal) == 0 && S->Player()->GetHealth() > N->Health + 30.f, Say());
	});

	// ---- the window
	Do(TEXT("the window"), 0.6f, [=]() { Who->Bag = 0x012312; Hurt(60.f); Tap(EKeys::I); }, [=]()
	{
		S->Check(TEXT("I opens the items, the game waits"), PC->Menu.GetScreen() == ETTScreen::Bag && S->World->IsPaused() && PC->Menu.Items.Num() == TTBag::Goods + TTWeapons::PlayerWeaponCount + 2, FString::FromInt(PC->Menu.Items.Num()));
	});
	Shot(TEXT("b_window"));
	Do(TEXT("use"), 0.4f, [=]() { N->Health = S->Player()->GetHealth(); Choose(Good::Kit); Tap(EKeys::Enter); }, [=]()
	{
		S->Check(TEXT("Enter uses what is chosen"), S->GM->Bag.Count(Good::Kit) == 1 && S->Player()->GetHealth() >= N->Health + 49.f && PC->Menu.IsOpen() && PC->Menu.Note.Contains(TEXT("used")), Say() + TEXT(", ") + PC->Menu.Note);
	});
	Shot(TEXT("b_used"));
	Do(TEXT("large text"), 0.3f, [=]() { Who->TextScale = 1.5f; }, nullptr);
	Shot(TEXT("b_large"));
	Do(TEXT("large text"), 0.1f, [=]() { Who->TextScale = 1.f; }, nullptr);
	Do(TEXT("coffee"), 0.3f, [=]() { Choose(Good::Coffee); Tap(EKeys::Enter); }, [=]() { S->Check(TEXT("coffee makes faster"), S->GM->Bag.Count(Good::Coffee) == 1 && S->GM->Folk->GetQuick() > 60.f, Say()); });
	Do(TEXT("oil"), 0.3f, [=]() { Who->Bag = TTBag::With(Who->Bag, Good::Oil); Story->RefillTorch(); Choose(Good::Oil); Tap(EKeys::Enter); }, [=]() { S->Check(TEXT("nothing is wasted: the torch is full"), S->GM->Bag.Count(Good::Oil) == 1 && PC->Menu.Note.Contains(TEXT("full")), Say() + TEXT(", ") + PC->Menu.Note); });
	Do(TEXT("weapon"), 0.3f, [=]()
	{
		PC->Menu.Selected = PC->Menu.Items.IndexOfByPredicate([](const FTTMenuItem& I) { return I.Slot == FTTMenu::BagRow + 2 && I.Choice == static_cast<int32>(TTWeapons::Weapon::SMG); });
		Tap(EKeys::Enter);
	}, [=]() { S->Check(TEXT("a weapon is taken into the hand"), S->Player()->GetCurrentWeapon() == TTWeapons::Weapon::SMG && PC->Menu.Items[PC->Menu.Selected].bWorn, PC->Menu.Note); });
	Shot(TEXT("b_weapon"));
	Do(TEXT("put down"), 0.4f, [=]() { Choose(Good::Vitamins); Tap(EKeys::G); }, [=]()
	{
		N->Thing = nullptr;
		for (TActorIterator<ATTPickup> It(S->World); It; ++It) if (It->GetKind() == ETTPickupKind::Good && It->GetItem() == static_cast<int32>(Good::Vitamins) && FVector::Dist2D(It->GetActorLocation(), S->Player()->GetActorLocation()) < 200.0) N->Thing = *It;
		S->Check(TEXT("G puts it on the ground"), N->Thing.IsValid() && S->GM->Effects->WasPlayed(TEXT("S_Drop")) && S->GM->Bag.Count(Good::Vitamins) == 0 && PC->Menu.IsOpen(), Say());
	});
	Do(TEXT("halves"), 0.4f, [=]() { Tap(EKeys::C); }, [=]() { S->Check(TEXT("C turns to the clothes"), PC->Menu.GetScreen() == ETTScreen::Things && PC->Menu.IsOpen(), FString()); });
	Shot(TEXT("b_clothes"));
	Do(TEXT("halves"), 0.3f, [=]() { Tap(EKeys::Gamepad_RightShoulder); }, [=]() { S->Check(TEXT("RB back to the items"), PC->Menu.GetScreen() == ETTScreen::Bag, FString()); });
	Do(TEXT("close"), 1.f, [=]() { Tap(EKeys::I); }, [=]()
	{
		S->Check(TEXT("I closes it, and what was put down stays there"), !PC->Menu.IsOpen() && !S->World->IsPaused() && N->Thing.IsValid() && S->GM->Bag.Count(Good::Vitamins) == 0, Say());
	});
	Shot(TEXT("b_ground"));
	Do(TEXT("again"), 0.8f, [=]() { S->Teleport(N->At + FVector(700.0, 0.0, 0.0)); }, nullptr);
	Do(TEXT("again"), 0.8f, [=]() { if (N->Thing.IsValid()) S->Teleport(N->Thing->GetActorLocation() + FVector(0.0, 0.0, 45.0)); }, [=]() { S->Check(TEXT("walking over it takes it again"), !N->Thing.IsValid() && S->GM->Bag.Count(Good::Vitamins) == 1, Say()); });
	Do(TEXT("all goods"), 0.6f, [=]()
	{
		for (int32 K = 0; K < TTBag::Goods; ++K) ATTPickup::SpawnGood(S->World, S->Player()->GetActorLocation() + S->Player()->GetActorForwardVector() * 260.0 + S->Player()->GetActorRightVector() * (K - 2.5) * 70.0 - FVector(0.0, 0.0, 45.0), static_cast<Good>(K), 0.f);
	}, nullptr);
	Shot(TEXT("b_goods"));

	// ---- the other modes
	Do(TEXT("explorer"), 0.8f, [=]() { Who->bExplorer = true; Story->ApplyModeIfChanged(); Tap(EKeys::I); }, [=]()
	{
		S->Check(TEXT("explorers carry nothing for a fight"), PC->Menu.GetScreen() == ETTScreen::Bag && PC->Menu.Items.Num() == TTBag::Goods - TTBag::Healing + 2, FString::FromInt(PC->Menu.Items.Num()));
		Tap(EKeys::Escape);
		Who->bExplorer = false;
	});
	Do(TEXT("a match"), 2.f, [=]() { Who->Bag = 0x000012; Who->bRoyale = true; Story->ApplyModeIfChanged(); }, [=]()
	{
		S->Check(TEXT("a match begins with an empty bag, that of the city waits"), Story->IsRoyale() && S->GM->Bag.GetAll() == 0 && Who->Bag == 0x000012 && S->GM->Bag.GetRoom() == 3, FString::Printf(TEXT("%x and %x"), S->GM->Bag.GetAll(), Who->Bag));
	});
	Do(TEXT("a match"), 0.4f, [=]() { S->Player()->Heal(500.f); Lay(Good::Kit); }, [=]() { S->Check(TEXT("kits go into it"), S->GM->Bag.Count(Good::Kit) == 1 && Who->Bag == 0x000012, Say()); });
	Shot(TEXT("b_match"));
	Do(TEXT("a match"), 0.4f, [=]() { Tap(EKeys::I); }, [=]() { S->Check(TEXT("only kits and weapons"), PC->Menu.Items.Num() == 1 + TTWeapons::PlayerWeaponCount + 2, FString::FromInt(PC->Menu.Items.Num())); });
	Shot(TEXT("b_royale"));
	Do(TEXT("home"), 1.f, [=]() { Tap(EKeys::Escape); Who->bRoyale = false; Story->ApplyModeIfChanged(); }, [=]()
	{
		S->Check(TEXT("at home the bag is as before"), S->GM->Bag.GetAll() == 0x000012, Say());
		// The tests after this one begin without things.
		Who->Bag = Who->FoundItems = 0;
		Who->Look[TTWardrobe::Back] = 0;
		Story->ApplyHero();
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Photos: every view and pose, the arms where TTPhotoLogic.h wants them, and the file.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTPhotoTest, "TimeTorch.Character.Photo",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTPhotoTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	P->bRealTime = true; // the page pauses the world
	FPlay* S = P.Get();
	ATTPlayerController* PC = Cast<ATTPlayerController>(P->World->GetFirstPlayerController());
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [Folder](const FString& Name) { if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); };
	auto Tap = [S](const FKey& Key) { S->Key(Key, IE_Pressed); S->Key(Key, IE_Released); };
	auto Pose = [S]() -> const FTTHumanPose& { return Cast<UTTHumanAnim>(S->Player()->GetMesh()->GetAnimInstance())->Pose; };
	auto Far = [S, PC]()
	{
		FVector Eye; FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		return static_cast<float>(FVector::Dist2D(Eye, S->Player()->GetActorLocation()));
	};
	// How far each hand is from where the pose wants it, in cm.
	auto Off = [S, PC]()
	{
		float Most = 0.f;
		const USkeletalMeshComponent* Mesh = S->Player()->GetMesh();
		const FTransform Actor = S->Player()->GetActorTransform();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const TTPhoto::Arm& A = TTPhoto::ArmFor(PC->Menu.Photo.Pose, PC->Menu.Photo.View, Side == 0);
			if (TTPhoto::IsUsed(A))
			{
				const FVector Hand = Actor.InverseTransformVector(Mesh->GetSocketLocation(Side ? TEXT("hand_r") : TEXT("hand_l")) - Mesh->GetSocketLocation(Side ? TEXT("upperarm_r") : TEXT("upperarm_l")));
				Most = FMath::Max(Most, static_cast<float>(FVector::Dist(Hand, FVector(A.Ahead, A.Out * (Side ? 1.0 : -1.0), A.Up) * 100.0)));
			}
		}
		return Most;
	};
	Do(TEXT("the first frames are slow"), 5.f, nullptr, [=]() { S->Mark = FVector(S->Player()->GetActorRotation().Yaw, 0.0, 0.0); Tap(EKeys::V); });
	Do(TEXT("photo"), 0.7f, nullptr, [=]()
	{
		S->Check(TEXT("V opens the page and the game waits"), S->World->IsPaused() && PC->Menu.GetScreen() == ETTScreen::Photo, FString());
		S->Check(TEXT("a selfie is taken from an arm's length"), Far() > 40.f && Far() < 75.f, FString::Printf(TEXT("%.0f cm"), Far()));
		Tap(EKeys::V);
		S->Check(TEXT("V closes it, and everything is as before"), !S->World->IsPaused() && !PC->Menu.IsOpen() && PC->GetViewTarget() == S->Player() && !Pose().Arms[0]
			&& FMath::Abs(FRotator::NormalizeAxis(S->Player()->GetActorRotation().Yaw - S->Mark.X)) < 2.0, FString());
		Tap(EKeys::V);
	});
	for (int32 View = 0; View < TTPhoto::ViewCount; ++View)
	{
		for (int32 K = 0; K < TTPhoto::PoseCount; ++K)
		{
			if (!TTPhoto::IsAllowed(K, View, false, false) || (View == TTPhoto::Place && K > 1))
			{
				continue;
			}
			Do(TEXT("photo"), 0.5f, [=]() { PC->Menu.Photo.View = View; PC->Menu.Photo.Pose = K; PC->Menu.Frame(); }, [=]()
			{
				S->Check(TEXT("the hands are where the pose wants them"), Off() < 4.f && Pose().bAiming == TTPhoto::Poses[K].bWeapon, FString::Printf(TEXT("%s, %s: %.1f cm"), UTF8_TO_TCHAR(TTPhoto::ViewNames[View]), UTF8_TO_TCHAR(TTPhoto::Poses[K].Name), Off()));
				Shot(FString::Printf(TEXT("p_%d_%d.png"), View, K));
			});
			Do(TEXT("photo"), 0.15f, nullptr, nullptr);
		}
	}
	Do(TEXT("photo"), 0.4f, [=]()
	{
		// By keys: the view goes on to the selfie, which has no hand for a weapon.
		PC->Menu.Photo.View = TTPhoto::Place;
		PC->Menu.Photo.Pose = 5;
		Tap(EKeys::Down);
		Tap(EKeys::Right);
	}, [=]()
	{
		S->Check(TEXT("the keys change the view, and the pose follows"), PC->Menu.Photo.View == TTPhoto::Selfie && !TTPhoto::Poses[PC->Menu.Photo.Pose].bWeapon, FString::Printf(TEXT("%d %d"), PC->Menu.Photo.View, PC->Menu.Photo.Pose));
		PC->Menu.Photo.Pose = 0;
		PC->Menu.Frame();
	});
	for (int32 K = 0; K < 2; ++K)
	{
		Do(TEXT("photo"), 0.4f, nullptr, [=]() { Tap(EKeys::Up); Tap(EKeys::Enter); });
		Do(TEXT("photo"), 1.5f, nullptr, [=]()
		{
			const int64 Size = IFileManager::Get().FileSize(*PC->Menu.Shared);
			S->Check(TEXT("the photo is on the disk"), PC->Menu.GetScreen() == ETTScreen::Shot && Size > 100000, FString::Printf(TEXT("%s, %lld bytes"), *PC->Menu.Shared, Size));
			if (!Folder.IsEmpty())
			{
				IFileManager::Get().Copy(*(Folder / FString::Printf(TEXT("p_photo%d.png"), K)), *PC->Menu.Shared);
			}
			Shot(FString::Printf(TEXT("p_page%d.png"), K));
		});
		Do(TEXT("photo"), 0.3f, nullptr, [=]()
		{
			Tap(EKeys::Escape);
			S->Check(TEXT("another one can be taken"), PC->Menu.GetScreen() == ETTScreen::Photo, FString());
			PC->Menu.Photo.View = TTPhoto::Place;
			PC->Menu.Frame();
			Tap(EKeys::Down);
		});
	}
	Do(TEXT("photo"), 0.3f, nullptr, [=]() { Tap(EKeys::Escape); S->Check(TEXT("back in the game"), !S->World->IsPaused() && !PC->Menu.IsOpen(), FString()); });
	// Between the walls of a maze.
	for (int32 K = 0; K < 3; ++K)
	{
		Do(TEXT("photo"), 0.5f, [=]()
		{
			const TTMaze::Maze& M = S->GM->Mission->GetMaze();
			const TTMaze::Cell Cells[3] = {M.Entrance, {1, 1}, {M.W / 2 | 1, M.H / 2 | 1}};
			S->Teleport(S->GM->Mission->CellWorld(Cells[K]) + FVector(0.f, 0.f, 20.f), 90.f * K);
		}, [=]() { PC->Menu.Photo.View = K == 0 ? TTPhoto::Selfie : TTPhoto::Place; PC->Menu.Photo.Pose = K * 2; Tap(EKeys::V); });
		Do(TEXT("photo"), 0.7f, nullptr, [=]()
		{
			FVector Eye; FRotator View; FHitResult Hit;
			PC->GetPlayerViewPoint(Eye, View);
			S->Check(TEXT("no wall between the camera and the player"), PC->Menu.GetScreen() == ETTScreen::Photo && !S->World->LineTraceSingleByObjectType(Hit, Eye, S->Player()->GetActorLocation() + FVector(0.f, 0.f, 40.f), TT::StaticObjects()), FString::Printf(TEXT("%.0f cm"), Far()));
			Shot(FString::Printf(TEXT("p_maze%d.png"), K));
		});
		Do(TEXT("photo"), 0.3f, nullptr, [=]() { Tap(EKeys::Escape); });
	}
	Do(TEXT("picture"), 0.5f, nullptr, nullptr);
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Long run: does the city still flow after an hour? Scripts/soak_test.ps1 runs it faster than real time.

struct FSoak
{
	FAutomationTestBase* Test = nullptr;
	UWorld* World = nullptr;
	ATTGameMode* GM = nullptr;
	float Minutes = 60.f;
	double Start = 0.0;
	double NextSample = 0.0;
	double NextLog = 0.0;
	int32 Phase = 0;
	int32 Samples[2] = {0, 0};
	int64 JammedSum[2] = {0, 0};
	int32 JammedMax[2] = {0, 0};
	/** Jammed cars that the traffic manager took away while the player was not looking. */
	int32 Removed[2] = {0, 0};
	uint64 MemoryStart = 0;
	int32 ActorsStart = 0;
	struct FAnchor { FVector Where; double Since; };
	TMap<TWeakObjectPtr<ATTVehicle>, FAnchor> Anchors;

	bool Tick()
	{
		const double Now = World->GetTimeSeconds();
		if (Start == 0.0)
		{
			Start = Now;
			GM->GetPlayerCharacter()->SetCanBeDamaged(false);
		}
		const double T = Now - Start;
		// Second half: the player has left a car standing in a lane and waits next to it.
		if (Phase == 0 && T > Minutes * 30.0)
		{
			Phase = 1;
			for (TActorIterator<ATTVehicle> It(World); It; ++It)
			{
				if (It->HasAIDriver() || It->IsPolice()) continue;
				const TTLogic::Vec2 Lane = (TTLogic::EntryPoint(TTLogic::Node{3, 3}, TTLogic::Node{3, 4}) + TTLogic::ExitPoint(TTLogic::Node{3, 3}, TTLogic::DirBetween(TTLogic::Node{3, 3}, TTLogic::Node{3, 4}))) * 0.5;
				It->SetActorLocationAndRotation(TT::ToVector(Lane, 90.0), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
				GM->GetPlayerCharacter()->SetActorLocation(TT::ToVector(Lane, 120.0) + FVector(-600.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
				// Looking at the queue that would build up: cars in view are never taken away.
				World->GetFirstPlayerController()->SetControlRotation(FRotator(-5.f, -60.f, 0.f));
				break;
			}
		}
		if (T >= NextSample)
		{
			NextSample = T + 5.0;
			int32 Cars = 0, Jammed = 0;
			for (auto It = Anchors.CreateIterator(); It; ++It)
			{
				if (It.Key().IsValid()) continue;
				Removed[Phase] += Now - It.Value().Since > 25.0 ? 1 : 0;
				It.RemoveCurrent();
			}
			for (TActorIterator<ATTVehicle> It(World); It; ++It)
			{
				if (!It->HasAIDriver()) continue;
				++Cars;
				FAnchor& A = Anchors.FindOrAdd(*It, FAnchor{It->GetActorLocation(), Now});
				if (FVector::Dist2D(A.Where, It->GetActorLocation()) > 500.f) A = FAnchor{It->GetActorLocation(), Now};
				Jammed += Now - A.Since > 45.0 ? 1 : 0;
			}
			++Samples[Phase];
			JammedSum[Phase] += Jammed;
			JammedMax[Phase] = FMath::Max(JammedMax[Phase], Jammed);
			if (T >= NextLog)
			{
				const uint64 Memory = FPlatformMemory::GetStats().UsedPhysical;
				// The first minutes fill pools and caches.
				if (MemoryStart == 0 && T > FMath::Min(300.0, Minutes * 60.0 / 4.0)) { MemoryStart = Memory; ActorsStart = World->GetActorCount(); }
				UE_LOG(LogTemp, Display, TEXT("SOAK %3.0f min phase %d: %d cars driving, %d jammed, %d taken away, %d actors, %llu MB"), T / 60.0, Phase + 1, Cars, Jammed, Removed[0] + Removed[1], World->GetActorCount(), Memory >> 20);
				NextLog = T + FMath::Max(FMath::Min(60.0, Minutes * 60.0 / 8.0), Minutes * 60.0 / 30.0);
			}
		}
		if (T < Minutes * 60.0) return false;

		const uint64 Memory = FPlatformMemory::GetStats().UsedPhysical;
		for (int32 P = 0; P < 2; ++P)
		{
			const double Average = static_cast<double>(JammedSum[P]) / FMath::Max(1, Samples[P]);
			const FString What = FString::Printf(TEXT("phase %d: %.1f cars jammed on average, %d at worst, %d taken away"), P + 1, Average, JammedMax[P], Removed[P]);
			UE_LOG(LogTemp, Display, TEXT("SOAK result %s"), *What);
			Test->TestTrue(What, Average < 1.5 && JammedMax[P] <= 5 && Removed[P] <= Minutes * 0.5f);
		}
		const FString Growth = FString::Printf(TEXT("memory %llu -> %llu MB, actors %d -> %d"), MemoryStart >> 20, Memory >> 20, ActorsStart, World->GetActorCount());
		UE_LOG(LogTemp, Display, TEXT("SOAK result %s"), *Growth);
		Test->TestTrue(Growth, Memory < MemoryStart + (300ull << 20) && World->GetActorCount() < ActorsStart + 100);
		return true;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTTSoakCommand, TSharedPtr<FSoak>, Soak);
bool FTTSoakCommand::Update() { return Soak->Tick(); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTSoakTest, "TimeTorch.Soak.City",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTSoakTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FSoak> S = MakeShared<FSoak>();
	S->Test = this;
	S->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), S->World)) return false;
	S->GM = ATTGameMode::Get(S->World);
	FParse::Value(FCommandLine::Get(), TEXT("SoakMinutes="), S->Minutes);
	ADD_LATENT_AUTOMATION_COMMAND(FTTSoakCommand(S));
	return true;
}

/** Every map (TTMapLogic.h): the journey, streets without cars, people, a dry player and what is heard. -Maps=0,3,5 visits only these; with -Shots=folder it keeps pictures. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTMapTest, "TimeTorch.Maps.Tour", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FTTMapTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	FPlay* S = P.Get();
	S->Test = this;
	S->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), S->World))
	{
		return false;
	}
	S->GM = ATTGameMode::Get(S->World);
	S->bRealTime = S->bTravels = true;
	FString Folder, Which;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	FParse::Value(FCommandLine::Get(), TEXT("Maps="), Which, false);
	TArray<FString> Chosen;
	Which.ParseIntoArray(Chosen, TEXT(","));
	struct FTour { TWeakObjectPtr<ACameraActor> Eye; int32 Looks = 0, Astray = 0, Cars = 0; uint64 Frame = 0; double Since = 0.0; FString Where; };
	TSharedPtr<FTour> T = MakeShared<FTour>();
	/** In the lanes of a street or on a crossing where streets meet; a car that was pushed may stand with one wheel on the kerb. */
	auto OnStreet = [](const FVector& At)
	{
		for (const double X : {-250.0, 0.0, 250.0}) for (const double Y : {-250.0, 0.0, 250.0})
		{
			if (TTLogic::IsOnRoad(TTLogic::Vec2(At.X + X, At.Y + Y)))
			{
				return true;
			}
		}
		return false;
	};
	for (int32 Map = 0; Map < TTMap::Count; ++Map)
	{
		if (!Chosen.IsEmpty() && !Chosen.Contains(FString::FromInt(Map)))
		{
			continue;
		}
		const FString Name = UTF8_TO_TCHAR(TTMap::At(Map).Name);
		S->Steps.Add({TEXT("journey"), [=]()
		{
			S->GM->Story->GetProfile()->Map = Map;
			S->GM->Story->GetProfile()->Money = 4000 + Map;
			if (TTMap::Chosen() != Map) // with -CityMap= the first one is there already
			{
				S->GM->Story->GetProfile()->Travel(S->World, Map);
			}
		}, 1.f, nullptr});
		S->Steps.Add({TEXT("arrival"), [=]()
		{
			S->Player()->SetCanBeDamaged(false);
			S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
			*T = FTour();
		}, 6.f, [=]()
		{
			const UTTProfile* Profile = S->GM->Story->GetProfile();
			const FPlatformMemoryStats Memory = FPlatformMemory::GetStats();
			UE_LOG(LogTemp, Display, TEXT("TOUR %s: %.2f GB in memory, %.2f GB in all"), *Name, Memory.UsedPhysical / 1073741824.0, Memory.UsedVirtual / 1073741824.0);
			S->Check(TEXT("the city is the one that was chosen, and the profile came along"), TTMap::Chosen() == Map && Profile->Map == Map && Profile->Money == 4000 + Map, FString::Printf(TEXT("%s, %d"), *Name, TTMap::Chosen()));
			int32 Houses = 0;
			for (int32 I = 0; I < TTLogic::Blocks; ++I) for (int32 J = 0; J < TTLogic::Blocks; ++J) Houses += TTMap::HasHouses(I, J) ? 1 : 0;
			S->Check(TEXT("it has houses"), S->GM->Houses->Num() > Houses, FString::Printf(TEXT("%d houses in %d blocks"), S->GM->Houses->Num(), Houses));
			const FVector At = S->Player()->GetActorLocation();
			S->Check(TEXT("the player stands on the pavement"), At.Z > 60.0 && At.Z < 160.0 && !S->Player()->GetCharacterMovement()->IsFalling(), At.ToCompactString());
			S->Check(TEXT("people are in the streets"), S->CountPeds() > 25, FString::Printf(TEXT("%d"), S->CountPeds()));
			int32 People = 0, Suits = 0, Machines = 0, Odd = 0;
			for (TActorIterator<ATTHumanBase> It(S->World); It; ++It)
			{
				if (It->IsA<ATTRobber>()) { ++Machines; Odd += It->IsInSpaceSuit() ? 1 : 0; }
				else { ++People; Suits += It->IsInSpaceSuit() ? 1 : 0; }
			}
			S->Check(TEXT("people wear space suits where there is no air, machines never do"), Suits == (TTMap::InSpace(Map) ? People : 0) && Odd == 0 && People > 25 && Machines > 0, FString::Printf(TEXT("%d of %d people, %d of %d machines"), Suits, People, Odd, Machines));
			// On the Moon and on Mars every house belongs to a base, with the shapes of a base. Elsewhere none does.
			int32 Bases = 0, Own = 0, Shapes = 0;
			for (int32 K = 0; K < S->GM->Houses->Num(); ++K) Bases += S->GM->Houses->GetHouse(K).bBase ? 1 : 0;
			TSet<FString> Left;
			for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
			{
				if (It->GetWorld() != S->World || !It->GetStaticMesh() || It->GetInstanceCount() == 0) continue;
				const FString Mesh = It->GetStaticMesh()->GetName();
				if (Mesh.StartsWith(TEXT("SM_Base_"))) { Own += It->GetInstanceCount(); ++Shapes; }
				else if (FPackageName::DoesPackageExist(TEXT("/Game/TT/Meshes/SM_Base_") + Mesh.Mid(3)) && Mesh != TEXT("SM_Bench")) Left.Add(Mesh);
			}
			S->Check(TEXT("houses are those of a base in space, and only there"), TTMap::InSpace(Map) ? Bases == S->GM->Houses->Num() && Shapes > 40 && Own > 2000 && Left.IsEmpty() : Bases == 0 && Own == 0,
				FString::Printf(TEXT("%d of %d houses, %d things of %d shapes, ordinary ones left: %s"), Bases, S->GM->Houses->Num(), Own, Shapes, TTMap::InSpace(Map) ? *FString::Join(Left.Array(), TEXT(" ")) : TEXT("-")));
			// The way of a street that is closed is as high as the pavement, a canal is low.
			int32 Wrong = 0, Raised = 0, Canals = 0;
			for (int32 I = 0; I < TTLogic::GridLines; ++I) for (int32 J = 0; J < TTLogic::GridLines; ++J) for (const bool bNorth : {true, false})
			{
				if ((bNorth ? I : J) >= TTLogic::Blocks || TTMap::WayAt(I, J, bNorth) == TTMap::Way::Street) continue;
				const FVector Node = TT::ToVector(TTLogic::NodePos(TTLogic::Node(I, J))), Mid = Node + (bNorth ? FVector(2050, 120, 0) : FVector(120, 2050, 0));
				const bool bCanal = TTMap::WayAt(I, J, bNorth) == TTMap::Way::Canal;
				FHitResult Hit;
				S->World->LineTraceSingleByObjectType(Hit, Mid + FVector(0, 0, 150), Mid - FVector(0, 0, 100), FCollisionObjectQueryParams(ECC_WorldStatic));
				const double High = Hit.bBlockingHit ? Hit.ImpactPoint.Z : -99.0;
				(bCanal ? Canals : Raised) += 1;
				if (bCanal ? High > 6.0 && TTMap::View().Snow < 0.5 : FMath::Abs(High - TTLogic::SidewalkHeight) > 3.0)
				{
					++Wrong;
					T->Where = FString::Printf(TEXT(" at %.0f %.0f: %.1f"), Mid.X, Mid.Y, High);
				}
			}
			S->Check(TEXT("closed streets have a pavement, canals have none"), Wrong == 0, FString::Printf(TEXT("%d closed, %d canals, %d wrong%s"), Raised, Canals, Wrong, *T->Where));
			S->Check(TEXT("the map has its music and its air"), Map == 0 || !S->World->GetAudioDeviceRaw() || S->GM->Story->Hears(*FString::Printf(TEXT("M_Map%d"), Map)) && S->GM->Story->Hears(*FString::Printf(TEXT("A_Map%d"), Map)), S->World->GetAudioDeviceRaw() ? TEXT("heard") : TEXT("no sound in this run"));
		}});
		S->Steps.Add({TEXT("clock"), nullptr, 0.5f, [=]() { T->Frame = GFrameCounter; T->Since = FPlatformTime::Seconds(); }});
		// Cars stay in the streets that are open.
		for (int32 K = 0; K < 16; ++K) S->Steps.Add({TEXT("traffic"), nullptr, 0.5f, [=]()
		{
			for (TActorIterator<ATTVehicle> It(S->World); It; ++It)
			{
				if (!It->HasAIDriver()) continue;
				++T->Looks;
				if (!OnStreet(It->GetActorLocation()))
				{
					++T->Astray;
					T->Where = It->GetActorLocation().ToCompactString();
				}
			}
			T->Cars = FMath::Max(T->Cars, T->Looks / (K + 1));
		}});
		S->Steps.Add({TEXT("speed"), nullptr, 0.1f, [=]()
		{
			UE_LOG(LogTemp, Display, TEXT("TOUR %s: %.1f ms a picture in the street"), *Name, (FPlatformTime::Seconds() - T->Since) * 1000.0 / FMath::Max<uint64>(1, GFrameCounter - T->Frame));
		}});
		S->Steps.Add({TEXT("cars"), nullptr, 0.1f, [=]() { S->Check(TEXT("cars drive only where a street is"), T->Cars >= 8 && T->Astray == 0, FString::Printf(TEXT("%d cars, %d of %d looks beside a street %s"), T->Cars, T->Astray, T->Looks, T->Astray ? *T->Where : TEXT(""))); }});
		// Walking into the next block and back is possible: the player leaves the corner and stays above the ground.
		if (Folder.IsEmpty())
		{
			continue;
		}
		struct FView { const TCHAR* Name; FVector From; float Yaw, Pitch, Wide; };
		const bool bViews = !FParse::Param(FCommandLine::Get(), TEXT("OnlyHouses"));
		static const FView Views[] = {{TEXT("street"), FVector::ZeroVector, 0.f, 0.f, 0.f}, {TEXT("high"), FVector(-25000, -21500, 15000), 41.f, -28.6f, 75.f}, {TEXT("far"), FVector(6000, -3000, 3400), 149.f, -3.4f, 80.f},
			{TEXT("mid"), FVector(-3200, 350, 700), 2.9f, -6.9f, 78.f}, {TEXT("shore"), FVector(-24200, 3000, 900), 205.f, -4.f, 80.f}, {TEXT("way"), FVector(3200, -350, 520), 177.f, -10.f, 82.f},
			{TEXT("pond"), FVector::ZeroVector, 0.f, -18.f, 82.f}, {TEXT("north"), FVector(-6000, 3000, 9000), 15.f, -8.f, 80.f}};
		for (const FView& V : Views)
		{
			if (!bViews) break;
			S->Steps.Add({TEXT("view"), [=]()
			{
				APlayerController* PC = S->World->GetFirstPlayerController();
				PC->GetHUD()->bShowHUD = !FParse::Param(FCommandLine::Get(), TEXT("Clean")); // pictures for the site
				if (V.Wide == 0.f)
				{
					PC->SetViewTarget(S->Player());
					return;
				}
				if (!T->Eye.IsValid())
				{
					T->Eye = S->World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
					T->Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
				}
				FVector From = V.From;
				float Yaw = V.Yaw;
				if (V.Name[0] == TEXT('w')) // along a street without cars, a canal if there is one
				{
					bool bCanal = false;
					for (int32 I = 1; I < TTLogic::Blocks; ++I) for (int32 J = 1; J < TTLogic::Blocks; ++J) for (const bool bNorth : {true, false})
					{
						const TTMap::Way Way = TTMap::WayAt(I, J, bNorth);
						if (Way == TTMap::Way::Street || bCanal) continue;
						bCanal = Way == TTMap::Way::Canal;
						Yaw = bNorth ? 0.f : 90.f;
						From = TT::ToVector(TTLogic::NodePos(TTLogic::Node(I, J)), 520.0) + (bNorth ? FVector(300, 330, 0) : FVector(330, 300, 0));
					}
				}
				else if (V.Name[0] == TEXT('p')) // a pond if there is one, otherwise a park or a square
				{
					bool bPond = false;
					for (int32 I = 0; I < TTLogic::Blocks; ++I) for (int32 J = 0; J < TTLogic::Blocks; ++J)
					{
						if (bPond || !TTMap::IsOpenGround(I, J)) continue;
						bPond = TTMap::BlockAt(I, J) == 'L';
						From = TT::ToVector(TTLogic::NodePos(TTLogic::Node(I, J)), 650.0) + FVector(1000, 1000, 0);
						Yaw = 45.f;
					}
				}
				T->Eye->SetActorLocationAndRotation(From, FRotator(V.Pitch, Yaw, 0.f));
				T->Eye->GetCameraComponent()->SetFieldOfView(V.Wide);
				PC->SetViewTarget(T->Eye.Get());
			}, 3.f, [=]() { FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("m%d_%s.png"), Map, V.Name), false, false); }});
			S->Steps.Add({TEXT("shot"), nullptr, 0.6f, nullptr});
		}
		if (!FParse::Param(FCommandLine::Get(), TEXT("Houses")))
		{
			continue;
		}
		// Four houses, one of each style: their front, the door, the roof, and two rooms.
		for (int32 K = 0; K < 20; ++K)
		{
			const TSharedRef<bool> Seen = MakeShared<bool>(false);
			S->Steps.Add({TEXT("house"), [=]()
			{
				int32 Number = INDEX_NONE;
				for (int32 H = 0; H < S->GM->Houses->Num() && Number == INDEX_NONE; ++H)
				{
					const TTHouse::House& One = S->GM->Houses->GetHouse(H);
					if (One.Style == K / 5 && One.Floors >= 3) Number = H;
				}
				if (Number == INDEX_NONE)
				{
					UE_LOG(LogTemp, Display, TEXT("PLAYTEST note: map %d has no house of style %d with three floors, no picture"), Map, K / 5);
					return;
				}
				*Seen = true;
				if (!T->Eye.IsValid())
				{
					T->Eye = S->World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
					T->Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
				}
				const TTHouse::House& H = S->GM->Houses->GetHouse(Number);
				const TTHouse::Door D = TTHouse::Doors(H)[0];
				const FVector Door = TT::ToVector(D.At, 0.0), Out = TT::ToVector(D.Out, 0.0), Aside(-Out.Y, Out.X, 0.0), Middle(H.At.X, H.At.Y, 0.0);
				const double Top = TTLogic::SidewalkHeight + H.Floors * TTHouse::Storey;
				FVector From = Door + Out * 1500.0 + Aside * 900.0 + FVector(0, 0, 300), To = Door + FVector(0, 0, FMath::Min(Top * 0.5, 900.0)), Stand = Door + Out * 400.0 + FVector(0, 0, 120);
				if (K % 5 == 1) { From = Door + Out * 420.0 + Aside * 260.0 + FVector(0, 0, 175); To = Door + FVector(0, 0, 190); }
				if (K % 5 == 2) { From = Middle + FVector(900, 950, Top + 420); To = Middle + FVector(-150, -150, Top + 40); Stand = Middle + FVector(500, 500, Top + 110); }
				if (K % 5 > 2)
				{
					const int32 Level = K % 5 - 3;
					const TTHouse::Room R(H, Level);
					const double Floor = TTLogic::SidewalkHeight + Level * TTHouse::Storey;
					if (R.Lie.size() < 2) return;
					TTLogic::Vec2 Best = R.Lie[0];
					for (const TTLogic::Vec2& One : R.Lie) if ((One - H.At).Length() > (Best - H.At).Length()) Best = One;
					From = TT::ToVector(Best, Floor + 175.0);
					To = Middle + FVector(0, 0, Floor + 115.0);
					Stand = TT::ToVector(R.Lie[Best.X == R.Lie[1].X && Best.Y == R.Lie[1].Y ? 0 : 1], Floor + 100.0);
				}
				S->World->GetFirstPlayerController()->GetHUD()->bShowHUD = false;
				S->Teleport(Stand);
				T->Eye->SetActorLocationAndRotation(From, (To - From).Rotation());
				T->Eye->GetCameraComponent()->SetFieldOfView(82.f);
				S->World->GetFirstPlayerController()->SetViewTarget(T->Eye.Get());
			}, 2.5f, [=]() { if (*Seen) FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("m%d_h%d_%s.png"), Map, K / 5, K % 5 == 0 ? TEXT("front") : K % 5 == 1 ? TEXT("door") : K % 5 == 2 ? TEXT("roof") : K % 5 == 3 ? TEXT("low") : TEXT("up")), false, false); }});
			S->Steps.Add({TEXT("shot"), nullptr, 0.5f, nullptr});
		}
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("OnlyTour")))
	{
		ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
		return true;
	}
	// The same by hand: the menu of a running game, the page with all maps, another one.
	auto Menu = [S]() -> FTTMenu& { return CastChecked<ATTPlayerController>(S->World->GetFirstPlayerController())->Menu; };
	auto Press = [S](const FKey& Key) { S->Key(Key, IE_Pressed); S->Key(Key, IE_Released); };
	auto Find = [Menu](const TCHAR* Label) { return Menu().Items.IndexOfByPredicate([Label](const FTTMenuItem& I) { return I.Label == Label; }); };
	S->Steps.Add({TEXT("menu"), [=]() { S->World->GetFirstPlayerController()->SetViewTarget(S->Player()); Press(EKeys::Escape); }, 0.6f, [=]()
	{
		const int32 At = Find(FTTMenu::MapLabel());
		S->Check(TEXT("the menu of a running game names the map"), At != INDEX_NONE && Menu().Items[At].Value == UTF8_TO_TCHAR(TTMap::Now().Name), At != INDEX_NONE ? Menu().Items[At].Value : FString());
		Menu().Selected = FMath::Max(0, At);
	}});
	S->Steps.Add({TEXT("menu picture"), nullptr, 0.4f, [=]() { if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / TEXT("menu.png"), true, false); }});
	S->Steps.Add({TEXT("maps"), nullptr, 0.4f, [=]() { Press(EKeys::Enter); }});
	S->Steps.Add({TEXT("maps page"), nullptr, 0.5f, [=]()
	{
		int32 Tiles = 0;
		for (const FTTMenuItem& I : Menu().Items) Tiles += I.IsTile() ? 1 : 0;
		S->Check(TEXT("the page shows all maps and begins with the one in use"), Menu().GetScreen() == ETTScreen::Maps && Tiles == TTMap::Count && Menu().Selected == TTMap::Chosen(), FString::Printf(TEXT("%d"), Tiles));
		Menu().Selected = 2;
		Press(EKeys::Down);
		S->Check(TEXT("down leads to the row below"), Menu().Selected == 2 + FTTMenu::MapsPerRow, FString::FromInt(Menu().Selected));
	}});
	S->Steps.Add({TEXT("maps picture"), nullptr, 0.4f, [=]() { if (!Folder.IsEmpty()) FScreenshotRequest::RequestScreenshot(Folder / TEXT("maps.png"), true, false); }});
	S->Steps.Add({TEXT("choose"), nullptr, 0.4f, [=]()
	{
		Menu().Selected = TTMap::Chosen() == 5 ? 6 : 5;
		T->Cars = Menu().Selected;
		Press(EKeys::Enter);
	}});
	S->Steps.Add({TEXT("there"), nullptr, 4.f, [=]()
	{
		S->Check(TEXT("a map that is chosen is built, and the game goes on"), TTMap::Chosen() == T->Cars && S->GM->Story->GetProfile()->Map == T->Cars && !S->World->IsPaused() && !Menu().IsOpen(), FString::FromInt(TTMap::Chosen()));
		Menu().Learn(TTLesson::Chapter::City);
	}});
	S->Steps.Add({TEXT("the tutorial is at home in the first city"), nullptr, 5.f, [=]()
	{
		S->Check(TEXT("a part of the tutorial begins in the first city, the choice stays"), TTMap::Chosen() == 0 && S->GM->Story->GetPart() == TTLesson::Chapter::City && S->GM->Story->GetProfile()->Map == T->Cars, FString::Printf(TEXT("map %d, chosen %d"), TTMap::Chosen(), S->GM->Story->GetProfile()->Map));
	}});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

/** How long a frame takes with every quality of the picture, in the city and in the maze. With -Shots=folder it also keeps the pictures. The costs in TTPicture come from here. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTPictureTest, "TimeTorch.Picture", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FTTPictureTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> S = MakeShared<FPlay>();
	S->Test = this;
	S->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), S->World))
	{
		return false;
	}
	S->GM = ATTGameMode::Get(S->World);
	S->bRealTime = true;
	S->Player()->SetCanBeDamaged(false);
	GEngine->SetMaxFPS(0.f);
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	struct FSeen
	{
		double Times[3][TTPicture::Count] = {}, Cards[3][TTPicture::Count] = {};
		uint64 Frame = 0;
		double Since = 0.0;
	};
	TSharedPtr<FSeen> Seen = MakeShared<FSeen>();
	const FVector Street = S->Player()->GetActorLocation();
	// What the graphics card has to draw: triangles of all things that stand in large numbers.
	TArray<TPair<int64, FString>> Layers;
	for (TActorIterator<AActor> It(S->World); It; ++It)
	{
		It->ForEachComponent<UInstancedStaticMeshComponent>(false, [&](const UInstancedStaticMeshComponent* C)
		{
			if (C->GetStaticMesh() && C->IsVisible())
			{
				const int64 One = C->GetStaticMesh()->GetNumTriangles(0);
				Layers.Emplace(One * C->GetInstanceCount(), FString::Printf(TEXT("%s: %d x %lld"), *C->GetName(), C->GetInstanceCount(), One));
			}
		});
	}
	Layers.Sort([](const TPair<int64, FString>& A, const TPair<int64, FString>& B) { return A.Key > B.Key; });
	for (int32 K = 0; K < FMath::Min(16, Layers.Num()); ++K)
	{
		UE_LOG(LogTemp, Display, TEXT("PICTURE triangles %lld  %s"), Layers[K].Key, *Layers[K].Value);
	}
	// The first change of the picture makes the store of the shadows anew. Without r.RDG.AsyncCompute=0 (DefaultEngine.ini)
	// the graphics card stopped in that moment (seen with an RTX 4060 Ti, driver 610.88, in four of five runs, and only the first time).
	constexpr int32 Stores = 12;
	for (int32 N = 0; N < Stores; ++N)
	{
		S->Steps.Add({TEXT("another store"), [=]()
		{
			IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.Virtual.MaxPhysicalPages"))->Set(N % 2 ? 4000 - 64 * N : 2176 + 64 * N, ECVF_SetByScalability);
		}, 0.5f, nullptr});
	}
	S->Steps.Add({TEXT("stores"), nullptr, 0.5f, [=]() { S->Check(TEXT("the graphics card stands new stores for the shadows"), true, FString::FromInt(Stores)); }});
	int32 Tower = 0;
	for (int32 K = 0; K < S->GM->Houses->Num(); ++K) if (S->GM->Houses->GetHouse(K).Floors > S->GM->Houses->GetHouse(Tower).Floors) Tower = K;
	const int32 Middle = S->GM->Houses->GetHouse(Tower).Floors / 3;
	for (int32 Place = 0; Place < 3; ++Place)
	{
		for (int32 K = TTPicture::Count - 1; K >= 0; --K)
		{
			S->Steps.Add({TEXT("change"), [=]()
			{
				if (K == TTPicture::Best)
				{
					if (Place == 2) S->GM->Houses->Open(Tower);
					S->Teleport(Place == 2 ? TT::ToVector(S->GM->Houses->HomeOf(Tower).On(Middle).Lie[0], ATTCityGenerator::RoomFloor + Middle * TTHouse::Storey + 95.0) : Place ? S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Entrance) : Street, 0.f);
				}
				S->GM->Story->GetProfile()->Picture = K;
				S->GM->Story->ApplySettings();
			}, 4.f, [=]() { Seen->Frame = GFrameCounter; Seen->Since = FPlatformTime::Seconds(); }});
			S->Steps.Add({TEXT("measure"), nullptr, 3.f, [=]()
			{
				const double Time = 1000.0 * (FPlatformTime::Seconds() - Seen->Since) / FMath::Max<uint64>(1, GFrameCounter - Seen->Frame);
				Seen->Times[Place][K] = Time;
				const double Card = Seen->Cards[Place][K] = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
				UE_LOG(LogTemp, Display, TEXT("PICTURE %s %s: %.1f ms, %.1f ms of them on the graphics card"), Place == 2 ? TEXT("tower") : Place ? TEXT("maze") : TEXT("city"), UTF8_TO_TCHAR(TTPicture::Qualities[K].Name), Time, Card);
				if (!Folder.IsEmpty())
				{
					FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("q%d_%d.png"), Place, K), false, false);
				}
			}});
		}
	}
	S->Steps.Add({TEXT("compare"), nullptr, 0.5f, [=]()
	{
		for (int32 Place = 0; Place < 3; ++Place)
		{
			const double* T = Seen->Times[Place];
			const double* C = Seen->Cards[Place];
			// In a small window the four differ by less than the clock is exact.
			const bool bLarge = GEngine->GameViewport && GEngine->GameViewport->Viewport && GEngine->GameViewport->Viewport->GetSizeXY().Y >= 1000;
			// Between LOW and MEDIUM the processor sets the pace, and it is shared with other programs: neighbours are compared by the work of the graphics card.
			S->Check(TEXT("the simplest picture is faster than the finest"), T[0] < T[3], FString::Printf(TEXT("%.1f %.1f %.1f %.1f ms"), T[0], T[1], T[2], T[3]));
			if (bLarge)
			{
				S->Check(TEXT("every simpler picture is less work for the graphics card"), C[0] < C[1] && C[1] < C[2] && C[2] < C[3], FString::Printf(TEXT("%.1f %.1f %.1f %.1f ms"), C[0], C[1], C[2], C[3]));
			}
		}
	}});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(S));
	return true;
}

// ---- shots through windows, grenades and the bazooka ------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTBlastTest, "TimeTorch.Blast.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTBlastTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTHouses* H = S->GM->Houses;
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); }, 0.05f, nullptr});
	};
	struct FNotes
	{
		int32 House = INDEX_NONE;
		FVector Out = FVector::ZeroVector, In = FVector::ZeroVector;
		TWeakObjectPtr<ATTPedestrian> One, Two;
		TWeakObjectPtr<ATTVehicle> Car;
		float Health = 0.f, Second = 0.f;
		FVector CarAt = FVector::ZeroVector;
		FVector Last = FVector::ZeroVector;
		bool bSeen = false;
	};
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	const FCollisionShape Body = FCollisionShape::MakeCapsule(38.f, 88.f);

	// A look and a shot go through a window exactly where the glass is: every floor of some houses, the two lowest of all others.
	{
		int32 Through = 0, Shut = 0, WrongShut = 0, WrongOpen = 0, Unbuilt = 0, UnbuiltOpen = 0, Stairs = 0;
		FRandomStream Dice(7);
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTGlassTest), false);
		for (int32 K = 0; K < H->Num(); ++K)
		{
			const TTHouse::House& Home = All[K];
			if (K % 40 == 0) H->Open(K);
			const int32 Built = H->GetFloorsBuilt(K);
			for (int32 Level = 0; Level < FMath::Min(Home.Floors, Built + 1); ++Level) for (int32 Side = 0; Side < 2; ++Side) for (const int32 Sign : {-1, 1}) for (int32 Try = 0; Try < 6; ++Try)
			{
				const TTHouse::House Part = TTHouse::PartOf(Home, Level);
				const double Half = (Side ? Part.SizeY : Part.SizeX) * 0.5, Wide = (Side ? Part.SizeX : Part.SizeY) * 0.5;
				const double Along = Dice.FRandRange(-Wide + 1.0, Wide - 1.0), Up = Dice.FRandRange(6.0, 335.0), Z = TTLogic::SidewalkHeight + Level * TTHouse::Storey + Up;
				const auto At = [&](double Off) { return FVector(Home.At.X + (Side ? Along : Sign * (Half + Off)), Home.At.Y + (Side ? Sign * (Half + Off) : Along), Z); };
				bool bDoor = false; // doors have an opening and leaves of their own
				for (const TTHouse::Door& D : TTHouse::Doors(Home)) bDoor |= Level == 0 && FVector::Dist2D(TT::ToVector(D.At), At(0.0)) < 160.0;
				FHitResult Hit;
				// Only the wall itself: neither furniture nor what stands on the pavement.
				if (bDoor || S->World->LineTraceSingleByObjectType(Hit, At(20.0), At(2.0), TT::StaticObjects()) || S->World->LineTraceSingleByObjectType(Hit, At(-TTHouse::Wall - 2.0), At(-TTHouse::Wall - 20.0), TT::StaticObjects())
					|| S->World->OverlapAnyTestByObjectType(At(-TTHouse::Wall - 10.0), FQuat::Identity, TT::StaticObjects(), FCollisionShape::MakeSphere(4.f))) continue;
				const bool bIn = TTGlass::Sees(S->World, At(20.0), At(-TTHouse::Wall - 20.0), Params), bOut = TTGlass::Sees(S->World, At(-TTHouse::Wall - 20.0), At(20.0), Params);
				if (Level >= Built) { ++Unbuilt; UnbuiltOpen += bIn; continue; }
				// The stairs stand at some walls: their steps and sides are solid.
				if (TTGlass::Trace(S->World, Hit, At(20.0), At(-TTHouse::Wall - 20.0), TT::StaticObjects(), Params) && !S->GM->City->IsFront(Hit.GetComponent())) { ++Stairs; continue; }
				const bool bPane = TTHouse::PaneAt(Home, Level, Side, Along, Up) >= 0;
				(bPane ? Through : Shut) += 1;
				WrongShut += bPane && !(bIn && bOut);
				WrongOpen += !bPane && (bIn || bOut);
				FString Block;
				if (TTGlass::Trace(S->World, Hit, At(20.0), At(-TTHouse::Wall - 20.0), TT::StaticObjects(), Params)) Block = FString::Printf(TEXT("%s item %d at %s"), *GetNameSafe(Hit.GetComponent()), Hit.Item, *(Hit.ImpactPoint - At(0.0)).ToCompactString());
				if (bPane != bIn || bPane != bOut) UE_LOG(LogTemp, Display, TEXT("PLAYTEST window: house %d style %d floor %d of %d side %d %d along %.0f up %.0f: glass %d, in %d, out %d (%s)"), K, Home.Style, Level, Home.Floors, Side, Sign, Along, Up, bPane, bIn, bOut, *Block);
			}
		}
		S->Check(TEXT("one sees through every window, in both directions"), Through > 1500 && WrongShut == 0 && Stairs < Through / 5, FString::Printf(TEXT("%d places, %d of them closed; %d behind the stairs"), Through, WrongShut, Stairs));
		S->Check(TEXT("and nowhere else through a wall"), Shut > 1000 && WrongOpen == 0, FString::Printf(TEXT("%d places, %d of them open"), Shut, WrongOpen));
		S->Check(TEXT("floors that are not there stay closed"), Unbuilt > 500 && UnbuiltOpen == 0, FString::Printf(TEXT("%d places, %d of them open"), Unbuilt, UnbuiltOpen));
		S->Check(TEXT("looking breaks no glass"), H->GetBroken() == 0, FString::FromInt(H->GetBroken()));
	}

	// A window to a street with room on both sides.
	for (int32 K = 0; K < H->Num() && N->House == INDEX_NONE; ++K)
	{
		const TTHouse::House& Home = All[K];
		for (int32 Side = 0; Side < 2; ++Side) for (const int32 Sign : {-1, 1})
		{
			const TTHouse::Glass G = TTHouse::GlassOf(Home, 0, Side);
			for (int32 Pane = 1; Pane + 1 < G.Bays && N->House == INDEX_NONE && TTHouse::ToStreet(Home, Side, Sign); ++Pane)
			{
				const double Half = (Side ? Home.SizeY : Home.SizeX) * 0.5, Along = (Pane + 0.5) * G.Bay - G.Width * 0.5 + 40.0;
				const auto At = [&](double Off, double Z) { return FVector(Home.At.X + (Side ? Along : Sign * (Half + Off)), Home.At.Y + (Side ? Sign * (Half + Off) : Along), Z); };
				const FVector Out = At(420.0, 118.0), In = At(-260.0, 118.0);
				if (TTGlass::Sees(S->World, Out + FVector(0, 0, 50), In + FVector(0, 0, 20), FCollisionQueryParams()) && !S->World->OverlapAnyTestByObjectType(Out, FQuat::Identity, TT::StaticObjects(), Body)
					&& !S->World->OverlapAnyTestByObjectType(In, FQuat::Identity, TT::StaticObjects(), Body)) { N->House = K; N->Out = Out; N->In = In; }
			}
		}
	}
	S->Check(TEXT("there is a window to shoot through"), N->House != INDEX_NONE, FString::FromInt(N->House));
	if (N->House == INDEX_NONE) return true;

	const auto Stand = [S](const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTPedestrian* One = S->World->SpawnActor<ATTPedestrian>(ATTPedestrian::StaticClass(), Where, FRotator::ZeroRotator, Params);
		One->SetActorTickEnabled(false); // stays where it is
		One->GetCharacterMovement()->DisableMovement();
		return One;
	};
	// The cross hair on a place: the camera stands beside the player, so it takes some looks.
	const auto Aim = [S](const FVector& Where)
	{
		APlayerController* PC = S->World->GetFirstPlayerController();
		PC->SetControlRotation((Where - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
	};
	const auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	const auto AimAt = [S, Aim](TFunction<FVector()> Where)
	{
		for (int32 K = 0; K < 8; ++K) S->Steps.Add({TEXT("aim"), [=]() { Aim(Where()); }, 0.06f, nullptr});
	};

	// From the street into a room, and from the room into the street.
	for (int32 Turn = 0; Turn < 2; ++Turn)
	{
		Do(TEXT("at the window"), 0.4f, [=]()
		{
			const FVector Me = Turn ? N->In : N->Out, You = Turn ? N->Out : N->In;
			S->Teleport(Me, static_cast<float>((You - Me).Rotation().Yaw));
			N->One = Stand(You);
			Tap(EKeys::One);
			S->Key(EKeys::RightMouseButton, IE_Pressed);
		}, nullptr);
		AimAt([N]() { return N->One.IsValid() ? N->One->GetActorLocation() + FVector(0, 0, 25) : N->In; });
		Shot(Turn ? TEXT("b_out.png") : TEXT("b_in.png"));
		Do(TEXT("fire"), 0.12f, [=]() { N->Health = N->One.IsValid() ? N->One->GetHealth() : 0.f; Tap(EKeys::LeftMouseButton); }, nullptr);
		Shot(Turn ? TEXT("b_out_hit.png") : TEXT("b_in_hit.png"));
		Do(TEXT("hit"), 0.4f, nullptr, [=]()
		{
			const float Now = N->One.IsValid() ? N->One->GetHealth() : 0.f;
			S->Check(Turn ? TEXT("a shot out of a window hits somebody in the street") : TEXT("a shot from the street hits somebody behind a window"), Now < N->Health, FString::Printf(TEXT("%.0f of %.0f, house %d"), Now, N->Health, N->House));
			S->Check(TEXT("the glass is broken"), H->GetBroken() == 1, FString::FromInt(H->GetBroken()));
			S->Key(EKeys::RightMouseButton, IE_Released);
			if (N->One.IsValid()) N->One->Destroy();
		});
		Shot(Turn ? TEXT("b_out_after.png") : TEXT("b_in_after.png"));
	}
	Do(TEXT("whole again"), 0.6f, [=]() { H->Clear(); }, [=]() { S->Check(TEXT("a new game has new glass"), H->GetBroken() == 0, FString::FromInt(H->GetBroken())); });

	// A grenade through the window: it lies in the room and hurts who is there, not who stands in the street.
	Do(TEXT("into the room"), 0.5f, [=]()
	{
		const FVector Inwards = (N->In - N->Out).GetSafeNormal();
		S->Teleport(N->Out - Inwards * 60.0 + FVector(0, 0, 4), static_cast<float>(Inwards.Rotation().Yaw));
		N->One = Stand(N->In);
		N->Two = Stand(N->Out + Inwards * 120.0 + FVector(-Inwards.Y, Inwards.X, 0.0) * 420.0);
		N->Health = N->One->GetHealth();
		N->Second = N->Two->GetHealth();
		ATTBlast::Launch(S->Player(), TTWeapons::Weapon::Grenade, N->Out + FVector(0, 0, 40), (Inwards + FVector(0, 0, 0.05)).GetSafeNormal());
	}, [=]() { S->Check(TEXT("a grenade breaks the glass"), H->GetBroken() == 1, FString::FromInt(H->GetBroken())); });
	Do(TEXT("in the room"), 1.58f, nullptr, [=]() // it has nearly stopped then
	{
		for (TActorIterator<ATTBlast> It(S->World); It; ++It) N->Last = It->GetActorLocation();
		S->Check(TEXT("it flies into the room and lies there"), H->At(N->Last) == N->House && N->Last.Z < ATTCityGenerator::RoomFloor + 130.0, N->Last.ToCompactString());
		// Somebody beside it, where nothing is between.
		for (int32 K = 0; K < 16 && N->One.IsValid(); ++K)
		{
			const FVector Beside = FVector(N->Last.X, N->Last.Y, N->In.Z) + FRotator(0.0, K * 22.5, 0.0).RotateVector(FVector(190.0, 0.0, 0.0));
			if (H->At(Beside, -60.0) != N->House || !TTGlass::Sees(S->World, N->Last + FVector(0, 0, 25), Beside + FVector(0, 0, 15), FCollisionQueryParams())) continue;
			N->One->SetActorLocation(Beside, false, nullptr, ETeleportType::TeleportPhysics);
			break;
		}
	});
	for (int32 K = 0; K < 8; ++K) Shot(FString::Printf(TEXT("b_room%d.png"), K));
	Do(TEXT("in the room"), 1.3f, nullptr, [=]()
	{
		const float A = N->One.IsValid() ? N->One->GetHealth() : 0.f, B = N->Two.IsValid() ? N->Two->GetHealth() : 0.f;
		S->Check(TEXT("it hurts who is in the room"), A < N->Health - 20.f, FString::Printf(TEXT("%.0f of %.0f, %.0f cm away"), A, N->Health, N->One.IsValid() ? FVector::Dist(N->Last, N->One->GetActorLocation()) : 0.0));
		S->Check(TEXT("a wall protects who is in the street"), B == N->Second, FString::Printf(TEXT("%.0f of %.0f"), B, N->Second));
		S->Check(TEXT("more windows are broken"), H->GetBroken() > 1, FString::FromInt(H->GetBroken()));
		if (N->One.IsValid()) N->One->Destroy();
		if (N->Two.IsValid()) N->Two->Destroy();
	});
	Shot(TEXT("b_room_after.png"));

	// By hand on the strip outside the city.
	const double Strip = -(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 300.0);
	Do(TEXT("a grenade"), 0.6f, [=]()
	{
		S->GM->Wanted->Clear(false);
		S->Teleport(FVector(Strip, -22000.0, 120.0), 90.f);
		S->Check(TEXT("nobody begins with grenades"), !S->Player()->OwnsWeapon(TTWeapons::Weapon::Grenade) && !S->Player()->OwnsWeapon(TTWeapons::Weapon::Bazooka), FString());
		S->Player()->GiveAmmo(TTWeapons::Weapon::Grenade, 2);
		Tap(EKeys::Five);
		S->Key(EKeys::RightMouseButton, IE_Pressed);
	}, [=]()
	{
		const TTWeapons::Ammo& A = S->Player()->GetAmmo(TTWeapons::Weapon::Grenade);
		S->Check(TEXT("two were found: one in the hand, one in the bag"), S->Player()->GetCurrentWeapon() == TTWeapons::Weapon::Grenade && A.Mag == 1 && A.Reserve == 1, FString::Printf(TEXT("%d and %d"), A.Mag, A.Reserve));
		S->World->GetFirstPlayerController()->SetControlRotation(FRotator(6.f, 90.f, 0.f));
	});
	Do(TEXT("a grenade"), 0.4f, nullptr, nullptr);
	Shot(TEXT("b_aim.png"));
	Do(TEXT("throw"), 0.1f, [=]() { Tap(EKeys::LeftMouseButton); }, nullptr);
	Shot(TEXT("b_throw.png"));
	Do(TEXT("throw"), 1.6f, nullptr, [=]()
	{
		int32 Flying = 0;
		for (TActorIterator<ATTBlast> It(S->World); It; ++It) { ++Flying; N->Last = It->GetActorLocation(); }
		S->Check(TEXT("it flies away and lies on the ground"), Flying == 1 && FVector::Dist2D(N->Last, S->Player()->GetActorLocation()) > 900.0 && N->Last.Z < 40.0, FString::Printf(TEXT("%d, %.0f cm away, %s"), Flying, FVector::Dist2D(N->Last, S->Player()->GetActorLocation()), *N->Last.ToCompactString()));
		N->One = Stand(N->Last + FVector(0, 160, 95 - N->Last.Z));
		N->Two = Stand(N->Last + FVector(0, 900, 95 - N->Last.Z));
		N->Health = N->One->GetHealth();
		N->Second = N->Two->GetHealth();
		for (TActorIterator<ATTVehicle> It(S->World); It && !N->Car.IsValid(); ++It) if (!It->HasPlayerDriver() && !It->IsPolice() && It->GetModel() <= TTCar::Taxi) N->Car = *It;
		if (N->Car.IsValid()) { N->Car->SetActorLocationAndRotation(N->Last + FVector(-330, 0, 60), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics); N->CarAt = N->Car->GetActorLocation(); }
	});
	for (int32 K = 0; K < 26; ++K) Shot(FString::Printf(TEXT("b_blast%02d.png"), K));
	Do(TEXT("throw"), 1.0f, nullptr, [=]()
	{
		const float A = N->One.IsValid() ? N->One->GetHealth() : 0.f, B = N->Two.IsValid() ? N->Two->GetHealth() : 0.f, C = N->Car.IsValid() ? static_cast<float>(FVector::Dist(N->Car->GetActorLocation(), N->CarAt)) : 0.f;
		const TTWeapons::Ammo& Left = S->Player()->GetAmmo(TTWeapons::Weapon::Grenade);
		S->Check(TEXT("it hurts who stands beside it"), A < N->Health - 40.f, FString::Printf(TEXT("%.0f of %.0f"), A, N->Health));
		S->Check(TEXT("not who stands far away"), B == N->Second, FString::Printf(TEXT("%.0f of %.0f"), B, N->Second));
		S->Check(TEXT("a car beside it is pushed away"), C > 40.f, FString::Printf(TEXT("%.0f cm"), C));
		S->Check(TEXT("the next one is in the hand"), Left.Mag == 1 && Left.Reserve == 0, FString::Printf(TEXT("%d and %d"), Left.Mag, Left.Reserve));
		if (N->One.IsValid()) N->One->Destroy();
		if (N->Two.IsValid()) N->Two->Destroy();
		if (N->Car.IsValid()) N->Car->Destroy();
		// The own ones hurt as well, but less.
		S->Player()->SetCanBeDamaged(true);
		N->Health = S->Player()->GetHealth();
		ATTBlast::Launch(S->Player(), TTWeapons::Weapon::Bazooka, S->Player()->GetActorLocation() + FVector(0, 200, 0), FVector(0, 0.05, -1).GetSafeNormal());
	});
	Do(TEXT("own"), 0.3f, nullptr, [=]()
	{
		const float Now = S->Player()->GetHealth();
		S->Check(TEXT("the own blast hurts less"), Now < N->Health - 5.f && Now > 0.f && !S->Player()->IsDead(), FString::Printf(TEXT("%.0f of %.0f"), Now, N->Health));
		S->Player()->SetCanBeDamaged(false);
	});

	Do(TEXT("a bazooka"), 1.6f, [=]()
	{
		S->Teleport(FVector(Strip, -22000.0, 120.0), 90.f);
		S->Player()->GiveAmmo(TTWeapons::Weapon::Bazooka, 2);
		Tap(EKeys::Six);
		N->One = Stand(FVector(Strip, -20300.0, 105.0));
		N->Two = Stand(FVector(Strip + 90.0, -20230.0, 105.0));
	}, nullptr);
	AimAt([N]() { return N->One.IsValid() ? N->One->GetActorLocation() : N->In; });
	Shot(TEXT("b_bazooka.png"));
	Do(TEXT("launch"), 0.08f, [=]() { Tap(EKeys::LeftMouseButton); }, nullptr);
	for (int32 K = 0; K < 14; ++K) Shot(FString::Printf(TEXT("b_rocket%02d.png"), K));
	Do(TEXT("launch"), 0.5f, nullptr, [=]()
	{
		const auto Fell = [](const TWeakObjectPtr<ATTPedestrian>& Who) { return !Who.IsValid() || Who->IsDead() || Who->IsDown(); }; // people get up again after a while
		const bool bOne = Fell(N->One), bTwo = Fell(N->Two);
		S->Check(TEXT("a rocket brings down two at once"), bOne && bTwo, FString::Printf(TEXT("%d %d"), bOne, bTwo));
		S->Check(TEXT("everybody hears it"), S->GM->Wanted->GetWantedLevel() > 0, FString::FromInt(S->GM->Wanted->GetWantedLevel()));
		if (N->One.IsValid()) N->One->Destroy();
		if (N->Two.IsValid()) N->Two->Destroy();
	});
	Do(TEXT("reload"), 3.5f, nullptr, [=]()
	{
		const TTWeapons::Ammo& Left = S->Player()->GetAmmo(TTWeapons::Weapon::Bazooka);
		S->Check(TEXT("the next rocket is in the tube"), Left.Mag == 1 && Left.Reserve == 0, FString::Printf(TEXT("%d and %d"), Left.Mag, Left.Reserve));
		S->Key(EKeys::RightMouseButton, IE_Released);
		S->GM->Wanted->Clear(false);
	});

	// The rifle with the telescope: one shot over 110 m.
	Do(TEXT("a sniper rifle"), 1.4f, [=]()
	{
		S->Teleport(FVector(Strip, -22000.0, 120.0), 90.f);
		S->Check(TEXT("nobody begins with a sniper rifle"), !S->Player()->OwnsWeapon(TTWeapons::Weapon::Sniper), FString());
		S->Player()->GiveAmmo(TTWeapons::Weapon::Sniper, 10);
		Tap(EKeys::Seven);
		N->One = Stand(FVector(Strip, -11000.0, 105.0));
	}, [=]()
	{
		const TTWeapons::Ammo& A = S->Player()->GetAmmo(TTWeapons::Weapon::Sniper);
		S->Check(TEXT("key 7 takes it into the hands"), S->Player()->GetCurrentWeapon() == TTWeapons::Weapon::Sniper && A.Mag == 5, FString::Printf(TEXT("%d and %d"), A.Mag, A.Reserve));
		S->Check(TEXT("without taking aim the telescope is closed"), !S->Player()->IsScoped() && S->Player()->GetScope() == 0.f, FString());
	});
	Shot(TEXT("b_sniper.png"));
	Do(TEXT("telescope"), 0.7f, [=]() { S->Key(EKeys::RightMouseButton, IE_Pressed); }, nullptr);
	AimAt([N]() { return N->One.IsValid() ? N->One->GetActorLocation() + FVector(0.0, 0.0, 25.0) : N->In; });
	Do(TEXT("telescope"), 0.4f, nullptr, [=]()
	{
		const APlayerCameraManager* Camera = S->World->GetFirstPlayerController()->PlayerCameraManager;
		S->Check(TEXT("taking aim opens the telescope"), S->Player()->IsScoped() && Camera->GetFOVAngle() < 30.f, FString::Printf(TEXT("view %.1f degrees"), Camera->GetFOVAngle()));
		S->Check(TEXT("the view comes from the eye"), FVector::Dist(Camera->GetCameraLocation(), S->Player()->GetActorLocation() + FVector(0.0, 0.0, 65.0)) < 12.0, Camera->GetCameraLocation().ToCompactString());
		S->Check(TEXT("it tells how far the target is"), FMath::Abs(S->Player()->GetScopeMetres() - 110) <= 3, FString::Printf(TEXT("%d m"), S->Player()->GetScopeMetres()));
	});
	Shot(TEXT("b_scope.png"));
	Do(TEXT("telescope"), 0.35f, [=]() { Tap(EKeys::LeftMouseButton); }, [=]()
	{
		const bool bFell = !N->One.IsValid() || N->One->IsDead() || N->One->IsDown();
		S->Check(TEXT("one shot from 110 m is enough"), bFell && S->Player()->GetAmmo(TTWeapons::Weapon::Sniper).Mag == 4, FString::Printf(TEXT("%d left"), S->Player()->GetAmmo(TTWeapons::Weapon::Sniper).Mag));
	});
	Shot(TEXT("b_scope_shot.png"));
	Do(TEXT("telescope"), 0.6f, [=]() { S->Key(EKeys::R, IE_Pressed); S->Key(EKeys::R, IE_Released); }, [=]()
	{
		S->Check(TEXT("it closes while loading"), S->Player()->IsReloading() && !S->Player()->IsScoped(), FString::Printf(TEXT("%.2f"), S->Player()->GetScope()));
	});
	Do(TEXT("telescope"), 3.2f, nullptr, [=]()
	{
		const TTWeapons::Ammo& A = S->Player()->GetAmmo(TTWeapons::Weapon::Sniper);
		S->Check(TEXT("and opens again with a full magazine"), A.Mag == 5 && S->Player()->IsScoped(), FString::Printf(TEXT("%d and %d"), A.Mag, A.Reserve));
		S->Key(EKeys::RightMouseButton, IE_Released);
		if (N->One.IsValid()) N->One->Destroy();
		S->GM->Wanted->Clear(false);
	});

	// The front of a house from the street, near, far and from inside: only for the pictures.
	if (!Folder.IsEmpty())
	{
		Do(TEXT("front"), 1.0f, [=]() { H->Clear(); const FVector In = (N->In - N->Out).GetSafeNormal(); S->Teleport(N->Out - In * 500.0, static_cast<float>(In.Rotation().Yaw + 25.0)); Tap(EKeys::One); }, nullptr);
		Shot(TEXT("b_front_far.png"));
		Do(TEXT("front"), 1.0f, [=]() { const FVector In = (N->In - N->Out).GetSafeNormal(); S->Teleport(N->Out + In * 200.0, static_cast<float>(In.Rotation().Yaw - 30.0)); }, nullptr);
		Shot(TEXT("b_front_near.png"));
		Do(TEXT("front"), 1.0f, [=]() { const FVector In = (N->In - N->Out).GetSafeNormal(); S->Teleport(N->In, static_cast<float>((-In).Rotation().Yaw - 20.0)); }, nullptr);
		Shot(TEXT("b_inside.png"));
		for (int32 K = 0; K < 4; ++K)
		{
			Do(TEXT("upstairs"), 1.0f, [=]()
			{
				int32 At = N->House;
				for (int32 Q = 0; Q < H->Num(); ++Q) if (All[Q].Style == K && All[Q].Floors >= 5) { At = Q; break; }
				H->Open(At);
				const auto& F = H->HomeOf(At).On(3);
				const FVector Lie = TT::ToVector(F.Lie[0], ATTCityGenerator::RoomFloor + 3 * TTHouse::Storey + 95.0);
				S->Teleport(Lie, static_cast<float>((Lie - TT::ToVector(All[At].At, Lie.Z)).Rotation().Yaw));
			}, nullptr);
			Shot(FString::Printf(TEXT("b_up%d.png"), K));
		}
	}
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---- walls that break ------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTBreachTest, "TimeTorch.Breach.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTBreachTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTBreach* B = S->GM->Breach;
	ATTHouses* H = S->GM->Houses;
	ATTMazeMission* M = S->GM->Mission;
	if (!TestNotNull(TEXT("walls that break"), B)) return false;
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTBreachTest), false);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); }, 0.05f, nullptr});
	};
	struct FNotes
	{
		TTMaze::Cell Cell;
		int32 Dir = 0;
		FVector Me = FVector::ZeroVector, Wall = FVector::ZeroVector, You = FVector::ZeroVector, Way = FVector::ZeroVector;
		TWeakObjectPtr<ATTPedestrian> One;
		TWeakObjectPtr<ATTRobber> Bot;
		float Health = 0.f;
		int32 Before = 0, House = INDEX_NONE, High = INDEX_NONE, Shots = 0, Stones = 0;
		double Left = 1.0;
	};
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	const auto Aim = [S](const FVector& Where)
	{
		APlayerController* PC = S->World->GetFirstPlayerController();
		PC->SetControlRotation((Where - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
	};
	const auto AimAt = [S, Aim](TFunction<FVector()> Where)
	{
		for (int32 K = 0; K < 8; ++K) S->Steps.Add({TEXT("aim"), [=]() { Aim(Where()); }, 0.05f, nullptr});
	};
	const auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	const auto Stand = [S](const FVector& Where)
	{
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTPedestrian* One = S->World->SpawnActor<ATTPedestrian>(ATTPedestrian::StaticClass(), Where, FRotator::ZeroRotator, How);
		One->SetActorTickEnabled(false);
		One->GetCharacterMovement()->DisableMovement();
		return One;
	};
	/** The machines stand still, out of the way. */
	const auto Still = [S]() { for (TActorIterator<ATTRobber> It(S->World); It; ++It) { It->SetActorTickEnabled(false); It->SetActorLocation(It->GetActorLocation() + FVector(0, 0, 3000), false, nullptr, ETeleportType::TeleportPhysics); It->GetCharacterMovement()->DisableMovement(); } };
	/** A wall between two cells of the maze with nothing else before or behind it. */
	const auto FindWall = [S, M, N, Params](int32 Skip)
	{
		const TTMaze::Maze& Z = M->GetMaze();
		for (int32 K = 0; K < Z.W * Z.H * 2; ++K)
		{
			const TTMaze::Cell C(K / 2 % Z.W, K / 2 / Z.W);
			const TTMaze::Cell Next = TTMaze::Maze::Step(C, K % 2);
			if (!Z.InBounds(Next) || Z.IsOpen(C, K % 2) || C == Z.Entrance) continue;
			const FVector Me = M->CellWorld(C), You = M->CellWorld(Next);
			FHitResult Hit, Back;
			const FCollisionShape Body = FCollisionShape::MakeCapsule(40.f, 88.f);
			if (!S->World->LineTraceSingleByObjectType(Hit, Me, You, TT::StaticObjects(), Params) || !S->World->LineTraceSingleByObjectType(Back, You, Me, TT::StaticObjects(), Params) || !M->IsWall(Hit.GetComponent(), Hit.Item)
				|| FMath::Abs(Hit.Distance + Back.Distance + TTMaze::WallThickness - TTMaze::CellSize) > 3.0 || S->World->OverlapAnyTestByObjectType(Me, FQuat::Identity, TT::StaticObjects(), Body) || S->World->OverlapAnyTestByObjectType(You, FQuat::Identity, TT::StaticObjects(), Body) || Skip-- > 0) continue;
			N->Cell = C;
			N->Dir = K % 2;
			N->Me = Me;
			N->You = You;
			N->Wall = (Me + You) * 0.5;
			N->Way = (You - Me).GetSafeNormal();
			return true;
		}
		return false;
	};
	/** So many bullets of a weapon straight into a place, as a player fires them. */
	const auto Pound = [S, B](const FVector& From, const FVector& To, TTWeapons::Weapon Gun, int32 Count, double Share)
	{
		int32 Met = 0;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTBreachTest), false, S->Player());
		for (int32 K = 0; K < Count; ++K)
		{
			FHitResult Hit;
			const FVector Dir = (To - From).GetSafeNormal();
			if (TTGlass::Shot(S->World, Hit, From, To + Dir * 60.0, Params)) Met += B->Struck(Hit, Dir, Gun, TTWeapons::Spec(Gun).Damage, Share).bWall ? 1 : 0;
		}
		return Met;
	};

	// Every wall of all houses takes damage where a bullet meets it, from both sides; corners do not.
	{
		int32 Walls = 0, Wrong = 0, Corners = 0, WrongCorners = 0;
		FRandomStream Dice(11);
		for (int32 K = 0; K < H->Num(); ++K)
		{
			const TTHouse::House& Home = All[K];
			if (K % 40 == 0) H->Open(K);
			const int32 Built = H->GetFloorsBuilt(K);
			for (int32 Level = 0; Level < FMath::Min(Home.Floors, Built); ++Level) for (int32 Side = 0; Side < 2; ++Side) for (const int32 Sign : {-1, 1}) for (const bool bInside : {false, true}) for (int32 Try = 0; Try < 3; ++Try)
			{
				const TTHouse::House Part = TTHouse::PartOf(Home, Level);
				const double Half = (Side ? Part.SizeY : Part.SizeX) * 0.5, Wide = (Side ? Part.SizeX : Part.SizeY) * 0.5, Edge = Wide - TTBreach::Pillar;
				const bool bCorner = Try == 2;
				const double Along = bCorner ? (Dice.FRand() < 0.5f ? -1.0 : 1.0) * Dice.FRandRange(Edge + 2.0, Wide - 32.0) : Dice.FRandRange(-Edge + 1.0, Edge - 1.0), Up = Dice.FRandRange(12.0, TTHouse::Ceiling - 1.0), Z = TTLogic::SidewalkHeight + Level * TTHouse::Storey + Up;
				const auto At = [&](double Off) { return FVector(Home.At.X + (Side ? Along : Sign * (Half + Off)), Home.At.Y + (Side ? Sign * (Half + Off) : Along), Z); };
				FHitResult Hit;
				const FVector From = At(bInside ? -TTHouse::Wall - 18.0 : 18.0), To = At(bInside ? -TTHouse::Wall + 3.0 : -3.0);
				if (!TTGlass::Trace(S->World, Hit, From, To, TT::StaticObjects(), Params) || !S->GM->City->IsFront(Hit.GetComponent())) continue; // glass, a door, or a thing before it
				const bool bWall = B->Struck(Hit, (To - From).GetSafeNormal(), TTWeapons::Weapon::Pistol, 0.001).bWall;
				(bCorner ? Corners : Walls) += 1;
				(bCorner ? WrongCorners : Wrong) += bWall == bCorner;
				if (bWall == bCorner && Wrong + WrongCorners < 12) UE_LOG(LogTemp, Display, TEXT("PLAYTEST wall: house %d style %d floor %d of %d side %d %d along %.0f of %.0f up %.0f inside %d: %d"), K, Home.Style, Level, Home.Floors, Side, Sign, Along, Wide, Up, bInside, bWall);
			}
		}
		S->Check(TEXT("the walls of all houses can be damaged, from both sides"), Walls > 1500 && Wrong == 0, FString::Printf(TEXT("%d places, %d wrong"), Walls, Wrong));
		S->Check(TEXT("their corners can not"), Corners > 500 && WrongCorners == 0, FString::Printf(TEXT("%d places, %d wrong"), Corners, WrongCorners));
		S->Check(TEXT("a scratch makes no hole"), B->CountHurt() > 1000 && B->CountHoles() == 0, FString::Printf(TEXT("%d panels, %d holes"), B->CountHurt(), B->CountHoles()));
		H->Clear();
		S->Check(TEXT("a new game has new walls"), B->CountHurt() == 0, FString::FromInt(B->CountHurt()));
	}

	// The maze on every tier: all of its walls, and how long they last.
	for (int32 Tier = 0; Tier < TTStory::TierCount; ++Tier)
	{
		Do(TEXT("maze"), 2.5f, [=]()
		{
			S->GM->Story->GetProfile()->Level = static_cast<uint8>(Tier * TTStory::StepsPerTier);
			S->GM->RestartVault();
			Still();
		}, [=]()
		{
			Still();
			int32 Walls = 0, Wrong = 0, Ways = 0, Outer = 0;
			const TTMaze::Maze& Z = M->GetMaze();
			for (int32 J = 0; J < Z.H; ++J) for (int32 I = 0; I < Z.W; ++I) for (int32 D = 0; D < 4; ++D)
			{
				const TTMaze::Cell C(I, J);
				const FVector From = M->CellWorld(C) + FVector(0, 0, 215), Dir = TT::ToVector(TTLogic::DirVec(D));
				const FVector Across(-Dir.Y, Dir.X, 0.0);
				FHitResult Hit;
				const bool bHit = S->World->LineTraceSingleByObjectType(Hit, From + Across * 70.0, From + Across * 70.0 + Dir * 200.0, TT::StaticObjects(), Params) && M->IsWall(Hit.GetComponent(), Hit.Item);
				if (Z.IsOpen(C, D)) { Ways += 1; Wrong += bHit; continue; }
				const bool bWall = bHit && B->Struck(Hit, Dir, TTWeapons::Weapon::Pistol, 0.001).bWall;
				Walls += 1;
				Outer += !Z.InBounds(TTMaze::Maze::Step(C, D));
				Wrong += !bWall;
			}
			S->Check(TEXT("all walls of the maze can be damaged"), Walls > 30 && Ways > 20 && Outer > 10 && Wrong == 0, FString::Printf(TEXT("tier %d: %d walls, %d of them around it, %d ways, %d wrong"), Tier, Walls, Outer, Ways, Wrong));
			const bool bFound = FindWall(0);
			S->Check(TEXT("there is a wall to break"), bFound, FString());
			if (!bFound) return;
			// Pistol, SMG, shotgun, rifle: shots until one panel falls.
			FString Text;
			int32 Needs[4] = {};
			for (int32 G = 0; G < 4; ++G)
			{
				B->MendMaze();
				const TTWeapons::Weapon Gun = static_cast<TTWeapons::Weapon>(G);
				const FVector Eye = N->Me + FVector(0, 0, 40);
				while (B->CountHoles() == 0 && Needs[G] < 500 && Pound(Eye, Eye + N->Way * (TTMaze::CellSize * 0.5), Gun, TTWeapons::Spec(Gun).Pellets, 1.0) > 0) ++Needs[G];
				Text += FString::Printf(TEXT(" %hs %d"), TTWeapons::Spec(Gun).Name, Needs[G]);
			}
			S->Check(TEXT("shotgun and rifle open a wall much faster than pistol and SMG"), Needs[2] >= 1 && Needs[2] <= 5 && Needs[3] <= 16 && Needs[0] >= Needs[3] * 3 && Needs[1] >= Needs[3] * 3 && B->CountHoles() == 1, FString::Printf(TEXT("tier %d:%s"), Tier, *Text));
			B->MendMaze();
			S->Teleport(N->Me - N->Way * 40.0, static_cast<float>(N->Way.Rotation().Yaw) + 20.f);
		});
		Shot(FString::Printf(TEXT("m%d_whole.png"), Tier));
		Do(TEXT("cracks"), 0.5f, [=]()
		{
			const FVector Along(-N->Way.Y, N->Way.X, 0.0);
			const double Full = TTBreach::MazeHealth(Tier, false);
			for (const double Z : {-40.0, 90.0}) for (const int32 Q : {0, 1})
			{
				const FVector Eye = N->Me + Along * (Q ? 126.0 : 0.0) + FVector(0, 0, Z);
				const int32 Count = FMath::CeilToInt32(Full * (Q ? 0.4 : 0.75) / (36.0 * TTBreach::WallShare(TTWeapons::Weapon::Rifle)));
				Pound(Eye, Eye + N->Way * (TTMaze::CellSize * 0.5), TTWeapons::Weapon::Rifle, Count, 1.0);
			}
		}, [=]() { S->Check(TEXT("cracks show how it is"), B->CountRuins() >= 8 && B->CountHoles() == 0, FString::Printf(TEXT("%d pieces"), B->CountRuins())); });
		Shot(FString::Printf(TEXT("m%d_cracks.png"), Tier));
		Do(TEXT("rocket"), 0.12f, [=]() { B->Blast(TTWeapons::Weapon::Bazooka, N->Wall - N->Way * 24.0); N->Stones = S->GM->Effects->GetStones(); }, nullptr);
		Shot(FString::Printf(TEXT("m%d_fall.png"), Tier));
		Do(TEXT("rocket"), 1.6f, nullptr, [=]()
		{
			S->Check(TEXT("a rocket makes a hole at once"), B->CountHoles() >= 2 && B->GetLeft(N->Wall) <= 0.0 && B->GetLeft(N->Wall + FVector(0, 0, 90)) <= 0.0 && N->Stones > 10, FString::Printf(TEXT("tier %d: %d panels, %d stones, %d pieces"), Tier, B->CountHoles(), N->Stones, B->CountRuins()));
			S->Check(TEXT("one looks and shoots through it"), !S->World->LineTraceTestByObjectType(N->Me, N->You, TT::StaticObjects(), Params), FString());
			S->Check(TEXT("it is a way now"), M->GetMaze().IsOpen(N->Cell, N->Dir), FString());
		});
		Shot(FString::Printf(TEXT("m%d_hole.png"), Tier));
		Do(TEXT("through"), 1.5f, [=]() { S->Teleport(N->Me, static_cast<float>(N->Way.Rotation().Yaw)); S->Key(EKeys::W, IE_Pressed); }, [=]()
		{
			S->Key(EKeys::W, IE_Released);
			const double Gone = FVector::DotProduct(S->Player()->GetActorLocation() - N->Wall, N->Way);
			S->Check(TEXT("one walks through it"), Gone > 60.0, FString::Printf(TEXT("%.0f cm behind the wall"), Gone));
		});
		Shot(FString::Printf(TEXT("m%d_behind.png"), Tier));
		Do(TEXT("rewind"), 0.3f, [=]() { M->ResetRun(); Still(); }, [=]()
		{
			S->Check(TEXT("time rewinds: the wall stands again"), B->CountHoles() == 0 && B->CountRuins() == 0 && !M->GetMaze().IsOpen(N->Cell, N->Dir) && S->World->LineTraceTestByObjectType(N->Me, N->You, TT::StaticObjects(), Params), FString::Printf(TEXT("%d pieces"), B->CountRuins()));
		});
	}

	// With the keys, on the second tier: the shotgun, a machine that comes through, and the rifle.
	Do(TEXT("shotgun"), 2.5f, [=]()
	{
		S->GM->Story->GetProfile()->Level = static_cast<uint8>(TTStory::StepsPerTier);
		S->GM->RestartVault();
	}, [=]()
	{
		Still();
		S->Check(TEXT("there is another wall"), FindWall(1), FString());
		S->Player()->GiveAmmo(TTWeapons::Weapon::Shotgun, 18);
		S->Player()->GiveAmmo(TTWeapons::Weapon::Rifle, 50);
		S->Teleport(N->Me, static_cast<float>(N->Way.Rotation().Yaw));
		Tap(EKeys::Three);
		S->Key(EKeys::RightMouseButton, IE_Pressed);
	});
	for (int32 Row = 0; Row < 2; ++Row)
	{
		AimAt([N, Row]() { return N->Wall + FVector(0, 0, Row ? 100.0 : -45.0); });
		for (int32 K = 0; K < 6; ++K) Do(TEXT("fire"), 0.95f, [=]() { if (B->CountHoles() < Row + 1) { ++N->Shots; Tap(EKeys::LeftMouseButton); } }, nullptr);
		Shot(FString::Printf(TEXT("k_shotgun%d.png"), Row));
	}
	Do(TEXT("fire"), 0.4f, nullptr, [=]()
	{
		S->Check(TEXT("some shots with the shotgun make a way through a brick wall"), B->CountHoles() >= 2 && M->GetMaze().IsOpen(N->Cell, N->Dir) && N->Shots <= 10, FString::Printf(TEXT("%d shots, %d holes"), N->Shots, B->CountHoles()));
		// A machine from the other side.
		// One with a knife if there is one: those with guns stand still as soon as they see somebody, and that is in the hole.
		for (TActorIterator<ATTRobber> It(S->World); It; ++It) if (!It->IsDead() && (!N->Bot.IsValid() || It->GetType() == TTWeapons::RobberType::Rusher)) N->Bot = *It;
		S->Check(TEXT("there is a machine"), N->Bot.IsValid(), FString());
		if (!N->Bot.IsValid()) return;
		TArray<FVector> Points;
		B->AddGap(N->Cell, TTMaze::Maze::Step(N->Cell, N->Dir), 0.0, Points);
		N->Bot->SetActorLocation(N->You, false, nullptr, ETeleportType::TeleportPhysics);
		N->Bot->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		N->Bot->SetActorTickEnabled(true);
		// In the corner, where one does not see it through the hole.
		S->Teleport(N->Me + N->Way * 140.0 - FVector(-N->Way.Y, N->Way.X, 0.0) * 145.0, static_cast<float>(N->Way.Rotation().Yaw));
		N->Bot->Alert(S->Player()->GetActorLocation(), false);
		N->Left = 1.0e6;
	});
	for (int32 K = 0; K < 24; ++K) Do(TEXT("machine"), 0.25f, nullptr, [=]() { if (N->Bot.IsValid()) N->Left = FMath::Min(N->Left, FVector::DotProduct(N->Bot->GetActorLocation() - N->Wall, N->Way)); });
	Shot(TEXT("k_machine.png"));
	Do(TEXT("machine"), 0.1f, nullptr, [=]()
	{
		// A wall that stands keeps a machine more than half its thickness and the width of a body away.
		const bool bKnife = N->Bot.IsValid() && N->Bot->GetType() == TTWeapons::RobberType::Rusher;
		S->Check(TEXT("a machine comes through the hole"), N->Left < (bKnife ? -10.0 : TTMaze::WallThickness * 0.5), FString::Printf(TEXT("up to %.0f cm before the wall, kind %d"), N->Left, N->Bot.IsValid() ? static_cast<int32>(N->Bot->GetType()) : -1));
		if (N->Bot.IsValid()) { N->Bot->SetActorTickEnabled(false); N->Bot->SetActorLocation(N->Bot->GetActorLocation() + FVector(0, 0, 3000), false, nullptr, ETeleportType::TeleportPhysics); N->Bot->GetCharacterMovement()->DisableMovement(); }
		B->MendMaze();
		S->Teleport(N->Me, static_cast<float>(N->Way.Rotation().Yaw));
		N->One = Stand(N->You + N->Way * 20.0);
	});
	for (int32 Turn = 0; Turn < 2; ++Turn)
	{
		Do(TEXT("behind the wall"), 1.0f, [=]() { Tap(Turn ? EKeys::Four : EKeys::One); }, nullptr);
		AimAt([N]() { return N->One.IsValid() ? N->One->GetActorLocation() + FVector(0, 0, 20) : N->You; });
		Do(TEXT("behind the wall"), 0.35f, [=]() { N->Health = N->One.IsValid() ? N->One->GetHealth() : 0.f; Tap(EKeys::LeftMouseButton); }, [=]()
		{
			const float Now = N->One.IsValid() ? N->One->GetHealth() : 0.f;
			const double Goes = 36.0 * TTBreach::Pierce(TTWeapons::Weapon::Rifle) * TTBreach::MazeSoft(1);
			S->Check(Turn ? TEXT("a rifle bullet goes through the wall and hits who is behind it, weaker") : TEXT("a pistol bullet stays in the wall"), Turn ? Now < N->Health && N->Health - Now < 36.f * 2.5f && Now > 0.f : Now == N->Health, FString::Printf(TEXT("%.0f of %.0f, %.1f go through"), Now, N->Health, Goes));
		});
		Shot(Turn ? TEXT("k_rifle.png") : TEXT("k_pistol.png"));
	}
	Do(TEXT("others"), 0.2f, [=]()
	{
		if (N->One.IsValid()) N->One->Destroy();
		S->Key(EKeys::RightMouseButton, IE_Released);
		B->MendMaze();
		const FVector Eye = N->Me + FVector(0, 0, 40);
		Pound(Eye, Eye + N->Way * (TTMaze::CellSize * 0.5), TTWeapons::Weapon::Rifle, 3, 1.0);
		const double Mine = 1.0 - B->GetLeft(Eye + N->Way * (TTMaze::CellSize * 0.5));
		B->MendMaze();
		Pound(Eye, Eye + N->Way * (TTMaze::CellSize * 0.5), TTWeapons::Weapon::Rifle, 3, TTBreach::Others);
		const double Theirs = 1.0 - B->GetLeft(Eye + N->Way * (TTMaze::CellSize * 0.5));
		S->Check(TEXT("the shots of others wear a wall slowly"), Theirs > 0.0 && FMath::IsNearlyEqual(Theirs / Mine, TTBreach::Others, 0.01), FString::Printf(TEXT("%.2f and %.2f"), Mine, Theirs));
		B->MendMaze();
	}, nullptr);

	// Fronts of houses, one of each style: a wall with room on both sides.
	for (int32 Style = 0; Style < 4; ++Style)
	{
		Do(TEXT("front"), 1.6f, [=]()
		{
			S->GM->Wanted->Clear(false);
			N->House = INDEX_NONE;
			for (int32 K = 0; K < H->Num() && N->House == INDEX_NONE; ++K)
			{
				const TTHouse::House& Home = All[K];
				if (Home.Style != Style) continue;
				for (int32 Side = 0; Side < 2 && N->House == INDEX_NONE; ++Side) for (const int32 Sign : {-1, 1}) for (int32 Column = 1; Column + 1 < TTBreach::ColumnsOf(Side ? Home.SizeX : Home.SizeY) && N->House == INDEX_NONE; ++Column)
				{
					if (!TTHouse::ToStreet(Home, Side, Sign)) continue;
					TTBreach::Panel Q;
					Q.Column = Column;
					Q.Row = 0;
					const TTBreach::Rect R = TTBreach::HouseRect(Side ? Home.SizeX : Home.SizeY, Q);
					const double Half = (Side ? Home.SizeY : Home.SizeX) * 0.5;
					double Along = 1.0e6; // between two windows
					for (double A = R.A0 + 12.0; A < R.A1 - 12.0; A += 3.0) if (FMath::Abs(A - (R.A0 + R.A1) * 0.5) < FMath::Abs(Along - (R.A0 + R.A1) * 0.5) && TTHouse::PaneAt(Home, 0, Side, A, 68.0) < 0 && TTHouse::PaneAt(Home, 0, Side, A, 178.0) < 0) Along = A;
					if (Along > 1.0e5) continue;
					const auto At = [&](double Off, double Z) { return FVector(Home.At.X + (Side ? Along : Sign * (Half + Off)), Home.At.Y + (Side ? Sign * (Half + Off) : Along), Z); };
					bool bDoor = false;
					for (const TTHouse::Door& D : TTHouse::Doors(Home)) bDoor |= FVector::Dist2D(TT::ToVector(D.At), At(0.0, 0.0)) < 260.0;
					FHitResult Hit;
					const FCollisionShape Body = FCollisionShape::MakeCapsule(40.f, 88.f);
					bool bFree = !bDoor && TTGlass::Trace(S->World, Hit, At(150.0, 60.0), At(-10.0, 60.0), TT::StaticObjects(), Params) && S->GM->City->IsFront(Hit.GetComponent());
					for (const double Off : {420.0, 250.0, 90.0, -100.0, -190.0}) bFree = bFree && !S->World->OverlapAnyTestByObjectType(At(Off, 120.0), FQuat::Identity, TT::StaticObjects(), Body);
					if (!bFree) continue;
					N->House = K;
					N->Me = At(420.0, 118.0);
					N->Wall = At(-TTHouse::Wall * 0.5, 118.0);
					N->You = At(-190.0, 118.0);
					N->Way = (N->You - N->Me).GetSafeNormal();
				}
			}
			S->Check(TEXT("there is a front to break"), N->House != INDEX_NONE, FString::Printf(TEXT("style %d: house %d"), Style, N->House));
			S->Teleport(N->Me, static_cast<float>(N->Way.Rotation().Yaw) + 18.f);
			for (int32 K = 0; K < 2; ++K)
			{
				const FVector Eye = N->Me + FVector(0, 0, K ? 60.0 : -50.0);
				Pound(Eye, Eye + N->Way * 420.0, TTWeapons::Weapon::Rifle, FMath::CeilToInt32(TTBreach::HouseHealth(Style) * (K ? 0.4 : 0.75) / (36.0 * TTBreach::WallShare(TTWeapons::Weapon::Rifle))), 1.0);
			}
		}, nullptr);
		Shot(FString::Printf(TEXT("h%d_cracks.png"), Style));
		Do(TEXT("front"), 0.12f, [=]() { ATTBlast::Launch(S->Player(), TTWeapons::Weapon::Bazooka, N->Me + N->Way * 60.0 + FVector(0, 0, 10), N->Way); }, nullptr);
		for (int32 K = 0; K < 4; ++K) Shot(FString::Printf(TEXT("h%d_fall%d.png"), Style, K));
		Do(TEXT("front"), 1.6f, nullptr, [=]()
		{
			S->Check(TEXT("a rocket opens the front of a house"), B->CountHoles() >= 2 && !TTGlass::Trace(S->World, *MakeUnique<FHitResult>(), N->Me, N->You, TT::StaticObjects(), Params), FString::Printf(TEXT("style %d: %d panels, %d windows, %d pieces"), Style, B->CountHoles(), H->GetBroken(), B->CountRuins()));
		});
		Shot(FString::Printf(TEXT("h%d_hole.png"), Style));
		Do(TEXT("front"), 1.6f, [=]() { S->Teleport(N->Me + N->Way * 60.0, static_cast<float>(N->Way.Rotation().Yaw)); S->Key(EKeys::W, IE_Pressed); }, [=]()
		{
			S->Key(EKeys::W, IE_Released);
			S->Check(TEXT("one walks into the house through the hole"), H->At(S->Player()->GetActorLocation()) == N->House, FString::Printf(TEXT("%.0f cm behind the wall"), FVector::DotProduct(S->Player()->GetActorLocation() - N->Wall, N->Way)));
			S->World->GetFirstPlayerController()->SetControlRotation(FRotator(-4.f, static_cast<float>((-N->Way).Rotation().Yaw), 0.f));
		});
		Do(TEXT("front"), 0.6f, nullptr, nullptr);
		Shot(FString::Printf(TEXT("h%d_inside.png"), Style));
	}
	Do(TEXT("away"), 10.5f, [=]() { N->Before = B->CountHoles(); S->Teleport(FVector(-(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 300.0), -29000.0, 120.0), 90.f); }, [=]()
	{
		S->Check(TEXT("far away the houses are whole again"), N->Before >= 4 && B->CountHoles() == 0 && B->CountRuins() == 0 && H->GetBroken() == 0, FString::Printf(TEXT("%d panels were open, %d are, %d windows"), N->Before, B->CountHoles(), H->GetBroken()));
	});

	// High up in a tower: the rooms are built before the wall falls, and it closes when they go.
	Do(TEXT("high up"), 0.6f, [=]()
	{
		H->Clear();
		for (int32 K = 0; K < H->Num() && N->High == INDEX_NONE; ++K) if (All[K].Floors >= 7 && H->GetFloorsBuilt(K) < 5) N->High = K;
		if (N->High == INDEX_NONE) return;
		const TTHouse::House Part = TTHouse::PartOf(All[N->High], 4);
		N->Wall = FVector(All[N->High].At.X + Part.SizeX * 0.5, All[N->High].At.Y + 70.0, TTLogic::SidewalkHeight + 4 * TTHouse::Storey + 150.0);
		N->Way = FVector(-1, 0, 0);
		S->Teleport(FVector(N->Wall.X + 900.0, N->Wall.Y, 120.0), 180.f);
		B->Blast(TTWeapons::Weapon::Bazooka, N->Wall + FVector(30, 0, 0));
		N->Before = B->CountHoles();
	}, nullptr);
	Do(TEXT("high up"), 2.5f, nullptr, [=]()
	{
		S->Check(TEXT("high up a wall falls when the rooms behind it are there"), N->High != INDEX_NONE && N->Before == 0 && B->CountHoles() > 0 && H->GetFloorsBuilt(N->High) > 4, FString::Printf(TEXT("house %d: %d at first, %d then, %d floors"), N->High, N->Before, B->CountHoles(), N->High == INDEX_NONE ? 0 : H->GetFloorsBuilt(N->High)));
	});
	Do(TEXT("high up"), 3.f, [=]()
	{
		// The same from the street, only for the picture.
		for (int32 Side = 0; Side < 2; ++Side) for (const int32 Sign : {-1, 1})
		{
			const TTHouse::House& Home = All[N->High];
			if (!TTHouse::ToStreet(Home, Side, Sign)) continue;
			const TTHouse::House Part = TTHouse::PartOf(Home, 4);
			const double Half = (Side ? Part.SizeY : Part.SizeX) * 0.5;
			const auto At = [&](double Off, double Z) { return FVector(Home.At.X + (Side ? 70.0 : Sign * (Half + Off)), Home.At.Y + (Side ? Sign * (Half + Off) : 70.0), Z); };
			N->Wall = At(0.0, TTLogic::SidewalkHeight + 4 * TTHouse::Storey + 150.0);
			S->Teleport(At(1500.0, 120.0), 0.f);
			B->Blast(TTWeapons::Weapon::Bazooka, At(30.0, N->Wall.Z));
			return;
		}
	}, [=]() { S->World->GetFirstPlayerController()->SetControlRotation((N->Wall - S->Player()->GetActorLocation()).Rotation()); });
	Do(TEXT("high up"), 0.5f, nullptr, nullptr);
	Shot(TEXT("t_high.png"));
	Do(TEXT("high up"), 0.6f, [=]()
	{
		// Two other tall houses take the place of its floors.
		for (int32 K = 0, Count = 0; K < H->Num() && Count < 2; ++K) if (K != N->High && All[K].Floors >= 7) { H->Open(K); ++Count; }
	}, [=]() { S->Check(TEXT("no hole leads into a house without floors"), H->GetFloorsBuilt(N->High) == ATTCityGenerator::AlwaysBuilt && B->CountLost() == 0, FString::Printf(TEXT("%d floors, %d holes, %d lost"), H->GetFloorsBuilt(N->High), B->CountHoles(), B->CountLost())); });
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---- up to the roofs, out of the windows, and monsters in the houses -------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTRoofTest, "TimeTorch.Roofs.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTRoofTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTHouses* H = S->GM->Houses;
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name, true, false); }, 0.4f, nullptr});
	};
	const auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	const auto StandAt = [](int32 Level) { return ATTCityGenerator::RoomFloor + Level * TTHouse::Storey + 96.0; };
	struct FNotes
	{
		int32 House = INDEX_NONE, Rounds = 0, Highest = 0, Inside = 0, Broken = 0;
		float Health = 0.f, Least = 0.f;
		double Top = 0.0;
		bool bLeapt = false, bBegan = false, bEnded = false;
		TTHouse::Home::Window Window;
		TWeakObjectPtr<ATTHumanBase> One;
		TWeakObjectPtr<ATTRobber> Monster;
		TSet<int32> Floors;
		int32 Visits = 0, Most = 0;
	};
	TSharedPtr<FNotes> N = MakeShared<FNotes>();

	// Every roof: the flight to it is free, it carries at its places, and it is closed beside the hut.
	{
		int32 Blocked = 0, Full = 0, Holes = 0, Spots = 0, Open = 0, Shut = 0;
		const FCollisionShape Body = FCollisionShape::MakeCapsule(34.f, 84.f);
		for (int32 K = 0; K < H->Num(); ++K)
		{
			H->Open(K);
			const int32 Top = All[K].Floors;
			const double Z = ATTCityGenerator::RoomFloor + Top * TTHouse::Storey;
			const TTHouse::Flight Up = TTHouse::StairsOf(All[K], Top - 1);
			for (int32 Step = -1; Step <= 11; ++Step)
			{
				const TTLogic::Vec2 At = Up.At + Up.Front() * (TTHouse::Flight::HalfLong * (1.0 - Step * 0.2));
				const FVector There = TT::ToVector(At, Z - TTHouse::Storey + Up.Rise(At) + 84.0 + 32.0);
				if (S->World->OverlapAnyTestByObjectType(There, FQuat::Identity, TT::StaticObjects(), Body))
				{
					++Blocked;
					TArray<FOverlapResult> By;
					S->World->OverlapMultiByObjectType(By, There, FQuat::Identity, TT::StaticObjects(), Body);
					if (Blocked < 12) UE_LOG(LogTemp, Display, TEXT("PLAYTEST blocked: house %d style %d of %d floors, step %d, %s"), K, All[K].Style, Top, Step, By.Num() ? *GetNameSafe(By[0].GetComponent()) : TEXT("-"));
				}
			}
			FHitResult Hit;
			for (const TTLogic::Vec2& At : H->HomeOf(K).On(Top).Lie)
			{
				++Spots;
				if (S->World->OverlapAnyTestByObjectType(TT::ToVector(At, Z + 92.0), FQuat::Identity, TT::StaticObjects(), Body))
				{
					++Full;
					TArray<FOverlapResult> By;
					S->World->OverlapMultiByObjectType(By, TT::ToVector(At, Z + 92.0), FQuat::Identity, TT::StaticObjects(), Body);
					if (Full < 12) UE_LOG(LogTemp, Display, TEXT("PLAYTEST full: house %d style %d of %d floors, %s"), K, All[K].Style, Top, By.Num() ? *GetNameSafe(By[0].GetComponent()) : TEXT("-"));
				}
				if (!S->World->LineTraceSingleByObjectType(Hit, TT::ToVector(At, Z + 60.0), TT::ToVector(At, Z - 60.0), TT::StaticObjects()) || FMath::Abs(Hit.ImpactPoint.Z - Z) > 4.0)
				{
					++Holes;
					if (Holes < 12) UE_LOG(LogTemp, Display, TEXT("PLAYTEST hole: house %d style %d, the roof lies %.1f too high"), K, All[K].Style, Hit.bBlockingHit ? Hit.ImpactPoint.Z - Z : -999.0);
				}
			}
			// The rim keeps feet on the roof, but nobody has to stop who jumps over it.
			const TTHouse::House Part = TTHouse::PartOf(All[K], Top);
			for (const FVector& Out : {FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0), FVector(0, -1, 0)})
			{
				const FVector Edge = TT::ToVector(All[K].At, Z + 40.0) + FVector(Out.X * (Part.SizeX * 0.5 - 40.0), Out.Y * (Part.SizeY * 0.5 - 40.0), 0.0);
				Open += !S->World->LineTraceSingleByObjectType(Hit, Edge, Edge + Out * 80.0, TT::StaticObjects());
				const FVector Eye = Edge + FVector(0, 0, 90);
				const FString By = S->World->LineTraceSingleByObjectType(Hit, Eye, Eye + Out * 80.0, TT::StaticObjects()) ? GetNameSafe(Hit.GetComponent()) : FString();
				const bool bHut = Algo::AnyOf(TTHouse::Hut(All[K]), [&Eye](const TTHouse::Box& B) { return Eye.X > B.X0 - 90.0 && Eye.X < B.X1 + 90.0 && Eye.Y > B.Y0 - 90.0 && Eye.Y < B.Y1 + 90.0; });
				if (!By.IsEmpty() && !bHut && !By.Contains(TEXT("Blocker")) && !By.Contains(TEXT("Billboard")) && Shut++ < 6) // the house over the stairs and a billboard are meant to be in the way
				{
					UE_LOG(LogTemp, Display, TEXT("PLAYTEST shut: house %d style %d of %d floors, %s at %.0f above the roof"), K, All[K].Style, Top, *By, Hit.ImpactPoint.Z - Z);
				}
			}
		}
		S->Check(TEXT("nothing stands on the way to the roofs"), Blocked == 0, FString::FromInt(Blocked));
		S->Check(TEXT("nothing stands on the places of the roofs"), Full == 0 && Spots >= H->Num() * 2, FString::Printf(TEXT("%d of %d"), Full, Spots));
		S->Check(TEXT("every roof carries"), Holes == 0, FString::FromInt(Holes));
		S->Check(TEXT("every roof has a rim that one can look over"), Open == 0 && Shut == 0, FString::Printf(TEXT("%d open, %d shut"), Open, Shut));
	}

	// The nearest house of six to ten floors with a window to a street on each of the lower floors.
	const auto WindowOf = [=](int32 K, int32 Level, TTHouse::Home::Window& Out)
	{
		for (const TTHouse::Home::Window& W : H->HomeOf(K).WindowsOn(Level))
		{
			const TTHouse::Leap Leap = H->HomeOf(K).LeapAt(W.In, Level * TTHouse::Storey, W.Side ? TTLogic::Vec2(0.0, W.Sign) : TTLogic::Vec2(W.Sign, 0.0));
			if (W.bOut && Leap.bGo && TTHouse::ToStreet(All[K], W.Side, W.Sign)) { Out = W; return true; }
		}
		return false;
	};
	double Least = 1e12;
	for (int32 K = 0; K < H->Num(); ++K)
	{
		const double Away = FVector::Dist2D(TT::ToVector(All[K].At), S->Player()->GetActorLocation());
		bool bGood = Away < Least && All[K].Floors >= 6 && All[K].Floors <= 10;
		for (int32 Level = 0; Level < 5 && bGood; ++Level) bGood = WindowOf(K, Level, N->Window);
		if (bGood) { Least = Away; N->House = K; }
	}
	S->Check(TEXT("there is a house with windows to the street"), N->House != INDEX_NONE, FString::FromInt(N->House));
	if (N->House == INDEX_NONE) return true;
	const int32 Top = All[N->House].Floors;

	// On foot from the last floor to the roof.
	Do(TEXT("on the last floor"), 1.f, [=]() { H->Open(N->House); S->Teleport(TT::ToVector(H->HomeOf(N->House).On(Top - 1).Lie[0], StandAt(Top - 1)), 0.f); }, nullptr);
	S->Steps.Add({TEXT("go"), [=]() { S->Key(EKeys::W, IE_Pressed); }, 0.05f, nullptr});
	for (int32 K = 0; K < 140; ++K)
	{
		S->Steps.Add({TEXT("climb"), [=]()
		{
			const FVector At = S->Player()->GetActorLocation(), Aim = TT::ToVector(H->HomeOf(N->House).On(Top).Lie[0], StandAt(Top));
			if (N->Rounds || (FVector::Dist2D(At, Aim) < 80.0 && FMath::Abs(At.Z - Aim.Z) < 40.0)) { if (!N->Rounds) { N->Rounds = K + 1; S->Key(EKeys::W, IE_Released); } return; }
			S->World->GetFirstPlayerController()->SetControlRotation(FRotator(-8.f, static_cast<float>((H->Way(At, Aim) - At).Rotation().Yaw), 0.f));
		}, 0.08f, nullptr});
	}
	Do(TEXT("on the roof"), 0.5f, nullptr, [=]()
	{
		S->Key(EKeys::W, IE_Released);
		const FVector At = S->Player()->GetActorLocation();
		S->Check(TEXT("the player walked up to the roof"), N->Rounds > 0 && H->LevelAt(N->House, At) == Top && FMath::Abs(ATTHouses::AboveGround(At.Z) - Top * TTHouse::Storey) < 8.0, FString::Printf(TEXT("level %d of %d after %.0f s, %s"), H->LevelAt(N->House, At), Top, N->Rounds * 0.08, *At.ToCompactString()));
		int32 Things = 0;
		for (int32 K = TTHouse::FirstSpot(Top); K < TTHouse::SpotsIn(All[N->House]); ++K) Things += H->GetThing(N->House, K) != nullptr;
		S->Check(TEXT("the roof has its places"), TTHouse::SpotsIn(All[N->House]) > TTHouse::FirstSpot(Top), FString::Printf(TEXT("%d things lie there"), Things));
	});
	Shot(TEXT("r_roof.png"));

	// Out of the windows of five floors, with the key only: what it costs grows with every floor.
	for (int32 Level = 0; Level < 5; ++Level)
	{
		Do(TEXT("at a window"), 0.5f, [=]()
		{
			S->GM->Wanted->Clear(false);
			S->Player()->SetCanBeDamaged(false);
			S->Player()->Heal(1000.f);
			H->Clear();
			H->Open(N->House);
			WindowOf(N->House, Level, N->Window);
			const FVector Out = N->Window.Side ? FVector(0, N->Window.Sign, 0) : FVector(N->Window.Sign, 0, 0);
			S->Teleport(TT::ToVector(N->Window.In, StandAt(Level)), static_cast<float>(Out.Rotation().Yaw));
		}, nullptr);
		if (Level == 2) Shot(TEXT("r_window.png"));
		Do(TEXT("jump"), 0.3f, [=]()
		{
			S->Player()->SetCanBeDamaged(true);
			N->Health = S->Player()->GetHealth() / S->Player()->GetMaxHealth();
			const FString Hint = S->Player()->GetLeapHint();
			S->Check(TEXT("the screen says what a jump does"), Hint == (Level > 4 ? TEXT("Too high to jump out") : Level > 2 ? TEXT("") : Level ? TEXT("Jump out: the fall will hurt") : TEXT("Jump out of the window")), Hint);
			Tap(EKeys::SpaceBar);
		}, [=]() { N->bLeapt = S->Player()->IsLeaping(); });
		if (Level == 2) Shot(TEXT("r_leap.png"));
		Do(TEXT("down"), 2.4f, nullptr, [=]()
		{
			const FVector At = S->Player()->GetActorLocation();
			const float Now = S->Player()->GetHealth() / S->Player()->GetMaxHealth(), Lost = N->Health - Now;
			const double Drop = Level * TTHouse::Storey + 20.0;
			const double Low = Level ? TTHouse::FallShare(Drop) - 0.02 : -0.01, High = Level ? TTHouse::FallShare(Drop + 130.0) + 0.02 : 0.01;
			S->Check(*FString::Printf(TEXT("out of a window of floor %d into the street"), Level + 1), N->bLeapt && H->At(At) == INDEX_NONE && At.Z < 160.0 && S->Player()->GetCharacterMovement()->IsMovingOnGround(), At.ToCompactString());
			S->Check(TEXT("a deep fall ends with a heavy landing"), S->GM->Effects->WasPlayed(TEXT("S_LandHard")) == (Lost > 0.001f), FString::Printf(TEXT("%.3f"), Lost));
			S->GM->Effects->Forget();
			S->Check(TEXT("the glass is broken"), H->GetBroken() >= 1, FString::FromInt(H->GetBroken()));
			S->Check(TEXT("the fall costs what it should"), S->Player()->IsDead() == (Level > 4) && Lost >= Low && Lost <= High, FString::Printf(TEXT("%.2f, between %.2f and %.2f"), Lost, Low, High));
			S->Player()->SetCanBeDamaged(false);
		});
		if (Level == 1) Shot(TEXT("r_down.png"));
	}

	// Leaning out: the player sees and hits who stands right below, and can be hit there.
	const auto Stand = [S](UClass* Class, const FVector& Where) -> ATTHumanBase*
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTHumanBase* One = S->World->SpawnActor<ATTHumanBase>(Class, Where, FRotator::ZeroRotator, Params);
		One->SetActorTickEnabled(false);
		One->GetCharacterMovement()->DisableMovement();
		return One;
	};
	for (const int32 Level : {1, 3})
	{
		Do(TEXT("lean out"), 0.9f, [=]()
		{
			H->Open(N->House);
			WindowOf(N->House, Level, N->Window);
			const FVector Out = N->Window.Side ? FVector(0, N->Window.Sign, 0) : FVector(N->Window.Sign, 0, 0);
			S->Teleport(TT::ToVector(N->Window.In, StandAt(Level)), static_cast<float>(Out.Rotation().Yaw));
			N->One = Stand(ATTPoliceOfficer::StaticClass(), TT::ToVector(N->Window.In, StandAt(0)) + Out * 330.0);
			S->Player()->Heal(1000.f);
			Tap(EKeys::One);
		}, [=]()
		{
			S->Check(TEXT("nobody in the street sees who stands inside"), !TTGlass::Spots(N->One.Get(), S->Player()) || Level == 1, FString::Printf(TEXT("floor %d, leaning %d"), Level + 1, S->Player()->IsLeaning()));
		});
		Do(TEXT("lean out"), 0.9f, [=]() { S->Key(EKeys::RightMouseButton, IE_Pressed); }, [=]() { S->Check(TEXT("the player leans out"), S->Player()->IsLeaning(), S->World->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation().ToCompactString()); });
		for (int32 K = 0; K < 8; ++K) S->Steps.Add({TEXT("aim"), [=]()
		{
			APlayerController* PC = S->World->GetFirstPlayerController();
			if (N->One.IsValid()) PC->SetControlRotation((N->One->GetActorLocation() + FVector(0, 0, 25) - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
		}, 0.06f, nullptr});
		Shot(FString::Printf(TEXT("r_lean%d.png"), Level));
		Do(TEXT("fire"), 0.4f, [=]() { N->Health = N->One.IsValid() ? N->One->GetHealth() : 0.f; Tap(EKeys::LeftMouseButton); }, [=]()
		{
			const float Now = N->One.IsValid() ? N->One->GetHealth() : 0.f;
			S->Check(TEXT("a shot down from the window hits"), Now < N->Health, FString::Printf(TEXT("%.0f of %.0f from floor %d"), Now, N->Health, Level + 1));
		});
		Do(TEXT("be hit"), 0.1f, nullptr, [=]()
		{
			if (!N->One.IsValid()) return;
			const TTGlass::FAim Line = TTGlass::Aim(N->One.Get(), S->Player());
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(TTRoofTest), false, N->One.Get());
			TTGlass::Shot(S->World, Hit, Line.From, Line.From + (Line.To - Line.From).GetSafeNormal() * 4000.0, Params);
			S->Check(TEXT("who stands below sees the head and can hit it"), TTGlass::Spots(N->One.Get(), S->Player()) && Hit.GetActor() == S->Player(), FString::Printf(TEXT("%s at %s"), *GetNameSafe(Hit.GetActor()), *Hit.ImpactPoint.ToCompactString()));
			S->Key(EKeys::RightMouseButton, IE_Released);
			N->One->Destroy();
			S->GM->Wanted->Clear(false);
		});
	}
	// The same at the edge of the roof.
	Do(TEXT("over the edge"), 0.9f, [=]()
	{
		WindowOf(N->House, 0, N->Window);
		const TTHouse::House Part = TTHouse::PartOf(All[N->House], Top);
		const FVector Out = N->Window.Side ? FVector(0, N->Window.Sign, 0) : FVector(N->Window.Sign, 0, 0);
		// Where nothing stands at the rim.
		for (double Along = 0.0; Along < 900.0; Along += 60.0) for (const double Way : {1.0, -1.0})
		{
			const FVector At = TT::ToVector(All[N->House].At, StandAt(Top)) + Out * ((N->Window.Side ? Part.SizeY : Part.SizeX) * 0.5 - 95.0) + FVector(-Out.Y, Out.X, 0.0) * Along * Way;
			if (Along < (N->Window.Side ? Part.SizeX : Part.SizeY) * 0.5 - 120.0 && !S->World->OverlapAnyTestByObjectType(At + FVector(0, 0, 4), FQuat::Identity, TT::StaticObjects(), FCollisionShape::MakeCapsule(38.f, 88.f)))
			{
				S->Teleport(At, static_cast<float>(Out.Rotation().Yaw));
				Along = 1.0e6;
				break;
			}
		}
		S->Key(EKeys::RightMouseButton, IE_Pressed);
	}, [=]()
	{
		S->Check(TEXT("the player leans over the edge of the roof"), S->Player()->IsLeaning(), S->Player()->GetActorLocation().ToCompactString());
		S->World->GetFirstPlayerController()->SetControlRotation(FRotator(-55.f, S->World->GetFirstPlayerController()->GetControlRotation().Yaw, 0.f));
	});
	Do(TEXT("look down"), 0.3f, nullptr, nullptr);
	Shot(TEXT("r_edge.png"));
	Do(TEXT("back"), 0.4f, [=]() { S->Key(EKeys::RightMouseButton, IE_Released); }, [=]() { S->Check(TEXT("and stands up again"), !S->Player()->IsLeaning(), FString()); });

	// The mode with the zombies: they go through the houses, break things, leave again, and jump after the player.
	UTTProfile* Who = S->GM->Story->GetProfile();
	Do(TEXT("zombies"), 8.f, [=]() { Who->bZombies = true; S->GM->Story->ApplyMode(); }, nullptr);
	Do(TEXT("one goes in"), 0.5f, [=]()
	{
		// The player watches from across the street, so that nothing disturbs the visit.
		const TTHouse::Door D = TTHouse::Doors(All[N->House])[0];
		S->Teleport(TT::ToVector(D.Outside() + D.Out * 1300.0, 120.0), static_cast<float>(TT::ToVector(D.Out * -1.0).Rotation().Yaw));
		H->Clear();
		H->Open(N->House);
		for (const TWeakObjectPtr<ATTZombie>& W : S->GM->Traffic->GetZombies()) if (W.IsValid() && !W->IsDead() && !W->IsHunting() && !N->Monster.IsValid()) N->Monster = W.Get();
		if (!N->Monster.IsValid()) return;
		N->Monster->SetActorLocationAndRotation(TT::ToVector(D.Outside(), 120.0), TT::ToVector(D.Out * -1.0).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		N->bBegan = N->Monster->Prowl.Start(N->House);
		// Flat on the ground the player is hardly noticed, and whoever hunts already forgets it.
		if (!S->Player()->IsLying()) S->Player()->ToggleLie();
		for (const TWeakObjectPtr<ATTZombie>& W : S->GM->Traffic->GetZombies()) if (W.IsValid() && !W->IsDead()) W->Forget();
	}, nullptr);
	for (int32 K = 0; K < 150; ++K)
	{
		S->Steps.Add({TEXT("rage"), nullptr, 0.4f, [=]()
		{
			int32 Now = 0;
			for (const TWeakObjectPtr<ATTZombie>& W : S->GM->Traffic->GetZombies()) Now += W.IsValid() && !W->IsDead() && H->At(W->GetActorLocation()) != INDEX_NONE;
			N->Most = FMath::Max(N->Most, Now);
			const ATTRobber* Z = N->Monster.Get();
			if (!Z || N->bEnded) return;
			if (H->At(Z->GetActorLocation()) == N->House) { ++N->Inside; N->Floors.Add(H->LevelAt(N->House, Z->GetActorLocation())); }
			N->Broken = FMath::Max(N->Broken, H->GetBroken());
			N->Visits += Z->Prowl.IsRaging();
			N->bEnded = !Z->Prowl.IsVisiting() || Z->IsHunting();
		}});
		if (K == 12 || K == 24) Shot(FString::Printf(TEXT("r_rage%d.png"), K));
	}
	Do(TEXT("after it"), 0.1f, nullptr, [=]()
	{
		if (S->Player()->IsLying()) S->Player()->ToggleLie();
		S->Check(TEXT("a zombie goes into the house and rages there"), N->bBegan && N->Inside > 5 && N->Visits > 1 && S->GM->Effects->WasPlayed(TEXT("S_Smash")), FString::Printf(TEXT("%.0f s inside, on %d floors, %.0f s of blows, %d windows broken, over: %d"), N->Inside * 0.4, N->Floors.Num(), N->Visits * 0.4, N->Broken, N->bEnded));
		S->Check(TEXT("others do it by themselves"), N->Most >= 2, FString::Printf(TEXT("up to %d inside at once"), N->Most));
	});
	Do(TEXT("one upstairs"), 0.3f, [=]()
	{
		H->Open(N->House);
		WindowOf(N->House, 1, N->Window);
		N->Monster.Reset();
		for (const TWeakObjectPtr<ATTZombie>& W : S->GM->Traffic->GetZombies()) if (W.IsValid() && !W->IsDead() && !N->Monster.IsValid()) N->Monster = W.Get();
		const FVector Out = N->Window.Side ? FVector(0, N->Window.Sign, 0) : FVector(N->Window.Sign, 0, 0);
		S->Teleport(TT::ToVector(N->Window.In, StandAt(0)) + Out * 900.0, static_cast<float>((Out * -1.0).Rotation().Yaw));
		if (!N->Monster.IsValid()) return;
		N->Monster->Prowl.End();
		N->Monster->SetActorLocation(TT::ToVector(N->Window.In, StandAt(1)) - Out * 60.0, false, nullptr, ETeleportType::TeleportPhysics);
		N->Health = N->Monster->GetHealth();
		N->bLeapt = false;
	}, nullptr);
	for (int32 K = 0; K < 60; ++K)
	{
		S->Steps.Add({TEXT("after the player"), [=]()
		{
			ATTRobber* Z = N->Monster.Get();
			if (!Z) return;
			if (K % 10 == 0) Z->Alert(S->Player()->GetActorLocation(), false);
			N->bLeapt |= Z->IsLeaping();
			N->Top = Z->IsLeaping() ? FMath::Max(N->Top, Z->GetActorLocation().Z) : N->Top;
		}, 0.1f, nullptr});
		if (K == 8) Shot(TEXT("r_chase.png"));
	}
	Do(TEXT("after the player"), 0.1f, nullptr, [=]()
	{
		const ATTRobber* Z = N->Monster.Get();
		S->Check(TEXT("a zombie jumps out of the window after the player"), Z && N->bLeapt && H->At(Z->GetActorLocation()) == INDEX_NONE, Z ? Z->GetActorLocation().ToCompactString() : FString(TEXT("gone")));
		S->Check(TEXT("the fall hurts it a little"), Z && Z->GetHealth() < N->Health && Z->GetHealth() > N->Health * 0.6f, Z ? FString::Printf(TEXT("%.0f of %.0f, leapt at %.0f"), Z->GetHealth(), N->Health, N->Top) : FString());
	});

	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---- voices of everybody, steps and weapons --------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTShoutsTest, "TimeTorch.Shouts.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTShoutsTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	ATTEffects* FX = S->GM->Effects;
	ATTHouses* H = S->GM->Houses;
	ATTMazeMission* M = S->GM->Mission;
	if (!TestNotNull(TEXT("effects"), FX)) return false;
	FX->bOverRadio = true;
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	struct FNotes
	{
		TArray<TWeakObjectPtr<ATTPedestrian>> People;
		FVector Street = FVector::ZeroVector;
		int32 House = INDEX_NONE;
	};
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	const auto Put = [S, N](UClass* Kind, const FVector& Where, TTFolk::Role Job, float Yaw = 180.f)
	{
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTPedestrian* One = S->World->SpawnActor<ATTPedestrian>(Kind, Where, FRotator(0.f, Yaw, 0.f), How);
		if (!One->IsA<ATTPoliceOfficer>()) One->Become(Job, TTFolk::CharacterOf(Job).Look);
		One->SetActorTickEnabled(false);
		One->GetCharacterMovement()->DisableMovement();
		N->People.Add(One);
		return One;
	};
	const auto Sweep = [S, N]() { for (TWeakObjectPtr<ATTPedestrian>& One : N->People) if (One.IsValid()) One->Destroy(); N->People.Reset(); };
	/** The street belongs to the test. */
	const auto Alone = [S]() { TArray<ATTPedestrian*> All; for (TActorIterator<ATTPedestrian> It(S->World); It; ++It) All.Add(*It); for (ATTPedestrian* One : All) One->Destroy(); };
	const auto VoiceOf = [](const ATTPedestrian* One) { return FString(UTF8_TO_TCHAR(TTCalls::StreetVoice(One->GetJob(), One->IsWoman()).c_str())); };

	Do(TEXT("street"), 0.3f, [=]() { N->Street = S->Player()->GetActorLocation(); Alone(); }, nullptr);
	Do(TEXT("roles"), 0.2f, [=]()
	{
		FString Wrong;
		int32 General = 0, Asked = 0;
		for (int32 R = 0; R < TTFolk::Roles; ++R) for (int32 Try = 0; Try < 6; ++Try)
		{
			Alone();
			ATTPedestrian* One = Put(ATTPedestrian::StaticClass(), N->Street + FVector(500, 0, 0), static_cast<TTFolk::Role>(R));
			if (One->IsWoman() && !TTFolk::CharacterOf(One->GetJob()).Woman[0][0]) continue; // the musicians in the streets are men
			const FString Own = VoiceOf(One), Any = FString(TEXT("C_Fear")) + (One->IsWoman() ? TEXT("W") : TEXT("M"));
			FX->Forget();
			One->Panic(N->Street, 8.f);
			++Asked;
			General += FX->WasHeard(Any);
			if (!FX->WasHeard(Own + TEXT("Fear")) && !FX->WasHeard(Any)) Wrong += Own + TEXT("Fear ");
			FX->Forget();
			UGameplayStatics::ApplyDamage(One, 5.f, nullptr, nullptr, UDamageType::StaticClass());
			if (!FX->WasHeard(Own + TEXT("Hurt"))) Wrong += FString::Printf(TEXT("%sHurt (health %.0f) "), *Own, One->GetHealth());
			FX->Forget();
			UGameplayStatics::ApplyDamage(One, 1.0e4f, nullptr, nullptr, UDamageType::StaticClass());
			if (!FX->WasHeard(Own + TEXT("Down"))) Wrong += Own + TEXT("Down ");
		}
		S->Check(TEXT("everybody cries out with a voice of their own: afraid, hit, out of it"), Wrong.IsEmpty() && General > 5 && General < Asked - 10, FString::Printf(TEXT("%d asked, %d with words for all, wrong: %s"), Asked, General, *Wrong));
	}, Sweep);
	Do(TEXT("blast"), 0.2f, [=]()
	{
		Alone();
		ATTPedestrian* One = Put(ATTPedestrian::StaticClass(), N->Street + FVector(900, 0, 0), TTFolk::Role::Tourist);
		FX->Blast(N->Street + FVector(2000, 0, 0), 300.f);
		FX->Forget();
		One->Panic(N->Street + FVector(2000, 0, 0), 8.f);
		S->Check(TEXT("after a blast people shout about it"), FX->WasHeard(VoiceOf(One) + TEXT("Boom")), VoiceOf(One));
	}, Sweep);
	Do(TEXT("police"), 0.6f, [=]()
	{
		Alone();
		int32 Women = 0, Said = 0, Boom = 0;
		for (int32 K = 0; K < 30; ++K)
		{
			ATTPedestrian* One = Put(ATTPoliceOfficer::StaticClass(), N->Street + FVector(260 + K / 6 * 90, (K % 6 - 2.5) * 70, 0), TTFolk::Role::Citizen);
			Women += One->IsWoman();
			FX->Forget();
			One->Shout(TEXT("Halt"));
			Said += FX->WasHeard(One->IsWoman() ? TEXT("P_HaltW") : TEXT("P_HaltM"));
			FX->Forget();
			One->Panic(N->Street, 8.f);
			Boom += FX->WasHeard(One->IsWoman() ? TEXT("P_BoomW") : TEXT("P_BoomM"));
		}
		S->Check(TEXT("officers are women and men, each with a voice"), Women > 4 && Women < 22 && Said == 30 && Boom > 5 && Boom < 25, FString::Printf(TEXT("%d of 30 women, %d called, %d about the blast"), Women, Said, Boom));
		S->Teleport(N->Street, 0.f);
	}, nullptr);
	if (!Folder.IsEmpty()) S->Steps.Add({TEXT("picture"), [Folder]() { FScreenshotRequest::RequestScreenshot(Folder / TEXT("police.png"), true, false); }, 0.2f, nullptr});
	Do(TEXT("passing"), static_cast<float>(TTCalls::PassMost) + 1.5f, [=]() // an officer may have had a word just before
	{
		Sweep();
		Alone();
		FX->Forget();
		Put(ATTPedestrian::StaticClass(), S->Player()->GetActorLocation() + FVector(220, 0, 0), TTFolk::Role::Elder);
	}, [=]() { S->Check(TEXT("who the player passes has a word"), N->People[0].IsValid() && FX->WasHeard(VoiceOf(N->People[0].Get()) + TEXT("Pass")), N->People[0].IsValid() ? VoiceOf(N->People[0].Get()) : TEXT("gone")); Sweep(); });
	Do(TEXT("sounds"), 1.2f, [=]()
	{
		FX->Forget();
		const FVector Head = S->Player()->GetActorLocation() + FVector(0, 0, 65);
		FX->Tracer(Head + FVector(-60, 0, 0), Head + FVector(3000, 0, 0), FLinearColor::White);
		FX->Tracer(Head + FVector(-2000, 600, 0), Head + FVector(2000, 600, 0), FLinearColor::White);
		S->Check(TEXT("shots of the own gun and far ones do not whizz"), !FX->WasPlayed(TEXT("S_Whizz")), TEXT(""));
		FX->Tracer(Head + FVector(-2000, 90, 0), Head + FVector(2000, 90, 0), FLinearColor::White);
		S->Check(TEXT("a bullet close to the head does"), FX->WasPlayed(TEXT("S_Whizz")), TEXT(""));
		S->Player()->Jump();
	}, [=]() { S->Player()->StopJumping(); S->Check(TEXT("a jump and the landing are heard"), FX->WasPlayed(TEXT("S_Jump")) && FX->WasPlayed(TEXT("S_Land")), TEXT("")); });
	Do(TEXT("load"), 0.8f, [=]()
	{
		FX->Forget();
		S->Player()->GiveAmmo(TTWeapons::Weapon::Rifle, 90);
		S->Player()->SelectWeapon(TTWeapons::Weapon::Rifle);
	}, nullptr);
	Do(TEXT("load"), 0.7f, [=]() { S->Key(EKeys::LeftMouseButton, IE_Pressed); S->Key(EKeys::LeftMouseButton, IE_Released); S->Key(EKeys::LeftMouseButton, IE_Pressed); }, [=]() { S->Key(EKeys::LeftMouseButton, IE_Released); }); // the first click after a rest only takes control
	Do(TEXT("load"), 1.f, [=]() { S->Key(EKeys::R, IE_Pressed); S->Key(EKeys::R, IE_Released); }, [=]()
	{
		S->Check(TEXT("a rifle has its own way to be loaded, and its shells ring"), FX->WasPlayed(TEXT("S_ReloadRifle")) && FX->WasPlayed(TEXT("S_Shell")), FString::Printf(TEXT("load %d shell %d"), FX->WasPlayed(TEXT("S_ReloadRifle")), FX->WasPlayed(TEXT("S_Shell"))));
	});
	Do(TEXT("car"), 1.6f, [=]()
	{
		FX->Forget();
		for (TActorIterator<ATTVehicle> It(S->World); It; ++It) if (!It->IsPolice() && !It->HasPlayerDriver() && It->GetModel() <= TTCar::Taxi) { S->Car = *It; break; }
		if (S->Car.IsValid()) S->Player()->EnterVehicle(S->Car.Get());
	}, [=]()
	{
		S->Check(TEXT("a car door and the engine"), S->Car.IsValid() && FX->WasPlayed(TEXT("S_CarDoor")) && FX->WasPlayed(TEXT("S_CarStart")), TEXT(""));
		S->Player()->ExitVehicle();
	});
	Do(TEXT("steps"), 2.5f, [=]()
	{
		for (int32 K = 0; K < H->Num() && N->House == INDEX_NONE; ++K) if (TTHouse::KindOf(H->GetHouse(K)) == TTHouse::Kind::Hospital) N->House = K;
		S->Teleport(TT::ToVector(TTHouse::KeeperAt(H->GetHouse(N->House)).Front, TTLogic::SidewalkHeight + 95.0), 0.f);
		FX->Forget();
	}, nullptr);
	Do(TEXT("steps"), 1.4f, [=]() { S->Key(EKeys::W, IE_Pressed); }, [=]()
	{
		S->Key(EKeys::W, IE_Released);
		S->Check(TEXT("tiles in the hospital"), FX->WasPlayed(TEXT("S_Tile")) && !FX->WasPlayed(TEXT("S_Wood")), TEXT(""));
	});
	Do(TEXT("keeper"), 0.4f, [=]()
	{
		FX->Forget();
		S->GM->Folk->WallFell(N->House);
		S->Check(TEXT("a keeper minds the wall of the house"), FX->WasHeard(TEXT("K_HospitalWall")), TEXT(""));
		FX->Forget();
		for (const TWeakObjectPtr<ATTGuest>& G : S->GM->Folk->GetPeople()) if (G.IsValid() && G->GetTask() == ETTTask::Keeper && G->GetHouse() == N->House) G->Panic(S->Player()->GetActorLocation(), 2.f);
		S->Check(TEXT("and is afraid with the same voice"), FX->WasHeard(TEXT("K_HospitalFear")), TEXT(""));
	}, nullptr);
	Do(TEXT("wood"), 0.2f, [=]()
	{
		int32 Things = 0, Wrong = 0;
		for (int32 K = 0; K < H->Num(); K += 5) for (int32 Level = 0; Level < 2; ++Level) for (const TTHouse::Piece& P : H->HomeOf(K).On(Level).Inside)
		{
			const TTHouse::Box B = P.Space();
			const double Floor = ATTCityGenerator::RoomFloor + Level * TTHouse::Storey;
			++Things;
			Wrong += H->IsWood(TT::ToVector({B.X0, P.At.Y}, Floor + B.Z1 * 0.5)) != (P.What != TTHouse::Thing::Stairs && P.What != TTHouse::Thing::Plant) || H->IsWood(TT::ToVector(P.At, Floor));
		}
		S->Check(TEXT("a shot at furniture sounds of wood"), Things > 200 && Wrong == 0 && !H->IsWood(N->Street), FString::Printf(TEXT("%d things, %d wrong"), Things, Wrong));
	}, nullptr);
	Do(TEXT("others walk"), 4.f, [=]()
	{
		S->Teleport(N->Street, 0.f);
		FX->Forget();
		for (int32 K = 0; K < 5; ++K)
		{
			ATTPedestrian* One = Put(ATTPedestrian::StaticClass(), S->Player()->GetActorLocation() + FVector(300 + 60 * K, -260 + 130 * K, 0), TTFolk::Role::Citizen);
			One->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			One->SetActorTickEnabled(true);
		}
	}, [=]()
	{
		const FString Step = UTF8_TO_TCHAR(FX->GroundAt(S->Player()->GetActorLocation(), S->Player()->GetActorLocation() - FVector(0, 0, 88)));
		S->Check(TEXT("the steps of others are heard"), FX->WasPlayed(TEXT("S_Step")) || FX->WasPlayed(Step), Step);
		Sweep();
	});
	Do(TEXT("machines walk"), 0.f, [=]() { FX->Forget(); }, nullptr);
	for (int32 Visit = 0; Visit < 6; ++Visit) Do(TEXT("machines walk"), 2.f, [=]() // some of them stand on guard
	{
		TArray<ATTRobber*> Bots;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It) if (!It->IsDead() && It->IsMachine() && M->IsInMaze(It->GetActorLocation())) Bots.Add(*It);
		if (Bots.Num() && !FX->WasPlayed(TEXT("S_BotStep"))) S->Teleport(Bots[Visit % Bots.Num()]->GetActorLocation() + FVector(0, 0, 10), 0.f);
	}, nullptr);
	Do(TEXT("machines walk"), 0.f, nullptr, [=]() { S->Check(TEXT("feet of metal in the maze"), FX->WasPlayed(TEXT("S_BotStep")), FString()); });
	Do(TEXT("maze"), 0.6f, [=]()
	{
		const TTMaze::Maze& Z = M->GetMaze();
		ATTRobber* Bot = nullptr;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It) { It->SetActorTickEnabled(false); if (!Bot && !It->IsDead() && M->IsInMaze(It->GetActorLocation())) Bot = *It; }
		int32 Heard = 0, Broken = 0;
		if (Bot)
		{
			S->Teleport(M->CellWorld(Z.Entrance), 0.f);
			for (int32 K = 0; K < Z.W * Z.H * 2 && Broken < 3; ++K)
			{
				const TTMaze::Cell C(K / 2 % Z.W, K / 2 / Z.W);
				const TTMaze::Cell Next = TTMaze::Maze::Step(C, K % 2);
				if (!Z.InBounds(Next) || Z.IsOpen(C, K % 2) || FVector::Dist2D(M->CellWorld(C), Bot->GetActorLocation()) > 1000.0) continue;
				S->Teleport(M->CellWorld(C), 0.f);
				FX->Forget();
				const int32 Was = S->GM->Breach->CountHoles();
				S->GM->Breach->Blast(TTWeapons::Weapon::Bazooka, (M->CellWorld(C) * 0.55 + M->CellWorld(Next) * 0.45));
				if (S->GM->Breach->CountHoles() == Was) continue;
				++Broken;
				for (int32 T = 0; T < TTCalls::BotVoices; ++T) Heard += FX->WasHeard(FString(UTF8_TO_TCHAR(TTCalls::BotVoice(T))) + TEXT("Wall"));
				Heard += FX->WasHeard(TEXT("BM_Wall"));
			}
		}
		S->Check(TEXT("machines mind the walls of the maze"), Broken == 3 && Heard == 3, FString::Printf(TEXT("%d walls, %d heard"), Broken, Heard));
	}, nullptr);
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---- Shots from a roof: who is hit finds out from where, and comes into the house and up the stairs ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTSiegeTest, "TimeTorch.Siege.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTSiegeTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	ATTHouses* H = S->GM->Houses;
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	UTTProfile* Who = S->GM->Story->GetProfile();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	const auto StandAt = [](int32 Level) { return ATTCityGenerator::RoomFloor + Level * TTHouse::Storey + 96.0; };
	struct FNotes
	{
		TArray<TWeakObjectPtr<ATTRobber>> Crew;
		double Began = 0.0, Knew = -1.0, Entered = -1.0, Up = -1.0, Struck = -1.0;
		int32 Busy = 0, Most = 0, Left = 0;
		bool bAll = false;
	};
	TSharedPtr<FNotes> N = MakeShared<FNotes>();

	// A railing stands round every opening of the stairs, and one can shoot over it.
	{
		int32 Shut = 0, Over = 0, Checked = 0;
		FHitResult Hit;
		for (int32 K = 0; K < H->Num(); K += 7)
		{
			H->Open(K);
			for (int32 Level = 0; Level < FMath::Min(3, All[K].Floors - 1); ++Level) // on the roof the hut stands round the last one
			{
				const TTHouse::Flight F = TTHouse::StairsOf(All[K], Level);
				const double Z = ATTCityGenerator::RoomFloor + (Level + 1) * TTHouse::Storey + 60.0;
				const TTLogic::Vec2 Front = F.Front();
				++Checked;
				if (S->World->LineTraceSingleByObjectType(Hit, TT::ToVector(F.At + Front * (TTHouse::Flight::HalfLong + 40.0), Z), TT::ToVector(F.At + Front * (TTHouse::Flight::HalfLong - 60.0), Z), TT::StaticObjects()))
				{
					++Shut;
				}
				const FVector Up(0.0, 0.0, 60.0);
				Over += S->World->LineTraceSingleByObjectType(Hit, TT::ToVector(F.At + Front * (TTHouse::Flight::HalfLong + 40.0), Z) + Up, TT::ToVector(F.At + Front * (TTHouse::Flight::HalfLong - 60.0), Z) + Up, TT::StaticObjects()) ? 0 : 1;
			}
		}
		S->Check(TEXT("a railing stands round the openings of the stairs, and one sees over it"), Shut == Checked && Over == Checked && Checked > 20, FString::Printf(TEXT("%d and %d of %d"), Shut, Over, Checked));
	}

	int32 House = INDEX_NONE;
	double Least = 1e12;
	const FVector Gate = S->GM->Mission->GetEntranceLocation();
	for (int32 K = 0; K < H->Num(); ++K)
	{
		if (const double Away = FVector::Dist2D(TT::ToVector(All[K].At), Gate); Away < Least && All[K].Floors >= 3 && All[K].Floors <= 7) { Least = Away; House = K; }
	}
	S->Check(TEXT("there is a house near the gate"), House != INDEX_NONE && Least < 9000.0, FString::Printf(TEXT("%d, %.0f m"), House, Least / 100.0));
	if (House == INDEX_NONE) return true;
	const int32 Top = All[House].Floors;
	const FVector Roof = TT::ToVector(H->HomeOf(House).On(Top).Lie[0], StandAt(Top));
	const auto Hits = [=]()
	{
		for (const TWeakObjectPtr<ATTRobber>& R : N->Crew) if (R.IsValid()) UGameplayStatics::ApplyDamage(R.Get(), 1.f, S->World->GetFirstPlayerController(), S->Player(), nullptr);
	};
	int32 Climbs = 0;
	FParse::Value(FCommandLine::Get(), TEXT("Climbs="), Climbs);
	const auto Watch = [=](int32 Rounds, float Each)
	{
		for (int32 K = 0; K < Rounds; ++K)
		{
			Do(TEXT("they come"), Each, nullptr, [=]()
			{
				const double T = S->World->GetTimeSeconds() - N->Began;
				int32 Busy = 0;
				for (const TWeakObjectPtr<ATTRobber>& R : N->Crew)
				{
					if (!R.IsValid() || R->IsDead()) continue;
					const FVector At = R->GetActorLocation();
					Busy += R->Prowl.IsStorming(House);
					if (N->Knew < 0.0 && R->Prowl.IsStorming()) N->Knew = T;
					if (N->Entered < 0.0 && H->At(At) == House) N->Entered = T;
					if (N->Up < 0.0 && H->At(At) == House && FMath::Abs(At.Z - Roof.Z) < 160.0) N->Up = T;
					if (N->Up >= 0.0 && N->Struck < 0.0 && (R->IsStriking() || R->SeesSomebody())) N->Struck = T;
				}
				N->Most = FMath::Max(N->Most, Busy);
				// Where everybody is, until the first one is up.
				if (N->Up < 0.0 && K % 10 == 9)
				{
					for (const TWeakObjectPtr<ATTRobber>& R : N->Crew)
					{
						if (!R.IsValid() || R->IsDead()) continue;
						const FVector At = R->GetActorLocation();
						UE_LOG(LogTemp, Display, TEXT("PLAYTEST climb: %.0f s, number %d at (%.0f %.0f), house %d, height %.0f of %.0f, %.0f cm/s, hunts %d, sees %d, %s"), T, R->GetNumber(), At.X, At.Y, H->At(At), At.Z, Roof.Z, R->GetVelocity().Size2D(), R->IsHunting(), R->SeesSomebody(), *R->Prowl.Describe());
					}
				}
				// Everything seen: on to the next one.
				if (Climbs > 0 ? N->Up >= 0.0 : N->Struck >= 0.0)
				{
					for (int32 Next = S->Index + 1; S->Steps.IsValidIndex(Next) && S->Steps[Next].Name == TEXT("they come"); ++Next) S->Steps[Next].Seconds = 0.f;
				}
			});
		}
	};
	const auto Told = [=]() { return FString::Printf(TEXT("knew after %.1f s, in after %.1f s, on the roof after %.1f s, fights after %.1f s, %d of %d at once, %d floors"), N->Knew, N->Entered, N->Up, N->Struck, N->Most, N->Crew.Num(), Top); };

	// Option -Climbs=N: only the way up, N times with guards and N times with a zombie, each time from the beginning.
	for (int32 Round = 0; Round < Climbs * 2; ++Round)
	{
		const bool bDead = Round % 2 == 1;
		Do(TEXT("a new round"), 5.f, [=]() { Who->bZombies = bDead; S->GM->RestartVault(); S->GM->Story->ApplyMode(); }, nullptr);
		Do(TEXT("up there"), 1.5f, [=]() { H->Open(House); S->Teleport(Roof, 0.f); }, nullptr);
		Do(TEXT("shots"), 0.1f, [=]()
		{
			*N = FNotes();
			const FVector Before = Gate + FVector(-150.0, 0.0, 0.0);
			if (bDead)
			{
				const TTLogic::Vec2 Out = TT::ToVec2(H->DoorOf(House, Gate));
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				ATTZombie* Z = S->World->SpawnActor<ATTZombie>(ATTZombie::StaticClass(), TT::ToVector(Out, 120.0) + (TT::ToVector(Out) - TT::ToVector(All[House].At)).GetSafeNormal2D() * 500.0, FRotator::ZeroRotator, Params);
				Z->SetupInStreet(TTWeapons::RobberType::Thug, TTZombie::SkillFor(1, 5), 901);
				N->Crew.Add(Z);
			}
			else
			{
				for (const TWeakObjectPtr<ATTRobber>& R : S->GM->Mission->GetRobbers())
				{
					if (!R.IsValid() || R->IsDead() || R->GetNumber() < 3 || N->Crew.Num() > 1) continue;
					R->SetActorLocation(Before + FVector(0.0, N->Crew.Num() ? 270.0 : -270.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
					N->Crew.Add(R);
				}
			}
			N->Began = S->World->GetTimeSeconds();
			Hits();
		}, nullptr);
		Watch(230, 0.3f);
		Do(TEXT("round"), 0.1f, nullptr, [=]()
		{
			S->Check(bDead ? TEXT("a zombie comes up") : TEXT("a guard comes up"), N->Up > 0.0, FString::Printf(TEXT("round %d: %s"), Round / 2 + 1, *Told()));
			if (bDead) for (const TWeakObjectPtr<ATTRobber>& R : N->Crew) if (R.IsValid()) R->Destroy();
		});
	}
	if (Climbs > 0)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
		return true;
	}

	// The guards of the gate.
	Do(TEXT("on the roof"), 1.5f, [=]() { H->Open(House); S->Teleport(Roof, 0.f); }, nullptr);
	Do(TEXT("shots at the guards"), 0.1f, [=]()
	{
		*N = FNotes();
		// Two of the maze, but none of those who never leave the way to the box, step out in front of the gate.
		for (const TWeakObjectPtr<ATTRobber>& R : S->GM->Mission->GetRobbers())
		{
			if (!R.IsValid() || R->IsDead() || R->GetNumber() < 3 || N->Crew.Num() > 1) continue;
			R->SetActorLocation(Gate + FVector(-150.0, N->Crew.Num() ? 270.0 : -270.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
			N->Crew.Add(R);
		}
		N->Began = S->World->GetTimeSeconds();
		S->Check(TEXT("guards stand at the gate"), N->Crew.Num() == 2, FString::FromInt(N->Crew.Num()));
		Hits();
	}, nullptr);
	Watch(230, 0.3f); // seven floors, and perhaps the wrong one first
	Do(TEXT("they came"), 0.1f, nullptr, [=]()
	{
		S->Check(TEXT("guards who are shot at from a roof come into the house and up"), N->Knew > 0.5 && N->Entered > N->Knew && N->Up > N->Entered, Told());
		S->Check(TEXT("and fight there"), N->Struck > 0.0, Told());
		S->Check(TEXT("but not all of them at once"), N->Most <= TTMind::MindFor(S->GM->Mission->GetLevel(), false).Many, Told());
		// The player is gone: back to the gate.
		S->Teleport(FVector(-(TTLogic::HalfExtent - 3000.0), -(TTLogic::HalfExtent - 3000.0), 200.0), 0.f);
	});
	for (int32 K = 0; K < 90; ++K)
	{
		Do(TEXT("back to the gate"), 1.f, [=]()
		{
			N->Left = 0;
			for (const TWeakObjectPtr<ATTRobber>& R : N->Crew) N->Left += R.IsValid() && !R->IsDead() && !S->GM->Mission->IsInMaze(R->GetActorLocation()) && FVector::Dist2D(R->GetActorLocation(), Gate) > 1500.0;
			N->bAll = N->Left == 0;
		}, nullptr);
	}
	Do(TEXT("back"), 0.1f, nullptr, [=]() { S->Check(TEXT("without the player they go back to the gate"), N->bAll, FString::Printf(TEXT("%d still away"), N->Left)); });

	// A zombie in the street.
	Do(TEXT("zombies"), 4.f, [=]() { Who->bZombies = true; S->GM->Story->ApplyMode(); S->Teleport(Roof, 0.f); }, nullptr);
	Do(TEXT("one zombie"), 0.1f, [=]()
	{
		*N = FNotes();
		H->Open(House);
		S->Teleport(Roof, 0.f);
		const TTLogic::Vec2 Out = TT::ToVec2(H->DoorOf(House, Gate));
		const FVector Way = (TT::ToVector(Out) - TT::ToVector(All[House].At)).GetSafeNormal2D();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ATTZombie* Z = S->World->SpawnActor<ATTZombie>(ATTZombie::StaticClass(), TT::ToVector(Out, 120.0) + Way * 500.0, FRotator::ZeroRotator, Params);
		Z->SetupInStreet(TTWeapons::RobberType::Thug, TTZombie::SkillFor(1, 5), 901);
		N->Crew.Add(Z);
		N->Began = S->World->GetTimeSeconds();
		Hits();
	}, nullptr);
	Watch(330, 0.3f);
	Do(TEXT("it came"), 0.1f, nullptr, [=]()
	{
		const FVector At = N->Crew[0].IsValid() ? N->Crew[0]->GetActorLocation() : FVector::ZeroVector;
		S->Check(TEXT("a zombie that is shot at from a roof comes up"), N->Knew > 0.5 && N->Up > N->Knew, FString::Printf(TEXT("%s, now in house %d on floor %d"), *Told(), H->At(At), H->At(At) == INDEX_NONE ? -1 : H->LevelAt(H->At(At), At)));
	});
	Do(TEXT("the end"), 1.f, [=]() { for (const TWeakObjectPtr<ATTRobber>& R : N->Crew) if (R.IsValid()) R->Destroy(); Who->bZombies = false; S->GM->Story->ApplyMode(); }, nullptr);
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Crouching and cover (TTCoverLogic.h): the player, the barriers in the maze, and a machine behind one. Options as for the zombies.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTCoverTest, "TimeTorch.Cover.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTCoverTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; // the pose is made without a picture as well
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [=](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		Do(TEXT("picture"), 0.1f, nullptr, [Folder, Name = FString(Name)]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); });
		Do(TEXT("picture"), 0.4f, nullptr, nullptr);
	};
	const auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	const auto FeetZ = [S]() { return S->Player()->GetActorLocation().Z - S->Player()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); };
	const auto MarkZ = [S, FeetZ](int32 K) { FVector Marks[3]; S->Player()->GetMarks(Marks); return Marks[K].Z - FeetZ(); };
	const auto Fast = [S]() { return S->Player()->GetVelocity().Size2D(); };
	struct FNotes { double Feet = 0.0, Walk = 0.0; FVector Here = FVector::ZeroVector, There = FVector::ZeroVector; TWeakObjectPtr<ATTRobber> One; int32 Low = 0, Out = 0; double Behind = 0.0; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	const FVector Street(-(TTLogic::HalfExtent - 3000.0), -(TTLogic::HalfExtent - 3000.0), 120.0);

	Do(TEXT("in the street"), 2.f, [=]() { for (TActorIterator<ATTRobber> It(S->World); It; ++It) It->SetActorTickEnabled(false); S->Teleport(Street, 0.f); }, [=]()
	{
		N->Feet = FeetZ();
		S->Check(TEXT("on the feet they are seen at the chest and at the head"), FMath::Abs(MarkZ(0) - TTCover::Marks[0]) < 1.0 && FMath::Abs(MarkZ(1) - TTCover::Marks[1]) < 1.0, FString::Printf(TEXT("%.0f %.0f"), MarkZ(0), MarkZ(1)));
	});
	Do(TEXT("crouch"), 0.7f, [=]() { Tap(EKeys::X); }, [=]()
	{
		S->Check(TEXT("X crouches: the body is lower and the feet stay on the ground"), S->Player()->IsCrouching() && S->Player()->IsLow() && FMath::Abs(FeetZ() - N->Feet) < 4.0
			&& FMath::Abs(MarkZ(0) - TTCover::LowMarks[0]) < 1.0 && FMath::Abs(MarkZ(1) - TTCover::LowMarks[1]) < 1.0, FString::Printf(TEXT("feet %.1f cm off, seen at %.0f and %.0f, sunk %.2f"), FeetZ() - N->Feet, MarkZ(0), MarkZ(1), S->Player()->GetSunk()));
	});
	Shot(TEXT("cover_street"));
	Do(TEXT("walk"), 1.2f, [=]() { S->Key(EKeys::W, IE_Pressed); }, [=]() { N->Walk = Fast(); S->Key(EKeys::LeftShift, IE_Pressed); });
	Do(TEXT("run"), 1.f, nullptr, [=]()
	{
		S->Check(TEXT("crouched one walks slowly"), N->Walk > 100.0 && N->Walk < 300.0, FString::Printf(TEXT("%.0f cm/s"), N->Walk));
		S->Check(TEXT("who runs stands up"), !S->Player()->IsCrouching() && !S->Player()->IsLow() && Fast() > 500.0, FString::Printf(TEXT("%.0f cm/s"), Fast()));
		S->Key(EKeys::LeftShift, IE_Released);
		S->Key(EKeys::W, IE_Released);
	});
	Do(TEXT("crouch with the pad"), 0.5f, [=]() { Tap(EKeys::Gamepad_DPad_Down); }, [=]() { S->Check(TEXT("the pad crouches as well"), S->Player()->IsLow(), TEXT("")); Tap(EKeys::SpaceBar); });
	Do(TEXT("the jump"), 0.25f, nullptr, [=]() { S->Check(TEXT("the first jump only stands up"), !S->Player()->IsCrouching() && !S->Player()->IsInAir(), TEXT("")); });

	// Flat on the ground, and crawling. The pictures are taken from the side.
	ACameraActor* Eye = S->World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
	Eye->GetCameraComponent()->bConstrainAspectRatio = false;
	const auto From = [=](double Ahead, double Right, double Up)
	{
		const FVector At = S->Player()->GetActorLocation() - FVector(0.0, 0.0, S->Player()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Way = S->Player()->GetActorForwardVector();
		const FVector Here = At + Way * Ahead + FVector::CrossProduct(FVector::UpVector, Way) * Right + FVector(0.0, 0.0, Up);
		Eye->SetActorLocationAndRotation(Here, (At + FVector(0.0, 0.0, 28.0) - Here).Rotation());
		if (!Folder.IsEmpty()) S->World->GetFirstPlayerController()->SetViewTarget(Eye);
	};
	const auto Back = [S]() { S->World->GetFirstPlayerController()->SetViewTarget(S->Player()); };
	const auto Head = [S, FeetZ]() { return S->Player()->GetMesh()->GetSocketLocation(TEXT("head")).Z - FeetZ(); };
	const auto Lowest = [S, FeetZ]()
	{
		double Out = 1e9;
		for (const TCHAR* Bone : {TEXT("pelvis"), TEXT("calf_l"), TEXT("calf_r"), TEXT("foot_l"), TEXT("foot_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"), TEXT("hand_r")}) Out = FMath::Min(Out, S->Player()->GetMesh()->GetSocketLocation(Bone).Z - FeetZ());
		return Out;
	};
	// On the pavement of a wide street, along it.
	Do(TEXT("on the pavement"), 1.f, [=]() { S->Teleport(FVector(-17100.0, -15400.0, 120.0), 90.f); }, [=]() { N->Feet = FeetZ(); });
	Do(TEXT("lie down"), 1.4f, [=]() { Tap(EKeys::Z); }, [=]()
	{
		const FVector Way = S->Player()->GetMesh()->GetSocketLocation(TEXT("head")) - S->Player()->GetMesh()->GetSocketLocation(TEXT("foot_l"));
		S->Check(TEXT("Z lies down: seen close to the ground, the feet of the body stay on it"), S->Player()->IsLying() && S->Player()->IsFlat() && FMath::Abs(FeetZ() - N->Feet) < 4.0 && FMath::Abs(MarkZ(0) - TTCover::FlatMarks[0]) < 1.0 && FMath::Abs(MarkZ(1) - TTCover::FlatMarks[1]) < 1.0,
			FString::Printf(TEXT("%.1f cm off, seen at %.0f and %.0f, laid %.2f"), FeetZ() - N->Feet, MarkZ(0), MarkZ(1), S->Player()->GetLaid()));
		S->Check(TEXT("the body is stretched out along the ground"), Head() > 20.0 && Head() < 60.0 && FVector::DotProduct(Way, S->Player()->GetActorForwardVector()) > 115.0 && Lowest() > 1.0,
			FString::Printf(TEXT("head at %.0f cm, %.0f cm ahead of the feet, lowest bone at %.0f cm"), Head(), FVector::DotProduct(Way, S->Player()->GetActorForwardVector()), Lowest()));
	});
	Shot(TEXT("lie_player"));
	Do(TEXT("from the side"), 0.1f, [=]() { From(20.0, 230.0, 70.0); }, nullptr);
	Shot(TEXT("lie_side"));
	Do(TEXT("from the front"), 0.1f, [=]() { From(230.0, 110.0, 70.0); }, nullptr);
	Shot(TEXT("lie_front"));
	Do(TEXT("crawl"), 1.5f, [=]() { Back(); N->Here = S->Player()->GetActorLocation(); S->Key(EKeys::W, IE_Pressed); }, [=]() { N->Walk = Fast(); From(20.0, 230.0, 70.0); });
	if (!Folder.IsEmpty())
	{
		for (const TCHAR* Name : {TEXT("crawl_1"), TEXT("crawl_2"), TEXT("crawl_3")})
		{
			Do(TEXT("follow"), 0.05f, [=]() { From(20.0, 230.0, 70.0); }, nullptr);
			Shot(Name);
		}
		Do(TEXT("follow"), 0.05f, [=]() { From(-230.0, 120.0, 100.0); }, nullptr);
		Shot(TEXT("crawl_back"));
	}
	Do(TEXT("crawled"), 0.05f, nullptr, [=]()
	{
		Back();
		S->Check(TEXT("one crawls slowly"), N->Walk > 60.0 && N->Walk < 125.0, FString::Printf(TEXT("%.0f cm/s"), N->Walk));
		S->Key(EKeys::W, IE_Released);
		S->Key(EKeys::LeftMouseButton, IE_Pressed);
	});
	Do(TEXT("fire"), 0.2f, nullptr, [=]() { S->Key(EKeys::LeftMouseButton, IE_Released); });
	Do(TEXT("fired"), 0.3f, nullptr, [=]() { S->Check(TEXT("the weapon points ahead close to the ground"), S->Player()->IsFlat() && S->Player()->GetMesh()->GetSocketLocation(TEXT("hand_r")).Z - FeetZ() < 50.0, FString::Printf(TEXT("hand at %.0f cm"), S->Player()->GetMesh()->GetSocketLocation(TEXT("hand_r")).Z - FeetZ())); });
	Do(TEXT("up on the knees"), 1.f, [=]() { Tap(EKeys::X); }, [=]() { S->Check(TEXT("X: from the ground up on the knees"), S->Player()->IsCrouching() && !S->Player()->IsLying() && S->Player()->IsLow() && !S->Player()->IsFlat() && S->Player()->GetLaid() == 0.f && FMath::Abs(FeetZ() - N->Feet) < 4.0, FString::Printf(TEXT("%.1f cm off"), FeetZ() - N->Feet)); });
	Do(TEXT("from the side"), 0.1f, [=]() { From(20.0, 230.0, 90.0); }, nullptr);
	Shot(TEXT("crouch_side"));
	Do(TEXT("walk low"), 0.8f, [=]() { Back(); S->Key(EKeys::W, IE_Pressed); }, [=]() { From(40.0, 230.0, 90.0); });
	Shot(TEXT("crouch_walk"));
	Do(TEXT("stand"), 0.05f, nullptr, [=]() { Back(); S->Key(EKeys::W, IE_Released); S->Key(EKeys::Gamepad_DPad_Down, IE_Pressed); });
	Do(TEXT("hold the button of the pad"), 1.4f, nullptr, [=]() { S->Key(EKeys::Gamepad_DPad_Down, IE_Released); S->Check(TEXT("holding down on the pad lies down"), S->Player()->IsLying() && S->Player()->IsFlat(), TEXT("")); Tap(EKeys::SpaceBar); });
	Do(TEXT("up again"), 1.2f, nullptr, [=]() { S->Check(TEXT("the first jump only stands up, over the knees"), !S->Player()->IsCrouching() && !S->Player()->IsLow() && !S->Player()->IsInAir() && FMath::Abs(FeetZ() - N->Feet) < 4.0 && Head() > 140.0, FString::Printf(TEXT("%.1f cm off, head at %.0f"), FeetZ() - N->Feet, Head())); N->Here = FVector::ZeroVector; });

	// The barriers.
	Do(TEXT("level"), 5.f, [=]() { S->GM->Story->GetProfile()->Level = 17; S->GM->RestartVault(); }, [=]()
	{
		const ATTMazeMission* M = S->GM->Mission;
		int32 Solid = 0, Free = 0;
		FHitResult Hit;
		for (const TTCover::Barrier& B : M->GetBarriers())
		{
			const FVector At = TT::ToVector(B.At, 60.0), Side = B.bAlongX ? FVector(0.0, 150.0, 0.0) : FVector(150.0, 0.0, 0.0);
			Solid += S->World->LineTraceSingleByObjectType(Hit, At - Side, At + Side, TT::StaticObjects());
			Free += !S->World->LineTraceSingleByObjectType(Hit, At - Side + FVector(0.0, 0.0, 85.0), At + Side + FVector(0.0, 0.0, 85.0), TT::StaticObjects());
		}
		const int32 All = static_cast<int32>(M->GetBarriers().size());
		S->Check(TEXT("low walls stand in the maze, solid below and free above"), All > 10 && Solid == All && Free >= All - 2, FString::Printf(TEXT("%d, %d solid, %d free above"), All, Solid, Free));
		for (TActorIterator<ATTRobber> It(S->World); It; ++It) It->SetActorTickEnabled(false);
		// One with a free line along its corridor: a place behind it, and one 4.2 m in front of it.
		for (const TTCover::Barrier& B : M->GetBarriers())
		{
			for (const double Way : {-420.0, 420.0})
			{
				const TTLogic::Vec2 From = B.bAlongX ? TTLogic::Vec2(B.At.X, B.At.Y + Way) : TTLogic::Vec2(B.At.X + Way, B.At.Y);
				const FVector Here = TT::ToVector(B.Behind(From), 105.0), There = TT::ToVector(From, 105.0);
				if (N->Here.IsZero() && M->IsInMaze(There) && !S->World->LineTraceSingleByObjectType(Hit, There + FVector(0.0, 0.0, 60.0), Here + FVector(0.0, 0.0, 60.0), TT::StaticObjects())
					&& !S->World->OverlapAnyTestByObjectType(There, FQuat::Identity, TT::StaticObjects(), FCollisionShape::MakeCapsule(34.f, 80.f)))
				{
					N->Here = Here;
					N->There = There;
				}
			}
		}
		S->Check(TEXT("one of them has a free line in front of it"), !N->Here.IsZero(), N->Here.ToCompactString());
	});
	const auto Seen = [=]()
	{
		FVector Marks[3];
		S->Player()->GetMarks(Marks);
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCoverTest), false, S->Player());
		return TTGlass::Sees(S->World, N->There + FVector(0.0, 0.0, 60.0), Marks[0], Params) || TTGlass::Sees(S->World, N->There + FVector(0.0, 0.0, 60.0), Marks[1], Params);
	};
	Do(TEXT("behind it"), 0.6f, [=]() { S->Teleport(N->Here, static_cast<float>((N->There - N->Here).Rotation().Yaw)); }, [=]() { S->Check(TEXT("on the feet they are seen over it"), Seen(), TEXT("")); Tap(EKeys::X); });
	Do(TEXT("low behind it"), 0.7f, nullptr, [=]() { S->Check(TEXT("crouched they are in cover"), S->Player()->IsInCover() && !Seen(), FString::Printf(TEXT("in cover %d, seen %d"), S->Player()->IsInCover(), Seen())); });
	Shot(TEXT("cover_low"));
	Do(TEXT("aim"), 0.6f, [=]() { S->Key(EKeys::RightMouseButton, IE_Pressed); }, [=]() { S->Check(TEXT("taking aim is enough to stand up"), S->Player()->IsCrouching() && !S->Player()->IsLow() && Seen(), TEXT("")); });
	Shot(TEXT("cover_aim"));
	Do(TEXT("down again"), 0.6f, [=]() { S->Key(EKeys::RightMouseButton, IE_Released); }, [=]() { S->Check(TEXT("and then they are down again"), S->Player()->IsLow() && !Seen(), TEXT("")); });

	// A machine that was hurt gets behind it.
	Do(TEXT("a machine"), 0.5f, [=]()
	{
		Tap(EKeys::X);
		S->Teleport(N->There, static_cast<float>((N->Here - N->There).Rotation().Yaw));
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			if (!N->One.IsValid() && It->GetType() == TTWeapons::RobberType::Thug && S->GM->Mission->IsInMaze(It->GetActorLocation())) N->One = *It;
		}
		if (ATTRobber* R = N->One.Get())
		{
			const FVector Beside = (N->Here - N->There).GetSafeNormal2D();
			TTMaze::Cell C;
			S->GM->Mission->CellAt(N->Here, C);
			const TTLogic::Vec2 Middle = TTMaze::CellCenter(S->GM->Mission->GetMaze(), C);
			R->SetActorLocation(TT::ToVector(Middle, 105.0) + Beside * 60.0, false, nullptr, ETeleportType::TeleportPhysics);
			R->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
	}, nullptr);
	Do(TEXT("it is hit"), 0.1f, [=]()
	{
		if (ATTRobber* R = N->One.Get())
		{
			R->SetActorTickEnabled(true);
			UGameplayStatics::ApplyDamage(R, R->GetMaxHealth() * 0.85f, S->World->GetFirstPlayerController(), S->Player(), nullptr);
		}
	}, nullptr);
	for (int32 K = 0; K < 60; ++K)
	{
		Do(TEXT("it hides"), 0.2f, [=]()
		{
			if (ATTRobber* R = N->One.Get(); R && !R->IsDead())
			{
				if (R->IsLow()) { ++N->Low; N->Behind = FMath::Max(N->Behind, FVector::Dist2D(R->GetActorLocation(), N->There)); }
				else if (N->Low) ++N->Out;
			}
			if (const ATTRobber* R = N->One.Get(); R && K % 6 == 0)
			{
				UE_LOG(LogTemp, Display, TEXT("PLAYTEST hides: dead %d, down %d, health %.0f of %.0f, sees %d, hunts %d, low %d, %.0f cm from the place, %.0f cm from the player"), R->IsDead(), R->IsDown(), R->GetHealth(), R->GetMaxHealth(), R->SeesSomebody(), R->IsHunting(), R->IsLow(),
					FVector::Dist2D(R->GetActorLocation(), N->Here), FVector::Dist2D(R->GetActorLocation(), S->Player()->GetActorLocation()));
			}
		}, nullptr);
		if (K == 12) Shot(TEXT("cover_machine"));
	}
	Do(TEXT("it hid"), 0.1f, nullptr, [=]()
	{
		S->Check(TEXT("a machine that is hurt crouches behind it, and comes out again"), N->Low > 2 && N->Out > 0, FString::Printf(TEXT("low %d times, up again %d times, %.0f cm away"), N->Low, N->Out, N->Behind));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Records and achievements (TTFeatLogic.h), other keys (TTKeyLogic.h), colors for everybody and the rule of a map (TTRuleLogic.h). With -SkipIntro and a window; -Shots=<folder>: also pictures.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTFeatsTest, "TimeTorch.Feats.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTFeatsTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->bRealTime = S->bTravels = true; // the pages pause the world, and there is a journey
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [=](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		Do(TEXT("picture"), 0.8f, nullptr, [Folder, Name = FString(Name)]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); });
		Do(TEXT("picture"), 0.5f, nullptr, nullptr);
	};
	const auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	const auto Page = [S]() -> FTTMenu& { return Cast<ATTPlayerController>(S->World->GetFirstPlayerController())->Menu; };
	const auto Choose = [Page](const FString& Label)
	{
		FTTMenu& M = Page();
		const int32 At = M.Items.IndexOfByPredicate([&Label](const FTTMenuItem& I) { return I.Label == Label; });
		M.Selected = FMath::Max(0, At);
		return At != INDEX_NONE;
	};
	const auto Who = [S]() { return S->GM->Story->GetProfile(); };
	const auto Fast = [S]() { return S->Player()->GetVelocity().Size2D(); };
	struct FNotes { double Home = 0.0; float Full = 0.f; FVector Here = FVector::ZeroVector; double Drain = 0.0; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	const FVector Street(-(TTLogic::HalfExtent - 3000.0), -(TTLogic::HalfExtent - 3000.0), 120.0);
	const auto Photos = static_cast<int32>(TTFeat::Count::Photos);

	Do(TEXT("in the street"), 2.f, [=]() { for (TActorIterator<ATTRobber> It(S->World); It; ++It) It->SetActorTickEnabled(false); S->Teleport(Street, 0.f); }, [=]()
	{
		S->Check(TEXT("somebody new has no achievements"), Who()->CountFeats() == 0 && Who()->GetTally(TTFeat::Count::Photos) == 0, FString::Printf(TEXT("%d"), Who()->CountFeats()));
		S->GM->Story->Count(TTFeat::Count::Photos, 4);
		ATTStoryDirector::FNotice Now;
		S->Check(TEXT("four photos are counted, and are not enough"), Who()->Tally[Photos] == 4 && Who()->CountFeats() == 0 && !S->GM->Story->GetNotice(Now), FString::FromInt(Who()->Tally[Photos]));
		S->GM->Story->Count(TTFeat::Count::Photos);
	});
	Do(TEXT("the fifth photo"), 1.f, nullptr, [=]()
	{
		ATTStoryDirector::FNotice Now;
		const bool bShown = S->GM->Story->GetNotice(Now);
		S->Check(TEXT("the fifth one is an achievement, and it is shown"), bShown && Now.Title == TEXT("SAY CHEESE") && Now.Head == TEXT("ACHIEVEMENT") && Who()->CountFeats() == 1, Now.Title);
	});
	Shot(TEXT("feat_notice"));
	Do(TEXT("once"), 5.5f, [=]() { S->GM->Story->Count(TTFeat::Count::Photos, 7); }, [=]()
	{
		ATTStoryDirector::FNotice Now;
		S->Check(TEXT("it is shown once"), !S->GM->Story->GetNotice(Now) && Who()->CountFeats() == 1, Now.Title);
		for (const TTFeat::Count C : {TTFeat::Count::Shots, TTFeat::Count::Machines}) S->GM->Story->Count(C, 60);
		S->GM->Story->Count(TTFeat::Count::Hits, 21);
		S->GM->Story->Count(TTFeat::Count::Seconds, 7500);
	});
	Do(TEXT("pause"), 0.4f, [=]() { Tap(EKeys::Escape); }, [=]()
	{
		S->Check(TEXT("the pause menu leads to the records"), Page().GetScreen() == ETTScreen::Pause && Choose(FTTMenu::RecordsLabel()), TEXT(""));
		Tap(EKeys::Enter);
		S->Check(TEXT("they open"), Page().GetScreen() == ETTScreen::Records, TEXT(""));
	});
	Shot(TEXT("feat_records"));
	Do(TEXT("the keys"), 0.4f, [=]() { Tap(EKeys::Escape); Page().Open(ETTScreen::Settings); }, [=]()
	{
		S->Check(TEXT("the settings lead to the keys"), Choose(FTTMenu::KeysLabel()), TEXT(""));
		Tap(EKeys::Enter);
		S->Check(TEXT("every action has a row there"), Page().GetScreen() == ETTScreen::Keys && Page().Items.Num() == TTKey::Actions + 2, FString::FromInt(Page().Items.Num()));
	});
	Shot(TEXT("feat_keys"));
	Do(TEXT("another key"), 0.2f, nullptr, [=]()
	{
		Choose(TEXT("TIME TORCH"));
		Tap(EKeys::Enter);
		S->Check(TEXT("the row waits for a key"), Page().Items[Page().Selected].Value == TEXT("..."), Page().Items[Page().Selected].Value);
		Tap(EKeys::Escape);
		S->Check(TEXT("Esc leaves it as it is"), Page().GetScreen() == ETTScreen::Keys && Page().Items[Page().Selected].Value == TEXT("Q"), Page().Items[Page().Selected].Value);
		Tap(EKeys::Enter);
		Tap(EKeys::J);
		S->Check(TEXT("the torch gets the key J"), Page().Items[Page().Selected].Value == TEXT("J"), Page().Items[Page().Selected].Value);
		Choose(TEXT("CROUCH"));
		Tap(EKeys::Enter);
		Tap(EKeys::J);
		S->Check(TEXT("two actions never share a key: they change places"), FString(TTKey::NameOf(Who()->Keys, TTKey::Action::Crouch)) == TEXT("J") && FString(TTKey::NameOf(Who()->Keys, TTKey::Action::Torch)) == TEXT("X"),
			FString(TTKey::NameOf(Who()->Keys, TTKey::Action::Torch)));
	});
	Do(TEXT("back in the street"), 0.5f, [=]() { for (int32 K = 0; K < 6 && Page().IsOpen(); ++K) Tap(EKeys::Escape); }, [=]()
	{
		S->Check(TEXT("the game goes on"), !Page().IsOpen() && !S->World->IsPaused(), TEXT(""));
		S->Key(EKeys::Q, IE_Pressed);
	});
	Do(TEXT("the old key"), 0.6f, nullptr, [=]()
	{
		S->Key(EKeys::Q, IE_Released);
		S->Check(TEXT("the old key does nothing any more"), S->GM->Story->GetTorchGlow() < 0.05f, FString::Printf(TEXT("%.2f"), S->GM->Story->GetTorchGlow()));
		S->Key(EKeys::X, IE_Pressed);
	});
	Do(TEXT("the new key"), 0.8f, nullptr, [=]()
	{
		S->Check(TEXT("the new one lights the torch"), S->GM->Story->GetTorchGlow() > 0.5f && !S->Player()->IsCrouching(), FString::Printf(TEXT("%.2f"), S->GM->Story->GetTorchGlow()));
		S->Key(EKeys::X, IE_Released);
	});
	Do(TEXT("crouch"), 1.2f, [=]() { Tap(EKeys::J); }, [=]()
	{
		S->Check(TEXT("and J crouches"), S->Player()->IsCrouching(), TEXT(""));
		Tap(EKeys::J);
		Page().Open(ETTScreen::Keys);
	});
	Do(TEXT("as in the beginning"), 0.3f, nullptr, [=]()
	{
		Choose(TEXT("ALL KEYS AS IN THE BEGINNING"));
		Tap(EKeys::Enter);
		S->Check(TEXT("one row brings all the keys back"), Who()->Keys == TTKey::First(), TEXT(""));
		Tap(EKeys::Escape);
		for (int32 K = 0; K < 6 && Page().IsOpen(); ++K) Tap(EKeys::Escape);
	});

	// Colors: the choice moves on through four kinds, and each one reaches the picture.
	static const TCHAR* const Names[] = {TEXT("color_all"), TEXT("color_green"), TEXT("color_red"), TEXT("color_blue")};
	for (int32 K = 0; K < UTTProfile::Sights; ++K)
	{
		Do(TEXT("colors"), 0.3f, [=]() { Page().Open(ETTScreen::Settings); }, [=]()
		{
			S->Check(TEXT("the settings know the color vision"), Choose(FTTMenu::ColorLabel()) && Who()->ColorSight == K, FString::Printf(TEXT("%d: %s"), K, *Page().Items[Page().Selected].Value));
		});
		Shot(Names[K]);
		Do(TEXT("the next colors"), 0.2f, nullptr, [=]()
		{
			Choose(FTTMenu::ColorLabel());
			Tap(EKeys::Right);
			for (int32 J = 0; J < 6 && Page().IsOpen(); ++J) Tap(EKeys::Escape);
		});
	}

	// The rule of the snow, compared with home.
	const auto Run = [=](const TCHAR* Name, TFunction<void()> End)
	{
		Do(Name, 1.5f, [=]() { S->Teleport(Street, 0.f); S->Key(EKeys::W, IE_Pressed); S->Key(EKeys::LeftShift, IE_Pressed); }, [=]()
		{
			End();
			S->Key(EKeys::LeftShift, IE_Released);
			S->Key(EKeys::W, IE_Released);
		});
	};
	Run(TEXT("run at home"), [=]() { N->Home = Fast(); });
	Do(TEXT("journey"), 1.f, [=]() { Who()->Map = 1; Who()->Travel(S->World, 1); }, nullptr);
	Do(TEXT("arrival"), 4.f, [=]()
	{
		S->Player()->SetCanBeDamaged(false);
		S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
		S->GM->Story->TellRule(); // as on arrival; the tests go without the words of the radio
	}, [=]()
	{
		ATTStoryDirector::FNotice Now;
		const bool bShown = S->GM->Story->GetNotice(Now);
		S->Check(TEXT("on another map its rule is told"), TTMap::Chosen() == 1 && bShown && Now.Head == TEXT("THE RULE OF THIS MAP") && Now.Title == TEXT("SOFT SNOW"), Now.Head + TEXT(": ") + Now.Title);
		S->Check(TEXT("the achievement came along"), Who()->CountFeats() == 1, FString::FromInt(Who()->CountFeats()));
	});
	Shot(TEXT("feat_rule"));
	Run(TEXT("run in the snow"), [=]()
	{
		S->Check(TEXT("in the snow one runs a tenth slower"), N->Home > 400.0 && FMath::Abs(Fast() / N->Home - TTRule::At(1).Pace) < 0.03, FString::Printf(TEXT("%.0f and %.0f cm/s"), N->Home, Fast()));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Every kind of vehicle (TTCarLogic.h) on the empty strip south of the city: getting on, going, stopping, turning, getting off. -Shots=folder: with pictures.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTCarsTest, "TimeTorch.Cars.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTCarsTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	S->Player()->SetCanBeDamaged(false);
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [=](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		const FString Path = Folder / (Name + TEXT(".png"));
		Do(TEXT("picture"), 0.4f, [Path]() { FScreenshotRequest::RequestScreenshot(Path, true, false); }, nullptr);
	};
	struct FNotes { float Fast = 0.f, Lean = 0.f, Fold = 0.f, Slope = 0.f, Yaw = 0.f; FVector At = FVector::ZeroVector; int32 Known = 0; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	const double X = -(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 700.0);
	const auto Watch = [=](int32 Rounds) { for (int32 K = 0; K < Rounds; ++K) Do(TEXT("watch"), 0.1f, nullptr, [=]()
	{
		const ATTVehicle* V = S->Car.Get();
		if (!V) return;
		N->Fast = FMath::Max(N->Fast, V->GetSpeedKmh());
		N->Fold = FMath::Max(N->Fold, FMath::Abs(V->GetFold()));
		N->Slope = FMath::Max(N->Slope, static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(V->GetActorUpVector().Z, -1.0, 1.0)))));
		N->Lean = FMath::Max(N->Lean, FMath::Abs(static_cast<float>(V->GetSeat()->GetRelativeRotation().Roll)));
	}); };
	for (int32 Model = 0; Model < TTCar::Count; ++Model)
	{
		const TTCar::Kind& K = TTCar::Of(Model);
		const FString Name = UTF8_TO_TCHAR(K.Name);
		const bool bBike = TTCar::IsBike(Model), bOpen = K.Driver != TTCar::Seat::Hidden;
		const auto Check = [=](const TCHAR* What, bool bOk, const FString& Detail) { S->Check(*(Name + TEXT(": ") + What), bOk, Detail); };
		Do(TEXT("bring it"), 1.6f, [=]()
		{
			*N = FNotes();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ATTVehicle* V = S->World->SpawnActor<ATTVehicle>(ATTVehicle::StaticClass(), FVector(X, -24000.0, 90.0), FRotator(0.f, 90.f, 0.f), Params);
			V->SetupLook(false, FLinearColor(0.35f, 0.03f, 0.02f), Model, FLinearColor(0.6f, 0.6f, 0.62f));
			S->Car = V;
			S->Teleport(FVector(X + K.Wide + 90.0, -24000.0, 120.0), 180.f);
		}, [=]()
		{
			const ATTVehicle* V = S->Car.Get();
			const UTTHumanAnim* Anim = Cast<UTTHumanAnim>(S->Player()->GetMesh()->GetAnimInstance());
			Check(TEXT("stands on its wheels"), V && FMath::Abs(V->GetActorLocation().Z - 70.0) < 9.0 && V->GetActorUpVector().Z > 0.995 && V->GetSpeedKmh() < 2.f, V ? FString::Printf(TEXT("%s, %.1f km/h"), *V->GetActorLocation().ToCompactString(), V->GetSpeedKmh()) : TEXT("gone"));
			Check(TEXT("the player can take it"), S->Player()->GetNearbyVehicle() == V && Anim && !Anim->Pose.Seat, FString());
			S->Key(EKeys::F, IE_Pressed);
		});
		Do(TEXT("get in"), 0.6f, [=]() { S->Key(EKeys::F, IE_Released); }, [=]()
		{
			ATTVehicle* V = S->Car.Get();
			ATTPlayerCharacter* Who = S->Player();
			Check(TEXT("the player is on it"), V && Who && V->GetPlayerDriver() == Who, FString());
			if (!V || !Who) return;
			Check(TEXT("who sits in the open is seen"), Who->IsHidden() != bOpen && Who->IsRiding() == bOpen, FString::Printf(TEXT("hidden %d, riding %d"), Who->IsHidden(), Who->IsRiding()));
			if (bOpen && Who->GetMesh()->GetSkeletalMeshAsset())
			{
				// Where the bones really are, seen from the vehicle.
				const FTransform Frame = V->GetSeat()->GetComponentTransform();
				const auto Off = [&](const TCHAR* Bone, const FVector& Wanted) { return FVector::Dist(Frame.InverseTransformPositionNoScale(Who->GetMesh()->GetBoneLocation(Bone)), Wanted); };
				const double Hip = Off(TEXT("pelvis"), FVector(K.HipX, K.HipY, K.HipZ));
				const double Hands = FMath::Max(Off(TEXT("hand_l"), FVector(K.HandX - 7.0, K.HipY - K.HandY, K.HandZ + 4.0)), Off(TEXT("hand_r"), FVector(K.HandX - 7.0, K.HipY + K.HandY, K.HandZ + 4.0)));
				const double Soles = FMath::Max(Off(TEXT("foot_l"), FVector(K.FootX, K.HipY - K.FootY, K.FootZ + 10.0)), Off(TEXT("foot_r"), FVector(K.FootX, K.HipY + K.FootY, K.FootZ + 10.0)));
				Check(TEXT("sits on the seat, the hands at the bars, the feet on the rests"), Hip < 4.0 && Hands < 7.0 && Soles < 7.0, FString::Printf(TEXT("%.1f, %.1f, %.1f cm away"), Hip, Hands, Soles));
			}
			S->World->GetFirstPlayerController()->SetControlRotation(FRotator(-12.f, 90.f + 145.f, 0.f));
		});
		Shot(FString::Printf(TEXT("car%02d_a"), Model));
		Do(TEXT("go"), 0.1f, [=]() { N->Yaw = S->Car.IsValid() ? S->Car->GetActorRotation().Yaw : 0.f; S->World->GetFirstPlayerController()->SetControlRotation(FRotator(-10.f, 90.f, 0.f)); S->Key(EKeys::W, IE_Pressed); }, nullptr);
		Watch(60);
		Do(TEXT("fast"), 0.05f, nullptr, [=]()
		{
			const ATTVehicle* V = S->Car.Get();
			if (!V) return;
			// What the table says after six seconds, without the friction.
			double Wanted = 0.0;
			for (int32 T = 0; T < 360; ++T) Wanted += (K.Push - TTCar::Drag(K) * Wanted * Wanted) / 60.0;
			Check(TEXT("goes as fast as its motor is strong"), N->Fast > Wanted * 3.6 * 0.82 && N->Fast < Wanted * 3.6 * 1.05, FString::Printf(TEXT("%.0f km/h after 6 s, %.0f by the table"), N->Fast, Wanted * 3.6));
			Check(TEXT("runs straight and upright"), FMath::Abs(FRotator::NormalizeAxis(V->GetActorRotation().Yaw - N->Yaw)) < 6.f && N->Slope < 9.f && N->Fold < 4.f, FString::Printf(TEXT("%.1f degrees off, tilted %.1f, trailer %.1f"), FRotator::NormalizeAxis(V->GetActorRotation().Yaw - N->Yaw), N->Slope, N->Fold));
			N->At = V->GetActorLocation();
			S->Key(EKeys::W, IE_Released);
			S->Key(EKeys::SpaceBar, IE_Pressed);
		});
		Watch(60);
		Do(TEXT("stopped"), 0.05f, nullptr, [=]()
		{
			const ATTVehicle* V = S->Car.Get();
			if (!V) return;
			Check(TEXT("stops, and stays upright"), V->GetSpeedKmh() < 4.f && N->Slope < 12.f && N->Fold < 25.f, FString::Printf(TEXT("%.0f km/h after %.0f m, tilted %.1f, trailer %.1f"), V->GetSpeedKmh(), FVector::Dist2D(V->GetActorLocation(), N->At) / 100.0, N->Slope, N->Fold));
			S->Key(EKeys::SpaceBar, IE_Released);
			S->Car->SetActorLocationAndRotation(FVector(X, -24000.0, V->GetActorLocation().Z), FRotator(0.f, 90.f, 0.f), false, nullptr, ETeleportType::ResetPhysics); // a motorcycle would be in the city by now
			N->Lean = N->Fold = N->Slope = 0.f;
			S->Key(EKeys::W, IE_Pressed);
		});
		Watch(18);
		Do(TEXT("turn"), 0.05f, [=]() { N->Yaw = S->Car.IsValid() ? S->Car->GetActorRotation().Yaw : 0.f; S->Key(EKeys::D, IE_Pressed); }, nullptr);
		Watch(12);
		Shot(FString::Printf(TEXT("car%02d_b"), Model));
		Do(TEXT("turned"), 0.05f, nullptr, [=]()
		{
			const ATTVehicle* V = S->Car.Get();
			if (!V) return;
			const float Turned = FRotator::NormalizeAxis(V->GetActorRotation().Yaw - N->Yaw);
			Check(TEXT("turns to the right and stays upright"), Turned > 12.f && N->Slope < 14.f, FString::Printf(TEXT("%.0f degrees, tilted %.1f"), Turned, N->Slope));
			Check(bBike ? TEXT("leans into the curve") : TEXT("does not lean like a bike"), bBike ? N->Lean > 8.f && N->Lean < 45.f : N->Lean < 1.f, FString::Printf(TEXT("%.0f degrees"), N->Lean));
			if (K.Trailer >= 0) Check(TEXT("the trailer follows into the curve"), N->Fold > 4.f && N->Fold < 73.f, FString::Printf(TEXT("%.0f degrees"), N->Fold));
			S->Key(EKeys::W, IE_Released);
			S->Key(EKeys::D, IE_Released);
			S->Key(EKeys::SpaceBar, IE_Pressed);
		});
		Do(TEXT("stop"), 3.f, nullptr, [=]() { S->Key(EKeys::SpaceBar, IE_Released); S->Key(EKeys::F, IE_Pressed); });
		Do(TEXT("get off"), 1.f, [=]() { S->Key(EKeys::F, IE_Released); }, [=]()
		{
			ATTVehicle* V = S->Car.Get();
			const ATTPlayerCharacter* Who = S->Player();
			const float Off = V ? V->DistanceTo(Who->GetActorLocation()) : -1.f;
			Check(TEXT("the player stands beside it"), V && !Who->IsInVehicle() && !Who->IsHidden() && !Who->IsRiding() && Who->GetCharacterMovement()->IsMovingOnGround() && Off > 20.f && Off < 260.f, FString::Printf(TEXT("%.0f cm away"), Off));
			if (V) V->Destroy();
		});
	}
	// ---- somebody else on a bike ----
	Do(TEXT("a rider"), 1.f, [=]()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTVehicle* V = S->World->SpawnActor<ATTVehicle>(ATTVehicle::StaticClass(), FVector(X, -20000.0, 90.0), FRotator(0.f, 90.f, 0.f), Params);
		V->SetupLook(false, FLinearColor(0.02f, 0.1f, 0.4f), TTCar::Motorcycle);
		V->StartLaneDriving(ETTDriveMode::Traffic, TTLogic::Node(4, 4), TTLogic::Node(4, 5));
		V->SetActorTickEnabled(false);
		S->GM->Traffic->PutRider(V);
		S->Car = V;
		S->Teleport(FVector(X + 200.0, -20000.0, 120.0), 180.f);
	}, [=]()
	{
		const ATTVehicle* V = S->Car.Get();
		const ATTPedestrian* Rider = V ? V->GetRider() : nullptr;
		S->Check(TEXT("somebody sits on it"), Rider && !Rider->IsHidden() && Rider->IsRiding() && FVector::Dist2D(Rider->GetActorLocation(), V->GetActorLocation()) < 60.0, FString());
		N->Known = Rider ? Rider->GetUniqueID() : 0;
		S->Key(EKeys::F, IE_Pressed);
	});
	Shot(TEXT("car_rider"));
	Do(TEXT("taken"), 0.6f, [=]() { S->Key(EKeys::F, IE_Released); }, [=]()
	{
		ATTVehicle* V = S->Car.Get();
		const ATTPedestrian* Out = nullptr;
		for (TActorIterator<ATTPedestrian> It(S->World); It; ++It) if (static_cast<int32>(It->GetUniqueID()) == N->Known) Out = *It;
		S->Check(TEXT("the player takes it, and the same person stands beside it"), V && V->GetPlayerDriver() == S->Player() && !V->GetRider() && Out && !Out->IsRiding() && !Out->GetAttachParentActor() && V->DistanceTo(Out->GetActorLocation()) > 10.f, Out ? Out->GetActorLocation().ToCompactString() : TEXT("nobody"));
		if (V) V->SetActorTickEnabled(true);
		S->Key(EKeys::F, IE_Pressed);
	});
	Do(TEXT("off"), 0.5f, [=]() { S->Key(EKeys::F, IE_Released); }, [=]() { if (S->Car.IsValid()) S->Car->Destroy(); });
	// ---- what is on the way in the city ----
	Do(TEXT("the traffic"), 45.f, [=]() { S->Teleport(TT::ToVector(TTLogic::BlockLoop(4, 4)[0], 120.0)); }, [=]()
	{
		int32 Cars = 0, Bikes = 0, Riders = 0, Trucks = 0, Long = 0, Off = 0;
		TSet<int32> Kinds;
		for (TActorIterator<ATTVehicle> It(S->World); It; ++It)
		{
			const TTCar::Kind& K = It->GetKind();
			++Cars;
			Kinds.Add(It->GetModel());
			Long += K.Trailer >= 0 ? 1 : 0;
			Trucks += K.Sound == TTCar::Motor::Truck ? 1 : 0;
			Off += It->IsUpsideDown() || It->GetActorLocation().Z < -50.0 ? 1 : 0;
			if (TTCar::IsBike(It->GetModel()) && It->HasAIDriver()) { ++Bikes; Riders += It->GetRider() ? 1 : 0; }
		}
		S->Check(TEXT("many kinds are on the way"), Kinds.Num() >= 7 && Trucks > 0, FString::Printf(TEXT("%d vehicles of %d kinds, %d trucks, %d with a trailer, %d bikes"), Cars, Kinds.Num(), Trucks, Long, Bikes));
		S->Check(TEXT("nobody's bike drives alone, and all stand on their wheels"), Riders == Bikes && Off == 0 && Long <= TTCar::MaxLong, FString::Printf(TEXT("%d of %d, %d fallen"), Riders, Bikes, Off));
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// Faces (TTFaceLogic.h, M_Face, M_Screen): many different ones, and what happens to somebody is seen in them.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTFacesTest, "TimeTorch.Faces.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTFacesTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [=](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		const FString Path = Folder / (Name + TEXT(".png"));
		Do(TEXT("picture"), 0.5f, [Path]() { FScreenshotRequest::RequestScreenshot(Path, false, false); }, nullptr);
	};
	using TTFace::Mood;
	using TTWeapons::RobberType;
	const FVector Beach(-(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5 + 700.0), -20000.0, 100.0);
	ACameraActor* Eye = S->World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity);
	Eye->GetCameraComponent()->bConstrainAspectRatio = false;
	TSharedPtr<TArray<TWeakObjectPtr<ATTHumanBase>>> All = MakeShared<TArray<TWeakObjectPtr<ATTHumanBase>>>();
	const auto Clear = [=]() { for (const TWeakObjectPtr<ATTHumanBase>& H : *All) if (H.IsValid()) H->Destroy(); All->Reset(); };
	// Two rows of heads in front of the camera; the bodies of the lower one are below the sand.
	const auto At = [=](int32 K, int32 Cols) { return Beach + FVector((K % Cols - (Cols - 1) * 0.5) * 34.0 * -1.0, (K / Cols) * -26.0, 130.0 - (K / Cols) * 36.0); };
	const auto Stand = [=](UClass* Class, int32 K, int32 Cols, TFunctionRef<void(ATTHumanBase*)> Before)
	{
		ATTHumanBase* H = S->World->SpawnActorDeferred<ATTHumanBase>(Class, FTransform(FRotator(0.0, -90.0, 0.0), At(K, Cols)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Before(H);
		H->FinishSpawning(FTransform(FRotator(0.0, -90.0, 0.0), At(K, Cols)));
		H->SetActorEnableCollision(false);
		H->GetCharacterMovement()->DisableMovement();
		H->SetActorTickEnabled(false);
		All->Add(H);
		return H;
	};
	const auto Watch = [=](int32 Cols) { Eye->SetActorLocationAndRotation(Beach + FVector(0.0, -14.0 - 26.0 * Cols, 200.0), FRotator(-3.0, 90.0, 0.0)); Eye->GetCameraComponent()->SetFieldOfView(62.f); S->World->GetFirstPlayerController()->SetViewTarget(Eye); };
	const auto OfPeople = [=](int32 K, bool bWoman) { ATTHumanBase* H = Stand(ATTPedestrian::StaticClass(), K, 5, [](ATTHumanBase*) {}); Cast<ATTPedestrian>(H)->BecomeBody(bWoman, 100 + K * 7); return H; };

	Do(TEXT("on the beach"), 0.5f, [=]() { S->Teleport(Beach + FVector(600.0, -900.0, 20.0), 90.f); S->World->GetFirstPlayerController()->SetControlRotation(FRotator(-5.f, 90.f, 0.f)); if (AHUD* Hud = S->World->GetFirstPlayerController()->GetHUD(); Hud && !Folder.IsEmpty()) Hud->bShowHUD = false; }, nullptr);
	for (const bool bWoman : {true, false})
	{
		Do(TEXT("people"), 1.5f, [=]() { Clear(); Watch(5); for (int32 K = 0; K < 10; ++K) OfPeople(K, bWoman); }, [=]()
		{
			TSet<FString> Heads;
			int32 Same = 0;
			for (const auto& A : *All)
			{
				Heads.Add(A->GetHeadName());
				for (const auto& B : *All) Same += &A != &B && FMemory::Memcmp(A->GetFace().Shape, B->GetFace().Shape, sizeof(A->GetFace().Shape)) == 0 ? 1 : 0;
			}
			S->Check(bWoman ? TEXT("ten women: other hair, and no two faces alike") : TEXT("ten men: other hair, and no two faces alike"), All->Num() == 10 && Heads.Num() >= 4 && Same == 0, FString::Join(Heads.Array(), TEXT(" ")));
		});
		Shot(bWoman ? TEXT("f1_women") : TEXT("f2_men"));
	}
	Do(TEXT("moods"), 1.5f, [=]()
	{
		Clear(); Watch(6);
		for (int32 K = 0; K < 12; ++K)
		{
			ATTPedestrian* H = Cast<ATTPedestrian>(Stand(ATTPedestrian::StaticClass(), K, 6, [](ATTHumanBase*) {}));
			H->BecomeBody(K % 2 == 1, 512);
			H->ShowMood(static_cast<Mood>(K), true);
		}
	}, [=]()
	{
		int32 Right = 0;
		for (int32 K = 0; K < All->Num(); ++K) Right += (*All)[K]->GetMoodShown() == static_cast<Mood>(K) ? 1 : 0;
		S->Check(TEXT("twelve moods"), Right == static_cast<int32>(Mood::Count), FString::FromInt(Right));
	});
	Shot(TEXT("f3_moods"));
	Do(TEXT("those who sleep"), 1.5f, [=]()
	{
		Clear(); Watch(5);
		for (int32 K = 0; K < 10; ++K)
		{
			ATTZombie* Z = Cast<ATTZombie>(Stand(ATTZombie::StaticClass(), K, 5, [](ATTHumanBase*) {}));
			Z->SetFace(900 + K * 7);
			TTStory::Difficulty Skill = TTStory::ForVault(1, 5);
			Skill.Size = 1.0;
			Z->SetupInStreet(static_cast<RobberType>(K % 8), Skill, K);
			Z->SetActorLocation(At(K, 5));
			if (K % 3 == 1) Z->Alert(Beach, false);
			Z->ShowMood(K % 3 == 1 ? Mood::Anger : K % 3 == 2 ? Mood::Shout : Mood::Tired, true);
		}
	}, nullptr);
	Shot(TEXT("f4_sleepers"));
	Do(TEXT("machines"), 1.5f, [=]()
	{
		Clear(); Watch(5);
		for (int32 K = 0; K < 10; ++K)
		{
			ATTRobber* R = Cast<ATTRobber>(Stand(ATTRobber::StaticClass(), K, 5, [](ATTHumanBase*) {}));
			TTStory::Difficulty Skill = TTStory::ForVault(1, 5);
			Skill.Size = 1.0;
			R->SetFace(900 + K * 7);
			R->Setup(static_cast<RobberType>(K % 9), TTMaze::Cell(), nullptr, Skill, K);
			R->SetActorLocation(At(K, 5));
			if (K % 3 == 1) R->Alert(Beach, false);
			static const Mood Moods[] = {Mood::Calm, Mood::Surprise, Mood::Anger, Mood::Laugh, Mood::Pain};
			R->ShowMood(Moods[K % 5], true);
		}
	}, [=]()
	{
		TSet<FString> Fronts;
		for (const auto& A : *All) Fronts.Add(A->GetHeadName());
		S->Check(TEXT("the machines have different fronts"), Fronts.Num() >= 4, FString::Join(Fronts.Array(), TEXT(" ")));
	});
	Shot(TEXT("f5_machines"));
	Do(TEXT("the faces of the player"), 1.5f, [=]()
	{
		Clear(); Watch(5);
		for (int32 K = 0; K < 10; ++K)
		{
			ATTPedestrian* H = Cast<ATTPedestrian>(Stand(ATTPedestrian::StaticClass(), K, 5, [](ATTHumanBase*) {}));
			H->BecomeBody(K >= 5, 1, K % 5 + (K >= 5 ? 3 : 0));
		}
	}, nullptr);
	Shot(TEXT("f6_own"));

	// ---- what happens is seen ----
	Do(TEXT("somebody calm"), 0.6f, [=]()
	{
		Clear();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTPedestrian* H = S->World->SpawnActor<ATTPedestrian>(ATTPedestrian::StaticClass(), Beach + FVector(0.0, 300.0, 0.0), FRotator(0.f, -90.f, 0.f), Params);
		All->Add(H);
		Watch(5);
	}, [=]()
	{
		ATTPedestrian* H = Cast<ATTPedestrian>((*All)[0].Get());
		const Mood M = H->GetMoodShown();
		S->Check(TEXT("nothing happens: the face that it always has"), M == H->GetFace().Rests || M == Mood::Smile, FString::FromInt(static_cast<int32>(M)));
		H->Panic(Beach, 8.f);
	});
	Do(TEXT("a fright"), 0.3f, nullptr, [=]() { S->Check(TEXT("a fright, first with big eyes"), (*All)[0]->GetMoodShown() == Mood::Surprise, FString::FromInt(static_cast<int32>((*All)[0]->GetMoodShown()))); });
	Do(TEXT("runs"), 0.8f, nullptr, [=]()
	{
		ATTPedestrian* H = Cast<ATTPedestrian>((*All)[0].Get());
		S->Check(TEXT("and then in fear"), H->GetMoodShown() == Mood::Fear, FString::FromInt(static_cast<int32>(H->GetMoodShown())));
		H->Flinch(Beach);
	});
	Do(TEXT("a blow"), 0.2f, nullptr, [=]() { S->Check(TEXT("a blow hurts"), (*All)[0]->GetMoodShown() == Mood::Pain, FString::FromInt(static_cast<int32>((*All)[0]->GetMoodShown()))); });
	Do(TEXT("a machine"), 0.8f, [=]()
	{
		Clear();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATTRobber* R = S->World->SpawnActor<ATTRobber>(ATTRobber::StaticClass(), Beach + FVector(0.0, 300.0, 0.0), FRotator(0.f, -90.f, 0.f), Params);
		R->Setup(RobberType::Thug, TTMaze::Cell(), nullptr, TTStory::ForVault(1, 5), 1);
		All->Add(R);
	}, [=]() { S->Check(TEXT("a machine on patrol is calm"), (*All)[0]->GetMoodShown() == Mood::Calm, FString()); Cast<ATTRobber>((*All)[0].Get())->Alert(Beach, false); });
	Do(TEXT("it has seen somebody"), 0.3f, nullptr, [=]() { S->Check(TEXT("it is startled when it notices somebody"), (*All)[0]->GetMoodShown() == Mood::Surprise, FString::FromInt(static_cast<int32>((*All)[0]->GetMoodShown()))); });
	Do(TEXT("it is after them"), 0.9f, nullptr, [=]()
	{
		const Mood M = (*All)[0]->GetMoodShown();
		S->Check(TEXT("then it is angry"), M == Mood::Anger, FString::FromInt(static_cast<int32>(M)));
		UGameplayStatics::ApplyDamage((*All)[0].Get(), 1.f, S->World->GetFirstPlayerController(), S->Player(), UDamageType::StaticClass());
	});
	Do(TEXT("hit"), 0.2f, nullptr, [=]() { S->Check(TEXT("a hit is seen in its front"), (*All)[0]->GetMoodShown() == Mood::Pain, FString()); UGameplayStatics::ApplyDamage((*All)[0].Get(), 1e5f, S->World->GetFirstPlayerController(), S->Player(), UDamageType::StaticClass()); });
	Do(TEXT("off"), 0.3f, nullptr, [=]() { if (All->Num() && (*All)[0].IsValid()) S->Check(TEXT("and it goes dark when it is off"), (*All)[0]->GetMoodShown() == Mood::Asleep, FString()); });
	Do(TEXT("the player"), 0.4f, [=]() { Clear(); S->World->GetFirstPlayerController()->SetViewTarget(S->Player()); S->Key(EKeys::RightMouseButton, IE_Pressed); }, [=]()
	{
		S->Check(TEXT("the player looks sharply while aiming"), S->Player()->GetMoodShown() == Mood::Focus, FString::FromInt(static_cast<int32>(S->Player()->GetMoodShown())));
		S->Key(EKeys::RightMouseButton, IE_Released);
		S->Player()->Flinch(Beach);
	});
	Do(TEXT("the player is hit"), 0.2f, nullptr, [=]() { S->Check(TEXT("and it hurts"), S->Player()->GetMoodShown() == Mood::Pain, FString()); Eye->Destroy(); });
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---------------------------------------------------------------------------------------------
// The special kinds (TTKindLogic.h, TTKinds.cpp), one after the other on a straight piece of the maze. Options as for the zombies.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTKindsTest, "TimeTorch.Kinds.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTKindsTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->Player()->SetCanBeDamaged(false);
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Shot = [=](const TCHAR* Name)
	{
		if (Folder.IsEmpty()) return;
		const FString Path = Folder / (FString(Name) + TEXT(".png"));
		Do(TEXT("picture"), 0.4f, [Path]() { FScreenshotRequest::RequestScreenshot(Path, true, false); }, nullptr);
	};
	using TTWeapons::RobberType;
	struct FNotes { FVector Here = FVector::ZeroVector, Way = FVector::ForwardVector; double Far = 0.0; TWeakObjectPtr<ATTRobber> One, Two; float Was = 0.f, Low = 0.f; int32 Beams = 0, Shots = 0, Lines = 0; bool bBeam = false; double Off = 0.0; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();

	// The longest straight piece of the maze.
	const auto Straight = [=]()
	{
		const TTMaze::Maze& Maze = S->GM->Mission->GetMaze();
		N->Far = 0.0;
		for (int32 I = 0; I < Maze.W; ++I) for (int32 J = 0; J < Maze.H; ++J) for (int32 Turn = 0; Turn < 4; ++Turn)
		{
			const FVector At = S->GM->Mission->CellWorld(TTMaze::Cell(I, J)), Way = FRotator(0.0, 90.0 * Turn, 0.0).Vector();
			FHitResult Hit;
			const FVector From(At.X, At.Y, TTMaze::FloorTop + 45.0);
			const double Free = S->World->SweepSingleByObjectType(Hit, From, From + Way * 2400.0, FQuat::Identity, TT::StaticObjects(), FCollisionShape::MakeSphere(28.f)) ? Hit.Distance : 2400.0;
			if (Free > N->Far && S->GM->Mission->IsInMaze(From + Way * (Free - 60.0))) { N->Far = Free; N->Here = At; N->Way = Way; }
		}
	};
	// One of a kind at the end of it, the player so many cm away; everybody else sleeps far below.
	const auto Put = [=](RobberType Type, double Away, bool bSecond)
	{
		N->One = N->Two = nullptr;
		N->Beams = N->Shots = N->Lines = 0;
		N->Low = 1e9f;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It)
		{
			if (It->IsDead()) continue;
			const bool bOne = !N->One.IsValid() && It->GetType() == Type, bTwo = !bOne && bSecond && !N->Two.IsValid() && It->GetType() == RobberType::Thug;
			It->SetActorTickEnabled(bOne);
			if (bOne) N->One = *It;
			if (bTwo) N->Two = *It;
			if (!bOne && !bTwo) It->SetActorLocation(FVector(It->GetActorLocation().X, It->GetActorLocation().Y, -2500.0), false, nullptr, ETeleportType::TeleportPhysics);
		}
		const double Yaw = N->Way.Rotation().Yaw;
		if (ATTRobber* R = N->One.Get())
		{
			R->SetActorLocationAndRotation(FVector(N->Here.X, N->Here.Y, TTMaze::FloorTop + 98.0 * R->GetActorScale3D().Z), FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
			R->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		const FVector There = FVector(N->Here.X, N->Here.Y, TTMaze::FloorTop + 98.0) + N->Way * Away;
		S->Teleport(There, static_cast<float>(Yaw + 180.0));
		if (ATTRobber* R = N->One.Get()) R->Inform(There);
	};
	const auto Look = [=](int32 Rounds, TFunction<void()> Each) { for (int32 K = 0; K < Rounds; ++K) Do(TEXT("watch"), 0.1f, nullptr, Each); };
	const auto Struck = [=](ATTRobber* R, const FVector& From, float Damage)
	{
		FHitResult Hit;
		Hit.ImpactPoint = Hit.Location = R->GetActorLocation();
		UGameplayStatics::ApplyPointDamage(R, Damage, (R->GetActorLocation() - From).GetSafeNormal(), Hit, S->World->GetFirstPlayerController(), S->Player(), UDamageType::StaticClass());
	};

	Do(TEXT("a crew with every kind"), 5.f, [=]() { S->GM->Story->GetProfile()->Level = 17; S->GM->Story->GetProfile()->VaultsCleared = 2; S->GM->RestartVault(); }, [=]()
	{
		TSet<int32> Kinds;
		for (const TWeakObjectPtr<ATTRobber>& R : S->GM->Mission->GetRobbers()) if (R.IsValid()) Kinds.Add(static_cast<int32>(R->GetType()));
		S->Check(TEXT("a large crew has every kind"), Kinds.Num() == static_cast<int32>(RobberType::Count), FString::FromInt(Kinds.Num()));
		Straight();
		S->Check(TEXT("there is a long straight piece"), N->Far > 1300.0, FString::Printf(TEXT("%.0f cm"), N->Far));
	});

	// The sniper: a beam before every shot.
	Do(TEXT("sniper"), 0.2f, [=]() { S->Player()->SetCanBeDamaged(true); Put(RobberType::Sniper, FMath::Min(1400.0, N->Far - 80.0), false); N->Was = S->Player()->GetHealth(); }, nullptr);
	Look(90, [=]()
	{
		const ATTRobber* R = N->One.Get();
		if (!R) return;
		N->Beams += R->Kind.IsAiming() && !N->bBeam;
		N->Shots += !R->Kind.IsAiming() && N->bBeam;
		N->bBeam = R->Kind.IsAiming();
		N->Low = FMath::Min(N->Low, S->Player()->GetHealth());
	});
	Shot(TEXT("kind_sniper"));
	Do(TEXT("sniper shot"), 0.1f, nullptr, [=]()
	{
		S->Check(TEXT("the sniper aims with a beam, and hits who stands still"), N->Beams > 0 && N->Shots > 0 && N->Low < N->Was, FString::Printf(TEXT("%d beams, %d shots, health %.0f to %.0f"), N->Beams, N->Shots, N->Was, N->Low));
		S->Player()->SetCanBeDamaged(false);
	});

	// The grenadier.
	Do(TEXT("grenadier"), 0.2f, [=]() { Put(RobberType::Grenadier, FMath::Min(1200.0, N->Far - 80.0), false); N->Off = 1e9; }, nullptr);
	Look(130, [=]()
	{
		for (TActorIterator<ATTBlast> It(S->World); It; ++It) N->Off = FMath::Min(N->Off, FVector::Dist2D(It->GetActorLocation(), S->Player()->GetActorLocation()));
	});
	Do(TEXT("grenadier threw"), 0.1f, nullptr, [=]() { S->Check(TEXT("the grenadier throws at who stands still"), N->One.IsValid() && N->One->Kind.GetThrown() > 0 && N->Off < 350.0, FString::Printf(TEXT("%d thrown, %.0f cm away"), N->One.IsValid() ? N->One->Kind.GetThrown() : -1, N->Off)); });

	// The shield.
	Do(TEXT("shield"), 0.3f, [=]() { Put(RobberType::Shield, 700.0, false); if (N->One.IsValid()) N->One->SetActorTickEnabled(false); }, nullptr);
	Shot(TEXT("kind_shield"));
	Do(TEXT("shield is hit"), 0.1f, nullptr, [=]()
	{
		ATTRobber* R = N->One.Get();
		if (!R) { S->Check(TEXT("there is a shield bearer"), false, TEXT("")); return; }
		const float Had = R->GetHealth();
		Struck(R, R->GetActorLocation() + R->GetActorForwardVector() * 700.0, 40.f);
		const float Front = R->GetHealth(), Left = R->Kind.GetShield();
		Struck(R, R->GetActorLocation() - R->GetActorForwardVector() * 700.0, 20.f);
		const float Back = R->GetHealth();
		Struck(R, R->GetActorLocation() + R->GetActorForwardVector() * 700.0, 5000.f);
		S->Check(TEXT("the shield stops what comes from the front"), Front == Had && Left < 1.f && Left > 0.5f, FString::Printf(TEXT("health %.0f of %.0f, shield %.2f"), Front, Had, Left));
		S->Check(TEXT("but not from behind"), Back < Front, FString::Printf(TEXT("%.0f of %.0f"), Back, Front));
		S->Check(TEXT("and it breaks"), !R->Kind.HasShield() && R->IsDead(), FString::Printf(TEXT("shield %d, down %d"), R->Kind.HasShield(), R->IsDead()));
	});

	// The medic.
	Do(TEXT("medic"), 0.2f, [=]()
	{
		Put(RobberType::Medic, N->Far - 80.0, true);
		if (ATTRobber* O = N->Two.Get())
		{
			O->SetActorLocation(FVector(N->Here.X, N->Here.Y, TTMaze::FloorTop + 98.0 * O->GetActorScale3D().Z) + N->Way * 700.0, false, nullptr, ETeleportType::TeleportPhysics);
			O->Wear(0.3f);
			N->Was = O->GetHealth();
		}
	}, nullptr);
	Look(100, [=]() { N->Lines += N->One.IsValid() && N->Two.IsValid() && FVector::Dist2D(N->One->GetActorLocation(), N->Two->GetActorLocation()) < TTKind::HealStands + 40.0; });
	Shot(TEXT("kind_medic"));
	Do(TEXT("medic repaired"), 0.1f, nullptr, [=]() { S->Check(TEXT("the medic goes to a damaged one and repairs it"), N->Two.IsValid() && N->Two->GetHealth() > N->Was + 20.f && N->Lines > 5, FString::Printf(TEXT("health %.0f to %.0f"), N->Was, N->Two.IsValid() ? N->Two->GetHealth() : -1.f)); });

	// The zombies.
	Do(TEXT("zombies"), 5.f, [=]() { S->GM->Story->GetProfile()->bZombies = true; S->GM->RestartVault(); S->GM->Story->ApplyMode(); }, [=]()
	{
		TSet<int32> Kinds;
		for (const TWeakObjectPtr<ATTRobber>& R : S->GM->Mission->GetRobbers()) if (R.IsValid()) Kinds.Add(static_cast<int32>(R->GetType()));
		S->Check(TEXT("the horde has its special ones"), Kinds.Contains(static_cast<int32>(TTKind::Screamer)) && Kinds.Contains(static_cast<int32>(TTKind::Spitter)) && Kinds.Contains(static_cast<int32>(TTKind::Bloater)), FString::FromInt(Kinds.Num()));
		Straight();
	});
	Do(TEXT("spitter"), 0.2f, [=]() { S->Player()->SetCanBeDamaged(true); Put(TTKind::Spitter, 900.0, false); N->Was = S->Player()->GetHealth(); }, nullptr);
	Look(70, [=]() { N->Low = FMath::Min(N->Low, S->Player()->GetHealth()); });
	Shot(TEXT("kind_spitter"));
	Do(TEXT("it spat"), 0.1f, nullptr, [=]()
	{
		S->Check(TEXT("the spitter hits who stands still from afar"), N->One.IsValid() && N->One->Kind.GetSpat() > 0 && N->Low < N->Was, FString::Printf(TEXT("%d times, health %.0f to %.0f"), N->One.IsValid() ? N->One->Kind.GetSpat() : -1, N->Was, N->Low));
		S->Player()->SetCanBeDamaged(false);
	});
	Do(TEXT("screamer"), 0.2f, [=]()
	{
		Put(TTKind::Screamer, 800.0, true);
		// Another one somewhere behind the walls.
		if (ATTRobber* O = N->Two.Get()) { O->SetActorTickEnabled(true); O->SetActorLocation(FVector(N->Here.X, N->Here.Y, TTMaze::FloorTop + 98.0) - N->Way * 100.0, false, nullptr, ETeleportType::TeleportPhysics); O->SetActorTickEnabled(false); }
	}, nullptr);
	Look(20, [=]() {});
	Do(TEXT("it screamed"), 0.1f, nullptr, [=]() { S->Check(TEXT("the screamer calls the others"), N->One.IsValid() && N->One->Kind.GetScreams() > 0 && N->Two.IsValid() && N->Two->IsHunting(), FString::Printf(TEXT("%d screams"), N->One.IsValid() ? N->One->Kind.GetScreams() : -1)); });
	Do(TEXT("bloater"), 0.3f, [=]()
	{
		S->Player()->SetCanBeDamaged(true);
		Put(TTKind::Bloater, 250.0, true);
		if (ATTRobber* O = N->Two.Get()) O->SetActorLocation(FVector(N->Here.X, N->Here.Y, TTMaze::FloorTop + 98.0 * O->GetActorScale3D().Z) + N->Way * 125.0, false, nullptr, ETeleportType::TeleportPhysics);
		N->Was = S->Player()->GetHealth();
	}, [=]()
	{
		if (ATTRobber* R = N->One.Get()) Struck(R, S->Player()->GetActorLocation(), 9000.f);
	});
	Do(TEXT("it burst"), 0.3f, nullptr, [=]()
	{
		S->Check(TEXT("the bloater bursts and hurts everybody around"), N->One.IsValid() && N->One->IsDead() && N->Two.IsValid() && (N->Two->IsDead() || N->Two->GetHealth() < N->Two->GetMaxHealth()) && S->Player()->GetHealth() < N->Was,
			FString::Printf(TEXT("the other one %.0f, player %.0f of %.0f"), N->Two.IsValid() ? N->Two->GetHealth() : -1.f, S->Player()->GetHealth(), N->Was));
		S->GM->Story->GetProfile()->bZombies = false;
	});
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---- The story campaign: it begins on the seventh floor, goes through five cities, and people talk to the player ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTTaleTest, "TimeTorch.Tale.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTTaleTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->bRealTime = S->bTravels = true;
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	int32 Acts = TTTale::Acts;
	FParse::Value(FCommandLine::Get(), TEXT("Acts="), Acts);
	struct FNotes
	{
		double Began = 0.0, GameBegan = 0.0, Up = -1.0, Hit = -1.0;
		float Health = 0.f;
		int32 Was = -1, Count = 0, Ticks = 0, Money = 0, Talks = 0, Lines = 0, Rewound = 0, Bosses = 0;
		FString Way, Clock;
		FVector Back = FVector::ZeroVector;
		TWeakObjectPtr<ATTPedestrian> Who;
		std::string Title;
	};
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	/** Again and again until it says true, at most this many seconds. */
	auto Until = [S, N](const TCHAR* Name, float Every, double Most, TFunction<bool()> Step)
	{
		// Seconds of the game: a busy computer needs longer for them.
		S->Steps.Add({Name, [S, N]() { N->Began = FPlatformTime::Seconds(); N->GameBegan = S->World->GetTimeSeconds(); }, 0.f, nullptr});
		S->Steps.Add({Name, nullptr, Every, [S, N, Most, Step]() { if (!Step() && S->World->GetTimeSeconds() - N->GameBegan < Most && FPlatformTime::Seconds() - N->Began < 4.0 * Most) --S->Index; }});
	};
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }, 0.4f, nullptr});
	};
	auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	auto Menu = [S]() -> FTTMenu& { return CastChecked<ATTPlayerController>(S->World->GetFirstPlayerController())->Menu; };
	auto Press = [Menu](const FString& Start)
	{
		FTTMenu& M = Menu();
		const int32 K = M.Items.IndexOfByPredicate([&Start](const FTTMenuItem& I) { return I.Label.StartsWith(Start); });
		if (K == INDEX_NONE) return false;
		M.Selected = K;
		TFunction<void(int32)> Act = M.Items[K].Act;
		Act(0);
		return true;
	};
	auto LevelOfPlayer = [S]() { const FVector At = S->Player()->GetActorLocation(); const int32 House = S->GM->Houses->At(At); return House == INDEX_NONE ? -1 : S->GM->Houses->LevelAt(House, At); };
	auto Spot = [S](int32 K) { const TTTale::Place& At = S->GM->Tale->GetPlaces()[K]; return ATTErrands::Spot(At) + FVector(0.0, 0.0, 96.0); };
	/** Beside somebody, with a free view, looking at them. */
	auto StepTo = [S](const AActor* Who)
	{
		const FVector At = Who->GetActorLocation();
		for (const double Away : {120.0, 95.0, 150.0, 75.0})
		{
			for (double A = 0.0; A < 360.0; A += 30.0)
			{
				const FVector Me = At + FRotator(0.0, A, 0.0).Vector() * Away;
				FHitResult Hit;
				FCollisionQueryParams Not(SCENE_QUERY_STAT(TTTaleTest), false, S->Player());
				Not.AddIgnoredActor(Who);
				if (!S->World->OverlapBlockingTestByChannel(Me, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(38.f, 84.f), Not) && !S->World->LineTraceSingleByChannel(Hit, Me, At, ECC_Visibility, Not)
					&& S->World->LineTraceSingleByChannel(Hit, Me, Me - FVector(0, 0, 160.0), ECC_Visibility, Not))
				{
					S->Teleport(Me, static_cast<float>((At - Me).Rotation().Yaw));
					return true;
				}
			}
		}
		return false;
	};

	Do(TEXT("title"), 1.f, [=]()
	{
		UTTProfile* Who = S->GM->Story->GetProfile();
		Who->Level = 0;
		Who->Map = 0;
		Menu().Open(ETTScreen::Title);
		S->Check(TEXT("the title offers the campaign"), Press(FTTMenu::TaleLabel()) && Menu().GetScreen() == ETTScreen::Tale, FString());
		int32 Seen = 0;
		for (const FTTMenuItem& I : Menu().Items) Seen += I.Label.StartsWith(TEXT("ACT ")) && !I.About.IsEmpty();
		S->Check(TEXT("with five acts"), Seen == TTTale::Acts, FString::FromInt(Seen));
	}, nullptr);
	Shot(TEXT("t_acts"));
	Do(TEXT("its scenes"), 0.6f, [=]()
	{
		Press(TEXT("ACT I:"));
		int32 Open = 0, All = 0;
		for (const FTTMenuItem& I : Menu().Items) { All += I.Star >= 0; Open += I.Star >= 0 && I.bOfUse; }
		S->Check(TEXT("an act shows its five scenes; those ahead are closed"), Menu().GetScreen() == ETTScreen::Scenes && All == TTTale::Scenes && Open == 1, FString::Printf(TEXT("%d scenes, %d open"), All, Open));
		Press(TEXT("1.2"));
		S->Check(TEXT("a closed scene does not begin"), Menu().IsOpen() && !S->GM->Tale->IsOn(), FString());
	}, nullptr);
	Shot(TEXT("t_scenes"));
	Do(TEXT("act I"), 1.2f, [=]() { Press(TEXT("1.1")); }, [=]()
	{
		const ATTTale* T = S->GM->Tale;
		S->Player()->SetCanBeDamaged(false);
		S->Check(TEXT("it begins on the seventh floor"), T->IsOn() && !Menu().IsOpen() && S->GM->Houses->At(S->Player()->GetActorLocation()) == T->GetHome() && LevelOfPlayer() == TTTale::Seventh, FString::Printf(TEXT("floor %d of house %d"), LevelOfPlayer() + 1, T->GetHome()));
		ATTTale::FCard C;
		S->Check(TEXT("with a title over a black picture"), T->GetCard(C) && C.Dark > 0.5f && !C.Text.IsEmpty(), C.Title);
		Tap(EKeys::Q);
	});
	Shot(TEXT("t_wake"));
	Do(TEXT("dark"), 5.f, nullptr, [=]()
	{
		S->Check(TEXT("without the torch: it has to be found"), S->GM->Tale->IsDark() && S->GM->Tale->GetThings().Num() == 1 && !S->GM->Story->GetTorch().bLit, S->GM->Tale->GetObjective());
		int32 There = 0;
		for (TActorIterator<ATTGuest> It(S->World); It; ++It) There += It->GetLevel() == TTTale::Seventh && It->GetHouse() == S->GM->Tale->GetHome();
		S->Check(TEXT("nobody else lives there"), There == 0, FString::FromInt(There));
		const FVector At = Spot(0), Me = S->Player()->GetActorLocation();
		S->Teleport(Me, static_cast<float>((At - Me).Rotation().Yaw));
	});
	Shot(TEXT("t_torch"));
	Do(TEXT("a tape"), 1.2f, [=]()
	{
		const ATTTale* T = S->GM->Tale;
		S->Check(TEXT("the scene has a star, and two tapes lie in the house"), !T->GetStarText().IsEmpty() && T->HasStar() && T->GetTapes().Num() == TTTale::TapesInAct, T->GetStarText());
		N->Back = T->GetTapeSpot(T->GetTapes()[0]);
		for (const double A : {0.0, 90.0, 180.0, 270.0})
		{
			const FVector Me = N->Back + FRotator(0.0, A, 0.0).Vector() * 210.0;
			if (!S->World->OverlapBlockingTestByChannel(Me, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(38.f, 84.f)) && S->GM->Houses->At(Me) == T->GetHome())
			{
				S->Teleport(Me, static_cast<float>((N->Back - Me).Rotation().Yaw));
				CastChecked<ATTPlayerController>(S->World->GetFirstPlayerController())->SetControlRotation(FRotator(-28.0, (N->Back - Me).Rotation().Yaw, 0.0));
				break;
			}
		}
	}, nullptr);
	Shot(TEXT("t_tape"));
	Do(TEXT("take the tape"), 1.f, [=]() { S->Teleport(N->Back); }, [=]()
	{
		const ATTTale* T = S->GM->Tale;
		S->Check(TEXT("a tape is taken by touch and counts"), T->GetTapes().Num() == TTTale::TapesInAct - 1 && S->GM->Story->GetProfile()->GetTally(TTFeat::Count::Tapes) == 1, FString::Printf(TEXT("%d left"), T->GetTapes().Num()));
	});
	Shot(TEXT("t_found"));
	Do(TEXT("take it"), 1.f, [=]() { S->Teleport(Spot(0)); }, [=]()
	{
		S->Check(TEXT("it is taken by touch"), S->GM->Tale->GetThings().IsEmpty() && !S->GM->Tale->IsDark(), S->GM->Tale->GetObjective());
	});
	Until(TEXT("second scene"), 0.2f, 14.0, [=]() { return S->GM->Tale->GetScene() == 1; });
	Do(TEXT("star"), 0.1f, nullptr, [=]() { S->Check(TEXT("the first scene has given its star"), S->GM->Story->GetProfile()->GetTally(TTFeat::Count::Stars) == 1 && (S->GM->Story->GetProfile()->TaleSeen & 3) == 3, FString::FromInt(S->GM->Story->GetProfile()->GetTally(TTFeat::Count::Stars))); });
	Do(TEXT("they come"), 0.1f, [=]()
	{
		N->Back = S->Player()->GetActorLocation();
		S->Player()->SetCanBeDamaged(true);
		N->Health = S->Player()->GetHealth();
	}, nullptr);
	// The player waits in the room. Nothing is done for the machines: they have to find the way up by themselves.
	Until(TEXT("they come"), 0.1f, 45.0, [=]()
	{
		const double Now = S->World->GetTimeSeconds() - N->GameBegan;
		if (N->Ticks++ % 20 == 0) // for whoever has to find out why nobody came
		{
			FString Line;
			for (const TWeakObjectPtr<ATTRobber>& M : S->GM->Heist->GetMachines())
			{
				if (!M.IsValid()) continue;
				const FVector To = M->GetActorLocation() - S->Player()->GetActorLocation();
				Line += FString::Printf(TEXT(" | %.0f away, %.0f higher%s%s%s"), To.Size2D(), To.Z, M->IsDead() ? TEXT(", down") : TEXT(""), M->SeesSomebody() ? TEXT(", sees") : TEXT(""), M->IsHunting() ? TEXT(", hunts") : TEXT(""));
			}
			UE_LOG(LogTemp, Display, TEXT("PLAYTEST note: %.1f s, health %.0f, sent %d%s"), Now, S->Player()->GetHealth(), S->GM->Tale->GetRun().Sent, *Line);
		}
		for (const TWeakObjectPtr<ATTRobber>& M : S->GM->Heist->GetMachines())
		{
			if (N->Up < 0.0 && M.IsValid() && !M->IsDead() && FMath::Abs(M->GetActorLocation().Z - S->Player()->GetActorLocation().Z) < 60.0) N->Up = Now;
		}
		if (N->Hit < 0.0 && S->Player()->GetHealth() < N->Health - 0.5f) N->Hit = Now;
		return N->Up > 0.0 && N->Hit > 0.0;
	});
	Shot(TEXT("t_machines"));
	Do(TEXT("down"), 4.f, [=]()
	{
		FString Where;
		for (const TWeakObjectPtr<ATTRobber>& M : S->GM->Heist->GetMachines())
		{
			if (M.IsValid() && !M->IsDead()) Where += FString::Printf(TEXT(", one %.0f cm away and %.0f higher"), FVector::Dist2D(M->GetActorLocation(), S->Player()->GetActorLocation()), M->GetActorLocation().Z - S->Player()->GetActorLocation().Z);
		}
		S->Check(TEXT("the machines come up the stairs and shoot"), N->Up > 0.5 && N->Hit > 0.0, FString::Printf(TEXT("on the seventh floor after %.1f s, first hit after %.1f s, %s%s"), N->Up, N->Hit, *S->GM->Tale->GetObjective(), *Where));
		S->Teleport(N->Back + FVector(0, 0, 0));
		S->Player()->TakeDamage(1.0e5f, FDamageEvent(), nullptr, nullptr);
	}, [=]()
	{
		const ATTTale* T = S->GM->Tale;
		S->Player()->SetCanBeDamaged(false);
		S->Check(TEXT("time rewinds to the beginning of the scene"), T->GetScene() == 1 && !S->Player()->IsDead() && FVector::Dist(S->Player()->GetActorLocation(), N->Back) < 90.0 && T->GetRun().Sent <= 1 && LevelOfPlayer() == TTTale::Seventh,
			FString::Printf(TEXT("%.0f cm away, %d sent"), FVector::Dist(S->Player()->GetActorLocation(), N->Back), T->GetRun().Sent));
		const FTTMenu& M = Menu();
		S->Check(TEXT("no job is offered meanwhile"), !S->GM->Heist->IsOffered() && !S->GM->Heist->IsActive() && !S->GM->Errands->IsActive() && !M.IsOpen(), FString());
	});

	/** Does what the scene wants, but with the keys and by the rules. */
	auto Drive = [=]()
	{
		const ATTTale* T = S->GM->Tale;
		++N->Ticks;
		S->Player()->SetCanBeDamaged(false);
		if (T->GetNumber() == TTTale::LastRoof) N->Rewound = FMath::Max(N->Rewound, T->GetGuardRewinds());
		if (T->GetNumber() != N->Was)
		{
			N->Was = T->GetNumber();
			++N->Count;
			N->Way += FString::Printf(TEXT("%d.%d "), T->GetAct() + 1, T->GetScene() + 1);
		}
		if (S->GM->Talks.IsAsking())
		{
			if (N->Title != S->GM->Talks.GetTitle()) { N->Title = S->GM->Talks.GetTitle(); ++N->Talks; }
			if (N->Ticks % 5 == 0) { ++N->Lines; Tap(EKeys::One); }
			return;
		}
		if (T->IsVault())
		{
			if (S->GM->Mission->GetState() == ETTMissionState::Complete || N->Ticks % 8) return;
			N->Bosses = 0;
			for (TActorIterator<ATTRobber> It(S->World); It; ++It) N->Bosses += It->GetType() == TTWeapons::RobberType::Boss;
			ATTPickup* Token = nullptr;
			for (TActorIterator<ATTPickup> It(S->World); It; ++It) if (It->IsToken() && !It->IsActorBeingDestroyed()) Token = *It;
			S->Teleport(S->GM->Mission->IsCarryingBox() ? S->GM->Mission->GetEntranceLocation() : Token ? Token->GetActorLocation() + FVector(0, 0, 30.0) : S->GM->Mission->CellWorld(S->GM->Mission->GetMaze().Box));
			return;
		}
		const TArray<FTTErrandMark> Marks = T->GetMarks();
		if (Marks.IsEmpty() || S->GM->Talks.IsOn()) return;
		switch (T->GetRun().What())
		{
		case TTTale::Goal::Take:
			if (N->Ticks % 6 == 0) { S->GM->Houses->Open(T->GetPlaces()[T->GetThings()[0]].House); S->Teleport(Spot(T->GetThings()[0])); }
			break;
		case TTTale::Goal::Leave:
			if (N->Ticks % 6 == 0) S->Teleport(Marks[0].At - FVector(0, 0, 110.0));
			break;
		case TTTale::Goal::Talk:
			if (T->GetPerson() && N->Ticks % 8 == 0) StepTo(T->GetPerson());
			if (T->GetPerson() && N->Ticks % 8 == 4) Tap(EKeys::F);
			if (!T->GetPerson() && N->Ticks % 12 == 0) { if (const int32 House = S->GM->Houses->At(Marks[0].At); House != INDEX_NONE) S->GM->Houses->Open(House); }
			break;
		default:
			if (S->GM->Houses->At(S->Player()->GetActorLocation()) != T->GetPlaces()[0].House)
			{
				if (N->Ticks % 6 == 0) { S->GM->Houses->Open(T->GetPlaces()[0].House); S->Teleport(Spot(0)); }
			}
			else if (N->Ticks % 10 == 0)
			{
				for (const TWeakObjectPtr<ATTRobber>& M : S->GM->Heist->GetMachines()) if (M.IsValid() && !M->IsDead()) { M->TakeDamage(1.0e6f, FDamageEvent(), S->World->GetFirstPlayerController(), S->Player()); break; }
			}
			break;
		}
	};
	auto Finish = [=](int32 Act)
	{
		Until(TEXT("all scenes"), 0.1f, 260.0, [=]() { Drive(); return S->GM->Tale->IsFinished(); });
		Do(TEXT("act over"), 0.6f, nullptr, [=]()
		{
			const UTTProfile* Who = S->GM->Story->GetProfile();
			const ATTTale* T = S->GM->Tale;
			S->Check(*FString::Printf(TEXT("act %d is played to its end"), Act + 1), T->IsFinished() && (Who->TaleDone >> Act & 1) && Who->TaleScene == (Act + 1) * TTTale::Scenes % TTTale::Last, FString::Printf(TEXT("%s, next %d, now: %s"), *N->Way, Who->TaleScene, *T->GetObjective()));
			S->Check(TEXT("its vault is as heavy as its level"), S->GM->Mission->GetLevel() == TTTale::LevelOfAct(Act) && S->GM->Story->GetVault() == Act + 1 && S->GM->Story->GetShareable() && Who->VaultsCleared == 0, FString::Printf(TEXT("level %d, vault %d"), S->GM->Mission->GetLevel(), S->GM->Story->GetVault()));
			S->Check(TEXT("the page about it opens"), Menu().GetScreen() == ETTScreen::Act, FString());
			const int32 Stars = TTFeat::Worth(TTFeat::Count::Stars, Who->GetTally(TTFeat::Count::Stars));
			S->Check(TEXT("stars were earned on the way"), Stars > Act, FString::Printf(TEXT("%d of %d, acts %d"), Stars, (Act + 1) * TTTale::Scenes, Who->GetTally(TTFeat::Count::Acts)));
		});
		Shot(FString::Printf(TEXT("t_over%d"), Act + 1));
		Do(TEXT("case file"), 0.5f, [=]()
		{
			S->Check(TEXT("the case file opens from there"), Press(FTTMenu::FileLabel()) && Menu().GetScreen() == ETTScreen::File, FString());
			if (Act == 0) S->Check(TEXT("the tape is heard again"), Press(TEXT("TAPE 1")), FString());
		}, nullptr);
		Shot(FString::Printf(TEXT("t_file%d"), Act + 1));
		Do(TEXT("back to the page"), 0.3f, [=]() { Press(TEXT("BACK")); S->Check(TEXT("and leads back to it"), Menu().GetScreen() == ETTScreen::Act, FString()); }, nullptr);
	};
	auto HomeAgain = [=](const FString& Tag)
	{
		// After the last vault it goes home once more: to Rosa, and not alone.
		Until(TEXT("the last vault"), 0.1f, 260.0, [=]() { if (S->GM->Tale->IsHomeward()) return true; Drive(); return false; });
		Do(TEXT("home"), 0.7f, nullptr, [=]()
		{
			const ATTTale* T = S->GM->Tale;
			ATTTale::FCard C;
			S->Check(TEXT("after the last vault the way leads home"), T->IsHomeward() && !T->IsVault() && !T->IsFinished() && LevelOfPlayer() == TTTale::Seventh && (S->GM->Story->GetProfile()->TaleDone >> (TTTale::Acts - 1) & 1), FString::Printf(TEXT("floor %d"), LevelOfPlayer() + 1));
			S->Check(TEXT("and has a title of its own"), T->GetCard(C) && C.Title == TEXT("SEVEN PAST SEVEN") && T->GetStarText().IsEmpty(), C.Title);
			S->Check(TEXT("the old guard was no enemy in it"), N->Bosses == 0, FString::FromInt(N->Bosses));
		});
		Shot(TEXT("t_home") + Tag);
		Until(TEXT("to Rosa"), 0.1f, 60.0, [=]() { const ATTTale* T = S->GM->Tale; if (T->GetPerson()) return true; Drive(); return false; });
		Do(TEXT("Rosa"), 2.f, [=]() { StepTo(S->GM->Tale->GetPerson()); }, [=]()
		{
			const ATTTale* T = S->GM->Tale;
			int32 There = 0;
			for (const TWeakObjectPtr<ATTGuest>& G : T->GetCompany()) There += G.IsValid() && T->GetPerson() && FVector::Dist2D(G->GetActorLocation(), T->GetPerson()->GetActorLocation()) < 260.0;
			S->Check(TEXT("she is not alone"), There == static_cast<int32>(TTTale::CompanyOf(static_cast<unsigned>(S->GM->Story->GetProfile()->TaleKept)).size()) && There > 0, FString::Printf(TEXT("%d next to her"), There));
			const bool bAsked = (S->GM->Story->GetProfile()->TaleKept & TTTalk::Asked) != 0;
			S->Check(TEXT("she waits where it was agreed"), T->GetPerson() && T->GetPerson()->GetLevel() == (bAsked ? S->GM->Houses->GetHouse(T->GetHome()).Floors : TTTale::Sixth), FString::Printf(TEXT("floor %d%s"), T->GetPerson() ? T->GetPerson()->GetLevel() : -1, bAsked ? TEXT(", the roof") : TEXT("")));
		});
		Shot(TEXT("t_rosa") + Tag);
		Do(TEXT("her words"), 1.2f, [=]() { Tap(EKeys::F); }, nullptr);
		Shot(TEXT("t_words") + Tag);
		Until(TEXT("the end"), 0.1f, 90.0, [=]() { if (S->GM->Tale->IsEnding()) return true; Drive(); return false; });
		Do(TEXT("the clock"), 2.4f, nullptr, [=]()
		{
			ATTTale::FCard C;
			S->Check(TEXT("a black picture shows the time"), S->GM->Tale->GetCard(C) && C.Title == TTTale::ClockBefore && C.Dark > 0.95f, C.Title);
		});
		Shot(TEXT("t_clock1") + Tag);
		Until(TEXT("the clock goes on"), 0.1f, 70.0, [=]() { ATTTale::FCard C; return S->GM->Tale->IsFinished() || (S->GM->Tale->GetCard(C) && C.Title != TTTale::ClockBefore); });
		Do(TEXT("one minute later"), 1.f, nullptr, [=]()
		{
			ATTTale::FCard C;
			S->Check(TEXT("and then goes on"), S->GM->Tale->GetCard(C) && C.Title == TTTale::ClockAfter(static_cast<unsigned>(S->GM->Story->GetProfile()->TaleKept)), C.Title);
		});
		Shot(TEXT("t_clock2") + Tag);
	};
	if (!Folder.IsEmpty())
	{
		// The book-keeper of the house, as in the game: walk there, look, and wait for the words.
		Until(TEXT("on the way to somebody"), 0.1f, 90.0, [=]() { const ATTTale* T = S->GM->Tale; if (T->GetRun().What() == TTTale::Goal::Talk && T->GetPerson() && !T->GetMarks().IsEmpty()) return true; Drive(); return false; });
		Do(TEXT("somebody"), 1.4f, [=]() { StepTo(S->GM->Tale->GetPerson()); }, nullptr);
		Shot(TEXT("t_person"));
		Do(TEXT("talk"), 1.2f, [=]() { Tap(EKeys::F); }, nullptr);
		Shot(TEXT("t_talk"));
	}
	Finish(0);
	Do(TEXT("money"), 0.1f, nullptr, [=]() { S->Check(TEXT("people of act I have talked"), N->Talks >= 1 && N->Lines >= 3, FString::Printf(TEXT("%d people, %d answers, last %s"), N->Talks, N->Lines, UTF8_TO_TCHAR(N->Title.c_str()))); });
	for (int32 Act = 1; Act < Acts; ++Act)
	{
		Do(TEXT("go on"), 2.f, [=]() { N->Way.Reset(); S->Check(TEXT("it goes on in another city"), Press(TEXT("GO ON WITH ACT")), FString()); }, nullptr);
		Until(TEXT("journey"), 0.2f, 60.0, [=]() { return S->GM->Tale && S->GM->Tale->IsOn() && S->GM->Tale->GetAct() == Act; });
		Do(TEXT("arrival"), 6.f, nullptr, [=]()
		{
			S->Player()->SetCanBeDamaged(false);
			S->Check(TEXT("on the seventh floor again"), TTMap::Chosen() == TTTale::ActOf(Act).Map && LevelOfPlayer() == TTTale::Seventh && S->GM->Tale->GetScene() == 0, FString::Printf(TEXT("%s, floor %d"), UTF8_TO_TCHAR(TTMap::At(TTMap::Chosen()).Name), LevelOfPlayer() + 1));
		});
		Shot(FString::Printf(TEXT("t_act%d"), Act + 1));
		if (Act == TTTale::Acts - 1)
		{
			HomeAgain(FString());
		}
		Finish(Act);
	}
	if (Acts == TTTale::Acts)
	{
		Do(TEXT("the end"), 0.5f, nullptr, [=]()
		{
			const UTTProfile* Who = S->GM->Story->GetProfile();
			S->Check(TEXT("the last guard has gone back in time twice"), N->Rewound == TTTale::Rewinds, FString::FromInt(N->Rewound));
			S->Check(TEXT("all five acts are done, and it is remembered what was said"), Who->TaleDone == 31 && Who->TaleKept == static_cast<int32>(TTTalk::Twelve | TTTalk::Forgave), FString::Printf(TEXT("%d, %d"), Who->TaleDone, Who->TaleKept));
		});
	}
	if (Acts == TTTale::Acts)
	{
		// The same evening after other words: she is on the roof, and it gets later.
		Do(TEXT("once more"), 2.f, [=]()
		{
			S->GM->Story->GetProfile()->TaleKept = static_cast<int32>(TTTalk::Everything);
			Menu().Close();
			S->GM->Tale->Play(TTTale::Last - 1);
			S->Check(TEXT("the last scene is played again"), S->GM->Tale->IsOn() && S->GM->Tale->IsVault() && !S->GM->Tale->IsHomeward(), FString());
		}, nullptr);
		HomeAgain(TEXT("_roof"));
		Until(TEXT("its page"), 0.1f, 80.0, [=]() { return Menu().GetScreen() == ETTScreen::Act; });
	}
	// Back in the city: ordinary people have time for a word, too.
	Do(TEXT("back"), 2.f, [=]() { S->GM->Story->GetProfile()->Map = 0; S->Check(TEXT("back to the title"), Press(TEXT("BACK TO THE TITLE")), FString()); }, nullptr);
	Until(TEXT("title"), 0.2f, 60.0, [=]() { return TTMap::Chosen() == 0 && S->GM->Tale && !S->GM->Tale->IsOn(); });
	Do(TEXT("start"), 4.f, [=]()
	{
		S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
		if (Menu().IsOpen()) Menu().Close();
		if (!S->GM->Story->HasStarted()) S->GM->Story->StartGame();
		S->Player()->SetCanBeDamaged(false);
	}, nullptr);
	Until(TEXT("somebody in the street"), 0.4f, 30.0, [=]()
	{
		for (TActorIterator<ATTPedestrian> It(S->World); It; ++It)
		{
			if (!It->IsDead() && !It->IsDown() && !It->IsA<ATTPoliceOfficer>() && TTTalk::HasTime(It->GetJob()) && !It->IsA<ATTGuest>() && StepTo(*It)) { N->Who = *It; return true; }
		}
		return false;
	});
	Do(TEXT("a word"), 0.25f, nullptr, [=]() { if (N->Who.IsValid()) StepTo(N->Who.Get()); Tap(EKeys::F); });
	Do(TEXT("a word"), 0.8f, nullptr, [=]()
	{
		if (!S->GM->Talks.IsOn() && N->Who.IsValid()) { StepTo(N->Who.Get()); Tap(EKeys::F); }
	});
	Do(TEXT("a word"), 0.8f, nullptr, [=]()
	{
		const FTTTalks& T = S->GM->Talks;
		S->Check(TEXT("people in the street have time for a talk"), T.IsAsking() && (T.GetAnswers().Num() == 5 || T.GetAnswers().Num() == 4) && !T.GetLine().Text.empty(), UTF8_TO_TCHAR(T.IsOn() ? T.GetLine().Text.c_str() : "nobody"));
		N->Title = T.IsOn() ? T.GetLine().Text : std::string();
		S->GM->Talks.Mark(1);
	});
	Shot(TEXT("t_street"));
	Do(TEXT("a word"), 1.2f, [=]() { Tap(EKeys::F); }, [=]()
	{
		const FTTTalks& T = S->GM->Talks;
		S->Check(TEXT("and answer a question"), T.IsAsking() && (T.GetAnswers().Num() == 4 || T.GetAnswers().Num() == 3) && T.GetLine().Text != N->Title, UTF8_TO_TCHAR(T.IsOn() ? T.GetLine().Text.c_str() : "nobody"));
		if (N->Who.IsValid()) S->Teleport(N->Who->GetActorLocation() + FVector(1200.0, 0, 0));
	});
	Do(TEXT("away"), 0.6f, nullptr, [=]() { S->Check(TEXT("whoever walks away ends the talk"), !S->GM->Talks.IsOn(), FString()); });
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

// ---- Everybody has a story: people in the street, behind the counters and on patrol, and machines that talk to each other ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTStoriesTest, "TimeTorch.Stories.World",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTStoriesTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FPlay> P = MakeShared<FPlay>();
	P->Test = this;
	P->World = FindGameWorld();
	if (!TestNotNull(TEXT("running game world"), P->World)) return false;
	P->GM = ATTGameMode::Get(P->World);
	FPlay* S = P.Get();
	S->bRealTime = true; // the shop pauses the world
	S->GM->Heist->bEnabled = S->GM->Errands->bEnabled = false;
	S->Player()->SetCanBeDamaged(false);
	FString Folder;
	FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder);
	struct FNotes { double Began = 0.0, GameBegan = 0.0; TWeakObjectPtr<ATTPedestrian> Who; int32 Story = -1, Money = 0, Bits = 0; TWeakObjectPtr<ATTRobber> One, Two; FString First, Second; FVector A = FVector::ZeroVector, B = FVector::ZeroVector; TSet<FString> Lines; };
	TSharedPtr<FNotes> N = MakeShared<FNotes>();
	auto Do = [S](const TCHAR* Name, float Wait, TFunction<void()> Begin, TFunction<void()> End) { S->Steps.Add({Name, Begin, Wait, End}); };
	auto Until = [S, N](const TCHAR* Name, float Every, double Most, TFunction<bool()> Step)
	{
		// Seconds of the game: a busy computer needs longer for them.
		S->Steps.Add({Name, [S, N]() { N->Began = FPlatformTime::Seconds(); N->GameBegan = S->World->GetTimeSeconds(); }, 0.f, nullptr});
		S->Steps.Add({Name, nullptr, Every, [S, N, Most, Step]() { if (!Step() && S->World->GetTimeSeconds() - N->GameBegan < Most && FPlatformTime::Seconds() - N->Began < 4.0 * Most) --S->Index; }});
	};
	auto Shot = [S, Folder](const FString& Name)
	{
		if (Folder.IsEmpty()) return;
		S->Steps.Add({TEXT("picture"), [Folder, Name]() { FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false); }, 0.5f, nullptr});
	};
	auto Tap = [S](const FKey& K) { S->Key(K, IE_Pressed); S->Key(K, IE_Released); };
	auto Menu = [S]() -> FTTMenu& { return CastChecked<ATTPlayerController>(S->World->GetFirstPlayerController())->Menu; };
	auto Press = [Menu](const FString& Start)
	{
		FTTMenu& M = Menu();
		const int32 K = M.Items.IndexOfByPredicate([&Start](const FTTMenuItem& I) { return I.Label.StartsWith(Start); });
		if (K == INDEX_NONE) return false;
		M.Selected = K;
		TFunction<void(int32)> Act = M.Items[K].Act;
		Act(0);
		return true;
	};
	auto StepTo = [S](const AActor* Who)
	{
		const FVector At = Who->GetActorLocation();
		for (const double Away : {120.0, 95.0, 150.0}) for (double A = 0.0; A < 360.0; A += 30.0)
		{
			const FVector Me = At + FRotator(0.0, A, 0.0).Vector() * Away;
			FHitResult Hit;
			FCollisionQueryParams Not(SCENE_QUERY_STAT(TTStoriesTest), false, S->Player());
			Not.AddIgnoredActor(Who);
			if (!S->World->OverlapBlockingTestByChannel(Me, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(38.f, 84.f), Not) && !S->World->LineTraceSingleByChannel(Hit, Me, At, ECC_Visibility, Not)
				&& S->World->LineTraceSingleByChannel(Hit, Me, Me - FVector(0, 0, 160.0), ECC_Visibility, Not))
			{
				S->Teleport(Me, static_cast<float>((At - Me).Rotation().Yaw));
				return true;
			}
		}
		return false;
	};
	auto Ask = [S](const char* Words)
	{
		const TArray<FString> All = S->GM->Talks.GetAnswers();
		const int32 K = All.IndexOfByKey(FString(UTF8_TO_TCHAR(Words)));
		return K != INDEX_NONE && S->GM->Talks.Choose(K);
	};
	auto Bits = [S]() { return S->GM->Story->GetProfile()->GetTally(TTFeat::Count::Stories); };
	auto Said = [S]() { const FTTRadioLine* L = S->GM->Folk->GetLine(); return L ? L->Id : FString(); };

	int32 Heard = 0, Missing = 0;
	for (int32 K = 0; K < TTScript::Stories; ++K) for (int32 Part = 1; Part <= 3; ++Part) (ATTEffects::Sound(*FString::Printf(TEXT("%sWho%d"), UTF8_TO_TCHAR(TTScript::StoryOf(K).Voice), Part)) ? Heard : Missing)++;
	for (int32 K = 0; K < 12; ++K) (ATTEffects::Sound(*FString::Printf(TEXT("R%d_Intro1"), K)) ? Heard : Missing)++;
	for (int32 K = 0; K < TTScript::Banters; ++K) for (const FString& Name : {FString::Printf(TEXT("%sTalkA%d"), UTF8_TO_TCHAR(TTCalls::BotVoice(TTScript::BanterOf(K).From)), K + 1), FString::Printf(TEXT("%sTalkB%d"), UTF8_TO_TCHAR(TTCalls::BotVoice(TTScript::BanterOf(K).To)), K + 1)}) (ATTEffects::Sound(*Name) ? Heard : Missing)++;
	S->Check(TEXT("every line is recorded"), Missing == 0, FString::Printf(TEXT("%d there, %d missing"), Heard, Missing));

	for (const bool bOfficer : {false, true})
	{
		// Somebody who comes along: a passer-by with time, then an officer on patrol.
		Until(TEXT("somebody"), 0.4f, 60.0, [=]()
		{
			for (TActorIterator<ATTPedestrian> It(S->World); It; ++It)
			{
				const ATTPoliceOfficer* Officer = Cast<ATTPoliceOfficer>(*It);
				const int32 Story = Officer ? TTScript::StoryOnPatrol(It->IsWoman()) : TTScript::StoryFor(It->GetJob(), It->IsWoman());
				if (It->IsDead() || It->IsDown() || It->IsA<ATTGuest>() || (Officer != nullptr) != bOfficer || (Officer && !Officer->IsOnPatrol()) || (!Officer && !TTTalk::HasTime(It->GetJob())) || !S->GM->Folk->HasStory(*It, Story) || !StepTo(*It)) continue;
				N->Who = *It;
				N->Story = Story;
				return true;
			}
			return false;
		});
		Do(TEXT("a word"), 0.25f, nullptr, [=]() { if (N->Who.IsValid()) StepTo(N->Who.Get()); Tap(EKeys::F); });
		Do(TEXT("a word"), 0.8f, nullptr, [=]() { if (!S->GM->Talks.IsOn() && N->Who.IsValid()) { StepTo(N->Who.Get()); Tap(EKeys::F); } });
		Do(TEXT("a word"), 0.8f, nullptr, [=]()
		{
			N->Money = S->GM->Folk->GetMoney();
			N->Bits = Bits();
			S->Check(bOfficer ? TEXT("an officer on patrol has time for a talk") : TEXT("somebody in the street can be asked who they are"), S->GM->Talks.IsAsking() && S->GM->Talks.GetAnswers().Num() == (bOfficer ? 2 : 5) && Ask(TTScript::WhoAreYou), FString::Join(S->GM->Talks.GetAnswers(), TEXT(" / ")));
		});
		Shot(bOfficer ? TEXT("w_officer") : TEXT("w_first"));
		Do(TEXT("the first part"), 1.2f, nullptr, [=]()
		{
			const TTScript::Story& Is = TTScript::StoryOf(FMath::Max(0, N->Story));
			S->Check(TEXT("they say their name"), S->GM->Talks.IsOn() && S->GM->Talks.GetLine().Text == Is.First && FString(UTF8_TO_TCHAR(S->GM->Talks.GetTitle().c_str())).StartsWith(UTF8_TO_TCHAR(Is.Name)) && Said().EndsWith(TEXT("Who1")) && Bits() == N->Bits, UTF8_TO_TCHAR(S->GM->Talks.GetTitle().c_str()));
			Ask(Is.Asked);
		});
		Shot(bOfficer ? TEXT("w_officer2") : TEXT("w_second"));
		Do(TEXT("the second part"), 1.f, nullptr, [=]()
		{
			ATTStoryDirector::FNotice Notice;
			S->Check(TEXT("the story is told, counts and is worth something"), S->GM->Talks.IsOn() && S->GM->Talks.GetLine().Text == TTScript::StoryOf(FMath::Max(0, N->Story)).Second && Bits() == (N->Bits | 1 << N->Story) && S->GM->Folk->GetMoney() == N->Money + TTScript::ForListening && S->GM->Story->GetNotice(Notice), Notice.Head + TEXT(" ") + Notice.Title);
			Ask("Goodbye.");
		});
		Do(TEXT("once more"), 0.9f, nullptr, [=]() { if (N->Who.IsValid()) StepTo(N->Who.Get()); Tap(EKeys::F); });
		Do(TEXT("once more"), 0.6f, nullptr, [=]()
		{
			const ATTPedestrian* Who = N->Who.Get();
			const ATTPoliceOfficer* Officer = Cast<ATTPoliceOfficer>(Who);
			if (Said().EndsWith(TEXT("Who3")) || !Who) return;
			UE_LOG(LogTemp, Display, TEXT("STORIES not at the first try: %s talks %d, on patrol %d, state %d, %.0f cm away, wanted level %d, prompt '%s'"), *GetNameSafe(Who), Who->IsTalking(), !Officer || Officer->IsOnPatrol(), static_cast<int32>(Who->GetState()),
				FVector::Dist2D(Who->GetActorLocation(), S->Player()->GetActorLocation()), S->GM->Wanted->GetWantedLevel(), *S->GM->Folk->GetPrompt(false));
			StepTo(Who);
			Tap(EKeys::F);
		});
		Do(TEXT("once more"), 0.8f, nullptr, [=]()
		{
			const FTTRadioLine* L = S->GM->Folk->GetLine();
			S->Check(TEXT("they remember it"), L && L->Id.EndsWith(TEXT("Who3")) && Bits() == (N->Bits | 1 << N->Story) && !S->GM->Talks.GetAnswers().Contains(FString(UTF8_TO_TCHAR(TTScript::WhoAreYou))), L ? L->Id + TEXT(" ") + L->Speaker : FString(TEXT("silence")));
			S->GM->Talks.Close();
		});
	}
	// The six keepers, at their counters.
	const std::vector<TTHouse::House>& All = S->GM->City->GetHouses();
	for (int32 Kind = 0; Kind < TTHouse::Kinds; ++Kind)
	{
		int32 House = INDEX_NONE;
		for (int32 K = 0; K < static_cast<int32>(All.size()) && House == INDEX_NONE; ++K) if (static_cast<int32>(TTHouse::KindOf(All[K])) == Kind) House = K;
		Do(TEXT("at the counter"), 3.f, [=]()
		{
			const TTHouse::Post Post = TTHouse::KeeperAt(S->GM->City->GetHouses()[House]);
			S->Teleport(TT::ToVector(Post.Front, 115.0), static_cast<float>(TT::ToVector(Post.At - Post.Front).Rotation().Yaw));
		}, [=]() { Tap(EKeys::F); });
		Do(TEXT("the shop"), 0.6f, nullptr, [=]()
		{
			const TTScript::Story& Is = TTScript::StoryOf(TTScript::StoryAt(static_cast<TTHouse::Kind>(Kind)));
			const FString One = S->GM->Folk->GetWord();
			const bool bOne = Press(FString(UTF8_TO_TCHAR(TTScript::WhoAreYou)).ToUpper()) && S->GM->Folk->GetKeeperSays() == UTF8_TO_TCHAR(Is.First), bTwo = Press(FString(UTF8_TO_TCHAR(Is.Asked)).ToUpper()) && S->GM->Folk->GetKeeperSays() == UTF8_TO_TCHAR(Is.Second);
			S->Check(TEXT("a keeper tells a story, too"), bOne && bTwo && (Bits() >> TTScript::StoryAt(static_cast<TTHouse::Kind>(Kind)) & 1) && S->GM->Folk->GetSellerName() == UTF8_TO_TCHAR(Is.Name), FString::Printf(TEXT("%s: %s, then %s"), UTF8_TO_TCHAR(Is.Name), *One, *S->GM->Folk->GetWord()));
		});
		static const TCHAR* const Counters[] = {TEXT("w_counter0"), TEXT("w_counter1"), TEXT("w_counter2"), TEXT("w_counter3"), TEXT("w_counter4"), TEXT("w_counter5"), TEXT("w_counter6"), TEXT("w_counter7")};
		Shot(Counters[Kind & 7]);
		// To look into a fault of the picture: the same page with one thing after the other switched off, -Probe="r.VolumetricFog 0=r.VolumetricFog 1;..."
		FString Probes;
		if (Kind == 1 && FParse::Value(FCommandLine::Get(), TEXT("Probe="), Probes, false))
		{
			TArray<FString> Each;
			Probes.ParseIntoArray(Each, TEXT(";"));
			for (int32 K = 0; K < Each.Num(); ++K)
			{
				FString Off, On;
				Each[K].Split(TEXT("="), &Off, &On);
				Do(TEXT("probe"), 1.2f, [S, Off]() { GEngine->Exec(S->World, *Off); }, nullptr);
				Shot(FString::Printf(TEXT("p%02d"), K));
				Do(TEXT("probe"), 0.3f, [S, On]() { GEngine->Exec(S->World, *On); }, nullptr);
			}
		}
		Do(TEXT("leave"), 0.4f, nullptr, [=]() { Press(TEXT("LEAVE")); });
	}
	// Under RECORDS one hears them again.
	Do(TEXT("records"), 0.5f, [=]() { Menu().Open(ETTScreen::Records); }, nullptr);
	Shot(TEXT("w_records"));
	Do(TEXT("people"), 0.5f, [=]()
	{
		S->Check(TEXT("from the records to the people"), Press(FTTMenu::PeopleLabel()) && Menu().GetScreen() == ETTScreen::People && Menu().Items.Num() == TTScript::Stories + 1, FString::FromInt(Menu().Items.Num()));
		int32 Named = 0;
		for (const FTTMenuItem& I : Menu().Items) Named += I.bOfUse;
		S->Check(TEXT("with a name for those one has heard"), Named == FMath::CountBits64(static_cast<uint64>(Bits())) + 1, FString::Printf(TEXT("%d, %d"), Named, FMath::CountBits64(static_cast<uint64>(Bits()))));
		Press(TEXT("DOCTOR SAND"));
	}, nullptr);
	Shot(TEXT("w_people"));
	Do(TEXT("back"), 0.4f, [=]() { Menu().Close(); }, nullptr);

	// Two machines on their rounds, with nobody to fight.
	Do(TEXT("machines"), 0.3f, [=]()
	{
		using namespace TTScript;
		for (TActorIterator<ATTRobber> It(S->World); It; ++It) It->SetActorTickEnabled(false);
		for (TActorIterator<ATTRobber> A(S->World); A && !N->One.IsValid(); ++A) for (TActorIterator<ATTRobber> B(S->World); B; ++B)
		{
			if (*A == *B || !A->IsCalm() || !B->IsCalm()) continue;
			for (int32 K = 0; K < Banters; ++K) if (BanterOf(K).From == TTCalls::SpeaksLike(static_cast<int>(A->GetType())) && BanterOf(K).To == TTCalls::SpeaksLike(static_cast<int>(B->GetType()))) { N->One = *A; N->Two = *B; }
			if (N->One.IsValid()) break;
		}
		S->Check(TEXT("two machines that have something to say"), N->One.IsValid() && N->Two.IsValid(), FString());
		if (!N->One.IsValid()) return;
		const FVector Here = S->GM->Mission->GetEntranceLocation() + FVector(-900.f, 0.f, 20.f);
		S->Teleport(Here, 0.f);
		N->One->SetActorLocation(Here + FVector(500.f, -150.f, 40.f), false, nullptr, ETeleportType::TeleportPhysics);
		N->Two->SetActorLocation(Here + FVector(500.f, 250.f, 40.f), false, nullptr, ETeleportType::TeleportPhysics);
	}, nullptr);
	Until(TEXT("they talk"), 0.1f, 70.0, [=]()
	{
		const FString L = Said();
		if (L.Contains(TEXT("TalkA"))) N->First = L;
		if (L.Contains(TEXT("TalkB"))) N->Second = L;
		return !N->Second.IsEmpty();
	});
	Shot(TEXT("w_machines"));
	Do(TEXT("they talk"), 0.1f, nullptr, [=]() { S->Check(TEXT("one says something and the other one answers"), !N->First.IsEmpty() && !N->Second.IsEmpty() && N->First.Right(1) == N->Second.Right(1), N->First + TEXT(", ") + N->Second); });
	ADD_LATENT_AUTOMATION_COMMAND(FTTPlayCommand(P));
	return true;
}

#endif
