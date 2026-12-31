#pragma once
// What the player can wear, and what has to be earned first. Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web.

#include <string>
#include <vector>

#include "TTStoryLogic.h"

namespace TTWardrobe
{
	// Cap and everything from Glasses on are things that lie around in the city: they can be put on, taken off and put down again.
	enum Slot { Face, Hair, Skin, Outfit, Top, Trousers, Cap, Gun, Glasses, Neck, Back, Vest, Gloves, Shoes, SlotCount };

	enum class Need : int { Nothing, Vaults, Rank, Place, Found };

	/** How the clothes are cut. Rewards are cuts with piping. */
	enum Cut { Jacket, Sweater, TShirt, Suit, Courier, Runner, LastOne, Keeper };

	struct Choice
	{
		const char* Name;
		double R = 0, G = 0, B = 0; // linear colour, where the slot is a colour; for a rewarded outfit the piping
		Need What = Need::Nothing;
		int A = 0;        // Found: the number of the item. Vaults: how many. Rank: from this level on. Place: the worst place that counts
		int Least = 0;    // Rank: at least this one
		double Glow = 0;
		const char* Shape = ""; // of an item: a part of site/play/wear.mjs, here SM_Wear_<Shape>
	};
	inline Choice Item(int Id, const char* Name, const char* Shape, double R, double G, double B) { return {Name, R, G, B, Need::Found, Id, 0, 0, Shape}; }

	inline const char* SlotName(int S)
	{
		static const char* Names[SlotCount] = {"FACE", "HAIR", "SKIN", "OUTFIT", "TOP", "TROUSERS", "HAT", "WEAPONS", "GLASSES", "NECK", "BACK", "VEST", "GLOVES", "SHOES"};
		return Names[S >= 0 && S < SlotCount ? S : 0];
	}

