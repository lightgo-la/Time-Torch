#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "TTStoryLogic.h"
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

	TTStory::Audience GetAudience() const { return static_cast<TTStory::Audience>(Audience); }
	void SetAudience(TTStory::Audience A) { Audience = static_cast<uint8>(A); }
	/** No weapons, robbers or police chases. */
	bool IsExplorer() const { return TTStory::UseExplorerMode(GetAudience(), bExplorer); }
	const TTStory::Region& GetRegion() const;
	int32 GetVault() const { return VaultsCleared + 1; }

	UPROPERTY() uint8 Audience = 0;
	UPROPERTY() FString Country;
	UPROPERTY() bool bExplorer = false;

	UPROPERTY() float Volume = 0.8f;
	UPROPERTY() float MusicVolume = 0.5f;
	UPROPERTY() float LookSpeed = 1.f;
	UPROPERTY() float TextScale = 1.f;
	UPROPERTY() int32 MaxFps = 60;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bSubtitles = true;
	/** Softer flashes and no colour fringes while the torch burns. */
	UPROPERTY() bool bCalmEffects = false;

	UPROPERTY() bool bTutorialDone = false;
	UPROPERTY() int32 VaultsCleared = 0;
	UPROPERTY() int32 TotalScore = 0;
	UPROPERTY() int32 BestScore = 0;
	UPROPERTY() float BestSeconds = 0.f;
	UPROPERTY() uint8 BestRank = 0;
	/** Index into TTStory::LevelFor: 0 = BEGINNER 1 ... 24 = MASTER 5. */
	UPROPERTY() uint8 Level = TTStory::NormalLevel;
	/** Best rank on each level. */
	UPROPERTY() TArray<uint8> LevelRanks;
	/** Steps per tier when this was saved; 0 = from the time when there were only five levels. */
	UPROPERTY() uint8 LevelSteps = 0;

	bool bSkipIntro = false;
	bool bTemporary = false;
	bool bAskAge = false;
};
