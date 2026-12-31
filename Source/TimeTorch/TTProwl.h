#pragma once

#include "CoreMinimal.h"
#include "TTMindLogic.h"

#include <vector>

class APawn;
class ATTRobber;

/**
 * Monsters in the houses: they go in, rage from floor to floor, look for the player there and leave again, also through the windows.
 * The rules are in TTMindLogic.h; site/play/prowl.mjs does the same in the browser edition. Every machine, zombie and rival has one of these.
 */
class TIMETORCH_API FTTProwl
{
public:
	explicit FTTProwl(ATTRobber& In) : Me(In) {}

	/** Walks to a place, through a window if that is much shorter. Returns how far it still is, as MoveTowards does. */
	float Go(const FVector& Where, float DeltaSeconds);
	/** Into a house, or on through the one where it is. Seeks: looks for the player there, on the floor where they were. */
	bool Start(int32 House, const FVector* Seeks = nullptr);
	/** Somebody who saw the player and does not any more: into the house where the player must be. False when that is no house. */
	bool Seek(const FVector& Where);
	/** Badly hurt, and running: into the nearest house, where nobody sees it. */
	bool Shelter();
	/** One step of a visit. False when it is over. */
	bool Step(float DeltaSeconds);
	void End();
	bool IsVisiting() const { return bVisits; }
	/** What it is about, for the logs of the tests. */
	FString Describe() const;
	/** Strikes at what stands there. */
	bool IsRaging() const { return bVisits && bFacing && Most > 0; }
	int32 GetHouse() const { return House; }

	// ---- somebody shoots at it out of a house or from its roof ----
	/** Hit from there. After a moment it knows from where. False when that place is no house. */
	bool Struck(const FVector& From);
	/** It hears a shot there, or the others tell it: that takes longer. */
	bool Hear(const FVector& From);
	/** It sees them now: no question any more. */
	void Sees(const FVector& Where);
	/** Something to do about them, or on the way through their house. */
	bool IsBusy() const { return Mark.bOn || (bVisits && bSeeks); }
	bool IsStorming(int32 In) const { return bVisits && bSeeks ? House == In : Mark.bOn && Mark.bStorms && Mark.House == In; }
	bool IsStorming() const { return (bVisits && bSeeks) || (Mark.bOn && Mark.bStorms); }
	/** It looks around, shoots at the window, takes cover from it, or goes in and up the stairs. False when it has nothing to do (any more). */
	bool Chase(float DeltaSeconds);
	void Forget();
	/** So much further than usual it sees and shoots: it knows where to look. */
	float GetReach() const;
	/** Badly hurt or with an empty weapon, in front of somebody in a room or in the street: out of sight for a moment. True while it does that. */
	bool Withdraw(const APawn* Target, float DeltaSeconds);

private:
	void Decide();
	/** The place on another floor that is nearest to where it looks now. */
	void LookOn(int32 Level);
	bool Storm(float DeltaSeconds);
	/** Not one after the other through the door. */
	bool Waits(float DeltaSeconds);
	bool Answer(float DeltaSeconds);
	bool Cover(const FVector& Eye, float Again, float DeltaSeconds);
	/** The nearest place that somebody does not see from there. */
	bool FindCover(const FVector& Eye, FVector& Out, bool& bOutLow) const;
	void Next();
	bool IsHeld(float DeltaSeconds);
	void FindWindow(const FVector& Where);
	/** The direction of what stands next to a place. */
	FVector ThingAt(const TTMind::Stop& S) const;
	void Strike(const TTMind::Stop& S);

	ATTRobber& Me;
	bool bVisits = false, bSeeks = false, bFacing = false;
	int32 House = INDEX_NONE, K = 0, Blows = 0, Most = 0;
	std::vector<TTMind::Stop> Stops;
	FVector Back = FVector::ZeroVector, Facing = FVector::ForwardVector;
	float NextBlow = 0.f, Until = 0.f, Stuck = 0.f;
	/** The window on the way. */
	bool bWindow = false;
	int32 WindowHouse = INDEX_NONE;
	TTHouse::Home::Window Window;
	float LookIn = 0.f;

	/** Where the shots come from, as far as it knows. */
	struct FMark
	{
		bool bOn = false, bDecided = false, bSure = false, bStorms = false;
		int32 House = INDEX_NONE, Level = 0;
		FVector At = FVector::ZeroVector; // the middle of somebody who stands there
		float Knows = 0.f, Until = 0.f, Pin = 0.f, Waited = 0.f;
		int32 Guess = 0, More = 0; // the floor where it looked first, and how many beside it since then
		int32 Tries = 0;    // so often it got no further on the way in, and
		float Aside = 0.f;  // until then it steps aside
	};
	FMark Mark;
	bool bCovers = false, bLine = false, bLow = false; // it crouches there
	FVector CoverAt = FVector::ZeroVector;
	float CoverUntil = 0.f, BraveUntil = 0.f, LineIn = 0.f;
};

/** Sends those around the player into the houses, a few at a time. */
struct TIMETORCH_API FTTProwlers
{
	/** Now and then one of those who may goes into a house; first of all into the one where the player is. */
	void Update(const UObject* WorldContext, float DeltaSeconds, const TArray<ATTRobber*>& All, TFunctionRef<bool(const ATTRobber&)> May, float Pause = 1.f);
	/** A place in a house around the player where one of them can come up unseen. */
	static bool Hideout(const UObject* WorldContext, FVector& Where, int32& House);
	/** The level that is played now: it says how clever they are. */
	static int32 LevelNow(const UObject* WorldContext);

private:
	float Wait = 2.f;
};
