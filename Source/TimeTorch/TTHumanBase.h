#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TTFaceLogic.h"
#include "TTPhotoLogic.h"
#include "Templates/SharedPointer.h"
#include "TTHumanBase.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class ATTVehicle;
namespace TTFolk { struct Dress; }
namespace TTHouse { struct Leap; }
enum class ETTAction : uint8;

/** What the hand holds (only the look; the rules are in TTWeapons). */
enum class ETTGunLook : uint8
{
	None,
	Pistol,
	SMG,
	Shotgun,
	Rifle,
	Knife,
	Grenade,
	Bazooka,
	Sniper,
};

/**
 * Shared body for the player, pedestrians, police and robbers: a capsule character with a dressed
 * mannequin (material M_Person), code-driven animation (UTTHumanAnim), a gun, health and going down.
 * Civilians are never killed: at zero health they are knocked down and get up again.
 */
UCLASS(Abstract)
class TIMETORCH_API ATTHumanBase : public ACharacter
{
	GENERATED_BODY()

public:
	ATTHumanBase();

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	bool IsDead() const { return bDead; }
	/** A blow or a bullet from there, not more often than the eye can follow. */
	void Flinch(const FVector& From);
	/** A face of its own (TTFaceLogic.h): the number it is made from, and the age if that is known (below 0: any). */
	void SetFace(uint32 Seed, double Age = -1.0);
	/** The face of somebody else, at another age. */
	void TakeAfter(const ATTHumanBase& Other, double Age);
	const TTFace::Face& GetFace() const { return Face; }
	/** What the face shows now, and what it should show whatever happens (Count: as it comes). bAtOnce: without the way there. */
	TTFace::Mood GetMoodShown() const { return Mood; }
	void ShowMood(TTFace::Mood Wanted, bool bAtOnce = false);
	/** The model of the head: the cut of the hair, or what a machine has in front. */
	const FString& GetHeadName() const { return HeadName; }
	/** The eyes of those whose time has stopped. */
	void SetEyeGlow(const FLinearColor& Glow);
	/** One of them has gone out: -1 or 1, or 0. */
	int32 GetEyeOut() const;
	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }

	/** Point to aim at (upper chest). */
	FVector GetAimPoint() const;

	/** Called by vehicles that run into this character. */
	virtual void HitByVehicle(ATTVehicle* Vehicle, float Speed);

	void SetBodyColors(const FLinearColor& Shirt, const FLinearColor& Pants, const FLinearColor& Skin);

	bool IsMachine() const { return bAndroid; }
	void SetOpenJacket(bool bOpen) { bOpenJacket = bOpen; }

	/** Knocked down for a few seconds (civilians) - not dead. */
	/** Reloads, strikes, flinches... with the body only. Seconds: how long it takes, 0 = as recorded. */
	void PlayAction(ETTAction Action, float Seconds = 0.f);
	/** The ground under the feet of a standing person in cm (left, right). */
	FVector2f GetFeet() const { return Feet; }
	/** Crouches, or stands up again (TTCoverLogic.h). */
	void SetLow(bool bOn);
	bool IsLow() const { return bIsCrouched; }
	/** From the knees flat to the ground, or up on the knees again where there is room for it. */
	void SetFlat(bool bOn);
	bool IsFlat() const { return bFlat; }
	/** On the way there: 0 to 1. */
	float GetLaid() const { return Laid; }
	/** So far above (+) or below (-) the middle of the capsule is now what is at this height (cm) when somebody stands. */
	double RaisedTo(double Standing) const;
	/** On the way down or up: 0 to 1. */
	float GetSunk() const { return Sunk; }

	/** On the saddle or the open seat of a vehicle, seen by everybody; null = off it again. */
	void Ride(class ATTVehicle* On);
	class ATTVehicle* GetRide() const { return Rides.Get(); }
	bool IsRiding() const { return Rides.IsValid(); }

	/** Out of a house through a window, or into it. Then the body falls. */
	void BeginLeap(const TTHouse::Leap& Through, int32 House);
	bool IsLeaping() const { return LeapWay.IsValid(); }
	/** On the way through a window, or falling. */
	bool IsInAir() const;
	/** What others see of somebody and aim at: the chest, the head over the sill of a window, and the head of a player who leans out. Returns how many. */
	virtual int32 GetMarks(FVector (&Out)[3]) const;
	/** Knocked down or on the way up again. */
	bool IsDown() const { return DownTimer > 0.f || RiseTimer > 0.f; }
	/** Stands and breathes while the game waits: for the menu that shows the player. */
	void SetPosing(bool bOn);
	/** What the body does in a photo (TTPhoto::Poses), while it is posing; a negative one ends it. */
	virtual void SetPhotoPose(int32 Pose, int32 View);
	void KnockDown(const FVector& From, float Seconds);

	/** Tip of the barrel (where tracers start), or the chest without a gun. */
	FVector GetMuzzleLocation() const;
	bool IsInSpaceSuit() const { return bSpaceSuit; }
	int32 GetSuitParts() const { return SuitParts.Num(); }

	/** Kills the character. Killer may be null. */
	virtual void Die(AController* Killer);

