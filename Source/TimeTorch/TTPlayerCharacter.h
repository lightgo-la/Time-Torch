#pragma once

#include "CoreMinimal.h"
#include "InputActionValue.h"
#include "TTCoverLogic.h"
#include "TTHumanBase.h"
#include "TTMazeLogic.h"
#include "TTPlayerCharacter.generated.h"

class UCameraComponent;
class UPointLightComponent;
class USpringArmComponent;
class ATTVehicle;

/** Third-person player: walk / sprint / jump, aim and shoot, enter and leave vehicles. */
UCLASS()
class TIMETORCH_API ATTPlayerCharacter : public ATTHumanBase
{
	GENERATED_BODY()

public:
	ATTPlayerCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Die(AController* Killer) override;
	/** Painkillers take a part of it. */
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	bool IsInVehicle() const { return CurrentVehicle.IsValid(); }
	ATTVehicle* GetCurrentVehicle() const { return CurrentVehicle.Get(); }
	/** Closest vehicle within reach that can be entered (for the HUD prompt). */
	ATTVehicle* GetNearbyVehicle() const { return NearbyVehicle.Get(); }

	void EnterVehicle(ATTVehicle* Vehicle);
	void ExitVehicle();

	/** Moves the player to a respawn point with full health, on foot. */
	void RespawnAt(const FVector& Location, float Yaw);

	bool IsAiming() const { return bAiming; }
	bool IsSprinting() const { return bSprinting; }
	/** Glow of the Time Torch, 0..1. */
	void SetTorch(float Glow);
	/** In a photo the torch itself can be seen, in the left hand. */
	virtual void SetPhotoPose(int32 Pose, int32 View) override;
	/** Explorer mode: empty hands. */
	bool IsUnarmed() const;
	/** Shows the current weapon. */
	void UpdateGunVisual();
	float GetLastShotTime() const { return LastShotTime; }

	// ---- weapons ----
	TTWeapons::Weapon GetCurrentWeapon() const { return CurrentWeapon; }
	const TTWeapons::Ammo& GetAmmo(TTWeapons::Weapon W) const { return AmmoState[SlotOf(W)]; }
	bool OwnsWeapon(TTWeapons::Weapon W) const { return bOwned[SlotOf(W)]; }
	/** Takes another one into the hand. */
	void SelectWeapon(TTWeapons::Weapon W);
	bool IsReloading() const { return ReloadEndTime > 0.f; }
	/** 0..1 while reloading. */
	float GetReloadFraction() const;
	/** Adds reserve ammo and unlocks the weapon. Returns false if nothing was needed. */
	bool GiveAmmo(TTWeapons::Weapon W, int32 Rounds);
	/** Returns false at full health (the pickup stays). */
	/** The player as a woman or a man. */
	/** Body, face, clothes and the colour of the weapons, as chosen in the wardrobe. */
	void SetHero(const class UTTProfile& Who);
	/** Who chooses clothes on the Moon sees them without the space suit. */
	void ShowClothes(bool bOn);
	virtual bool NeedsSpaceSuit() const override { return !bShowsClothes && Super::NeedsSpaceSuit(); }
	bool bShowsClothes = false;
	int32 GetPiping() const { return Piping; }
	/** How many clothing items hang on the body (without gloves and shoes). */
	int32 GetWornCount() const { return Worn.Num(); }
	const FLinearColor& GetGloveColor() const { return GloveColor; }
	bool IsMan() const { return BodyType == 0; }
	bool Heal(float Amount);
	/** Reward of the side quest: full health and one magazine for every weapon found. */
	void Resupply();
	/** The level and the vest from the shop say how much health there is. The same share is left as before. */
	void SetMostHealth(float Most);
	/** The level that counts now: that of the match or that of the vault. */
	int32 GetLevel() const;
	/** What the player begins with; the battle royale leaves only the pistol. */
	void ResetWeapons(bool bOnlyPistol);

