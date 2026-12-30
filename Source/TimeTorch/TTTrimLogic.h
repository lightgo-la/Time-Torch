#pragma once
// What hangs on the fronts of the houses: sills, awnings, canopies, drain pipes, fire escapes, lamps and so on.
// Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web; site/play/trims.mjs is a port of it.

#include "TTHouseLogic.h"

#include <vector>

namespace TTTrim
{
	using TTHouse::House;

	/** The meshes are SM_Trim* and those of the same names in site/play/shapes.mjs. They look to +X, away from the wall, and are long along Y. */
	enum class Deco : uint8_t { Sill, Hood, Flowers, Awning, Blind, Canopy, Pipe, Cooler, Lamp, Escape, Fin, Belt, Pier, Dish, Vent, Spots };
	constexpr int Decos = 16;
	/** How wide and high each of them is as a mesh; those with a 1 are stretched to the size they need. */
	struct Shape { double Wide, High; int bWide, bHigh; };
	inline const Shape& ShapeOf(Deco D)
	{
		static const Shape All[Decos] = {{100, 8, 1, 1}, {100, 16, 1, 0}, {110, 34, 0, 0}, {100, 86, 1, 0}, {100, 86, 1, 0}, {230, 60, 0, 0}, {14, 340, 0, 0}, {80, 56, 0, 0}, {20, 34, 0, 0}, {116, 340, 0, 0}, {6, 100, 0, 1}, {100, 18, 1, 0}, {34, 100, 1, 1}, {62, 62, 0, 0}, {90, 40, 0, 0}, {360, 40, 0, 0}};
		return All[static_cast<int>(D)];
	}
	/** Small ones are drawn only close by. */
	inline bool IsSmall(Deco D) { return D == Deco::Sill || D == Deco::Hood || D == Deco::Flowers || D == Deco::Cooler || D == Deco::Lamp || D == Deco::Dish || D == Deco::Vent || D == Deco::Spots; }

	/** Colours: 0 as the wall, 1 as the ground floor, 2 stone, 3 iron, 4 white metal, then those of awnings and flowers. */
	constexpr int Wall = 0, Shopfront = 1, Stone = 2, Iron = 3, White = 4, Cloth = 5, Cloths = 8, Paints = 13;
	struct Paint { double R, G, B; };
	inline Paint PaintOf(int K, const Paint& Of)
	{
		static const Paint All[Paints] = {{0, 0, 0}, {0, 0, 0}, {0.60, 0.58, 0.53}, {0.05, 0.055, 0.06}, {0.70, 0.71, 0.70}, {0.42, 0.05, 0.04}, {0.04, 0.20, 0.10}, {0.04, 0.08, 0.26}, {0.55, 0.33, 0.05}, {0.25, 0.03, 0.07}, {0.03, 0.22, 0.25}, {0.60, 0.20, 0.03}, {0.44, 0.40, 0.33}};
		if (K == Wall) return {Of.R * 1.12 + 0.02, Of.G * 1.12 + 0.02, Of.B * 1.12 + 0.02};
		if (K == Shopfront) return {Of.R * 0.30 + 0.07, Of.G * 0.30 + 0.07, Of.B * 0.30 + 0.075};
		return All[K];
	}

	struct Ornament
	{
		Deco What = Deco::Sill;
		int Side = 0, Sign = 1, Level = 0;
		double Along = 0.0, Up = 0.0;  // its middle, from the middle of the front; its foot, from the floor
		double Wide = 0.0, High = 0.0;
		int Paint = 0;
	};
	/** A number for a place of a house: the same in both editions. */
	inline uint32_t Dice(uint32_t Pick, int Level, int Front, int Bay)
	{
		uint32_t X = Pick * 2654435761u ^ static_cast<uint32_t>(Level + 1) * 73856093u ^ static_cast<uint32_t>(Front + 1) * 19349663u ^ static_cast<uint32_t>(Bay + 1) * 83492791u;
		X ^= X >> 15;
		X *= 2246822519u;
		return X ^ X >> 13;
	}

