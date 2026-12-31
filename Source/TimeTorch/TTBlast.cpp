#include "TTBlast.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TTArt.h"
#include "TTBreach.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTGlass.h"
#include "TTHouses.h"
#include "TTHumanBase.h"
#include "TTPlayerCharacter.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTVehicle.h"

namespace
{
	constexpr double LongestStep = 1.0 / 60.0;
	/** Windows closer than this to a blast lose their glass. */
	constexpr double GlassReach = 500.0;

	TTBlast::Vec3 ToVec3(const FVector& V) { return {V.X, V.Y, V.Z}; }
	FVector ToWorld(const TTBlast::Vec3& V) { return FVector(V.X, V.Y, V.Z); }
}

ATTBlast::ATTBlast()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	SetRootComponent(Body);
}

ATTBlast* ATTBlast::Spawn(UWorld* World, TTWeapons::Weapon Weapon, const FVector& From, const FVector& Aim)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATTBlast* B = World->SpawnActor<ATTBlast>(ATTBlast::StaticClass(), From, Aim.Rotation(), Params);
	if (B)
	{
		B->Weapon = Weapon;
		B->Flying = TTBlast::Launch(Weapon, ToVec3(From), ToVec3(Aim));
		B->Body->SetStaticMesh(TTArt::Mesh(Weapon == TTWeapons::Weapon::Bazooka ? TEXT("SM_Rocket") : TEXT("SM_Grenade")));
	}
	return B;
}

ATTBlast* ATTBlast::Launch(ATTPlayerCharacter* By, TTWeapons::Weapon Weapon, const FVector& From, const FVector& Aim)
{
	ATTBlast* B = Spawn(By->GetWorld(), Weapon, From, Aim);
	if (B)
	{
		B->Owner_ = By;
	}
	return B;
}

ATTBlast* ATTBlast::LaunchFor(ATTHumanBase* By, TTWeapons::Weapon Weapon, const FVector& From, const FVector& Aim, double Share, double Strength)
{
	ATTBlast* B = Spawn(By->GetWorld(), Weapon, From, Aim);
	if (B)
	{
		B->Foe = By;
		B->bOfFoe = true;
		B->FoeShare = Share;
		B->Flying.Speed = {B->Flying.Speed.X * Strength, B->Flying.Speed.Y * Strength, B->Flying.Speed.Z * Strength};
	}
	return B;
}

void ATTBlast::Knock(const UObject* WorldContext, TTBlast::Flight& F, const TTBlast::Kind& K, const FVector& Normal, bool bQuiet)
{
	const double Hard = -FVector::DotProduct(ToWorld(F.Speed), Normal);
	TTBlast::Bounce(F, K, ToVec3(Normal));
	if (ATTEffects* FX = !bQuiet && Hard > 140.0 ? ATTEffects::Get(WorldContext) : nullptr)
	{
		FX->Knock(ToWorld(F.At), static_cast<float>(FMath::Min(1.0, Hard / 900.0)));
	}
}

