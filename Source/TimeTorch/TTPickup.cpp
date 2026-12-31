#include "TTPickup.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TTArt.h"
#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "Kismet/GameplayStatics.h"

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
		if (Kind == ETTPickupKind::Cash)
		{
			return FLinearColor(0.25f, 0.9f, 0.35f);
		}
		if (Kind == ETTPickupKind::Good)
		{
			return FLinearColor(0.95f, 0.62f, 0.2f);
		}
		switch (Weapon)
		{
		case TTWeapons::Weapon::SMG: return FLinearColor(0.1f, 0.35f, 0.9f);
		case TTWeapons::Weapon::Shotgun: return FLinearColor(0.9f, 0.45f, 0.05f);
		case TTWeapons::Weapon::Rifle: return FLinearColor(0.2f, 0.6f, 0.15f);
		case TTWeapons::Weapon::Grenade: return FLinearColor(0.62f, 0.62f, 0.08f);
		case TTWeapons::Weapon::Bazooka: return FLinearColor(0.9f, 0.1f, 0.05f);
		case TTWeapons::Weapon::Sniper: return FLinearColor(0.42f, 0.1f, 0.75f);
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
	TT::SoftLight(Glow.Get(), 5.f, 7.f);
	Glow->SetAttenuationRadius(300.f);
	Glow->SetCastShadows(false);
	// A match has hundreds of them.
	Glow->MaxDrawDistance = 7000.f;
	Glow->MaxDistanceFadeRange = 1500.f;
}

ATTPickup* ATTPickup::SpawnPickup(UWorld* World, const FVector& Location, ETTPickupKind InKind, TTWeapons::Weapon InWeapon, int32 InAmount, float LifeSeconds, int32 InItem, bool bPutDown)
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
	P->Item = InItem;
	P->bWaitsForDistance = bPutDown;
	P->BaseLocation = Location;
	if (LifeSeconds > 0.f)
	{
		P->SetLifeSpan(LifeSeconds);
	}
	const FLinearColor Color = PickupColor(InKind, InWeapon);
	static const TCHAR* Meshes[] = {TEXT("SM_AmmoCase"), TEXT("SM_MedKit"), TEXT("SM_KeyCard"), TEXT("SM_CoinPiece"), nullptr, TEXT("SM_Cash")};
	P->Crate->SetStaticMesh(TTArt::Mesh(InKind == ETTPickupKind::Good ? *(TEXT("SM_") + FString(UTF8_TO_TCHAR(TTBag::SpecOf(static_cast<TTBag::Good>(InItem)).Shape))) : Meshes[static_cast<int32>(InKind)]));
	P->Glow->SetLightColor(Color);
	if (P->IsToken())
	{
		// Things the player looks for can be seen from the end of a corridor.
		TT::SoftLight(P->Glow.Get(), 7.f, 10.f);
		P->Glow->SetAttenuationRadius(650.f);
		P->Crate->SetRelativeScale3D(FVector(1.5f));
	}
	P->Trigger->OnComponentBeginOverlap.AddDynamic(P, &ATTPickup::OnOverlap);
	P->CollectAtOnce();
	return P;
}

ATTPickup* ATTPickup::SpawnGood(UWorld* World, const FVector& Location, TTBag::Good Good, float LifeSeconds, bool bPutDown)
{
	const bool bKit = Good == TTBag::Good::Kit;
	return SpawnPickup(World, Location, bKit ? ETTPickupKind::Health : ETTPickupKind::Good, TTWeapons::Weapon::Pistol, TTBag::SpecOf(Good).Amount, LifeSeconds, static_cast<int32>(Good), bPutDown);
}

void ATTPickup::LiesIndoors()
{
	Glow->SetAttenuationRadius(200.f);
	TT::SoftLight(Glow.Get(), Glow->Intensity, 4.f);
	Glow->MaxDrawDistance = 3500.f;
	Glow->MaxDistanceFadeRange = 800.f;
	Glow->MarkRenderStateDirty();
}

/** The player may already be standing on it. */
void ATTPickup::CollectAtOnce()
{
	TArray<AActor*> Overlapping;
	GetOverlappingActors(Overlapping, ATTPlayerCharacter::StaticClass());
	for (AActor* A : Overlapping)
	{
		TryCollect(A);
	}
}