	/** Everything on the four fronts of a house. */
	inline std::vector<Ornament> TrimsOf(const House& H)
	{
		std::vector<Ornament> All;
		const int S = std::max(0, std::min(3, H.Style)), Low = TTHouse::LowFloors(H.Floors);
		const bool bPublic = H.bHospital || H.bStation;
		const std::vector<TTHouse::Door> Doors = TTHouse::Doors(H);
		for (int Side = 0; Side < 2; ++Side) for (const int Sign : {-1, 1})
		{
			const int Front = Side * 2 + (Sign > 0);
			const bool bStreet = TTHouse::ToStreet(H, Side, Sign);
			const uint32_t Own = Dice(H.Pick, 40, Front, 0);
			const auto Add = [&](Deco What, int Level, double Along, double Up, int Paint, double Wide = 0.0, double High = 0.0)
			{
				const Shape& Mesh = ShapeOf(What);
				All.push_back({What, Side, Sign, Level, Along, Up, Mesh.bWide ? Wide : Mesh.Wide, Mesh.bHigh ? High : Mesh.High, Paint});
			};
			const bool bNames = !bPublic && Sign == (Side ? H.SignY : H.SignX); // where TTCityGenerator hangs names of shops
			int Door = -1;
			for (const TTHouse::Door& D : Doors) if (D.Side == Side && (Side ? D.Out.Y : D.Out.X) * Sign > 0.0) Door = TTHouse::DoorBay(H, Side);
			// Iron stairs between two windows of old houses.
			const TTHouse::Glass First = TTHouse::GlassOf(H, std::min(1, H.Floors - 1), Side);
			const int Stairs = (S == 2 || S == 0) && H.Floors >= 3 && H.Floors <= 12 && !bPublic && First.Bays > 2 && Own % (S == 2 ? 2 : 4) == 0 ? 1 + static_cast<int>(Own / 8 % static_cast<uint32_t>(First.Bays - 1)) : 0;
			for (int Level = 0; Level < H.Floors; ++Level)
			{
				const TTHouse::Glass G = TTHouse::GlassOf(H, Level, Side);
				const double Edge = G.Width * 0.5;
				const auto Middle = [&](int K) { return (K + 0.5) * G.Bay - Edge; };
				if (Level == 0)
				{
					Add(Deco::Belt, 0, 0.0, 328.0, Wall, G.Width + 24.0);
					for (int K = 0; K <= G.Bays; ++K)
					{
						const double At = std::max(17.0 - Edge, std::min(Edge - 17.0, K * G.Bay - Edge));
						Add(Deco::Pier, 0, At, 0.0, Shopfront, 34.0, 268.0);
						if (bStreet && K > 0 && K < G.Bays) Add(Deco::Lamp, 0, At, 196.0, Iron);
					}
				}
				if (TTHouse::ShopWindows(H, Level))
				{
					for (int K = 0; K < G.Bays; ++K)
					{
						if (Level) continue;
						const uint32_t D = Dice(H.Pick, 0, Front, K);
						if (K == Door)
						{
							if (!H.bHospital) Add(Deco::Canopy, 0, Middle(K), 264.0, Iron);
							continue;
						}
						Add(Deco::Pier, 0, Middle(K), 0.0, Shopfront, 2.0 * G.Half, 22.0); // the foot of the shop window
						if (bNames && TTStreet::ShopAt(H.Pick, Side, K) >= 0) { if (D % 2 == 0) Add(Deco::Spots, 0, Middle(K), 334.0, Iron); }
						else if (bPublic) continue;
						else if (bStreet || D % 4 == 0) Add(D / 8 % 2 ? Deco::Awning : Deco::Blind, 0, Middle(K), 262.0, Cloth + static_cast<int>(Own / 64 % Cloths), 2.0 * G.Half + 12.0); // no bare board where a name could be
						else Add(Deco::Vent, 0, Middle(K), 280.0, Iron);
					}
				}
				else for (int K = 0; K < G.Bays; ++K)
				{
					const uint32_t D = Dice(H.Pick, Level, Front, K);
					if (S == 1) continue;
					Add(Deco::Sill, Level, Middle(K), G.Z0 - 8.0, S == 3 ? Wall : Stone, S == 3 ? G.Bay : 2.0 * G.Half + 20.0, S == 3 ? 12.0 : 8.0);
					if (S == 3) continue;
					if (S == 2 || H.Pick % 2 == 0) Add(Deco::Hood, Level, Middle(K), G.Z1 + 2.0, Stone, 2.0 * G.Half + 24.0);
					if (bPublic) continue;
					if (bStreet && Level < 8 && D % 6 == 0) Add(Deco::Flowers, Level, Middle(K), G.Z0, Cloth + static_cast<int>(D / 16 % 5));
					else if (D % (bStreet ? 11u : 4u) == 1) Add(Deco::Cooler, Level, Middle(K), G.Z0 - 70.0, White);
					if (Level > 1 && D / 32 % 19 == 2 && K + 1 != Stairs) Add(Deco::Dish, Level, Middle(K) + G.Half + 38.0, 150.0, White);
				}
				if (Stairs && Level > 0) Add(Deco::Escape, Level, Stairs * G.Bay - Edge, 0.0, Iron);
				if (S != 1 && H.Floors <= 18 && (!bStreet || Own / 512 % 2)) Add(Deco::Pipe, Level, (Own / 1024 % 2 ? 1.0 : -1.0) * (Edge - 20.0), 0.0, S == 3 ? White : Iron);
				// Long bars of steel between the windows of glass houses, in one piece as far as the front goes.
				if (S == 1 && (Level == 1 || (Level == Low && Low < H.Floors)))
				{
					const int End = Level < Low ? Low : H.Floors, From = TTHouse::ShopWindows(H, Level) ? Level + 1 : Level;
					const TTHouse::Glass Upper = TTHouse::GlassOf(H, From, Side);
					for (int K = 0; K <= Upper.Bays && From < End; ++K) Add(Deco::Fin, From, std::max(3.0 - Edge, std::min(Edge - 3.0, K * Upper.Bay - Edge)), 0.0, Iron, 0.0, (End - From) * TTHouse::Storey);
				}
			}
		}
		return All;
	}