bool ATTBlast::Move(const UObject* WorldContext, TTBlast::Flight& F, TTWeapons::Weapon Weapon, double Dt, const FCollisionQueryParams& Params, bool bQuiet)
{
	const TTBlast::Kind& K = TTBlast::Of(Weapon);
	const FVector From = ToWorld(F.At), Way = ToWorld(TTBlast::Step(F, K, Dt)) - From;
	const double Long = Way.Size();
	FHitResult Hit;
	if (Long > 1.0e-4)
	{
		const FVector Dir = Way / Long, End = From + Dir * (Long + K.Body);
		TArray<TTGlass::FPane> Panes;
		const bool bHit = TTGlass::Trace(WorldContext, Hit, From, End, bQuiet ? TT::StaticObjects() : TT::ShotObjects(), Params, &Panes);
		double Far = bHit ? FMath::Max(0.0, FVector::Dist(From, Hit.ImpactPoint) - K.Body) : Long;
		if (!Panes.IsEmpty())
		{
			// Never stops inside the wall: to everything else it is solid there.
			Far = FMath::Max(Far, FVector::Dist(From, Panes.Last().Beyond));
			if (ATTHouses* Houses = bQuiet ? nullptr : ATTHouses::Get(WorldContext))
			{
				Houses->Shatter(Panes);
			}
			// A rocket takes the wall around the window with it.
			if (ATTBreach* Breach = bQuiet || !K.bOnTouch ? nullptr : ATTBreach::Get(WorldContext))
			{
				for (const TTGlass::FPane& Pane : Panes)
				{
					Breach->Blast(Weapon, Pane.At, TTBreach::Pane);
				}
			}
		}
		F.At = ToVec3(From + Dir * Far);
		if (bHit)
		{
			if (K.bOnTouch)
			{
				return true;
			}
			Knock(WorldContext, F, K, Hit.bStartPenetrating ? FVector::UpVector : FVector(Hit.ImpactNormal), bQuiet);
		}
	}
	// What lies below: at a flat angle the ray along the way does not meet it before the middle is in the ground.
	const FVector At = ToWorld(F.At);
	if (WorldContext->GetWorld()->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, 15.0), At - FVector(0.0, 0.0, K.Body), TT::StaticObjects(), Params) && !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.5)
	{
		F.At.Z = Hit.ImpactPoint.Z + K.Body;
		if (K.bOnTouch)
		{
			return true;
		}
		if (F.Speed.Z < 0.0)
		{
			Knock(WorldContext, F, K, Hit.ImpactNormal, bQuiet);
		}
	}
	return false;
}

void ATTBlast::FindWay(const ATTPlayerCharacter* By, const FVector& From, const FVector& Aim, TArray<FVector>& Out)
{
	Out.Reset();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTThrow), false, By);
	TTBlast::Flight F = TTBlast::Launch(TTWeapons::Weapon::Grenade, ToVec3(From), ToVec3(Aim));
	while (F.Age < 1.5 && Out.Num() < 45)
	{
		Move(By, F, TTWeapons::Weapon::Grenade, 1.0 / 30.0, Params, true);
		Out.Add(ToWorld(F.At));
		if (ToWorld(F.Speed).SizeSquared() < FMath::Square(100.0))
		{
			break;
		}
	}
}

void ATTBlast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const TTBlast::Kind& K = TTBlast::Of(Weapon);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTBlast), false, this);
	if (const ATTPlayerCharacter* By = Owner_.Get())
	{
		Params.AddIgnoredActor(By);
	}
	if (const ATTHumanBase* By = Foe.Get())
	{
		Params.AddIgnoredActor(By);
	}
	const int32 Parts = FMath::Max(1, FMath::CeilToInt32(DeltaSeconds / LongestStep));
	for (int32 Part = 0; Part < Parts; ++Part)
	{
		if (Move(this, Flying, Weapon, DeltaSeconds / Parts, Params, false) || Flying.Age >= K.Fuse)
		{
			SetActorLocation(ToWorld(Flying.At));
			Burst();
			Destroy();
			return;
		}
	}
	const FVector At = ToWorld(Flying.At), Speed = ToWorld(Flying.Speed);
	Turned += static_cast<float>(Speed.Size()) * DeltaSeconds * 0.55f;
	SetActorLocationAndRotation(At, K.bOnTouch ? Speed.Rotation() : FRotator(-Turned, Speed.Rotation().Yaw, 20.f));
	if (ATTEffects* FX = K.bOnTouch ? ATTEffects::Get(this) : nullptr)
	{
		FX->Trail(At - Speed.GetSafeNormal() * 40.0, -Speed.GetSafeNormal());
	}
	if (At.Z < -3000.0)
	{
		Destroy();
	}
}

