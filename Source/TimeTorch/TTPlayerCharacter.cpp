#include "TTPlayerCharacter.h"

#include "Engine/DamageEvents.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "TimeTorch.h"
#include "TTBreach.h"
#include "TTCallLogic.h"
#include "TTCityGenerator.h"
#include "TTCoverLogic.h"
#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTMazeMission.h"
#include "TTArt.h"
#include "TTBlast.h"
#include "TTGlass.h"
#include "TTPhotoLogic.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTRoyale.h"
#include "TTHumanAnim.h"
#include "TTShared.h"
#include "TTStepLogic.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTTrafficManager.h"
#include "TTVehicle.h"
#include "TTWantedSystem.h"

ATTPlayerCharacter::ATTPlayerCharacter()
{
	MaxHealth = static_cast<float>(TTStory::LevelFor(TTStory::NormalLevel).Own);
	Health = MaxHealth;
	ShirtColor = FLinearColor(0.50f, 0.15f, 0.035f);
	PantsColor = FLinearColor(0.10f, 0.16f, 0.32f);
	SkinColor = FLinearColor(0.60f, 0.30f, 0.155f);

	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
	CameraBoom->TargetArmLength = 380.f;
	CameraBoom->SocketOffset = FVector(0.f, 55.f, 20.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	LeanHead = CreateDefaultSubobject<UCapsuleComponent>(TEXT("LeanHead"));
	LeanHead->SetupAttachment(GetCapsuleComponent());
	LeanHead->InitCapsuleSize(24.f, 33.f);
	LeanHead->SetUsingAbsoluteLocation(true);
	LeanHead->SetCollisionObjectType(ECC_Pawn);
	LeanHead->SetCollisionResponseToAllChannels(ECR_Ignore);
	LeanHead->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeanHead->SetGenerateOverlapEvents(false);
	LeanHead->SetCanEverAffectNavigation(false);

	TorchLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("TorchLight"));
	TorchLight->SetupAttachment(GetCapsuleComponent());
	TorchLight->SetRelativeLocation(FVector(70.f, -25.f, 50.f));
	TorchLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.16f));
	TorchLight->SetAttenuationRadius(900.f);
	TT::SoftLight(TorchLight.Get(), 0.f, 16.f);
	TorchLight->SetCastShadows(false);
	TorchLight->SetVisibility(false);

	BodyType = 1;
	OwnFace = 0;
	bOpenJacket = true;
	ShortSleeves = 0.f;
	HairColor = FLinearColor(0.16f, 0.045f, 0.015f);
	GunLook = ETTGunLook::Pistol;

	for (int32 K = 0; K < TTWeapons::PlayerWeaponCount; ++K)
	{
		AmmoState[K] = TTWeapons::StartingAmmo(static_cast<TTWeapons::Weapon>(K));
	}
}

void ATTPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const UTTProfile* Profile = GM && GM->Story ? GM->Story->GetProfile() : nullptr;
	if (Profile)
	{
		SetHero(*Profile);
	}
	UpdateGunVisual();
}

void ATTPlayerCharacter::SetHero(const UTTProfile& Who)
{
	using namespace TTWardrobe;
	auto Of = [&Who](Slot S) -> const Choice& { return Choices(S)[FMath::Clamp(Who.GetLook(S), 0, CountOf(S) - 1)]; };
	auto Color = [](const Choice& C) { return FLinearColor(C.R, C.G, C.B); };
	const int32 Wears = FMath::Clamp(Who.GetLook(Outfit), 0, CountOf(Outfit) - 1);
	HairColor = Color(Of(Hair));
	bSuit = IsSuit(Wears);
	bOpenJacket = IsOpenJacket(Wears);
	ShortSleeves = HasShortSleeves(Wears) ? 1.f : 0.f;
	Piping = PipingOf(Wears);
	TrimColor = Color(Of(Outfit));
	TrimGlow = static_cast<float>(Of(Outfit).Glow);
	GunColor = Color(Of(TTWardrobe::Gun));
	GunColor.A = Who.GetLook(TTWardrobe::Gun) > 0 ? 1.f : -1.f;
	GunGlow = static_cast<float>(Of(TTWardrobe::Gun).Glow);

	const bool bNewBody = OwnFace != Who.GetLook(TTWardrobe::Face) || IsMan() != Who.bMan;
	BodyType = Who.bMan ? 0 : 1;
	OwnFace = Who.GetLook(TTWardrobe::Face);
	FaceSeed = TTFace::Owns[FMath::Clamp(OwnFace, 0, TTFace::OwnCount - 1)][Who.bMan ? 0 : 1].Seed + 1;
	auto Own = [&](Slot S) { FLinearColor C = Color(Of(S)); C.A = Who.GetLook(S) > 0 ? 1.f : -1.f; return C; };
	GloveColor = Own(Gloves);
	ShoeColor = Own(Shoes);
	auto PutOn = [&]()
	{
		for (const Slot S : {TTWardrobe::Cap, Glasses, Neck, Back, Vest})
		{
			SetWorn(S, UTF8_TO_TCHAR(Of(S).Shape), S == TTWardrobe::Cap || S == Glasses, Color(Of(S)));
		}
	};
	SetBodyColors(Color(Of(Top)), Color(Of(Trousers)), Color(Of(TTWardrobe::Skin)));
	CapColor = Color(Of(TTWardrobe::Cap));
	CapColor.A = Who.GetLook(TTWardrobe::Cap) > 0 && Of(TTWardrobe::Cap).What == Need::Nothing ? 1.f : -1.f; // the other hats have shapes of their own
	if (!bNewBody)
	{
		SetCap(CapColor);
		PutOn();
		UpdateGunVisual();
		return;
	}
	DressBody();
	PutOn();
	UpdateGunVisual();
	// While the game waits behind the menu nothing else would move the new body out of its first pose.
	GetMesh()->TickAnimation(0.f, false);
	GetMesh()->RefreshBoneTransforms();
}

TTFace::Mood ATTPlayerCharacter::GetMood() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const bool bTalks = GM && GM->Talks.IsOn(), bWon = GM && GM->Mission && GM->Mission->GetState() == ETTMissionState::Complete;
	return TTFace::OfPlayer(bDead, SinceHurt(), Health / MaxHealth, GetVelocity().Z < -500.0, bAiming || bWantsAimPose, bSprinting, bTalks, bWon);
}

void ATTPlayerCharacter::ShowClothes(bool bOn)
{
	if (bShowsClothes != bOn)
	{
		bShowsClothes = bOn;
		UpdateSpaceSuit();
	}
}

APlayerController* ATTPlayerCharacter::GetOwningPlayerController() const
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		return PC;
	}
	return DrivingController.Get();
}

void ATTPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	ATTPlayerController* PC = Cast<ATTPlayerController>(GetController());
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!PC || !Input)
	{
		UE_LOG(LogTimeTorch, Warning, TEXT("Player input needs ATTPlayerController and EnhancedInputComponent."));
		return;
	}
	PC->EnsureInput();
	Input->BindAction(PC->MoveAction, ETriggerEvent::Triggered, this, &ATTPlayerCharacter::OnMove);
	Input->BindAction(PC->LookAction, ETriggerEvent::Triggered, this, &ATTPlayerCharacter::OnLook);
	Input->BindAction(PC->LookStickAction, ETriggerEvent::Triggered, this, &ATTPlayerCharacter::OnLookStick);
	Input->BindAction(PC->JumpAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnJumpStarted);
	Input->BindAction(PC->JumpAction, ETriggerEvent::Completed, this, &ATTPlayerCharacter::OnJumpCompleted);
	Input->BindAction(PC->SprintAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnSprintStarted);
	Input->BindAction(PC->SprintAction, ETriggerEvent::Completed, this, &ATTPlayerCharacter::OnSprintCompleted);
	Input->BindAction(PC->AimAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnAimStarted);
	Input->BindAction(PC->AimAction, ETriggerEvent::Completed, this, &ATTPlayerCharacter::OnAimCompleted);
	Input->BindAction(PC->FireAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnFireStarted);
	Input->BindAction(PC->FireAction, ETriggerEvent::Triggered, this, &ATTPlayerCharacter::OnFire);
	Input->BindAction(PC->FireAction, ETriggerEvent::Completed, this, &ATTPlayerCharacter::OnFireCompleted);
	Input->BindAction(PC->ReloadAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnReload);
	Input->BindAction(PC->CrouchAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnCrouch);
	Input->BindAction(PC->LieAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnLie);
	Input->BindAction(PC->Weapon1Action, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnWeapon1);
	Input->BindAction(PC->Weapon2Action, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnWeapon2);
	Input->BindAction(PC->Weapon3Action, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnWeapon3);
	Input->BindAction(PC->Weapon4Action, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnWeapon4);
	Input->BindAction(PC->Weapon5Action, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnWeapon5);
	Input->BindAction(PC->Weapon6Action, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnWeapon6);
	Input->BindAction(PC->Weapon7Action, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnWeapon7);
	Input->BindAction(PC->NextWeaponAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnNextWeapon);
	Input->BindAction(PC->PrevWeaponAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnPrevWeapon);
	Input->BindAction(PC->InteractAction, ETriggerEvent::Started, this, &ATTPlayerCharacter::OnInteract);
}

void ATTPlayerCharacter::OnMove(const FInputActionValue& Value)
{
	if (bDead || !Controller)
	{
		return;
	}
	const FVector2D V = Value.Get<FVector2D>();
	const FRotator YawRot(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix M(YawRot);
	AddMovementInput(M.GetUnitAxis(EAxis::X), V.Y);
	AddMovementInput(M.GetUnitAxis(EAxis::Y), V.X);
}

void ATTPlayerCharacter::OnLook(const FInputActionValue& Value)
{
	if (ATTPlayerController* PC = Cast<ATTPlayerController>(GetController()))
	{
		const FVector2D V = Value.Get<FVector2D>();
		const float Scale = PC->MouseSensitivity * LookShare(0.6f);
		PC->ApplyLook(V.X * Scale, V.Y * Scale);
	}
}

void ATTPlayerCharacter::OnLookStick(const FInputActionValue& Value)
{
	if (ATTPlayerController* PC = Cast<ATTPlayerController>(GetController()))
	{
		const FVector2D V = Value.Get<FVector2D>();
		const float Rate = PC->StickLookRate * static_cast<float>(FApp::GetDeltaTime()) * LookShare(0.5f);
		PC->ApplyLook(V.X * Rate, V.Y * Rate);
	}
}

void ATTPlayerCharacter::OnJumpStarted(const FInputActionValue& Value)
{
	if (bDead || IsLeaping())
	{
		return;
	}
	if (bCrouches || GetSunk() > 0.5f)
	{
		bCrouches = bLies = false; // up first
		return;
	}
	// Right at a window the jump leads through it: where they are going, or where they look.
	const FVector Going = GetLastMovementInputVector();
	if (!TryLeap(Going.SizeSquared2D() > 0.01 ? Going : FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector()))
	{
		Jump();
	}
}

void ATTPlayerCharacter::ToggleCrouch()
{
	if (!bDead && !IsLeaping() && !IsInVehicle() && !IsInAir())
	{
		bCrouches = bLies || !bCrouches; // from the ground up on the knees
		bLies = false;
	}
}

FVector ATTPlayerCharacter::Feet() const
{
	return GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - 2.0);
}

void ATTPlayerCharacter::ToggleLie()
{
	if (!bDead && !IsLeaping() && !IsInVehicle() && !IsInAir())
	{
		bCrouches = bLies = !bLies;
		bHasLain |= bLies;
	}
}

void ATTPlayerCharacter::HoldLow(bool bDown)
{
	if (!bDown && LowHeld >= 0.f)
	{
		ToggleCrouch();
	}
	LowHeld = bDown ? 0.f : -1.f;
}

void ATTPlayerCharacter::MoveLow(float DeltaSeconds)
{
	if (LowHeld >= 0.f && (LowHeld += DeltaSeconds) > TTCover::FlatHold)
	{
		LowHeld = -1.f;
		ToggleLie();
	}
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (bDead || (GM && GM->Talks.IsOn()) || IsLeaping() || IsInVehicle() || IsInAir() || (bSprinting && GetVelocity().Size2D() > WalkSpeed * 0.3f && !bAiming))
	{
		bCrouches = bLies = false;
	}
	bCovers = bCrouches && FindsCover();
	// Behind something low taking aim is enough to stand up. To the ground and up again it goes over the knees.
	SetLow((bCrouches && (bLies || !(bCovers && bAiming))) || GetLaid() > 0.f);
	const bool bWas = IsFlat();
	SetFlat(bLies && GetSunk() >= 1.f);
	if (IsFlat() && !bWas)
	{
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			FX->Play(TEXT("S_Cloth"), Feet(), 0.5f, 0.8f);
		}
	}
	if (IsFlat() && !bDead)
	{
		// Who lies always looks where the head looks, and turns slowly.
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.0, GetControlRotation().Yaw, 0.0), DeltaSeconds, 5.f));
	}
	CameraBoom->TargetOffset.Z = static_cast<float>(RaisedTo(155.0) - 65.0);
}

bool ATTPlayerCharacter::FindsCover() const
{
	const FVector Foot = GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Ahead = FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector();
	const FVector Low = Foot + FVector(0.0, 0.0, bLies ? TTCover::FlatLow : TTCover::Low), High = Foot + FVector(0.0, 0.0, TTCover::High);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCover), false, this);
	return !TTGlass::Sees(this, Low, Low + Ahead * TTCover::Near, Params) && TTGlass::Sees(this, High, High + Ahead * (TTCover::Near + 50.0), Params);
}

bool ATTPlayerCharacter::TryLeap(const FVector& Dir)
{
	ATTHouses* Houses = ATTHouses::Get(this);
	TTHouse::Leap Way;
	int32 House = INDEX_NONE;
	if (bDead || IsInVehicle() || IsInAir() || !Houses || !Houses->LeapAt(GetActorLocation(), Dir, Way, House))
	{
		return false;
	}
	BeginLeap(Way, House);
	++Leaps;
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->Count(TTFeat::Count::Leaps);
	}
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(TEXT("S_Jump"), Feet(), 0.35f);
	}
	return true;
}

FString ATTPlayerCharacter::GetLeapHint() const
{
	ATTHouses* Houses = ATTHouses::Get(this);
	TTHouse::Leap Way;
	int32 House = INDEX_NONE;
	if (bDead || IsInVehicle() || IsInAir() || IsLeaping() || !Houses || !Houses->LeapAt(GetActorLocation(), FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector(), Way, House) || !Way.bOut)
	{
		return FString();
	}
	const double Share = TTHouse::FallShare(Way.Sill + TTLogic::SidewalkHeight); // over the sill, and down to the street
	if (Share * GetMaxHealth() >= GetHealth() && !IsUnarmed())
	{
		return TEXT("Too high to jump out");
	}
	return Leaps >= 3 ? FString() : Share > 0.0 ? TEXT("Jump out: the fall will hurt") : TEXT("Jump out of the window");
}

