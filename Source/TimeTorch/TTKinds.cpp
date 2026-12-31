#include "TTKinds.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TTArt.h"
#include "TTBlast.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTGlass.h"
#include "TTHumanAnim.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTProwl.h"
#include "TTRobber.h"
#include "TTShared.h"

using TTWeapons::RobberType;

// ---- what a spitter spits ------------------------------------------------------------------------

ATTSpit::ATTSpit()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetCastShadow(false);
	SetRootComponent(Body);
}

ATTSpit* ATTSpit::Launch(ATTRobber* By, const FVector& From, const FVector& To, float InDamage)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATTSpit* It = By->GetWorld()->SpawnActor<ATTSpit>(ATTSpit::StaticClass(), From, FRotator::ZeroRotator, Params);
	if (It)
	{
		const double Seconds = FMath::Max(50.0, FVector::Dist2D(From, To)) / TTKind::SpitSpeed;
		It->Owner_ = By;
		It->Damage = InDamage;
		It->Speed = (To - From) / Seconds + FVector(0.0, 0.0, 0.5 * TTKind::SpitGravity * Seconds);
		It->Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TT::SpherePath()));
		It->Body->SetMaterial(0, TTArt::Make(It, TEXT("M_Solid"), FLinearColor(0.25f, 0.9f, 0.08f), {0.2f, 0.f, 5.f}));
		It->SetActorScale3D(FVector(0.18f));
	}
	return It;
}

void ATTSpit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const bool bThere = Player && !Player->IsDead() && !Player->IsInVehicle();
	const FVector From = GetActorLocation(), To = From + Speed * DeltaSeconds - FVector(0.0, 0.0, 0.5 * TTKind::SpitGravity * DeltaSeconds * DeltaSeconds);
	Speed.Z -= TTKind::SpitGravity * DeltaSeconds;
	Age += DeltaSeconds;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTSpit), false, this);
	const bool bWall = GetWorld()->LineTraceSingleByObjectType(Hit, From, To, TT::StaticObjects(), Params);
	const FVector At = bWall ? FVector(Hit.ImpactPoint) : To;
	bool bMet = false;
	if (bThere)
	{
		const FVector Middle = Player->GetActorLocation();
		const double Half = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Near = FMath::ClosestPointOnSegment(FVector(Middle.X, Middle.Y, FMath::Clamp(At.Z, Middle.Z - Half + 10.0, Middle.Z + Half - 5.0)), From, At);
		bMet = FVector::Dist(Near, FVector(Middle.X, Middle.Y, FMath::Clamp(Near.Z, Middle.Z - Half + 10.0, Middle.Z + Half - 5.0))) < 45.0;
	}
	if (!bWall && !bMet && Age < 4.f)
	{
		SetActorLocation(To);
		return;
	}
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(TEXT("S_Wet"), At, 0.9f, 1.25f);
		FX->Smoke(At, FVector(0.0, 0.0, 40.0), 40.f, 0.5f, 0.25f);
	}
	if (bThere && (bMet || FVector::Dist(Player->GetActorLocation() - FVector(0.0, 0.0, 40.0), At) < TTKind::SpitWide))
	{
		ATTRobber* By = Owner_.Get();
		FHitResult Met;
		Met.ImpactPoint = Met.Location = Player->GetActorLocation();
		UGameplayStatics::ApplyPointDamage(Player, Damage, Speed.GetSafeNormal(), Met, By ? By->GetController() : nullptr, By ? static_cast<AActor*>(By) : this, UDamageType::StaticClass());
	}
	Destroy();
}

// ---- what is seen --------------------------------------------------------------------------------

UStaticMeshComponent* FTTKinds::AddPart(const TCHAR* Path, const FVector& At, const FVector& Size, const FLinearColor& Color, float Power)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Me);
	Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Path));
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(Me.GetRootComponent());
	Part->SetRelativeLocation(At);
	Part->SetRelativeScale3D(Size / 100.0);
	Part->SetMaterial(0, TTArt::Make(&Me, TEXT("M_Solid"), Color, {0.4f, Power > 0.f ? 0.f : 0.8f, Power}));
	Part->RegisterComponent();
	Me.AddInstanceComponent(Part);
	return Part;
}

