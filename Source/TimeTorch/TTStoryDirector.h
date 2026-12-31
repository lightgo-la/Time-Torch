#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTCoreLogic.h"
#include "TTFeatLogic.h"
#include "TTLessonLogic.h"
#include "TTPhotoLogic.h"
#include "TTRoyaleLogic.h"
#include "TTStoryLogic.h"
#include "TTWardrobeLogic.h"
#include "TTStoryDirector.generated.h"

class ACameraActor;
class ATTGameMode;
class ATTPlayerCharacter;
class UAudioComponent;
class UTTProfile;
struct FTTPhoto;

/** What the result card shows after a vault. */
struct FTTResult
{
	int32 Vault = 0;
	int32 Level = TTStory::NormalLevel;
	float Seconds = 0.f;
	float Par = 0.f;
	int32 RobbersSent = 0;
	int32 Robbers = 0;
	int32 Rewinds = 0;
	int32 Score = 0;
	TTStory::Rank Rank = TTStory::Rank::None;
	bool bBestScore = false;
	int32 Money = 0;
	bool bZombies = false;
	/** A battle royale: then there is no vault, but a place. */
	bool bRoyale = false;
	int32 Place = 0;
	int32 Crowd = 0;
	int32 Out = 0;
	/** What this result opened in the wardrobe. */
	FString NewClothes;

	/** VAULT 3 SECURED, or PLACE 4 OF 51. */
	FString Title() const;
	/** The text for the social networks. */
	std::string ShareWords() const;
};

struct FTTRadioLine
{
	FString Id;
	FString Speaker;
	FString Text;
};

/**
 * Tells the story and teaches the game: radio lines, tutorial, the Time Torch (slow time), vault progress,
 * results and music. The rules are in TTStoryLogic.h; this actor connects them to the world.
 */
UCLASS()
class TIMETORCH_API ATTStoryDirector : public AActor
{
	GENERATED_BODY()

public:
	ATTStoryDirector();

	virtual void Tick(float DeltaSeconds) override;

	UTTProfile* GetProfile() const { return Profile; }
	bool IsExplorer() const;
	/** The clock has stopped: no machines, no traffic, no police, but zombies. */
	/** On the roof of a house: under the open sky, not in the shop below. */
	bool IsOnRoof() const;
	bool IsZombies() const;
	bool IsRoyale() const;
	/** A scene of the campaign is played. */
	bool IsTale() const;
	/** No traffic, people or police: in the modes ZOMBIES and BATTLE ROYALE. */
	bool IsCityEmpty() const { return IsZombies() || IsRoyale(); }
	int32 GetVault() const;

	/** Title camera over the city until the player starts. */
	void ShowTitle();
	void StartGame();
	bool HasStarted() const { return bStarted; }
	/** A piece of music or an air that belongs to a place is playing now (tests). */
	bool Hears(const TCHAR* Name) const { const float* Share = PlaceMix.Find(Name); return Share && *Share > 0.5f && Places.FindRef(Name); }
	/** Age group or explorer mode changed: repopulates the maze and (dis)arms the player. */
	void ApplyMode();
	/** The menu closes: only when something else was chosen, because a run begins anew. */
	void ApplyModeIfChanged();
	/** Volume, frame rate and the other values of the profile. */
	void ApplySettings();
	/** Shows the player as chosen in the menu. */
	void ApplyHero();

	// ---- radio ----
	void Say(TTStory::Moment Moment, bool bInterrupt = false);
	void Speak(const std::vector<TTStory::Line>& Lines, bool bInterrupt);
	/** Somebody next to the player speaks first: the line on the radio is said again afterwards. */
	void HoldRadio();
	/** Everything has been said. */
	bool IsSilent() const { return Queue.IsEmpty() && LineLeft < -0.4f; }
	/** Line on the radio right now; null when silent. */
	const FTTRadioLine* GetLine() const { return LineLeft > 0.f ? &Line : nullptr; }
	/** Somebody is on the radio, or will be in a moment. */
	bool IsTalking() const { return LineLeft > 0.f || !Queue.IsEmpty(); }

	/** The piece of music that plays. */
	TTStory::Track GetTrack() const { return Music.Now; }
	/** Machines or the police are after the player. */
	bool IsHunted() const;
	/** By the police. */
	bool IsWanted() const;

	// ---- torch ----
	const TTStory::Torch& GetTorch() const { return Torch; }
	/** 0 = normal time, 1 = the torch burns. */
	float GetTorchGlow() const { return Glow; }
	void RefillTorch(double Share = 1.0) { Torch.Refill(Share); }