float ATTPlayerCharacter::GetLowestPitch() const
{
	return !IsInVehicle() && GetActorLocation().Z > ATTCityGenerator::RoomFloor + 260.0 ? -85.f : -65.f;
}

void ATTPlayerCharacter::MoveLean(float DeltaSeconds)
{
	// Who takes aim right at a window upstairs or at the edge of a roof leans out and sees what is below.
	ATTHouses* Houses = bAiming && !bDead && !IsFlat() && !IsInVehicle() && !IsInAir() && GetActorLocation().Z > ATTCityGenerator::RoomFloor + 260.0 ? ATTHouses::Get(this) : nullptr;
	FVector Eye;
	const bool bLeans = Houses && Houses->LeanAt(GetActorLocation(), FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector(), Eye);
	if (bLeans)
	{
		LeansTo = Eye;
	}
	Lean = FMath::Clamp(Lean + (bLeans ? 6.f : -6.f) * DeltaSeconds, 0.f, 1.f);
	const bool bOut = IsLeaning();
	if (bOut)
	{
		LeanHead->SetWorldLocation(LeansTo - FVector(0.0, 0.0, 12.0));
	}
	if (bOut != (LeanHead->GetCollisionEnabled() != ECollisionEnabled::NoCollision))
	{
		LeanHead->SetCollisionEnabled(bOut ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

float ATTPlayerCharacter::LookShare(float Aiming) const
{
	return FMath::Lerp(bAiming ? Aiming : 1.f, 1.2f / static_cast<float>(TTWeapons::ZoomOf(CurrentWeapon)), Scope);
}

void ATTPlayerCharacter::CloseScope()
{
	if (const ATTGameMode* GM = IsScoped() ? ATTGameMode::Get(this) : nullptr; GM && GM->City)
	{
		GM->City->SeeFar(false);
	}
	Scope = 0.f;
	ScopeMetres = 0;
}

void ATTPlayerCharacter::MoveScope(float DeltaSeconds)
{
	const bool bWas = IsScoped();
	const bool bWants = bAiming && TTWeapons::ZoomOf(CurrentWeapon) > 1.0 && !IsUnarmed() && !IsReloading() && !IsInAir();
	Scope = FMath::FInterpConstantTo(Scope, bWants ? 1.f : 0.f, DeltaSeconds, 7.f);
	if (const ATTGameMode* GM = bWas != IsScoped() ? ATTGameMode::Get(this) : nullptr; GM && GM->City)
	{
		GM->City->SeeFar(IsScoped());
	}
	if (!IsScoped())
	{
		ScopeMetres = 0;
		ScopeTimer = 0.f;
		return;
	}
	if (ATTEffects* FX = bWas ? nullptr : ATTEffects::Get(this))
	{
		FX->Play2D(TEXT("S_Scope"), 0.6f);
	}
	if ((ScopeTimer -= DeltaSeconds) <= 0.f)
	{
		ScopeTimer = 0.12f;
		FVector Dir;
		const FVector Start = AimFrom(Dir);
		FHitResult Hit;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPlayerScope), false, this);
		ScopeMetres = TTGlass::Trace(this, Hit, Start, Start + Dir * TTWeapons::Spec(CurrentWeapon).Range, TT::ShotObjects(), Params) ? FMath::RoundToInt32(Hit.Distance / 100.f) : 0;
	}
}

void ATTPlayerCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	const double Out = FMath::SmoothStep(0.f, 1.f, Lean), Near = FMath::SmoothStep(0.f, 1.f, Scope);
	OutResult.Location = FMath::Lerp(FMath::Lerp(OutResult.Location, LeansTo, Out), FMath::Lerp(EyeAt(), LeansTo, Out), Near);
	if (Near > 0.0)
	{
		OutResult.FOV = static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(OutResult.FOV) * 0.5) / FMath::Lerp(1.0, TTWeapons::ZoomOf(CurrentWeapon), Near))));
	}
	// With a wall right behind the player the eye would be in the head: then the body is not drawn for it.
	if (const bool bClose = FVector::Dist(OutResult.Location, GetActorLocation() + FVector(0.0, 0.0, 65.0)) < 62.0; bClose != bUnseen)
	{
		bUnseen = bClose;
		ForEachComponent<UPrimitiveComponent>(true, [bClose](UPrimitiveComponent* Part) { Part->SetOwnerNoSee(bClose); });
	}
}

int32 ATTPlayerCharacter::GetMarks(FVector (&Out)[3]) const
{
	const int32 Count = Super::GetMarks(Out);
	if (!IsLeaning())
	{
		return Count;
	}
	Out[Count] = LeansTo;
	return Count + 1;
}

void ATTPlayerCharacter::OnFell(float Drop)
{
	// One floor hurts, six floors cost everything. Explorers always get up again, and a vest does not help against the ground.
	float Damage = static_cast<float>(TTHouse::FallShare(Drop)) * MaxHealth;
	if (IsUnarmed())
	{
		Damage = FMath::Min(Damage, Health - static_cast<float>(TTHouse::FallLeaves) * MaxHealth);
	}
	if (Damage > 0.f)
	{
		ATTHumanBase::TakeDamage(Damage, FDamageEvent(), nullptr, nullptr);
		HealthRegenDelay = 6.f;
		Shake(FMath::Min(1.f, Drop / 1200.f));
		Loud(GetActorLocation(), 800.f);
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			FX->Play2D(TEXT("S_LandHard"), 0.8f);
			if (!bDead)
			{
				FX->CallOwn(TEXT("Hurt"));
			}
		}
	}
}

void ATTPlayerCharacter::OnJumpCompleted(const FInputActionValue& Value) { StopJumping(); }
void ATTPlayerCharacter::OnCrouch(const FInputActionValue& Value) { ToggleCrouch(); }
void ATTPlayerCharacter::OnLie(const FInputActionValue& Value) { ToggleLie(); }
void ATTPlayerCharacter::OnSprintStarted(const FInputActionValue& Value) { bSprinting = true; }
void ATTPlayerCharacter::OnSprintCompleted(const FInputActionValue& Value) { bSprinting = false; }
void ATTPlayerCharacter::OnAimStarted(const FInputActionValue& Value) { bAiming = true; }
void ATTPlayerCharacter::OnAimCompleted(const FInputActionValue& Value) { bAiming = false; }

void ATTPlayerCharacter::OnFireCompleted(const FInputActionValue& Value) { bTrigger = false; }

void ATTPlayerCharacter::OnFireStarted(const FInputActionValue& Value)
{
	bTrigger = true;
	TryShoot();
}

void ATTPlayerCharacter::OnFire(const FInputActionValue& Value)
{
	// Held trigger: only automatic weapons keep firing.
	if (bTrigger && TTWeapons::Spec(CurrentWeapon).bAutomatic)
	{
		TryShoot();
	}
}

void ATTPlayerCharacter::TryShoot()
{
	if (bDead || IsInVehicle() || IsReloading() || IsUnarmed())
	{
		return;
	}
	const float Now = OwnTime();
	if (Now < NextShotTime)
	{
		return;
	}
	TTWeapons::Ammo& Ammo = AmmoState[SlotOf(CurrentWeapon)];
	if (!TTWeapons::TryFire(Ammo, CurrentWeapon))
	{
		if (TTWeapons::CanReload(Ammo, CurrentWeapon))
		{
			StartReload();
		}
		else if (Now - LastEmptyMessage > 2.f)
		{
			LastEmptyMessage = Now;
			if (ATTGameMode* GM = ATTGameMode::Get(this))
			{
				GM->ShowMessage(TEXT("OUT OF AMMO"), 1.2f, FLinearColor(1.f, 0.4f, 0.3f));
				if (GM->Effects)
				{
					GM->Effects->Play2D(TEXT("S_Empty"), 0.6f);
				}
			}
		}
		return;
	}
	FireOnce();
}

