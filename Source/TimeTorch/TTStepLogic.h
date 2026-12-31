// What people walk on, and how that sounds. Plain C++ without Unreal headers; the table goes to site/play/data.mjs, the recordings are made by Scripts/sounds.py.
#pragma once

#include "TTHouseLogic.h"
#include "TTMapLogic.h"
#include <string>

namespace TTSteps
{
	constexpr const char* Stone = "S_Step";
	constexpr const char* Rubble = "S_Rubble";
	/** cm: so near a hole in a wall its pieces lie on the ground. */
	constexpr double RubbleReach = 130.0;

	/** How somebody else is heard who walks near the player: machines have feet of metal, zombies drag theirs, people sound like the ground. */
	struct Tread
	{
		const char* Step;  // null: that of the ground
		double Stride;     // cm between two steps
		double Loud;       // at the feet, 0 to 1
	};
	inline Tread TreadOf(bool bMachine, bool bZombie)
	{
		return bZombie ? Tread{"S_Drag", 66.0, 0.42} : bMachine ? Tread{"S_BotStep", 82.0, 0.5} : Tread{nullptr, 80.0, 0.26};
	}
	/** cm: so far one hears steps, on the same floor of a house and on the next ones. */
	constexpr double Ears = 1700.0, EarsUp = 510.0;
	/** Through a ceiling only so much of it is heard. */
	constexpr double ThroughFloor = 0.45;
	/** Seconds between any two of these steps: a crowd rustles, it does not drum. */
	constexpr double Gap = 0.085;
	/** cm/s: who falls faster hears the wind. */
	constexpr double Rush = 600.0;

	/** Between hedges grass grows, between walls of steel there are plates. */
	inline const char* InMaze(int Tier) { return Tier == 0 ? "S_Grass" : Tier == 3 ? "S_Steel" : Stone; }
	/** Tiles in the law office, the hospital and the police station, wood in shops and cafes. */
	inline const char* InHouse(TTHouse::Kind K)
	{
		return K == TTHouse::Kind::Lobby || K == TTHouse::Kind::Hospital || K == TTHouse::Kind::Station ? "S_Tile" : "S_Wood";
	}
	/** The streets, which roofs sound like, and the lawns of a map: wet in the rain, in winter both are white, in the desert and under the volcano it crunches beside the paving. */
	inline const char* Outside(const TTMap::Map& M, bool bGrass)
	{
		if (M.View.Snow > 0.5) return "S_Snow";
		if (!bGrass) return M.View.Weather == TTMap::Air::Rain ? "S_Wet" : Stone;
		return M.View.Weather == TTMap::Air::Dust || M.View.Weather == TTMap::Air::Ash || M.View.Kind == TTMap::Trees::Rock ? "S_Sand" : "S_Grass";
	}
	/** An empty shell rings only where it is hard. */
	inline bool IsHard(const std::string& Step) { return Step != "S_Grass" && Step != "S_Snow" && Step != "S_Sand"; }
}
