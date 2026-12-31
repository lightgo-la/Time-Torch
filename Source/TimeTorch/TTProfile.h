#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "TTCoreLogic.h"
#include "TTFeatLogic.h"
#include "TTFolkLogic.h"
#include "TTHeroLogic.h"
#include "TTKeyLogic.h"
#include "TTLessonLogic.h"
#include "TTMapLogic.h"
#include "TTRoyaleLogic.h"
#include "TTStoryLogic.h"
#include "TTWardrobeLogic.h"
#include "TTProfile.generated.h"

/** Settings and progress on this computer. Of the age question only the resulting group is kept, never the year. */
UCLASS()
class TIMETORCH_API UTTProfile : public USaveGame
{
	GENERATED_BODY()

public:
	/**
	 * -SkipIntro: a throw-away profile that starts right in the game (tests, benchmarks).
	 * -NewProfile: a throw-away profile that starts with the first menu (tests).
	 * -AskAge:    the age group is asked in every session (shared screens and the web version).
	 */
	static UTTProfile* LoadOrCreate();
	void Save() const;
	/** Opens the city anew on another map. This profile goes along, also a throw-away one. The game begins with the title, or with a part of the tutorial (NextPart). */
	void Travel(const UObject* WorldContext, int32 InMap);
	/** The map the city is built from: where somebody travels to, else -CityMap=, else the one that was chosen last. */
	static int32 MapToBuild();
	/** A part of the tutorial (TTLesson::Chapter) that begins after the journey: they are at home in the first city. */
	int32 NextPart = INDEX_NONE;
	/** A scene of the campaign (0 to 24) that begins after the journey. */
	int32 NextScene = INDEX_NONE;
	/** Shared screens: the next player is asked again. */
	void ForgetPlayer();
	/** Results and settings as in a new game, and no file any more. The region stays as the first suggestion. */
	void DeleteSaved();

	TTStory::Audience GetAudience() const { return static_cast<TTStory::Audience>(Audience); }
	void SetAudience(TTStory::Audience A) { Audience = static_cast<uint8>(A); }
	/** No weapons, robbers or police chases. */
	bool IsExplorer() const { return TTStory::UseExplorerMode(GetAudience(), bExplorer); }
	const TTStory::Region& GetRegion() const;
	int32 GetVault() const { return VaultsCleared + 1; }

	UPROPERTY() uint8 Audience = 0;
	UPROPERTY() FString Country;
	UPROPERTY() bool bExplorer = false;
	/** The other game modes, never both; explorer mode comes first. */
	UPROPERTY() bool bZombies = false;
	bool IsZombies() const { return bZombies && !IsExplorer(); }
	UPROPERTY() bool bRoyale = false;
	bool IsRoyale() const { return bRoyale && !IsExplorer(); }
	UPROPERTY() int32 RoyaleCrowd = TTRoyale::SmallCrowd;
	/** The map that was chosen last (TTMap::At). */
	UPROPERTY() int32 Map = 0;
	/** Best results of the battle royale: every level with 50 rivals, then every level with 100 and so on (TTRoyale::Crowds). Place 0 = not played. */
	UPROPERTY() TArray<int32> RoyaleBest;
	UPROPERTY() TArray<uint8> RoyalePlaces; // of 1.0.7, when nobody could be 256th
	UPROPERTY() TArray<int32> RoyaleScores;
	int32 RoyaleSlot(int32 Crowd, int32 AtLevel) const { return TTRoyale::CrowdIndex(Crowd) * TTStory::LevelCount + AtLevel; }

