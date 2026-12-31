// The mode ZOMBIES: rules without Unreal, shared with the tests and the browser edition.
// The clock has stopped and with it everybody in the streets. They carry no weapons; they come in crowds, to noise and to light.
#pragma once

#include "TTKindLogic.h"
#include "TTStoryLogic.h"

#include <algorithm>

namespace TTZombie
{
	using TTWeapons::RobberType;
	using TTWeapons::Weapon;

	/** Lighting the torch slows them down, but whoever is so near sees the light, also around a corner (cm). */
	constexpr double LightCalls = 900.0;
	/** Around the player in the city, where nobody else is left. */
	constexpr int InTheStreets = 18; // every third one is in a house
	constexpr double StreetNear = 2500.0, StreetFar = 7000.0, StreetLeaves = 11000.0;
	constexpr double GiveUpSeconds = 6.0;
	constexpr int MostInMaze = 60;

	/** Thug = the slow ones, Rusher = the quick ones, Boss = the giant next to the coin. All fight with bare hands. */
	inline const TTWeapons::RobberSpec& Spec(RobberType T)
	{
		static const TTWeapons::RobberSpec Slow = {"Sleepwalker", Weapon::Knife, 75.0, 250.0, 1800.0, 160.0, 0.9, 0.5, 0.26};
		static const TTWeapons::RobberSpec Quick = {"Runner", Weapon::Knife, 45.0, 520.0, 2200.0, 160.0, 0.9, 0.3, 0.24};
		static const TTWeapons::RobberSpec Giant = {"Giant", Weapon::Knife, 420.0, 300.0, 2200.0, 160.0, 0.9, 0.6, 0.6};
		static const TTWeapons::RobberSpec Screams = {"Screamer", Weapon::Knife, 55.0, 270.0, 2600.0, 160.0, 0.9, 0.4, 0.2};
		static const TTWeapons::RobberSpec Spits = {"Spitter", Weapon::Knife, 60.0, 260.0, 2200.0, 160.0, 0.9, 0.5, 0.22};
		static const TTWeapons::RobberSpec Bursts = {"Bloater", Weapon::Knife, 170.0, 200.0, 1800.0, 160.0, 0.9, 0.6, 0.3};
		switch (T)
		{
		case RobberType::Boss: return Giant;
		case RobberType::Rusher: return Quick;
		case TTKind::Screamer: return Screams;
		case TTKind::Spitter: return Spits;
		case TTKind::Bloater: return Bursts;
		default: return Slow;
		}
	}

	/** More of them than guard machines, but without a plan: nobody cuts off the way, and a cry does not reach far. */
	inline TTStory::Difficulty SkillFor(int Vault, int Level)
	{
		TTStory::Difficulty D = TTStory::ForVault(Vault, Level);
		D.Tactics = 0;
		D.Radio *= 0.5;
		D.Robbers = std::max(D.Robbers, std::min(MostInMaze, D.Robbers * 8 / 5 + 2));
		return D;
	}

	/** Every sixth one is of a special kind; they come one after the other, on the harder levels at once. */
	inline RobberType KindFor(int Number, int Vault, int Level)
	{
		static const RobberType Order[3] = {TTKind::Bloater, TTKind::Screamer, TTKind::Spitter};
		const int Known = std::max(0, std::min(3, (Level + 2 * (std::max(1, Vault) - 1) + 1) / 2));
		return Known > 0 && Number % 6 == 4 ? Order[(Number / 6 + std::max(1, Vault) - 1) % Known] : Number % 4 == 3 ? RobberType::Rusher : RobberType::Thug;
	}

	/** The giant first; every fourth one runs. */
	inline std::vector<RobberType> Horde(int Vault, int Level)
	{
		std::vector<RobberType> Out;
		const int Count = SkillFor(Vault, Level).Robbers, Giants = TTStory::LevelFor(Level).Elites;
		for (int K = 0; K < Count; ++K) Out.push_back(K % 8 == 0 && K / 8 < Giants ? RobberType::Boss : KindFor(K, Vault, Level));
		return Out;
	}

	/** A car keeps them out: they only strike who is on foot. */
	constexpr bool ReachesIntoCars = false;

