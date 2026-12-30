#include "TTHumanBase.h"

#include "Algo/AnyOf.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "TTArt.h"
#include "TTEffects.h"
#include "TTFolkLogic.h"
#include "TTHouses.h"
#include "TTPlayerCharacter.h"
#include "TTStepLogic.h"
#include "TTHumanAnim.h"
#include "TTPhotoLogic.h"
#include "TTShared.h"
#include "TTVehicle.h"

ATTHumanBase::ATTHumanBase()
{
	PrimaryActorTick.bCanEverTick = true;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(34.f, 90.f);
	// People behind the player must not push the camera into the player's head.
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	USkeletalMeshComponent* Skin = GetMesh();
	Skin->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Skin->SetGenerateOverlapEvents(false);
	Skin->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Skin->bEnableUpdateRateOptimizations = true;

	auto MakePart = [this, Skin](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Skin);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetVisibility(false);
		return Part;
	};
	Cap = MakePart(TEXT("Cap"));
	Head = MakePart(TEXT("Head"));
	Gun = MakePart(TEXT("Gun"));
	Rocket = MakePart(TEXT("Rocket"));
	Rocket->SetupAttachment(Gun);
	Rocket->SetRelativeLocationAndRotation(FVector(0.f, 34.f, 11.f), FRotator(0.f, 90.f, 0.f));

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = 160.f;
	Move->MaxStepHeight = 45.f;
	Move->JumpZVelocity = 520.f;
	Move->AirControl = 0.3f;
}

void ATTHumanBase::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	DressBody();
}

void ATTHumanBase::DressBody()
{
	const int32 Type = BodyType >= 0 ? BodyType : FMath::RandRange(0, 1);
	BodyType = Type; // who asks later gets an answer
	const TCHAR* Path = Type == 1 ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple") : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple");
	USkeletalMesh* Body = UTTHumanAnim::LoadAnimations() ? LoadObject<USkeletalMesh>(nullptr, Path) : nullptr;
	if (!Body)
	{
		// The template characters were not copied into the project: a plain figure keeps the game playable.
		UStaticMeshComponent* Figure = NewObject<UStaticMeshComponent>(this);
		Figure->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TT::CylinderPath()));
		Figure->SetRelativeScale3D(FVector(0.4f, 0.4f, 1.7f));
		Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Figure->SetupAttachment(GetCapsuleComponent());
		Figure->RegisterComponent();
		return;
	}
	USkeletalMeshComponent* Skin = GetMesh();
	Skin->SetSkeletalMeshAsset(Body);
	Skin->SetAnimInstanceClass(UTTHumanAnim::StaticClass());

	if (HairColor.A < 0.f)
	{
		static const FLinearColor Hairs[] = {FLinearColor(0.012f, 0.009f, 0.008f), FLinearColor(0.035f, 0.018f, 0.01f), FLinearColor(0.11f, 0.055f, 0.025f),
			FLinearColor(0.33f, 0.21f, 0.09f), FLinearColor(0.22f, 0.21f, 0.2f), FLinearColor(0.16f, 0.045f, 0.015f)};
		HairColor = Hairs[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Hairs)) - 1)];
	}
	if (ShortSleeves < 0.f)
	{
		ShortSleeves = FMath::RandBool() ? 1.f : 0.f;
	}
	const TCHAR* Textures[2][2][2] = {
		{{TEXT("Manny/T_Manny_01_BN"), TEXT("Manny/T_Manny_01_MRA")}, {TEXT("Manny/T_Manny_02_BN"), TEXT("Manny/T_Manny_02_MRA")}},
		{{TEXT("Quinn/T_Quinn_01_N"), TEXT("Quinn/T_Quinn_01_MRA")}, {TEXT("Quinn/T_Quinn_02_N"), TEXT("Quinn/T_Quinn_02_MRA")}}};
	BodyMIDs.Reset();
	for (int32 Slot = 0; Slot < FMath::Min(2, Skin->GetNumMaterials()); ++Slot)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(TTArt::Material(bAndroid ? TEXT("M_Android") : TEXT("M_Person")), this);
		for (int32 K = 0; K < 2; ++K)
		{
			const FString Name = Textures[Type][Slot][K];
			const FString Full = FString::Printf(TEXT("/Game/Characters/Mannequins/Textures/%s.%s"), *Name, *FPaths::GetCleanFilename(Name));
			if (UTexture* Texture = LoadObject<UTexture>(nullptr, *Full))
			{
				MID->SetTextureParameterValue(K == 0 ? TEXT("Normal") : TEXT("MRA"), Texture);
			}
		}
		Skin->SetMaterial(Slot, MID);
		BodyMIDs.Add(MID);
	}
	ApplyColors();

	if (bAndroid)
	{
		DressAsMachine();
	}

	// The cap sits on the crown of the head in the reference pose and then follows the head bone.
	const FReferenceSkeleton& Skeleton = Body->GetRefSkeleton();
	const int32 HeadIndex = Skeleton.FindBoneIndex(TEXT("head"));
	if (HeadIndex != INDEX_NONE)
	{
		const FTransform HeadAt = FAnimationRuntime::GetComponentSpaceTransform(Skeleton, Skeleton.GetRefBonePose(), HeadIndex);
		const FTransform Wanted(FRotator(0.f, 90.f, 0.f), FVector(0.f, 1.2f, 176.5f));
		Cap->SetStaticMesh(TTArt::Mesh(TEXT("SM_Cap")));
		Cap->AttachToComponent(Skin, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
		Cap->SetRelativeTransform(Wanted.GetRelativeTransform(HeadAt));

		// The head meshes are modelled in the space of the reference pose, with the pivot 165 cm up.
		static const TCHAR* Names[2][3] = {{TEXT("M0"), TEXT("M1"), TEXT("M2")}, {TEXT("F0"), TEXT("F1"), TEXT("F2")}};
		const FString Name = TEXT("SM_Head_") + (HeadName.IsEmpty() ? FString(Names[Type][FMath::RandRange(0, 2)]) : HeadName);
		if (UStaticMesh* HeadMesh = TTArt::IsAvailable() && !bAndroid ? TTArt::Mesh(*Name) : nullptr)
		{
			Head->SetStaticMesh(HeadMesh);
			Head->AttachToComponent(Skin, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
			Head->SetRelativeTransform(FTransform(FVector(0.f, 0.f, 165.f)).GetRelativeTransform(HeadAt));
			Head->SetVisibility(true);
			FaceMID = UMaterialInstanceDynamic::Create(TTArt::Material(TEXT("M_Face")), this);
			static const FLinearColor Irises[] = {FLinearColor(0.13f, 0.07f, 0.035f), FLinearColor(0.07f, 0.04f, 0.02f), FLinearColor(0.16f, 0.22f, 0.28f), FLinearColor(0.14f, 0.17f, 0.08f)};
			FaceMID->SetVectorParameterValue(TEXT("Iris"), Irises[FMath::RandRange(0, 3)]);
			FaceMID->SetScalarParameterValue(TEXT("Stubble"), Type == 0 ? FMath::FRandRange(0.f, 0.8f) : 0.f);
			FaceMID->SetScalarParameterValue(TEXT("Phase"), FMath::FRand());
			FaceMID->SetScalarParameterValue(TEXT("Talk"), Talking);
			Head->SetMaterial(0, FaceMID);
		}
		ApplyColors();
	}
	Gun->AttachToComponent(Skin, FAttachmentTransformRules::KeepRelativeTransform, TEXT("HandGrip_R"));
	SetGun(GunLook);
	SetCap(CapColor);
}

UStaticMeshComponent* ATTHumanBase::AddBodyPart(const TCHAR* MeshName, FName Bone, const FVector* Origin, bool bMirror)
{
	USkeletalMeshComponent* Skin = GetMesh();
	const FReferenceSkeleton& Skeleton = Skin->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Index = Skeleton.FindBoneIndex(Bone);
	if (Index == INDEX_NONE || !TTArt::IsAvailable())
	{
		return nullptr;
	}
	const FTransform BoneAt = FAnimationRuntime::GetComponentSpaceTransform(Skeleton, Skeleton.GetRefBonePose(), Index);
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(TTArt::Mesh(MeshName));
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Skin, Bone);
	Part->SetRelativeTransform(FTransform(FQuat::Identity, Origin ? *Origin : BoneAt.GetLocation(), FVector(bMirror ? -1.f : 1.f, 1.f, 1.f)).GetRelativeTransform(BoneAt));
	Part->RegisterComponent();
	AddInstanceComponent(Part);
	return Part;
}