	/** The first of each list is what the player wears at the start. */
	inline const std::vector<Choice>& Choices(int S)
	{
		using TTStory::Rank;
		constexpr int Normal = TTStory::StepsPerTier, Hard = 2 * TTStory::StepsPerTier;
		static const std::vector<Choice> All[SlotCount] = {
			{{"ONE"}, {"TWO"}, {"THREE"}, {"FOUR"}, {"FIVE"}, {"SIX"}, {"SEVEN"}, {"EIGHT"}}, // see TTFace::Owns
			{{"COPPER", 0.16, 0.045, 0.015}, {"BLACK", 0.012, 0.009, 0.008}, {"DARK BROWN", 0.035, 0.018, 0.010}, {"BROWN", 0.11, 0.055, 0.025},
				{"BLONDE", 0.33, 0.21, 0.09}, {"GREY", 0.22, 0.21, 0.20}, {"WHITE", 0.55, 0.53, 0.50}, {"BLUE", 0.02, 0.07, 0.22}},
			{{"WARM", 0.60, 0.30, 0.155}, {"PALE", 0.72, 0.46, 0.34}, {"LIGHT", 0.62, 0.38, 0.25}, {"OLIVE", 0.44, 0.25, 0.13}, {"BROWN", 0.24, 0.115, 0.055}, {"DARK", 0.095, 0.042, 0.022}},
			{{"OPEN JACKET"}, {"SWEATER"}, {"T-SHIRT"}, {"SUIT"},
				{"COURIER", 0.62, 0.64, 0.66, Need::Vaults, 3},
				{"VAULT RUNNER", 0.72, 0.46, 0.10, Need::Rank, Normal, static_cast<int>(Rank::A)},
				{"LAST ONE", 1.0, 0.09, 0.04, Need::Place, 1, 0, 3.0},
				{"TIME KEEPER", 1.0, 0.50, 0.12, Need::Rank, Hard, static_cast<int>(Rank::S), 2.5}},
			{{"ORANGE", 0.50, 0.15, 0.035}, {"RED", 0.38, 0.03, 0.025}, {"YELLOW", 0.55, 0.36, 0.04}, {"GREEN", 0.06, 0.19, 0.075}, {"TEAL", 0.025, 0.20, 0.21},
				{"BLUE", 0.04, 0.11, 0.36}, {"PURPLE", 0.16, 0.055, 0.27}, {"WHITE", 0.62, 0.61, 0.58}, {"GREY", 0.17, 0.175, 0.185}, {"BLACK", 0.018, 0.019, 0.022}},
			{{"BLUE JEANS", 0.10, 0.16, 0.32}, {"DARK JEANS", 0.028, 0.045, 0.095}, {"BLACK", 0.018, 0.018, 0.021}, {"GREY", 0.15, 0.155, 0.165}, {"SAND", 0.37, 0.27, 0.15}, {"OLIVE", 0.10, 0.12, 0.05}, {"WINE", 0.17, 0.025, 0.035}},
			{{"NONE"}, {"BLACK", 0.018, 0.018, 0.021}, {"RED", 0.40, 0.03, 0.025}, {"NAVY", 0.02, 0.045, 0.14}, {"SAND", 0.42, 0.31, 0.17}, {"WHITE", 0.65, 0.64, 0.61},
				Item(0, "BEANIE", "Beanie", 0.42, 0.035, 0.03), Item(1, "HARD HAT", "HardHat", 0.75, 0.42, 0.02), Item(2, "TOP HAT", "TopHat", 0.02, 0.02, 0.023), Item(3, "HEADPHONES", "Headphones", 0.05, 0.30, 0.55)},
			{{"STANDARD"}, {"BLACK", 0.035, 0.036, 0.040}, {"SAND", 0.42, 0.31, 0.18}, {"GREEN", 0.10, 0.14, 0.06},
				{"COPPER", 0.62, 0.24, 0.10, Need::Vaults, 5},
				{"GOLD", 0.90, 0.60, 0.16, Need::Rank, Hard, static_cast<int>(Rank::A)},
				{"EMBER", 1.0, 0.20, 0.02, Need::Place, 10, 0, 2.2}},
			{{"NONE"}, Item(4, "SUNGLASSES", "Shades", 0.02, 0.02, 0.022), Item(5, "ROUND GLASSES", "RoundGlasses", 0.60, 0.40, 0.10), Item(6, "GOGGLES", "Goggles", 0.10, 0.11, 0.12)},
			{{"NONE"}, Item(7, "RED SCARF", "Scarf", 0.45, 0.03, 0.03), Item(8, "BLUE SCARF", "Scarf", 0.03, 0.11, 0.35), Item(9, "GOLD CHAIN", "Chain", 0.85, 0.55, 0.12)},
			{{"NONE"}, Item(10, "BACKPACK", "Backpack", 0.02, 0.23, 0.24), Item(11, "GUITAR CASE", "GuitarCase", 0.05, 0.03, 0.025), Item(12, "ROCKET PACK", "RocketPack", 0.55, 0.05, 0.03)},
			{{"NONE"}, Item(13, "PUFFER VEST", "Puffer", 0.20, 0.06, 0.32), Item(14, "LIFE JACKET", "LifeJacket", 0.75, 0.05, 0.01), Item(15, "TACTICAL VEST", "TacticalVest", 0.06, 0.075, 0.045)},
			{{"NONE"}, Item(16, "LEATHER GLOVES", "Gloves", 0.07, 0.035, 0.018), Item(17, "WHITE GLOVES", "Gloves", 0.68, 0.67, 0.64), Item(18, "RED GLOVES", "Gloves", 0.45, 0.03, 0.025)},
			{{"PLAIN"}, Item(19, "RED SNEAKERS", "Shoes", 0.50, 0.03, 0.025), Item(20, "BLACK BOOTS", "Shoes", 0.016, 0.015, 0.015), Item(21, "GOLD SNEAKERS", "Shoes", 0.72, 0.46, 0.10)},
		};
		return All[S >= 0 && S < SlotCount ? S : 0];
	}
	inline int CountOf(int S) { return static_cast<int>(Choices(S).size()); }

	/** What was reached so far on this computer. */
	struct Progress
	{
		int Vaults = 0;
		int Ranks[TTStory::LevelCount] = {}; // best rank on each level
		int Place = 0;                       // best place in a battle royale, 0 = none yet
		unsigned Found = 0;                  // a bit for each item the player owns
	};

	inline bool IsOpen(const Choice& C, const Progress& P)
	{
		switch (C.What)
		{
		case Need::Vaults: return P.Vaults >= C.A;
		case Need::Found: return (P.Found >> C.A & 1u) != 0;
		case Need::Place: return P.Place > 0 && P.Place <= C.A;
		case Need::Rank:
			for (int K = C.A; K < TTStory::LevelCount; ++K) if (P.Ranks[K] >= C.Least) return true;
			return false;
		default: return true;
		}
	}