	/** What one of them had in the pockets. Nobody drops a weapon here, so the shotgun and the others are found this way. */
	struct Loot
	{
		bool bHealth;
		Weapon Gun;
		int Amount; // 0 = nothing
	};
	inline Loot LootOf(int Number, RobberType T)
	{
		if (T == RobberType::Boss) return {false, Weapon::Rifle, 50};
		static const Loot All[8] = {{true, Weapon::Pistol, 25}, {false, Weapon::Shotgun, 8}, {false, Weapon::SMG, 40}, {false, Weapon::Pistol, 0},
			{true, Weapon::Pistol, 25}, {false, Weapon::Shotgun, 8}, {false, Weapon::SMG, 40}, {false, Weapon::Grenade, 1}};
		return All[((Number % 8) + 8) % 8];
	}

	/** Steps of the tutorial that speak about traffic or machines stay without words. */
	inline bool IsSpoken(TTStory::Lesson S) { return S != TTStory::Lesson::Drive && S != TTStory::Lesson::Aim; }

	/** True when the mode has its own words for this moment (perhaps none). */
	inline bool HasLines(TTStory::Moment M)
	{
		using TTStory::Moment;
		return M == Moment::Intro || M == Moment::VaultOpen || M == Moment::Enter || M == Moment::Secured || M == Moment::Guard || M == Moment::GuardDown || M == Moment::Ending;
	}

	inline std::vector<TTStory::Line> OwnLines(TTStory::Moment M, int Vault)
	{
		using TTStory::Line;
		using TTStory::Moment;
		const int C = std::max(1, Vault) - 1;
		const TTStory::Job& Job = TTStory::JobFor(Vault);
		switch (M)
		{
		case Moment::Intro:
			return {{"Dead1", "WICK", "It's Wick. Stay away from the windows. The big clock stopped tonight, and everybody in the streets stopped with it."},
			        {"Dead2", "WICK", "They still walk, but nobody is home. Their hours are locked in the maze, in the north. Bring the coin back, and they wake up."}};
		case Moment::VaultOpen:
			if (Job.Keys > 0 && Job.bGateCloses) return {{"DeadOpen5", "WICK", "One key card, one coin, and a gate that closes. And all of them between you and the way out."}};
			if (Job.bGateCloses) return {{"DeadOpen3", "WICK", "When you take the coin, the gate starts to close. They are slow. The gate is not."}};
			if (Job.Pieces > 0) return {{"DeadOpen4", "WICK", "The coin is in three pieces, and each one has its crowd. Bring me all three."}};
			if (Job.Keys > 0) return {{"DeadOpen2", "WICK", "The case is locked. Two key cards, in dead ends. I know. I did not choose that word."}};
			return {{"DeadOpen1", "WICK", "The gate stands open. Nobody guards it any more. They just stand there, in the dark."}};
		case Moment::Enter:
		{
			static const Line L[3] = {
				{"DeadEnter1", "WICK", "Quiet now. They come to noise, and they come to light. The torch slows them down, but it also calls them."},
				{"DeadEnter2", "WICK", "The slow ones come in crowds. The quick ones come alone. Keep a way open behind you."},
				{"DeadEnter3", "EMBER", "They all wear watches, Wick. Every one of them stopped at the same minute."}};
			return {L[C % 3]};
		}
		case Moment::Secured:
		{
			static const Line L[2] = {
				{"DeadDone1", "WICK", "One hour back. Down in the street, somebody just asked what time it is."},
				{"DeadDone2", "WICK", "Listen. The clock. And a few of them have sat down on the kerb, and are rubbing their eyes."}};
			return {L[C % 2]};
		}
		case Moment::Ending:
			return {{"DeadEnd1", "WICK", "That was the last of the stolen hours. They are waking up, all over the city. They want to know how long they slept."},
			        {"DeadEnd2", "EMBER", "Tell them it's early, Wick. Tell them they have time."}};
		default: return {};
		}
	}

	/** The words for both modes. */
	inline std::vector<TTStory::Line> LinesFor(bool bZombies, TTStory::Moment M, int Vault, bool bExplorer, int Turn)
	{
		return bZombies && HasLines(M) ? OwnLines(M, Vault) : TTStory::Lines(M, Vault, bExplorer, Turn);
	}
}
