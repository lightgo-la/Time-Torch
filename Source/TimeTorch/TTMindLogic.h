#pragma once
// How clever the others are on every level, and what they do in the houses. Plain C++, the same for both editions:
// machines, zombies and rivals look for somebody they have lost, think ahead, step out of the line of fire, cut off the way,
// go into the houses, rage there from floor to floor, and leave through a window if that is shorter.

#include "TTHouseLogic.h"
#include "TTMazeLogic.h"
#include "TTStoryLogic.h"

#include <algorithm>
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
		double Homes;   // share of those in the streets who go into the houses
		int Floors;     // so many floors of a house they go through
		double Rage;    // seconds between two blows at what stands in a room
		bool bWindows;  // they jump through windows
	};

	/** Beginners meet simple ones, and every level adds a little. Zombies have no plan, but they do not give up either. */
	inline Mind MindFor(int LevelIndex, bool bZombie)
	{
		const int L = std::max(0, std::min(TTStory::LevelCount - 1, LevelIndex));
		const bool bClever = L >= TTStory::StepsPerTier && !bZombie;
		Mind M;
		M.Memory = bZombie ? 6.0 + 0.35 * L : 8.0 + 0.6 * L;
		M.Search = 1 + L / (bZombie ? 8 : 5);
		M.Foresee = bClever ? 0.4 + 0.05 * L : 0.0;
		M.Cover = bClever ? 0.25 + 0.01 * L : 0.0;
		M.Weave = bClever ? 90.0 + 4.0 * L : 0.0;
		M.Flank = bZombie || L < 3 ? 0.0 : L < 2 * TTStory::StepsPerTier ? 0.1 + 0.05 * (L - 3) : 0.5 + 0.01 * (L - 10);
		M.Homes = 0.3 + 0.01 * L;
		M.Floors = 1 + L / 6;
		M.Rage = 2.5 - 0.05 * L;
		M.bWindows = L >= TTStory::StepsPerTier;
		return M;
	}
	/** Is this one of the share? Always the same ones, spread over the crew. */
	inline bool IsOneOf(int Number, double Share) { return (Number * 7 + 3) % 20 < Share * 20.0 - 1e-9; }

	/** Out of the line of fire: once in a while, and for so long. */
	constexpr double CoverSeconds = 3.0, CoverAgain = 20.0;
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
