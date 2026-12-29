#include "TTHumanAnim.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Misc/PackageName.h"
#include "TTPhotoLogic.h"
#include "TimeTorch.h"
#include "TwoBoneIK.h"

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
	UTTHumanAnim* All = GetMutableDefault<UTTHumanAnim>();
	if (!All->bReady)
	{
		All->Load();
	}
	for (int32 K = 0; K < 3; ++K)
	{
		Sets[K] = All->Sets[K];
	}
	for (int32 K = 0; K < 2; ++K)
	{
		Reloads[K] = All->Reloads[K];
		Fires[K] = All->Fires[K];
	}
	Fall = All->Fall;
	Downs = All->Downs;
	Jump = All->Jump;
	Land = All->Land;
	Strikes = All->Strikes;
	Hits = All->Hits;
	bReady = All->bReady;
	// People must not walk in step.
	Phase = FMath::FRand();
	IdleTime = FMath::FRand() * 5.f;
}

void UTTHumanAnim::Load()
{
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
	// Without these the body simply does less.
	Jump = LoadSequence(TEXT("Unarmed/Jump/MM_Jump"));
	Land = LoadSequence(TEXT("Unarmed/Jump/MM_Land"));
	Reloads[0] = LoadSequence(TEXT("Pistol/MM_Pistol_Reload"));
	Reloads[1] = LoadSequence(TEXT("Rifle/MM_Rifle_Reload"));
	Fires[0] = LoadSequence(TEXT("Pistol/MM_Pistol_Fire"));
	Fires[1] = LoadSequence(TEXT("Rifle/MM_Rifle_Fire"));
	Strikes = {LoadSequence(TEXT("Unarmed/Attack/MM_Attack_01")), LoadSequence(TEXT("Unarmed/Attack/MM_Attack_02"))};
	Hits = {LoadSequence(TEXT("Rifle/HitReact/MM_HitReact_Front_Lgt_01")), LoadSequence(TEXT("Rifle/HitReact/MM_HitReact_Front_Lgt_02")),
		LoadSequence(TEXT("Rifle/HitReact/MM_HitReact_Front_Med_01")), LoadSequence(TEXT("Rifle/HitReact/MM_HitReact_Back_Med_01"))};
}

void UTTHumanAnim::Play(ETTAction Action, float Seconds)
{
	const int32 Kind = Pose.bLongGun ? 1 : 0;
	const UAnimSequence* Sequence = nullptr;
	FOnce* Slot = &Upper;
	switch (Action)
	{
	case ETTAction::Reload: Sequence = Reloads[Kind]; break;
	case ETTAction::Strike: Sequence = Strikes.IsEmpty() ? nullptr : Strikes[FMath::RandRange(0, Strikes.Num() - 1)]; break;
	case ETTAction::HitFront: Sequence = Hits.IsEmpty() ? nullptr : Hits[FMath::RandRange(0, 2)]; Slot = &Adds[0]; break;
	case ETTAction::HitBack: Sequence = Hits.IsEmpty() ? nullptr : Hits[3]; Slot = &Adds[0]; break;
	case ETTAction::Fire: Sequence = Fires[Kind]; Slot = &Adds[1]; break;
	default:
		// Fades out from where it is.
		if (Upper.Sequence)
		{
			Upper.Time = FMath::Max(Upper.Time, Upper.Sequence->GetPlayLength() - 0.15f * Upper.Rate);
		}
		return;
	}
	if (Sequence)
	{
		Slot->Sequence = Sequence;
		Slot->Time = 0.f;
		Slot->Rate = Seconds > 0.f ? Sequence->GetPlayLength() / Seconds : 1.f;
	}
}

