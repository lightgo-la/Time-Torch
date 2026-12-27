#pragma once
// What the player carries: goods from the counters, the houses and the ground, to be used when they are needed. There is room for some of each kind only.
// Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web. site/play/bag.mjs is its port; the table goes to site/play/data.mjs.

namespace TTBag
{
	/** The first three help against harm, the others are for the way. */
	enum class Good : unsigned char { Kit, Meal, Pills, Coffee, Vitamins, Oil };
	constexpr int Goods = 6, Healing = 3;

	constexpr int Most = 3, MostWithBackpack = 5; // of each kind
	constexpr int Backpack = 10;                  // its number in TTWardrobeLogic.h

	struct Spec
	{
		const char* Name;
		const char* About;
		int Amount;        // health or seconds
		const char* Shape; // on the ground: SM_<Shape>
	};
	inline const Spec& SpecOf(Good G)
	{
		static const Spec All[Goods] = {
			{"FIRST-AID KIT", "+50 health.", 50, "MedKit"},
			{"SANDWICH", "+40 health.", 40, "Meal"},
			{"PAINKILLERS", "Half of the damage for 90 seconds.", 90, "Pills"},
			{"COFFEE", "You run a quarter faster for 90 seconds.", 90, "Coffee"},
			{"VITAMINS", "You run a quarter faster for three minutes.", 180, "Vitamins"},
			{"TORCH OIL", "The Time Torch is full again.", 0, "Oil"}};
		return All[static_cast<int>(G) % Goods];
	}
	constexpr bool Heals(Good G) { return G == Good::Kit || G == Good::Meal; }
	/** Explorer mode has nothing for a fight. In a battle royale only the kits lie around: nobody sells anything, and the torch does not burn. */
	constexpr bool IsOffered(Good G, bool bExplorer, bool bRoyale) { return bRoyale ? G == Good::Kit : !bExplorer || static_cast<int>(G) >= Healing; }

	// ---- how much there is: one number for all, four bits for each kind ---------------------------------------------------------

	constexpr int CountOf(int Bag, Good G) { return Bag >> 4 * static_cast<int>(G) & 15; }
	/** The backpack has to be worn. In a battle royale everybody has the same room. */
	constexpr int RoomFor(bool bBackpack, bool bRoyale) { return bBackpack && !bRoyale ? MostWithBackpack : Most; }
	constexpr bool Fits(int Bag, Good G, int Room) { return CountOf(Bag, G) < Room; }
	constexpr int With(int Bag, Good G) { return Bag + (1 << 4 * static_cast<int>(G)); }
	constexpr int Without(int Bag, Good G) { return CountOf(Bag, G) > 0 ? Bag - (1 << 4 * static_cast<int>(G)) : Bag; }
	/** What a saved number may be. More than the room without the backpack stays: it was not worn for a moment. */
	inline int Checked(int Bag)
	{
		if (Bag < 0 || Bag >> 4 * Goods) return 0;
		for (int K = 0; K < Goods; ++K) if (CountOf(Bag, static_cast<Good>(K)) > MostWithBackpack) return 0;
		return Bag;
	}

	// ---- what happens to something new -------------------------------------------------------------------------------------------

	enum class Take : unsigned char { Leave, Use, Keep };
	/**
	 * Who is hurt uses it at once; otherwise it goes into the bag. Missing: health that is gone, Heals: what it would give, Torch: 0 to 1.
	 * bPaid: at a counter nobody leaves anything, there it is used when the bag is full and it helps at all.
	 */
	constexpr Take WhatWith(Good G, double Missing, double Gives, double Torch, bool bFits, bool bPaid)
	{
		const bool bNeeded = Heals(G) ? Missing > 0.0 && Missing >= 0.5 * Gives : G == Good::Oil && Torch <= 0.5;
		const bool bHelps = Heals(G) ? Missing > 0.0 : G == Good::Oil ? Torch < 0.995 : true;
		return bNeeded ? Take::Use : bFits ? Take::Keep : bHelps && (bPaid || Heals(G)) ? Take::Use : Take::Leave;
	}
	/** Why somebody would use something for nothing; empty = it helps. Health and Torch: shares from 0 to 1. */
	inline const char* Useless(Good G, double Health, double Torch) { return Heals(G) && Health >= 0.995 ? "You are not hurt." : G == Good::Oil && Torch >= 0.995 ? "Your torch is full." : ""; }

	/** What the key for healing uses: the smaller thing when it is enough. -1 = nothing there, or nothing to heal. */
	constexpr int ToHeal(int Bag, double Missing)
	{
		const bool bKit = CountOf(Bag, Good::Kit) > 0, bMeal = CountOf(Bag, Good::Meal) > 0;
		return Missing <= 0.0 || (!bKit && !bMeal) ? -1 : static_cast<int>(bMeal && (!bKit || Missing <= 40.0) ? Good::Meal : Good::Kit);
	}
}