void FTTKinds::Equip()
{
	if (Me.IsZombie())
	{
		return;
	}
	if (Me.Type == RobberType::Shield && Plates.IsEmpty())
	{
		Shield = ShieldFull = static_cast<float>(TTKind::ShieldHealth * Me.Skill.Health);
		// Held out in front: a plate from the shins to the chin, with a slit and four lines of light.
		const FLinearColor Iron(0.10f, 0.12f, 0.15f), Glow(0.05f, 0.95f, 0.85f);
		Plates.Add(AddPart(TT::CubePath(), FVector(50.0, 6.0, 12.0), FVector(3.5, 74.0, 122.0), Iron, 0.f));
		Plates.Add(AddPart(TT::CubePath(), FVector(52.2, 6.0, 42.0), FVector(1.2, 50.0, 9.0), FLinearColor(0.02f, 0.05f, 0.06f), 0.f));
		for (const double Side : {-34.5, 34.5})
		{
			Plates.Add(AddPart(TT::CubePath(), FVector(52.0, 6.0 + Side, 12.0), FVector(1.4, 3.0, 112.0), Glow, 5.f));
		}
		Plates.Add(AddPart(TT::CubePath(), FVector(52.0, 6.0, -6.0), FVector(1.4, 30.0, 3.0), Glow, 5.f));
	}
}

FVector FTTKinds::Eye() const
{
	return Me.GetActorLocation() + (Me.GetActorForwardVector() * 60.0 + FVector(0.0, 0.0, 48.0)) * Me.GetActorScale3D().Z;
}

void FTTKinds::ShowLine(const FVector& From, const FVector& To, float Wide, const FLinearColor& Color, float Power)
{
	if (!Line.IsValid())
	{
		UStaticMeshComponent* It = AddPart(TT::CylinderPath(), FVector::ZeroVector, FVector(1.0), Color, Power);
		It->SetAbsolute(true, true, true);
		It->SetCastShadow(false);
		Line = It;
	}
	const FVector Way = To - From;
	Line->SetWorldLocationAndRotation((From + To) * 0.5, FRotationMatrix::MakeFromZ(Way).Rotator());
	Line->SetWorldScale3D(FVector(Wide / 100.0, Wide / 100.0, Way.Size() / 100.0));
	if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Line->GetMaterial(0)))
	{
		MID->SetVectorParameterValue(TT::ColorParam(), Color);
		MID->SetScalarParameterValue(TEXT("Emissive"), Power);
	}
	Line->SetVisibility(true);
}

void FTTKinds::Update(float)
{
	bBeam &= Me.State == ETTRobberState::Hunt;
	const bool bLight = !Me.bDead && (bBeam || (bHeals && Patient.IsValid()));
	if (bLight && bBeam)
	{
		const FVector From = Eye(), Way = (BeamAt - From).GetSafeNormal();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTBeam), false, &Me);
		const FVector End = BeamAt + Way * 1200.0;
		const bool bHit = TTGlass::Trace(&Me, Hit, From, End, TT::ShotObjects(), Params, nullptr);
		const bool bStill = BeamUntil - Me.Now() <= TTKind::BeamStill;
		ShowLine(From, bHit ? FVector(Hit.ImpactPoint) : End, bStill ? 4.4f : 2.2f, FLinearColor(1.f, 0.05f, 0.03f), bStill ? 24.f : 8.f);
	}
	else if (bLight)
	{
		ShowLine(Eye(), Patient->GetActorLocation() + FVector(0.0, 0.0, 30.0), 6.f, FLinearColor(0.08f, 1.f, 0.3f), 7.f);
	}
	else if (Line.IsValid())
	{
		Line->SetVisibility(false);
	}
	bHeals = false;
	if (ShieldFull > 0.f)
	{
		Me.GetCharacterMovement()->RotationRate.Yaw = Shield > 0.f ? 600.0 * TTKind::ShieldTurn : 600.0;
		const float Left = GetShield(), Struck = FMath::Max(0.f, 1.f - (Me.Now() - StruckAt) * 6.f);
		for (int32 K = 0; K < Plates.Num(); ++K)
		{
			UStaticMeshComponent* Plate = Plates[K].Get();
			UMaterialInstanceDynamic* MID = Plate ? Cast<UMaterialInstanceDynamic>(Plate->GetMaterial(0)) : nullptr;
			if (!MID)
			{
				continue;
			}
			Plate->SetVisibility(Shield > 0.f && !Me.bDead);
			// The light turns from blue to red while it gets weaker, and it flashes when it is hit.
			if (K >= 2)
			{
				MID->SetVectorParameterValue(TT::ColorParam(), FMath::Lerp(FLinearColor(1.f, 0.08f, 0.02f), FLinearColor(0.05f, 0.95f, 0.85f), Left));
				MID->SetScalarParameterValue(TEXT("Emissive"), 5.f + 16.f * Struck);
			}
		}
	}
}