void ATTPlayerCharacter::OnReload(const FInputActionValue& Value) { StartReload(); }

void ATTPlayerCharacter::StartReload()
{
	if (bDead || IsUnarmed() || IsReloading() || !TTWeapons::CanReload(AmmoState[SlotOf(CurrentWeapon)], CurrentWeapon))
	{
		return;
	}
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(ATTEffects::ReloadOf(CurrentWeapon), GetActorLocation(), 0.8f);
		if (!TTBlast::Is(CurrentWeapon) && FMath::FRand() < TTCalls::ReloadShare)
		{
			FX->CallOwn(TEXT("Reload"));
		}
	}
	ReloadDuration = static_cast<float>(TTWeapons::Spec(CurrentWeapon).ReloadSeconds);
	ReloadEndTime = OwnTime() + ReloadDuration;
	PlayAction(ETTAction::Reload, ReloadDuration);
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->Note(&TTLesson::Deeds::Reloads);
	}
}

float ATTPlayerCharacter::GetReloadFraction() const
{
	if (!IsReloading() || ReloadDuration <= 0.f)
	{
		return 0.f;
	}
	const float Left = ReloadEndTime - OwnTime();
	return FMath::Clamp(1.f - Left / ReloadDuration, 0.f, 1.f);
}

void ATTPlayerCharacter::OnWeapon1(const FInputActionValue& Value) { SelectWeapon(TTWeapons::Weapon::Pistol); }
void ATTPlayerCharacter::OnWeapon2(const FInputActionValue& Value) { SelectWeapon(TTWeapons::Weapon::SMG); }
void ATTPlayerCharacter::OnWeapon3(const FInputActionValue& Value) { SelectWeapon(TTWeapons::Weapon::Shotgun); }
void ATTPlayerCharacter::OnWeapon4(const FInputActionValue& Value) { SelectWeapon(TTWeapons::Weapon::Rifle); }
void ATTPlayerCharacter::OnWeapon5(const FInputActionValue& Value) { SelectWeapon(TTWeapons::Weapon::Grenade); }
void ATTPlayerCharacter::OnWeapon6(const FInputActionValue& Value) { SelectWeapon(TTWeapons::Weapon::Bazooka); }
void ATTPlayerCharacter::OnWeapon7(const FInputActionValue& Value) { SelectWeapon(TTWeapons::Weapon::Sniper); }
void ATTPlayerCharacter::OnNextWeapon(const FInputActionValue& Value) { CycleWeapon(1); }
void ATTPlayerCharacter::OnPrevWeapon(const FInputActionValue& Value) { CycleWeapon(-1); }

void ATTPlayerCharacter::SelectWeapon(TTWeapons::Weapon W)
{
	if (bDead || W == CurrentWeapon || !OwnsWeapon(W) || static_cast<int32>(W) >= TTWeapons::PlayerWeaponCount)
	{
		return;
	}
	CurrentWeapon = W;
	ReloadEndTime = 0.f;
	PlayAction(ETTAction::None);
	NextShotTime = FMath::Max(NextShotTime, OwnTime() + 0.25f); // a change does not shorten the pause after a shot
	UpdateGunVisual();
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		if (GM->Effects)
		{
			GM->Effects->Play2D(TEXT("S_Select"), 0.45f);
		}
		GM->Story->Note(&TTLesson::Deeds::Changes);
	}
	if (AmmoState[SlotOf(W)].Mag <= 0)
	{
		StartReload(); // the next grenade, or a rocket that was found meanwhile
	}
}

void ATTPlayerCharacter::CycleWeapon(int32 Step)
{
	int32 Slot = SlotOf(CurrentWeapon);
	for (int32 K = 0; K < TTWeapons::PlayerWeaponCount; ++K)
	{
		Slot = (Slot + Step + TTWeapons::PlayerWeaponCount) % TTWeapons::PlayerWeaponCount;
		if (bOwned[Slot])
		{
			SelectWeapon(static_cast<TTWeapons::Weapon>(Slot));
			return;
		}
	}
}

void ATTPlayerCharacter::UpdateGunVisual()
{
	static const ETTGunLook Looks[TTWeapons::PlayerWeaponCount] = {ETTGunLook::Pistol, ETTGunLook::SMG, ETTGunLook::Shotgun, ETTGunLook::Rifle, ETTGunLook::Grenade, ETTGunLook::Bazooka, ETTGunLook::Sniper};
	SetGun(IsUnarmed() ? ETTGunLook::None : Looks[SlotOf(CurrentWeapon)]);
}

bool ATTPlayerCharacter::IsUnarmed() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return GM && GM->Story && GM->Story->IsExplorer();
}

void ATTPlayerCharacter::SetTorch(float Glow)
{
	TorchGlow = Glow;
	TorchLight->SetVisibility(Glow > 0.01f);
	TorchLight->SetIntensity(4.5f * Glow);
}

void ATTPlayerCharacter::SetPhotoPose(int32 Pose, int32 View)
{
	Super::SetPhotoPose(Pose, View);
	const bool bTorch = Pose >= 0 && TTPhoto::Poses[Pose].bTorch;
	if (bTorch && !HeldTorch)
	{
		// It goes with the hand, but stays upright however the hand is turned.
		HeldTorch = NewObject<USceneComponent>(this);
		HeldTorch->SetupAttachment(GetMesh(), TEXT("hand_l"));
		HeldTorch->SetUsingAbsoluteRotation(true);
		HeldTorch->SetRelativeLocation(FVector(9.f, 2.f, 0.f));
		HeldTorch->RegisterComponent();
		UStaticMeshComponent* Stick = NewObject<UStaticMeshComponent>(this);
		Stick->SetupAttachment(HeldTorch);
		Stick->SetRelativeLocation(FVector(0.f, 0.f, -2.f));
		Stick->SetRelativeScale3D(FVector(0.62f)); // in full size it would hide the face
		Stick->SetStaticMesh(TTArt::Mesh(TEXT("SM_Torch")));
		Stick->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Stick->RegisterComponent();
	}
	if (HeldTorch)
	{
		HeldTorch->SetVisibility(bTorch, true);
	}
	const float Glow = bTorch ? 0.6f : TorchGlow;
	TorchLight->SetVisibility(Glow > 0.01f);
	TorchLight->SetIntensity(4.5f * Glow);
}

float ATTPlayerCharacter::GetAimPitch() const
{
	return Controller ? static_cast<float>(FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch)) : 0.f;
}

bool ATTPlayerCharacter::GiveAmmo(TTWeapons::Weapon W, int32 Rounds)
{
	if (static_cast<int32>(W) >= TTWeapons::PlayerWeaponCount)
	{
		return false;
	}
	const int32 Slot = SlotOf(W);
	const bool bNew = !bOwned[Slot];
	if (!bNew && AmmoState[Slot].Reserve < 0)
	{
		return false; // it never runs out
	}
	bOwned[Slot] = true;
	const bool bBlast = TTBlast::Is(W);
	TTWeapons::AddReserve(AmmoState[Slot], bNew && bBlast ? Rounds - 1 : Rounds); // the first one is in the hand already
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		const FString Name = UTF8_TO_TCHAR(TTWeapons::Spec(W).Name), Found = UTF8_TO_TCHAR(TTWeapons::RoundsOf(W));
		GM->ShowFound(bNew ? FString::Printf(TEXT("NEW WEAPON: %s  [%d]"), *Name, Slot + 1) : FString::Printf(TEXT("+%d %s"), Rounds, bBlast && Rounds == 1 ? *Found.LeftChop(1) : *Found),
			1.5f, FLinearColor(0.8f, 0.9f, 1.f), INDEX_NONE, Slot);
	}
	if (bNew)
	{
		SelectWeapon(W);
	}
	return true;
}

