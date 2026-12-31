#include "TTPlayerController.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTProfile.h"
#include "TTErrands.h"
#include "TTHeistQuest.h"
#include "TTPlayerCharacter.h"

#include "EnhancedInputSubsystems.h"
#include "InputKeyEventArgs.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTVehicle.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, FName(Name));
		Action->ValueType = Type;
		return Action;
	}

	/** Maps a key; optional swizzle (key drives the Y axis) and negation (selected axes). */
	void MapKey(UInputMappingContext* Context, UInputAction* Action, const FKey& Key, bool bToY = false, bool bNegate = false, bool bNegateYOnly = false)
	{
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
		if (bToY)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
		if (bNegate || bNegateYOnly)
		{
			UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(Context);
			if (bNegateYOnly)
			{
				Negate->bX = false;
				Negate->bY = true;
				Negate->bZ = false;
			}
			Mapping.Modifiers.Add(Negate);
		}
	}

	/** An analog trigger used as a button. Browsers (Pixel Streaming) report triggers only this way. */
	void MapTriggerAxis(UInputMappingContext* Context, UInputAction* Action, const FKey& AxisKey)
	{
		UInputTriggerDown* Down = NewObject<UInputTriggerDown>(Context);
		Down->ActuationThreshold = 0.4f;
		Context->MapKey(Action, AxisKey).Triggers.Add(Down);
	}
}

void ATTPlayerController::BeginPlay()
{
	Super::BeginPlay();
	Menu.Init(this);
	EnsureInput();
	// Pixel Streaming reports mouse movement at twice its size; Web/start_web.ps1 passes -MouseScale=0.5.
	float MouseScale = 1.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("MouseScale="), MouseScale))
	{
		MouseSensitivity *= FMath::Clamp(MouseScale, 0.05f, 10.f);
	}
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