void FTTKinds::Fall()
{
	bBeam = bLobs = bHeals = false;
	Patient = nullptr;
	Update(0.f);
	if (Me.IsZombie() && Me.Type == TTKind::Bloater)
	{
		Burst();
	}
}

// ---- machines ------------------------------------------------------------------------------------

bool FTTKinds::Act(APawn* Target, float DeltaSeconds)
{
	if (!Target || Me.bDead)
	{
		return false;
	}
	if (Me.IsZombie())
	{
		return Me.Type == TTKind::Screamer ? Scream(Target, DeltaSeconds) : Me.Type == TTKind::Spitter && Spit(Target, DeltaSeconds);
	}
	switch (Me.Type)
	{
	case RobberType::Sniper: return Beam(Target, DeltaSeconds);
	case RobberType::Grenadier: return Lob(Target, DeltaSeconds);
	case RobberType::Medic: return Heal(DeltaSeconds);
	default: return false;
	}
}

float FTTKinds::Through(float Damage, const FVector& From)
{
	if (Shield <= 0.f || Damage <= 0.f || !TTKind::Stops(Me.GetActorRotation().Yaw, From.Rotation().Yaw))
	{
		return Damage;
	}
	const float Left = FMath::Max(0.f, Damage - Shield);
	Shield = FMath::Max(0.f, Shield - Damage);
	StruckAt = Me.Now();
	if (ATTEffects* FX = ATTEffects::Get(&Me))
	{
		const FVector At = Me.GetActorLocation() + Me.GetActorForwardVector() * 60.0;
		FX->Play(Shield > 0.f ? TEXT("S_Steel") : TEXT("S_CrumbleMetal"), At, 0.9f, FMath::FRandRange(0.92f, 1.08f));
		if (Shield <= 0.f)
		{
			FX->TimeBurst(At, 24);
			Me.Cry(TEXT("Hurt"));
		}
	}
	return Left;
}

bool FTTKinds::Aims(const FVector& At)
{
	if (Me.Type != RobberType::Sniper || Me.IsZombie() || bShoots)
	{
		return false;
	}
	bBeam = true;
	BeamAt = At;
	BeamUntil = Me.Now() + static_cast<float>(TTKind::BeamSeconds(FTTProwlers::LevelNow(&Me)));
	if (ATTEffects* FX = ATTEffects::Get(&Me))
	{
		FX->Play(TEXT("S_Scope"), Me.GetActorLocation(), 1.f, 0.9f, true);
	}
	return true;
}