	// ---- tutorial ----
	TTStory::Lesson GetLesson() const { return Lesson; }
	bool IsTeaching() const { return bStarted && !IsRoyale() && Lesson != TTStory::Lesson::Done; }
	void RestartTutorial();
	void SkipTutorial();
	// The parts after the first vault (TTLessonLogic.h).
	/** Begins a part, also in the middle of a game; the mode has to fit already. bChosen: nothing else is said before. */
	void BeginPart(TTLesson::Chapter Which, bool bChosen = false);
	void HushRadio();
	/** The part that runs; Count = none. */
	TTLesson::Chapter GetPart() const { return Part; }
	TTLesson::Step GetStep() const { return static_cast<TTLesson::Step>(static_cast<int32>(TTLesson::First(Part)) + PartStep); }
	int32 GetPartStep() const { return PartStep; }
	/** Its step is on the screen. In the maze the steps of the city wait. */
	bool IsLearning() const;
	/** The machines at the gate sleep. */
	bool IsPractice() const { return Part == TTLesson::Chapter::Weapons && TTLesson::IsPractice(Part, GetStep()); }
	/** Where the step can be done; null = anywhere, or nowhere near. */
	const FVector* GetPartGoal() const { return bPartGoal ? &PartGoal : nullptr; }
	/** The player did something a step may wait for. */
	void Note(int TTLesson::Deeds::*What) { ++(PartDeeds.*What); }

	// ---- records ----
	/** Something for the records. An achievement that is complete with it is shown for a while. */
	void Count(TTFeat::Count What, int32 By = 1);
	/** A tape of the campaign was found: a notice like that of an achievement. */
	void TellTape(int32 Number) { NewFeats.Add(FirstTape - Number); }
	/** And somebody has told their story (TTScriptLogic.h). */
	void TellStory(int32 Number) { NewFeats.Add(FirstStory - Number); }
	/** The player lost health: this vault is not UNTOUCHED any more. */
	void OnHurt() { bHurt = true; }
	/** An achievement, or the rule of the map at the beginning: what is shown right now. Share: 0 to 1, how much of it. */
	struct FNotice { FString Head, Title, Text; float Share = 0.f; };
	bool GetNotice(FNotice& Out) const;
	/** Says at the beginning what is different on this map. */
	void TellRule();

	// ---- vault ----
	void OnVaultOpened();
	void OnVaultEntered();
	void OnBoxTaken();
	/** Key card or piece of the coin: Key, Unlocked or Piece. */
	void OnToken(TTStory::Moment Moment);
	void OnSecured(float Seconds, float Par, int32 RobbersSent, int32 Robbers);
	void OnRewind(bool bGateShut = false);
	void OnArrested();
	void OnWanted();
	/** The vault guard sees the player, or is switched off. Each speaks once per vault. */
	void OnGuard(bool bDown);
	/** A battle royale begins, and what the player made of it. */
	void OnMatchBegins();
	/** Another mode or the menu after a match: the card is gone. */
	void HideResult() { ResultLeft = 0.f; }
	void OnMatchOver(int32 Place, int32 Crowd, int32 Out, int32 Level, float Seconds);
	/** The robbery in the city is stopped. */
	void OnHeistWon();
	void ClearRewinds() { Rewinds = 0; }
	int32 GetRewinds() const { return Rewinds; }
	/** Result card while it is on the screen. */
	/** The last vault of this session, to share it. Not on shared screens: links and pictures would end up on the machine that runs the game. */
	const FTTResult* GetShareable() const;
	/** The last result, also on shared screens. */
	const FTTResult* GetLast() const { return Result.Vault > 0 || Result.bRoyale ? &Result : nullptr; }
	const FTTResult* GetResult() const { return ResultLeft > 0.f ? &Result : nullptr; }

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

public:
	// ---- clothing items that lie around ----
	/** Taken from the ground: belongs to the player now and is worn at once. */
	void PutOn(int32 Item);
	/** Takes the last item off and puts it on the ground. False = there is none. */
	bool PutDown();
	/** The same with one of the items the player owns, worn or not. */
	bool PutDown(int32 Item);
	/** On foot and awake: only then can something be put on the ground, and the player be seen. */
	bool CanChange() const;
	/** Where the player puts something down: in front of the feet, in the character window beside or behind them. */
	FVector PlaceForThing();
	/** The character window: puts a choice on, or takes the place empty with 0. */
	void Wear(int32 Slot, int32 Choice);
	/** The camera of a page looks at the player. */
	/** While the game waits, the player turns to the camera; bBack shows what is worn on the back. From: where the camera would like to stand. */
	void FrameHero(bool bOn, bool bBack, const FTTPhoto* Photo = nullptr, const float* From = nullptr);
	/** What the picture would show right now, for the words on it. */
	TTPhoto::Moment GetMoment() const;
	/** Something the player does not have yet and that does not lie anywhere. */
	int32 ChooseItem() const;
	/** One machine in a few carries one. */
	void MaybeDropClothes(const FVector& Location);

private:
	void UpdateClothes(float RealSeconds);
	TArray<TWeakObjectPtr<class ATTPickup>> InStreets;
	float ClothesIn = 0.f;
	int32 LastPutOn = -1;
	/** So that several things put down in a row do not lie in each other. */
	int32 LaidDown = 0;
	void MakeTitleCamera();
	/** The whole body in the middle of what the menu leaves free. Yaw: from the player to the camera; Room: how far that can be. */
	void AimAtHero(const FVector& Body, float Yaw, float Room);
	/** Sharp so many cm away, the rest softer; 0 = sharp everywhere. */
	void Focus(float Distance, float Opening);
	/** How far the camera can go back from the eyes of the player, at most Most. */
	float RoomTo(float Yaw, float Most) const;
	void AimPhoto(const FTTPhoto& Photo, float Yaw);
	bool bFramed = false;
	FRotator FacedBefore = FRotator::ZeroRotator;
	float FrameYaw = 0.f;
	float FrameRoom = 0.f;
	TWeakObjectPtr<AActor> ViewBefore;
	UPROPERTY(Transient)
	TObjectPtr<class UPointLightComponent> HeroLight;
	void NoteEarned(const TTWardrobe::Progress& Before);
	void UpdateRecords(float RealSeconds);
	TArray<int32> NewFeats; // INDEX_NONE = the rule of the map; from FirstTape on downwards: a tape of the campaign
	static constexpr int32 FirstTape = -10;
	static constexpr int32 FirstStory = -100;
	float FeatLeft = 0.f, FeatFor = 1.f, Played = 0.f;
	bool bHurt = false;
	void UpdateRadio(float RealSeconds);
	void UpdateTorch(float RealSeconds);
	void UpdateLesson(float RealSeconds);
	void UpdateMusic(float RealSeconds);
	/** AUTO: looks how long the frames take, and draws less finely when they take too long. */
	void UpdatePicture();
	/** Milliseconds of the latest frames, without the waiting for the frame limit. */
	TArray<float> BusyFrames;
	double PictureSince = 0.0;
	TTPicture::Watch PictureWatch;
	void StartLesson(TTStory::Lesson Next);
	/** Goes on with the next part that begins by itself. */
	void FollowLesson();
	void SetStep(int32 Step);
	/** Ran: centimetres. */
	void UpdatePart(float RealSeconds, double Ran);
	bool FindPartGoal(int32 House, int32 Level, FVector& Out) const;

