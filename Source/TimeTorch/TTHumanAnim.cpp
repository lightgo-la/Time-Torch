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
		UAnimSequence* Sequence = FPackageName::DoesPackageExist(Package)
			? LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *FPackageName::GetShortName(Package))) : nullptr;
		// The class keeps the movements from one city to the next (Load), but in a packed game nothing that a class object holds is safe:
		// it was made at the start, and what was made then is not looked through when memory is cleared. Without this the next city read freed memory.
		if (Sequence && !Sequence->IsRooted())
		{
			Sequence->AddToRoot();
		}
		return Sequence;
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
	Proxy.FootLeft = Pose.FootLeft * Upright * Ground * (1.f - Pose.Flat);
	Proxy.FootRight = Pose.FootRight * Upright * Ground * (1.f - Pose.Flat);
	Proxy.Arms[0] = Pose.Arms[0];
	Proxy.Arms[1] = Pose.Arms[1];
	Proxy.ArmBlend[0] = Pose.ArmBlend[0];
	Proxy.ArmBlend[1] = Pose.ArmBlend[1];
	Proxy.Low = Pose.Low * Upright;
	Proxy.Flat = Pose.Flat * Upright;
	Proxy.Slope = Pose.Slope;
	Proxy.Slid = Pose.Slid;
	Proxy.Crawled = Pose.Crawled;
	Proxy.Crawl = Pose.Crawl;
	Proxy.Still = 1.f - Moving;
	Proxy.HeadTilt = Pose.HeadTilt;
	Proxy.HeadTurn = Pose.HeadTurn;
	Proxy.HeadLift = Pose.HeadLift;
	Proxy.Seat = Pose.Seat;
	Proxy.Steer = Pose.Steer;
	Proxy.Size = Pose.Size;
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

	// Who lies looks up and down with the arms and the head (below).
	const float Bend = Pitch * (1.f - Flat);
	if (FMath::Abs(Bend) > 0.3f)
	{
		// Look up and down with the upper spine. The mannequin faces +Y in component space.
		FCSPose<FCompactPose> Component;
		Component.InitPose(Output.Pose);
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		static const FName Spine[3] = {TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04")};
		const FQuat Turn(FVector::ForwardVector, FMath::DegreesToRadians(Bend / 3.f));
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
	if (FMath::Abs(FootLeft) > 0.3f || FMath::Abs(FootRight) > 0.3f || Low > 0.01f)
	{
		PlantFeet(Output);
	}
	if (Arms[0] || Arms[1] || HeadTilt != 0.f || HeadTurn != 0.f || HeadLift != 0.f)
	{
		PlaceArms(Output);
	}
	if (Seat)
	{
		Sit(Output);
	}
	return true;
}

void FTTHumanAnimProxy::Sit(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto Find = [&Bones](const TCHAR* Name)
	{
		const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(Name);
		return PoseIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
	};
	const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis"));
	const FCompactPoseBoneIndex Limbs[4][3] = {{Find(TEXT("thigh_l")), Find(TEXT("calf_l")), Find(TEXT("foot_l"))}, {Find(TEXT("thigh_r")), Find(TEXT("calf_r")), Find(TEXT("foot_r"))},
		{Find(TEXT("upperarm_l")), Find(TEXT("lowerarm_l")), Find(TEXT("hand_l"))}, {Find(TEXT("upperarm_r")), Find(TEXT("lowerarm_r")), Find(TEXT("hand_r"))}};
	bool bAll = Pelvis.IsValid();
	for (int32 K = 0; K < 12; ++K)
	{
		bAll &= Limbs[K / 3][K % 3].IsValid();
	}
	if (!bAll)
	{
		return;
	}
	FCSPose<FCompactPose> Component;
	Component.InitPose(Output.Pose);
	const TTCar::Kind& K = *Seat;
	const FVector Side = FVector::ForwardVector;
	// The vehicle has x to the front and y to the right; the mannequin faces +Y, its left hand is at +X.
	const auto At = [&](double X, double Y, double Z) { return FVector(-Y, X, Z) / Size; };
	const auto Bend = [&](const FCompactPoseBoneIndex Bone, double Angle)
	{
		if (Bone.IsValid())
		{
			FTransform T = Component.GetComponentSpaceTransform(Bone);
			T.SetRotation(FQuat(Side, -Angle) * T.GetRotation());
			const FBoneTransform Change(Bone, T);
			Component.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}
	};
	const FQuat Soles[2] = {Component.GetComponentSpaceTransform(Limbs[0][2]).GetRotation(), Component.GetComponentSpaceTransform(Limbs[1][2]).GetRotation()};
	const double Hips = K.Back * 0.35 - 0.1, Bars = FMath::DegreesToRadians(Steer) * 0.5;
	FTransform Hip = Component.GetComponentSpaceTransform(Pelvis);
	Hip.SetLocation(At(K.HipX, K.HipY, K.HipZ));
	Hip.SetRotation(FQuat(Side, -Hips) * Hip.GetRotation());
	const FBoneTransform Down(Pelvis, Hip);
	Component.LocalBlendCSBoneTransforms(MakeArrayView(&Down, 1), 1.f);
	for (const TCHAR* Name : {TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05")})
	{
		Bend(Find(Name), (K.Back - Hips) / 5.0);
	}
	// The face looks ahead.
	Bend(Find(TEXT("neck_01")), -K.Back * 0.45);
	Bend(Find(TEXT("head")), -K.Back * 0.45);
	for (int32 I = 0; I < 4; ++I)
	{
		const bool bLeg = I < 2;
		const double Out = I % 2 == 0 ? -1.0 : 1.0; // -1: the left one
		FTransform Upper3 = Component.GetComponentSpaceTransform(Limbs[I][0]), Lower3 = Component.GetComponentSpaceTransform(Limbs[I][1]), End = Component.GetComponentSpaceTransform(Limbs[I][2]);
		const FQuat Held = Lower3.GetRotation().Inverse() * End.GetRotation();
		const FVector Root = Upper3.GetLocation();
		const FVector Goal = bLeg ? At(K.FootX, K.HipY + Out * K.FootY, K.FootZ + 10.0) : At(K.HandX - 7.0 - Out * K.HandY * FMath::Sin(Bars), K.HipY + Out * K.HandY, K.HandZ + 4.0);
		const FVector Pole = Root + (bLeg ? FVector(-Out * 26.0, 70.0, 45.0) : FVector(-Out * 70.0, -10.0, -45.0));
		AnimationCore::SolveTwoBoneIK(Upper3, Lower3, End, Pole, Goal, false, 1.0, 1.0);
		if (bLeg)
		{
			End.SetRotation(FQuat(FVector::UpVector, Out * 0.12) * FQuat(Side, -0.12) * Soles[I]);
		}
		else
		{
			// The back of the hand turns up, half of it in the lower arm.
			const FVector Along = (End.GetLocation() - Lower3.GetLocation()).GetSafeNormal();
			Lower3.SetRotation(FQuat(Along, Out * 0.55) * Lower3.GetRotation());
			End.SetRotation(FQuat(Along, Out * 0.55) * Lower3.GetRotation() * Held);
		}
		const FBoneTransform Changes[3] = {FBoneTransform(Limbs[I][0], Upper3), FBoneTransform(Limbs[I][1], Lower3), FBoneTransform(Limbs[I][2], End)};
		Component.LocalBlendCSBoneTransforms(MakeArrayView(Changes, 3), 1.f);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Component), Output.Pose);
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
	const FVector Side = FVector::ForwardVector, Ahead = FVector::RightVector, Up = FVector::UpVector; // the mannequin faces +Y, its left hand is at +X
	FVector Goals[2] = {Component.GetComponentSpaceTransform(Legs[0][2]).GetLocation(), Component.GetComponentSpaceTransform(Legs[1][2]).GetLocation()};
	FQuat Soles[2] = {Component.GetComponentSpaceTransform(Legs[0][2]).GetRotation(), Component.GetComponentSpaceTransform(Legs[1][2]).GetRotation()};
	const double Lies = Flat, Beat = FMath::Sin(Crawled) * Crawl;
	const FQuat Ground(Side, Slope);
	// How the hands hold the weapon, or hang down, before the body goes to the ground.
	const FCompactPoseBoneIndex Limbs[2][3] = {{Find(TEXT("upperarm_l")), Find(TEXT("lowerarm_l")), Find(TEXT("hand_l"))}, {Find(TEXT("upperarm_r")), Find(TEXT("lowerarm_r")), Find(TEXT("hand_r"))}};
	bool bArms = Lies > 0.01;
	for (int32 K = 0; K < 6; ++K)
	{
		bArms &= Limbs[K / 3][K % 3].IsValid();
	}
	FTransform Hands[2];
	FVector Reach = FVector::ZeroVector;
	const FCompactPoseBoneIndex HeadBone = Find(TEXT("head"));
	const FQuat Face = HeadBone.IsValid() ? Component.GetComponentSpaceTransform(HeadBone).GetRotation() : FQuat::Identity;
	if (bArms)
	{
		Hands[0] = Component.GetComponentSpaceTransform(Limbs[0][2]);
		Hands[1] = Component.GetComponentSpaceTransform(Limbs[1][2]);
		Reach = Hands[1].GetLocation() - Component.GetComponentSpaceTransform(Limbs[1][0]).GetLocation();
	}
	Goals[0].Z += FootLeft;
	Goals[1].Z += FootRight;
	// The hips go down to the lower foot, the other knee bends.
	FTransform Hip = Component.GetComponentSpaceTransform(Pelvis);
	Hip.AddToTranslation(FVector(0.0, -6.0 * Low, FMath::Min3(0.f, FootLeft, FootRight) - 44.0 * Low));
	if (Low > 0.01f)
	{
		// Crouched: one foot ahead of the other and the heel of the rear one up, the back leans forward and the head looks up again.
		const FQuat Upright = Hip.GetRotation();
		Hip.SetRotation(FQuat(Side, -0.30 * Low) * Upright);
		Goals[0].Y += 13.0 * Low * Still;
		Goals[1].Y -= 13.0 * Low * Still;
		Goals[1].Z += 7.0 * Low * Still;
		Soles[1] = FQuat(Side, -0.5 * Low * Still) * Soles[1];
		if (Lies > 0.01)
		{
			// Face down. A leg is pulled up beside the body while the other arm reaches out.
			const FVector At = Ground.RotateVector(FVector(3.0 * Beat, 10.0 + Slid, 16.5));
			Hip.SetLocation(FMath::Lerp(Hip.GetLocation(), At, Lies));
			Hip.SetRotation(FQuat::Slerp(Hip.GetRotation(), Ground * FQuat(Up, 0.12 * Beat) * FQuat(Side, -1.5) * Upright, Lies));
			for (int32 K = 0; K < 2; ++K)
			{
				const double Out = K == 0 ? 1.0 : -1.0, Draw = FMath::Max(0.0, -Out * FMath::Sin(Crawled)) * Crawl;
				Goals[K] = FMath::Lerp(Goals[K], Ground.RotateVector(FVector(Out * (15.0 + 13.0 * Draw), Slid - 71.0 + 36.0 * Draw, 8.0)), Lies);
				Soles[K] = FQuat::Slerp(Soles[K], Ground * FQuat(Up, -0.3 * Out) * FQuat(Side, -2.25) * Component.GetComponentSpaceTransform(Legs[K][2]).GetRotation(), Lies);
			}
		}
	}
	const FBoneTransform Down(Pelvis, Hip);
	Component.LocalBlendCSBoneTransforms(MakeArrayView(&Down, 1), 1.f);
	if (const FCompactPoseBoneIndex Neck = Find(TEXT("neck_01")); Neck.IsValid() && Low > 0.01f)
	{
		FTransform Raised = Component.GetComponentSpaceTransform(Neck);
		Raised.SetRotation(FQuat(Side, 0.28 * Low * (1.0 - Lies)) * Raised.GetRotation());
		const FBoneTransform Lift(Neck, Raised);
		Component.LocalBlendCSBoneTransforms(MakeArrayView(&Lift, 1), 1.f);
	}
	for (int32 K = 0; K < 2; ++K)
	{
		FTransform Thigh = Component.GetComponentSpaceTransform(Legs[K][0]);
		FTransform Calf = Component.GetComponentSpaceTransform(Legs[K][1]);
		FTransform Foot = Component.GetComponentSpaceTransform(Legs[K][2]);
		// The knee points ahead, and to the side when the body lies.
		const FVector Knee = FMath::Lerp(Calf.GetLocation() + Ahead * 40.0, Thigh.GetLocation() + Ground.RotateVector(FVector(K == 0 ? 90.0 : -90.0, -20.0, -4.0)), Lies);
		AnimationCore::SolveTwoBoneIK(Thigh, Calf, Foot, Knee, Goals[K], false, 1.0, 1.0);
		if (Low > 0.01f)
		{
			Foot.SetRotation(Soles[K]);
		}
		const FBoneTransform Changes[3] = {FBoneTransform(Legs[K][0], Thigh), FBoneTransform(Legs[K][1], Calf), FBoneTransform(Legs[K][2], Foot)};
		Component.LocalBlendCSBoneTransforms(MakeArrayView(Changes, 3), 1.f);
	}
	if (Lies > 0.01)
	{
		// Propped up: the chest comes off the ground and the face looks ahead.
		const double Look = FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(Pitch), -20.0, 35.0));
		const auto Raise = [&](const TCHAR* Name, double Angle, double Twist)
		{
			if (const FCompactPoseBoneIndex Bone = Find(Name); Bone.IsValid())
			{
				FTransform T = Component.GetComponentSpaceTransform(Bone);
				T.SetRotation(FQuat(Up, Twist * Lies) * FQuat(Side, Angle * Lies) * T.GetRotation());
				const FBoneTransform Change(Bone, T);
				Component.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
			}
		};
		Raise(TEXT("spine_02"), 0.14, 0.0);
		Raise(TEXT("spine_03"), 0.16, -0.24 * Beat);
		Raise(TEXT("spine_04"), 0.14, 0.0);
		Raise(TEXT("neck_01"), 0.42 + 0.3 * Look, 0.12 * Beat);
		Raise(TEXT("neck_02"), 0.3 + 0.2 * Look, 0.0);
		if (HeadBone.IsValid())
		{
			// The face looks where it would look on the feet.
			FTransform T = Component.GetComponentSpaceTransform(HeadBone);
			T.SetRotation(FQuat::Slerp(T.GetRotation(), FQuat(Side, 0.08 + 0.7 * Look) * Face, Lies));
			const FBoneTransform Change(HeadBone, T);
			Component.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
		}
		if (bArms)
		{
			// The right hand keeps its place before the shoulder and the left one its place at the weapon, as if somebody stood. Without a weapon they lie on the ground and pull.
			const FQuat Aims = Ground * FQuat(Side, FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(Pitch), -14.0, 45.0)));
			const FVector Shoulder = Component.GetComponentSpaceTransform(Limbs[1][0]).GetLocation();
			FTransform Right = Hands[1];
			// Lower than on the feet, and closer, so that the elbows rest on the ground.
			const FVector Held = Shoulder + Aims.RotateVector(FVector(Reach.X * 0.8, Reach.Y * 0.8, FMath::Min(Reach.Z, -7.0))) + Ahead * 5.0 * Beat;
			Right.SetLocation(FVector(Held.X, Held.Y, FMath::Max(Held.Z, 15.0 + Ground.RotateVector(FVector(0.0, Held.Y, 0.0)).Z)));
			Right.SetRotation(Aims * Hands[1].GetRotation());
			const FTransform Armed[2] = {Hands[0].GetRelativeTransform(Hands[1]) * Right, Right};
			for (int32 K = 0; K < 2; ++K)
			{
				const double Out = K == 0 ? 1.0 : -1.0;
				FTransform UpperArm = Component.GetComponentSpaceTransform(Limbs[K][0]);
				FTransform LowerArm = Component.GetComponentSpaceTransform(Limbs[K][1]);
				FTransform Hand = Component.GetComponentSpaceTransform(Limbs[K][2]);
				const FVector Top = UpperArm.GetLocation(), OnGround = Ground.RotateVector(FVector(0.0, 0.0, 6.0 + 5.0 * FMath::Max(0.0, Out * FMath::Cos(Crawled)) * Crawl));
				const FVector Free(Out * 15.0, Top.Y + 20.0 + Out * 13.0 * Beat, OnGround.Z + FMath::Tan(Slope) * (Top.Y + 20.0));
				const FQuat Palm = Ground * FQuat(Ahead, -Out * HALF_PI) * FQuat(Side, HALF_PI) * Hands[K].GetRotation();
				const FVector Goal = FMath::Lerp(Hand.GetLocation(), FMath::Lerp(Free, Armed[K].GetLocation(), static_cast<double>(AimAlpha)), Lies);
				const FQuat Turn = FQuat::Slerp(Hand.GetRotation(), FQuat::Slerp(Palm, Armed[K].GetRotation(), AimAlpha), Lies);
				AnimationCore::SolveTwoBoneIK(UpperArm, LowerArm, Hand, FMath::Lerp(LowerArm.GetLocation(), Top + FVector(Out * 40.0, 2.0, -28.0), Lies), Goal, false, 1.0, 1.0);
				Hand.SetRotation(Turn);
				const FBoneTransform Changes[3] = {FBoneTransform(Limbs[K][0], UpperArm), FBoneTransform(Limbs[K][1], LowerArm), FBoneTransform(Limbs[K][2], Hand)};
				Component.LocalBlendCSBoneTransforms(MakeArrayView(Changes, 3), 1.f);
			}
		}
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Component), Output.Pose);
}
