#pragma once

#include "CoreMinimal.h"
#include "TTMindLogic.h"

#include <vector>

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
	/** Strikes at what stands there. */
	bool IsRaging() const { return bVisits && bFacing && Most > 0; }
	int32 GetHouse() const { return House; }

private:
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
