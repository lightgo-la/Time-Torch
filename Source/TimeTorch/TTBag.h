#pragma once

#include "CoreMinimal.h"
#include "TTBagLogic.h"

class ATTGameMode;

/**
 * What the player carries (the rules are in TTBagLogic.h). The bag of the city is saved in the profile. A battle royale has another one,
 * which is empty at the start and forgotten at the end.
 */
class FTTBag
{
public:
	void Init(ATTGameMode* InOwner) { Owner = InOwner; }
	/** A new match. */
	void EmptyForMatch() { Match = 0; }

	int32 GetAll() const;
	int32 Count(TTBag::Good G) const { return TTBag::CountOf(GetAll(), G); }
	/** How many of each kind there is room for. */
	int32 GetRoom() const;
	bool HasBackpack() const;
	bool IsOffered(TTBag::Good G) const;

	/** What would happen to something new. Gives: the health it brings. */
	TTBag::Take Way(TTBag::Good G, float Gives, bool bPaid) const;
	/** Something new, from the ground or from a counter: used at once, kept or left. */
	TTBag::Take Take(TTBag::Good G, float Gives, bool bPaid = false);
	/** Why it cannot be used now; empty = it can. */
	FString Reason(TTBag::Good G) const;
	/** Out of the bag: true when it was used. */
	bool Use(TTBag::Good G);
	/** The key for healing. */
	bool Heal();
	/** On the ground beside the player; it can be taken again after some steps. */
	bool PutDown(TTBag::Good G);

private:
	void Set(int32 All);
	void Apply(TTBag::Good G, float Gives);

	ATTGameMode* Owner = nullptr;
	int32 Match = 0;
	double FullAt = -100.0;
};
