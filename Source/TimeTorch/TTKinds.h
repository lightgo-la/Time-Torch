#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTKindLogic.h"
#include "TTKinds.generated.h"

class ATTRobber;
class UStaticMeshComponent;

/** What a spitter spits: flies in a bow, bursts on whatever it meets. */
UCLASS()
class TIMETORCH_API ATTSpit : public AActor
{
	GENERATED_BODY()

public:
	ATTSpit();
	static ATTSpit* Launch(ATTRobber* By, const FVector& From, const FVector& To, float Damage);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Spit")
	TObjectPtr<UStaticMeshComponent> Body;

	TWeakObjectPtr<ATTRobber> Owner_;
	FVector Speed = FVector::ZeroVector;
	float Damage = 0.f, Age = 0.f;
};

/**
 * What the special kinds do (rules: TTKindLogic.h): sniper, grenadier, shield bearer and medic among the machines, screamer, spitter
 * and bloater among the zombies. The browser edition does the same in kinds.mjs.
 */
struct TIMETORCH_API FTTKinds
{
	explicit FTTKinds(ATTRobber& InMe) : Me(InMe) {}

	/** Its shield, its marks and its colours. */
	void Equip();
	/** Instead of the usual hunt. True while it is busy with that. */
	bool Act(APawn* Target, float DeltaSeconds);
	/** The sniper begins to aim instead of shooting. False: this shot may leave. */
	bool Aims(const FVector& At);
	/** So much of a hit from a direction (unit vector to where it comes from) gets through the shield. */
	float Through(float Damage, const FVector& From);
	bool HasShield() const { return Shield > 0.f; }
	float GetShield() const { return ShieldFull > 0.f ? Shield / ShieldFull : 0.f; }
	bool IsAiming() const { return bBeam; }
	/** The shot after the beam: it goes where the beam stood. */
	bool IsSure() const { return bShoots; }
	bool IsRepairing() const { return bHeals; }
	int32 GetThrown() const { return Thrown; }
	int32 GetSpat() const { return Spat; }
	int32 GetScreams() const { return Screams; }
	/** What is seen of it. */
	void Update(float DeltaSeconds);
	/** It went down: no more light, and a bloater bursts. */
	void Fall();

private:
	bool Beam(APawn* Target, float DeltaSeconds);
	bool Lob(APawn* Target, float DeltaSeconds);
	bool Heal(float DeltaSeconds);
	bool Scream(APawn* Target, float DeltaSeconds);
	bool Spit(APawn* Target, float DeltaSeconds);
	void Burst();
	FVector Eye() const;
	void ShowLine(const FVector& From, const FVector& To, float Wide, const FLinearColor& Color, float Power);
	UStaticMeshComponent* AddPart(const TCHAR* Path, const FVector& At, const FVector& Size, const FLinearColor& Color, float Power);

	ATTRobber& Me;
	TWeakObjectPtr<UStaticMeshComponent> Line;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Plates;
	// sniper
	bool bBeam = false, bShoots = false;
	FVector BeamAt = FVector::ZeroVector;
	float BeamUntil = 0.f;
	// grenadier
	bool bLobs = false;
	FVector LobTo = FVector::ZeroVector;
	float LobAt = 0.f, LobIn = -1.f;
	int32 Thrown = 0;
	// shield
	float Shield = 0.f, ShieldFull = 0.f, StruckAt = -9.f;
	// medic
	TWeakObjectPtr<ATTRobber> Patient;
	float SeekIn = 0.f, HumIn = 0.f;
	bool bHeals = false;
	// zombies
	float ScreamUntil = 0.f, ScreamAt = 0.f, SpitAt = 0.f;
	int32 Spat = 0, Screams = 0;
};