void UTTHumanAnim::Advance(float Dt, FTTHumanAnimProxy& Proxy)
{
	Proxy.Layers.Reset();
	Proxy.Adds.Reset();
	Proxy.Upper = FTTHumanAnimProxy::FLayer();
	if (!bReady)
	{
		return;
	}
	SmoothSpeed = FMath::FInterpTo(SmoothSpeed, Pose.Speed, Dt, 10.f);
	SmoothPitch = FMath::FInterpTo(SmoothPitch, Pose.AimPitch, Dt, 14.f);
	AimAlpha = FMath::FInterpTo(AimAlpha, Pose.bAiming ? 1.f : 0.f, Dt, 11.f);
	AirAlpha = FMath::FInterpTo(AirAlpha, Pose.bInAir ? 1.f : 0.f, Dt, 9.f);
	IdleTime += Dt;
	if (Pose.bInAir)
	{
		if (AirTime <= 0.f)
		{
			bJumped = Pose.bRising;
		}
		AirTime += Dt;
	}
	else
	{
		if (AirTime > 0.3f)
		{
			LandTime = 0.f;
		}
		AirTime = 0.f;
		LandTime += Dt;
	}

	const UAnimSequence* Down = Downs[FMath::Clamp(Pose.DownVariant, 0, Downs.Num() - 1)];
	if (Pose.bDown)
	{
		DownAlpha = FMath::Min(1.f, DownAlpha + Dt * 7.f);
		DownTime = FMath::Min(Down->GetPlayLength() - 0.02f, DownTime + Dt);
	}
	else if (DownTime > 0.f)
	{
		// Getting up is the fall backwards: slowly off the ground, quicker in the middle, and it settles at the end.
		const float Part = FMath::Clamp(DownTime / FMath::Max(0.1f, Down->GetPlayLength()), 0.f, 1.f);
		DownTime = FMath::Max(0.f, DownTime - Dt * (0.5f + 0.9f * FMath::Sin(PI * Part)));
	}
	else
	{
		DownAlpha = FMath::Max(0.f, DownAlpha - Dt * 4.f);
	}

	const FTTMoveSet& Relaxed = Sets[0];
	const FTTMoveSet& Armed = Sets[Pose.bLongGun ? 2 : 1];
	const float Upright = 1.f - DownAlpha;
	// The knees give way after a jump, less while running on.
	const float LandAlpha = Land ? FMath::Clamp(1.f - LandTime / 0.5f, 0.f, 1.f) * FMath::GetMappedRangeValueClamped(FVector2f(100.f, 450.f), FVector2f(0.9f, 0.3f), Pose.Speed) : 0.f;
	const float Ground = (1.f - AirAlpha) * (1.f - LandAlpha);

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
	const float JumpAlpha = Jump && bJumped ? 1.f - FMath::SmoothStep(0.45f, 0.8f, AirTime) : 0.f;
	Proxy.Layers.Add({Fall, FMath::Fmod(IdleTime, Fall->GetPlayLength()), Upright * AirAlpha * (1.f - JumpAlpha)});
	if (JumpAlpha > 0.f)
	{
		Proxy.Layers.Add({Jump, FMath::Min(AirTime, Jump->GetPlayLength() - 0.02f), Upright * AirAlpha * JumpAlpha});
	}
	if (LandAlpha > 0.f)
	{
		Proxy.Layers.Add({Land, FMath::Min(LandTime, Land->GetPlayLength() - 0.02f), Upright * (1.f - AirAlpha) * LandAlpha});
	}
	Proxy.Layers.Add({Down, DownTime, DownAlpha});
	Proxy.Layers.RemoveAll([](const FTTHumanAnimProxy::FLayer& L) { return L.Weight < 0.01f; });
	Proxy.AimAlpha = AimAlpha * Upright;
	Proxy.Pitch = (SmoothPitch + Pose.Recoil * 3.f) * Proxy.AimAlpha;

	UpperWeight = 0.f;
	if (Upper.Sequence)
	{
		Upper.Time += Dt * Upper.Rate;
		const float Left = (Upper.Sequence->GetPlayLength() - Upper.Time) / Upper.Rate;
		if (Left <= 0.f || Pose.bDown)
		{
			Upper.Sequence = nullptr;
		}
		else
		{
			UpperWeight = Upright * FMath::SmoothStep(0.f, 1.f, FMath::Min(Upper.Time / Upper.Rate / 0.12f, Left / 0.18f));
			Proxy.Upper = {Upper.Sequence, Upper.Time, UpperWeight};
		}
	}
	for (FOnce& Add : Adds)
	{
		if (!Add.Sequence)
		{
			continue;
		}
		Add.Time += Dt * Add.Rate;
		if (Add.Time >= Add.Sequence->GetPlayLength() || Pose.bDown)
		{
			Add.Sequence = nullptr;
			continue;
		}
		const float Weight = Upright * (&Add == &Adds[1] ? AimAlpha : 0.9f);
		if (Weight > 0.02f && Add.Sequence->IsValidAdditive())
		{
			Proxy.Adds.Add({Add.Sequence, Add.Time, Weight});
		}
	}
	Proxy.FootLeft = Pose.FootLeft * Upright * Ground;
	Proxy.FootRight = Pose.FootRight * Upright * Ground;
	Proxy.Arms[0] = Pose.Arms[0];
	Proxy.Arms[1] = Pose.Arms[1];
	Proxy.ArmBlend[0] = Pose.ArmBlend[0];
	Proxy.ArmBlend[1] = Pose.ArmBlend[1];
	Proxy.HeadTilt = Pose.HeadTilt;
	Proxy.HeadTurn = Pose.HeadTurn;
	Proxy.HeadLift = Pose.HeadLift;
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

	const FBoneContainer& Known = Output.Pose.GetBoneContainer();
	if (Upper.Sequence && Upper.Weight > 0.01f)
	{
		// The legs go on with what they do; the spine passes the movement on step by step.
		static const FName Steps[3] = {TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03")};
		FCompactPoseBoneIndex Marks[3] = {FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE)};
		for (int32 K = 0; K < 3; ++K)
		{
			const int32 PoseIndex = Known.GetPoseBoneIndexForBoneName(Steps[K]);
			Marks[K] = PoseIndex != INDEX_NONE ? Known.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex)) : Marks[K];
		}
		FPoseContext Next(Output);
		Next.ResetToRefPose();
		Sample(Upper, Next);
		TArray<float, TInlineAllocator<128>> Shares;
		Shares.SetNumZeroed(Output.Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Output.Pose.GetParentBoneIndex(Bone);
			float Share = Parent.IsValid() ? Shares[Parent.GetInt()] : 0.f;
			for (int32 K = 0; K < 3; ++K)
			{
				Share = Bone == Marks[K] ? (K + 1) / 3.f : Share;
			}
			Shares[Bone.GetInt()] = Share;
			if (Share > 0.f)
			{
				Output.Pose[Bone].BlendWith(Next.Pose[Bone], Share * Upper.Weight);
			}
		}
		Output.Pose.NormalizeRotations();
	}
	for (const FLayer& Add : Adds)
	{
		FPoseContext Change(Output, true);
		Change.ResetToAdditiveIdentity();
		Sample(Add, Change);
		FAnimationPoseData Base(Output);
		const FAnimationPoseData Delta(Change);
		FAnimationRuntime::AccumulateAdditivePose(Base, Delta, Add.Weight, Add.Sequence->GetAdditiveAnimType());
		Output.Pose.NormalizeRotations();
	}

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
	if (FMath::Abs(FootLeft) > 0.3f || FMath::Abs(FootRight) > 0.3f)
	{
		PlantFeet(Output);
	}
	if (Arms[0] || Arms[1] || HeadTilt != 0.f || HeadTurn != 0.f || HeadLift != 0.f)
	{
		PlaceArms(Output);
	}
	return true;
}