	/** Everybody hears a shot or a blast at a place; Far: how far it is heard in the streets. */
	void Loud(const FVector& Where, float HowFar) const;
	/** The picture trembles after a blast. Strength: 0 to 1. */
	void Shake(float Strength);
	virtual void CalcCamera(float DeltaTime, struct FMinimalViewInfo& OutResult) override;
	virtual int32 GetMarks(FVector (&Out)[3]) const override;
	/** Out of a window or over the edge of a roof with head and weapon. */
	bool IsLeaning() const { return Lean > 0.6f; }
	/** Looks through the telescope of the weapon: 0 to 1. */
	float GetScope() const { return Scope; }
	bool IsScoped() const { return Scope > 0.6f; }
	/** So far away is what the telescope looks at; 0 = the sky. */
	int32 GetScopeMetres() const { return ScopeMetres; }
	/** How far down the player may look: straight down only from above. */
	float GetLowestPitch() const;
	/** Through the window in front of the player, if there is one. */
	bool TryLeap(const FVector& Dir);
	/** What the screen says to somebody who stands at a window upstairs and looks out: the first times that one can jump, and always when the fall would be too much. Empty otherwise. */
	FString GetLeapHint() const;
	/** Down on the knees or up again (TTCoverLogic.h). Running, jumping and cars end it. */
	void ToggleCrouch();
	/** Flat on the ground, where one crawls, and at once up on the feet again. */
	void ToggleLie();
	bool IsLying() const { return bLies; }
	/** The button of a pad: a short press crouches, holding it lies down. */
	void HoldLow(bool bDown);
	/** Has lain down once: the screen does not explain it any more. */
	bool HasLain() const { return bHasLain; }
	bool IsCrouching() const { return bCrouches; }
	/** Crouched behind something low: hidden, and taking aim is enough to stand up and shoot over it. */
	bool IsInCover() const { return bCovers; }
	/** Player controller currently driving this character, also while sitting in a vehicle. */
	APlayerController* GetOwningPlayerController() const;

protected:
	virtual void BeginPlay() override;
	virtual void OnDamaged(float Amount, AController* EventInstigator, AActor* DamageCauser, bool bKilled) override;
	virtual void OnFell(float Drop) override;

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookStick(const FInputActionValue& Value);
	void OnJumpStarted(const FInputActionValue& Value);
	void OnJumpCompleted(const FInputActionValue& Value);
	void OnSprintStarted(const FInputActionValue& Value);
	void OnSprintCompleted(const FInputActionValue& Value);
	void OnAimStarted(const FInputActionValue& Value);
	void OnAimCompleted(const FInputActionValue& Value);
	void OnFire(const FInputActionValue& Value);
	void OnFireStarted(const FInputActionValue& Value);
	void OnFireCompleted(const FInputActionValue& Value);
	void OnCrouch(const FInputActionValue& Value);
	void OnLie(const FInputActionValue& Value);
	void OnReload(const FInputActionValue& Value);
	void OnWeapon1(const FInputActionValue& Value);
	void OnWeapon2(const FInputActionValue& Value);
	void OnWeapon3(const FInputActionValue& Value);
	void OnWeapon4(const FInputActionValue& Value);
	void OnWeapon5(const FInputActionValue& Value);
	void OnWeapon6(const FInputActionValue& Value);
	void OnWeapon7(const FInputActionValue& Value);
	void OnNextWeapon(const FInputActionValue& Value);
	void OnPrevWeapon(const FInputActionValue& Value);

	void TryShoot();
	void StartReload();
	void CycleWeapon(int32 Step);
	static int32 SlotOf(TTWeapons::Weapon W) { return FMath::Clamp(static_cast<int32>(W), 0, TTWeapons::PlayerWeaponCount - 1); }
	void OnInteract(const FInputActionValue& Value);

