#include "TTHumanAnim.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Misc/PackageName.h"
#include "TimeTorch.h"

namespace
{
	const TCHAR* AnimRoot = TEXT("/Game/Characters/Mannequins/Anims/");

	UAnimSequence* LoadSequence(const FString& Path)
	{
		const FString Package = FString(AnimRoot) + Path;
		return FPackageName::DoesPackageExist(Package)
			? LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package))) : nullptr;
	}

	/** Ground speed the animation was made for, from its root motion. */
	float NaturalSpeed(const UAnimSequence* Sequence, float Fallback)
	{
		if (!Sequence || Sequence->GetPlayLength() <= 0.f)
		{
			return Fallback;
		}
		const FTransform Moved = Sequence->ExtractRootMotionFromRange(0.0, Sequence->GetPlayLength(), FAnimExtractContext());
		const float Speed = static_cast<float>(Moved.GetTranslation().Size2D()) / Sequence->GetPlayLength();
		return Speed > 20.f ? Speed : Fallback;
	}
}

bool UTTHumanAnim::LoadAnimations()
{
	return LoadSequence(TEXT("Unarmed/MM_Idle")) != nullptr;
}

void UTTHumanAnim::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	const TCHAR* Names[3] = {TEXT("Unarmed"), TEXT("Pistol"), TEXT("Rifle")};
	const TCHAR* Idles[3] = {TEXT("Unarmed/MM_Idle"), TEXT("Pistol/MF_Pistol_Idle_ADS"), TEXT("Rifle/MF_Rifle_Idle_ADS")};
	const TCHAR* Dirs[4] = {TEXT("Fwd"), TEXT("Bwd"), TEXT("Left"), TEXT("Right")};
	bReady = true;
	for (int32 K = 0; K < 3; ++K)
	{
		FTTMoveSet& Set = Sets[K];
		Set.Idle = LoadSequence(Idles[K]);
		Set.Walk.Reset();
		Set.Jog.Reset();
		for (const TCHAR* Dir : Dirs)
		{
			Set.Walk.Add(LoadSequence(FString::Printf(TEXT("%s/Walk/MF_%s_Walk_%s"), Names[K], Names[K], Dir)));
			Set.Jog.Add(LoadSequence(FString::Printf(TEXT("%s/Jog/MF_%s_Jog_%s"), Names[K], Names[K], Dir)));
			bReady = bReady && Set.Walk.Last() && Set.Jog.Last();
		}
		bReady = bReady && Set.Idle;
		Set.WalkSpeed = NaturalSpeed(Set.Walk[0], 150.f);
		Set.JogSpeed = FMath::Max(Set.WalkSpeed + 50.f, NaturalSpeed(Set.Jog[0], 450.f));
	}
	Fall = LoadSequence(TEXT("Unarmed/Jump/MM_Fall_Loop"));
	Downs.Reset();
	for (const TCHAR* Name : {TEXT("Front_01"), TEXT("Back_01"), TEXT("Left_01"), TEXT("Right_01"), TEXT("Front_02"), TEXT("Front_03")})
	{
		Downs.Add(LoadSequence(FString::Printf(TEXT("Death/MM_Death_%s"), Name)));
		bReady = bReady && Downs.Last();
	}
	bReady = bReady && Fall;
	// People must not walk in step.
	Phase = FMath::FRand();
	IdleTime = FMath::FRand() * 5.f;
}