void ATTBlast::Burst()
{
	const FVector Middle = GetActorLocation(), Eye = Middle + FVector(0.0, 0.0, 25.0); // a little above the floor it lies on
	ATTPlayerCharacter* By = Owner_.Get();
	AController* Mind = By ? By->GetOwningPlayerController() : Foe.IsValid() ? Foe->GetController() : nullptr;
	const TTBlast::Kind& K = TTBlast::Of(Weapon);
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Blast(Middle, static_cast<float>(K.Radius));
	}
	if (ATTHouses* Houses = ATTHouses::Get(this))
	{
		Houses->ShatterAround(Middle, GlassReach);
	}
	const auto Hurt = [&](AActor* Who, double Damage)
	{
		FHitResult Hit;
		Hit.ImpactPoint = Hit.Location = Who->GetActorLocation();
		const FVector Dir = (Who->GetActorLocation() - Middle).GetSafeNormal();
		Hit.ImpactNormal = -Dir;
		// The cause is the player, as for a bullet, but it comes from here.
		UGameplayStatics::ApplyPointDamage(Who, static_cast<float>(Damage), Dir, Hit, Mind, By ? static_cast<AActor*>(By) : Foe.IsValid() ? static_cast<AActor*>(Foe.Get()) : this, UDamageType::StaticClass());
	};
	TArray<TPair<TWeakObjectPtr<AActor>, double>> Reached;
	for (TActorIterator<ATTHumanBase> It(GetWorld()); It; ++It)
	{
		const bool bPlayer = It->IsA<ATTPlayerCharacter>();
		if (It->IsDead() || It->IsDown() || (bPlayer && CastChecked<ATTPlayerCharacter>(*It)->IsInVehicle()) || (bOfFoe && It->IsA<ATTRobber>()))
		{
			continue;
		}
		const UCapsuleComponent* Capsule = It->GetCapsuleComponent();
		const FVector At = It->GetActorLocation();
		const double Half = Capsule->GetScaledCapsuleHalfHeight(), Low = At.Z - Half;
		const FVector Off(At.X - Middle.X, At.Y - Middle.Y, FMath::Max3(0.0, Low - Middle.Z, Middle.Z - Low - 2.0 * Half));
		const double Damage = TTBlast::DamageAt(Weapon, FMath::Max(0.0, Off.Size() - Capsule->GetScaledCapsuleRadius()));
		if (Damage <= 0.0)
		{
			continue;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTBlastSight), false, this);
		for (const double Share : {0.6, 0.25, 0.92})
		{
			if (TTGlass::Sees(this, Eye, FVector(At.X, At.Y, Low + 2.0 * Half * Share), Params))
			{
				Reached.Emplace(*It, Damage * (!bPlayer ? 1.0 : bOfFoe ? FoeShare : TTBlast::Own));
				break;
			}
		}
	}
	for (TActorIterator<ATTVehicle> It(GetWorld()); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		const double Damage = TTBlast::DamageAt(Weapon, FMath::Max(0.0, FVector(It->DistanceTo(Middle), 0.0, FMath::Abs(At.Z - Middle.Z)).Size() - 35.0));
		if (Damage > 0.0 && TTGlass::Sees(this, Eye, At + FVector(0.0, 0.0, 60.0), FCollisionQueryParams(SCENE_QUERY_STAT(TTBlastSight), false, *It)))
		{
			Reached.Emplace(*It, Damage * (!It->HasPlayerDriver() ? 1.6 : bOfFoe ? FoeShare : TTBlast::Own));
			if (UPrimitiveComponent* Iron = Cast<UPrimitiveComponent>(It->GetRootComponent()); Iron && Iron->IsSimulatingPhysics())
			{
				const double Share = Damage / TTWeapons::Spec(Weapon).Damage;
				Iron->AddImpulse(((At - Middle).GetSafeNormal2D() * 380.0 + FVector(0.0, 0.0, 260.0)) * Share / FMath::Max(1.0, It->GetKind().Weight), NAME_None, true);
			}
		}
	}
	// What happens to one of them may take others away.
	for (const TPair<TWeakObjectPtr<AActor>, double>& Pair : Reached)
	{
		if (AActor* Who = Pair.Key.Get())
		{
			Hurt(Who, Pair.Value);
		}
	}
	// Last, so that walls have protected who was behind them.
	if (ATTBreach* Breach = ATTBreach::Get(this))
	{
		const int32 Fell = Breach->Blast(Weapon, Middle);
		if (const ATTGameMode* GM = By ? ATTGameMode::Get(this) : nullptr; GM && GM->Story)
		{
			GM->Story->Count(TTFeat::Count::Walls, Fell);
		}
	}
	if (By)
	{
		By->Loud(Middle, static_cast<float>(TTBlast::Noise));
	}
}