	void FireOnce();
	/** A grenade or a rocket leaves the hand; it flies on its own (TTBlast). */
	void LaunchOne(const FVector& Start, const FVector& AimDir, const FVector& Muzzle);
	/** Where the ray of the camera starts: level with the character, so that nothing behind the player is hit. */
	FVector AimFrom(FVector& AimDir) const;
	FVector HandAt() const;
	/** Where shots leave the weapon. */
	FVector MuzzleAt() const;
	void MoveLean(float DeltaSeconds);
	/** The dots of the way a grenade would take. */
	void ShowThrow();
	void UpdateMovementMode();
	ATTVehicle* FindNearbyVehicle() const;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, Category = "Torch")
	TObjectPtr<UPointLightComponent> TorchLight;

	virtual float GetAimPitch() const override;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float WalkSpeed = 360.f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float SprintSpeed = 680.f;

	TWeakObjectPtr<ATTVehicle> CurrentVehicle;
	TWeakObjectPtr<ATTVehicle> NearbyVehicle;
	TWeakObjectPtr<APlayerController> DrivingController;
	/** The player's own clock: while the torch burns it runs faster than the world. */
	float OwnTime() const { return Clock; }
	float Clock = 0.f;
	float LastStep = 0.f;
	float TorchGlow = 0.f;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> HeldTorch;
	/** The camera answers to shots, blows and running. It rolls and zooms only, so that the point it looks at never moves. */
	void Jolt(float Roll, float Zoom);
	void MoveCamera(float DeltaSeconds);
	float JoltRoll = 0.f;
	float JoltZoom = 0.f;
	float JoltTime = 10.f;
	float ShakeLeft = 0.f;
	float RunView = 0.f;
	float SparkTimer = 0.f;
	float StepTravel = 0.f;
	/** Seconds of the run that is going on. */
	float RanFor = 0.f;
	/** Stone, grass or wood. */
	/** What the player walks on (TTStepLogic.h). */
	const char* Ground() const;
	FVector Feet() const;
	void MoveLow(float DeltaSeconds);
	/** Is there something right in front that is higher than a crouched body and lower than the eyes? */
	bool FindsCover() const;
	bool bCrouches = false, bCovers = false, bLies = false, bHasLain = false;
	/** For how long the button of the pad is held; -1 = it is not. */
	float LowHeld = -1.f;
	virtual void OnJumped_Implementation() override;
	virtual void Landed(const FHitResult& Hit) override;
	bool bAiming = false;
	bool bSprinting = false;
	virtual TTFace::Mood GetMood() const override;
	float Lean = 0.f; // 0 to 1
	float Scope = 0.f; // 0 to 1
	float ScopeTimer = 0.f;
	int32 ScopeMetres = 0;
	void MoveScope(float DeltaSeconds);
	void CloseScope();
	/** Slower while the player takes aim, and as slow as the picture is large in the telescope. */
	float LookShare(float Aiming) const;
	FVector EyeAt() const { return GetActorLocation() + FVector(0.0, 0.0, RaisedTo(155.0)); }
	int32 Leaps = 0;  // so often they have jumped through a window
	/** The wind in the ears of somebody who falls. */
	UPROPERTY() TObjectPtr<class UAudioComponent> Wind;
	bool bRushes = false;
	bool bUnseen = false;
	FVector LeansTo = FVector::ZeroVector;
	/** The head that looks out: it can be hit there. */
	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<class UCapsuleComponent> LeanHead;
	float NextShotTime = 0.f;
	/** The trigger was pulled on foot, not in the car that the player just left. */
	bool bTrigger = false;
	float LastShotTime = -100.f;
	float HealthRegenDelay = 0.f;

	TTWeapons::Weapon CurrentWeapon = TTWeapons::Weapon::Pistol;
	bool bOwned[TTWeapons::PlayerWeaponCount] = {true, true};
	TTWeapons::Ammo AmmoState[TTWeapons::PlayerWeaponCount];
	float ReloadEndTime = 0.f;
	float ReloadDuration = 0.f;
	float LastEmptyMessage = -100.f;
};
