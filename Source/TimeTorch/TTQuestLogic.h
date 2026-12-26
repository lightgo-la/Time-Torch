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

	constexpr double FirstWait = 8.0;      // seconds in the city until the first robbery, at least ...
	constexpr double FirstMore = 22.0;     // ... and up to so many more
	constexpr double Gap = 45.0;           // and until the next one
	constexpr double GapMore = 105.0;
	constexpr double SoonWait = 0.5;       // on the way from one vault to the next, after the result has left the screen
	constexpr double SoonMore = 4.0;
	constexpr int SoonChance = 3;          // not after one vault in so many
	constexpr double OfferSeconds = 15.0;  // no answer is a no
	constexpr double LimitSeconds = 120.0; // then the machines are gone
	constexpr double Nearest = 6000.0;     // cm between the player and the shop
	constexpr double Farthest = 13000.0;
	constexpr double FightRange = 4500.0;  // nobody shoots before the player is this near
	constexpr double ExcuseRange = 7000.0; // who helps may shoot around the shop
	constexpr double OfficerAccuracy = 0.15; // the police hold them, but need the player
	constexpr double PlayerWeight = 0.6;     // the player looks nearer to the machines than the officers do
	constexpr int Officers = 2;

	/** The dice of the side quest: the same row of numbers in both editions. */
	inline uint32_t NextDice(uint32_t Dice) { return Dice * 747796405u + 2891336453u; }
	/** 0 to Sides - 1; the low bits of such a row repeat too soon. */
	inline int Roll(uint32_t Dice, int Sides) { return static_cast<int>((Dice >> 12) % static_cast<uint32_t>(Sides)); }
	inline double WaitFor(double Least, double More, uint32_t Dice) { return Least + More * Roll(Dice, 1001) / 1000.0; }

	/** The machines of a robbery, different every time. No vault guard; later vaults send more of them, and from the third on perhaps a rifle. */
	inline std::vector<TTWeapons::RobberType> CrewFor(int Vault, uint32_t Dice)
	{
		using T = TTWeapons::RobberType;
		static const T Kinds[] = {T::Thug, T::Thug, T::Shotgunner, T::Rusher, T::Rifleman};
		const int Usual = std::min(5, 3 + (std::max(1, Vault) - 1) / 2);
		Dice = NextDice(Dice);
		const int Count = std::max(3, std::min(5, Usual - 1 + Roll(Dice, 3))); // two would be no match for the police;
		std::vector<T> Crew = {T::Thug};
		bool bRifle = Vault < 3;
		while (static_cast<int>(Crew.size()) < Count)
		{
			Dice = NextDice(Dice);
			Crew.push_back(Kinds[Roll(Dice, bRifle ? 4 : 5)]);
			bRifle |= Crew.back() == T::Rifleman; // one is enough
		}
		return Crew;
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
		uint32_t Dice = 1;
		bool bBetween = false; // on the way from one vault to the next: also right in front of the gate

		/** Seed is any number. */
		void Shuffle(uint32_t Seed)
		{
			Dice = NextDice(Seed);
			if (Now == Phase::Quiet) Left = WaitFor(FirstWait, FirstMore, Dice);
		}

		/** The player leaves the vault with the coin: most times there is an alarm soon after. */
		void VaultSecured()
		{
			if (Now != Phase::Quiet) return;
			Dice = NextDice(Dice);
			bBetween = Roll(Dice, SoonChance) != 0;
			if (!bBetween) return;
			Dice = NextDice(Dice);
			Left = std::min(Left, WaitFor(SoonWait, SoonMore, Dice));
		}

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
			bBetween = false;
			Dice = NextDice(Dice);
			Left = WaitFor(Gap, GapMore, Dice);
			return E;
		}
	};
}