void ATTHumanBase::DressAsMachine()
{
	for (UStaticMeshComponent* Old : MachineParts)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	MachineParts.Reset();
	LightMIDs.Reset();
	auto Lit = [this](UStaticMeshComponent* Part) -> UMaterialInstanceDynamic*
	{
		if (!Part || Part->GetNumMaterials() < 2)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* MID = TTArt::Make(this, TEXT("M_Solid"), FLinearColor::White, {0.3f, 0.f, 6.f});
		Part->SetMaterial(1, MID);
		MachineParts.Add(Part);
		return MID;
	};
	const FString Tail = bBossBody ? TEXT("_Boss") : TEXT("");
	const FVector Neck(0.f, 0.f, 165.f), Chest(0.f, 0.f, 130.f);
	VisorMID = Lit(AddBodyPart(bBossBody ? TEXT("SM_Android_Boss") : TEXT("SM_Android_Head"), TEXT("head"), &Neck, false));
	for (UStaticMeshComponent* Part : {AddBodyPart(*(TEXT("SM_Android_Chest") + Tail), TEXT("spine_05"), &Chest, false),
		AddBodyPart(*(TEXT("SM_Android_Shoulder") + Tail), TEXT("upperarm_l"), nullptr, false), AddBodyPart(*(TEXT("SM_Android_Shoulder") + Tail), TEXT("upperarm_r"), nullptr, true)})
	{
		if (UMaterialInstanceDynamic* MID = Lit(Part))
		{
			LightMIDs.Add(MID);
		}
	}
}