	/** Does it fall when a piece of the wall is gone? A0 to A1 along, Z0 to Z1 up from the floor. Steel that goes past stays. */
	inline bool Falls(const Ornament& O, int Level, double A0, double A1, double Z0, double Z1)
	{
		if (O.Level != Level || O.What == Deco::Fin || O.What == Deco::Belt || O.What == Deco::Pipe || O.What == Deco::Escape) return false;
		const double Up = O.Up + O.High * 0.5;
		return O.Along > A0 - 12.0 && O.Along < A1 + 12.0 && Up > Z0 - 6.0 && Up < Z1 + 6.0;
	}

	// ---- in the rooms ----------------------------------------------------------------------------

	/** What makes a room look lived in: rugs below what stands in the middle, pictures and clocks between the windows. The meshes are SM_In* and the same names in site/play/shapes.mjs. */
	enum class Decor : uint8_t { Rug, Picture, Print, Clock };
	constexpr int Decors = 4;
	struct Accent
	{
		Decor What = Decor::Rug;
		TTHouse::Vec2 At;
		int Turn = 0;                // with 0 its front looks to +X, as furniture
		double Up = 0.0;             // its middle, from the floor
		double Wide = 1.0, Deep = 1.0; // how much a rug is stretched, along Y and X
		int Side = -1, Sign = 0;     // the wall it hangs on
		double Along = 0.0;
	};
	/** Half the size of the rug as a mesh. */
	constexpr double RugWide = 100.0, RugDeep = 60.0;
	/** On a floor with this furniture. */
	inline std::vector<Accent> AccentsOf(const House& Whole, int Level, const std::vector<TTHouse::Piece>& Inside)
	{
		std::vector<Accent> All;
		const House H = TTHouse::PartOf(Whole, Level);
		const int Look = static_cast<int>(TTHouse::LookOf(Whole, Level)), S = std::max(0, std::min(3, Whole.Style));
		for (size_t K = 0; K < Inside.size(); ++K)
		{
			const TTHouse::Piece& P = Inside[K];
			if (Look > 2 || (P.What != TTHouse::Thing::Sofa && P.What != TTHouse::Thing::Table) || Dice(Whole.Pick, 60 + Level, 0, static_cast<int>(K)) % 5 > 2) continue;
			if (std::min(H.SizeX * 0.5 - std::fabs(P.At.X - H.At.X), H.SizeY * 0.5 - std::fabs(P.At.Y - H.At.Y)) < 260.0) continue; // at a wall
			const TTHouse::Size& Z = TTHouse::SizeOf(P.What);
			Accent A;
			A.At = P.At;
			A.Turn = P.Turn;
			A.Wide = (Z.Along * 0.5 + 50.0) / RugWide;
			A.Deep = (Z.Deep * 0.5 + 50.0) / RugDeep;
			All.push_back(A);
		}
		if (S % 2 || TTHouse::ShopWindows(Whole, Level)) return All; // no wall between the windows
		bool bClock = false;
		for (int Side = 0; Side < 2; ++Side) for (const int Sign : {-1, 1})
		{
			const TTHouse::Glass G = TTHouse::GlassOf(Whole, Level, Side);
			for (int K = 1; K < G.Bays; ++K)
			{
				const uint32_t D = Dice(Whole.Pick, 60 + Level, 1 + Side * 2 + (Sign > 0), K);
				if (D % 5 > 2) continue;
				Accent A;
				A.What = D % 5 == 0 && !bClock ? Decor::Clock : D / 8 % 2 ? Decor::Picture : Decor::Print;
				A.Side = Side;
				A.Sign = Sign;
				A.Along = K * G.Bay - G.Width * 0.5;
				A.Up = 168.0;
				A.Turn = Side ? (Sign > 0 ? 3 : 1) : (Sign > 0 ? 2 : 0);
				const double In = Sign * ((Side ? H.SizeY : H.SizeX) * 0.5 - TTHouse::Wall);
				A.At = Side ? TTHouse::Vec2(H.At.X + A.Along, H.At.Y + In) : TTHouse::Vec2(H.At.X + In, H.At.Y + A.Along);
				// Nothing high stands before it.
				const TTHouse::Vec2 Front = Side ? TTHouse::Vec2(A.At.X, A.At.Y - Sign * 30.0) : TTHouse::Vec2(A.At.X - Sign * 30.0, A.At.Y);
				bool bFree = true;
				for (const TTHouse::Piece& P : Inside)
				{
					const TTHouse::Box B = P.Space();
					bFree = bFree && (B.Z1 < 120.0 || Front.X < B.X0 - 45.0 || Front.X > B.X1 + 45.0 || Front.Y < B.Y0 - 45.0 || Front.Y > B.Y1 + 45.0);
				}
				if (!bFree) continue;
				bClock = bClock || A.What == Decor::Clock;
				All.push_back(A);
			}
		}
		return All;
	}

	/** The soft shadow below a piece of furniture: how dark, and how round its corners are (cm). Its edge reaches as far out as in. */
	constexpr double ShadeSoft = 30.0;
	inline double ShadeOf(TTHouse::Thing T) { return T == TTHouse::Thing::Table || T == TTHouse::Thing::Bed ? 0.6 : 0.85; }
	inline double RoundOf(TTHouse::Thing T) { return T == TTHouse::Thing::Table ? 38.0 : T == TTHouse::Thing::Plant ? 24.0 : 4.0; }
}
