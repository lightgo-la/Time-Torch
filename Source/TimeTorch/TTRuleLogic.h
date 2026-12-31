#pragma once

// Every map has a rule of its own: something that helps and what it costs. Pure C++ rules without engine types; the offline tests
// compile this file directly and the browser edition gets the same table. The first city has none: there everything is as it was
// measured. All numbers scale what the level says; 1 = no difference.

#include "TTMapLogic.h"

namespace TTRule
{
	struct Rule
	{
		const char* Name;
		const char* Text;
		const char* Plain;      // for explorers, who meet no monsters; empty = nothing to say
		double Sight = 1.0;     // how far the monsters see
		double Noise = 1.0;     // how far shots, blasts and throws are heard
		double Accuracy = 1.0, Reaction = 1.0, Damage = 1.0, Health = 1.0, Speed = 1.0; // of the monsters
		double Pace = 1.0;      // how fast the player walks and runs
		double Burn = 1.0;      // how long the torch burns
		double Refill = 1.0;    // how long it takes to refill
		double Price = 1.0;     // of everything in the shops
		double Gravity = 1.0;   // jumps get higher by as much as it is less, and a fall hurts as if it were from so much of the height
	};

	inline const Rule& At(int Map)
	{
		static const Rule All[TTMap::Count] = {
			{"HOME", "No special rules here.", ""},
			{"SOFT SNOW", "Snow swallows the noise: shots are heard half as far. It also slows you down by a tenth.", "The snow slows you down by a tenth.", 1.0, 0.5, 1.0, 1.0, 1.0, 1.0, 1.0, 0.9},
			{"NIGHT AND RAIN", "The dark hides you: monsters see a third less far. When they do find you, they hurt a tenth more.", "", 0.67, 1.0, 1.0, 1.0, 1.1},
			{"HOLIDAY", "Nobody hurries here: monsters react a quarter slower, and shops take a quarter less. The sea wind lets the torch refill a quarter slower.",
				"Shops take a quarter less. The sea wind lets the torch refill a quarter slower.", 1.0, 1.0, 1.0, 1.25, 1.0, 1.0, 1.0, 1.0, 1.0, 1.25, 0.75},
			{"DRY AIR", "The torch burns 40% longer, and dust dims every eye a little. But noise carries half as far again.", "The torch burns 40% longer.", 0.85, 1.5, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.4},
			{"LOW SUN", "The sun stands in their eyes: monsters hit a fifth less often. The water carries noise a third farther.", "", 1.0, 1.33, 0.8},
			{"SPRING FEVER", "Light feet for everybody: you are 12% faster, the monsters 8%.", "Light feet: you are 12% faster.", 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.08, 1.12},
			{"HUNTING SEASON", "Every hit counts for more: monsters fall a fifth sooner, and so do you.", "", 1.0, 1.0, 1.0, 1.0, 1.25, 0.8},
			{"HEAVY METAL", "Monsters take a fifth more, and pay for it: they are 15% slower.", "", 1.0, 1.0, 1.0, 1.0, 1.0, 1.2, 0.85},
			{"MIST", "Monsters see 40% less far, but listen all the better: noise is heard half as far again.", "", 0.6, 1.5},
			{"EMBERS", "The torch refills twice as fast, and ash spoils their aim a little. The monsters are as restless as the mountain: a tenth faster.",
				"The torch refills twice as fast.", 1.0, 1.0, 0.9, 1.0, 1.0, 1.0, 1.1, 1.0, 1.0, 0.5},
			{"LOW GRAVITY", "You jump more than twice as high here, and a fall hurts less than half as much. Without air shots are heard half as far, but the torch burns a quarter shorter.",
				"You jump more than twice as high, and a fall hurts less than half as much. The torch burns a quarter shorter.", 1.0, 0.5, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 0.75, 1.0, 1.0, 0.4},
			{"THIN AIR", "You jump half as high again, falls hurt less, and the red dust hides you: monsters see a fifth less far. But the torch refills a quarter slower.",
				"You jump half as high again, and falls hurt less. The torch refills a quarter slower.", 0.8, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.25, 1.0, 0.6}};
		return All[Map >= 0 && Map < TTMap::Count ? Map : 0];
	}
	/** The rule of the map that is in use. */
	inline const Rule& Now() { return At(TTMap::Chosen()); }

	/** A price in the shops of this map, in steps of five. */
	inline int Cost(int Price) { return Now().Price == 1.0 ? Price : std::max(5, static_cast<int>(Price * Now().Price / 5.0 + 0.5) * 5); }
} // namespace TTRule
