#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTFolkLogic.h"
#include "TTPedestrian.h"
#include "TTPhotoLogic.h"
#include "TTScriptLogic.h"
#include "TTStoryDirector.h"
#include "TTFolk.generated.h"

class ATTRobber;
class UAudioComponent;

enum class ETTTask : uint8
{
	Keeper, // behind a counter
	Guest,  // goes from shelf to shelf in a house
	Busker, // plays in front of a park
	Errand, // belongs to a side job (TTErrands.h): waits at a place
};

/** Somebody with a place of their own. The rules and all words are in TTFolkLogic.h. */
UCLASS()
class TIMETORCH_API ATTGuest : public ATTPedestrian
{
	GENERATED_BODY()

public:
	/** House: INDEX_NONE in the street. Post: where a keeper or a musician stands; a guest begins there. Dress: other clothes than those of the job. */
	static ATTGuest* SpawnGuest(UWorld* World, ETTTask Task, int32 House, int32 Level, TTFolk::Role Job, const FVector& Post, float Yaw, const TTFolk::Dress* Dress = nullptr);

	virtual void Tick(float DeltaSeconds) override;
	virtual void Panic(const FVector& Source, float Seconds = 8.f) override;

	ETTTask GetTask() const { return Task; }
	int32 GetHouse() const { return House; }
	int32 GetLevel() const { return Level; }
	/** Where the customer stands. */
	const FVector& GetFront() const { return Front; }
	const FVector& GetPost() const { return Post; }
	/** Sells, talks or plays: not on the ground and not in fear. */
	bool IsCalm() const { return !IsDead() && !IsDown() && State != ETTPedState::Flee; }
	/** At the guitar. */
	bool IsPlaying() const { return Task == ETTTask::Busker && IsCalm() && !bAway; }

	// ---- for a side job ----
	/** Looks at a player who comes near. */
	bool bLooksAtPlayer = false;
	void MovePost(const FVector& By) { Post += By; }
	/** The job is over: in the street they walk on like everybody else. */
	void Release();

protected:
	virtual FString CallOf(const FString& Moment) const override;

private:
	void Live(float DeltaSeconds);
	void Flee(float DeltaSeconds);
	void Face(float Yaw, float DeltaSeconds);
	/** The hands at the guitar, or none. */
	void Strum(bool bOn);

	ETTTask Task = ETTTask::Guest;
	int32 House = INDEX_NONE;
	int32 Level = 0;
	FVector Post = FVector::ZeroVector;
	FVector Front = FVector::ZeroVector;
	FVector Goal = FVector::ZeroVector;
	float PostYaw = 0.f;
	float LookYaw = 0.f;
	float Wait = 0.f;
	float Held = 0.f;
	/** A keeper hides behind the counter. */
	float Duck = 0.f;
	bool bGoes = false;
	bool bAway = false;
	bool bReleased = false;
	TTPhoto::Arm Hands[2] = {};
};

/**
 * Keepers, guests and musicians around the player, what they say, what the shops sell, and the money of the player.
 * There are none in the modes ZOMBIES and BATTLE ROYALE.
 */
UCLASS()
class TIMETORCH_API ATTFolk : public AActor
{
	GENERATED_BODY()

public:
	ATTFolk();