void ATTHumanBase::SetMachineLights(const FLinearColor& BodyGlow, const FLinearColor& Visor, float VisorPower)
{
	for (UMaterialInstanceDynamic* MID : BodyMIDs)
	{
		MID->SetVectorParameterValue(TEXT("Glow"), BodyGlow);
		MID->SetVectorParameterValue(TEXT("Plate"), PlateColor);
	}
	for (UMaterialInstanceDynamic* MID : LightMIDs)
	{
		MID->SetVectorParameterValue(TT::ColorParam(), BodyGlow);
		MID->SetScalarParameterValue(TEXT("Emissive"), VisorPower * 0.8f);
	}
	if (VisorMID)
	{
		VisorMID->SetVectorParameterValue(TT::ColorParam(), Visor);
		VisorMID->SetScalarParameterValue(TEXT("Emissive"), VisorPower);
	}
}

void ATTHumanBase::SetTalking(float Amount)
{
	if (Amount != Talking)
	{
		Talking = Amount;
		if (FaceMID)
		{
			FaceMID->SetScalarParameterValue(TEXT("Talk"), Talking);
		}
	}
}

void ATTHumanBase::SetCap(const FLinearColor& Color)
{
	CapColor = Color;
	Cap->SetVisibility(Color.A >= 0.f && Cap->GetStaticMesh());
	TTArt::Tint(Cap, 0, Color);
}

void ATTHumanBase::SetGun(ETTGunLook Look)
{
	GunLook = Look;
	const TCHAR* Path = nullptr;
	FVector Scale(1.f);
	switch (Look)
	{
	case ETTGunLook::Pistol: Path = TEXT("/Game/Weapons/Pistol/Meshes/SM_Pistol.SM_Pistol"); break;
	case ETTGunLook::SMG: Path = TEXT("/Game/TT/Meshes/SM_SMG.SM_SMG"); break;
	case ETTGunLook::Shotgun: Path = TEXT("/Game/Weapons/GrenadeLauncher/Meshes/SM_GrenadeLauncher.SM_GrenadeLauncher"); break;
	case ETTGunLook::Rifle: Path = TEXT("/Game/Weapons/Rifle/Meshes/SM_Rifle.SM_Rifle"); break;
	case ETTGunLook::Grenade: Path = TEXT("/Game/TT/Meshes/SM_Grenade.SM_Grenade"); break;
	case ETTGunLook::Bazooka: Path = TEXT("/Game/TT/Meshes/SM_Bazooka.SM_Bazooka"); break;
	case ETTGunLook::Sniper: Path = TEXT("/Game/TT/Meshes/SM_Sniper.SM_Sniper"); break;
	case ETTGunLook::Knife: Path = TEXT("/Engine/BasicShapes/Cone.Cone"); Scale = FVector(0.025f, 0.05f, 0.26f); break;
	default: break;
	}
	if (static const FName Hand(TEXT("HandGrip_R")); Gun->GetAttachSocketName() != Hand)
	{
		Gun->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, Hand); // it was a bazooka on the shoulder
	}
	UStaticMesh* GunMesh = Path ? LoadObject<UStaticMesh>(nullptr, Path) : nullptr;
	Gun->SetStaticMesh(GunMesh);
	Gun->SetVisibility(GunMesh != nullptr);
	Gun->SetRelativeScale3D(Scale);
	const bool bKnife = Look == ETTGunLook::Knife;
	Gun->SetRelativeLocationAndRotation(bKnife ? FVector(0.f, 8.f, 2.f) : FVector::ZeroVector, bKnife ? FRotator(0.f, 0.f, 90.f) : FRotator::ZeroRotator);
	if (bKnife && GunMesh)
	{
		Gun->SetMaterial(0, TTArt::Make(this, TEXT("M_Solid"), FLinearColor(0.5f, 0.5f, 0.52f), {0.25f, 0.9f}));
	}
	else
	{
		Gun->EmptyOverrideMaterials();
		PaintGun();
	}
	if (Look == ETTGunLook::Bazooka)
	{
		Rocket->SetStaticMesh(TTArt::Mesh(TEXT("SM_Rocket")));
	}
	ShowLoaded(bLoaded);
}

void ATTHumanBase::ShowLoaded(bool bNow)
{
	bLoaded = bNow;
	Rocket->SetVisibility(GunLook == ETTGunLook::Bazooka && bLoaded && Gun->IsVisible());
	if (GunLook == ETTGunLook::Grenade)
	{
		Gun->SetVisibility(bLoaded && Gun->GetStaticMesh());
	}
}