void ATTPlayerCharacter::ResetWeapons(bool bOnlyPistol)
{
	for (int32 K = 0; K < TTWeapons::PlayerWeaponCount; ++K)
	{
		bOwned[K] = K == 0 || (K == 1 && !bOnlyPistol);
		AmmoState[K] = TTWeapons::StartingAmmo(static_cast<TTWeapons::Weapon>(K));
	}
	CurrentWeapon = TTWeapons::Weapon::Pistol;
	ReloadEndTime = 0.f;
	UpdateGunVisual();
}

void ATTPlayerCharacter::Resupply()
{
	if (!bDead)
	{
		Health = MaxHealth;
	}
	for (int32 K = 0; K < TTWeapons::PlayerWeaponCount; ++K)
	{
		if (bOwned[K])
		{
			TTWeapons::AddReserve(AmmoState[K], TTWeapons::Spec(static_cast<TTWeapons::Weapon>(K)).MagSize);
		}
	}
}

void ATTPlayerCharacter::SetMostHealth(float Most)
{
	if (Most != MaxHealth)
	{
		Health = Health >= MaxHealth ? Most : Health / MaxHealth * Most;
		MaxHealth = Most;
	}
}

int32 ATTPlayerCharacter::GetLevel() const
{
	const ATTGameMode* Rules = ATTGameMode::Get(this);
	return Rules && Rules->Royale && Rules->Royale->IsOn() ? Rules->Royale->GetMatch().Level : Rules && Rules->Mission ? Rules->Mission->GetLevel() : TTStory::NormalLevel;
}

bool ATTPlayerCharacter::Heal(float Amount)
{
	if (bDead || Health >= MaxHealth)
	{
		return false;
	}
	Health = FMath::Min(MaxHealth, Health + Amount);
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		GM->ShowMessage(FString::Printf(TEXT("+%d HEALTH"), FMath::RoundToInt(Amount)), 1.2f, FLinearColor(0.5f, 1.f, 0.5f));
	}
	return true;
}

void ATTPlayerCharacter::OnInteract(const FInputActionValue& Value)
{
	if (bDead || IsInVehicle())
	{
		return;
	}
	ATTVehicle* Vehicle = FindNearbyVehicle();
	if (ATTFolk* Folk = ATTFolk::Get(this); Folk && Folk->Use(Vehicle != nullptr))
	{
		return;
	}
	if (Vehicle)
	{
		EnterVehicle(Vehicle);
	}
}

FVector ATTPlayerCharacter::AimFrom(FVector& AimDir) const
{
	FVector CamLoc = GetActorLocation();
	FRotator CamRot = GetActorRotation();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->GetPlayerViewPoint(CamLoc, CamRot);
	}
	AimDir = CamRot.Vector();
	return CamLoc + AimDir * FMath::Max(0.0, FVector::DotProduct(GetActorLocation() - CamLoc, AimDir));
}

FVector ATTPlayerCharacter::HandAt() const
{
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	return IsLeaning() ? MuzzleAt() : GetActorLocation() + Yaw.RotateVector(FVector(60.0, 18.0, RaisedTo(136.0) + 10.0 * GetLaid()));
}

FVector ATTPlayerCharacter::MuzzleAt() const
{
	if (IsScoped() && !IsLeaning())
	{
		return EyeAt() + GetControlRotation().Vector() * 20.0; // a rim that the eye looks over does not stop the bullet
	}
	if (!IsLeaning())
	{
		return GetActorLocation() + GetActorForwardVector() * (60.0 + 45.0 * GetLaid()) + FVector(0.0, 0.0, RaisedTo(130.0) + 12.0 * GetLaid());
	}
	// The weapon is outside as well.
	const FRotationMatrix View(GetControlRotation());
	return LeansTo + View.GetScaledAxis(EAxis::X) * 50.0 + View.GetScaledAxis(EAxis::Y) * 16.0 - FVector(0.0, 0.0, 14.0);
}

void ATTPlayerCharacter::LaunchOne(const FVector& Start, const FVector& AimDir, const FVector& Muzzle)
{
	// From the shoulder when a wall is closer than the hand.
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPlayerThrow), false, this);
	const bool bClose = !TTGlass::Sees(this, Start, Muzzle, Params);
	FVector Aim = AimDir;
	if (CurrentWeapon == TTWeapons::Weapon::Bazooka && !bClose)
	{
		const FVector End = Start + AimDir * TTWeapons::Spec(CurrentWeapon).Range;
		FHitResult Hit;
		const FVector To = (TTGlass::Trace(this, Hit, Start, End, TT::ShotObjects(), Params) ? FVector(Hit.ImpactPoint) : End) - Muzzle;
		if (To.Size() > 150.0)
		{
			Aim = To.GetSafeNormal();
		}
	}
	if (ATTTale* Tale = ATTTale::Get(this))
	{
		Tale->NoteShot();
	}
	ATTBlast::Launch(this, CurrentWeapon, bClose ? EyeAt() - FVector(0.0, 0.0, 15.0) : Muzzle, Aim);
	Loud(GetActorLocation(), static_cast<float>(TTWeapons::HeardOf(CurrentWeapon)));
}

void ATTPlayerCharacter::ShowThrow()
{
	ATTEffects* FX = ATTEffects::Get(this);
	if (!FX)
	{
		return;
	}
	TArray<FVector> Way;
	if (CurrentWeapon == TTWeapons::Weapon::Grenade && bAiming && !bDead && !IsInVehicle() && !IsUnarmed() && AmmoState[SlotOf(CurrentWeapon)].Mag > 0 && OwnTime() >= NextShotTime)
	{
		FVector AimDir;
		const FVector Start = AimFrom(AimDir), Hand = HandAt();
		ATTBlast::FindWay(this, TTGlass::Sees(this, Start, Hand, FCollisionQueryParams(SCENE_QUERY_STAT(TTPlayerThrow), false, this)) ? Hand : EyeAt() - FVector(0.0, 0.0, 15.0), AimDir, Way);
	}
	FX->ShowWay(Way);
}

void ATTPlayerCharacter::Loud(const FVector& Where, float HowFar) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (!GM)
	{
		return;
	}
	const bool bShot = HowFar > 1000.f; // a throw is only heard close by
	const float Far = HowFar * static_cast<float>(TTRule::Now().Noise);
	if (GM->Mission)
	{
		GM->Mission->OnPlayerShot(Where, FMath::Min(HowFar, 4500.f) * 0.75f * static_cast<float>(TTRule::Now().Noise));
	}
	if (GM->Wanted && bShot)
	{
		GM->Wanted->ReportCrime(TTLogic::Crime::ShotsFired, Where);
	}
	if (GM->Traffic)
	{
		GM->Traffic->PanicAround(Where, Far);
	}
	if (GM->Royale && bShot)
	{
		GM->Royale->Noise(Where);
	}
}