bool FTTKinds::Beam(APawn* Target, float DeltaSeconds)
{
	if (!bBeam)
	{
		return false;
	}
	// It follows the target, and stands still for the last moment.
	if (Me.bTargetVisible && BeamUntil - Me.Now() > TTKind::BeamStill)
	{
		BeamAt = FMath::Lerp(BeamAt, TTGlass::Aim(&Me, Target).To, 1.0 - FMath::Exp(-7.0 * DeltaSeconds));
	}
	Me.bWantsAimPose = true;
	Me.AimPitch = static_cast<float>((BeamAt - Me.GetActorLocation()).Rotation().Pitch);
	Me.FaceTowards(BeamAt, DeltaSeconds);
	if (Me.Now() < BeamUntil)
	{
		return true;
	}
	bBeam = false;
	bShoots = true;
	Me.Attack(Target, FMath::Max(200.f, Me.TargetDistance), &BeamAt);
	bShoots = false;
	return true;
}

bool FTTKinds::Lob(APawn* Target, float DeltaSeconds)
{
	const float Now = Me.Now();
	const FVector Here = Me.GetActorLocation();
	if (bLobs)
	{
		Me.bWantsAimPose = false;
		Me.FaceTowards(LobTo, DeltaSeconds);
		if (Now < LobAt)
		{
			return true;
		}
		bLobs = false;
		const FVector From = Here + (Me.GetActorForwardVector() * 40.0 + FVector(0.0, 0.0, 85.0)) * Me.GetActorScale3D().Z;
		const double Up = TTKind::ThrowPitch(), Strength = TTKind::ThrowShare(FVector::Dist2D(From, LobTo), LobTo.Z - From.Z);
		const FVector Flat = (LobTo - From).GetSafeNormal2D();
		ATTBlast::LaunchFor(&Me, TTWeapons::Weapon::Grenade, From, Flat * FMath::Cos(Up) + FVector(0.0, 0.0, FMath::Sin(Up)), TTKind::Foe * Me.Skill.Damage, Strength);
		++Thrown;
		if (ATTEffects* FX = ATTEffects::Get(&Me))
		{
			FX->Play(TEXT("S_Throw"), Here, 0.9f);
		}
		return true;
	}
	if (LobIn < 0.f)
	{
		LobIn = FMath::FRandRange(1.5f, 4.5f);
	}
	const ATTPlayerCharacter* Player = Cast<ATTPlayerCharacter>(Target); // nobody in a car
	if ((LobIn -= DeltaSeconds) > 0.f)
	{
		return false;
	}
	LobIn = 0.5f;
	if (!Player || Player->IsDead())
	{
		return false;
	}
	const bool bSeen = Me.bTargetVisible;
	const FVector At = bSeen ? Target->GetActorLocation() : Me.LastKnown;
	const double Far = FVector::Dist2D(At, Here), Feet = Target->GetActorLocation().Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Over(0.0, 0.0, 95.0 * Me.GetActorScale3D().Z);
	// Out of sight only where nothing high is in between: over a low wall, not over a hedge.
	if (Far < TTKind::ThrowNear || Far > TTKind::ThrowFar || FMath::Abs(Target->GetActorLocation().Z - Here.Z) > 170.0 || (!bSeen && Now - Me.LastSeenTime > TTKind::ThrowRemembers)
		|| !TTGlass::Sees(&Me, Here + Over, FVector(At.X, At.Y, (Here + Over).Z), FCollisionQueryParams(SCENE_QUERY_STAT(TTLob), false, &Me)))
	{
		return false;
	}
	if (bSeen && !Player->IsCrouching() && Target->GetVelocity().Size2D() > 300.0)
	{
		return false; // whoever runs is not hit
	}
	LobIn = static_cast<float>(TTKind::ThrowEvery(FTTProwlers::LevelNow(&Me))) * FMath::FRandRange(0.8f, 1.3f);
	bLobs = true;
	LobAt = Now + static_cast<float>(TTKind::ThrowRaise);
	LobTo = FVector(At.X, At.Y, Feet + (Player->IsCrouching() ? 100.0 : 40.0));
	Me.PlayAction(ETTAction::Strike, static_cast<float>(TTKind::ThrowRaise) + 0.3f);
	Me.Cry(TEXT("Fire"));
	if (ATTGameMode* GM = Far < 2500.0 ? ATTGameMode::Get(&Me) : nullptr)
	{
		GM->ShowMessage(TEXT("GRENADE - GET AWAY"), 1.6f, FLinearColor(1.f, 0.35f, 0.2f));
	}
	return true;
}