void ATTHumanBase::MoveArms(float DeltaSeconds)
{
	const UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance());
	const bool bStands = !bDead && !IsDown(), bThrow = bStands && GunLook == ETTGunLook::Grenade && bWantsAimPose, bCarry = bStands && GunLook == ETTGunLook::Bazooka;
	ThrowTime += DeltaSeconds;
	HoldBlend[1] = FMath::FInterpConstantTo(HoldBlend[1], bThrow || bCarry ? 1.f : 0.f, DeltaSeconds, 6.f);
	HoldBlend[0] = FMath::FInterpConstantTo(HoldBlend[0], bCarry && bWantsAimPose && !(Anim && Anim->GetUpperWeight() > 0.2f) ? 1.f : 0.f, DeltaSeconds, 5.f);
	if (GunLook == ETTGunLook::Grenade)
	{
		// From the shoulder: ahead, outwards, up; the elbow points outwards.
		static const FVector Up(-0.06, 0.16, 0.19), Out(0.50, -0.06, 0.21), Low(0.38, -0.18, -0.25);
		const float Swing = 0.09f, Fall = 0.16f, Back = 0.35f;
		const FVector Hand = ThrowTime < Swing ? FMath::Lerp(Up, Out, ThrowTime / Swing) : ThrowTime < Swing + Fall ? FMath::Lerp(Out, Low, (ThrowTime - Swing) / Fall)
			: FMath::Lerp(Low, Up, FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, (ThrowTime - Swing - Fall) / Back)));
		HoldArms[1] = {Hand.X, Hand.Y, Hand.Z, -0.2, 0.9, -0.3, 0.0};
	}
	const FName Socket = bCarry ? NAME_None : FName(TEXT("HandGrip_R"));
	if (GunLook == ETTGunLook::Bazooka && Gun->GetAttachSocketName() != Socket)
	{
		Gun->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, Socket);
		Gun->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (bCarry)
	{
		CarryPitch = FMath::FInterpTo(CarryPitch, bWantsAimPose ? GetAimPitch() : 13.f, DeltaSeconds, 14.f);
		PlaceTube();
	}
}

void ATTHumanBase::PlaceTube()
{
	// In the space of the body, which looks along +Y; its left side is +X.
	const auto Shoulder = [this](const TCHAR* Bone) { return GetMesh()->GetSocketTransform(Bone, RTS_Component).GetLocation(); };
	const FVector Left = Shoulder(TEXT("upperarm_l")), Right = Shoulder(TEXT("upperarm_r"));
	const double Tilt = FMath::DegreesToRadians(CarryPitch);
	const FVector Along(0.0, FMath::Cos(Tilt), FMath::Sin(Tilt)), Up(0.0, -FMath::Sin(Tilt), FMath::Cos(Tilt));
	// The middle of the tube is 11 cm above the grip (SM_Bazooka).
	const FVector Grip = Right + FVector(1.0, 0.0, 12.0) + Along * (18.0 - 5.0 * Recoil) - Up * 11.0;
	Gun->SetRelativeLocationAndRotation(Grip, FRotator(0.f, 0.f, -CarryPitch));
	const FVector Hands[2] = {Grip + Along * 17.0 - Up * 1.0 - Left, Grip - Along * 6.0 - Up * 2.0 - Right};
	HoldArms[0] = {Hands[0].Y * 0.01, Hands[0].X * 0.01, Hands[0].Z * 0.01, 0.1, 0.5, -0.9, 0.0};
	HoldArms[1] = {Hands[1].Y * 0.01, Hands[1].X * -0.01, Hands[1].Z * 0.01, -0.2, 0.6, -0.9, 0.0};
}

void ATTHumanBase::PoseArms(FTTHumanPose& Pose) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Pose.Arms[Side] = HoldBlend[Side] > 0.f ? &HoldArms[Side] : nullptr;
		Pose.ArmBlend[Side] = HoldBlend[Side] > 0.f ? FMath::SmoothStep(0.f, 1.f, HoldBlend[Side]) : 1.f;
	}
}

void ATTHumanBase::Dress(const TTFolk::Dress& Look)
{
	const auto Paint = [](const TTFolk::Paint& P) { return FLinearColor(P.R, P.G, P.B); };
	if (Look.Hair.IsSet())
	{
		HairColor = Paint(Look.Hair);
	}
	if (Look.Top.IsSet())
	{
		bOpenJacket = Look.Cut == 1;
		ShortSleeves = Look.Cut == 2 ? 1.f : 0.f;
		bSuit = Look.Cut == 3;
	}
	SetBodyColors(Look.Top.IsSet() ? Paint(Look.Top) : ShirtColor, Look.Legs.IsSet() ? Paint(Look.Legs) : PantsColor, SkinColor);
	if (Look.Cap.IsSet())
	{
		SetCap(Paint(Look.Cap));
	}
	static const TCHAR* OnHead[] = {TEXT("Beanie"), TEXT("HardHat"), TEXT("TopHat"), TEXT("Headphones"), TEXT("Shades"), TEXT("RoundGlasses"), TEXT("Goggles")};
	for (int32 K = 0; K < 2; ++K)
	{
		const FString Shape = UTF8_TO_TCHAR(Look.Things[K].Shape);
		if (!Shape.IsEmpty())
		{
			const bool bHead = Algo::AnyOf(OnHead, [&Shape](const TCHAR* Name) { return Shape == Name; });
			SetWorn(K, Shape, bHead, Paint(Look.Things[K].Color));
		}
	}
}

void ATTHumanBase::SetWorn(int32 Slot, const FString& Shape, bool bOnHead, const FLinearColor& Color)
{
	if (const TObjectPtr<UStaticMeshComponent>* Old = Worn.Find(Slot))
	{
		if (*Old)
		{
			RemoveInstanceComponent(*Old);
			(*Old)->DestroyComponent();
		}
		Worn.Remove(Slot);
	}
	const FVector Zero = FVector::ZeroVector;
	UStaticMeshComponent* Part = Shape.IsEmpty() || !GetMesh()->GetSkeletalMeshAsset() ? nullptr : AddBodyPart(*(TEXT("SM_Wear_") + Shape), bOnHead ? TEXT("head") : TEXT("spine_05"), &Zero, false);
	if (Part)
	{
		TTArt::Tint(Part, 0, Color);
		Worn.Add(Slot, Part);
	}
}