void ATTPlayerCharacter::FireOnce()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	UWorld* World = GetWorld();
	if (!PC || !World)
	{
		return;
	}
	const TTWeapons::WeaponSpec& Spec = TTWeapons::Spec(CurrentWeapon);
	const float Now = OwnTime();
	// The rest of the frame counts, so that a slow computer does not fire more slowly.
	NextShotTime = FMath::Max(NextShotTime, Now - LastStep) + static_cast<float>(Spec.Interval);
	LastShotTime = Now;
	const float Range = static_cast<float>(Spec.Range);

	FVector AimDir;
	const FVector Start = AimFrom(AimDir);
	SetActorRotation(FRotator(0.f, AimDir.Rotation().Yaw, 0.f));
	const FVector Muzzle = MuzzleAt();
	const float Spread = IsScoped() ? 0.f : FMath::DegreesToRadians(static_cast<float>(Spec.SpreadDeg) * (bAiming ? 0.5f : 1.f) * static_cast<float>(IsFlat() ? TTCover::FlatSteady : bCrouches ? TTCover::Steady : 1.0));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPlayerShot), false, this);
	ATTEffects* FX = ATTEffects::Get(this);
	bWantsAimPose = true;
	ShowShot();
	static const float Kicks[TTWeapons::PlayerWeaponCount] = {0.35f, 0.22f, 1.f, 0.4f, 0.15f, 1.5f, 1.3f};
	Jolt((FMath::RandBool() ? 1.f : -1.f) * Kicks[SlotOf(CurrentWeapon)], -1.6f * Kicks[SlotOf(CurrentWeapon)]);
	if (FX)
	{
		static const TCHAR* Shots[TTWeapons::PlayerWeaponCount] = {TEXT("S_Pistol"), TEXT("S_SMG"), TEXT("S_Shotgun"), TEXT("S_Rifle"), TEXT("S_Throw"), TEXT("S_Launch"), TEXT("S_Sniper")};
		FX->Play(Shots[SlotOf(CurrentWeapon)], Muzzle);
		if (CurrentWeapon == TTWeapons::Weapon::Sniper && AmmoState[SlotOf(CurrentWeapon)].Mag > 0)
		{
			FX->PlayLater(TEXT("S_Bolt"), GetActorLocation(), 0.5f, 0.6f); // loading the next magazine has its own
		}
		if (TTSteps::IsHard(Ground()))
		{
			FX->Shell(Feet(), CurrentWeapon);
		}
		if (CurrentWeapon == TTWeapons::Weapon::Grenade && FMath::FRand() < TTCalls::ThrowShare)
		{
			FX->CallOwn(TEXT("Throw"));
		}
	}

	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->Note(&TTLesson::Deeds::Fired);
	}
	if (TTBlast::Is(CurrentWeapon))
	{
		LaunchOne(Start, Spread > 0.f ? FMath::VRandCone(AimDir, Spread) : AimDir, HandAt());
		StartReload(); // there is only one in the hand
		return;
	}
	ATTBreach* Breach = ATTBreach::Get(this);
	TArray<TTGlass::FPane> Panes;
	int32 Fell = 0;
	bool bMet = false;
	for (int32 Pellet = 0; Pellet < Spec.Pellets; ++Pellet)
	{
		const FVector Dir = Spread > 0.f ? FMath::VRandCone(AimDir, Spread) : AimDir;
		FHitResult Hit;
		TArray<TTGlass::FPane> Seen, Broken;
		bool bHit = TTGlass::Trace(this, Hit, Start, Start + Dir * Range, TT::ShotObjects(), Params, &Seen);
		FVector Impact = bHit ? FVector(Hit.ImpactPoint) : Start + Dir * Range;

		// The bullet really leaves from the gun: anything between gun and aim point is hit first.
		FHitResult MuzzleHit;
		FVector From = IsLeaning() ? Muzzle : GetMuzzleLocation();
		if (TTGlass::Shot(this, MuzzleHit, Muzzle, Impact + Dir * 5.f, Params, &Broken))
		{
			if (!Seen.IsEmpty() && Broken.IsEmpty() && FVector::Dist(Muzzle, MuzzleHit.ImpactPoint) < FVector::Dist(Muzzle, Impact) - 30.0)
			{
				// Out of a window it goes where the eye looks: the sill below hides much from the lower weapon.
				From = Seen[0].Beyond;
				Broken = Seen;
				if (ATTHouses* Houses = ATTHouses::Get(this))
				{
					Houses->Shatter(Seen);
				}
			}
			else
			{
				Hit = MuzzleHit;
				bHit = true;
				Impact = MuzzleHit.ImpactPoint;
			}
		}
		Panes.Append(Broken);

		// Some bullets go through one wall and on behind it, weaker.
		double Damage = Spec.Damage;
		for (int32 Walls = 0; Walls < 2; ++Walls)
		{
			if (FX)
			{
				FX->Tracer(From, Impact, FLinearColor(3.f, 2.2f, 0.9f));
				if (bHit)
				{
					FX->Hit(Hit);
				}
			}
			if (!bHit || !Hit.GetActor())
			{
				break;
			}
			bMet |= Hit.GetActor()->IsA<ATTRobber>();
			UGameplayStatics::ApplyPointDamage(Hit.GetActor(), static_cast<float>(Damage), Dir, Hit, PC, this, UDamageType::StaticClass());
			if (UPrimitiveComponent* Comp = Hit.GetComponent())
			{
				if (Comp->IsSimulatingPhysics())
				{
					Comp->AddImpulseAtLocation(Dir * 40000.f, Impact);
				}
			}
			const ETTMatter Matter = Breach ? Breach->MatterOf(Hit) : ETTMatter::None;
			const ATTBreach::FStruck Wall = Matter != ETTMatter::None ? Breach->Struck(Hit, Dir, CurrentWeapon, Damage) : ATTBreach::FStruck();
			Fell += Wall.bFell ? 1 : 0;
			FVector Out;
			if (!Wall.bWall || Walls || TTBreach::Pierce(CurrentWeapon) <= 0.0 || !Breach->Behind(Hit, Dir, Out))
			{
				break;
			}
			if (FX && !Wall.bFell)
			{
				FX->Chips(Out, Dir, Matter, true);
			}
			Damage *= TTBreach::Pierce(CurrentWeapon) * Wall.Soft;
			From = Out;
			bHit = TTGlass::Shot(this, Hit, Out, Out + Dir * Range, Params, &Panes);
			Impact = bHit ? FVector(Hit.ImpactPoint) : Out + Dir * Range;
		}
	}
	if (Breach && !Panes.IsEmpty())
	{
		Breach->Beside(Panes, CurrentWeapon, Spec.Damage);
	}
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->Count(TTFeat::Count::Shots);
		if (GM->Tale)
		{
			GM->Tale->NoteShot();
		}
		GM->Story->Count(TTFeat::Count::Hits, bMet ? 1 : 0);
		GM->Story->Count(TTFeat::Count::Walls, Fell);
	}

	Loud(GetActorLocation(), static_cast<float>(TTWeapons::HeardOf(CurrentWeapon)));
}

ATTVehicle* ATTPlayerCharacter::FindNearbyVehicle() const
{
	ATTVehicle* Best = nullptr;
	float BestDist = 420.f;
	const bool bUnarmed = IsUnarmed();
	for (TActorIterator<ATTVehicle> It(GetWorld()); It; ++It)
	{
		ATTVehicle* V = *It;
		// Without weapons nobody is pulled out of a car either.
		if (V->HasPlayerDriver() || V->IsUpsideDown() || (bUnarmed && (V->HasAIDriver() || V->IsPolice())))
		{
			continue;
		}
		// From its middle, or from the cab of a longer one.
		const FVector At = V->GetActorTransform().InverseTransformPositionNoScale(GetActorLocation());
		const float Dist = static_cast<float>(FVector2D(FMath::Max(0.0, FMath::Abs(At.X) - FMath::Max(0.0, V->GetKind().Long - 220.0)), At.Y).Size());
		if (Dist < BestDist && FMath::Abs(V->GetActorLocation().Z - GetActorLocation().Z) < 250.f)
		{
			Best = V;
			BestDist = Dist;
		}
	}
	return Best;
}

void ATTPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	LastStep = DeltaSeconds;
	ATTEffects* FX = ATTEffects::Get(this);
	if (TorchGlow > 0.5f && FX && !IsInVehicle())
	{
		SparkTimer -= DeltaSeconds;
		if (SparkTimer <= 0.f)
		{
			SparkTimer = 0.09f;
			FX->TimeBurst(GetActorLocation() - FVector(0.f, 0.f, 50.f), 2);
		}
	}
	if (const bool bRush = !bDead && !IsInVehicle() && !GetCharacterMovement()->IsMovingOnGround() && GetVelocity().Z < -TTSteps::Rush; bRush != bRushes)
	{
		bRushes = bRush;
		if (IsValid(Wind))
		{
			Wind->FadeOut(0.08f, 0.f);
		}
		USoundBase* Sound = bRush ? ATTEffects::Sound(TEXT("S_Fall")) : nullptr;
		Wind = Sound ? UGameplayStatics::SpawnSound2D(this, Sound, 0.8f) : nullptr;
	}
	if (bDead || IsInVehicle())
	{
		NearbyVehicle.Reset();
		CloseScope();
		ShowThrow(); // nothing
		return;
	}
	NearbyVehicle = FindNearbyVehicle();
	MoveLow(DeltaSeconds);
	UpdateMovementMode();
	// After a long run: out of breath.
	if (bSprinting && GetVelocity().Size2D() > WalkSpeed)
	{
		RanFor += DeltaSeconds;
	}
	else
	{
		if (RanFor > 7.f && FX)
		{
			FX->CallOwn(TEXT("Breath"));
		}
		RanFor = 0.f;
	}
	if (GetCharacterMovement()->IsMovingOnGround())
	{
		StepTravel += static_cast<float>(GetVelocity().Size2D()) * DeltaSeconds;
		if (StepTravel > (IsFlat() ? static_cast<float>(TTCover::FlatPull) : bSprinting ? 190.f : 125.f))
		{
			StepTravel = 0.f;
			if (FX && IsFlat())
			{
				FX->Play(TEXT("S_Cloth"), Feet(), 0.16f, FMath::FRandRange(1.15f, 1.35f));
				FX->Play(UTF8_TO_TCHAR(Ground()), Feet(), 0.07f, 0.8f);
			}
			else if (FX)
			{
				FX->Play(UTF8_TO_TCHAR(Ground()), Feet(), bSprinting ? 0.5f : 0.3f);
			}
		}
	}

	if (IsReloading() && OwnTime() >= ReloadEndTime)
	{
		TTWeapons::Reload(AmmoState[SlotOf(CurrentWeapon)], CurrentWeapon);
		ReloadEndTime = 0.f;
	}
	ShowLoaded(AmmoState[SlotOf(CurrentWeapon)].Mag > 0);
	ShowThrow();

	// Slow regeneration after a few quiet seconds; how far depends on the level.
	const float RegenTo = MaxHealth * static_cast<float>(TTStory::LevelFor(GetLevel()).Regen);
	HealthRegenDelay -= DeltaSeconds;
	if (HealthRegenDelay <= 0.f && Health < RegenTo)
	{
		Health = FMath::Min(RegenTo, Health + 5.f * DeltaSeconds);
	}

	// Camera: tighter over-the-shoulder view while aiming.
	float TargetArm = bAiming ? 190.f : 380.f;
	if (const ATTHouses* Houses = ATTHouses::Get(this))
	{
		// In a doorway it comes to the side of the wall where the player is.
		const FRotationMatrix View(GetControlRotation());
		const FVector Behind = View.GetScaledAxis(EAxis::X) * -TargetArm + View.GetScaledAxis(EAxis::Y) * 55.0;
		TargetArm *= static_cast<float>(Houses->EyeShare(GetActorLocation(), GetActorLocation() + Behind));
	}
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArm, DeltaSeconds, 10.f);
	const FVector TargetOffset = bAiming ? FVector(0.f, 65.f, 15.f) : FVector(0.f, 55.f, 20.f);
	CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, TargetOffset, DeltaSeconds, 10.f);
	MoveLean(DeltaSeconds);
	MoveScope(DeltaSeconds);
	MoveCamera(DeltaSeconds);
}

void ATTPlayerCharacter::Jolt(float Roll, float Zoom)
{
	const ATTEffects* FX = ATTEffects::Get(this);
	if (FX && FX->IsCalm())
	{
		return;
	}
	// A burst does not add up.
	JoltRoll = Roll;
	JoltZoom = Zoom;
	JoltTime = 0.f;
}

void ATTPlayerCharacter::Shake(float Strength)
{
	ShakeLeft = FMath::Max(ShakeLeft, Strength);
}

void ATTPlayerCharacter::MoveCamera(float DeltaSeconds)
{
	const ATTEffects* FX = ATTEffects::Get(this);
	const bool bCalm = FX && FX->IsCalm();
	JoltTime += DeltaSeconds;
	const float Speed = static_cast<float>(GetVelocity().Size2D());
	RunView = FMath::FInterpTo(RunView, !bCalm && bSprinting && Speed > WalkSpeed ? 1.f : 0.f, DeltaSeconds, 5.f);
	const float Left = bCalm ? 0.f : FMath::Exp(-JoltTime * 9.f);
	FollowCamera->SetFieldOfView(90.f + 6.f * RunView + JoltZoom * Left);
	ShakeLeft = bCalm ? 0.f : FMath::Max(0.f, ShakeLeft - DeltaSeconds * 1.7f);
	const float Tremble = ShakeLeft * ShakeLeft * 3.5f;
	FollowCamera->SetRelativeRotation(FRotator(Tremble * FMath::Sin(Clock * 41.f), Tremble * 0.7f * FMath::Sin(Clock * 53.f + 1.f), JoltRoll * Left * FMath::Cos(JoltTime * 34.f) + Tremble * FMath::Sin(Clock * 47.f + 2.f)));
}

void ATTPlayerCharacter::UpdateMovementMode()
{
	const bool bCombatStance = !IsUnarmed() && (bAiming || OwnTime() - LastShotTime < 0.8f);
	// Who lies holds the weapon ahead, and turns in MoveLow.
	bWantsAimPose = bCombatStance || (IsFlat() && !IsUnarmed() && CurrentWeapon != TTWeapons::Weapon::Grenade);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = !bCombatStance && !IsFlat();
	bUseControllerRotationYaw = bCombatStance && !IsFlat();
	const ATTFolk* Folk = ATTFolk::Get(this);
	const float Quick = Folk && Folk->GetQuick() > 0.f ? static_cast<float>(TTFolk::Quick) : 1.f; // after a coffee
	const float Pace = static_cast<float>(TTRule::Now().Pace);
	Move->MaxWalkSpeed = (bCombatStance ? WalkSpeed * 0.65f : (bSprinting ? SprintSpeed : WalkSpeed) * Quick) * Pace;
	Move->MaxWalkSpeedCrouched = Move->MaxWalkSpeed * static_cast<float>(FMath::Lerp(TTCover::Speed, TTCover::FlatSpeed, GetLaid()));
}

float ATTPlayerCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const ATTFolk* Folk = ATTFolk::Get(this);
	return Super::TakeDamage(DamageAmount * (Folk && Folk->GetTough() > 0.f ? static_cast<float>(TTFolk::Tough) : 1.f), DamageEvent, EventInstigator, DamageCauser);
}