	/** The player: asked once, stays on this computer. */
	UPROPERTY() bool bMan = false;
	UPROPERTY() FString HeroName = TTHero::DefaultName;
	UPROPERTY() bool bHeroChosen = false;
	/** A bit for each clothing item the player owns (TTWardrobe::PlaceOf). */
	UPROPERTY() int32 FoundItems = 0;
	/** For the shops of the city: part of the game, never real. */
	UPROPERTY() int32 Money = TTFolk::StartMoney;
	/** Longer wick and better vest: how many steps of each were bought (TTFolk::StepOf). */
	UPROPERTY() int32 Upgrades = 0;
	/** What the player carries: how many of each kind (TTBag::CountOf). */
	UPROPERTY() int32 Bag = 0;
	/** What the player wears: a choice for each TTWardrobe::Slot. */
	UPROPERTY() TArray<uint8> Look;
	/** What the player really wears while something is only tried on. Never saved itself: Save() uses it. */
	TArray<uint8> Worn;
	int32 GetLook(int32 Slot) const { return Look.IsValidIndex(Slot) ? Look[Slot] : 0; }
	TTWardrobe::Progress GetProgress() const;
	/** Puts back what is not earned yet or unknown: to Before, or to the first choice. */
	void CheckLook(const TArray<uint8>& Before = TArray<uint8>());
	/** Takes out what does not belong in a name; an empty one becomes the default. */
	void SetHeroName(const FString& Name);

	UPROPERTY() float Volume = 0.8f;
	UPROPERTY() float MusicVolume = 0.5f;
	UPROPERTY() float LookSpeed = 1.f;
	UPROPERTY() float TextScale = 1.f;
	UPROPERTY() int32 MaxFps = 60;
	/** One of TTPicture::Qualities, or TTPicture::Auto. */
	UPROPERTY() int32 Picture = TTPicture::Auto;
	/** What AUTO has found on this computer. The next start begins with it. */
	UPROPERTY() int32 FoundPicture = TTPicture::Best;
	int32 GetPicture() const { return Picture == TTPicture::Auto ? FoundPicture : Picture; }
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bSubtitles = true;
	/** Softer flashes and no colour fringes while the torch burns. */
	UPROPERTY() bool bCalmEffects = false;

	/** Colors for players who tell some of them apart badly: 0 = as they are, 1 = green-weak, 2 = red-weak, 3 = blue-weak. */
	UPROPERTY() uint8 ColorSight = 0;
	static constexpr int32 Sights = 4;

	/** The keys of the keyboard: a name for each TTKey::Action. Empty = as in the beginning. */
	UPROPERTY() TArray<FString> KeyNames;
	TTKey::Set Keys = TTKey::First();
	/** Action gets the key, or everything as in the beginning. */
	void SetKey(TTKey::Action Action, int32 Key);
	void ResetKeys();

	UPROPERTY() bool bTutorialDone = false;
	/** The parts of the tutorial that are finished or skipped (TTLesson::IsFinished, IsSettled). */
	UPROPERTY() int32 Lessons = 0;
	UPROPERTY() int32 VaultsCleared = 0;
	UPROPERTY() int32 TotalScore = 0;
	/** The story campaign (TTTaleLogic.h): the scene that comes next, a bit for every act that is done, and what is remembered (TTTalk::Memory). */
	UPROPERTY() int32 TaleScene = 0;
	UPROPERTY() int32 TaleDone = 0;
	UPROPERTY() int32 TaleKept = 0;
	/** A bit for every scene that was seen: these can be chosen. */
	UPROPERTY() int32 TaleSeen = 0;
	UPROPERTY() int32 BestScore = 0;
	UPROPERTY() float BestSeconds = 0.f;
	UPROPERTY() uint8 BestRank = 0;
	/** Index into TTStory::LevelFor: 0 = BEGINNER 1 ... 24 = MASTER 5. */
	UPROPERTY() uint8 Level = TTStory::NormalLevel;
	/** Best rank on each level. */
	UPROPERTY() TArray<uint8> LevelRanks;
	/** What was counted (TTFeat::Count). Achievements follow from it. */
	UPROPERTY() TArray<int32> Tally;
	int32 GetTally(TTFeat::Count What) const { return Tally.IsValidIndex(static_cast<int32>(What)) ? Tally[static_cast<int32>(What)] : 0; }
	int32 CountFeats() const;
	/** Steps per tier when this was saved; 0 = from the time when there were only five levels. */
	UPROPERTY() uint8 LevelSteps = 0;

	bool bSkipIntro = false;
	bool bTemporary = false;
	bool bAskAge = false;
};
