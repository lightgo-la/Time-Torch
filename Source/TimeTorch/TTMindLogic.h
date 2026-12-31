#pragma once
// How clever the others are on every level, and what they do in the houses. Plain C++, the same for both editions:
// machines, zombies and rivals look for somebody they have lost, think ahead, step out of the line of fire, cut off the way,
// go into the houses, rage there from floor to floor, and leave through a window if that is shorter.
// Who is shot at from a roof or out of a window finds out from where, shoots back, takes cover from it, or goes in and up the stairs.
// They also see, aim and strike like people who play at that level (Hand): nobody is quicker, surer or better informed than a person can be.

#include "TTHouseLogic.h"
#include "TTMazeLogic.h"
#include "TTStoryLogic.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace TTMind
{
	using TTLogic::Vec2;

	struct Mind
	{
		double Memory;  // seconds they look for somebody whom they have lost
		int Search;     // places they look at after the one where they saw them last
		double Foresee; // seconds they think ahead: they go to where somebody will be
		double Cover;   // below this share of their health they step out of the line of fire for a moment
		double Weave;   // cm/s from side to side while they shoot
		double Flank;   // share of a crew that cuts off the way
		int Team;       // so many come together: around the last corner they wait for each other
		double Homes;   // share of those in the streets who go into the houses
		int Floors;     // so many floors of a house they go through
		double Rage;    // seconds between two blows at what stands in a room
		bool bWindows;  // they jump through windows
		// When somebody shoots at them out of a house or from its roof:
		double Trace;   // seconds until they have found out from where
		double Astray;  // share of those who look for them on the wrong floor first
		double Reach;   // so much further than usual they see and shoot, once they know where to look
		double Storm;   // share of those with a gun who go in after them, up to the roof; blades and hands always do
		int Many;       // so many of them at the same time
		double Pin;     // seconds the others fire at the window or the edge where they saw somebody last
	};

	/** Beginners meet simple ones, and every level adds a little. Zombies learn later and less: from the third tier on they come from more than one side. */
	inline Mind MindFor(int LevelIndex, bool bZombie)
	{
		const int L = std::max(0, std::min(TTStory::LevelCount - 1, LevelIndex));
		const bool bClever = L >= TTStory::StepsPerTier && !bZombie;
		Mind M;
		M.Memory = bZombie ? 6.0 + 0.35 * L : 8.0 + 0.6 * L;
		M.Search = 1 + L / (bZombie ? 8 : 5);
		const bool bCunning = bZombie && L >= 2 * TTStory::StepsPerTier;
		M.Foresee = bClever ? 0.4 + 0.05 * L : bCunning ? 0.02 * L : 0.0;
		M.Cover = bClever ? 0.25 + 0.01 * L : 0.0;
		M.Weave = bClever ? 120.0 + 7.0 * L : 0.0;
		M.Flank = bZombie ? (bCunning ? 0.015 * L : 0.0) : L < 3 ? 0.0 : L < 2 * TTStory::StepsPerTier ? 0.1 + 0.05 * (L - 3) : 0.5 + 0.01 * (L - 10);
		M.Team = !bClever ? 0 : L <= 2 * TTStory::StepsPerTier ? 2 : 3;
		M.Homes = 0.3 + 0.01 * L;
		M.Floors = 1 + L / 6;
		M.Rage = 2.5 - 0.05 * L;
		M.bWindows = L >= TTStory::StepsPerTier;
		M.Trace = bZombie ? 3.6 - 0.08 * L : 3.2 - 0.11 * L;
		M.Astray = bZombie ? 0.6 - 0.015 * L : 0.5 - 0.02 * L;
		M.Reach = bZombie ? 1.0 : 1.0 + 0.025 * L;
		M.Storm = bZombie ? 1.0 : 0.2 + 0.02 * L;
		M.Many = (bZombie ? 4 : 2) + L / 4;
		M.Pin = bClever ? 0.6 + 0.1 * L : 0.0;
		return M;
	}
	// ---- how they play: like people ------------------------------------------------------------------------------------------
	/** What somebody can do with eyes and hands, from the first day (level 0) to a tournament (the last one). */
	struct Hand
	{
		double Again;  // seconds until they shoot at somebody who comes back into view
		double Turn;   // degrees per second they turn at most
		double First;  // how much further off the first shots are, as a share of a calm one
		double Settle; // seconds in which this goes down to a third
		double Delay;  // seconds they are behind what they see
		double Lead;   // share of a movement they make up for, once they have read it
		double Read;   // seconds they need to read a new movement: who changes direction is missed
		double Kick;   // how much further off every round of a burst is than the one before, as a share of a calm one
		int Burst;     // rounds in one go with an automatic weapon
		double Guess;  // cm they may be wrong about where a shot or a call came from
		double Raise;  // seconds between raising the arm and the blow: time to step back
		double Early;  // in a quiet moment they reload when less than this share is left
		double Blow;   // how hard the blows of zombies are: each hand counts for more on the harder levels
		double Swerve; // share of those without a gun who do not run straight into somebody's aim
	};
	inline Hand HandFor(int LevelIndex, bool bZombie)
	{
		const int L = std::max(0, std::min(TTStory::LevelCount - 1, LevelIndex));
		const double T = (double)L / (TTStory::LevelCount - 1);
		auto Mix = [T](double From, double To) { return From + (To - From) * T; };
		Hand H;
		H.Again = Mix(0.65, 0.24);
		H.Turn = Mix(200.0, 560.0);
		H.First = Mix(1.8, 0.8);
		H.Settle = Mix(0.9, 0.35);
		H.Delay = Mix(0.30, 0.15);
		H.Lead = Mix(0.35, 0.90);
		H.Read = Mix(0.70, 0.25);
		H.Kick = Mix(0.35, 0.12);
		H.Burst = 2 + L / 7;
		H.Guess = Mix(500.0, 120.0);
		H.Raise = Mix(0.50, 0.22);
		H.Blow = bZombie ? Mix(0.6, 1.8) : 1.0;
		H.Early = L < TTStory::StepsPerTier ? 0.0 : Mix(0.2, 0.65);
		H.Swerve = L < (bZombie ? 2 : 1) * TTStory::StepsPerTier ? 0.0 : Mix(0.1, bZombie ? 0.5 : 0.9);
		return H;
	}
	constexpr double Degree = 0.017453292519943295;
	/** Degrees to the side that a calm shot of somebody with the accuracy 1 is off (standard deviation), and how much less that is up and down. */
	constexpr double Calm = 1.15, Upright = 0.6;
	/** Nobody shoots as fast as the weapon can: so much slower. */
	constexpr double Pace = 2.1;
	/** Whoever runs at this speed (cm/s) aims half as well. */
	constexpr double RunsAt = 800.0;
	/** Out of sight for so long, and they have to find somebody again. */
	constexpr double Blink = 0.35;
	/** They shoot, or strike, when they look at least so far in that direction (degrees). */
	constexpr double Facing = 12.0, FacingBlade = 50.0;
	/** Seconds they step to one side before they think of something else: never in time with anything. */
	constexpr double StepLeast = 0.35, StepMost = 1.3;
	/** So much further than the arm reaches a blow still lands when somebody steps back (cm). */
	constexpr double Lunge = 35.0;
	/** How far off they are, in degrees to the side. Accuracy: of the type, the level and the vault together. Seen: seconds since they have had somebody in sight. Shot: which one of the burst. Speed: their own. */
	inline double WanderFor(const Hand& H, double Accuracy, double Seen, int Shot, double Speed)
	{
		return Calm / std::max(0.1, Accuracy) * (1.0 + H.First * std::exp(-std::max(0.0, Seen) / H.Settle) + H.Kick * Shot + Speed / RunsAt);
	}
	/** What they make of a movement after some more seconds. */
	inline Vec2 ReadOn(const Hand& H, const Vec2& Read, const Vec2& Moves, double Seconds) { return Read + (Moves * H.Lead - Read) * (1.0 - std::exp(-Seconds / H.Read)); }
	/** So far beside somebody they aim, in the same unit as the movement per second. */
	inline Vec2 Beside(const Hand& H, const Vec2& Read, const Vec2& Moves) { return (Read - Moves) * H.Delay; }
	/** Rounds in one go; at somebody far away single ones. */
	inline int BurstFor(const Hand& H, const TTWeapons::WeaponSpec& W, double DistanceShare) { return !W.bAutomatic ? 1 : DistanceShare > 0.6 ? std::max(1, H.Burst / 2) : H.Burst; }
	/** Seconds until the next round. Left: how many of the burst are still to come. The pause makes up for the quick rounds: as many in a minute as single shots. Dice: 0.8 to 1.3. */
	inline double NextRound(const TTWeapons::WeaponSpec& W, double Cadence, int Burst, int Left, double Dice)
	{
		const double Quick = 1.15 * W.Interval;
		return Left > 0 ? Quick : std::max(Quick, Burst * W.Interval * Cadence * Pace * Dice - (Burst - 1) * Quick);
	}
	/** The share of shots that hit a standing person (35 cm to each side, 90 up and down) when they are so far off. For the tests and for whoever wants to change the numbers. */
	inline double HitShare(double Wander, double Distance, double Aside = 0.0)
	{
		const double Side = std::tan(Wander * Degree) * Distance * std::sqrt(2.0), Up = Side * Upright;
		return 0.5 * (std::erf((35.0 - Aside) / Side) + std::erf((35.0 + Aside) / Side)) * std::erf(90.0 / Up);
	}

	/** Is this one of the share? Always the same ones, spread over the crew. */
	inline bool IsOneOf(int Number, double Share) { return (Number * 7 + 3) % 20 < Share * 20.0 - 1e-9; }

	/** Out of the line of fire: once in a while, and for so long. From somebody up there they hide more often. */
	constexpr double CoverSeconds = 3.0, CoverAgain = 20.0, DuckAgain = 8.0;
	/** Into a house further away than this nobody goes after somebody; at the door they wait for each other when they are this close to it (cm). */
	constexpr double StormFar = 9000.0, DoorNear = 800.0, DoorHere = 250.0;
	inline bool GoesIn(const Mind& M, int Number, bool bBlade) { return bBlade || IsOneOf(Number + 11, M.Storm); }
	/** On which floor they look for somebody who shoots out of a house: on the right one, or on the one next to it. Highest: the roof counts. Dice, Way: 0 to 1. */
	inline int FloorFor(const Mind& M, int Level, int Highest, double Dice, double Way)
	{
		if (Dice >= M.Astray || Highest < 1) return Level;
		return Level <= 0 ? 1 : Level >= Highest ? Highest - 1 : Level + (Way < 0.5 ? -1 : 1);
	}
	/** Nobody on the floor where they thought somebody was: so many of those beside it they look at as well. */
	inline int FloorsMore(const Mind& M) { return M.Search >= 3 ? 2 : 1; }
	/** The next of these, the one above first. Done: how many they have seen already. -1 = no more. */
	inline int NextFloor(const Mind& M, int Guess, int Highest, int Done)
	{
		const int Up = Guess < Highest ? Guess + 1 : -1, Down = Guess > 0 ? Guess - 1 : -1;
		const int First = Up >= 0 ? Up : Down, Second = Up >= 0 ? Down : -1;
		return Done >= FloorsMore(M) ? -1 : Done == 0 ? First : Done == 1 ? Second : -1;
	}
	/** They wait for each other at most so long (seconds), at this distance from where somebody must be; who is within Beside counts as here (cm). */
	constexpr double GatherSeconds = 4.0, GatherNear = 500.0, GatherFar = 1500.0, GatherHere = 700.0, GatherComing = 3200.0;
	/** From floors up to this one they jump. A fall hurts them less than the player and never finishes them. */
	constexpr int JumpsFrom = 1, ZombieJumpsFrom = 2;
	constexpr double FallScale = 0.6;
	inline double AfterFall(double Health, double MaxHealth, double Drop) { return std::max(std::min(Health, 0.08 * MaxHealth), Health - FallScale * TTHouse::FallShare(Drop) * MaxHealth); }

	/** Houses this close to them can be the next one (cm); in the one where the player is they are looked for first. */
	constexpr double HouseNear = 4500.0;
	/** Seconds until the next one goes into a house, and how many are in houses at the same time. */
	constexpr double VisitEvery = 4.0;
	constexpr int VisitsAtOnce = 6;
	/** Every third of those who come up around the player does so inside a house. */
	constexpr int InsideEvery = 3;

	/** Something to break in a house: the things at a place, or a window (Pane >= 0). */
	struct Stop
	{
		int Level = 0;
		Vec2 At;
		int Side = 0, Sign = 1, Pane = -1;
		Vec2 Out; // the place outside of the window
	};
	/** What one of them does in a house: from floor to floor, three places on each. From: the floor where it begins; Highest: the last one that is there (the roof counts). */
	inline std::vector<Stop> RoundsIn(TTHouse::Home& H, uint32_t Seed, int From, int Floors, int Highest)
	{
		TTMaze::Rng R(Seed * 2654435761u + 11u);
		const int Top = std::max(0, std::min(H.Floors(), Highest));
		std::vector<Stop> All;
		int Level = std::max(0, std::min(Top, From));
		const int Way = Level == 0 ? 1 : Level == Top ? -1 : R.Range(2) ? 1 : -1;
		for (int K = 0; K < Floors && Level >= 0 && Level <= Top; ++K, Level += Way)
		{
			std::vector<Stop> Here;
			for (const Vec2& P : H.On(Level).Lie) { Stop S; S.Level = Level; S.At = P; Here.push_back(S); }
			if (Level < H.Floors())
			{
				const std::vector<TTHouse::Home::Window>& Windows = H.WindowsOn(Level);
				for (int N = 0; N < 2 && !Windows.empty(); ++N)
				{
					const TTHouse::Home::Window& W = Windows[R.Range((int)Windows.size())];
					if (!W.bOut || (!Here.empty() && Here.back().Pane == W.Pane && Here.back().Side == W.Side && Here.back().Sign == W.Sign)) continue;
					Stop S;
					S.Level = Level; S.At = W.In; S.Side = W.Side; S.Sign = W.Sign; S.Pane = W.Pane; S.Out = W.Out;
					Here.push_back(S);
				}
			}
			for (int N = (int)Here.size() - 1; N > 0; --N) std::swap(Here[N], Here[R.Range(N + 1)]);
			for (int N = 0; N < (int)Here.size() && N < 3; ++N) All.push_back(Here[N]);
		}
		return All;
	}
}
