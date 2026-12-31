#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TTCoreLogic.h"
#include "TTErrands.h"
#include "TTTaleLogic.h"
#include "TTTale.generated.h"

class ATTGameMode;
class ATTGuest;
class ATTPedestrian;
class ATTRobber;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * The story campaign THE SEVENTH FLOOR: five acts, one for each difficulty, with five scenes each. Every act begins on the seventh floor
 * of a house in another city and ends in a vault. The rules and all words are in TTTaleLogic.h, the people in TTTalkLogic.h; the browser
 * edition has the same in site/play/tale.mjs.
 */
UCLASS()
class TIMETORCH_API ATTTale : public AActor
{
	GENERATED_BODY()

public:
	ATTTale();

	static ATTTale* Get(const UObject* WorldContext);

	virtual void Tick(float DeltaSeconds) override;

	/** Begins with this scene (0 to 24) of the campaign. The city has to be the one of its act. */
	void Play(int32 Number);
	bool IsOn() const { return bOn; }
	/** No more scenes: an act is over, or the player has something else in mind. */
	void Stop();

	int32 GetAct() const { return Act; }
	int32 GetScene() const { return Scene; }
	int32 GetNumber() const { return TTTale::LevelOf(Act, Scene); }
	/** The level of the maze and of the player. */
	int32 GetLevel() const { return TTTale::LevelOfAct(Act); }
	int32 GetVault() const { return Act + 1; }
	/** This scene is played in the maze, by the rules of every vault. */
	bool IsVault() const { return Now().What == TTTale::Goal::Vault; }
	/** The torch has not been found yet. */
	bool IsDark() const { return bOn && !Act && !Scene && !Run.Got; }
	/** The act is over, and the page about it is due. */
	bool IsFinished() const { return bFinished; }

	/** The player went down, or the time is over: the scene begins once more. False: that belongs to the rules of the vault. */
	bool Again(const TCHAR* Text = TEXT("TIME REWINDS"));
	/** Before and after the player stands at the beginning of the scene again. */
	void Prepare();
	void Returned();

	/** What the use key would do with somebody; empty = as always. */
	FString GetPrompt(const ATTPedestrian* Who) const;
	bool Talk(ATTPedestrian* Who);
	/** Nobody lives on the seventh floor, and nobody walks about where a scene is played. */
	bool IsEmpty(int32 House, int32 Level) const;
	/** A machine of a scene that sees nobody: up or down to the player, floor by floor. */
	void Hunt(ATTRobber& M, float DeltaSeconds);
	/** Shots at the machines of a scene are nobody's business. */
	bool Excuses(TTLogic::Crime Crime, const FVector& Where) const;
	/** The player has fired: some stars ask for a quiet way. */
	void NoteShot() { Run.Shots += bOn ? 1 : 0; }
	/** Nothing else lies where something of the story is. */
	bool Holds(const FVector& Where) const;

	// ---- what the screen shows ----
	FString GetTitle() const;
	/** Empty in the vault: there it is as always. */
	FString GetObjective() const;
	TArray<FTTErrandMark> GetMarks() const;
	/** One more thing to do in this scene, and whether it can still be done. */
	FString GetStarText() const;
	bool HasStar() const;
	/** The title of a scene over the picture. Dark: how black the picture is, at the beginning of an act. */
	struct FCard { FString Head, Title, Text; float Share = 0.f, Dark = 0.f; };
	bool GetCard(FCard& Out) const;

	// ---- for the tests ----
	const TTTale::Run& GetRun() const { return Run; }
	const std::vector<TTTale::Place>& GetPlaces() const { return Places; }
	ATTGuest* GetPerson() const { return Person.Get(); }
	int32 GetHome() const { return Home; }
	unsigned GetKept() const;
	/** Things that still have to be found: numbers of GetPlaces(). */
	TArray<int32> GetThings() const;
	/** The machines that came for this scene and still stand. */
	int32 CountCrew() const;
	/** Rosa's tapes that still lie in the house, and where. */
	struct FTape { int32 Number = 0; TTTale::Place At; };
	const TArray<FTape>& GetTapes() const { return Lying; }
	FVector GetTapeSpot(const FTape& T) const { return Stand(T.At); }
	double GetPar() const { return Par; }
	/** How often the last guard has gone back in time. */
	int32 GetGuardRewinds() const { return GuardHad; }

private:
	const TTTale::Scene& Now() const { return TTTale::SceneOf(Act, Scene); }
	ATTGameMode* GameMode() const;
	bool IsExplorer() const;
	/** The house it is about; INDEX_NONE in the vault. */
	int32 GetHouse() const;
	/** In the house of the scene; for a roof also in the street in front of it, so that they can be seen up there. */
	bool IsThere() const;
	FVector Stand(const TTTale::Place& Where) const;
	FVector FrontOf(int32 House) const;

	void Begin(int32 InScene, bool bFirst);
	/** Everything as at the beginning of the scene. */
	void Set();
	void Say(TTTale::When At, bool bRecap = false);
	/** Whoever comes close to a tape hears that something is running there. */
	void Listen(const FVector& Here);
	void ShowTapes();
	/** The guard of the last roof goes back in time, twice. */
	void RewindGuard();
	/** Whoever the scene is about comes to their place as soon as there is a floor. */
	void Invite();
	void Leave();
	void Send(TTWeapons::RobberType Type);
	void Come(TTTale::Event What);
	void ShowThings();
	void SendCrewAway();
	void KeepBest(int32 NextScene);

	bool bOn = false, bFinished = false;
	int32 Act = 0, Scene = 0, Home = INDEX_NONE;
	TTTale::Run Run;
	std::vector<TTHouse::House> All;
	std::vector<TTTale::Place> Places;
	bool bTaken[3] = {};
	TWeakObjectPtr<ATTGuest> Person;
	bool bAwaits = false; // somebody has to stand there
	bool bFell = false;
	FVector Back = FVector::ZeroVector;
	float Wait = 0.f;
	float CardAge = 100.f;
	bool bWakes = false;
	/** The task is shown when the title is gone. */
	bool bTaskDue = false;
	TMap<TWeakObjectPtr<ATTRobber>, float> LooksAgain;
	/** For the star of the scene. */
	double Par = 0.0;
	float HealthWas = 0.f;
	TArray<FTape> Lying;
	unsigned Heard = 0;
	struct FPast { float Time; FVector At; };
	TWeakObjectPtr<ATTRobber> Guard;
	int32 GuardHad = 0;
	TArray<FPast> GuardWas;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Shapes[3];

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Lights[3];

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> TapeShapes[TTTale::TapesInAct];
};
