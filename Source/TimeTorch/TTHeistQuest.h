#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTQuestLogic.h"
#include "TTStoryLogic.h"
#include "TTMazeLogic.h"
#include "TTHeistQuest.generated.h"

class ATTPoliceOfficer;
class ATTRobber;

/**
 * Side quest of the city: machines of the Hourglass Crew rob a shop and two officers hold them. The player is asked whether
 * to help; who says yes has some time to switch the machines off. The rules are in TTQuestLogic.h.
 */
UCLASS()
class TIMETORCH_API ATTHeistQuest : public AActor
{
	GENERATED_BODY()

public:
	ATTHeistQuest();

	virtual void Tick(float DeltaSeconds) override;

	/** The answer of the player to the question on the screen. */
	void Answer(bool bYes);
	/** A vault is secured and the player leaves: perhaps there is a robbery on the way to the next one. */
	void OnVaultSecured();
	bool IsBetweenVaults() const { return Quest.bBetween; }
	/** The next robbery happens at once; also for the tests. */
	void StartNow() { Quest.Left = 0.0; }
	/** The tests switch it off, so that nothing gets in their way. */
	bool bEnabled = true;

	bool IsOffered() const { return Quest.Now == TTQuest::Phase::Offered; }
	bool IsActive() const { return Quest.Now == TTQuest::Phase::Active && !SingleDone; }
	/** Nothing goes on, and nothing is about to come on the way to the next vault. */
	bool IsQuiet() const { return Quest.Now == TTQuest::Phase::Quiet && !Quest.bBetween && !bHosted; }

	/** One machine alone in the street, for a side job that has a clock of its own. OnDone: it is switched off. */
	void Single(const FVector& Where, TFunction<void()> OnDone);
	/** The job is over: the machine goes, too. */
	void EndSingle();
	/** The campaign sends its own machines (TTTale.h): then there are no robberies, and they always shoot. */
	void Host(bool bOn);
	bool IsHosted() const { return bHosted; }
	ATTRobber* Send(TTWeapons::RobberType Type, const FVector& Where, const TTStory::Difficulty& Skill, int32 Number);
	/** The machines go through time, the officers back on patrol. */
	void SendAway();
	/** The fight has begun: machines and officers shoot. */
	bool IsFiring() const { return bFiring; }
	float GetSecondsLeft() const { return static_cast<float>(Quest.Left); }
	FVector GetSpot() const { return Spot; }
	int32 GetMachinesLeft() const;
	int32 GetStopped() const { return Quest.Stopped; }
	const TArray<TWeakObjectPtr<ATTRobber>>& GetMachines() const { return Machines; }
	const TArray<TWeakObjectPtr<ATTPoliceOfficer>>& GetOfficers() const { return Officers; }

	/** Who helps the police may shoot around the shop, and a moment longer: nobody stops firing at once. */
	bool Excuses(TTLogic::Crime Crime, const FVector& Where) const;

protected:
	virtual void BeginPlay() override;

private:
	bool IsFree() const;
	void Begin();
	void Finish(TTQuest::Event Event);
	TTQuest::Heist Quest;
	FVector Spot = FVector::ZeroVector;
	FVector Along = FVector::ForwardVector; // the street
	bool bFiring = false, bHosted = false;
	double ExcusedUntil = -1.0;
	TFunction<void()> SingleDone;
	TArray<TWeakObjectPtr<ATTRobber>> Machines;
	TArray<TWeakObjectPtr<ATTPoliceOfficer>> Officers;
};
