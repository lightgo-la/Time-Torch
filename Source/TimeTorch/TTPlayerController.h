#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TTMenu.h"
#include "TTPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Owns all Enhanced Input actions. They are created in code (no .uasset files) so the
 * project needs nothing but C++. Both the character and the vehicles bind to these actions.
 *
 * Keyboard/mouse:  WASD move / drive, mouse look, Shift sprint, Space jump / handbrake,
 *                  LMB fire, RMB aim, F enter / exit vehicle, R reload, 1-7 / wheel weapons.
 * Gamepad:         left stick move / steer, right stick look, RT fire / throttle, LT aim / brake,
 *                  A jump / handbrake, Y enter / exit, left stick click sprint, X reload, LB/RB weapons.
 *
 * The Time Torch (Q / B) is read by ATTStoryDirector and the menu keys (Esc, P / Start) by InputKey, because
 * both work on foot, in vehicles and while the game is paused.
 */
UCLASS()
class TIMETORCH_API ATTPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Creates the actions and registers the mapping context with the local player (idempotent). */
	void EnsureInput();

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Context;

	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;      // Axis2D: X = right, Y = forward
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;      // Axis2D mouse delta
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookStickAction; // Axis2D gamepad rate
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AimAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ThrottleAction;  // Axis1D: + forward, - brake/reverse
	UPROPERTY(Transient) TObjectPtr<UInputAction> SteerAction;     // Axis1D: + right
	UPROPERTY(Transient) TObjectPtr<UInputAction> HandbrakeAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ReloadAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LieAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon1Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon2Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon3Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon4Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon5Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon6Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> Weapon7Action;
	UPROPERTY(Transient) TObjectPtr<UInputAction> NextWeaponAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PrevWeaponAction;

	/** Degrees per mouse count. */
	UPROPERTY(EditAnywhere, Category = "Input")
	float MouseSensitivity = 0.12f;

	/** Degrees per second at full stick deflection. */
	UPROPERTY(EditAnywhere, Category = "Input")
	float StickLookRate = 160.f;

	/** From the settings. */
	float LookSpeed = 1.f;
	bool bInvertY = false;

	FTTMenu Menu;
	/** The device used last: the HUD shows its buttons. */
	bool IsUsingGamepad() const { return bGamepad; }
	/** The key that belongs to the same action from the start; an invalid one when another key does its work now. */
	FKey GetMeaning(const FKey& Key) const;
	/** The place in TTKey::Keys(), or INDEX_NONE. */
	static int32 PlaceOf(const FKey& Key);
	/** The [keys] in a text as they are now. A text for the gamepad stays as it is. */
	FString WithKeys(const FString& Text) const;
	const class UTTProfile* GetProfile() const;
	double GetIdleSeconds() const { return FPlatformTime::Seconds() - LastInputTime; }

	/** Applies a look delta directly to the control rotation (independent of legacy input scales). */
	void ApplyLook(float YawDelta, float PitchDelta);

	/** Swallows the click that only takes control of the game (see the .cpp). */
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	/** A click after this many seconds without any input takes control instead of firing. */
	UPROPERTY(EditAnywhere, Category = "Input")
	float WakeClickIdleSeconds = 20.f;

protected:
	double LastInputTime = -1.0e6;

	virtual void BeginPlay() override;

private:
	bool bContextRegistered = false;
	bool bGamepad = false;
};