ATTPickup* ATTPickup::SpawnClothes(UWorld* World, const FVector& Location, int32 InItem, float LifeSeconds, bool bPutDown)
{
	if (!World || InItem < 0 || InItem >= TTWardrobe::ItemCount)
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
	P->Kind = ETTPickupKind::Clothes;
	P->Item = InItem;
	P->BaseLocation = Location;
	P->bWaitsForDistance = bPutDown;
	if (LifeSeconds > 0.f)
	{
		P->SetLifeSpan(LifeSeconds);
	}
	const TTWardrobe::Place Where = TTWardrobe::PlaceOf(InItem);
	const TTWardrobe::Choice& C = TTWardrobe::Choices(Where.Slot)[Where.Choice];
	if (UStaticMesh* Shape = TTArt::Mesh(*(TEXT("SM_Wear_") + FString(UTF8_TO_TCHAR(C.Shape)))))
	{
		P->Crate->SetStaticMesh(Shape);
		TTArt::Tint(P->Crate, 0, FLinearColor(C.R, C.G, C.B));
		const FBoxSphereBounds Size = Shape->GetBounds();
		const float Scale = FMath::Clamp(26.f / FMath::Max(1.f, static_cast<float>(Size.BoxExtent.GetMax())), 0.8f, 2.2f); // glasses are small
		P->Crate->SetRelativeScale3D(FVector(Scale));
		P->Middle = Size.Origin * Scale;
	}
	P->Glow->SetLightColor(FLinearColor(0.85f, 0.35f, 1.f));
	TT::SoftLight(P->Glow.Get(), 6.f, 8.f);
	P->Glow->SetAttenuationRadius(420.f);
	P->Trigger->OnComponentBeginOverlap.AddDynamic(P, &ATTPickup::OnOverlap);
	P->CollectAtOnce();
	return P;
}

void ATTPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Phase += DeltaSeconds;
	const FRotator Turn(0.f, Phase * 90.f, 0.f);
	Crate->SetRelativeLocation(FVector(0.f, 0.f, 15.f * FMath::Sin(Phase * 2.5f)) - Turn.RotateVector(Middle));
	Crate->SetRelativeRotation(Turn);
	if (bWaitsForDistance)
	{
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		bWaitsForDistance = Pawn && FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) < 220.0;
	}
	// Who stood on it with a full bag may have room now, or need it.
	RetryIn -= DeltaSeconds;
	if ((Kind == ETTPickupKind::Health || Kind == ETTPickupKind::Good) && RetryIn <= 0.f)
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
	if (Kind == ETTPickupKind::Clothes)
	{
		const ATTGameMode* GM = ATTGameMode::Get(this);
		if (!bWaitsForDistance && GM && GM->Story)
		{
			Trigger->SetGenerateOverlapEvents(false);
			Destroy();
			GM->Story->PutOn(Item);
			GM->Story->Note(&TTLesson::Deeds::Taken);
		}
		return;
	}
	if (Kind == ETTPickupKind::Cash)
	{
		Trigger->SetGenerateOverlapEvents(false);
		Destroy();
		if (ATTFolk* Folk = ATTFolk::Get(this))
		{
			Folk->Earn(Amount);
		}
		NoteTaken();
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
	bool bTaken = false;
	if (Kind == ETTPickupKind::Health || Kind == ETTPickupKind::Good)
	{
		ATTGameMode* GM = ATTGameMode::Get(this);
		if (bWaitsForDistance || !GM || !GM->Story)
		{
			return;
		}
		NoteTaken(); // walked over it, that is enough to learn it; before the message about the bag
		bTaken = GM->Bag.Take(Kind == ETTPickupKind::Health ? TTBag::Good::Kit : static_cast<TTBag::Good>(Item), static_cast<float>(Amount)) != TTBag::Take::Leave;
	}
	else
	{
		bTaken = Player->GiveAmmo(Weapon, Amount);
		NoteTaken();
	}
	if (bTaken)
	{
		if (ATTEffects* FX = ATTEffects::Get(this))
		{
			FX->Play2D(TEXT("S_Pickup"), 0.7f);
		}
		Destroy();
	}
}

void ATTPickup::NoteTaken() const
{
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->Note(&TTLesson::Deeds::Taken);
	}
}
