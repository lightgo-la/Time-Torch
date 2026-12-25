#include "TTPickup.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TTArt.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTShared.h"

namespace
{
	FLinearColor PickupColor(ETTPickupKind Kind, TTWeapons::Weapon Weapon)
	{
		if (Kind == ETTPickupKind::Health)
		{
			return FLinearColor(0.85f, 0.08f, 0.08f);
		}
		if (Kind == ETTPickupKind::Key)
		{
			return FLinearColor(0.1f, 0.75f, 1.f);
		}
		if (Kind == ETTPickupKind::Piece)
		{
			return FLinearColor(1.f, 0.62f, 0.1f);
		}
		switch (Weapon)
		{
		case TTWeapons::Weapon::SMG: return FLinearColor(0.1f, 0.35f, 0.9f);
		case TTWeapons::Weapon::Shotgun: return FLinearColor(0.9f, 0.45f, 0.05f);
		case TTWeapons::Weapon::Rifle: return FLinearColor(0.2f, 0.6f, 0.15f);
		default: return FLinearColor(0.55f, 0.55f, 0.55f);
		}
	}
}

ATTPickup::ATTPickup()
{
	PrimaryActorTick.bCanEverTick = true;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(85.f);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	SetRootComponent(Trigger);

	Crate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crate"));
	Crate->SetupAttachment(Trigger);
	Crate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Trigger);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	Glow->SetIntensity(1500.f);
	Glow->SetAttenuationRadius(300.f);
	Glow->SetCastShadows(false);
}

ATTPickup* ATTPickup::SpawnPickup(UWorld* World, const FVector& Location, ETTPickupKind InKind, TTWeapons::Weapon InWeapon, int32 InAmount, float LifeSeconds)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATTPickup* P = World->SpawnActor<ATTPickup>(ATTPickup::StaticClass(), Location, FRotator::ZeroRotator, Params);
	if (!P)
	{
		return nullptr;
	}
	P->Kind = InKind;
	P->Weapon = InWeapon;
	P->Amount = InAmount;
	P->BaseLocation = Location;
	if (LifeSeconds > 0.f)
	{
		P->SetLifeSpan(LifeSeconds);
	}
	const FLinearColor Color = PickupColor(InKind, InWeapon);
	static const TCHAR* Meshes[] = {TEXT("SM_AmmoCase"), TEXT("SM_MedKit"), TEXT("SM_KeyCard"), TEXT("SM_CoinPiece")};
	P->Crate->SetStaticMesh(TTArt::Mesh(Meshes[static_cast<int32>(InKind)]));
	P->Glow->SetLightColor(Color);
	if (P->IsToken())
	{
		// Things the player looks for can be seen from the end of a corridor.
		P->Glow->SetIntensity(5000.f);
		P->Glow->SetAttenuationRadius(650.f);
		P->Crate->SetRelativeScale3D(FVector(1.5f));
	}
	P->Trigger->OnComponentBeginOverlap.AddDynamic(P, &ATTPickup::OnOverlap);

	// The player may already be standing on it.
	TArray<AActor*> Overlapping;
	P->GetOverlappingActors(Overlapping, ATTPlayerCharacter::StaticClass());
	for (AActor* A : Overlapping)
	{
		P->TryCollect(A);
	}
	return P;
}

void ATTPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Phase += DeltaSeconds;
	Crate->SetRelativeLocation(FVector(0.f, 0.f, 15.f * FMath::Sin(Phase * 2.5f)));
	Crate->SetRelativeRotation(FRotator(0.f, Phase * 90.f, 0.f));
	// Who stood on it with full health may need it now.
	RetryIn -= DeltaSeconds;
	if (Kind == ETTPickupKind::Health && RetryIn <= 0.f)
	{
		RetryIn = 0.25f;
		TArray<AActor*> Near;
		Trigger->GetOverlappingActors(Near, ATTPlayerCharacter::StaticClass());
		for (AActor* A : Near)
		{
			TryCollect(A);
		}
	}
}

void ATTPickup::OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	TryCollect(OtherActor);
}

void ATTPickup::TryCollect(AActor* OtherActor)
{
	ATTPlayerCharacter* Player = Cast<ATTPlayerCharacter>(OtherActor);
	if (!Player || Player->IsDead() || Player->IsInVehicle() || IsActorBeingDestroyed())
	{
		return;
	}
	if (IsToken())
	{
		Trigger->SetGenerateOverlapEvents(false);
		Destroy();
		if (ATTGameMode* GM = ATTGameMode::Get(this))
		{
			GM->Mission->OnTokenTaken(Player, GetActorLocation());
		}
		return;
	}
	const bool bUsed = Kind == ETTPickupKind::Health ? Player->Heal(static_cast<float>(Amount)) : Player->GiveAmmo(Weapon, Amount);
	if (bUsed)
	{
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			FX->Play2D(TEXT("S_Pickup"), 0.7f);
		}
		Destroy();
	}
}