void ATTHumanBase::PaintGun()
{
	if (GunColor.A < 0.f || !Gun->GetStaticMesh() || !TTArt::IsAvailable())
	{
		return;
	}
	if (GunLook == ETTGunLook::Shotgun) // its own material has a colour
	{
		if (UMaterialInstanceDynamic* MID = Gun->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("BodyColor"), GunGlow > 0.f ? GunColor * 0.35f : GunColor);
		}
		return;
	}
	const bool bOwn = GunLook == ETTGunLook::SMG || GunLook == ETTGunLook::Grenade || GunLook == ETTGunLook::Bazooka || GunLook == ETTGunLook::Sniper;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(TTArt::Material(bOwn ? TEXT("M_GunPlain") : TEXT("M_Gun")), this);
	if (GunLook == ETTGunLook::Pistol)
	{
		MID->SetTextureParameterValue(TEXT("Base"), LoadObject<UTexture>(nullptr, TEXT("/Game/Weapons/Pistol/Textures/T_Pistol_D.T_Pistol_D")));
		MID->SetTextureParameterValue(TEXT("Normal"), LoadObject<UTexture>(nullptr, TEXT("/Game/Weapons/Pistol/Textures/T_Pistol_N.T_Pistol_N")));
	}
	MID->SetVectorParameterValue(TEXT("Tint"), GunColor);
	MID->SetScalarParameterValue(TEXT("Amount"), 1.f);
	MID->SetScalarParameterValue(TEXT("Emissive"), GunGlow);
	Gun->SetMaterial(0, MID);
}

FVector ATTHumanBase::GetMuzzleLocation() const
{
	if (!Gun->GetStaticMesh() || !Gun->IsVisible())
	{
		return GetActorLocation() + GetActorForwardVector() * 45.f + FVector(0.f, 0.f, 45.f);
	}
	const FBox Box = Gun->GetStaticMesh()->GetBoundingBox();
	return Gun->GetComponentTransform().TransformPosition(FVector(0.f, Box.Max.Y, GunLook == ETTGunLook::Bazooka ? 11.f : GunLook == ETTGunLook::Sniper ? 7.f : Box.Max.Z - (GunLook == ETTGunLook::SMG ? 8.3f : 3.5f)));
}

void ATTHumanBase::ShowShot()
{
	Recoil = 1.f;
	if (GunLook == ETTGunLook::Grenade)
	{
		ThrowTime = 0.f; // no kick and no flash
		return;
	}
	PlayAction(ETTAction::Fire);
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->MuzzleFlash(GetMuzzleLocation(), GetActorForwardVector());
	}
}

void ATTHumanBase::PlayAction(ETTAction Action, float Seconds)
{
	if (UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance()))
	{
		Anim->Pose.bLongGun = IsLongGun();
		Anim->Play(Action, Seconds);
	}
}

void ATTHumanBase::Flinch(const FVector& From)
{
	const float Time = GetWorld()->GetTimeSeconds();
	if (Time < NextFlinch || bDead || IsDown())
	{
		return;
	}
	NextFlinch = Time + 0.3f;
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(From - GetActorLocation());
	PlayAction(Local.X >= 0.f ? ETTAction::HitFront : ETTAction::HitBack);
}

void ATTHumanBase::FeelGround(float DeltaSeconds)
{
	FVector2f Wanted = FVector2f::ZeroVector;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	if (!bDead && !IsDown() && !IsHidden() && GetCharacterMovement()->IsMovingOnGround() && GetVelocity().SizeSquared2D() < FMath::Square(15.f)
		&& FVector::DistSquared(Eye, GetActorLocation()) < FMath::Square(1500.f) && GetMesh()->GetSkeletalMeshAsset())
	{
		const float Bottom = static_cast<float>(GetActorLocation().Z) - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTFeet), false, this);
		static const FName Names[2] = {TEXT("foot_l"), TEXT("foot_r")};
		for (int32 K = 0; K < 2; ++K)
		{
			const FVector Foot = GetMesh()->GetSocketLocation(Names[K]);
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Foot.X, Foot.Y, Bottom + 45.f), FVector(Foot.X, Foot.Y, Bottom - 30.f), TT::StaticObjects(), Params) && !Hit.bStartPenetrating)
			{
				Wanted[K] = FMath::Clamp(static_cast<float>(Hit.ImpactPoint.Z) - Bottom, -22.f, 25.f) / GetActorScale3D().Z;
			}
		}
	}
	Feet = FVector2f(FMath::FInterpTo(Feet.X, Wanted.X, DeltaSeconds, 12.f), FMath::FInterpTo(Feet.Y, Wanted.Y, DeltaSeconds, 12.f));
}

