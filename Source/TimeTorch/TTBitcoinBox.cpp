#include "TTBitcoinBox.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TTArt.h"
#include "TTGameMode.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTShared.h"

namespace
{
	constexpr float BeamFoot = 470.f; // above the walls, so it does not stand in the player's face
	constexpr float BeamHeight = 7000.f;
	constexpr float BeamWidth = 60.f;
	const FLinearColor OpenColor(1.f, 0.62f, 0.1f);
	const FLinearColor LockedColor(1.f, 0.08f, 0.04f);
	// Deeper than the light: in daylight a bright orange turns white.
	const FLinearColor OpenBeam(1.f, 0.3f, 0.01f);
	const FLinearColor LockedBeam(1.f, 0.03f, 0.01f);
}

ATTBitcoinBox::ATTBitcoinBox()
{
	PrimaryActorTick.bCanEverTick = true;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->InitSphereRadius(130.f);
	Trigger->SetCollisionObjectType(ECC_WorldDynamic);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);
	SetRootComponent(Trigger);

	Visual = CreateDefaultSubobject<USceneComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Trigger);

	Chest = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chest"));
	Chest->SetupAttachment(Visual);
	Chest->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Coin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Coin"));
	Coin->SetupAttachment(Visual);
	Coin->SetRelativeLocation(FVector(0.f, 0.f, 62.f));
	Coin->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Trigger);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	TT::SoftLight(Glow.Get(), 8.f, 12.f);
	Glow->SetAttenuationRadius(700.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.62f, 0.1f));
	Glow->SetCastShadows(false);

	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Trigger);
	Beam->SetRelativeLocation(FVector(0.f, 0.f, BeamFoot + BeamHeight * 0.5f));
	Beam->SetRelativeScale3D(FVector(BeamWidth / 100.f, BeamWidth / 100.f, BeamHeight / 100.f));
	Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beam->SetCastShadow(false);
}

void ATTBitcoinBox::BeginPlay()
{
	Super::BeginPlay();
	Chest->SetStaticMesh(TTArt::Mesh(TEXT("SM_Vault")));
	Coin->SetStaticMesh(TTArt::Mesh(TEXT("SM_Coin")));
	Beam->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TT::CylinderPath()));
	BeamMID = TTArt::Make(this, TEXT("M_Solid"), OpenBeam, {1.f, 0.f, 4.f});
	Beam->SetMaterial(0, BeamMID);
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ATTBitcoinBox::OnOverlap);
}

void ATTBitcoinBox::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bIsAvailable)
	{
		return;
	}
	Phase += DeltaSeconds;
	Visual->SetRelativeLocation(FVector(0.f, 0.f, 10.f * FMath::Sin(Phase * 2.f)));
	Visual->SetRelativeRotation(FRotator(0.f, Phase * 30.f, 0.f));
	Coin->SetRelativeRotation(FRotator(0.f, Phase * 110.f, 90.f));
	Glow->SetIntensity(6.f + 3.3f * FMath::Sin(Phase * 4.f));
}

void ATTBitcoinBox::SetLocked(bool bInLocked)
{
	Coin->SetVisibility(!bInLocked);
	Glow->SetLightColor(bInLocked ? LockedColor : OpenColor);
	if (BeamMID)
	{
		BeamMID->SetVectorParameterValue(TT::ColorParam(), bInLocked ? LockedBeam : OpenBeam);
	}
}

void ATTBitcoinBox::SetAvailable(bool bAvailable)
{
	bIsAvailable = bAvailable;
	SetActorHiddenInGame(!bAvailable);
	Trigger->SetGenerateOverlapEvents(bAvailable);
	Trigger->SetCollisionEnabled(bAvailable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	if (bAvailable)
	{
		// Somebody may be standing on the spot already.
		TArray<AActor*> Overlapping;
		GetOverlappingActors(Overlapping, ATTPlayerCharacter::StaticClass());
		for (AActor* A : Overlapping)
		{
			OnOverlap(Trigger, A, nullptr, 0, false, FHitResult());
		}
	}
}

void ATTBitcoinBox::OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ATTPlayerCharacter* Player = Cast<ATTPlayerCharacter>(OtherActor);
	if (!bIsAvailable || !Player || Player->IsDead() || Player->IsInVehicle())
	{
		return;
	}
	if (ATTGameMode* GM = ATTGameMode::Get(this))
	{
		if (GM->Mission)
		{
			GM->Mission->OnBoxTaken(Player);
		}
	}
}