void FTTHumanAnimProxy::PlaceArms(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto Find = [&Bones](const TCHAR* Name)
	{
		const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return PoseIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
	};
	FCSPose<FCompactPose> Component;
	Component.InitPose(Output.Pose);
	// The mannequin faces +Y in component space, its left hand is at +X.
	const FCompactPoseBoneIndex Heads[2] = {Find(TEXT("neck_01")), Find(TEXT("head"))};
	for (const FCompactPoseBoneIndex Bone : Heads)
	{
		if (Bone.IsValid())
		{
			// Half in the neck, half in the head.
			FTransform T = Component.GetComponentSpaceTransform(Bone);
			T.SetRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(HeadTurn * 0.5f)) * FQuat(FVector::RightVector, FMath::DegreesToRadians(HeadTilt * -0.5f)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(HeadLift * 0.5f)) * T.GetRotation());
			const FBoneTransform Change(Bone, T);
			Component.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}
	}
	const FCompactPoseBoneIndex Limbs[2][3] = {{Find(TEXT("upperarm_l")), Find(TEXT("lowerarm_l")), Find(TEXT("hand_l"))}, {Find(TEXT("upperarm_r")), Find(TEXT("lowerarm_r")), Find(TEXT("hand_r"))}};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const TTPhoto::Arm* A = Arms[Side];
		if (!A || !Limbs[Side][0].IsValid() || !Limbs[Side][1].IsValid() || !Limbs[Side][2].IsValid())
		{
			continue;
		}
		const double Out = Side == 0 ? 1.0 : -1.0;
		FTransform UpperArm = Component.GetComponentSpaceTransform(Limbs[Side][0]);
		FTransform LowerArm = Component.GetComponentSpaceTransform(Limbs[Side][1]);
		FTransform Hand = Component.GetComponentSpaceTransform(Limbs[Side][2]);
		const FQuat Held = LowerArm.GetRotation().Inverse() * Hand.GetRotation();
		const FVector Shoulder = UpperArm.GetLocation();
		AnimationCore::SolveTwoBoneIK(UpperArm, LowerArm, Hand, Shoulder + FVector(A->ElbowOut * Out, A->ElbowAhead, A->ElbowUp) * 100.0, Shoulder + FVector(A->Out * Out, A->Ahead, A->Up) * 100.0, false, 1.0, 1.0);
		// The hand goes with the lower arm, and both turn about it: more at the wrist than at the elbow.
		const FVector Along = (Hand.GetLocation() - LowerArm.GetLocation()).GetSafeNormal();
		const double Twist = FMath::DegreesToRadians(A->Twist) * Out;
		LowerArm.SetRotation(FQuat(Along, Twist * 0.5) * LowerArm.GetRotation());
		Hand.SetRotation(FQuat(Along, Twist * 0.5) * LowerArm.GetRotation() * Held);
		const FBoneTransform Changes[3] = {FBoneTransform(Limbs[Side][0], UpperArm), FBoneTransform(Limbs[Side][1], LowerArm), FBoneTransform(Limbs[Side][2], Hand)};
		Component.LocalBlendCSBoneTransforms(MakeArrayView(Changes, 3), ArmBlend[Side]);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Component), Output.Pose);
}

