#pragma once

#include "CoreMinimal.h"
#include "TTCoreLogic.h"
#include "TTFolkLogic.h"
#include "TTHumanBase.h"
#include "TTPedestrian.generated.h"

UENUM(BlueprintType)
enum class ETTPedState : uint8
{
	Walk,
	Idle,
	Flee,
	Dead,
};

/** Civilian that walks around its block's sidewalk and runs away from danger. */
UCLASS()
class TIMETORCH_API ATTPedestrian : public ATTHumanBase
{
	GENERATED_BODY()

public:
	/** In explorer mode nobody gets hurt: people run away instead. */
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	ATTPedestrian();

	virtual void Tick(float DeltaSeconds) override;
	virtual void Die(AController* Killer) override;

	/** Starts walking around block (BI, BJ) from the given corner. */
	void InitWalk(int32 BlockI, int32 BlockJ, int32 StartCorner, bool bClockwise);

	/** Run away from Source for a while. */
	virtual void Panic(const FVector& Source, float Seconds = 8.f);

	ETTPedState GetState() const { return State; }

	/** A jogger, a tourist, a courier...: their clothes and their pace. */
	void Become(TTFolk::Role InJob, const TTFolk::Dress& Look);
	TTFolk::Role GetJob() const { return Job; }
	bool IsWoman() const { return BodyType == 1; }
	/** Stops and turns to the player. */
	void TalkTo(float Seconds) { TalkLeft = Seconds; }
	bool IsTalking() const { return TalkLeft > 0.f; }
	/** The mouth moves so long. */
	void Speaks(float Seconds);

protected:
	virtual void OnDamaged(float Amount, AController* EventInstigator, AActor* DamageCauser, bool bKilled) override;

	virtual bool IsProtected() const override { return true; }
	virtual void OnGotUp() override;

	/** Crime the player commits by hurting (or killing) this person. */
	virtual TTLogic::Crime CrimeFor(bool bKilled) const { return bKilled ? TTLogic::Crime::Murder : TTLogic::Crime::Assault; }

	void TickWalk(float DeltaSeconds);
	void TickFlee(float DeltaSeconds);
	void ResumeWalkingNearby();
	void TickTalk(float DeltaSeconds);

	TTFolk::Role Job = TTFolk::Role::Citizen;
	float TalkLeft = 0.f;

	ETTPedState State = ETTPedState::Walk;
	int32 BlockI = 0;
	int32 BlockJ = 0;
	int32 Corner = 0;
	bool bClockwise = false;
	float StateTime = 0.f;
	FVector FleeFrom = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "AI")
	float WalkSpeed = 150.f;

	UPROPERTY(EditAnywhere, Category = "AI")
	float RunSpeed = 470.f;
};