void ATTHumanBase::Tread(float DeltaSeconds)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Ear = PC ? PC->GetPawn() : nullptr;
	if (!Ear || Ear == this || !Ear->IsA<ATTPlayerCharacter>() || bDead || IsDown() || IsHidden() || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}
	const FVector Off = GetActorLocation() - Ear->GetActorLocation();
	const TTSteps::Tread T = TTSteps::TreadOf(IsMachine(), Drags());
	if (Off.SizeSquared2D() > FMath::Square(TTSteps::Ears) || FMath::Abs(Off.Z) > TTSteps::EarsUp)
	{
		Trod = 0.f;
		return;
	}
	Trod += static_cast<float>(GetVelocity().Size2D()) * DeltaSeconds;
	ATTEffects* FX = Trod > T.Stride ? ATTEffects::Get(this) : nullptr;
	if (FX)
	{
		Trod = 0.f;
		const FVector Foot = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		FX->Tread(UTF8_TO_TCHAR(T.Step ? T.Step : FX->GroundAt(GetActorLocation(), Foot)), Foot, static_cast<float>(T.Loud * (FMath::Abs(Off.Z) > TTHouse::Storey * 0.5 ? TTSteps::ThroughFloor : 1.0)));
	}
}

void ATTHumanBase::SetBodyColors(const FLinearColor& Shirt, const FLinearColor& Pants, const FLinearColor& Skin)
{
	ShirtColor = Shirt;
	PantsColor = Pants;
	SkinColor = Skin;
	ApplyColors();
}

void ATTHumanBase::ApplyColors()
{
	for (UMaterialInstanceDynamic* MID : BodyMIDs)
	{
		MID->SetVectorParameterValue(TEXT("Shirt"), ShirtColor);
		MID->SetVectorParameterValue(TEXT("Pants"), PantsColor);
		MID->SetVectorParameterValue(TEXT("Skin"), SkinColor);
		MID->SetScalarParameterValue(TEXT("Suit"), bSuit ? 1.f : 0.f);
		MID->SetVectorParameterValue(TEXT("Tie"), TieColor);
		MID->SetScalarParameterValue(TEXT("OpenJacket"), bOpenJacket ? 1.f : 0.f);
		MID->SetScalarParameterValue(TEXT("ShortSleeves"), ShortSleeves);
		MID->SetScalarParameterValue(TEXT("Gloved"), GloveColor.A >= 0.f ? 1.f : 0.f);
		MID->SetVectorParameterValue(TEXT("Gloves"), GloveColor);
		MID->SetScalarParameterValue(TEXT("OwnShoes"), ShoeColor.A >= 0.f ? 1.f : 0.f);
		if (ShoeColor.A >= 0.f)
		{
			MID->SetVectorParameterValue(TEXT("Shoes"), ShoeColor);
		}
		MID->SetScalarParameterValue(TEXT("Piping"), static_cast<float>(Piping));
		MID->SetVectorParameterValue(TEXT("Trim"), TrimColor);
		MID->SetScalarParameterValue(TEXT("TrimGlow"), TrimGlow);
	}
	if (FaceMID)
	{
		FaceMID->SetVectorParameterValue(TEXT("Skin"), SkinColor);
		FaceMID->SetVectorParameterValue(TEXT("Hair"), HairColor);
	}
}

void ATTHumanBase::BeginLeap(const TTHouse::Leap& Through, int32 House)
{
	LeapWay = MakeShared<TTHouse::Leap>(Through);
	LeapHouse = House;
	LeapTime = 0.f;
	bLeapBroke = false;
	LeapBase = GetActorLocation().Z - Through.Z0;
	AirTop = static_cast<float>(GetActorLocation().Z);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
}