protected:
	virtual void BeginPlay() override;

	virtual void Landed(const FHitResult& Hit) override;
	/** On the ground again after a fall that costs something. Drop: from the highest point, in cm. */
	virtual void OnFell(float Drop) {}
	/** The highest point since the feet left the ground. */
	float AirTop = 0.f;
	/** Hook for subclasses (crime reporting, panic). Called after health was reduced. */
	virtual void OnDamaged(float Amount, AController* EventInstigator, AActor* DamageCauser, bool bKilled) {}

	/** Restores a dead character (used by the player respawn). */
	void Revive();

	/** AI helper: steers towards a point with simple unstick behaviour. Returns the 2D distance left. */
	float MoveTowards(const FVector& Target, float DeltaSeconds);

	/** Civilians return true: they are knocked down instead of killed. */
	virtual bool IsProtected() const { return false; }
	virtual void OnGotUp() {}

	/** Body, clothes, head and gun; call it again after BodyType or HeadName changed. */
	void DressBody();
	void ApplyColors();
	void SetGun(ETTGunLook Look);
	/** Is there still a grenade in the hand, a rocket in the tube? */
	void ShowLoaded(bool bLoaded);
	void PaintGun();
	/** Puts a clothing item (SM_Wear_<Shape>) on, or takes off what is there when Shape is empty. Follows the head or the chest. */
	void SetWorn(int32 Slot, const FString& Shape, bool bOnHead, const FLinearColor& Color);
	/** Clothes, hair, cap and up to two things of a character of the city or of a battle royale. */
	void Dress(const TTFolk::Dress& Look);
	/** Cap in the given colour; a negative alpha hides it. */
	void SetCap(const FLinearColor& Color);
	/** On the Moon and on Mars people need air: machines do not, and neither do those whose time has stopped. */
	virtual bool NeedsSpaceSuit() const;
	/** Puts the space suit on or takes it off, as the map wants it. */
	void UpdateSpaceSuit();
	bool IsLongGun() const { return GunLook == ETTGunLook::Rifle || GunLook == ETTGunLook::Shotgun || GunLook == ETTGunLook::SMG || GunLook == ETTGunLook::Bazooka || GunLook == ETTGunLook::Sniper; }
	/** Muzzle flash, recoil of the arms. */
	void ShowShot();
	virtual float GetAimPitch() const { return 0.f; }
	/** How much the mouth moves, 0..1. */
	void SetTalking(float Amount);
	/** Lights of a machine: in the body and behind the visor. */
	/** Puts the plates and the head on; call it again after bBossBody changed. */
	void DressAsMachine();
	void SetMachineLights(const FLinearColor& BodyGlow, const FLinearColor& Visor, float VisorPower);

	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<UStaticMeshComponent> Cap;

	/** A modelled head (SM_Head_*) in place of the mannequin's blank one. */
	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FaceMID;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<UStaticMeshComponent> Gun;

	/** The rocket that looks out of the bazooka. */
	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<UStaticMeshComponent> Rocket;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BodyMIDs;

	UPROPERTY(EditAnywhere, Category = "Body")
	FLinearColor ShirtColor = FLinearColor(0.2f, 0.35f, 0.6f);

	UPROPERTY(EditAnywhere, Category = "Body")
	FLinearColor PantsColor = FLinearColor(0.12f, 0.12f, 0.15f);

	UPROPERTY(EditAnywhere, Category = "Body")
	FLinearColor SkinColor = FLinearColor(0.60f, 0.38f, 0.27f);

	UPROPERTY(EditAnywhere, Category = "Health")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleAnywhere, Category = "Health")
	float Health = 100.f;

	/** Hair colour and sleeves; chosen at random unless a subclass sets them before BeginPlay. */
	FLinearColor HairColor = FLinearColor(0.f, 0.f, 0.f, -1.f);
	float ShortSleeves = -1.f;
	/** 0 = Manny, 1 = Quinn, -1 = random. */
	int32 BodyType = -1;
	/** 0 = one is thrown when the body is dressed. */
	uint32 FaceSeed = 0;
	double FaceAge = -1.0;
	/** One of the faces the player can choose from; negative: made from FaceSeed. */
	int32 OwnFace = INDEX_NONE;
	/** What happens to it is seen in its face. */
	virtual TTFace::Mood GetMood() const;
	virtual bool IsFleeing() const { return false; }
	virtual bool IsAngry() const { return bWantsAimPose; }
	/** For the front of a machine and for those who sleep: which of the nine kinds it is. */
	virtual int32 GetKindNumber() const { return 0; }
	/** Again after the kind, the age or the number changed. */
	void UpdateFace();
	/** Seconds since the last blow. */
	float SinceHurt() const;
	float ScaredAt = -100.f;
	/** A machine: plates instead of clothes, a visor instead of a face. */
	bool bAndroid = false;
	bool bBossBody = false;
	FLinearColor PlateColor = FLinearColor(0.42f, 0.44f, 0.47f);
	/** Dark suit, white shirt and tie. */
	bool bSuit = false;
	FLinearColor TieColor = FLinearColor(0.02f, 0.02f, 0.022f);
	bool bOpenJacket = false;
	/** Piping of earned clothes (TTWardrobe::PipingOf). */
	int32 Piping = 0;
	FLinearColor TrimColor = FLinearColor(0.7f, 0.7f, 0.7f);
	float TrimGlow = 0.f;
	/** Weapons in a colour of their own; negative alpha = as they come. */
	FLinearColor GunColor = FLinearColor(0.f, 0.f, 0.f, -1.f);
	float GunGlow = 0.f;
	/** Gloves and shoes of their own; negative alpha = none. */
	FLinearColor GloveColor = FLinearColor(0.f, 0.f, 0.f, -1.f);
	FLinearColor ShoeColor = FLinearColor(0.f, 0.f, 0.f, -1.f);
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UStaticMeshComponent>> Worn;
	/** Its stripes; negative alpha = in the colour of the clothes below it. */
	FLinearColor StripeColor = FLinearColor(0.f, 0.f, 0.f, -1.f);
	bool bSpaceSuit = false;
	FLinearColor GetStripe() const;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SuitParts;
	TWeakObjectPtr<class ATTVehicle> Rides;
	/** Who sits on a saddle wears one, in the colour of the machine. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Helmet;

	bool bDead = false;
	float DownTimer = 0.f;
	/** Longest time for getting up: a body that nobody sees does not play the movement. */
	float RiseTimer = 0.f;
	int32 DownVariant = 0;
	float Recoil = 0.f;
	bool bLoaded = true;
	/** Arms that do not follow the movement: the right one of a throw, and both at a bazooka, whose tube lies on the shoulder. */
	TTPhoto::Arm HoldArms[2] = {TTPhoto::Hangs, TTPhoto::Hangs};
	float HoldBlend[2] = {0.f, 0.f};
	float ThrowTime = 10.f, CarryPitch = 0.f;
	void MoveArms(float DeltaSeconds);
	void PlaceTube();
	/** Tells the animation about them. */
	void PoseArms(struct FTTHumanPose& Pose) const;
	ETTGunLook GunLook = ETTGunLook::None;
	/** Negative alpha = no cap. */
	FLinearColor CapColor = FLinearColor(0.f, 0.f, 0.f, -1.f);
	/** Who goes down in the air falls to the ground: where that is, and how fast. */
	void DropToGround();
	float GroundZ = 0.f;
	float DropSpeed = -1.f;
	float StuckTime = 0.f;
	float AvoidTime = 0.f;
	float AvoidSign = 1.f;
	/** Stretches out the arms without a gun. */
	bool bReaches = false;
	/** Gun raised while aiming / shooting. */
	bool bWantsAimPose = false;