	static ATTFolk* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaSeconds) override;

	bool IsOpen() const;

	// ---- money ----
	int32 GetMoney() const;
	/** bQuiet: another message tells about it. In a battle royale only what is paid always. */
	void Earn(int32 Amount, bool bQuiet = false, bool bAlways = false);

	// ---- the use key ----
	/** The keeper whose counter the player stands at, or null. */
	ATTGuest* GetKeeper() const;
	/** Somebody next to the player to talk to, or null. */
	ATTPedestrian* GetNeighbour() const;
	/** At a counter: opens its shop. Called where keys arrive, as for every other page. */
	bool OpenShop();
	/** True when somebody next to the player answers. A car next to the player comes first. */
	bool Use(bool bCar);
	/** What the key would do; empty = nothing. */
	FString GetPrompt(bool bCar) const;

	// ---- the counter ----
	/** The keeper of the open shop. */
	ATTGuest* GetSeller() const { return Seller.Get(); }
	const TTFolk::Keeper* GetSellerWords() const;
	const FString& GetKeeperSays() const { return KeeperSays; }
	std::vector<TTFolk::Offer> GetOffers() const;
	static FString NameOf(const TTFolk::Offer& Offer);
	/** Why it would be of no use now; empty = it is. */
	FString Reason(const TTFolk::Offer& Offer) const;
	/** Pays and hands over. Answer: what the page says about it. */
	bool Buy(const TTFolk::Offer& Offer, FString& Answer);
	/** What is written about it in the list: also whether it goes into the bag. */
	FString AboutOf(const TTFolk::Offer& Offer) const;
	/** Coffee and vitamins make the player quicker, painkillers tougher; more of it lasts longer. */
	void Strengthen(float Seconds, bool bTough);

	/** Seconds that are left of a coffee, and of painkillers. */
	float GetQuick() const { return FMath::Max(0.f, static_cast<float>(QuickUntil - Clock)); }
	float GetTough() const { return FMath::Max(0.f, static_cast<float>(ToughUntil - Clock)); }

	// ---- words ----
	/** What somebody next to the player says; null = nothing. */
	const FTTRadioLine* GetLine() const { return Clock < LineUntil ? &Line : nullptr; }
	/** The house the player is in; INDEX_NONE = in none, or no shops in this mode. */
	int32 GetInside() const { return Inside; }
	/** The music of the house the player is in, or the song of the musicians; empty = none. */
	FString GetMusic() const;
	/** The air of the house the player is in; empty: that of the city. */
	FString GetAir() const;

	void PanicAround(const FVector& Location, float Radius);
	/** A wall of this house fell: the keeper minds. */
	void WallFell(int32 House) const;
	int32 CountWitnesses(const FVector& Location, float Radius) const;
	/** For tests. */
	int32 Num() const { return People.Num(); }
	const TArray<TWeakObjectPtr<ATTGuest>>& GetPeople() const { return People; }
	/** Where the musicians play. */
	const std::vector<TTHouse::Post>& GetStands() const { return Stands; }

	/** Who: null = over the radio, or, with Where, somebody who is no passer-by. bFirst: about a side job; then the radio waits and says its line again afterwards. */
	void Speak(ATTPedestrian* Who, const FString& Recording, const FString& Title, const FString& Text, bool bFirst = false, const FVector* Where = nullptr);
	/** Something about a side job is being said. */
	bool ComesFirst() const { return Clock < FirstUntil; }

	// ---- stories (TTScriptLogic.h) ----
	/** This person still has something to tell about themselves. Everybody with the same voice has the same story: only the first one tells it. */
	bool HasStory(const ATTPedestrian* Who, int32 N) const;
	/** The first part of a story was told, or all of it. The first time it is worth something. */
	void Tells(ATTPedestrian* Who, int32 N, bool bWhole);
	/** At the counter: what the player may say to the keeper besides buying, and what comes back. */
	FString GetWord() const;
	void HaveWord();
	/** What the keeper does, or their name as soon as one knows it. */
	FString GetSellerName() const;

private:
	/** Two machines with nobody to fight talk to each other while the player is near enough to hear it. */
	void Banter(float RealSeconds);
	/** The story of the keeper at the counter, and which part of it comes next. */
	int32 WordOf(int32& Story) const;
	TMap<int32, TWeakObjectPtr<ATTPedestrian>> Tellers;
	int32 Told = 0; // a bit for each story heard since the game began
	float ChatIn = static_cast<float>(TTScript::BanterLeast);
	int32 Chat = INDEX_NONE;
	double AnswerAt = 0.0; // 0 = nobody owes one
	TWeakObjectPtr<ATTRobber> Answers;

	void Fill();
	void Greet(float RealSeconds);
	/** Somebody has a word for the player who passes by; an officer on patrol talks into the radio. */
	void Remark(float RealSeconds);
	void PlayGuitar();
	/** Lines of one kind never come twice in a row. */
	int32 NextLine(const FString& Key, int32 Count);
	void KeeperSpeaks(ATTGuest* Keeper, const TCHAR* Part);
	bool CanUse() const;
	/** Those with a place of their own and those of a side job. */
	void ForEachPerson(TFunctionRef<void(ATTGuest*)> Do) const;

	TArray<TWeakObjectPtr<ATTGuest>> People;
	/** How many have already come to a house: its number times two, plus the floor. */
	TMap<int32, int32> Came;
	TWeakObjectPtr<ATTGuest> Seller;
	FString KeeperSays;
	FTTRadioLine Line;
	TMap<FString, int32> Said;
	/** Runs with the time of the player, not in the pause. */
	double Clock = 0.0;
	double LineUntil = 0.0, FirstUntil = 0.0, QuickUntil = 0.0, ToughUntil = 0.0, EnteredAt = 0.0;
	float FillTimer = 0.f;
	float Quiet = 9.f; // until the next remark
	int32 Inside = INDEX_NONE;
	int32 Greeted = INDEX_NONE;
	int32 Number = 0;
	std::vector<TTHouse::Post> Stands; // of the musicians

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Guitar;
	FString GuitarPlays;
};
