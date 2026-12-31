#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TTBag.h"
#include "TTTalks.h"
#include "TTGameMode.generated.h"

class APlayerStart;
class ATTBreach;
class ATTCityGenerator;
class ATTFolk;
class ATTHouses;
class ATTEffects;
class ATTEnvironment;
class ATTErrands;
class ATTHeistQuest;
class ATTMazeMission;
class ATTPlayerCharacter;
class ATTRoyale;
class ATTStoryDirector;
class ATTTale;
class ATTTrafficManager;
class ATTWantedSystem;

/**
 * Builds the world at startup (environment, city, traffic, police) so the game runs on any map,
 * including the engine's empty Entry map. Also owns HUD messages and the down / arrest respawn flow.
 */
UCLASS()
class TIMETORCH_API ATTGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATTGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static ATTGameMode* Get(const UObject* WorldContext);

	UPROPERTY(Transient)
	TObjectPtr<ATTCityGenerator> City;

	/** Doors, upper floors and things in the houses. */
	UPROPERTY(Transient)
	TObjectPtr<ATTHouses> Houses;

	/** Walls that were hit, and their holes. */
	UPROPERTY(Transient)
	TObjectPtr<ATTBreach> Breach;

	/** Keepers, guests and musicians, the shops and the money. */
	UPROPERTY(Transient)
	TObjectPtr<ATTFolk> Folk;

	UPROPERTY(Transient)
	TObjectPtr<ATTEnvironment> Environment;

	UPROPERTY(Transient)
	TObjectPtr<ATTEffects> Effects;

	UPROPERTY(Transient)
	TObjectPtr<ATTTrafficManager> Traffic;

	UPROPERTY(Transient)
	TObjectPtr<ATTWantedSystem> Wanted;

	UPROPERTY(Transient)
	TObjectPtr<ATTMazeMission> Mission;

	UPROPERTY(Transient)
	TObjectPtr<ATTStoryDirector> Story;

	/** Side quest: a robbery in the city. */
	UPROPERTY(Transient)
	TObjectPtr<ATTHeistQuest> Heist;

	/** Side jobs: somebody in the street needs help. */
	UPROPERTY(Transient)
	TObjectPtr<ATTErrands> Errands;

	/** The mode BATTLE ROYALE. */
	UPROPERTY(Transient)
	TObjectPtr<ATTRoyale> Royale;

	/** The story campaign THE SEVENTH FLOOR. */
	UPROPERTY(Transient)
	TObjectPtr<ATTTale> Tale;

	/** What the player carries. */
	FTTBag Bag;

	/** The conversation on the screen. */
	FTTTalks Talks;

	/** The player's character (also while it sits in a vehicle). */
	ATTPlayerCharacter* GetPlayerCharacter() const;
	/** The pawn the player currently controls: the character or a vehicle. */
	APawn* GetPlayerPawn() const;

	void ShowMessage(const FString& Text, float Seconds, const FLinearColor& Color = FLinearColor::White);
	/** The same with a picture above it: a thing by its number, or a weapon by its slot. */
	void ShowFound(const FString& Text, float Seconds, const FLinearColor& Color, int32 Thing, int32 Weapon = INDEX_NONE);
	/** The same with something of the bag. */
	void ShowGood(const FString& Text, float Seconds, const FLinearColor& Color, TTBag::Good Good);
	int32 GetMessageGood() const { return MessageGood; }
	int32 GetMessageThing() const { return MessageThing; }
	int32 GetMessageWeapon() const { return MessageWeapon; }
	const FString& GetMessage() const { return MessageText; }
	FLinearColor GetMessageColor() const { return MessageColor; }
	/** 1 while the message is fully visible, fading to 0 at the end. */
	float GetMessageAlpha() const;

	void OnPlayerDown(ATTPlayerCharacter* Player);
	/** Back to a place after a moment: a scene of the campaign begins once more. */
	void Rewind(const FVector& Where, const FString& Text);
	/** Too late: the gate of the vault closed before the player was out. */
	void OnGateShut();
	/** The words of a rewind; the third try says that things get easier now. */
	FString RewindText(const TCHAR* Start) const;
	/** Same maze from the start, with the player at its gate. */
	void RestartVault();
	/** Everything about the player is forgotten, and the first question comes again. bDeleteAll: also the settings and the file. */
	void AskAgain(bool bDeleteAll);
	void OnPlayerArrested(ATTPlayerCharacter* Player);
	bool IsPlayerRespawning() const { return RespawnTimer > 0.f; }
	/** Another mode puts the player somewhere else. */
	void CancelRespawn();

	/** Seconds since the match started. */
	float GetPlayTime() const;

private:
	void BeginRespawn(ATTPlayerCharacter* Player, const FVector& Where, const FString& Text, const FLinearColor& Color, float Seconds = 4.f);
	/** Opens the first menu and, on shared screens, asks the next person for their age again. */
	void UpdateMenus();

	UPROPERTY(Transient)
	TObjectPtr<APlayerStart> StartSpot;

	FString MessageText;
	int32 MessageThing = INDEX_NONE, MessageWeapon = INDEX_NONE, MessageGood = INDEX_NONE;
	FLinearColor MessageColor = FLinearColor::White;
	double MessageStart = -100.0;
	float MessageDuration = 0.f;

	float RespawnTimer = 0.f;
	FVector RespawnLocation = FVector::ZeroVector;
	TWeakObjectPtr<ATTPlayerCharacter> RespawnTarget;
	float StartTime = 0.f;
	bool bMenuShown = false;
};
