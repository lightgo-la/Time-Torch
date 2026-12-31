// Time Torch - engine-independent rules for the "Bitcoin maze" mission and the weapons.
// Like TTCoreLogic.h this must not include Unreal headers (it is also built by Tests/Offline).
#pragma once

#include "TTCoreLogic.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <vector>

namespace TTMaze
{
	using TTLogic::Vec2;

	// ------------------------------------------------------------------------------------
	// Layout: a walled maze compound north of the city's ring road (Unreal X = north).
	// ------------------------------------------------------------------------------------
	constexpr int NormalCells = 23;           // cells per side on the level NORMAL 1; the others are in TTStory::LevelFor
	constexpr int MaxCells = 61;              // the city keeps this much room free
	constexpr double CellSize = 420.0;        // cm
	constexpr double WallThickness = 40.0;
	constexpr double WallHeight = 420.0;
	constexpr double FloorTop = 2.0;          // floor slab top (z)
	constexpr double MaxSize = MaxCells * CellSize; // 25620 cm, about 256 m
	constexpr double CityEdge = TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5;
	constexpr double OriginX = CityEdge + 1600.0; // south (entrance) side of the maze
	constexpr double DoorY = 0.0;                 // the gate stays where it is, whatever the size (an odd number of cells)
	constexpr double NorthWorldEdge = OriginX + MaxSize + 2500.0;

	struct Cell
	{
		int I = 0; // along X
		int J = 0; // along Y
		Cell() = default;
		Cell(int InI, int InJ) : I(InI), J(InJ) {}
		bool operator==(const Cell& O) const { return I == O.I && J == O.J; }
		bool operator!=(const Cell& O) const { return !(*this == O); }
	};

	inline int Manhattan(const Cell& A, const Cell& B) { return std::abs(A.I - B.I) + std::abs(A.J - B.J); }

	/** Small deterministic RNG (xorshift32) so a seed gives the same maze everywhere. */
	struct Rng
	{
		uint32_t S;
		explicit Rng(uint32_t Seed) : S(Seed ? Seed : 0x9E3779B9u) {}
		uint32_t Next()
		{
			S ^= S << 13;
			S ^= S >> 17;
			S ^= S << 5;
			return S;
		}
		int Range(int N) { return N <= 0 ? 0 : (int)(Next() % (uint32_t)N); }
		double Unit() { return (Next() & 0xFFFFFFu) / double(0x1000000u); }
	};

	class Maze
	{
	public:
		int W = NormalCells;
		int H = NormalCells;
		/** Per cell: bit d set = passage open in direction d (TTLogic direction indices). */
		std::vector<uint8_t> Open;
		Cell Entrance;
		Cell Box;

		double SizeX() const { return W * CellSize; }
		double SizeY() const { return H * CellSize; }
		double MinY() const { return DoorY - SizeY() * 0.5; }
		bool InBounds(const Cell& C) const { return C.I >= 0 && C.J >= 0 && C.I < W && C.J < H; }
		int Index(const Cell& C) const { return C.I * H + C.J; }
		static Cell Step(const Cell& C, int D)
		{
			const Vec2 V = TTLogic::DirVec(D);
			return Cell(C.I + (int)V.X, C.J + (int)V.Y);
		}
		bool IsOpen(const Cell& C, int D) const { return InBounds(C) && (Open[Index(C)] & (1u << (D & 3))) != 0; }
		int OpenCount(const Cell& C) const
		{
			int N = 0;
			for (int D = 0; D < 4; ++D) N += IsOpen(C, D) ? 1 : 0;
			return N;
		}
		/** Opens the wall between C and its neighbour in direction D (or the outer wall). */
		void Carve(const Cell& C, int D)
		{
			Open[Index(C)] |= (uint8_t)(1u << (D & 3));
			const Cell N = Step(C, D);
			if (InBounds(N)) Open[Index(N)] |= (uint8_t)(1u << TTLogic::Opposite(D));
		}
		/** Neighbour reachable through an open passage (out-of-bounds exits are not neighbours). */
		bool CanMove(const Cell& C, int D) const { return IsOpen(C, D) && InBounds(Step(C, D)); }
	};