	UPROPERTY(Transient)
	TObjectPtr<UTTProfile> Profile;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> TitleCamera;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Tracks[4];
	static_assert(static_cast<int32>(TTStory::Track::Count) == 4);

	/** The city in the mode ZOMBIES. */
	UPROPERTY() TObjectPtr<UAudioComponent> StillCity;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Ambience;
	UPROPERTY() TObjectPtr<UAudioComponent> VaultAir;
	/** Music and sounds that only some places have (shops, battle royale), from the first visit on, and how much of each is heard. */
	UPROPERTY() TMap<FString, TObjectPtr<UAudioComponent>> Places;
	TMap<FString, float> PlaceMix;
	/** A hunt in the city has a piece of its own, and it goes on for some seconds. */
	FString HuntPiece;
	float HuntLeft = 0.f;
	UAudioComponent* Loop(const TCHAR* Name);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;

	ATTGameMode* GameMode() const;

	bool bStarted = false;
	/** What belongs to the map: a sound from far away now and then, and after a while in the streets a second line of Wick. */
	void HearMap(float RealSeconds);
	bool bTorchLow = false; // it has been heard that the flame goes out soon
	float FarIn = 12.f, SinceArrival = 0.f;
	bool bMapTold = false;
	/** Heist 0, explorer 1, zombies 2, battle royale 3: what the profile says, and what runs right now. */
	int32 ChosenMode() const;
	int32 AppliedMode = 0;
	float TitleTime = 0.f;
	TArray<float> TitleHeights; // of the title camera, one per degree: always above the roofs it passes
	void FindTitleHeights();

	TArray<FTTRadioLine> Queue;
	/** The radio waits so long before its next line. */
	float RadioRests = 0.f;
	FTTRadioLine Line;
	float LineLeft = 0.f;
	float WantedLineAfter = 0.f;

	TTStory::Torch Torch;
	float Glow = 0.f;

	TTStory::Lesson Lesson = TTStory::Lesson::Done;
	TTStory::Deeds Deeds;
	FVector LastLocation = FVector::ZeroVector;
	FRotator LastView = FRotator::ZeroRotator;
	TWeakObjectPtr<APawn> LastPawn;

	int32 Rewinds = 0;
	FTTResult Result;
	float ResultLeft = 0.f;
	TTStory::Music Music;
	float Mix[static_cast<int32>(TTStory::Track::Count)] = {1.f};
	float VaultMix = 0.f;
	int32 Said[static_cast<int32>(TTStory::Moment::Count)] = {};
	/** The step Wick still has to talk about. */
	bool bLessonUnsaid = false;
	float LessonAge = 0.f;
	TTLesson::Chapter Part = TTLesson::Chapter::Count;
	int32 PartStep = 0;
	TTLesson::Deeds PartDeeds;
	float PartAge = 0.f;
	float PartLook = 0.f;
	FVector PartGoal = FVector::ZeroVector;
	bool bPartGoal = false;
	bool bPartUnsaid = false;
	/** The part about the weapons still has to bring the player to the gate. */
	bool bToGate = false;
	bool bGuardSpoke = false;
	bool bGuardFell = false;
	double Clock = 0.0;
};