bool FTTKinds::Heal(float DeltaSeconds)
{
	const FVector Here = Me.GetActorLocation();
	ATTMazeMission* M = Me.Mission.Get();
	if (!M)
	{
		return false;
	}
	if ((SeekIn -= DeltaSeconds) <= 0.f)
	{
		SeekIn = 0.35f;
		const ATTRobber* Was = Patient.Get();
		float Least = 1.f;
		Patient = nullptr;
		for (const TWeakObjectPtr<ATTRobber>& Weak : M->GetRobbers())
		{
			ATTRobber* O = Weak.Get();
			if (!O || O == &Me || O->IsDead() || FVector::Dist2D(O->GetActorLocation(), Here) > TTKind::HealNear || FMath::Abs(O->GetActorLocation().Z - Here.Z) > 170.0)
			{
				continue;
			}
			const float Has = O->Health / O->MaxHealth, Share = Has - (O == Was ? 0.3f : 0.f);
			FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPatient), false, &Me);
			Params.AddIgnoredActor(O);
			// It stays with the one it has begun with until that one is whole.
			if (Has < (O == Was ? 1.f : static_cast<float>(TTKind::HealBelow)) && Share < Least && TTGlass::Sees(&Me, Here + FVector(0.0, 0.0, 30.0), O->GetActorLocation() + FVector(0.0, 0.0, 30.0), Params))
			{
				Least = Share;
				Patient = O;
			}
		}
	}
	ATTRobber* O = Patient.Get();
	if (!O || O->IsDead() || O->Health >= O->MaxHealth)
	{
		Patient = nullptr;
		return false;
	}
	Me.bWantsAimPose = false;
	Me.GetCharacterMovement()->bOrientRotationToMovement = true;
	if (FVector::Dist2D(O->GetActorLocation(), Here) > TTKind::HealStands)
	{
		Me.GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(760.0, Me.GetSpec().RunSpeed * Me.Skill.Speed));
		Me.MoveTowards(O->GetActorLocation(), DeltaSeconds);
		return true;
	}
	Me.FaceTowards(O->GetActorLocation(), DeltaSeconds);
	bHeals = true;
	O->Health = FMath::Min(O->MaxHealth, O->Health + static_cast<float>(TTKind::HealRate * O->Skill.Health) * DeltaSeconds);
	M->OnRobberHurt(O);
	if ((HumIn -= DeltaSeconds) <= 0.f)
	{
		HumIn = 1.4f;
		if (ATTEffects* FX = ATTEffects::Get(&Me))
		{
			FX->Play(TEXT("S_Beep"), Here, 0.5f, 1.3f);
		}
	}
	return true;
}

// ---- zombies -------------------------------------------------------------------------------------

bool FTTKinds::Scream(APawn* Target, float DeltaSeconds)
{
	const float Now = Me.Now();
	if (Now < ScreamUntil)
	{
		Me.FaceTowards(Target->GetActorLocation(), DeltaSeconds);
		return true;
	}
	if (!Me.bTargetVisible || Now < ScreamAt)
	{
		return false;
	}
	ScreamAt = Now + static_cast<float>(TTKind::ScreamEvery) * FMath::FRandRange(0.8f, 1.2f);
	ScreamUntil = Now + static_cast<float>(TTKind::ScreamSeconds);
	++Screams;
	const FVector Here = Me.GetActorLocation(), There = Target->GetActorLocation();
	if (ATTEffects* FX = ATTEffects::Get(&Me))
	{
		FX->Call(Me.GetVoice() + TEXT("Seen"), Here, 1.35f);
		FX->Play(TEXT("S_Siren"), Here, 0.35f, 1.9f, true);
	}
	for (TActorIterator<ATTRobber> It(Me.GetWorld()); It; ++It)
	{
		if (*It != &Me && It->IsZombie() && !It->IsDead() && FVector::Dist2D(It->GetActorLocation(), Here) < TTKind::ScreamHeard)
		{
			It->Inform(There);
		}
	}
	return true;
}

