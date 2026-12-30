// Time Torch - engine-independent rules for walls that break: how much a piece of a wall endures, what is left of
// the wall around a hole, and what goes through. Like TTCoreLogic.h this must not include Unreal headers.
#pragma once

#include "TTHouseLogic.h"
#include "TTMazeLogic.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace TTBreach
{
	/** A part of a wall that looks in one direction, cm: along it from the middle, and up from its foot. */
	struct Rect
	{
		double A0 = 0.0, A1 = 0.0, Z0 = 0.0, Z1 = 0.0;
		bool IsValid() const { return A1 > A0 && Z1 > Z0; }
		bool Has(double A, double Z) const { return A >= A0 && A < A1 && Z >= Z0 && Z < Z1; }
	};
	/** A wall breaks in panels: columns side by side, rows from the floor up. Two rows are high enough to walk through. */
	struct Panel
	{
		int Column = -1, Row = -1;
		bool IsValid() const { return Column >= 0; }
	};
	constexpr int Rows = 3, WalkRows = 2;

	// ---- houses: each front on each floor --------------------------------------------------------------------------

	constexpr double Pillar = 60.0;   // so much stays at both ends: the corners carry the house
	constexpr double PanelWide = 120.0;
	inline double HouseRow(int K) { static const double Up[Rows + 1] = {0.0, 113.0, 227.0, TTHouse::Ceiling}; return Up[K]; } // the edge of the next floor stays
	inline int ColumnsOf(double Wide) { return std::max(1, (int)std::floor((Wide - 2.0 * Pillar) / PanelWide + 0.5)); }
	/** Along: from the middle of the front, Up: from the floor. */
	inline Panel HousePanelAt(double Wide, double Along, double Up)
	{
		Panel P;
		const double Half = Wide * 0.5 - Pillar;
		if (std::fabs(Along) >= Half || Up < 0.0 || Up >= TTHouse::Ceiling) return P;
		const int N = ColumnsOf(Wide);
		P.Column = std::min(N - 1, (int)std::floor((Along + Half) / (2.0 * Half / N)));
		P.Row = Up < HouseRow(1) ? 0 : Up < HouseRow(2) ? 1 : 2;
		return P;
	}
	inline Rect HouseRect(double Wide, const Panel& P)
	{
		const double Half = Wide * 0.5 - Pillar, W = 2.0 * Half / ColumnsOf(Wide);
		return {-Half + P.Column * W, -Half + (P.Column + 1) * W, HouseRow(P.Row), HouseRow(P.Row + 1)};
	}

	// ---- the maze: every wall between two posts --------------------------------------------------------------------

	constexpr int MazeColumns = 3;
	constexpr double MazeHalf = (TTMaze::CellSize - TTMaze::WallThickness) * 0.5; // the posts stay
	constexpr double MazeRow = TTMaze::WallHeight / Rows;
	inline Panel MazePanelAt(double Along, double Up)
	{
		Panel P;
		if (std::fabs(Along) >= MazeHalf || Up < 0.0 || Up >= TTMaze::WallHeight) return P;
		P.Column = std::min(MazeColumns - 1, (int)std::floor((Along + MazeHalf) / (2.0 * MazeHalf / MazeColumns)));
		P.Row = std::min(Rows - 1, (int)std::floor(Up / MazeRow));
		return P;
	}
	inline Rect MazeRect(const Panel& P)
	{
		const double W = 2.0 * MazeHalf / MazeColumns;
		return {-MazeHalf + P.Column * W, -MazeHalf + (P.Column + 1) * W, P.Row * MazeRow, (P.Row + 1) * MazeRow};
	}
	/** Where one walks through a wall with a hole in this column: from its middle. */
	inline double GapAlong(int Column) { return (Column - (MazeColumns - 1) * 0.5) * 2.0 * MazeHalf / MazeColumns; }

	// ---- what they endure ------------------------------------------------------------------------------------------

	/** Hedge, brick, stone, steel, obsidian. The wall around the maze is twice as strong. */
	inline double MazeHealth(int Tier, bool bOuter) { static const double All[5] = {130.0, 220.0, 300.0, 430.0, 560.0}; return All[std::max(0, std::min(4, Tier))] * (bOuter ? 2.0 : 1.0); }
	/** Plaster, glass, brick, concrete, as House::Style. */
	inline double HouseHealth(int Style) { static const double All[4] = {170.0, 140.0, 220.0, 300.0}; return All[std::max(0, std::min(3, Style))]; }
	/** How much a weapon does to a wall for each point of damage. Shotguns and explosives open walls, small rounds hardly do. */
	inline double WallShare(TTWeapons::Weapon W) { static const double All[(int)TTWeapons::Weapon::Count] = {0.4, 0.45, 1.6, 1.1, 4.8, 4.0, 0.5, 0.0}; return All[(int)W]; }
	/** What is left of a bullet behind a wall that is as soft as leaves: only the two rifles go through, that of a sniper hardly weaker. */
	inline double Pierce(TTWeapons::Weapon W) { return W == TTWeapons::Weapon::Sniper ? 0.9 : W == TTWeapons::Weapon::Rifle ? 0.65 : 0.0; }
	inline double MazeSoft(int Tier) { static const double All[5] = {1.0, 0.8, 0.65, 0.45, 0.35}; return All[std::max(0, std::min(4, Tier))]; }
	inline double HouseSoft(int Style) { static const double All[4] = {0.85, 1.0, 0.8, 0.65}; return All[std::max(0, std::min(3, Style))]; }
	/** So far explosives open walls, cm. */
	inline double BlastReach(TTWeapons::Weapon W) { return W == TTWeapons::Weapon::Bazooka ? 260.0 : W == TTWeapons::Weapon::Grenade ? 220.0 : 0.0; }
	/** Damage to a panel that is so far from the middle of the blast. */
	inline double BlastOnWall(TTWeapons::Weapon W, double Distance)
	{
		const double Reach = BlastReach(W);
		return Distance >= Reach ? 0.0 : TTWeapons::Spec(W).Damage * WallShare(W) * (1.0 - (Distance / Reach) * (Distance / Reach));
	}
	constexpr double Others = 0.3; // what the shots of everybody else do to walls: the player opens them, a fight only leaves traces
	constexpr double Pane = 0.5;   // what a shot through a window does to the wall around it, as a share of a hit: shop fronts are nearly all glass
	/** 0 whole, 1 cracked, 2 about to fall, 3 gone. Left: share of its health. */
	inline int Stage(double Left) { return Left <= 0.0 ? 3 : Left < 0.34 ? 2 : Left < 0.67 ? 1 : 0; }

	// ---- what is left of a wall ------------------------------------------------------------------------------------

	/** Cuts a hole into a part: what is below, above and on both sides of it. */
	inline void Cut(const Rect& Part, const Rect& Hole, std::vector<Rect>& Out)
	{
		const Rect H{std::max(Part.A0, Hole.A0), std::min(Part.A1, Hole.A1), std::max(Part.Z0, Hole.Z0), std::min(Part.Z1, Hole.Z1)};
		if (!H.IsValid()) { Out.push_back(Part); return; }
		auto Add = [&Out](double A0, double A1, double Z0, double Z1) { if (A1 - A0 > 0.5 && Z1 - Z0 > 0.5) Out.push_back({A0, A1, Z0, Z1}); };
		Add(Part.A0, Part.A1, Part.Z0, H.Z0);
		Add(Part.A0, Part.A1, H.Z1, Part.Z1);
		Add(Part.A0, H.A0, H.Z0, H.Z1);
		Add(H.A1, Part.A1, H.Z0, H.Z1);
	}
	inline std::vector<Rect> Rest(const Rect& Part, const std::vector<Rect>& Holes)
	{
		std::vector<Rect> Now{Part}, Next;
		for (const Rect& H : Holes)
		{
			Next.clear();
			for (const Rect& P : Now) Cut(P, H, Next);
			Now.swap(Next);
		}
		return Now;
	}
} // namespace TTBreach