void ATTPlayerController::EnsureInput()
{
	if (!Context)
	{
		Context = NewObject<UInputMappingContext>(this, TEXT("IMC_TimeTorch"));

		MoveAction = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
		LookAction = MakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
		LookStickAction = MakeAction(this, TEXT("IA_LookStick"), EInputActionValueType::Axis2D);
		JumpAction = MakeAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
		SprintAction = MakeAction(this, TEXT("IA_Sprint"), EInputActionValueType::Boolean);
		FireAction = MakeAction(this, TEXT("IA_Fire"), EInputActionValueType::Boolean);
		AimAction = MakeAction(this, TEXT("IA_Aim"), EInputActionValueType::Boolean);
		InteractAction = MakeAction(this, TEXT("IA_Interact"), EInputActionValueType::Boolean);
		ThrottleAction = MakeAction(this, TEXT("IA_Throttle"), EInputActionValueType::Axis1D);
		SteerAction = MakeAction(this, TEXT("IA_Steer"), EInputActionValueType::Axis1D);
		HandbrakeAction = MakeAction(this, TEXT("IA_Handbrake"), EInputActionValueType::Boolean);
		ReloadAction = MakeAction(this, TEXT("IA_Reload"), EInputActionValueType::Boolean);
		CrouchAction = MakeAction(this, TEXT("IA_Crouch"), EInputActionValueType::Boolean);
		LieAction = MakeAction(this, TEXT("IA_Lie"), EInputActionValueType::Boolean);
		Weapon1Action = MakeAction(this, TEXT("IA_Weapon1"), EInputActionValueType::Boolean);
		Weapon2Action = MakeAction(this, TEXT("IA_Weapon2"), EInputActionValueType::Boolean);
		Weapon3Action = MakeAction(this, TEXT("IA_Weapon3"), EInputActionValueType::Boolean);
		Weapon4Action = MakeAction(this, TEXT("IA_Weapon4"), EInputActionValueType::Boolean);
		Weapon5Action = MakeAction(this, TEXT("IA_Weapon5"), EInputActionValueType::Boolean);
		Weapon6Action = MakeAction(this, TEXT("IA_Weapon6"), EInputActionValueType::Boolean);
		Weapon7Action = MakeAction(this, TEXT("IA_Weapon7"), EInputActionValueType::Boolean);
		NextWeaponAction = MakeAction(this, TEXT("IA_NextWeapon"), EInputActionValueType::Boolean);
		PrevWeaponAction = MakeAction(this, TEXT("IA_PrevWeapon"), EInputActionValueType::Boolean);

		// On foot
		MapKey(Context, MoveAction, EKeys::W, /*bToY=*/true);
		MapKey(Context, MoveAction, EKeys::S, /*bToY=*/true, /*bNegate=*/true);
		MapKey(Context, MoveAction, EKeys::D);
		MapKey(Context, MoveAction, EKeys::A, false, /*bNegate=*/true);
		MapKey(Context, MoveAction, EKeys::Gamepad_Left2D);
		MapKey(Context, LookAction, EKeys::Mouse2D);
		MapKey(Context, LookStickAction, EKeys::Gamepad_Right2D);
		MapKey(Context, JumpAction, EKeys::SpaceBar);
		MapKey(Context, JumpAction, EKeys::Gamepad_FaceButton_Bottom);
		MapKey(Context, SprintAction, EKeys::LeftShift);
		MapKey(Context, SprintAction, EKeys::Gamepad_LeftThumbstick);
		MapKey(Context, FireAction, EKeys::LeftMouseButton);
		MapKey(Context, FireAction, EKeys::Gamepad_RightTrigger);
		MapTriggerAxis(Context, FireAction, EKeys::Gamepad_RightTriggerAxis);
		MapKey(Context, AimAction, EKeys::RightMouseButton);
		MapKey(Context, AimAction, EKeys::Gamepad_LeftTrigger);
		MapTriggerAxis(Context, AimAction, EKeys::Gamepad_LeftTriggerAxis);
		MapKey(Context, InteractAction, EKeys::F);
		MapKey(Context, InteractAction, EKeys::Gamepad_FaceButton_Top);
		MapKey(Context, CrouchAction, EKeys::X);
		MapKey(Context, CrouchAction, EKeys::LeftControl);
		MapKey(Context, LieAction, EKeys::Z);
		MapKey(Context, ReloadAction, EKeys::R);
		MapKey(Context, ReloadAction, EKeys::Gamepad_FaceButton_Left);
		MapKey(Context, Weapon1Action, EKeys::One);
		MapKey(Context, Weapon2Action, EKeys::Two);
		MapKey(Context, Weapon3Action, EKeys::Three);
		MapKey(Context, Weapon4Action, EKeys::Four);
		MapKey(Context, Weapon5Action, EKeys::Five);
		MapKey(Context, Weapon6Action, EKeys::Six);
		MapKey(Context, Weapon7Action, EKeys::Seven);
		MapKey(Context, NextWeaponAction, EKeys::MouseScrollUp);
		MapKey(Context, NextWeaponAction, EKeys::Gamepad_RightShoulder);
		MapKey(Context, PrevWeaponAction, EKeys::MouseScrollDown);
		MapKey(Context, PrevWeaponAction, EKeys::Gamepad_LeftShoulder);

		// Driving
		MapKey(Context, ThrottleAction, EKeys::W);
		MapKey(Context, ThrottleAction, EKeys::Up);
		MapKey(Context, ThrottleAction, EKeys::S, false, true);
		MapKey(Context, ThrottleAction, EKeys::Down, false, true);
		MapKey(Context, ThrottleAction, EKeys::Gamepad_RightTriggerAxis);
		MapKey(Context, ThrottleAction, EKeys::Gamepad_LeftTriggerAxis, false, true);
		MapKey(Context, SteerAction, EKeys::D);
		MapKey(Context, SteerAction, EKeys::Right);
		MapKey(Context, SteerAction, EKeys::A, false, true);
		MapKey(Context, SteerAction, EKeys::Left, false, true);
		MapKey(Context, SteerAction, EKeys::Gamepad_LeftX);
		MapKey(Context, HandbrakeAction, EKeys::SpaceBar);
		MapKey(Context, HandbrakeAction, EKeys::Gamepad_FaceButton_Bottom);
	}

	if (!bContextRegistered)
	{
		if (ULocalPlayer* LP = GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->AddMappingContext(Context, 0);
				bContextRegistered = true;
			}
		}
	}
}

const UTTProfile* ATTPlayerController::GetProfile() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return GM && GM->Story ? GM->Story->GetProfile() : nullptr;
}

