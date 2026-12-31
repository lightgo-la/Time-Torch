#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "TTCarLogic.h"
#include "TTHumanAnim.generated.h"

class UAnimSequence;
namespace TTPhoto { struct Arm; }

/** Something the body does once, on top of standing and walking. */
enum class ETTAction : uint8
{
	None,
	Reload,
	Strike,
	HitFront,
	HitBack,
	Fire,
};

/** What the body should show; filled by ATTHumanBase on the game thread. */
struct FTTHumanPose
{
	float Speed = 0.f;
	/** Degrees between facing and movement, -180..180. */
	float Direction = 0.f;
	float AimPitch = 0.f;
	/** 0..1, kicks back after a shot. */
	float Recoil = 0.f;
	bool bAiming = false;
	bool bLongGun = false;
	bool bInAir = false;
	bool bDown = false;
	/** Which of the falling animations to use. */
	int32 DownVariant = 0;
	/** Moving upwards at the start of a jump. */
	bool bRising = false;
	/** How far the ground under each foot is above (+) or below (-) the place where the animation puts it, in cm. */
	float FootLeft = 0.f;
	float FootRight = 0.f;
	/** For a photo (TTPhotoLogic.h): where the left and the right hand go; null = as the animation has it. */
	const TTPhoto::Arm* Arms[2] = {nullptr, nullptr};
	/** How far the arms go there: 0 leaves them where the movement has them. */
	float ArmBlend[2] = {1.f, 1.f};
	/** The head leans to its right side and turns to its right, in degrees. */
	float HeadTilt = 0.f;
	float HeadTurn = 0.f;
	float HeadLift = 0.f;
	/** Crouched: 0 to 1. */
	float Low = 0.f;
	/** From there flat on the ground: 0 to 1. Slope: how much higher the head lies than the feet (rad); Slid: moved ahead (cm). */
	float Flat = 0.f, Slope = 0.f, Slid = 0.f;
	/** How far it has crawled (rad, one turn is a pull of each arm), and how much of the movement is seen. */
	float Crawled = 0.f, Crawl = 0.f;
	/** On a vehicle: where its kind has the seat, the bars and the rests; how far the front wheel is turned (degrees), and how large the person is. */
	const TTCar::Kind* Seat = nullptr;
	float Steer = 0.f, Size = 1.f;
};

/** One locomotion set: idle, then walk and jog in four directions (forward, back, left, right). */
USTRUCT()
struct FTTMoveSet
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Walk;

	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Jog;

	float WalkSpeed = 150.f;
	float JogSpeed = 450.f;
};

/** Evaluates the pose on a worker thread without an animation blueprint. */
struct FTTHumanAnimProxy : public FAnimInstanceProxy
{
	using FAnimInstanceProxy::FAnimInstanceProxy;

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	struct FLayer
	{
		const UAnimSequence* Sequence = nullptr;
		float Time = 0.f;
		float Weight = 0.f;
	};
	TArray<FLayer, TInlineAllocator<10>> Layers;
	/** Only for the upper body: reloading, striking. */
	FLayer Upper;
	/** Added to everything: being hit, the kick of a shot. */
	TArray<FLayer, TInlineAllocator<2>> Adds;
	float Pitch = 0.f;
	float AimAlpha = 0.f;
	float FootLeft = 0.f;
	float FootRight = 0.f;
	const TTPhoto::Arm* Arms[2] = {nullptr, nullptr};
	float ArmBlend[2] = {1.f, 1.f};
	float Low = 0.f, Flat = 0.f, Slope = 0.f, Slid = 0.f, Crawled = 0.f, Crawl = 0.f;
	/** 1 when the feet stand still. */
	float Still = 1.f;
	float HeadTilt = 0.f;
	float HeadTurn = 0.f;
	float HeadLift = 0.f;
	const TTCar::Kind* Seat = nullptr;
	float Steer = 0.f, Size = 1.f;

private:
	void Sit(FPoseContext& Output) const;
	void PlantFeet(FPoseContext& Output) const;
	void PlaceArms(FPoseContext& Output) const;
};

/** Code-driven animation: walk / run by speed and direction, aiming, falling, being knocked down and getting up. */
UCLASS(Transient, NotBlueprintable)
class TIMETORCH_API UTTHumanAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	FTTHumanPose Pose;

	/** Loads the mannequin animations once; false when they are not in the project. */
	static bool LoadAnimations();

	/** Seconds: how long it takes; 0 = as recorded. None stops reloading. */
	void Play(ETTAction Action, float Seconds = 0.f);
	/** Share of the upper body that a reload or a strike has right now, 0..1. */
	float GetUpperWeight() const { return UpperWeight; }
	/** False while the body lies or gets up. */
	bool IsUpright() const { return DownTime <= 0.f; }
	/** At once, for somebody who starts anew at another place. */
	void StandUp() { DownTime = DownAlpha = 0.f; Pose.bDown = false; }
	bool IsFlinching() const { return Adds[0].Sequence != nullptr; }

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FTTHumanAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }

private:
	friend struct FTTHumanAnimProxy;
	/** Finds all movements. Done once for the class: a crowd takes them from there. */
	void Load();
	void Advance(float DeltaSeconds, FTTHumanAnimProxy& Proxy);

	UPROPERTY(Transient)
	FTTMoveSet Sets[3];

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Fall;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Downs;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Jump;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Land;

	/** Pistol, long gun. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Reloads[2];

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Fires[2];

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Strikes;

	/** Three from the front, one from behind. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Hits;

	struct FOnce
	{
		const UAnimSequence* Sequence = nullptr;
		float Time = 0.f;
		float Rate = 1.f;
	};
	FOnce Upper;
	/** 0: being hit, 1: a shot. */
	FOnce Adds[2];
	float UpperWeight = 0.f;
	float AirTime = 0.f;
	float LandTime = 10.f;
	bool bJumped = false;

	bool bReady = false;
	float Phase = 0.f;
	float IdleTime = 0.f;
	float SmoothSpeed = 0.f;
	float SmoothPitch = 0.f;
	float AimAlpha = 0.f;
	float AirAlpha = 0.f;
	float DownAlpha = 0.f;
	float DownTime = 0.f;
};