	inline std::vector<int> Distances(const Maze& M, const Cell& From)
	{
		std::vector<int> Dist(M.W * M.H, -1);
		if (!M.InBounds(From)) return Dist;
		std::deque<Cell> Q;
		Q.push_back(From);
		Dist[M.Index(From)] = 0;
		while (!Q.empty())
		{
			const Cell C = Q.front();
			Q.pop_front();
			for (int D = 0; D < 4; ++D)
			{
				if (!M.CanMove(C, D)) continue;
				const Cell N = Maze::Step(C, D);
				if (Dist[M.Index(N)] >= 0) continue;
				Dist[M.Index(N)] = Dist[M.Index(C)] + 1;
				Q.push_back(N);
			}
		}
		return Dist;
	}

	/** Shortest cell path A -> B inclusive (empty if unreachable). */
	inline std::vector<Cell> Path(const Maze& M, const Cell& A, const Cell& B)
	{
		std::vector<Cell> Out;
		if (!M.InBounds(A) || !M.InBounds(B)) return Out;
		const std::vector<int> Dist = Distances(M, B);
		if (Dist[M.Index(A)] < 0) return Out;
		Cell C = A;
		Out.push_back(C);
		while (C != B)
		{
			bool bStepped = false;
			for (int D = 0; D < 4 && !bStepped; ++D)
			{
				if (!M.CanMove(C, D)) continue;
				const Cell N = Maze::Step(C, D);
				if (Dist[M.Index(N)] == Dist[M.Index(C)] - 1)
				{
					C = N;
					bStepped = true;
				}
			}
			if (!bStepped)
			{
				// Inconsistent walls (one-sided passage): never loop forever.
				Out.clear();
				return Out;
			}
			Out.push_back(C);
		}
		return Out;
	}

	/**
	 * Recursive-backtracker maze from the entrance, plus a fraction of extra openings ("braiding")
	 * so there are loops to flank through. BranchFraction of the steps continue from a random earlier cell
	 * instead of the newest one: more side ways and dead ends. The entrance opens to the outside on the -X side and the
	 * Bitcoin box sits in the cell farthest from it.
	 */
	inline Maze Generate(uint32_t Seed, double BraidFraction = 0.08, int Width = NormalCells, int Height = NormalCells, double BranchFraction = 0.0)
	{
		Maze M;
		M.W = Width;
		M.H = Height;
		M.Open.assign(Width * Height, 0);
		M.Entrance = Cell(0, Height / 2);
		Rng R(Seed);

		std::vector<uint8_t> Visited(Width * Height, 0);
		std::vector<Cell> Stack;
		Stack.push_back(M.Entrance);
		Visited[M.Index(M.Entrance)] = 1;
		while (!Stack.empty())
		{
			size_t At = Stack.size() - 1;
			if (BranchFraction > 0.0 && R.Unit() < BranchFraction) At = (size_t)R.Range((int)Stack.size());
			const Cell C = Stack[At];
			int Options[4];
			int Count = 0;
			for (int D = 0; D < 4; ++D)
			{
				const Cell N = Maze::Step(C, D);
				if (M.InBounds(N) && !Visited[M.Index(N)]) Options[Count++] = D;
			}
			if (Count == 0)
			{
				Stack.erase(Stack.begin() + At);
				continue;
			}
			const int D = Options[R.Range(Count)];
			M.Carve(C, D);
			const Cell N = Maze::Step(C, D);
			Visited[M.Index(N)] = 1;
			Stack.push_back(N);
		}

		// Braid: open some interior walls (only +X / +Y so each wall is considered once).
		for (int I = 0; I < Width; ++I)
			for (int J = 0; J < Height; ++J)
				for (int D = 0; D < 2; ++D)
				{
					const Cell C(I, J);
					if (M.InBounds(Maze::Step(C, D)) && !M.IsOpen(C, D) && R.Unit() < BraidFraction) M.Carve(C, D);
				}

		M.Carve(M.Entrance, 2); // door to the outside

		const std::vector<int> Dist = Distances(M, M.Entrance);
		int Best = -1;
		for (int I = 0; I < Width; ++I)
			for (int J = 0; J < Height; ++J)
			{
				const int V = Dist[M.Index(Cell(I, J))];
				if (V > Best)
				{
					Best = V;
					M.Box = Cell(I, J);
				}
			}
		return M;
	}

