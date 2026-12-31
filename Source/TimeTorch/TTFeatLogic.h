#pragma once

// What the game counts, and the achievements that follow from it. Pure C++ rules without engine types; the offline tests compile
// this file directly and the browser edition gets the same tables.

#include <algorithm>
#include <string>
#include <vector>

namespace TTFeat
{
	/** What is counted. The order is part of the saved profile: new ones only at the end. */
	enum class Count : int
	{
		Machines,  // switched off
		Guards,    // of these, vault guards
		Zombies,   // sent home
		Specials,  // machines and zombies of the special kinds
		Rivals,    // in the battle royale
		Vaults,    // secured
		Unhurt,    // secured without losing any health
		Masters,   // secured on a level of MASTER
		Maps,      // a bit for each map where a vault was secured
		Crowns,    // battles royale won
		Matches,   // battles royale played to the end
		Errands,   // done for somebody
		Robberies, // stopped
		Photos,
		Leaps,     // out of a window
		Walls,     // pieces of walls broken out
		Far,       // machines and zombies beaten from far away
		Shots,
		Hits,
		Downs,     // times the player went down
		Seconds,   // played
		Acts,      // of the campaign, a bit for each
		Stars,     // a bit for each scene
		Tapes,     // a bit for each
		Stories,   // people whose story was heard, a bit for each (TTScriptLogic.h)
		Num
	};
	constexpr int Counts = (int)Count::Num;
	/** From this distance on it is a long shot (cm). */
	constexpr double FarShot = 6000.0;
	constexpr int Most = 1000000000;

	struct Feat { const char* Title; const char* Text; Count What; int Need; bool bWeapons; };
	inline const std::vector<Feat>& Feats()
	{
		static const std::vector<Feat> All = {
			{"FIRST COIN", "Secure a vault", Count::Vaults, 1, false},
			{"KEEPER OF TIME", "Secure 10 vaults", Count::Vaults, 10, false},
			{"MINT", "Secure 50 vaults", Count::Vaults, 50, false},
			{"UNTOUCHED", "Secure a vault without losing any health", Count::Unhurt, 1, true},
			{"MASTER KEY", "Secure a vault on a level of MASTER", Count::Masters, 1, true},
			{"TRAVELLER", "Secure vaults on 3 different maps", Count::Maps, 3, false},
			{"WORLD TOUR", "Secure vaults on all 13 maps", Count::Maps, 13, false},
			{"OFF SWITCH", "Switch off 100 machines", Count::Machines, 100, true},
			{"SCRAP YARD", "Switch off 1000 machines", Count::Machines, 1000, true},
			{"GUARD DOWN", "Switch off 10 vault guards", Count::Guards, 10, true},
			{"SPECIALIST", "Beat 25 machines or zombies of the special kinds", Count::Specials, 25, true},
			{"GOOD NIGHT", "Send 100 zombies home", Count::Zombies, 100, true},
			{"LONG SHOT", "Beat 5 of them from 60 metres or more", Count::Far, 5, true},
			{"RIVALRY", "Beat 50 rivals in battles royale", Count::Rivals, 50, true},
			{"LAST ONE STANDING", "Win a battle royale", Count::Crowns, 1, true},
			{"THREE CROWNS", "Win 3 battles royale", Count::Crowns, 3, true},
			{"GOOD NEIGHBOUR", "Do 5 errands for people in the city", Count::Errands, 5, false},
			{"NOT TODAY", "Stop 3 robberies", Count::Robberies, 3, true},
			{"GOOD LISTENER", "Hear the stories of 12 people", Count::Stories, 12, false},
			{"SAY CHEESE", "Take 5 photos", Count::Photos, 5, false},
			{"OUT OF THE WINDOW", "Jump out of 10 windows", Count::Leaps, 10, false},
			{"DEMOLITION", "Break 25 holes into walls", Count::Walls, 25, true},
			{"FULL SHIFT", "Play for 5 hours", Count::Seconds, 5 * 3600, false},
			{"EIGHT PAST SEVEN", "Play all five acts of the campaign", Count::Acts, 5, false},
			{"FIVE STARS", "Earn 5 stars in the campaign", Count::Stars, 5, false},
			{"EVERY STAR", "Earn the star of all 25 scenes", Count::Stars, 25, false},
			{"A VOICE ON TAPE", "Find all 10 tapes", Count::Tapes, 10, false},
		};
		return All;
	}

	/** Some counts are bits: each thing counts once. */
	constexpr bool IsBits(Count C) { return C == Count::Maps || C == Count::Acts || C == Count::Stars || C == Count::Tapes || C == Count::Stories; }
	inline int Worth(Count C, int Saved)
	{
		if (!IsBits(C)) return std::max(0, Saved);
		int N = 0;
		for (unsigned Bits = (unsigned)Saved; Bits; Bits &= Bits - 1) ++N;
		return N;
	}
	inline bool Has(const Feat& F, int Saved) { return Worth(F.What, Saved) >= F.Need; }
	/** After counting; bits are added, everything else is summed up. */
	inline int Add(Count C, int Saved, int By) { return IsBits(C) ? Saved | By : std::min(Most, std::max(0, Saved) + std::max(0, By)); }

	/** The lines of the records screen, in this order. Accuracy is worked out from shots and hits. */
	struct Line { const char* Title; Count What; bool bWeapons; };
	inline const std::vector<Line>& Lines()
	{
		static const std::vector<Line> All = {
			{"Vaults secured", Count::Vaults, false}, {"Maps with a secured vault", Count::Maps, false}, {"Machines switched off", Count::Machines, true}, {"Zombies sent home", Count::Zombies, true},
			{"Rivals beaten", Count::Rivals, true}, {"Battles royale won", Count::Crowns, true}, {"Errands done", Count::Errands, false}, {"Robberies stopped", Count::Robberies, true},
			{"Stories heard", Count::Stories, false}, {"Stars of the campaign", Count::Stars, false}, {"Tapes found", Count::Tapes, false},
			{"Accuracy", Count::Hits, true}, {"Times gone down", Count::Downs, true}, {"Time played", Count::Seconds, false}};
		return All;
	}
	/** Percent. */
	inline int Accuracy(int Shots, int Hits) { return Shots <= 0 ? 0 : std::min(100, (int)((100LL * std::max(0, Hits) + Shots / 2) / Shots)); }

	inline std::string TimeText(int Seconds)
	{
		const int Minutes = std::max(0, Seconds) / 60;
		return Minutes < 60 ? std::to_string(Minutes) + " min" : std::to_string(Minutes / 60) + " h " + std::to_string(Minutes % 60) + " min";
	}
	/** What stands at the right of a line. */
	inline std::string Value(Count C, int Saved, int Shots)
	{
		if (C == Count::Hits) return Shots <= 0 ? "-" : std::to_string(Accuracy(Shots, Saved)) + " %";
		return C == Count::Seconds ? TimeText(Saved) : std::to_string(Worth(C, Saved));
	}
	/** How far an achievement is. */
	inline std::string Progress(const Feat& F, int Saved)
	{
		if (Has(F, Saved)) return "DONE";
		if (F.What == Count::Seconds) return std::to_string(std::max(0, Saved) / 3600) + " / " + std::to_string(F.Need / 3600) + " h";
		return std::to_string(Worth(F.What, Saved)) + " / " + std::to_string(F.Need);
	}
} // namespace TTFeat
