#pragma once

// Rules of the side quest, without the engine: the machines of the Hourglass Crew rob a shop in the city, the player is asked
// whether to help the police, and whoever says yes has some time to stop them. Tests/Offline and Tests/Web check them.

#include "TTCoreLogic.h"
#include "TTStoryLogic.h"

#include <cstdint>
#include <vector>

namespace TTQuest
{
	enum class Phase : uint8_t
	{
		Quiet,   // nothing happens; the time runs only while the player is free in the city
		Offered, // machines and police face each other, the question is on the screen
		Active,  // the player said yes
	};

	enum class Event : uint8_t { None, Offered, Refused, Won, Lost };

	constexpr double FirstWait = 8.0;      // seconds in the city until the first robbery
	constexpr double Gap = 150.0;          // and until the next one
	constexpr double OfferSeconds = 15.0;  // no answer is a no
	constexpr double LimitSeconds = 120.0; // then the machines are gone
	constexpr double Nearest = 6000.0;     // cm between the player and the shop
	constexpr double Farthest = 13000.0;
	constexpr double FightRange = 4500.0;  // nobody shoots before the player is this near
	constexpr double ExcuseRange = 7000.0; // who helps may shoot around the shop
	constexpr double OfficerAccuracy = 0.15; // the police hold them, but need the player
	constexpr double PlayerWeight = 0.6;     // the player looks nearer to the machines than the officers do
	constexpr int Officers = 2;

	/** The machines of a robbery. No vault guard; later vaults send more of them. */
	inline std::vector<TTWeapons::RobberType> CrewFor(int Vault)
	{
		using T = TTWeapons::RobberType;
		static const T Order[] = {T::Thug, T::Thug, T::Shotgunner, T::Rusher, T::Rifleman};
		const int Count = std::min(5, 3 + (std::max(1, Vault) - 1) / 2);
		return std::vector<T>(Order, Order + Count);
	}

	/** In front of a shop: the middle of the sidewalk on one side of a block, and the direction along the street. */
	struct Spot
	{
		TTLogic::Vec2 At;
		TTLogic::Vec2 Along;
	};

	/** All places that are neither too near nor too far; Pick is any number. False = none. */
	inline bool FindSpot(const TTLogic::Vec2& Player, uint32_t Pick, Spot& Out)
	{
		std::vector<Spot> All;
		for (int I = 0; I < TTLogic::Blocks; ++I)
			for (int J = 0; J < TTLogic::Blocks; ++J)
			{
				const std::vector<TTLogic::Vec2> Loop = TTLogic::BlockLoop(I, J);
				for (int S = 0; S < 4; ++S)
				{
					const TTLogic::Vec2 Way = Loop[(S + 1) % 4] - Loop[S], At = Loop[S] + Way * 0.5;
					const double Away = (At - Player).Length();
					if (Away >= Nearest && Away <= Farthest) All.push_back({At, Way * (1.0 / Way.Length())});
				}
			}
		if (All.empty()) return false;
		Out = All[Pick % All.size()];
		return true;
	}

	struct Heist
	{
		Phase Now = Phase::Quiet;
		double Left = FirstWait;
		int Stopped = 0;

		/** bFree: the player could take a side quest (in the city, not hunted, nothing else on the screen). Machines: those that still stand. */
		Event Update(double Seconds, bool bFree, int Machines)
		{
			switch (Now)
			{
			case Phase::Quiet:
				if (bFree) Left -= Seconds;
				if (Left > 0.0) return Event::None;
				Now = Phase::Offered;
				Left = OfferSeconds;
				return Event::Offered;
			case Phase::Offered:
				Left -= Seconds;
				return Left <= 0.0 || !bFree ? End(Event::Refused) : Event::None;
			default:
				Left -= Seconds;
				if (Machines <= 0)
				{
					++Stopped;
					return End(Event::Won);
				}
				return Left <= 0.0 ? End(Event::Lost) : Event::None;
			}
		}

		/** The answer of the player; ignored when nothing was asked. */
		Event Answer(bool bYes)
		{
			if (Now != Phase::Offered) return Event::None;
			if (!bYes) return End(Event::Refused);
			Now = Phase::Active;
			Left = LimitSeconds;
			return Event::None;
		}

		/** The player went down, was arrested or walked into the vault. */
		Event Leave() { return Now == Phase::Quiet ? Event::None : End(Now == Phase::Active ? Event::Lost : Event::Refused); }

	private:
		Event End(Event E)
		{
			Now = Phase::Quiet;
			Left = Gap;
			return E;
		}
	};
}