	/** Dead ends (one opening), excluding entrance and box, farthest from the entrance first. */
	inline std::vector<Cell> DeadEnds(const Maze& M)
	{
		const std::vector<int> Dist = Distances(M, M.Entrance);
		std::vector<Cell> Out;
		for (int I = 0; I < M.W; ++I)
			for (int J = 0; J < M.H; ++J)
			{
				const Cell C(I, J);
				if (C != M.Entrance && C != M.Box && M.OpenCount(C) == 1) Out.push_back(C);
			}
		std::stable_sort(Out.begin(), Out.end(), [&](const Cell& A, const Cell& B) { return Dist[M.Index(A)] > Dist[M.Index(B)]; });
		return Out;
	}

	/**
	 * Robber start cells. [0] is the box guard (next to the box on the way out), [1] and [2] stand on the way
	 * from the gate to the box, so nobody crosses an empty maze; the rest are spread out. Never within
	 * MinFromEntrance steps of the entrance, and at least MinSpacing apart.
	 */
	inline std::vector<Cell> PlaceRobbers(const Maze& M, int Count, uint32_t Seed, int MinFromEntrance = 5, int MinSpacing = 3)
	{
		std::vector<Cell> Out;
		if (Count <= 0) return Out;
		const std::vector<Cell> ToExit = Path(M, M.Box, M.Entrance);
		Out.push_back(ToExit.size() > 1 ? ToExit[1] : M.Box);

		const std::vector<int> Dist = Distances(M, M.Entrance);
		std::vector<Cell> Candidates;
		for (int I = 0; I < M.W; ++I)
			for (int J = 0; J < M.H; ++J)
			{
				const Cell C(I, J);
				if (C != M.Box && Dist[M.Index(C)] >= MinFromEntrance) Candidates.push_back(C);
			}
		Rng R(Seed ^ 0xA5A5A5A5u);
		for (int K = (int)Candidates.size() - 1; K > 0; --K) std::swap(Candidates[K], Candidates[R.Range(K + 1)]);
		auto Add = [&](const Cell& C)
		{
			bool bFar = (int)Out.size() < Count && Dist[M.Index(C)] >= MinFromEntrance;
			for (const Cell& O : Out) bFar = bFar && Manhattan(C, O) >= MinSpacing;
			if (bFar) Out.push_back(C);
			return bFar;
		};
		// ToExit runs from the box to the gate: one soon after the gate, one half-way.
		const int Way = (int)ToExit.size() - 1;
		for (int Wanted : {MinFromEntrance + 2, Way / 2})
		{
			bool bPlaced = false;
			for (int Step = Wanted; Step < Way && !bPlaced; ++Step) bPlaced = Add(ToExit[Way - Step]);
			for (int Step = Wanted - 1; Step > 0 && !bPlaced; --Step) bPlaced = Add(ToExit[Way - Step]);
		}
		for (const Cell& C : Candidates) Add(C);
		return Out;
	}

	/** Every cell that can be walked to from From in at most Steps moves (From included). */
	inline std::vector<Cell> CellsWithin(const Maze& M, const Cell& From, int Steps)
	{
		std::vector<Cell> Out;
		const std::vector<int> Dist = Distances(M, From);
		for (int I = 0; I < M.W; ++I)
			for (int J = 0; J < M.H; ++J)
			{
				const int D = Dist[M.Index(Cell(I, J))];
				if (D >= 0 && D <= Steps) Out.push_back(Cell(I, J));
			}
		return Out;
	}