bool FTTKinds::Spit(APawn* Target, float DeltaSeconds)
{
	const ATTPlayerCharacter* Player = Cast<ATTPlayerCharacter>(Target);
	const FVector Here = Me.GetActorLocation(), There = Target->GetActorLocation();
	const double Far = FVector::Dist2D(Here, There);
	if (!Me.bTargetVisible || !Player || Player->IsDead() || Far < TTKind::SpitNear || Far > TTKind::SpitFar)
	{
		return false;
	}
	const bool bFaces = Me.FaceTowards(There, DeltaSeconds);
	if (bFaces && Me.Now() >= FMath::Max(Me.NextShotTime, SpitAt))
	{
		SpitAt = Me.Now() + static_cast<float>(TTKind::SpitEvery * Me.Skill.Cadence) * FMath::FRandRange(0.85f, 1.15f);
		++Spat;
		const FVector From = Here + (Me.GetActorForwardVector() * 35.0 + FVector(0.0, 0.0, 60.0)) * Me.GetActorScale3D().Z;
		ATTSpit::Launch(&Me, From, There + FVector(0.0, 0.0, Player->IsCrouching() ? 0.0 : 20.0), static_cast<float>(TTKind::SpitDamage * Me.Skill.Damage));
		if (ATTEffects* FX = ATTEffects::Get(&Me))
		{
			FX->Play(TEXT("S_Wet"), Here, 0.8f, 1.6f);
		}
	}
	return true;
}

void FTTKinds::Burst()
{
	const FVector Middle = Me.GetActorLocation();
	ATTGameMode* GM = ATTGameMode::Get(&Me);
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (ATTEffects* FX = ATTEffects::Get(&Me))
	{
		FX->Play(TEXT("S_Blast"), Middle, 0.45f, 1.35f);
		FX->Play(TEXT("S_Wet"), Middle, 1.f, 0.7f);
		for (int32 K = 0; K < 8; ++K)
		{
			FX->Smoke(Middle, FRotator(20.f, 45.f * K, 0.f).Vector() * 260.0, 90.f, 0.9f, 0.4f);
		}
	}
	const auto Reach = [&](const AActor* O, double Most) -> float
	{
		const double Damage = TTKind::BurstAt(Most, FVector::Dist(O->GetActorLocation(), Middle));
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTBurst), false, &Me);
		Params.AddIgnoredActor(O);
		return Damage > 0.0 && TTGlass::Sees(&Me, Middle, O->GetActorLocation(), Params) ? static_cast<float>(Damage) : 0.f;
	};
	// What happens to one of them may take others away.
	TArray<TPair<TWeakObjectPtr<ATTRobber>, float>> Reached;
	for (TActorIterator<ATTRobber> It(Me.GetWorld()); It; ++It)
	{
		if (const float Damage = *It != &Me && !It->IsDead() ? Reach(*It, TTKind::BurstOthers) : 0.f; Damage > 0.f)
		{
			Reached.Emplace(*It, Damage);
		}
	}
	AController* Mind = Me.GetWorld()->GetFirstPlayerController();
	for (const TPair<TWeakObjectPtr<ATTRobber>, float>& Pair : Reached)
	{
		if (ATTRobber* O = Pair.Key.Get())
		{
			UGameplayStatics::ApplyDamage(O, Pair.Value, Mind, nullptr, UDamageType::StaticClass());
		}
	}
	if (Player && !Player->IsDead() && !Player->IsInVehicle())
	{
		if (const float Damage = Reach(Player, TTKind::BurstPlayer * Me.Skill.Damage); Damage > 0.f)
		{
			UGameplayStatics::ApplyDamage(Player, Damage, Me.GetController(), &Me, UDamageType::StaticClass());
		}
	}
}