void ATTPlayerCharacter::OnDamaged(float Amount, AController* EventInstigator, AActor* DamageCauser, bool bKilled)
{
	HealthRegenDelay = 6.f;
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->OnHurt();
		GM->Story->Count(TTFeat::Count::Downs, bKilled ? 1 : 0);
	}
	if (ATTEffects* FX = ATTEffects::Get(this); FX && (DamageCauser || bKilled)) // the edge of the ring has a sound that goes on
	{
		FX->Play2D(TEXT("S_HitCoat"), 0.6f);
		FX->CallOwn(bKilled ? TEXT("Down") : TEXT("Hurt"));
	}
	const FVector From = DamageCauser ? GetActorTransform().InverseTransformVectorNoScale(DamageCauser->GetActorLocation() - GetActorLocation()) : FVector::ZeroVector;
	Jolt((From.Y >= 0.0 ? -1.f : 1.f) * FMath::Clamp(Amount * 0.07f, 0.4f, 2.2f), 1.f);
}

const char* ATTPlayerCharacter::Ground() const
{
	const ATTEffects* FX = ATTEffects::Get(this);
	return FX ? FX->GroundAt(GetActorLocation(), Feet()) : TTSteps::Stone;
}

void ATTPlayerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(TEXT("S_Jump"), Feet(), 0.35f);
	}
}

void ATTPlayerCharacter::Landed(const FHitResult& Hit)
{
	const float Hard = FMath::Clamp(static_cast<float>(-GetVelocity().Z) / 520.f, 0.f, 1.6f);
	Super::Landed(Hit);
	if (ATTEffects* FX = Hard > 0.35f ? ATTEffects::Get(this) : nullptr)
	{
		FX->Play(TEXT("S_Land"), Feet(), 0.5f * Hard);
		FX->Play(UTF8_TO_TCHAR(Ground()), Feet(), 0.4f);
	}
}

void ATTPlayerCharacter::EnterVehicle(ATTVehicle* Vehicle)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !Vehicle || bDead || IsInVehicle() || IsLeaping() || Vehicle->HasPlayerDriver())
	{
		return;
	}
	const bool bJacked = Vehicle->EjectAIDriver(GetActorLocation());
	bAiming = false;
	bSprinting = false;
	bWantsAimPose = false;
	bTrigger = false;
	CurrentVehicle = Vehicle;
	DrivingController = PC;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	SetActorEnableCollision(false);
	const TTCar::Kind& Kind = Vehicle->GetKind();
	const bool bOpen = Kind.Driver != TTCar::Seat::Hidden;
	if (bOpen)
	{
		Ride(Vehicle); // everybody sees who sits there
	}
	else
	{
		SetActorHiddenInGame(true);
		AttachToActor(Vehicle, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	Vehicle->SetPlayerDriver(this);
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		static const TCHAR* const Starts[] = {TEXT("S_CarStart"), TEXT("S_BikeStart"), TEXT("S_TruckStart"), TEXT("S_RoverStart")};
		if (!bOpen)
		{
			FX->Play(TEXT("S_CarDoor"), Vehicle->GetActorLocation(), 0.7f);
		}
		FX->PlayLater(Starts[static_cast<int32>(Kind.Sound)], Vehicle->GetActorLocation(), 0.7f, bOpen ? 0.1f : 0.5f);
	}
	PC->Possess(Vehicle);
	PC->SetControlRotation(FRotator(-12.f, Vehicle->GetActorRotation().Yaw, 0.f));

	ATTGameMode* GM = ATTGameMode::Get(this);
	if (GM && GM->Wanted)
	{
		if (Vehicle->IsPolice())
		{
			GM->Wanted->ReportCrime(TTLogic::Crime::CopAssault, GetActorLocation());
		}
		else if (bJacked)
		{
			GM->Wanted->ReportCrime(TTLogic::Crime::CarJack, GetActorLocation());
		}
	}
}

void ATTPlayerCharacter::ExitVehicle()
{
	ATTVehicle* Vehicle = CurrentVehicle.Get();
	if (!Vehicle)
	{
		return;
	}
	APlayerController* PC = DrivingController.Get();
	if (!PC)
	{
		PC = Cast<APlayerController>(Vehicle->GetController());
	}

	Ride(nullptr);
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Vehicle->SetPlayerDriver(nullptr);
	if (ATTEffects* FX = Vehicle->GetKind().Driver == TTCar::Seat::Hidden ? ATTEffects::Get(this) : nullptr)
	{
		FX->Play(TEXT("S_Door"), Vehicle->GetActorLocation(), 0.7f);
	}
	CurrentVehicle.Reset();
	DrivingController.Reset();

	// First the player is this person again, then the person can touch things: something to wear may lie next to the car.
	if (PC)
	{
		PC->Possess(this);
	}
	SetActorEnableCollision(true);
	SetActorHiddenInGame(false);
	const FRotator Rot(0.f, Vehicle->GetActorRotation().Yaw, 0.f);
	UWorld* World = GetWorld();
	FVector Loc;
	// Nobody gets out through a wall: the way from the seat has to be free as well.
	auto TryDoor = [&](bool bLeft)
	{
		Loc = Vehicle->GetExitLocation(bLeft);
		FHitResult Wall;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTDoor), false, Vehicle);
		Params.AddIgnoredActor(this);
		return World->FindTeleportSpot(this, Loc, Rot) && !World->LineTraceSingleByObjectType(Wall, Vehicle->GetActorLocation() + FVector(0.f, 0.f, 40.f), Loc, TT::StaticObjects(), Params);
	};
	if (!TryDoor(true) && !TryDoor(false))
	{
		Loc = Vehicle->GetActorLocation() + FVector(0.f, 0.f, 260.f);
	}
	SetActorLocationAndRotation(Loc, Rot, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);

	if (PC)
	{
		PC->SetControlRotation(FRotator(-10.f, Rot.Yaw, 0.f));
	}
}

void ATTPlayerCharacter::Die(AController* Killer)
{
	if (bDead)
	{
		return;
	}
	if (IsInVehicle())
	{
		ExitVehicle();
	}
	Super::Die(Killer);
	bUseControllerRotationYaw = false; // the body stays as it fell while the player looks around
	bTrigger = false;
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		GM->OnPlayerDown(this);
	}
}

void ATTPlayerCharacter::RespawnAt(const FVector& Location, float Yaw)
{
	if (IsInVehicle())
	{
		ExitVehicle();
	}
	Revive();
	bAiming = false;
	bSprinting = false;
	HealthRegenDelay = 0.f;
	ReloadEndTime = 0.f;
	// Refill the pistol so the player is never unarmed after a respawn.
	AmmoState[SlotOf(TTWeapons::Weapon::Pistol)] = TTWeapons::StartingAmmo(TTWeapons::Weapon::Pistol);
	const FRotator Facing(0.f, Yaw, 0.f);
	FVector Free = Location;
	// A car may be parked exactly there: then beside or behind it.
	for (const FVector& Step : {FVector::ZeroVector, FVector(0.f, 260.f, 0.f), FVector(0.f, -260.f, 0.f), FVector(-600.f, 0.f, 0.f), FVector(-600.f, 260.f, 0.f), FVector(-600.f, -260.f, 0.f)})
	{
		if (!GetWorld()->EncroachingBlockingGeometry(this, Location + Step, Facing))
		{
			Free = Location + Step;
			break;
		}
	}
	SetActorLocationAndRotation(Free, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	AirTop = static_cast<float>(Free.Z);
	Lean = 0.f;
	GetCharacterMovement()->StopMovementImmediately();
	if (APlayerController* PC = GetOwningPlayerController())
	{
		PC->SetControlRotation(FRotator(-10.f, Yaw, 0.f));
	}
}