void ATTHumanBase::MoveLeap(float DeltaSeconds)
{
	if (!LeapWay || bDead)
	{
		LeapWay.Reset();
		return;
	}
	const TTHouse::Leap Way = *LeapWay;
	LeapTime = FMath::Min(1.f, LeapTime + DeltaSeconds / static_cast<float>(TTHouse::Leap::Seconds));
	const FVector Out = TT::ToVector(Way.Out()), At = TT::ToVector(Way.At(LeapTime), LeapBase + Way.Up(LeapTime));
	SetActorLocationAndRotation(At, FMath::RInterpTo(GetActorRotation(), Out.Rotation(), DeltaSeconds, 14.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (!bLeapBroke && LeapTime >= TTHouse::Leap::Break)
	{
		bLeapBroke = true;
		if (ATTHouses* Houses = ATTHouses::Get(this))
		{
			Houses->Shatter({{LeapHouse, Way.Level, Way.Side, Way.Sign, Way.Pane, At}});
		}
	}
	if (LeapTime >= 1.f)
	{
		LeapWay.Reset();
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		GetCharacterMovement()->Velocity = Out * TTHouse::LeapSpeed;
	}
}

bool ATTHumanBase::IsInAir() const { return IsLeaping() || GetCharacterMovement()->IsFalling(); }

void ATTHumanBase::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const double Z = GetActorLocation().Z, Drop = AirTop - Z;
	if (Drop > 100.0 && Cast<APawn>(Hit.GetActor()))
	{
		return; // on somebody's head or on a car: the fall is not over yet
	}
	AirTop = static_cast<float>(Z);
	if (!bDead && Drop > TTHouse::SafeFall)
	{
		OnFell(static_cast<float>(Drop));
	}
}

int32 ATTHumanBase::GetMarks(FVector (&Out)[3]) const
{
	const double Size = GetActorScale3D().Z;
	Out[0] = GetActorLocation() + FVector(0.0, 0.0, 25.0 * Size);
	Out[1] = GetActorLocation() + FVector(0.0, 0.0, 70.0 * Size);
	return 2;
}

void ATTHumanBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	MoveLeap(DeltaSeconds);
	const bool bOnSomebody = GetMovementBase() && Cast<APawn>(GetMovementBase()->GetOwner());
	AirTop = IsInAir() || bOnSomebody ? FMath::Max(AirTop, static_cast<float>(GetActorLocation().Z)) : static_cast<float>(GetActorLocation().Z);
	if (DropSpeed >= 0.f)
	{
		DropSpeed += 980.f * DeltaSeconds;
		FVector At = GetActorLocation();
		At.Z = FMath::Max(static_cast<double>(GroundZ), At.Z - DropSpeed * DeltaSeconds);
		DropSpeed = At.Z <= GroundZ ? -1.f : DropSpeed;
		SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (DownTimer > 0.f && !bDead)
	{
		DownTimer -= DeltaSeconds;
		if (DownTimer <= 0.f)
		{
			DownTimer = 0.f;
			Health = MaxHealth;
			RiseTimer = 2.5f;
		}
	}
	else if (RiseTimer > 0.f && !bDead)
	{
		// Nobody slides through the street while still getting up.
		RiseTimer -= DeltaSeconds;
		const UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance());
		if (RiseTimer <= 0.f || !Anim || Anim->IsUpright())
		{
			RiseTimer = 0.f;
			GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			OnGotUp();
		}
	}
	Recoil = FMath::Max(0.f, Recoil - DeltaSeconds * 7.f);
	const bool bHeld = HoldBlend[0] + HoldBlend[1] > 0.f;
	MoveArms(DeltaSeconds);

	if (UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance()))
	{
		const FVector Velocity = GetVelocity();
		FTTHumanPose& Pose = Anim->Pose;
		// Longer legs take longer steps.
		Pose.Speed = static_cast<float>(Velocity.Size2D() / GetActorScale3D().Z);
		Pose.Direction = Pose.Speed > 10.f ? static_cast<float>(FRotator::NormalizeAxis(Velocity.Rotation().Yaw - GetActorRotation().Yaw)) : 0.f;
		Pose.bAiming = bWantsAimPose && (bReaches || GunLook != ETTGunLook::None);
		Pose.bLongGun = IsLongGun();
		Pose.AimPitch = GetAimPitch();
		Pose.Recoil = Recoil;
		if (bHeld || HoldBlend[0] + HoldBlend[1] > 0.f)
		{
			PoseArms(Pose);
		}
		Pose.bInAir = IsInAir();
		Pose.bRising = Velocity.Z > 50.0;
		FeelGround(DeltaSeconds);
		Tread(DeltaSeconds);
		Pose.FootLeft = Feet.X;
		Pose.FootRight = Feet.Y;
		Pose.bDown = bDead || DownTimer > 0.f;
		Pose.DownVariant = DownVariant;
	}
}

void ATTHumanBase::SetPosing(bool bOn)
{
	GetMesh()->SetTickableWhenPaused(bOn);
	if (UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance()); Anim && bOn)
	{
		// The next frame of the game fills it again.
		Anim->Pose = FTTHumanPose();
		Anim->Pose.bLongGun = IsLongGun();
		if (GunLook == ETTGunLook::Bazooka)
		{
			PoseArms(Anim->Pose);
		}
	}
}

void ATTHumanBase::SetPhotoPose(int32 Pose, int32 View)
{
	const TTPhoto::Pose* P = Pose >= 0 ? &TTPhoto::Poses[Pose] : nullptr;
	Gun->SetVisibility(Gun->GetStaticMesh() && (!P || P->bWeapon));
	ShowLoaded(bLoaded);
	if (UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance()))
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const TTPhoto::Arm* Arm = P ? &TTPhoto::ArmFor(Pose, View, Side == 0) : nullptr;
			Anim->Pose.Arms[Side] = Arm && TTPhoto::IsUsed(*Arm) ? Arm : nullptr;
		}
		Anim->Pose.ArmBlend[0] = Anim->Pose.ArmBlend[1] = 1.f;
		if (P && P->bWeapon && GunLook == ETTGunLook::Bazooka)
		{
			HoldBlend[0] = HoldBlend[1] = 1.f;
			PlaceTube();
			PoseArms(Anim->Pose);
		}
		Anim->Pose.HeadTilt = P ? static_cast<float>(P->Tilt) : 0.f;
		Anim->Pose.HeadTurn = P ? static_cast<float>(-P->Turn) : 0.f;
		Anim->Pose.HeadLift = P && View == TTPhoto::Selfie ? 13.f : 0.f; // the camera is held a little higher
		Anim->Pose.bAiming = P && P->bWeapon;
	}
}