int32 ATTPlayerController::PlaceOf(const FKey& Key)
{
	static const TMap<FName, int32> All = []()
	{
		TMap<FName, int32> Out;
		for (int32 K = 0; K < static_cast<int32>(TTKey::Keys().size()); ++K)
		{
			Out.Add(FName(TTKey::Keys()[K].Engine), K);
		}
		return Out;
	}();
	const int32* At = All.Find(Key.GetFName());
	return At ? *At : INDEX_NONE;
}

FKey ATTPlayerController::GetMeaning(const FKey& Key) const
{
	const UTTProfile* Profile = GetProfile();
	const int32 At = Profile ? PlaceOf(Key) : INDEX_NONE;
	if (At == INDEX_NONE)
	{
		return Key;
	}
	const int32 Means = TTKey::Means(Profile->Keys, At);
	return Means == At ? Key : Means < 0 ? FKey() : FKey(FName(TTKey::Keys()[Means].Engine));
}

FString ATTPlayerController::WithKeys(const FString& Text) const
{
	const UTTProfile* Profile = GetProfile();
	return bGamepad || !Profile || Profile->Keys == TTKey::First() ? Text : FString(UTF8_TO_TCHAR(TTKey::Written(TCHAR_TO_UTF8(*Text), Profile->Keys).c_str()));
}

