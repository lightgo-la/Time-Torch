// What the player walks on, and how that sounds. Plain C++ without Unreal headers; the table goes to site/play/data.mjs, the recordings are made by Scripts/sounds.py.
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

	/** Between hedges grass grows, between walls of steel there are plates. */
	inline const char* InMaze(int Tier) { return Tier == 0 ? "S_Grass" : Tier == 3 ? "S_Steel" : Stone; }
	/** Tiles in the law office, the hospital and the police station, wood in shops and cafes. */
	inline const char* InHouse(TTHouse::Kind K)
	{
		return K == TTHouse::Kind::Lobby || K == TTHouse::Kind::Hospital || K == TTHouse::Kind::Station ? "S_Tile" : "S_Wood";
	}
	/** The streets and the lawns of a map: in winter both are white, in the desert and under the volcano it crunches beside the paving. */
	inline const char* Outside(const TTMap::Map& M, bool bGrass)
	{
		if (M.View.Snow > 0.5) return "S_Snow";
		if (!bGrass) return Stone;
		return M.View.Weather == TTMap::Air::Dust || M.View.Weather == TTMap::Air::Ash ? "S_Sand" : "S_Grass";
	}
	/** An empty shell rings only where it is hard. */
	inline bool IsHard(const std::string& Step) { return Step != "S_Grass" && Step != "S_Snow" && Step != "S_Sand"; }
}