void UTTHumanAnim::Advance(float Dt, FTTHumanAnimProxy& Proxy)
{
	Proxy.Layers.Reset();
	if (!bReady)
	{
		return;
	}
	SmoothSpeed = FMath::FInterpTo(SmoothSpeed, Pose.Speed, Dt, 10.f);
	SmoothPitch = FMath::FInterpTo(SmoothPitch, Pose.AimPitch, Dt, 14.f);
	AimAlpha = FMath::FInterpTo(AimAlpha, Pose.bAiming ? 1.f : 0.f, Dt, 11.f);
	AirAlpha = FMath::FInterpTo(AirAlpha, Pose.bInAir ? 1.f : 0.f, Dt, 9.f);
	IdleTime += Dt;

	const UAnimSequence* Down = Downs[FMath::Clamp(Pose.DownVariant, 0, Downs.Num() - 1)];
	if (Pose.bDown)
	{
		DownAlpha = FMath::Min(1.f, DownAlpha + Dt * 7.f);
		DownTime = FMath::Min(Down->GetPlayLength() - 0.02f, DownTime + Dt);
	}
	else if (DownTime > 0.f)
	{
		// Getting up is the fall played backwards.
		DownTime = FMath::Max(0.f, DownTime - Dt * 0.9f);
	}
	else
	{
		DownAlpha = FMath::Max(0.f, DownAlpha - Dt * 4.f);
	}

	const FTTMoveSet& Relaxed = Sets[0];
	const FTTMoveSet& Armed = Sets[Pose.bLongGun ? 2 : 1];
	const float Upright = 1.f - DownAlpha;
	const float Ground = 1.f - AirAlpha;

	// All walk and jog cycles share one phase, so feet stay in step while blending.
	float Run = FMath::GetMappedRangeValueClamped(FVector2f(Relaxed.WalkSpeed * 1.2f, Relaxed.JogSpeed), FVector2f(0.f, 1.f), SmoothSpeed);
	const float Moving = FMath::Clamp(SmoothSpeed / (Relaxed.WalkSpeed * 0.6f), 0.f, 1.f);
	const float Stride = FMath::Lerp(Relaxed.WalkSpeed * Relaxed.Walk[0]->GetPlayLength(), Relaxed.JogSpeed * Relaxed.Jog[0]->GetPlayLength(), Run);
	Phase = FMath::Frac(Phase + Dt * SmoothSpeed / FMath::Max(60.f, Stride));

	auto AddSet = [&](const FTTMoveSet& Set, float Weight, float Direction)
	{
		if (Weight < 0.01f)
		{
			return;
		}
		Proxy.Layers.Add({Set.Idle, FMath::Fmod(IdleTime, Set.Idle->GetPlayLength()), Weight * (1.f - Moving)});
		const float Rad = FMath::DegreesToRadians(Direction);
		const float Fwd = FMath::Cos(Rad), Side = FMath::Sin(Rad);
		const float Sum = FMath::Max(0.01f, FMath::Abs(Fwd) + FMath::Abs(Side));
		const TPair<int32, float> Parts[2] = {{Fwd >= 0.f ? 0 : 1, FMath::Abs(Fwd) / Sum}, {Side >= 0.f ? 3 : 2, FMath::Abs(Side) / Sum}};
		for (const TPair<int32, float>& Part : Parts)
		{
			if (Part.Value * Moving < 0.02f)
			{
				continue;
			}
			const UAnimSequence* Walk = Set.Walk[Part.Key];
			const UAnimSequence* Jog = Set.Jog[Part.Key];
			Proxy.Layers.Add({Walk, Phase * Walk->GetPlayLength(), Weight * Moving * Part.Value * (1.f - Run)});
			Proxy.Layers.Add({Jog, Phase * Jog->GetPlayLength(), Weight * Moving * Part.Value * Run});
		}
	};
	AddSet(Relaxed, Upright * Ground * (1.f - AimAlpha), 0.f);
	AddSet(Armed, Upright * Ground * AimAlpha, Pose.Direction);
	Proxy.Layers.Add({Fall, FMath::Fmod(IdleTime, Fall->GetPlayLength()), Upright * AirAlpha});
	Proxy.Layers.Add({Down, DownTime, DownAlpha});
	Proxy.Layers.RemoveAll([](const FTTHumanAnimProxy::FLayer& L) { return L.Weight < 0.01f; });
	Proxy.AimAlpha = AimAlpha * Upright;
	Proxy.Pitch = (SmoothPitch + Pose.Recoil * 7.f) * Proxy.AimAlpha;
}

void FTTHumanAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (UTTHumanAnim* Anim = Cast<UTTHumanAnim>(InAnimInstance))
	{
		Anim->Advance(DeltaSeconds, *this);
	}
}

bool FTTHumanAnimProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	if (Layers.IsEmpty())
	{
		return true;
	}
	auto Sample = [](const FLayer& L, FPoseContext& Out)
	{
		FAnimationPoseData Data(Out);
		// "Extract" root motion so that the root stays in place; the character movement moves the actor.
		L.Sequence->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(L.Time), true));
	};
	Sample(Layers[0], Output);
	float Total = Layers[0].Weight;
	for (int32 K = 1; K < Layers.Num(); ++K)
	{
		FPoseContext Next(Output);
		Next.ResetToRefPose();
		Sample(Layers[K], Next);
		Total += Layers[K].Weight;
		const float Alpha = Layers[K].Weight / Total;
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			Output.Pose[Bone].BlendWith(Next.Pose[Bone], Alpha);
		}
	}
	Output.Pose.NormalizeRotations();

	if (FMath::Abs(Pitch) > 0.3f)
	{
		// Look up and down with the upper spine. The mannequin faces +Y in component space.
		FCSPose<FCompactPose> Component;
		Component.InitPose(Output.Pose);
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		static const FName Spine[3] = {TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04")};
		const FQuat Turn(FVector::ForwardVector, FMath::DegreesToRadians(Pitch / 3.f));
		for (const FName& Name : Spine)
		{
			const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Name);
			const FCompactPoseBoneIndex Bone = PoseIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
			if (!Bone.IsValid())
			{
				continue;
			}
			FTransform T = Component.GetComponentSpaceTransform(Bone);
			T.SetRotation(Turn * T.GetRotation());
			const FBoneTransform Change(Bone, T);
			Component.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Component), Output.Pose);
	}
	return true;
}