void ATTHumanBase::DropToGround()
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const FVector At = GetActorLocation();
	// Whoever has lost the ground only in this frame counts as walking still.
	FFindFloorResult Floor;
	if (Move->IsMovingOnGround())
	{
		Move->FindFloor(At, Floor, false);
	}
	if (DropSpeed >= 0.f || !(Move->IsFalling() || (Move->IsMovingOnGround() && !Floor.IsWalkableFloor())))
	{
		return;
	}
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTDrop), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Ground, At, At - FVector(0.f, 0.f, 3000.f), TT::StaticObjects(), Params))
	{
		GroundZ = static_cast<float>(Ground.ImpactPoint.Z + GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		DropSpeed = 0.f;
	}
}

void ATTHumanBase::ChooseDownVariant(const FVector& From)
{
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale((From - GetActorLocation()).GetSafeNormal2D());
	if (FMath::Abs(Local.X) >= FMath::Abs(Local.Y))
	{
		static const int32 Fronts[3] = {0, 4, 5};
		DownVariant = Local.X >= 0.f ? Fronts[FMath::RandRange(0, 2)] : 1;
	}
	else
	{
		DownVariant = Local.Y < 0.f ? 2 : 3;
	}
}

void ATTHumanBase::KnockDown(const FVector& From, float Seconds)
{
	if (bDead)
	{
		return;
	}
	if (!IsDown())
	{
		ChooseDownVariant(From);
	}
	DownTimer = FMath::Max(DownTimer, Seconds);
	bWantsAimPose = false;
	DropToGround();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

FVector ATTHumanBase::GetAimPoint() const
{
	return GetActorLocation() + FVector(0.f, 0.f, (bDead || IsDown() ? -60.f : 35.f) * GetActorScale3D().Z);
}

float ATTHumanBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead || IsDown() || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Health = FMath::Max(0.f, Health - Applied);
	const bool bKilled = Health <= 0.f;
	OnDamaged(Applied, EventInstigator, DamageCauser, bKilled);
	if (bKilled && !bDead)
	{
		const FVector From = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation() + GetActorForwardVector();
		if (IsProtected())
		{
			KnockDown(From, FMath::FRandRange(3.5f, 5.f));
			return Applied;
		}
		ChooseDownVariant(From);
		Die(EventInstigator);
		return Applied;
	}
	Flinch(DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation() + GetActorForwardVector());
	return Applied;
}

void ATTHumanBase::HitByVehicle(ATTVehicle* Vehicle, float Speed)
{
	if (bDead || !Vehicle)
	{
		return;
	}
	AController* Driver = Vehicle->GetController();
	const float Damage = Speed > 900.f ? MaxHealth * 2.f : Speed * 0.08f;
	FDamageEvent Event;
	TakeDamage(Damage, Event, Driver, Vehicle);
	if (!bDead && !IsDown())
	{
		FVector Away = GetActorLocation() - Vehicle->GetActorLocation();
		Away.Z = 0.f;
		LaunchCharacter(Away.GetSafeNormal() * FMath::Min(Speed, 900.f) + FVector(0, 0, 280.f), true, true);
	}
}

void ATTHumanBase::Die(AController* Killer)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	Health = 0.f;
	bWantsAimPose = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (LeapWay)
	{
		LeapWay.Reset();
		Move->SetMovementMode(MOVE_Falling); // out of the window all the same
	}
	DropToGround();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// The anim instance plays the fall.
}

void ATTHumanBase::Revive()
{
	bDead = false;
	DropSpeed = -1.f;
	LeapWay.Reset();
	Health = MaxHealth;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	DownTimer = RiseTimer = 0.f;
	if (UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance()))
	{
		Anim->StandUp();
	}
}

float ATTHumanBase::MoveTowards(const FVector& Target, float DeltaSeconds)
{
	FVector To = Target - GetActorLocation();
	To.Z = 0.f;
	const float Dist = To.Size();
	if (IsLeaping() || (IsInAir() && AirTop - GetActorLocation().Z > 100.0))
	{
		return Dist; // nobody walks there; from a kerb or a car one gets down again
	}
	if (Dist < 1.f && FMath::Abs(Target.Z - GetActorLocation().Z) < 200.0)
	{
		return Dist;
	}
	FVector Dir = To / FMath::Max(Dist, 1.f); // right below or above somebody the stairs lead there
	if (ATTHouses* Houses = ATTHouses::Get(this))
	{
		// Into a house, out of it and round it.
		FVector Step = Houses->Way(GetActorLocation(), Target) - GetActorLocation();
		Step.Z = 0.f;
		if (Step.SizeSquared() > 1.0)
		{
			Dir = Step.GetUnsafeNormal();
		}
	}
	if (AvoidTime > 0.f)
	{
		AvoidTime -= DeltaSeconds;
		Dir = Dir.RotateAngleAxis(75.f * AvoidSign, FVector::UpVector);
	}
	AddMovementInput(Dir, 1.f);

	// Unstick: if we barely move while trying to, side-step for a moment.
	const float Speed = GetVelocity().Size2D();
	if (Speed < 25.f)
	{
		StuckTime += DeltaSeconds;
		if (StuckTime > 0.7f)
		{
			StuckTime = 0.f;
			AvoidTime = 1.0f;
			AvoidSign = FMath::RandBool() ? 1.f : -1.f;
		}
	}
	else
	{
		StuckTime = 0.f;
	}
	return Dist;
}