	/** Supply spots: dead ends, spaced apart, deepest first. */
	inline std::vector<Cell> PlaceSupplies(const Maze& M, int Count, int MinSpacing = 4)
	{
		std::vector<Cell> Out;
		for (const Cell& C : DeadEnds(M))
		{
			if ((int)Out.size() >= Count) break;
			bool bFar = true;
			for (const Cell& O : Out) bFar = bFar && Manhattan(C, O) >= MinSpacing;
			if (bFar) Out.push_back(C);
		}
		return Out;
	}

	// ---- world mapping ----
	inline Vec2 CellCenter(const Maze& M, const Cell& C) { return Vec2(OriginX + (C.I + 0.5) * CellSize, M.MinY() + (C.J + 0.5) * CellSize); }

	inline bool WorldToCell(const Maze& M, const Vec2& P, Cell& Out)
	{
		Out = Cell((int)std::floor((P.X - OriginX) / CellSize), (int)std::floor((P.Y - M.MinY()) / CellSize));
		return M.InBounds(Out);
	}

	inline bool IsInside(const Maze& M, const Vec2& P, double Margin = 0.0)
	{
		return P.X >= OriginX - Margin && P.X <= OriginX + M.SizeX() + Margin && std::abs(P.Y - DoorY) <= M.SizeY() * 0.5 + Margin;
	}

	/** The ground that the largest maze covers. */
	inline bool IsInCompound(const Vec2& P, double Margin = 0.0)
	{
		return P.X >= OriginX - Margin && P.X <= OriginX + MaxSize + Margin && std::abs(P.Y - DoorY) <= MaxSize * 0.5 + Margin;
	}

	/** Spot just outside the entrance (mission start / finish line). */
	inline Vec2 EntranceOutside() { return Vec2(OriginX - 250.0, DoorY); }

	struct WallBox
	{
		Vec2 Center;
		double SizeX = 0.0;
		double SizeY = 0.0;
		Cell C{-1, -1}; // it stands on this side of this cell; posts belong to none
		int Side = -1;
	};

	/** Axis-aligned wall boxes for every closed side, plus corner posts. */
	inline std::vector<WallBox> WallBoxes(const Maze& M)
	{
		std::vector<WallBox> Out;
		for (int I = 0; I < M.W; ++I)
			for (int J = 0; J < M.H; ++J)
			{
				const Cell C(I, J);
				const Vec2 Ctr = CellCenter(M, C);
				if (!M.IsOpen(C, 0)) Out.push_back({Vec2(Ctr.X + CellSize * 0.5, Ctr.Y), WallThickness, CellSize, C, 0});
				if (!M.IsOpen(C, 1)) Out.push_back({Vec2(Ctr.X, Ctr.Y + CellSize * 0.5), CellSize, WallThickness, C, 1});
				if (I == 0 && !M.IsOpen(C, 2)) Out.push_back({Vec2(Ctr.X - CellSize * 0.5, Ctr.Y), WallThickness, CellSize, C, 2});
				if (J == 0 && !M.IsOpen(C, 3)) Out.push_back({Vec2(Ctr.X, Ctr.Y - CellSize * 0.5), CellSize, WallThickness, C, 3});
			}
		for (int I = 0; I <= M.W; ++I)
			for (int J = 0; J <= M.H; ++J)
				Out.push_back({Vec2(OriginX + I * CellSize, M.MinY() + J * CellSize), WallThickness, WallThickness});
		return Out;
	}
} // namespace TTMaze

namespace TTWeapons
{
	enum class Weapon : uint8_t
	{
		Pistol,
		SMG,
		Shotgun,
		Rifle,
		Grenade, // thrown; TTBlastLogic.h says how these two fly and burst
		Bazooka,
		Sniper, // with a telescope
		Knife, // robbers only
		Count
	};

	constexpr int PlayerWeaponCount = 7; // Pistol..Sniper

	struct WeaponSpec
	{
		const char* Name;
		double Damage;        // per pellet
		double Interval;      // seconds between shots
		int Pellets;
		double SpreadDeg;     // cone half-angle for the player's shots
		double Range;         // cm
		int MagSize;          // 0 = no magazine (melee)
		double ReloadSeconds;
		bool bAutomatic;
		int StartReserve;     // -1 = unlimited
	};