private:
	/** Adds a part that was modelled in the space of the reference pose. Origin = its pivot there; null = the bone itself. */
	UStaticMeshComponent* AddBodyPart(const TCHAR* MeshName, FName Bone, const FVector* Origin, bool bMirror);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> MachineParts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> LightMIDs;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VisorMID;

	void MoveLeap(float DeltaSeconds);
	TSharedPtr<TTHouse::Leap> LeapWay;
	int32 LeapHouse = INDEX_NONE;
	float LeapTime = 0.f;
	double LeapBase = 0.0;
	bool bLeapBroke = false;

	float Talking = 0.f;
	float NextFlinch = 0.f;

	/** Hair that fits below what is worn on the head. */
	void UpdateHead();
	void ShowFace(float DeltaSeconds);
	FString HeadName;
	TTFace::Face Face = TTFace::Make(0, true, 0.2);
	TTFace::Mood Mood = TTFace::Mood::Calm, MoodWanted = TTFace::Mood::Count;
	/** The eight numbers of TTFace::Look on their way to the next look, and those the material has. */
	double Feels[8] = {0, 0, 1, 0, 0.1, 0, 1, 0};
	float Painted[8] = {};
	bool bFaceNew = true, bWasAngry = false;
	float HurtAt = -100.f, AngryAt = -100.f, FiredAt = -100.f;
	float Sunk = 0.f, Laid = 0.f;
	bool bFlat = false;
	/** How the body lies: moved away from a wall (cm), along a slope (rad), and how far it has crawled (rad). */
	float Slid = 0.f, Slope = 0.f, Crawled = 0.f;
	void Settle(float DeltaSeconds);
	FVector2f Feet = FVector2f::ZeroVector;
	/** Looks for the kerb, the step or the slope under each foot; only near the camera. */
	void FeelGround(float DeltaSeconds);
	/** Somebody near the player is heard walking. */
	void Tread(float DeltaSeconds);
	/** Drags the feet. */
	virtual bool Drags() const { return false; }
	float Trod = 0.f; // cm since the last step

	/** Picks the falling animation from where the push came from. */
	void ChooseDownVariant(const FVector& From);
};