bool ATTPlayerController::InputKey(const FInputKeyEventArgs& Pressed)
{
	// In a window and in the browser the first click only captures the mouse. Firing on it would put a
	// bullet into the street and the police on the player before the game has even started.
	const double Now = FPlatformTime::Seconds();
	const bool bIdle = Now - LastInputTime > WakeClickIdleSeconds;
	// Tiny axis changes are the jitter that comes with the click itself, not the player playing.
	const bool bStick = Pressed.Key.IsAnalog() && Pressed.Key.IsGamepadKey() && FMath::Abs(Pressed.AmountDepressed) > 0.4f;
	if (!Pressed.Key.IsAnalog() || bStick || FMath::Abs(Pressed.AmountDepressed) > 2.f)
	{
		LastInputTime = Now;
		bGamepad = Pressed.Key.IsGamepadKey();
	}
	if (Menu.IsOpen())
	{
		Menu.HandleKey(Pressed.Key, Pressed.Event, Pressed.AmountDepressed);
		return true;
	}
	// From here on every key is the one that belongs to the same action from the start (TTKeyLogic.h).
	FInputKeyEventArgs Params = Pressed;
	Params.Key = GetMeaning(Pressed.Key);
	if (!Params.Key.IsValid())
	{
		return true; // another key does its work now
	}
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::Escape || Params.Key == EKeys::P || Params.Key == EKeys::Gamepad_Special_Right))
	{
		Menu.Open(ETTScreen::Pause);
		return true;
	}
	// Somebody waits for an answer: numbers, or the wheel and a click, or the pad. Everything else goes on as always.
	if (ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Talks.IsAsking() && Params.Event == IE_Pressed)
	{
		static const FKey Digits[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven};
		for (int32 K = 0; K < UE_ARRAY_COUNT(Digits); ++K)
		{
			if (Params.Key == Digits[K])
			{
				GM->Talks.Choose(K);
				return true;
			}
		}
		if (Params.Key == EKeys::MouseScrollUp || Params.Key == EKeys::MouseScrollDown || Params.Key == EKeys::Gamepad_DPad_Up || Params.Key == EKeys::Gamepad_DPad_Down)
		{
			GM->Talks.Mark(Params.Key == EKeys::MouseScrollUp || Params.Key == EKeys::Gamepad_DPad_Up ? -1 : 1);
			return true;
		}
		if (Params.Key == EKeys::F || Params.Key == EKeys::LeftMouseButton || Params.Key == EKeys::Gamepad_FaceButton_Top || Params.Key == EKeys::Gamepad_FaceButton_Bottom)
		{
			GM->Talks.Choose();
			return true;
		}
	}
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::C || Params.Key == EKeys::I || Params.Key == EKeys::Gamepad_Special_Left))
	{
		const bool bBag = Params.Key == EKeys::I;
		ATTGameMode* GM = ATTGameMode::Get(this);
		if (GM && GM->Story && GM->Story->CanChange())
		{
			Menu.Open(bBag ? ETTScreen::Bag : ETTScreen::Things);
		}
		else if (GM && GM->Story && GM->Story->HasStarted() && Cast<ATTVehicle>(GetPawn()))
		{
			GM->ShowMessage(bBag ? TEXT("GET OUT OF THE CAR TO OPEN YOUR BAG") : TEXT("GET OUT OF THE CAR TO CHANGE CLOTHES"), 2.f, FLinearColor(0.93f, 0.72f, 1.f));
		}
		return true;
	}
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::V || Params.Key == EKeys::Gamepad_RightThumbstick))
	{
		ATTGameMode* GM = ATTGameMode::Get(this);
		if (Menu.MayTakePhoto())
		{
			Menu.Open(ETTScreen::Photo);
		}
		else if (GM && GM->Story && GM->Story->HasStarted() && Cast<ATTVehicle>(GetPawn()))
		{
			GM->ShowMessage(TEXT("GET OUT OF THE CAR TO TAKE A PHOTO"), 2.f, FLinearColor(1.f, 0.77f, 0.42f));
		}
		return true;
	}
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::F || Params.Key == EKeys::Gamepad_FaceButton_Top))
	{
		if (ATTFolk* Folk = ATTFolk::Get(this); Folk && Folk->OpenShop())
		{
			return true;
		}
	}
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::T || Params.Key == EKeys::Gamepad_DPad_Right))
	{
		const ATTGameMode* GM = ATTGameMode::Get(this);
		if (GM && GM->Story && GM->Story->GetResult() && GM->Story->GetShareable())
		{
			Menu.Open(ETTScreen::Share);
			return true;
		}
	}
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::G || Params.Key == EKeys::Gamepad_DPad_Left))
	{
		if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
		{
			GM->Story->PutDown();
		}
		return true;
	}
	if (ATTGameMode* GM = Params.Event == IE_Pressed ? ATTGameMode::Get(this) : nullptr; GM && GM->Heist && GM->Errands && (GM->Heist->IsOffered() || GM->Errands->IsAsked()))
	{
		const bool bYes = Params.Key == EKeys::Y || Params.Key == EKeys::Gamepad_DPad_Up;
		if (bYes || Params.Key == EKeys::N || Params.Key == EKeys::Gamepad_DPad_Down)
		{
			if (GM->Heist->IsOffered())
			{
				GM->Heist->Answer(bYes);
			}
			else
			{
				GM->Errands->Answer(bYes);
			}
			return true;
		}
	}
	if ((Params.Event == IE_Pressed || Params.Event == IE_Released) && Params.Key == EKeys::Gamepad_DPad_Down) // down answers a question first, see above
	{
		if (ATTPlayerCharacter* Me = Cast<ATTPlayerCharacter>(GetPawn()))
		{
			Me->HoldLow(Params.Event == IE_Pressed);
		}
		return true;
	}
	if (Params.Event == IE_Pressed && (Params.Key == EKeys::H || Params.Key == EKeys::Gamepad_DPad_Up)) // up answers a question first, see above
	{
		if (ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story && GM->Story->HasStarted())
		{
			GM->Bag.Heal();
		}
		return true;
	}
	if (bIdle && Params.Key == EKeys::LeftMouseButton && Params.Event == IE_Pressed)
	{
		return true;
	}
	return Super::InputKey(Params);
}

void ATTPlayerController::ApplyLook(float YawDelta, float PitchDelta)
{
	YawDelta *= LookSpeed;
	PitchDelta *= LookSpeed * (bInvertY ? -1.f : 1.f);
	FRotator Rot = GetControlRotation();
	Rot.Yaw = FRotator::NormalizeAxis(Rot.Yaw + YawDelta);
	const ATTPlayerCharacter* Walker = Cast<ATTPlayerCharacter>(GetPawn());
	Rot.Pitch = FMath::Clamp<double>(FRotator::NormalizeAxis(Rot.Pitch + PitchDelta), Walker ? Walker->GetLowestPitch() : -65.0, 55.0);
	Rot.Roll = 0.f;
	SetControlRotation(Rot);
}
