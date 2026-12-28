// Time Torch - the maps: which streets, parks and houses a city has, and how it looks.
// Engine-independent like TTCoreLogic.h, which includes this file: the street plan belongs to the map that is in use.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace TTMap
{
	constexpr int Side = 8;          // blocks per side
	constexpr double Unit = 6000.0;  // from street to street (TTLogic::Pitch)

	struct Rgb
	{
		double R = 0.0, G = 0.0, B = 0.0;
	};

	/** What lies between two crossings. Only a street is for cars; paving and lawn are as high as the pavement, a canal has a small bridge at both ends. */
	enum class Way : uint8_t { Street, Paved, Lawn, Canal };
	enum class Trees : uint8_t { Broad, Pine, Palm, Cactus, Bare };
	enum class Air : uint8_t { Clear, Snow, Rain, Petals, Leaves, Dust, Ash };
	/** What one sees beyond the edge of the city. Sea: water on every side; Bay: the same, with towers on the other shore. */
	enum class Outside : uint8_t { Villages, Sea, Peaks, Desert, Towers, Hills, Volcano, Forest, Bay };

	/** Colours are linear. Style letters of houses: S plaster, G glass, B brick, C concrete. */
	struct Look
	{
		const char* Low;                 // styles of the houses up to 12 floors, and of the higher ones
		const char* High;
		Rgb Walls[5];                    // their colours
		double LitFrom, LitTo;           // share of windows with light
		Rgb Ground, Ground2, Dry;        // grass, snow or sand: two shades and the patches
		Rgb Leaf;
		Trees Kind;
		Rgb Pavement, Path;
		double Snow, Wet;                // on the streets: 0 to 1
		Rgb Sun;
		double SunPower, SunHeight, SunTurn; // 1 = the afternoon of the first city; degrees above the horizon; degrees to which the light goes
		double SkyPower;
		Rgb Horizon, Zenith;
		double Haze;                     // 1 = as in the first city
		bool bNight;
		Air Weather;
		double Thick;                    // of what falls: 0 to 1
		Outside Beyond;
	};

	/**
	 * Plan: 17 lines from north to south, 17 letters from west to east. '+' is a crossing; '-' and '|' are streets.
	 * Closed for cars: '=' paving with trees, '.' lawn, '~' canal.
	 * Blocks: '#' four houses, higher in the middle of the city; '1' to '6' four houses by height; 'B' one big hall; 'P' park; 'L' park with a pond; 'W' wood;
	 * 'S' square; 'Y' yard with containers; 'H' hospital; 'C' police.
	 */
	struct Map
	{
		const char* Name;
		const char* Note;
		const char* Plan[17];
		Look View;
	};

	constexpr int Count = 11;

	inline const Map& At(int K)
	{
		static const Map All[Count] = {
			{"TORCH CITY", "The city by the sea where it all began.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|P|#|#|#|#|P|#|#|",
			  "+-+-+-+-+-+-+-+-+",
			  "|#|#|P|#|#|#|C|#|",
			  "+-+-+-+-+-+-+-+-+",
			  "|#|#|#|#|#|P|#|#|",
			  "+-+-+-+-+-+-+-+-+",
			  "|#|#|#|#|#|#|#|P|",
			  "+-+-+-+-+-+-+-+-+",
			  "|#|P|#|#|#|P|#|#|",
			  "+-+-+-+-+-+-+-+-+",
			  "|P|#|#|P|#|#|P|#|",
			  "+-+-+-+-+-+-+-+-+",
			  "|#|H|#|#|#|#|#|#|",
			  "+-+-+-+-+-+-+-+-+",
			  "|#|#|#|P|#|#|#|P|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"", "", {}, 0.20, 0.45, {0.050, 0.088, 0.028}, {0.112, 0.138, 0.048}, {0.20, 0.18, 0.085}, {0.085, 0.135, 0.042}, Trees::Broad, {0.36, 0.35, 0.33}, {0.42, 0.36, 0.27}, 0.0, 0.0,
			  {1.0, 0.82, 0.57}, 1.0, 27.0, 38.0, 1.0, {0.86, 0.87, 0.86}, {0.13, 0.30, 0.62}, 1.0, false, Air::Clear, 0.0, Outside::Villages}},

			{"SNOWFALL HEIGHTS", "A mountain town in deep winter. The lake is frozen, the brick is warm.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|W.W|2|3|3|2|W.W|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|3|3|2|2|3|C|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|W.L.W|3|3|2|P|",
			  "+-+.+.+.+-+-+-+-+",
			  "|3|L.S.L|3|4|3|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|2|3|3|4|3|2|3|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|H|2|W|3|P|3|2|",
			  "+-+-+-+.+-+-+-+-+",
			  "|W|2|3|W|2|3|2|W|",
			  "+.+-+-+-+-+-+-+.+",
			  "|W|2|2|2|3|2|2|W|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"BBSC", "BC", {{0.36, 0.13, 0.08}, {0.45, 0.24, 0.14}, {0.62, 0.55, 0.44}, {0.28, 0.17, 0.12}, {0.50, 0.33, 0.20}}, 0.45, 0.75, {0.66, 0.70, 0.76}, {0.80, 0.83, 0.87}, {0.56, 0.60, 0.68},
			  {0.050, 0.095, 0.060}, Trees::Pine, {0.55, 0.56, 0.59}, {0.60, 0.61, 0.64}, 0.75, 0.15, {1.0, 0.86, 0.70}, 0.62, 17.0, 38.0, 1.1, {0.80, 0.84, 0.90}, {0.34, 0.48, 0.70}, 2.2, false, Air::Snow, 0.8, Outside::Peaks}},

			{"NEON BAY", "Midnight, rain and a thousand lit windows.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|4|5|4|5|5|4|5|4|",
			  "+-+=+-+-+-+-+=+-+",
			  "|5|4|S|5|6|S|4|5|",
			  "+-+-+=+-+-+=+-+-+",
			  "|4|S=4|6|5|4=S|4|",
			  "+-+-+-+-+-+-+-+-+",
			  "|5|5|6|6|6|6|5|C|",
			  "+-+-+-+-+-+-+-+-+",
			  "|5|6|6|5|6|5|6|5|",
			  "+-+-+-+-+-+-+-+-+",
			  "|4|S=5|6|5|5=S|4|",
			  "+-+-+=+-+-+=+-+-+",
			  "|H|4|S|5|5|S|4|5|",
			  "+-+=+-+-+-+-+=+-+",
			  "|P|4|5|4|4|5|4|P|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"CGC", "GGC", {{0.12, 0.13, 0.18}, {0.20, 0.17, 0.26}, {0.09, 0.14, 0.19}, {0.28, 0.27, 0.32}, {0.16, 0.10, 0.20}}, 0.55, 0.85, {0.030, 0.060, 0.030}, {0.060, 0.085, 0.045}, {0.080, 0.075, 0.050},
			  {0.055, 0.110, 0.060}, Trees::Broad, {0.24, 0.24, 0.27}, {0.30, 0.26, 0.33}, 0.0, 0.95, {0.45, 0.58, 1.0}, 0.13, 48.0, 100.0, 0.62, {0.15, 0.09, 0.20}, {0.014, 0.020, 0.055}, 3.0, true, Air::Rain, 1.0, Outside::Bay}},

			{"PALM ISLAND", "White houses, a lagoon and the sea on every side.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|P|1|1|2|2|1|1|P|",
			  "+-+-+-+-+-+-+-+-+",
			  "|1|2|P.L.L.P|C|1|",
			  "+-+-+.+.+.+.+-+-+",
			  "|1|2|L.P.P.L|2|1|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|P|2|3|3|2|P|2|",
			  "+-+.+-+-+-+-+.+-+",
			  "|2|P|3|2|3|2|P|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|1|2|2|S=S|2|2|1|",
			  "+-+-+-+=+=+-+-+-+",
			  "|1|H|2|S=S|2|2|1|",
			  "+-+-+-+-+-+-+-+-+",
			  "|P.P|1|P.P|1|P.P|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"S", "SC", {{0.78, 0.76, 0.70}, {0.80, 0.62, 0.48}, {0.48, 0.70, 0.72}, {0.82, 0.72, 0.44}, {0.76, 0.52, 0.50}}, 0.10, 0.25, {0.080, 0.145, 0.035}, {0.150, 0.200, 0.060}, {0.44, 0.37, 0.22},
			  {0.075, 0.170, 0.040}, Trees::Palm, {0.58, 0.54, 0.46}, {0.62, 0.54, 0.40}, 0.0, 0.0, {1.0, 0.93, 0.80}, 1.15, 56.0, 20.0, 1.05, {0.72, 0.86, 0.92}, {0.05, 0.28, 0.66}, 0.6, false, Air::Clear, 0.0, Outside::Sea}},

			{"DUST CREEK", "A desert town with low clay houses. The wind carries the sand through the streets.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|W.W|1|1|1|1|W.W|",
			  "+.+-+-+-+-+-+-+.+",
			  "|W|1|1|2|2|1|1|W|",
			  "+-+-+-+-+-+-+-+-+",
			  "|1|1|S=2|2=S|1|1|",
			  "+-+-+=+-+-+=+-+-+",
			  "|1|2|2|3|3|2|2|1|",
			  "+-+-+-+-+-+-+-+-+",
			  "|H|2|2|3|S|2|C|1|",
			  "+-+-+=+-+-+=+-+-+",
			  "|1|1|S=2|2=S|1|1|",
			  "+-+-+-+-+-+-+-+-+",
			  "|W|1|1|2|2|1|1|W|",
			  "+.+-+-+-+-+-+-+.+",
			  "|W.W|1|B|B|1|W.W|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"SSB", "SC", {{0.58, 0.38, 0.22}, {0.66, 0.48, 0.30}, {0.50, 0.28, 0.16}, {0.70, 0.56, 0.38}, {0.46, 0.33, 0.24}}, 0.08, 0.20, {0.42, 0.29, 0.16}, {0.54, 0.40, 0.24}, {0.36, 0.21, 0.11},
			  {0.095, 0.150, 0.055}, Trees::Cactus, {0.50, 0.41, 0.30}, {0.54, 0.40, 0.26}, 0.0, 0.0, {1.0, 0.84, 0.60}, 1.15, 44.0, 60.0, 0.95, {0.90, 0.74, 0.52}, {0.28, 0.42, 0.62}, 2.2, false, Air::Dust, 0.7, Outside::Desert}},

			{"CANAL QUARTER", "Four canals, a bridge at every corner and the sun just up.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|2|3~2|3|3|2~3|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|2~3|P|2|3~2|C|",
			  "+~+~+~+-+-+~+~+~+",
			  "|2|3~2|3|3|2~3|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|P~3|2|3|3~P|3|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|3~2|3|S|2~3|2|",
			  "+~+~+~+-+-+~+~+~+",
			  "|3|H~3|2|3|3~2|3|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|3~2|P|2|2~3|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|P|2~3|3|3|3~2|P|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"BSBS", "BC", {{0.42, 0.16, 0.09}, {0.66, 0.44, 0.22}, {0.55, 0.23, 0.15}, {0.70, 0.60, 0.42}, {0.34, 0.20, 0.15}}, 0.25, 0.50, {0.045, 0.100, 0.030}, {0.095, 0.150, 0.050}, {0.16, 0.17, 0.075},
			  {0.070, 0.140, 0.045}, Trees::Broad, {0.40, 0.36, 0.32}, {0.44, 0.33, 0.25}, 0.0, 0.25, {1.0, 0.80, 0.58}, 0.9, 20.0, -42.0, 1.05, {0.92, 0.84, 0.76}, {0.30, 0.46, 0.70}, 1.6, false, Air::Clear, 0.0, Outside::Hills}},

			{"CHERRY HILL", "Spring. The streets belong to walkers, the wind to the blossom.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|2|1|2|P.P|2|1|2|",
			  "+-+-+-+.+.+-+-+-+",
			  "|1|P|2|L.L|2|P|1|",
			  "+-+.+-+-+-+-+.+-+",
			  "|2|P|3=3|3=3|P|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2=2=3|2|S|3=2=2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2=2=3|3|2|3=2=C|",
			  "+-+-+-+-+-+-+-+-+",
			  "|H|P|3=2|3=3|P|2|",
			  "+-+.+-+-+-+-+.+-+",
			  "|1|P|2|L.L|2|P|1|",
			  "+-+-+-+.+.+-+-+-+",
			  "|2|1|2|P.P|2|1|2|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"SSC", "SC", {{0.72, 0.68, 0.62}, {0.30, 0.20, 0.15}, {0.62, 0.52, 0.44}, {0.76, 0.66, 0.60}, {0.42, 0.40, 0.42}}, 0.18, 0.35, {0.060, 0.120, 0.032}, {0.125, 0.180, 0.055}, {0.42, 0.25, 0.27},
			  {0.62, 0.27, 0.36}, Trees::Broad, {0.46, 0.43, 0.41}, {0.50, 0.42, 0.36}, 0.0, 0.0, {1.0, 0.90, 0.78}, 1.0, 38.0, 38.0, 1.05, {0.93, 0.84, 0.86}, {0.30, 0.52, 0.80}, 1.0, false, Air::Petals, 0.7, Outside::Hills}},

			{"AUTUMN PARK", "Towers stand around a park of nine blocks in red and gold.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|4|5|4|5|4|5|4|4|",
			  "+-+-+-+-+-+-+-+-+",
			  "|4|3|4|5|P.W.P|5|",
			  "+-+-+-+-+.+.+.+-+",
			  "|5|4|S|5|L.L.W|5|",
			  "+-+-+-+-+.+.+.+-+",
			  "|4|5|4|5|W.L.P|5|",
			  "+-+-+-+-+-+-+-+-+",
			  "|5|4|5|5|5|5|4|C|",
			  "+-+-+-+-+-+-+-+-+",
			  "|4|H|4|S|4|3|4|4|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|4|P|4|3|4|P|3|",
			  "+-+-+-+-+-+-+-+-+",
			  "|4|3|4|3|4|3|4|3|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"BBC", "BCG", {{0.38, 0.17, 0.10}, {0.52, 0.42, 0.32}, {0.30, 0.15, 0.10}, {0.46, 0.44, 0.41}, {0.24, 0.20, 0.18}}, 0.25, 0.50, {0.110, 0.095, 0.030}, {0.190, 0.140, 0.045}, {0.38, 0.15, 0.040},
			  {0.46, 0.130, 0.022}, Trees::Broad, {0.37, 0.34, 0.31}, {0.42, 0.32, 0.22}, 0.0, 0.10, {1.0, 0.76, 0.48}, 0.95, 21.0, 48.0, 1.0, {0.93, 0.80, 0.64}, {0.22, 0.38, 0.62}, 1.4, false, Air::Leaves, 0.6, Outside::Towers}},

			{"IRON DOCKS", "Halls, cranes and containers under a grey sky.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|2|3|2|3|3|2|P|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|2|P|2|3|2|C|3|",
			  "+-+-+-+-+-+-+-+-+",
			  "|B|P|2|3|2|3|2|B|",
			  "+-+-+-+-+-+-+-+-+",
			  "|Y|B|H|2|3|B|Y|B|",
			  "+-+-+-+-+-+-+-+-+",
			  "|B|Y|B|3|S|Y|B|Y|",
			  "+=+=+-+-+-+-+=+=+",
			  "|Y|Y|B|B|B|B|Y|Y|",
			  "+-+-+-+-+-+-+-+-+",
			  "|B|B|Y=Y|Y=Y|B|B|",
			  "+~+~+-+-+-+-+~+~+",
			  "|Y|B|B|Y|Y|B|B|Y|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"BCBC", "CG", {{0.30, 0.13, 0.08}, {0.38, 0.38, 0.37}, {0.24, 0.20, 0.17}, {0.33, 0.24, 0.18}, {0.28, 0.33, 0.35}}, 0.30, 0.55, {0.060, 0.075, 0.035}, {0.110, 0.110, 0.055}, {0.15, 0.125, 0.080},
			  {0.070, 0.095, 0.040}, Trees::Bare, {0.30, 0.30, 0.29}, {0.33, 0.31, 0.28}, 0.0, 0.65, {0.86, 0.90, 0.95}, 0.34, 40.0, 30.0, 1.2, {0.56, 0.59, 0.61}, {0.36, 0.40, 0.44}, 4.0, false, Air::Rain, 0.35, Outside::Bay}},

			{"DEEPWOOD", "A village that the forest took back. Mist hangs between the old trees.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|W.W.W|2|2|W.W.W|",
			  "+.+.+-+-+-+-+-+.+",
			  "|W.L|2|2|2|2|C|W|",
			  "+.+-+-+-+-+-+-+.+",
			  "|W|2|W.W|3|2|W.W|",
			  "+-+-+.+.+-+-+.+.+",
			  "|2|2|W.L|3|2|L.W|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|3|2|3|S|3|2|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|W.W|H|2|2|W.W|2|",
			  "+.+.+-+-+-+.+.+-+",
			  "|W.L|2|3|2|W.W|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|W|2|2|W.W|2|W.W|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"BSB", "BC", {{0.26, 0.15, 0.08}, {0.36, 0.24, 0.14}, {0.20, 0.13, 0.08}, {0.44, 0.38, 0.28}, {0.17, 0.20, 0.14}}, 0.30, 0.60, {0.030, 0.062, 0.020}, {0.070, 0.105, 0.032}, {0.13, 0.095, 0.045},
			  {0.045, 0.105, 0.034}, Trees::Pine, {0.27, 0.27, 0.23}, {0.29, 0.22, 0.14}, 0.0, 0.35, {1.0, 0.92, 0.72}, 0.60, 31.0, -20.0, 0.95, {0.62, 0.70, 0.62}, {0.24, 0.38, 0.40}, 4.2, false, Air::Leaves, 0.35, Outside::Forest}},

			{"ASHFALL", "The mountain woke up. Ash falls on empty squares and black trees.",
			 {"+-+-+-+-+-+-+-+-+",
			  "|3|W|3|2|2|3|W|3|",
			  "+-+.+-+-+-+-+.+-+",
			  "|2|W|3|4|4|3|W|C|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|3|S=3|3=S|3|2|",
			  "+-+-+=+-+-+=+-+-+",
			  "|2|4|S|4|4|S|4|3|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|4|4|3|4|4|3|2|",
			  "+-+-+-+-+-+-+-+-+",
			  "|W.W|3|S|3|H|W.W|",
			  "+-+-+-+-+-+-+-+-+",
			  "|3|2|4|3|4|3|2|3|",
			  "+-+-+-+-+-+-+-+-+",
			  "|2|3|W.W|W.W|3|2|",
			  "+-+-+-+-+-+-+-+-+"},
			 {"CBS", "CG", {{0.30, 0.28, 0.26}, {0.24, 0.15, 0.12}, {0.36, 0.32, 0.28}, {0.18, 0.17, 0.17}, {0.32, 0.20, 0.15}}, 0.05, 0.18, {0.085, 0.080, 0.078}, {0.150, 0.142, 0.136}, {0.055, 0.045, 0.042},
			  {0.060, 0.050, 0.042}, Trees::Bare, {0.23, 0.22, 0.215}, {0.25, 0.225, 0.21}, 0.0, 0.0, {1.0, 0.58, 0.36}, 0.55, 15.0, 165.0, 0.85, {0.44, 0.27, 0.20}, {0.13, 0.11, 0.12}, 2.6, false, Air::Ash, 0.9, Outside::Volcano}},
		};
		return All[std::max(0, std::min(Count - 1, K))];
	}

	/** Something Wick says on the radio, with the name of the recording (Scripts/voices.py). */
	struct Said { const char* Id; const char* Speaker; const char* Text; };
	/** What one hears on a map besides its music (M_Map1 …), its air (A_Map1 …) and a sound from far away (S_Map1 …), all made by Scripts/sounds.py:
	 *  Wick on arrival and some time later, and what the people in the streets say, a woman and a man (N_Map1W1, N_Map1M1). Not for the first map. */
	struct Heard { Said Arrival, Later; const char* Woman; const char* Man; };
	inline const Heard& HeardOn(int K)
	{
		static const Heard All[Count - 1] = {
			{{"Map1", "WICK", "Snowfall Heights. Mind the ice, my friend. Fire and frost never got along."}, {"Map1Later", "WICK", "Wherever we stop, my flame leaves a little puddle. How embarrassing."}, "Careful, it's slippery today!", "Best snow in ten years. My feet disagree."},
			{{"Map2", "WICK", "Neon Bay. It never sleeps and it never dries. Keep me out of the rain, will you?"}, {"Map2Later", "WICK", "Every sign in this street wants something from us. The vault only wants the coin."}, "Do you have an umbrella? Nobody here does.", "This rain never stops. You get used to it."},
			{{"Map3", "WICK", "Palm Island! Sun, sand and not a single clock on the beach. My kind of place."}, {"Map3Later", "WICK", "If this goes wrong, we open a bar on the beach. You mix, I light the candles."}, "The water is lovely today. You should go in.", "Slow down. This is an island, nobody hurries."},
			{{"Map4", "WICK", "Dust Creek. Forty degrees in the shade, and they never built any shade."}, {"Map4Later", "WICK", "Somewhere out there is the last cloud. It must be very lonely."}, "Drink something. The heat gets everybody.", "Dust in the morning, dust in the evening. Welcome."},
			{{"Map5", "WICK", "Canal Quarter. Four canals and a hundred bridges. If we fall in, I go out. Remember that."}, {"Map5Later", "WICK", "Count the bridges, if you like. I gave up at forty."}, "Mind the canal. It is cold!", "I have lived here all my life, and I still get lost."},
			{{"Map6", "WICK", "Cherry Hill, and the blossom is falling. Even I slow down for this one."}, {"Map6Later", "WICK", "They say a petal that lands on your hand brings luck. Mine burn, so do not ask."}, "Isn't it beautiful? It only lasts a week.", "I sweep the petals every morning. It's no use."},
			{{"Map7", "WICK", "Autumn Park. Everything here is the colour of fire. I feel right at home."}, {"Map7Later", "WICK", "Leaves fall, clocks tick, vaults open. A fine season for our work."}, "I could walk here for hours.", "Watch the squirrels. They steal everything."},
			{{"Map8", "WICK", "Iron Docks. Rust, rain and a lot of dark corners. Hold me a little higher."}, {"Map8Later", "WICK", "Containers from all over the world, and not one of them has an address. Interesting."}, "You're not from the harbour, are you?", "The night ship is late again."},
			{{"Map9", "WICK", "Deepwood. Wooden houses, dry leaves, and me, a torch. Do walk carefully."}, {"Map9Later", "WICK", "The forest was here first. The houses are only visiting."}, "Don't leave the path after dark.", "The trees grow faster than we can count them."},
			{{"Map10", "WICK", "Ashfall. That mountain and I are related. I am the well-behaved one."}, {"Map10Later", "WICK", "The ground is warm. Do not tell anybody, but I like it here."}, "It's only ash. We sweep it up and go on.", "The mountain grumbles every evening. So do I."}
		};
		return All[K < 1 ? 0 : K >= Count ? Count - 2 : K - 1];
	}
	constexpr double LaterSeconds = 75.0; // so long after the arrival Wick says the second line, in the streets
	constexpr double FarLeast = 22.0, FarMost = 55.0; // seconds between two sounds from far away

	/** The map in use. It is chosen before the city is built. The offline tests look at several maps at the same time. */
	inline int& Chosen()
	{
#ifdef TT_MAP_PER_THREAD
		static thread_local int K = 0;
#else
		static int K = 0;
#endif
		return K;
	}
	inline void Use(int K) { Chosen() = K >= 0 && K < Count ? K : 0; }
	inline const Map& Now() { return At(Chosen()); }
	inline const Look& View() { return Now().View; }

	// ---- the plan --------------------------------------------------------------------------------------------------------------

	/** Letter of a block; I counts from south to north, J from west to east. */
	inline char BlockAt(int I, int J) { return I < 0 || J < 0 || I >= Side || J >= Side ? '#' : Now().Plan[15 - 2 * I][2 * J + 1]; }
	inline bool IsPark(int I, int J) { const char B = BlockAt(I, J); return B == 'P' || B == 'L' || B == 'W'; }
	inline bool IsOpenGround(int I, int J) { return IsPark(I, J) || BlockAt(I, J) == 'S'; } // where a musician finds listeners
	inline bool HasHouses(int I, int J) { const char B = BlockAt(I, J); return B == '#' || (B >= '1' && B <= '6'); }
	/** The block with this letter, or the first one. */
	inline void Find(char Letter, int& I, int& J)
	{
		for (I = 0; I < Side; ++I)
			for (J = 0; J < Side; ++J)
				if (BlockAt(I, J) == Letter) return;
		I = J = 0;
	}
	/** What leads from the crossing (I, J) to the next one north (bNorth) or east of it. */
	inline Way WayAt(int I, int J, bool bNorth)
	{
		if (I < 0 || J < 0 || I > Side || J > Side || (bNorth ? I : J) >= Side) return Way::Lawn;
		const char C = bNorth ? Now().Plan[15 - 2 * I][2 * J] : Now().Plan[16 - 2 * I][2 * J + 1];
		return C == '=' ? Way::Paved : C == '.' ? Way::Lawn : C == '~' ? Way::Canal : Way::Street;
	}
	/** The same for the directions of TTLogic: 0 north, 1 east, 2 south, 3 west. */
	inline Way WayFrom(int I, int J, int D) { return (D & 3) == 0 ? WayAt(I, J, true) : (D & 3) == 1 ? WayAt(I, J, false) : (D & 3) == 2 ? WayAt(I - 1, J, true) : WayAt(I, J - 1, false); }
	inline bool Leads(int I, int J, int D)
	{
		const int NI = I + ((D & 3) == 0) - ((D & 3) == 2), NJ = J + ((D & 3) == 1) - ((D & 3) == 3);
		return I >= 0 && J >= 0 && I <= Side && J <= Side && NI >= 0 && NJ >= 0 && NI <= Side && NJ <= Side;
	}
	/** Streets that meet at a crossing. */
	inline int Arms(int I, int J)
	{
		int N = 0;
		for (int D = 0; D < 4; ++D) N += Leads(I, J, D) && WayFrom(I, J, D) == Way::Street;
		return N;
	}
	/** What covers a crossing without streets: the same as beside it. */
	inline Way FillOf(int I, int J) { return Arms(I, J) ? Way::Street : WayFrom(I, J, 0); }

	constexpr double Half = Side * Unit * 0.5;
	constexpr double Lane = 700.0;    // half a street
	constexpr double Bridge = 1100.0; // a canal ends so far from the middle of the crossing

	/** Closed for cars and as high as the pavement. Only for places between the blocks. */
	inline bool IsRaised(double X, double Y)
	{
		const double U = (X + Half) / Unit, V = (Y + Half) / Unit;
		const int I = static_cast<int>(std::lround(U)), J = static_cast<int>(std::lround(V));
		if (I < 0 || J < 0 || I > Side || J > Side) return false;
		const double DX = X + Half - I * Unit, DY = Y + Half - J * Unit;
		const bool bOnX = std::fabs(DX) <= Lane, bOnY = std::fabs(DY) <= Lane; // in the street that runs along Y, along X
		if (bOnX && bOnY)
		{
			const Way W = FillOf(I, J);
			return W == Way::Paved || W == Way::Lawn;
		}
		if (!bOnX && !bOnY) return false;
		const int D = bOnY ? (DX > 0 ? 0 : 2) : (DY > 0 ? 1 : 3);
		if (!Leads(I, J, D)) return false;
		const Way W = WayFrom(I, J, D);
		return W == Way::Paved || W == Way::Lawn || (W == Way::Canal && std::fabs(bOnY ? DX : DY) < Bridge && Arms(I, J) > 0);
	}

	// ---- houses ----------------------------------------------------------------------------------------------------------------

	/** Floors of a house in a block with a number; Share is a random number from 0 to 1. In the quarters of towers every fourth house is a low one with a shop. */
	inline int FloorsFor(char Block, uint32_t Pick, double Share)
	{
		static const int From[7] = {3, 2, 3, 5, 9, 17, 26}, To[7] = {14, 3, 5, 9, 16, 28, 42};
		int K = Block >= '1' && Block <= '6' ? Block - '0' : 0;
		if (K >= 5 && (Pick >> 8) % 4 == 0) K = 3;
		return static_cast<int>(std::lround(From[K] + (To[K] - From[K]) * Share));
	}
	/** 0 plaster, 1 glass, 2 brick, 3 concrete, as in M_Facade. Not for the first city, which has its own rule. */
	inline int StyleFor(int Floors, uint32_t Pick)
	{
		const char* All = Floors > 12 ? View().High : View().Low;
		int N = 0;
		while (All[N]) ++N;
		const char C = N ? All[(Pick >> 3) % N] : 'C';
		return C == 'S' ? 0 : C == 'G' ? 1 : C == 'B' ? 2 : 3;
	}
	inline Rgb WallFor(uint32_t Pick) { return View().Walls[(Pick / 7) % 5]; }

	// ---- landmarks and containers ----------------------------------------------------------------------------------------------

	enum class Shape : uint8_t { Box, Round, Cone, Pyramid, Container };
	/** One simple body: place of the middle of its foot (cm, from the middle of the city, height above the pavement), size, turn in degrees. */
	struct Part
	{
		Shape Kind = Shape::Box;
		double X = 0, Y = 0, Z = 0, SX = 0, SY = 0, SZ = 0, Turn = 0;
		Rgb Color;
		double Glow = 0;
		bool bSolid = false;
	};

	inline double Middle(int I) { return -Half + (I + 0.5) * Unit; }

	inline std::vector<Part> Parts()
	{
		std::vector<Part> All;
		const int K = Chosen();
		double X = 0, Y = 0;
		auto Add = [&](Shape S, double DX, double DY, double Z, double SX, double SY, double SZ, Rgb C, double Glow = 0, bool bSolid = false, double Turn = 0)
		{ All.push_back({S, X + DX, Y + DY, Z, SX, SY, SZ, Turn, C, Glow, bSolid}); };
		auto Go = [&](int I, int J) { X = Middle(I); Y = Middle(J); };
		uint32_t Dice = 7919u * (K + 1);
		auto Roll = [&](int N) { Dice = Dice * 1664525u + 1013904223u; return static_cast<int>((Dice >> 12) % N); };
		int I = 0, J = 0;

		// Yards: rows of containers with ways between them that are wide enough for everybody.
		static const Rgb Paints[5] = {{0.42, 0.10, 0.05}, {0.06, 0.18, 0.34}, {0.50, 0.32, 0.05}, {0.12, 0.27, 0.16}, {0.40, 0.40, 0.39}};
		for (I = 0; I < Side; ++I)
			for (J = 0; J < Side; ++J)
			{
				if (BlockAt(I, J) != 'Y') continue;
				Go(I, J);
				for (int A = -1; A <= 1; ++A)
					for (int B = -1; B <= 1; ++B)
					{
						const int High = (A || B) ? Roll(4) : 0; // free in the middle: there stands the crane
						for (int H = 0; H < std::min(High, 3); ++H)
							Add(Shape::Container, A * 1150.0, B * 1080.0, H * 259.0, 606.0, 244.0, 259.0, Paints[Roll(5)], 0, true, H ? Roll(5) - 2 : 0);
					}
			}

		auto Crane = [&]()
		{
			const Rgb Steel{0.55, 0.30, 0.04}, Dark{0.06, 0.06, 0.065};
			for (const double A : {-1.0, 1.0}) for (const double B : {-1.0, 1.0}) { Add(Shape::Box, A * 480, B * 380, 0, 90, 90, 1900, Steel, 0, true); }
			for (const double A : {-1.0, 1.0}) { Add(Shape::Box, A * 480, 0, 900, 70, 760, 70, Steel); Add(Shape::Box, A * 480, 0, 1880, 110, 3600, 130, Steel); }
			Add(Shape::Box, 0, -600, 1900, 1000, 420, 330, Dark);
			for (const double B : {-1700.0, 0.0, 1700.0}) Add(Shape::Box, 0, B, 1890, 960, 90, 110, Steel);
			Add(Shape::Box, 0, 900, 1500, 260, 260, 60, Dark); Add(Shape::Box, 0, 900, 1560, 14, 14, 330, Dark);
			Add(Shape::Box, 0, 1790, 2010, 60, 60, 60, {1.0, 0.12, 0.05}, 6);
		};
		auto Lights = [&](double Radius, double Z, int N, double Shift)
		{
			static const Rgb Bulbs[4] = {{1.0, 0.35, 0.12}, {1.0, 0.78, 0.25}, {0.25, 0.65, 1.0}, {0.35, 1.0, 0.40}};
			for (int A = 0; A < N; ++A) { const double T = 6.28318530718 * (A + Shift) / N; Add(Shape::Box, std::cos(T) * Radius, std::sin(T) * Radius, Z, 22, 22, 22, Bulbs[(A + static_cast<int>(Z / 100)) % 4], 5); }
		};

		switch (K)
		{
		case 1: // a fir with lights on the square by the lake
			Find('S', I, J); Go(I, J);
			Add(Shape::Round, 0, 0, 0, 130, 130, 420, {0.10, 0.06, 0.035}, 0, true);
			for (int S = 0; S < 5; ++S)
			{
				const double R = 620.0 - S * 118.0, Z = 330.0 + S * 330.0;
				Add(Shape::Cone, 0, 0, Z, 2 * R, 2 * R, 620, {0.028, 0.080, 0.045});
				Add(Shape::Cone, 0, 0, Z + 210, 1.22 * R, 1.22 * R, 425, {0.80, 0.83, 0.88});
				Lights(R - 14, Z + 18, 15 - 2 * S, 0.5 * (S & 1));
			}
			Add(Shape::Box, 0, 0, 2270, 95, 95, 95, {1.0, 0.74, 0.22}, 8, false, 45);
			break;
		case 2: // pillars of light on every square
			for (I = 0; I < Side; ++I)
				for (J = 0; J < Side; ++J)
				{
					if (BlockAt(I, J) != 'S') continue;
					Go(I, J);
					const bool bPink = (I + J) & 1;
					const Rgb Main = bPink ? Rgb{1.0, 0.08, 0.55} : Rgb{0.05, 0.75, 1.0}, Other = bPink ? Rgb{0.05, 0.75, 1.0} : Rgb{1.0, 0.45, 0.05};
					Add(Shape::Box, 0, 0, 0, 420, 420, 60, {0.10, 0.10, 0.12}, 0, true);
					Add(Shape::Box, 0, 0, 60, 230, 230, 2300, {0.05, 0.05, 0.06}, 0, true);
					for (const double A : {-1.0, 1.0}) for (const double B : {-1.0, 1.0}) Add(Shape::Box, A * 118, B * 118, 60, 14, 14, 2300, Main, 7);
					for (int S = 0; S < 6; ++S) Add(Shape::Box, 0, 0, 420 + S * 330, 420, 420, 24, S % 2 ? Main : Other, 6, false, S * 15.0);
				}
			break;
		case 3: // a lighthouse at the south-east end of the beach
			X = -26900; Y = 21500;
			Add(Shape::Round, 0, 0, -15, 1000, 1000, 130, {0.50, 0.47, 0.42}, 0, true);
			for (int S = 0; S < 6; ++S) { const double D = 560.0 - S * 38.0; Add(Shape::Round, 0, 0, 115 + S * 400, D, D, 400, S % 2 ? Rgb{0.62, 0.05, 0.04} : Rgb{0.80, 0.79, 0.75}, 0, true); }
			Add(Shape::Round, 0, 0, 2515, 560, 560, 30, {0.10, 0.10, 0.11}); Add(Shape::Round, 0, 0, 2545, 300, 300, 230, {1.0, 0.86, 0.55}, 6); Add(Shape::Cone, 0, 0, 2775, 400, 400, 220, {0.62, 0.05, 0.04});
			break;
		case 4: // a water tower in the middle, and stones among the cacti
			Find('S', I, J); Go(3, 4);
			for (const double A : {-1.0, 1.0}) for (const double B : {-1.0, 1.0}) Add(Shape::Box, A * 260, B * 260, 0, 45, 45, 1250, {0.20, 0.12, 0.07}, 0, true);
			for (const double Z : {420.0, 860.0}) for (const double A : {-1.0, 1.0}) { Add(Shape::Box, A * 260, 0, Z, 26, 520, 26, {0.20, 0.12, 0.07}); Add(Shape::Box, 0, A * 260, Z, 520, 26, 26, {0.20, 0.12, 0.07}); }
			Add(Shape::Round, 0, 0, 1240, 860, 860, 40, {0.17, 0.10, 0.06}); Add(Shape::Round, 0, 0, 1280, 760, 760, 620, {0.40, 0.22, 0.11});
			for (const double Z : {1360.0, 1580.0, 1800.0}) Add(Shape::Round, 0, 0, Z, 774, 774, 18, {0.08, 0.07, 0.065});
			Add(Shape::Cone, 0, 0, 1900, 880, 880, 300, {0.28, 0.13, 0.08});
			break;
		case 5: // a bell tower
			Find('S', I, J); Go(I, J);
			Add(Shape::Box, 0, 0, 0, 820, 820, 70, {0.48, 0.45, 0.40}, 0, true); Add(Shape::Box, 0, 0, 70, 600, 600, 3000, {0.44, 0.19, 0.11}, 0, true);
			for (const double Z : {900.0, 1800.0, 2700.0, 3070.0}) Add(Shape::Box, 0, 0, Z, 660, 660, 50, {0.62, 0.58, 0.50});
			for (const double A : {-1.0, 1.0}) for (const double B : {-1.0, 1.0}) Add(Shape::Box, A * 235, B * 235, 3120, 90, 90, 480, {0.62, 0.58, 0.50});
			Add(Shape::Round, 0, 0, 3260, 210, 210, 230, {0.45, 0.30, 0.08}); Add(Shape::Box, 0, 0, 3600, 640, 640, 60, {0.62, 0.58, 0.50}); Add(Shape::Pyramid, 0, 0, 3660, 620, 620, 880, {0.13, 0.27, 0.23});
			break;
		case 6: // a pagoda, and red gates over the ways of the walkers
			Find('S', I, J); Go(I, J);
			Add(Shape::Box, 0, 0, 0, 1240, 1240, 70, {0.42, 0.40, 0.38}, 0, true);
			for (int S = 0; S < 5; ++S)
			{
				const double W = 820.0 - S * 105.0, Z = 70.0 + S * 430.0;
				Add(Shape::Box, 0, 0, Z, W, W, 330, {0.72, 0.66, 0.56}, 0, S == 0);
				for (const double A : {-1.0, 1.0}) for (const double B : {-1.0, 1.0}) Add(Shape::Box, A * W * 0.5, B * W * 0.5, Z, 44, 44, 330, {0.46, 0.06, 0.035});
				Add(Shape::Box, 0, 0, Z + 330, W + 420, W + 420, 26, {0.46, 0.06, 0.035}); Add(Shape::Pyramid, 0, 0, Z + 356, W + 460, W + 460, 190, {0.10, 0.12, 0.13});
			}
			Add(Shape::Round, 0, 0, 2280, 40, 40, 620, {0.60, 0.42, 0.10});
			for (I = 0; I <= Side; ++I)
				for (J = 0; J <= Side; ++J)
				{
					if (WayAt(I, J, true) != Way::Paved || I >= Side) continue;
					// The way runs north between the blocks; people walk below the beam.
					X = -Half + (I + 0.5) * Unit; Y = -Half + J * Unit;
					const Rgb Red{0.60, 0.07, 0.03};
					for (const double B : {-1.0, 1.0}) Add(Shape::Round, 0, B * 300, 0, 52, 52, 560, Red, 0, true);
					Add(Shape::Box, 0, 0, 430, 34, 720, 42, Red); Add(Shape::Box, 0, 0, 560, 60, 900, 52, Red); Add(Shape::Box, 0, 0, 612, 84, 980, 30, {0.07, 0.06, 0.06});
				}
			break;
		case 7: // an obelisk
			Find('S', I, J); Go(I, J);
			for (int S = 0; S < 3; ++S) Add(Shape::Box, 0, 0, S * 45.0, 900.0 - S * 170.0, 900.0 - S * 170.0, 45, {0.50, 0.48, 0.44}, 0, true);
			for (int S = 0; S < 5; ++S) { const double W = 330.0 - S * 26.0; Add(Shape::Box, 0, 0, 135 + S * 440, W, W, 440, {0.56, 0.53, 0.48}, 0, S == 0); }
			Add(Shape::Pyramid, 0, 0, 2335, 226, 226, 260, {0.62, 0.45, 0.12});
			break;
		case 8: // cranes over the yards
			for (I = 0; I < Side; ++I)
				for (J = 0; J < Side; ++J)
					if (BlockAt(I, J) == 'Y' && (I * 3 + J) % 3 == 0) { Go(I, J); Crane(); }
			break;
		case 9: // a watch tower over the trees
			Find('S', I, J); Go(I, J);
			{
				const Rgb Log{0.17, 0.10, 0.055}, Plank{0.27, 0.17, 0.09};
				for (const double A : {-1.0, 1.0}) for (const double B : {-1.0, 1.0}) Add(Shape::Round, A * 240, B * 240, 0, 46, 46, 1980, Log, 0, true);
				for (int S = 0; S < 4; ++S)
				{
					const double Z = 330.0 + S * 420.0;
					for (const double A : {-1.0, 1.0}) { Add(Shape::Box, A * 240, 0, Z, 24, 480, 24, Log); Add(Shape::Box, 0, A * 240, Z, 480, 24, 24, Log); }
					if (S % 2) Add(Shape::Box, 0, 0, Z + 24, 480, 480, 10, Plank);
				}
				Add(Shape::Box, 0, 0, 1720, 760, 760, 22, Plank);
				for (const double A : {-1.0, 1.0}) { Add(Shape::Box, A * 372, 0, 1742, 14, 760, 100, Plank); Add(Shape::Box, 0, A * 372, 1742, 760, 14, 100, Plank); }
				Add(Shape::Pyramid, 0, 0, 1980, 860, 860, 330, {0.10, 0.13, 0.07});
				Add(Shape::Box, 0, 0, 1890, 46, 46, 60, {1.0, 0.62, 0.22}, 7);
			}
			break;
		case 10: // black stones with fire in them
			for (I = 0; I < Side; ++I)
				for (J = 0; J < Side; ++J)
				{
					if (BlockAt(I, J) != 'S') continue;
					Go(I, J);
					for (int S = 0; S < 5; ++S)
					{
						const double T = 1.2566370614 * S + I, H = 420.0 + 190.0 * Roll(5);
						const double R = S ? 430.0 : 0.0, W = 210.0 - 12.0 * S;
						Add(Shape::Box, std::cos(T) * R, std::sin(T) * R, -20, W, W, H, {0.040, 0.036, 0.036}, 0, true, 23.0 * S);
						Add(Shape::Pyramid, std::cos(T) * R, std::sin(T) * R, H - 20, W, W, 170, {0.040, 0.036, 0.036}, 0, false, 23.0 * S);
						Add(Shape::Box, std::cos(T) * R, std::sin(T) * R, H * 0.45, W + 6, W + 6, 16, {1.0, 0.28, 0.04}, 5, false, 23.0 * S);
					}
				}
			break;
		default: break;
		}
		return All;
	}
}