	/** How to earn it; empty when it is free. */
	inline std::string HowTo(const Choice& C)
	{
		switch (C.What)
		{
		case Need::Vaults: return "Secure " + std::to_string(C.A) + " vaults.";
		case Need::Found: return "Find it in the city or in a vault. Some machines carry one as well.";
		case Need::Place: return C.A == 1 ? "Win a battle royale." : "Be one of the last " + std::to_string(C.A) + " in a battle royale.";
		case Need::Rank: return std::string("Reach rank ") + TTStory::RankName(static_cast<TTStory::Rank>(C.Least)) + " in a vault on " + TTStory::LevelFor(C.A).Name + " or higher.";
		default: return "";
		}
	}

	/** The next choice. Without weapons there is no battle royale, so what comes from there is left out. */
	inline int Next(int S, int At, int By, bool bExplorer)
	{
		const int N = CountOf(S), Step = By < 0 ? N - 1 : 1;
		for (int K = (At + Step) % N; K != At; K = (K + Step) % N) if (!bExplorer || Choices(S)[K].What != Need::Place) return K;
		return At;
	}

	/** Names of what became open between two moments. */
	inline std::vector<std::string> Earned(const Progress& Before, const Progress& After)
	{
		std::vector<std::string> Out;
		for (int S = 0; S < SlotCount; ++S)
			for (const Choice& C : Choices(S)) if (!IsOpen(C, Before) && IsOpen(C, After)) Out.push_back(std::string(C.Name) + (S == Gun ? " WEAPONS" : ""));
		return Out;
	}

	// ---- things that lie around ----------------------------------------------------------------------
	constexpr int ItemCount = 22;
	constexpr int InCity = 14;       // so many lie in the streets
	constexpr int MachineChance = 6; // one machine in so many carries one
	/** Slot and choice of an item. */
	struct Place { int Slot = 0, Choice = 0; };
	inline Place PlaceOf(int Id)
	{
		for (int S = 0; S < SlotCount; ++S)
			for (int K = 0; K < CountOf(S); ++K) if (Choices(S)[K].What == Need::Found && Choices(S)[K].A == Id) return {S, K};
		return {};
	}
	/** Which item is put down next: one that is neither owned nor lying around, else any that is not owned, else any. */
	inline int NextItem(unsigned Found, unsigned Lying, unsigned Roll)
	{
		for (const unsigned Not : {Found | Lying, Found, 0u})
		{
			int Left = 0;
			for (int K = 0; K < ItemCount; ++K) Left += !(Not >> K & 1u);
			if (!Left) continue;
			int N = static_cast<int>(Roll % static_cast<unsigned>(Left));
			for (int K = 0; K < ItemCount; ++K) if (!(Not >> K & 1u) && N-- == 0) return K;
		}
		return 0;
	}
	/** Which slot the key for taking off empties: what was put on last, else from the outside to the inside. -1 = nothing to take off. Look: a choice for each slot. */
	template <typename List> int SlotToEmpty(const List& Look, int Last)
	{
		for (const int S : {Last, (int)Back, (int)Vest, (int)Neck, (int)Glasses, (int)Cap, (int)Gloves, (int)Shoes})
			if (S >= 0 && S < SlotCount && Look[S] < CountOf(S) && Choices(S)[Look[S]].What == Need::Found) return S;
		return -1;
	}
	/** The rows of the character window, from head to foot. */
	inline const std::vector<int>& ThingSlots() { static const std::vector<int> All = {Cap, Glasses, Neck, Back, Vest, Gloves, Shoes}; return All; }
	/** Choosing a thing puts it on, choosing it again takes it off. */
	inline int Toggled(int At, int Chosen) { return At == Chosen ? 0 : Chosen; }
	/** How many of the things the player owns. */
	inline int CountFound(unsigned Found) { int N = 0; for (int K = 0; K < ItemCount; ++K) N += static_cast<int>(Found >> K & 1u); return N; }
	/** The wardrobe has two pages: the body and its clothes, and things to put on. */
	inline bool IsThing(int S) { return S == Cap || S > Gun; }

	/** Piping: 0 none, 1 bands around chest and arms, 2 along the edges and the trousers. */
	inline int PipingOf(int C) { return C == Courier || C == LastOne ? 1 : C == Runner || C == Keeper ? 2 : 0; }
	inline bool IsSuit(int C) { return C == Suit || C == Keeper; }
	inline bool IsOpenJacket(int C) { return C == Jacket || C == Runner; }
	inline bool HasShortSleeves(int C) { return C == TShirt; }
}