void FTTHumanAnimProxy::PlantFeet(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto Find = [&Bones](const TCHAR* Name)
	{
		const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return PoseIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
	};
	const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis"));
	const FCompactPoseBoneIndex Legs[2][3] = {{Find(TEXT("thigh_l")), Find(TEXT("calf_l")), Find(TEXT("foot_l"))}, {Find(TEXT("thigh_r")), Find(TEXT("calf_r")), Find(TEXT("foot_r"))}};
	if (!Pelvis.IsValid() || !Legs[0][0].IsValid() || !Legs[0][1].IsValid() || !Legs[0][2].IsValid() || !Legs[1][0].IsValid() || !Legs[1][1].IsValid() || !Legs[1][2].IsValid())
	{
		return;
	}
	FCSPose<FCompactPose> Component;
	Component.InitPose(Output.Pose);
	FVector Goals[2] = {Component.GetComponentSpaceTransform(Legs[0][2]).GetLocation(), Component.GetComponentSpaceTransform(Legs[1][2]).GetLocation()};
	Goals[0].Z += FootLeft;
	Goals[1].Z += FootRight;
	// The hips go down to the lower foot, the other knee bends.
	FTransform Hip = Component.GetComponentSpaceTransform(Pelvis);
	Hip.AddToTranslation(FVector(0.0, 0.0, FMath::Min3(0.f, FootLeft, FootRight)));
	const FBoneTransform Down(Pelvis, Hip);
	Component.LocalBlendCSBoneTransforms(MakeArrayView(&Down, 1), 1.f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FTransform Thigh = Component.GetComponentSpaceTransform(Legs[Side][0]);
		FTransform Calf = Component.GetComponentSpaceTransform(Legs[Side][1]);
		FTransform Foot = Component.GetComponentSpaceTransform(Legs[Side][2]);
		AnimationCore::SolveTwoBoneIK(Thigh, Calf, Foot, Calf.GetLocation() + FVector(0.0, 40.0, 0.0), Goals[Side], false, 1.0, 1.0);
		const FBoneTransform Changes[3] = {FBoneTransform(Legs[Side][0], Thigh), FBoneTransform(Legs[Side][1], Calf), FBoneTransform(Legs[Side][2], Foot)};
		Component.LocalBlendCSBoneTransforms(MakeArrayView(Changes, 3), 1.f);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Component), Output.Pose);
}
