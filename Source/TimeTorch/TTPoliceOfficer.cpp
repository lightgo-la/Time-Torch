#include "TTPoliceOfficer.h"
#include "TTBreach.h"
#include "TTGlass.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "TTCallLogic.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTPlayerCharacter.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTVehicle.h"
#include "TTWantedSystem.h"

ATTPoliceOfficer::ATTPoliceOfficer()
{
	MaxHealth = 120.f;
	WalkSpeed = 160.f;
	RunSpeed = 540.f;
	ShirtColor = FLinearColor(0.04f, 0.08f, 0.25f);
	PantsColor = FLinearColor(0.02f, 0.03f, 0.08f);
	GunLook = ETTGunLook::Pistol;
	ShortSleeves = 1.f;
}

FString ATTPoliceOfficer::CallOf(const FString& Moment) const { return UTF8_TO_TCHAR(TTCalls::BySex(TCHAR_TO_UTF8(*(TEXT("P_") + Moment)), IsWoman()).c_str()); }

void ATTPoliceOfficer::BeginPlay()
{
	// Hair that fits under the cap.
	BodyType = FMath::FRand() < 0.4f ? 1 : 0;
	HeadName = IsWoman() ? TEXT("F2") : TEXT("M2");
	Super::BeginPlay();
	SetCap(FLinearColor(0.015f, 0.025f, 0.09f));
}

void ATTPoliceOfficer::JoinHeist(ATTHeistQuest* InHeist)
{
	Heist = InHeist;
	if (!InHeist && !bEngaged && !bDead)
	{
		bWantsAimPose = false;
		ResumeWalkingNearby();
	}
}

float ATTPoliceOfficer::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// A stray bullet of the player who helps does not hit the officers, also right after the last machine is out.
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const bool bHelps = Heist.IsValid() || (GM && GM->Heist && GM->Heist->Excuses(TTLogic::Crime::CopAssault, GetActorLocation()));
	if (bHelps && !bEngaged && DamageCauser && DamageCauser->IsA<ATTPlayerCharacter>())
	{
		return 0.f;
	}
	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void ATTPoliceOfficer::SetEngaged(bool bInEngaged)
{
	if (bEngaged == bInEngaged || bDead)
	{
		return;
	}
	bEngaged = bInEngaged;
	if (bEngaged)
	{
		GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
	}
	else
	{
		bWantsAimPose = false;
		ResumeWalkingNearby();
	}
}

void ATTPoliceOfficer::Panic(const FVector& Source, float Seconds)
{
	if (const ATTEffects* FX = ATTEffects::Get(this); FX && !bDead && !IsDown() && FX->HasJustBurst(GetActorLocation()) && FMath::RandBool())
	{
		Shout(TEXT("Boom"));
	}
	// Police never flee; gunfire nearby only makes them alert if there is a wanted level.
	ATTGameMode* GM = ATTGameMode::Get(this);
	if (GM && GM->Wanted && GM->Wanted->GetWantedLevel() > 0)
	{
		SetEngaged(true);
	}
}

bool ATTPoliceOfficer::CanSee(const AActor* Target, float MaxDistance) const
{
	if (!Target || bDead || IsDown())
	{
		return false;
	}
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 60.f);
	const FVector Aim = Target->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	if (FVector::DistSquared(Eye, Aim) > FMath::Square(MaxDistance))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCopSight), false, this);
	Params.AddIgnoredActor(Target);
	return TTGlass::Sees(this, Eye, Aim, Params);
}

void ATTPoliceOfficer::Tick(float DeltaSeconds)
{
	if ((bEngaged || Heist.IsValid()) && !bDead)
	{
		// Skip the pedestrian behaviour but keep the body animation from ATTHumanBase.
		ATTHumanBase::Tick(DeltaSeconds);
		if (!IsDown())
		{
			if (bEngaged)
			{
				TickChase(DeltaSeconds);
			}
			else
			{
				TickHeist(DeltaSeconds);
			}
		}
		return;
	}
	Super::Tick(DeltaSeconds);
}

