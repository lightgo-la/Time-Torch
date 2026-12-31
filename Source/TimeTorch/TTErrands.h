#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTErrandLogic.h"
#include "TTErrands.generated.h"

class ATTGuest;
class ATTPedestrian;
class UAudioComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/** Something the player has to go to: on the map and as a pointer. */
struct FTTErrandMark
{
	FVector At = FVector::ZeroVector;
	FString Text;
};

/**
 * Side jobs of the city: somebody in the street needs help, and whoever says yes has some time for it. The rules and all
 * words are in TTErrandLogic.h, the browser edition has the same in site/play/errands.mjs. There are none in the modes
 * ZOMBIES and BATTLE ROYALE.
 */
UCLASS()
class TIMETORCH_API ATTErrands : public AActor
{
	GENERATED_BODY()

public:
	ATTErrands();

	static ATTErrands* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaSeconds) override;

	/** The tests switch it off, so that nothing gets in their way. */
	bool bEnabled = true;
	/** This one comes at once; for the tests. */
	void StartNow(TTErrand::Kind Which);

	/** Somebody waits in the street; the question is on the screen; the player said yes. */
	bool IsPosted() const { return Board.Now == TTErrand::Phase::Posted; }
	bool IsAsked() const { return Board.Now == TTErrand::Phase::Asked; }
	bool IsActive() const { return Board.Now == TTErrand::Phase::Active; }
	/** Then there is no robbery. */
	bool IsBusy() const { return IsAsked() || IsActive(); }
	const TTErrand::Words& GetJob() const { return TTErrand::WordsOf(Board.Which); }
	const TTErrand::Board& GetBoard() const { return Board; }
	float GetSecondsLeft() const { return static_cast<float>(Board.Left); }

	/** The answer of the player to the question on the screen. */
	void Answer(bool bYes);
	/** What the use key would do with somebody; empty = as always. */
	FString GetPrompt(const ATTPedestrian* Who) const;
	/** The use key next to somebody. True when it belongs to a job. */
	bool Talk(ATTPedestrian* Who);
	/** A photo was taken. Yaw: where the camera looks; Level: the floor the player is on. */
	void TakePicture(float Yaw, int32 Level);

	// ---- what the screen shows ----
	TArray<FTTErrandMark> GetMarks() const;
	/** The line of the panel. OutBars: how many of TTErrand::SignalBars, or -1. */
	FString GetStatus(int32& OutBars) const;

	/** The lost song: so many instruments play, 0 = none. */
	int32 GetSong() const { return Song; }
	/** The musicians know the whole song from now on. */
	bool KnowsSong() const { return bWholeSong; }

	/** Somebody of the campaign who has nothing more to do goes their way like those of a job. */
	void Adopt(ATTGuest* Who);
	/** Everybody who came because of a job, also those who are about to leave. */
	void ForEachHelper(TFunctionRef<void(ATTGuest*)> Do) const;

	// ---- for the tests ----
	const TTHouse::Post& GetPost() const { return Post; }
	const TArray<TTErrand::Place>& GetPlaces() const { return Places; }
	const TTErrand::Place& GetGoal() const { return Goal; }
	const TTErrand::Sight& GetSight() const { return Sight; }
	const TTErrand::Party& GetParty() const { return Party; }
	/** Suspects first, then the witnesses, as in TTErrand::Party. */
	ATTGuest* GetHelper(int32 Number) const;
	bool IsFighting() const { return bFight; }
	static FVector Spot(const TTErrand::Place& Where);

private:
	enum class EPart : uint8 { Giver, Taker, Suspect, Witness };
	struct FHelper
	{
		TWeakObjectPtr<ATTGuest> Who;
		EPart Part = EPart::Giver;
		int32 Number = INDEX_NONE;
		/** Has told what they know, or is no machine. */
		bool bDone = false;
	};

	bool IsFree() const;
	bool IsGiver(const ATTPedestrian* Who) const;
	const FHelper* Find(const ATTPedestrian* Who) const;
	ATTGuest* FindPart(EPart Part) const;
	ATTGuest* Hire(EPart Part, int32 Number, const TTFolk::Dress& Look, bool bWoman, TTFolk::Role Job, const FVector& At, float Yaw, int32 House = INDEX_NONE, int32 Level = 0);
	/** Everybody goes their way; nobody disappears before the eyes of the player. */
	void Dismiss();
	void Tidy();

	void Begin();
	/** The player said yes; returns the seconds for it. */
	double Start();
	void Win() { Finish(Board.Win()); }
	/** Down, arrested, in the vault or in another mode. */
	void Stop() { Finish(Board.Leave()); }
	void Finish(TTErrand::Event Event);
	void Unmask(const FHelper& Machine);

	void TickParcel();
	void TickPicture();
	void TickSignal(float DeltaSeconds);
	void TickBombs(float DeltaSeconds);
	void TickScore();
	/** The things that lie about, their light and the ticking. */
	void ShowThings();

	/** Near enough to take or give something, on foot and on the same floor. */
	bool Reaches(const FVector& What) const;
	uint32 NextDice() { return Board.Dice = TTQuest::NextDice(Board.Dice); }
	void Message(const FString& Text, float Seconds, bool bGood) const;

	TTErrand::Board Board;
	TTHouse::Post Post;
	bool bPost = false;
	TArray<FHelper> Helpers;
	TArray<TWeakObjectPtr<ATTGuest>> Leaving;

	// Of the job that runs.
	TArray<TTErrand::Place> Places, Bombs;
	TTErrand::Place Goal;
	TTErrand::Sight Sight{"", {}, 0.0, 0.0};
	TTErrand::Party Party;
	int32 Number = 0;
	double Still = 0.0, Beep = 0.0, Loud = 0.0;
	bool bFirstPicture = false, bFound = false, bFight = false;
	FString Known[TTErrand::Witnesses];
	/** A picture that was taken while the game waited. */
	bool bPicture = false;
	float PictureYaw = 0.f;
	int32 PictureLevel = 0;

	int32 Song = 0;
	bool bWholeSong = false, bTold = false;
	/** What is said when a job is over, a moment later. Runs with the time of the player. */
	TFunction<void()> Later;
	double Clock = 0.0, LaterAt = 0.0, Pause = 0.0, SongUntil = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Shapes[TTErrand::Pages];

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Lights[TTErrand::Pages];

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Ticking;
};