	inline const WeaponSpec& Spec(Weapon W)
	{
		static const WeaponSpec Table[(int)Weapon::Count] = {
			{"PISTOL", 26.0, 0.25, 1, 1.0, 6000.0, 12, 1.2, false, -1},
			{"SMG", 14.0, 0.075, 1, 3.5, 4000.0, 30, 1.8, true, 90},
			{"SHOTGUN", 13.0, 0.85, 8, 6.5, 1800.0, 6, 2.4, false, 18},
			{"RIFLE", 36.0, 0.13, 1, 0.7, 9000.0, 25, 2.2, true, 50},
			{"GRENADES", 130.0, 0.9, 1, 0.0, 3000.0, 1, 0.7, false, 0},
			{"BAZOOKA", 170.0, 1.0, 1, 0.3, 9000.0, 1, 2.4, false, 0},
			{"SNIPER RIFLE", 150.0, 1.5, 1, 4.0, 30000.0, 5, 2.8, false, 0},
			{"KNIFE", 22.0, 0.7, 1, 0.0, 170.0, 0, 0.0, false, -1},
		};
		const int I = (int)W;
		return Table[(I >= 0 && I < (int)Weapon::Count) ? I : 0];
	}

	/** What is found for a weapon. */
	inline const char* RoundsOf(Weapon W)
	{
		static const char* const All[(int)Weapon::Count] = {"PISTOL AMMO", "SMG AMMO", "SHOTGUN AMMO", "RIFLE AMMO", "GRENADES", "ROCKETS", "SNIPER ROUNDS", ""};
		return All[(int)W];
	}

	/** So much closer the telescope of a weapon brings everything; 1: it has none. Through it a shot goes exactly where one looks. */
	constexpr double ZoomOf(Weapon W) { return W == Weapon::Sniper ? 5.0 : 1.0; }
	/** cm: so far a shot of the player is heard. */
	constexpr double HeardOf(Weapon W) { return W == Weapon::Grenade ? 900.0 : W == Weapon::Sniper ? 5000.0 : 3500.0; }

	inline double DamagePerSecond(Weapon W)
	{
		const WeaponSpec& S = Spec(W);
		return S.Damage * S.Pellets / S.Interval;
	}

	/** What lies in the dead ends of a maze, in this order. */
	struct Supply { bool bHealth; Weapon Gun; int Amount; };
	constexpr int MazeSupplies = 9;
	inline const Supply& InMaze(int K)
	{
		static const Supply All[MazeSupplies] = {{true, Weapon::Pistol, 50}, {false, Weapon::Shotgun, 12}, {false, Weapon::SMG, 60}, {false, Weapon::Rifle, 50}, {true, Weapon::Pistol, 50},
			{false, Weapon::Grenade, 2}, {true, Weapon::Pistol, 50}, {false, Weapon::Bazooka, 1}, {false, Weapon::Sniper, 10}};
		return All[K % MazeSupplies];
	}

	struct Ammo
	{
		int Mag = 0;
		int Reserve = 0; // -1 = unlimited
	};

	inline Ammo StartingAmmo(Weapon W)
	{
		const WeaponSpec& S = Spec(W);
		return Ammo{S.MagSize, S.StartReserve};
	}

	/** Consumes one round if possible. Melee weapons always fire. */
	inline bool TryFire(Ammo& A, Weapon W)
	{
		if (Spec(W).MagSize == 0) return true;
		if (A.Mag <= 0) return false;
		--A.Mag;
		return true;
	}

	inline bool CanReload(const Ammo& A, Weapon W)
	{
		const WeaponSpec& S = Spec(W);
		return S.MagSize > 0 && A.Mag < S.MagSize && A.Reserve != 0;
	}

	/** Fills the magazine from the reserve (unlimited reserve stays unlimited). */
	inline void Reload(Ammo& A, Weapon W)
	{
		if (!CanReload(A, W)) return;
		const int Need = Spec(W).MagSize - A.Mag;
		const int Take = A.Reserve < 0 ? Need : std::min(Need, A.Reserve);
		A.Mag += Take;
		if (A.Reserve > 0) A.Reserve -= Take;
	}