void ATTPoliceOfficer::TickHeist(float DeltaSeconds)
{
	ATTRobber* Target = nullptr;
	float Least = 1e9f;
	for (const TWeakObjectPtr<ATTRobber>& M : Heist->GetMachines())
	{
		const float Distance = M.IsValid() && !M->IsDead() ? static_cast<float>(FVector::Dist2D(M->GetActorLocation(), GetActorLocation())) : 1e9f;
		if (Distance < Least)
		{
			Least = Distance;
			Target = M.Get();
		}
	}
	bWantsAimPose = Target != nullptr;
	if (!Target)
	{
		return;
	}
	const FVector To = Target->GetActorLocation() - GetActorLocation();
	AimPitch = static_cast<float>(To.Rotation().Pitch);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.GetSafeNormal2D().Rotation(), DeltaSeconds, 10.f));
	const float Now = GetWorld()->GetTimeSeconds();
	if (Heist->IsFiring() && Now >= NextShotTime)
	{
		NextShotTime = Now + FMath::FRandRange(0.8f, 1.4f);
		ShootAt(Target, static_cast<float>(TTQuest::OfficerAccuracy));
	}
}

void ATTPoliceOfficer::TickChase(float DeltaSeconds)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	APawn* Target = GM ? GM->GetPlayerPawn() : nullptr;
	const int32 Level = (GM && GM->Wanted) ? GM->Wanted->GetWantedLevel() : 0;
	if (!Target || Level <= 0 || GM->IsPlayerRespawning())
	{
		SetEngaged(false);
		return;
	}

	const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	const bool bMayShoot = TTLogic::PoliceMayShoot(Level);
	const bool bSees = CanSee(Target, ShootRange);
	bWantsAimPose = bMayShoot && bSees;
	if (bSees)
	{
		Shout(TEXT("Halt"));
	}
	AimPitch = static_cast<float>((Target->GetActorLocation() - GetActorLocation()).Rotation().Pitch);

	if (bMayShoot && bSees && Dist < ShootRange)
	{
		// Stand and shoot, turning to face the target.
		const FVector To = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, 10.f));
		if (Dist > 900.f)
		{
			MoveTowards(Target->GetActorLocation(), DeltaSeconds);
		}
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now >= NextShotTime)
		{
			NextShotTime = Now + FMath::FRandRange(0.7f, 1.2f);
			ShootAt(Target, HitChance);
		}
		return;
	}

	// Close in (to arrest at level 1, or to get a line of sight).
	const float Keep = bMayShoot ? 600.f : 110.f;
	if (Dist > Keep)
	{
		MoveTowards(Target->GetActorLocation(), DeltaSeconds);
	}
}

void ATTPoliceOfficer::ShootAt(APawn* Target, float Accuracy)
{
	UWorld* World = GetWorld();
	// Rules use a fixed point in front of the chest; the tracer starts at the barrel.
	const FVector Muzzle = GetActorLocation() + GetActorForwardVector() * 55.f + FVector(0.f, 0.f, 40.f);
	FVector AimPoint = Target->GetActorLocation() + FVector(0.f, 0.f, 25.f);
	const bool bLucky = FMath::FRand() < Accuracy;
	FVector Dir = (AimPoint - Muzzle).GetSafeNormal();
	if (!bLucky)
	{
		Dir = FMath::VRandCone(Dir, FMath::DegreesToRadians(6.f));
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTCopShot), false, this);
	FHitResult Hit;
	const FVector End = Muzzle + Dir * (ShootRange + 300.f);
	const bool bHit = TTGlass::Shot(this, Hit, Muzzle, End, Params);
	ShowShot();
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Tracer(GetMuzzleLocation(), bHit ? FVector(Hit.ImpactPoint) : End, FLinearColor(0.6f, 0.8f, 3.f));
		FX->Play(TEXT("S_Pistol"), Muzzle, 0.7f, 0.94f);
		if (FMath::FRand() < 0.25f)
		{
			Shout(TEXT("Fire"));
		}
		if (bHit)
		{
			FX->Hit(Hit);
		}
	}
	if (ATTBreach* Breach = bHit ? ATTBreach::Get(this) : nullptr)
	{
		Breach->Struck(Hit, Dir, TTWeapons::Weapon::Pistol, ShotDamage, TTBreach::Others);
	}
	// At a robbery only the machines are hurt.
	if (bHit && Hit.GetActor() && (bEngaged || Hit.GetActor()->IsA<ATTRobber>()))
	{
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), ShotDamage, Dir, Hit, GetController(), this, UDamageType::StaticClass());
	}
}
