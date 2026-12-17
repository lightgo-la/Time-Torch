#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "TTHumanAnim.generated.h"

class UAnimSequence;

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
	float Pitch = 0.f;
	float AimAlpha = 0.f;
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

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FTTHumanAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }

private:
	friend struct FTTHumanAnimProxy;
	void Advance(float DeltaSeconds, FTTHumanAnimProxy& Proxy);

	UPROPERTY(Transient)
	FTTMoveSet Sets[3];

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Fall;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequence>> Downs;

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