	inline void AddReserve(Ammo& A, int Rounds)
	{
		if (A.Reserve >= 0) A.Reserve += std::max(0, Rounds);
	}

	// ---- armed robbers ----
	enum class RobberType : uint8_t
	{
		Thug,       // pistol
		Shotgunner, // close range
		Rifleman,   // long range, accurate
		Rusher,     // knife, fast
		Boss,       // vault guard next to the Bitcoin box
		Sniper,     // a beam shows where it aims
		Grenadier,  // throws grenades behind cover
		Shield,     // nothing gets through from the front
		Medic,      // repairs the others
		Count
	};

	struct RobberSpec
	{
		const char* Name;
		Weapon Gun;
		double Health;
		double RunSpeed;
		double SightRange;
		double FireRange;
		double Accuracy;       // base hit chance per pellet at point blank
		double ReactionSeconds;
		double DamageScale;    // robbers hit softer than the player's guns
	};

	inline const RobberSpec& Robber(RobberType T)
	{
		static const RobberSpec Table[(int)RobberType::Count] = {
			{"Thug", Weapon::Pistol, 90.0, 430.0, 2600.0, 2200.0, 0.40, 0.55, 0.35},
			{"Shotgunner", Weapon::Shotgun, 120.0, 400.0, 2200.0, 1300.0, 0.55, 0.65, 0.35},
			{"Rifleman", Weapon::Rifle, 90.0, 380.0, 3600.0, 3200.0, 0.50, 0.75, 0.30},
			{"Rusher", Weapon::Knife, 70.0, 620.0, 2400.0, 160.0, 0.90, 0.25, 0.30},
			{"Vault Guard", Weapon::Rifle, 300.0, 360.0, 3000.0, 2800.0, 0.55, 0.45, 0.35},
			{"Sniper", Weapon::Sniper, 70.0, 350.0, 5200.0, 5000.0, 0.70, 0.90, 0.26},
			{"Grenadier", Weapon::SMG, 105.0, 380.0, 2600.0, 1900.0, 0.36, 0.70, 0.28},
			{"Shield Bearer", Weapon::Pistol, 130.0, 330.0, 2400.0, 1700.0, 0.42, 0.60, 0.35},
			{"Medic", Weapon::Pistol, 80.0, 440.0, 2400.0, 1800.0, 0.34, 0.70, 0.30},
		};
		const int I = (int)T;
		return Table[(I >= 0 && I < (int)RobberType::Count) ? I : 0];
	}

	/** Hit chance falls off with distance and is zero beyond fire range. */
	inline double HitChance(const RobberSpec& S, double Distance)
	{
		if (Distance > S.FireRange) return 0.0;
		const double Falloff = std::max(0.3, std::min(1.0, 1.2 - Distance / S.FireRange));
		return S.Accuracy * Falloff;
	}
	inline double HitChance(RobberType T, double Distance) { return HitChance(Robber(T), Distance); }

	/** The crew for one maze run: the guard first, then a mix of the others. */
	inline std::vector<RobberType> MazeRoster()
	{
		return {RobberType::Boss, RobberType::Rifleman, RobberType::Rifleman, RobberType::Shotgunner, RobberType::Shotgunner,
		        RobberType::Thug, RobberType::Thug, RobberType::Thug, RobberType::Rusher, RobberType::Rusher};
	}

	/** How many of the special kinds are known on a level and in a vault: they come one after the other, on the harder levels at once. */
	inline int SpecialsKnown(int Vault, int LevelIndex) { return std::max(0, std::min(4, (LevelIndex + 2 * (std::max(1, Vault) - 1)) / 2)); }
	/** The K-th special one of a crew. */
	inline RobberType Special(int K, int Vault, int LevelIndex)
	{
		static const RobberType Order[4] = {RobberType::Shield, RobberType::Medic, RobberType::Grenadier, RobberType::Sniper};
		const int Known = SpecialsKnown(Vault, LevelIndex);
		return Known <= 0 ? RobberType::Thug : Order[(K + std::max(1, Vault) - 1) % Known];
	}
} // namespace TTWeapons
