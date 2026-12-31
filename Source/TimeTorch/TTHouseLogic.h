#pragma once
// The houses from the ground floor to the top: where the doors and the stairs are, what stands on every floor, where things lie and how somebody
// gets in, up, down and out.
// Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web. site/play/houses.mjs is its port. Units: cm.

#include "TTBagLogic.h"
#include "TTCoreLogic.h"
#include "TTMazeLogic.h"
#include "TTRuleLogic.h"
#include "TTStreetLogic.h"
#include <memory>

namespace TTHouse
{
	using TTLogic::Vec2;

	constexpr double Wall = 30.0;         // thickness of the walls of a ground floor
	constexpr double DoorWidth = 170.0, DoorHeight = 245.0;
	constexpr double Storey = 340.0;      // from one floor to the next
	constexpr double Ceiling = 316.0;     // clear height of the room
	constexpr double BayWidth = 480.0;    // shop windows are about this wide, as in M_Facade
	constexpr double Body = 42.0;         // radius of somebody who walks

	enum class Kind : uint8_t { Shop, Cafe, Lobby, Store, Hospital, Station };
	constexpr int Kinds = 6;

	/** A house in the city. Sign: the sides to the street, +1 or -1 along X and Y; 0 = no door on that axis. */
	struct House
	{
		Vec2 At;
		double SizeX = 0.0, SizeY = 0.0;
		int SignX = 1, SignY = 1;
		uint32_t Pick = 0;
		int Floors = 1;
		bool bHospital = false, bStation = false;
		int Style = 0; // the front: 0 plaster, 1 glass, 2 brick, 3 concrete
		bool bBase = false; // on the Moon and on Mars: modules of a base, with round corners at the windows. The style only says how the windows are spread.
	};

	/** Towers step back once: so many of their floors have the full size. An even number, so that the last flight below the step is one of the inner lane. */
	constexpr double Narrow = 0.72;
	inline int LowFloors(int Floors) { return Floors > 18 ? 2 * (int)std::floor(Floors * 0.31 + 0.5) : Floors; }
	/** The house with the size it has on a floor. */
	inline House PartOf(const House& H, int Level)
	{
		House P = H;
		const int Low = LowFloors(H.Floors);
		if (Low < H.Floors && Level >= Low) { P.SizeX *= Narrow; P.SizeY *= Narrow; }
		return P;
	}

	/** The big hall that fills a block 'B' of a map (TTMapLogic.h). */
	inline House HallOf(int BI, int BJ)
	{
		House H;
		H.At = Vec2(TTMap::Middle(BI), TTMap::Middle(BJ));
		H.SizeX = 3300.0;
		H.SizeY = 3100.0;
		H.SignX = BI < TTLogic::Blocks / 2 ? 1 : -1; // the doors look to the middle of the city
		H.SignY = BJ < TTLogic::Blocks / 2 ? 1 : -1;
		H.Pick = TTLogic::Hash(BI * 2, BJ * 2, 1337);
		H.Floors = 2 + (H.Pick >> 5) % 2;
		H.Style = TTMap::StyleFor(H.Floors, H.Pick);
		H.bBase = TTMap::InSpace(TTMap::Chosen());
		return H;
	}

	// ---- doors ---------------------------------------------------------------------------------------------------------------

	inline int BaysOf(double Width) { return std::max(1, (int)std::floor(Width / BayWidth + 0.5)); }

	/** The shop window that is a door. Benches stand in front of the middle, so it is the first or the last one; the hospital and the station have theirs in the middle. */
	inline int DoorBay(const House& H, int Side)
	{
		const int Bays = BaysOf(Side ? H.SizeX : H.SizeY);
		if (H.bHospital || H.bStation) return Bays / 2;
		return (H.Pick / (Side ? 41u : 37u)) % 2 ? Bays - 1 : 0;
	}
	/** Every door has the name of a shop above it. */
	inline int DoorShop(const House& H, int Side) { return static_cast<int>(TTStreet::Sum(H.Pick / 11, Side, DoorBay(H, Side), 5, 7) % TTStreet::Shops); }

	struct Door
	{
		int Side = 0;      // 0 = the front that looks along X, 1 = along Y
		double Along = 0;  // from the middle of that front
		Vec2 At, Out;      // the middle of the opening on the outer face, and the direction to the street
		Vec2 Outside() const { return At + Out * 110.0; }
		Vec2 Inside() const { return At - Out * (Wall + 80.0); }
	};
	inline std::vector<Door> Doors(const House& H)
	{
		std::vector<Door> All;
		for (int Side = 0; Side < 2; ++Side)
		{
			const int Sign = Side ? H.SignY : H.SignX;
			if (!Sign) continue;
			const double Width = Side ? H.SizeX : H.SizeY, Bay = Width / BaysOf(Width);
			Door D;
			D.Side = Side;
			D.Along = (DoorBay(H, Side) + 0.5) * Bay - Width * 0.5;
			D.Out = Side ? Vec2(0, Sign) : Vec2(Sign, 0);
			D.At = H.At + (Side ? Vec2(D.Along, Sign * H.SizeY * 0.5) : Vec2(Sign * H.SizeX * 0.5, D.Along));
			All.push_back(D);
		}
		return All;
	}

	inline Kind KindOf(const House& H)
	{
		if (H.bHospital) return Kind::Hospital;
		if (H.bStation) return Kind::Station;
		if (H.Floors > 16) return Kind::Lobby;
		// By the name over the door to X, in the order of Scripts/drawings/street.py.
		static const Kind ByShop[TTStreet::Shops] = {Kind::Shop, Kind::Cafe, Kind::Shop, Kind::Cafe, Kind::Shop, Kind::Store, Kind::Cafe, Kind::Shop, Kind::Cafe,
			Kind::Shop, Kind::Cafe, Kind::Shop, Kind::Cafe, Kind::Lobby, Kind::Lobby, Kind::Shop, Kind::Store, Kind::Shop};
		return ByShop[DoorShop(H, 0)];
	}

	// ---- walls ---------------------------------------------------------------------------------------------------------------

	struct Box
	{
		double X0 = 0, X1 = 0, Y0 = 0, Y1 = 0, Z0 = 0, Z1 = 0; // Z from the floor
	};
	/** The four walls between two depths below the outer face, with holes for the doors. Upstairs (bDoors = false) there are none. */
	inline std::vector<Box> Walls(const House& H, double From, double To, double Height, bool bDoors = true)
	{
		std::vector<Box> All;
		const std::vector<Door> Open = bDoors ? Doors(H) : std::vector<Door>();
		const double HX = H.SizeX * 0.5, HY = H.SizeY * 0.5;
		for (int Side = 0; Side < 2; ++Side) for (int Sign = -1; Sign <= 1; Sign += 2)
		{
			// The walls to X take the corners, those to Y end at them.
			const double Half = Side ? HX - To : HY - From, Near = (Side ? HY : HX) - From, Far = (Side ? HY : HX) - To;
			auto Add = [&](double A0, double A1, double Z0, double Z1)
			{
				if (A1 - A0 < 1e-6 || Z1 - Z0 < 1e-6) return;
				const double N0 = std::min(Sign * Near, Sign * Far), N1 = std::max(Sign * Near, Sign * Far);
				All.push_back(Side ? Box{H.At.X + A0, H.At.X + A1, H.At.Y + N0, H.At.Y + N1, Z0, Z1} : Box{H.At.X + N0, H.At.X + N1, H.At.Y + A0, H.At.Y + A1, Z0, Z1});
			};
			const Door* Hole = nullptr;
			for (const Door& D : Open) if (D.Side == Side && (Side ? D.Out.Y : D.Out.X) == Sign) Hole = &D;
			if (!Hole) { Add(-Half, Half, 0, Height); continue; }
			Add(-Half, Hole->Along - DoorWidth * 0.5, 0, Height);
			Add(Hole->Along + DoorWidth * 0.5, Half, 0, Height);
			Add(Hole->Along - DoorWidth * 0.5, Hole->Along + DoorWidth * 0.5, DoorHeight, Height);
		}
		return All;
	}

	// ---- windows -------------------------------------------------------------------------------------------------------------

	/** The windows of one front on one floor: Bays of them side by side, each Bay wide with the glass in its middle. Heights from the floor. */
	struct Glass
	{
		double Width = 0.0, Bay = 0.0;
		int Bays = 1;
		double Half = 0.0, Z0 = 0.0, Z1 = 0.0; // half the width of the opening, its lower and upper end
		double Frame = 0.0;
		double Round = 0.0; // the radius of the corners of the opening
		double Mid = 0.0; // of one window (PaneOf): where its middle is, from the middle of the front
	};
	/** The first floor of the narrower part of a tower has shop windows as well. M_Facade, M_Interior and shaders.mjs draw the same numbers. */
	inline bool ShopWindows(const House& H, int Level) { return Level == 0 || (H.Floors > 18 && Level == LowFloors(H.Floors)); }
	inline Glass GlassOf(const House& H, int Level, int Side)
	{
		static const double Bays[4] = {340.0, 190.0, 290.0, 420.0}, Low[4] = {90.0, 16.0, 78.0, 118.0}, High[4] = {272.0, 330.0, 284.0, 276.0};
		const House P = PartOf(H, Level);
		const bool bShop = ShopWindows(H, Level);
		const int S = std::max(0, std::min(3, H.Style));
		Glass G;
		G.Width = Side ? P.SizeX : P.SizeY;
		G.Bays = std::max(1, (int)std::floor(G.Width / (bShop ? BayWidth : Bays[S]) + 0.5));
		G.Bay = G.Width / G.Bays;
		G.Half = bShop ? G.Bay * 0.5 - 22.0 : S == 0 ? G.Bay * 0.31 : S == 1 ? G.Bay * 0.5 - 3.0 : S == 2 ? G.Bay * 0.25 : G.Bay * 0.5 - 4.0;
		G.Z0 = bShop ? 24.0 : Low[S];
		G.Z1 = bShop ? 258.0 : High[S];
		G.Frame = bShop ? 7.0 : 5.5;
		G.Round = H.bBase ? 0.75 * std::min(G.Half, (G.Z1 - G.Z0) * 0.5) : 0.0;
		return G;
	}
	/** How far from the end of a front no window is: the walls of the other two sides end there, and in space the round corner of the house. */
	inline double CornerOf(const House& H) { return H.bBase ? 74.0 : Wall; }
	/** One window of a front. In space the first and the last one end where the round corner of the house begins, everywhere else the wall hides what is behind it. */
	inline Glass PaneOf(const House& H, Glass G, int K)
	{
		G.Mid = (K + 0.5) * G.Bay - G.Width * 0.5;
		if (H.bBase)
		{
			const double Ends = G.Width * 0.5 - CornerOf(H), From = std::max(G.Mid - G.Half, -Ends), To = std::min(G.Mid + G.Half, Ends);
			G.Mid = (From + To) * 0.5;
			G.Half = (To - From) * 0.5;
			G.Round = 0.75 * std::min(G.Half, (G.Z1 - G.Z0) * 0.5);
		}
		return G;
	}
	/** Half the width that is free between the frames of a window at a height over the lower edge of the opening: at round corners less than in the middle. */
	inline double HalfAt(const Glass& G, double Up)
	{
		const double B = G.Round - std::min(Up, G.Z1 - G.Z0 - Up), R = G.Round - G.Frame;
		return B <= 0.0 ? G.Half - G.Frame : G.Half - G.Round + std::sqrt(std::max(0.0, R * R - B * B));
	}
	/** The window that is at a place of a front, or -1. Along: from the middle of the front; Up: from the floor. */
	inline int PaneAt(const House& H, int Level, int Side, double Along, double Up)
	{
		if (Level < 0 || Level >= H.Floors) return -1;
		const Glass Front = GlassOf(H, Level, Side);
		if (std::fabs(Along) > Front.Width * 0.5 - CornerOf(H)) return -1;
		const int K = std::max(0, std::min(Front.Bays - 1, (int)std::floor((Along + Front.Width * 0.5) / Front.Bay)));
		const Glass G = PaneOf(H, Front, K);
		const double Off = std::fabs(Along - G.Mid);
		if (Off >= G.Half - G.Frame || Up <= G.Z0 + G.Frame || Up >= std::min(G.Z1 - G.Frame, Ceiling)) return -1;
		// Near a round corner the frame is where the circle is.
		const double A = Off - (G.Half - G.Round), B = std::fabs(Up - (G.Z0 + G.Z1) * 0.5) - ((G.Z1 - G.Z0) * 0.5 - G.Round);
		return G.Round > 0.0 && A > 0.0 && B > 0.0 && std::hypot(A, B) >= G.Round - G.Frame ? -1 : K;
	}

	// ---- furniture -----------------------------------------------------------------------------------------------------------

	enum class Thing : uint8_t { Shelf, Island, Counter, Table, Sofa, Crates, Plant, Bed, Locker, Stairs, Unit, Tank, Solar, Seat, Garden, Duct, Skylight, Mast };
	constexpr int Things = 18; // those from Unit on stand on the roofs
	struct Size { double Along, Deep, High; };
	inline const Size& SizeOf(Thing T)
	{
		static const Size All[Things] = {{200, 45, 205}, {200, 90, 145}, {220, 70, 106}, {190, 80, 76}, {190, 85, 80}, {150, 95, 150}, {60, 60, 150}, {205, 95, 78}, {200, 50, 195}, {160, 560, 340},
			{120, 200, 128}, {260, 260, 470}, {210, 150, 96}, {180, 62, 88}, {210, 90, 96}, {230, 70, 74}, {240, 150, 62}, {110, 110, 420}};
		return All[static_cast<int>(T)];
	}
	/** Turn: quarter turns; with 0 its front looks to +X and it is long along Y. */
	struct Piece
	{
		Thing What = Thing::Shelf;
		Vec2 At;
		int Turn = 0;
		Box Space() const
		{
			const Size& S = SizeOf(What);
			const double X = (Turn % 2 ? S.Along : S.Deep) * 0.5, Y = (Turn % 2 ? S.Deep : S.Along) * 0.5;
			return {At.X - X, At.X + X, At.Y - Y, At.Y + Y, 0, S.High};
		}
	};

	/** What stands along the walls and what in the middle, by the kind of the house. */
	struct Style { Thing Walls[3]; Thing Middle; int Rows; };
	inline const Style& StyleOf(Kind K)
	{
		static const Style All[Kinds] = {
			{{Thing::Shelf, Thing::Shelf, Thing::Shelf}, Thing::Island, 2},
			{{Thing::Sofa, Thing::Shelf, Thing::Plant}, Thing::Table, 3},
			{{Thing::Sofa, Thing::Plant, Thing::Sofa}, Thing::Sofa, 1},
			{{Thing::Crates, Thing::Shelf, Thing::Crates}, Thing::Crates, 2},
			{{Thing::Bed, Thing::Locker, Thing::Bed}, Thing::Sofa, 2},
			{{Thing::Locker, Thing::Locker, Thing::Sofa}, Thing::Table, 2}};
		return All[static_cast<int>(K)];
	}
	/** Upstairs: a stock room, more seats, offices, a larger stock room, the ward, the offices of the police. */
	inline const Style& StyleUp(Kind K)
	{
		static const Style All[Kinds] = {
			{{Thing::Shelf, Thing::Crates, Thing::Shelf}, Thing::Crates, 2},
			{{Thing::Sofa, Thing::Plant, Thing::Sofa}, Thing::Table, 3},
			{{Thing::Locker, Thing::Shelf, Thing::Plant}, Thing::Table, 3},
			{{Thing::Crates, Thing::Crates, Thing::Shelf}, Thing::Island, 2},
			{{Thing::Bed, Thing::Locker, Thing::Bed}, Thing::Bed, 2},
			{{Thing::Locker, Thing::Shelf, Thing::Sofa}, Thing::Table, 2}};
		return All[static_cast<int>(K)];
	}

	/** The floors above those two: offices, homes and store rooms in turns, whatever is sold below. */
	constexpr int UpperFloors = 8;
	inline int UpperFloor(const House& H, int Level) { return static_cast<int>((H.Pick / 13u % 64u + static_cast<uint32_t>(Level) * 5u) % UpperFloors); }
	/** How walls and floors look there: as in a house of this kind. */
	inline Kind LookOf(const House& H, int Level)
	{
		const Kind K = KindOf(H);
		if (Level < 2 || K == Kind::Hospital || K == Kind::Station) return K;
		static const Kind All[UpperFloors] = {Kind::Lobby, Kind::Shop, Kind::Station, Kind::Cafe, Kind::Lobby, Kind::Shop, Kind::Station, Kind::Store};
		return All[UpperFloor(H, Level)];
	}
	inline const Style& StyleAt(const House& H, int Level)
	{
		const Kind K = KindOf(H);
		if (Level == 0) return StyleOf(K);
		if (Level == 1) return StyleUp(K);
		if (K == Kind::Hospital || K == Kind::Station) return Level % 2 ? StyleUp(K) : StyleUp(Kind::Lobby);
		static const Style All[UpperFloors] = {
			{{Thing::Locker, Thing::Shelf, Thing::Plant}, Thing::Table, 3},
			{{Thing::Sofa, Thing::Shelf, Thing::Plant}, Thing::Table, 2},
			{{Thing::Locker, Thing::Plant, Thing::Sofa}, Thing::Table, 3},
			{{Thing::Bed, Thing::Shelf, Thing::Sofa}, Thing::Sofa, 1},
			{{Thing::Plant, Thing::Sofa, Thing::Locker}, Thing::Table, 2},
			{{Thing::Bed, Thing::Locker, Thing::Plant}, Thing::Bed, 2},
			{{Thing::Shelf, Thing::Locker, Thing::Shelf}, Thing::Island, 2},
			{{Thing::Crates, Thing::Shelf, Thing::Crates}, Thing::Crates, 2}};
		return All[UpperFloor(H, Level)];
	}

	// ---- stairs --------------------------------------------------------------------------------------------------------------

	/**
	 * A straight flight from one floor to the next. The front of the piece is its lower end; its heights are those above the floor it starts on.
	 * The flights lie in two lanes side by side, along a wall without a door, and go up in turns to one end and to the other: who comes up one
	 * stands beside the foot of the next.
	 */
	struct Flight : Piece
	{
		int From = 0;
		static constexpr double HalfWide = 80.0, HalfLong = 280.0, RailHigh = 95.0;
		Vec2 Front() const { return Turn == 0 ? Vec2(1, 0) : Turn == 1 ? Vec2(0, 1) : Turn == 2 ? Vec2(-1, 0) : Vec2(0, -1); }
		double Down(const Vec2& P) const { return (P - At).Dot(Front()); }
		double Aside(const Vec2& P) const { const Vec2 F = Front(); return std::fabs((P.Y - At.Y) * F.X - (P.X - At.X) * F.Y); }
		/** Where one stands before the first step, and after the last one. */
		Vec2 Foot() const { return At + Front() * (HalfLong + 55.0); }
		Vec2 Top() const { return At - Front() * (HalfLong + 55.0); }
		bool On(const Vec2& P) const { return std::fabs(Down(P)) < HalfLong && Aside(P) < HalfWide; }
		/** How high the flight is there, above the floor it starts on. */
		double Rise(const Vec2& P) const { return Storey * std::max(0.0, std::min(1.0, (HalfLong - Down(P)) / (2.0 * HalfLong))); }
		Box Across(double A0, double A1, double W0, double W1, double Z0, double Z1) const
		{
			const Vec2 F = Front(), P(At.X + F.X * A0 - F.Y * W0, At.Y + F.Y * A0 + F.X * W0), Q(At.X + F.X * A1 - F.Y * W1, At.Y + F.Y * A1 + F.X * W1);
			return {std::min(P.X, Q.X), std::max(P.X, Q.X), std::min(P.Y, Q.Y), std::max(P.Y, Q.Y), Z0, Z1};
		}
		/**
		 * What nobody walks through: the handrails on both sides of the flight, the wall below its upper end, and the railing round the opening upstairs.
		 * As high as a hip: one sees and shoots over it, and a jump leads across.
		 */
		std::vector<Box> Rails() const
		{
			std::vector<Box> All;
			constexpr int Parts = 10;
			const double Part = 2.0 * HalfLong / Parts;
			for (int Side = -1; Side <= 1; Side += 2)
			{
				const double W0 = Side * (HalfWide - 6.0), W1 = Side * HalfWide;
				for (int K = 0; K < Parts; ++K) All.push_back(Across(HalfLong - K * Part, HalfLong - (K + 1) * Part, W0, W1, 0, (K + 0.5) * Storey / Parts + RailHigh));
				All.push_back(Across(-HalfLong, HalfLong, W0, W1, Storey, Storey + RailHigh));
			}
			All.push_back(Across(HalfLong - 6.0, HalfLong, -HalfWide, HalfWide, Storey, Storey + RailHigh));
			All.push_back(Across(-HalfLong, -HalfLong + 6.0, -HalfWide, HalfWide, 0, 260.0));
			return All;
		}
	};
	/** The flight from a floor to the next one, or from the last floor to the roof. It stands within the walls of both. */
	inline Flight StairsOf(const House& Whole, int From = 0)
	{
		const House H = PartOf(Whole, From + 1);
		const int Lane = From % 2;
		const int Back = H.SignY ? 1 : 0, Up = Back ? -H.SignY : (H.SignX ? -H.SignX : 1), Side = Back ? (H.SignX ? -H.SignX : 1) : 1;
		const double N = Side * ((Back ? H.SizeX : H.SizeY) * 0.5 - Wall - Flight::HalfWide * (1.0 + 2.0 * Lane));
		Flight S;
		S.What = Thing::Stairs;
		S.From = From;
		S.Turn = ((Back ? (Up > 0 ? 3 : 1) : (Up > 0 ? 2 : 0)) + 2 * Lane) % 4;
		S.At = H.At + (Back ? Vec2(N, 0) : Vec2(0, N));
		return S;
	}
	/**
	 * What is between a floor (from 1 on) and the one below, with the opening above the flight: boxes inside the walls, heights above the floor below.
	 * Deep: how deep the walls are. bBelow: as large as the floor below, for its ceiling. Above the last floor is the way to the roof.
	 */
	inline std::vector<Box> Slabs(const House& Whole, int Level = 1, double Deep = Wall, bool bBelow = false)
	{
		const House H = PartOf(Whole, bBelow ? Level - 1 : Level);
		const Box S = StairsOf(Whole, Level - 1).Space();
		const double X0 = H.At.X - H.SizeX * 0.5 + Deep, X1 = H.At.X + H.SizeX * 0.5 - Deep, Y0 = H.At.Y - H.SizeY * 0.5 + Deep, Y1 = H.At.Y + H.SizeY * 0.5 - Deep;
		std::vector<Box> All;
		for (const Box& B : {Box{X0, S.X0, Y0, Y1, Ceiling, Storey}, Box{S.X1, X1, Y0, Y1, Ceiling, Storey}, Box{S.X0, S.X1, Y0, S.Y0, Ceiling, Storey}, Box{S.X0, S.X1, S.Y1, Y1, Ceiling, Storey}})
			if (B.X1 - B.X0 > 0.5 && B.Y1 - B.Y0 > 0.5) All.push_back(B);
		return All;
	}

	/**
	 * The front above the ground floor, heights above that floor: the walls up to the roof and the flat roof itself, as thick as Thick and 10 cm.
	 * bTop: the narrower part of a tower. The roof below that part is a ring around it; the one at the top has the opening for the stairs.
	 */
	inline std::vector<Box> Shell(const House& Whole, double Thick, bool bTop = false)
	{
		const int Low = LowFloors(Whole.Floors);
		const House H = PartOf(Whole, bTop ? Low : 0);
		const double From = bTop ? Low * Storey : Storey, To = (bTop ? Whole.Floors : Low) * Storey, Flat = To - 10.0;
		std::vector<Box> All = Walls(H, 0.0, Thick, To - From, false);
		for (Box& B : All) { B.Z0 += From; B.Z1 += From; }
		const double X = H.SizeX * 0.5 - Thick, Y = H.SizeY * 0.5 - Thick, CX = H.At.X, CY = H.At.Y;
		if (bTop || Low == Whole.Floors)
		{
			const Box S = StairsOf(Whole, Whole.Floors - 1).Space();
			for (const Box& B : {Box{CX - X, S.X0, CY - Y, CY + Y, Flat, To}, Box{S.X1, CX + X, CY - Y, CY + Y, Flat, To}, Box{S.X0, S.X1, CY - Y, S.Y0, Flat, To}, Box{S.X0, S.X1, S.Y1, CY + Y, Flat, To}})
				if (B.X1 - B.X0 > 0.5 && B.Y1 - B.Y0 > 0.5) All.push_back(B);
			return All;
		}
		const double U = Whole.SizeX * Narrow * 0.5 - Thick, V = Whole.SizeY * Narrow * 0.5 - Thick;
		All.push_back({CX - X, CX - U, CY - Y, CY + Y, Flat, To});
		All.push_back({CX + U, CX + X, CY - Y, CY + Y, Flat, To});
		All.push_back({CX - U, CX + U, CY - Y, CY - V, Flat, To});
		All.push_back({CX - U, CX + U, CY + V, CY + Y, Flat, To});
		return All;
	}

	// ---- the roof ------------------------------------------------------------------------------------------------------------

	/** The roof is the level above the last floor. A low wall runs round it, and a small house stands over the stairs; it is open where they end. */
	constexpr double Parapet = 78.0, ParapetWide = 24.0, HutHigh = 236.0, HutWall = 12.0;
	/** The billboard on the roof, where there is one: Out is its box above the roof. */
	inline bool BoardOn(const House& H, Box& Out)
	{
		if (H.bHospital || H.bStation || TTStreet::BoardAt(H.Pick, H.Floors) < 0) return false;
		const int Side = TTStreet::BoardSide(H.Pick);
		const double Wide = std::min(1000.0, (Side ? H.SizeX : H.SizeY) * 0.62), Off = (Side ? H.SizeY : H.SizeX) * 0.5 - 90.0;
		const Vec2 At = H.At + (Side ? Vec2(0.0, H.SignY * Off) : Vec2(H.SignX * Off, 0.0));
		const double X = Side ? Wide * 0.5 : 12.0, Y = Side ? 12.0 : Wide * 0.5;
		Out = {At.X - X, At.X + X, At.Y - Y, At.Y + Y, 0.128 * Wide, 0.628 * Wide};
		return true;
	}
	/** The walls and the cover of the house over the stairs, heights above the roof. */
	inline std::vector<Box> Hut(const House& Whole)
	{
		const Flight F = StairsOf(Whole, Whole.Floors - 1);
		constexpr double L = Flight::HalfLong, W = Flight::HalfWide;
		return {F.Across(-L, L + HutWall, W, W + HutWall, 0, HutHigh), F.Across(-L, L + HutWall, -W - HutWall, -W, 0, HutHigh), F.Across(L, L + HutWall, -W, W, 0, HutHigh),
			F.Across(-L - 30.0, L + HutWall + 8.0, -W - HutWall - 8.0, W + HutWall + 8.0, HutHigh, HutHigh + 14.0)};
	}
	/** The low walls round a roof of this size, heights above it. */
	inline std::vector<Box> Rim(const House& H)
	{
		const double X = H.SizeX * 0.5 + 5.0, Y = H.SizeY * 0.5 + 5.0, W = ParapetWide, CX = H.At.X, CY = H.At.Y;
		return {{CX + X - W, CX + X, CY - Y, CY + Y, -12.0, Parapet}, {CX - X, CX - X + W, CY - Y, CY + Y, -12.0, Parapet},
			{CX - X + W, CX + X - W, CY + Y - W, CY + Y, -12.0, Parapet}, {CX - X + W, CX + X - W, CY - Y, CY - Y + W, -12.0, Parapet}};
	}
	/** What stands on the roofs: machinery, solar cells, gardens, and terraces with seats. By the front and the kind of the house. */
	constexpr int Roofs = 6;
	enum class Roof : uint8_t { Machines, Solar, Garden, Terrace, Tank, Landing };
	inline Roof RoofOf(const House& H)
	{
		if (H.bHospital || (H.Floors > 24 && H.Pick % 3 != 0)) return Roof::Landing;
		const uint32_t Dice = H.Pick / 97u % 10u;
		if (H.Style == 2) return Dice < 4 ? Roof::Tank : Dice < 7 ? Roof::Garden : Roof::Terrace;
		if (H.Style == 1) return Dice < 5 ? Roof::Solar : Dice < 8 ? Roof::Machines : Roof::Terrace;
		return Dice < 3 ? Roof::Machines : Dice < 5 ? Roof::Solar : Dice < 8 ? Roof::Garden : Roof::Terrace;
	}
	inline const Style& StyleOnRoof(Roof R)
	{
		static const Style All[Roofs] = {
			{{Thing::Unit, Thing::Duct, Thing::Mast}, Thing::Unit, 2},
			{{Thing::Unit, Thing::Duct, Thing::Duct}, Thing::Solar, 3},
			{{Thing::Garden, Thing::Seat, Thing::Garden}, Thing::Garden, 2},
			{{Thing::Garden, Thing::Sofa, Thing::Plant}, Thing::Table, 2},
			{{Thing::Tank, Thing::Unit, Thing::Duct}, Thing::Skylight, 1},
			{{Thing::Duct, Thing::Mast, Thing::Unit}, Thing::Unit, 0}};
		return All[static_cast<int>(R)];
	}

	/** Nothing high stands before the windows to the street: who is outside sees and shoots into the house, and out of it. */
	constexpr double LowThing = 110.0;
	inline Thing AtWindow(Thing T) { return SizeOf(T).High > LowThing && T != Thing::Plant ? Thing::Table : T; }
	/** The halls and the public buildings have streets on all sides. */
	inline bool ToStreet(const House& H, int Side, int Sign) { return Sign == (Side ? H.SignY : H.SignX) || H.SizeX >= 3000.0; }

	/** What stands on a floor, or on the roof (Level = Floors). The stairs come first: the flight that comes up from below, then the one that leads on. */
	inline std::vector<Piece> Furniture(const House& Whole, int Level = 0)
	{
		const House H = PartOf(Whole, Level);
		std::vector<Piece> All;
		std::vector<Box> Taken;
		for (int From = std::max(0, Level - 1); From <= std::min(Level, Whole.Floors - 1); ++From)
		{
			const Flight F = StairsOf(Whole, From);
			const double End = From < Level ? -1.0 : 1.0;
			All.push_back(F);
			Taken.push_back(F.Space());
			Taken.push_back(F.Across(End * Flight::HalfLong, End * (Flight::HalfLong + 150.0), -Flight::HalfWide - 25.0, Flight::HalfWide + 25.0, 0, 0));
		}
		const Kind K = KindOf(Whole);
		const bool bRoof = Level >= Whole.Floors;
		const Style& S = bRoof ? StyleOnRoof(RoofOf(Whole)) : StyleAt(Whole, Level);
		if (bRoof)
		{
			for (const Box& B : Hut(Whole)) Taken.push_back(B);
			// Between the house over an inner flight and the edge there is a passage, open at both ends.
			if (Whole.Floors % 2 == 0) Taken.push_back(StairsOf(Whole, Whole.Floors - 1).Across(-Flight::HalfLong - 150.0, Flight::HalfLong + 150.0, -3.0 * Flight::HalfWide, 3.0 * Flight::HalfWide, 0, 0));
		}
		const std::vector<Door> Open = Level ? std::vector<Door>() : Doors(H);
		const double RX = H.SizeX * 0.5 - Wall, RY = H.SizeY * 0.5 - Wall;
		TTMaze::Rng R(H.Pick * 2654435761u + 11u + static_cast<uint32_t>(Level * 1000));
		for (int I = 0; I < 3; ++I) R.Next();
		// The way in stays free: 2.6 m behind a door and a metre to its sides; so does the way to the stairs.
		auto Free = [&](const Box& B)
		{
			for (const Box& T : Taken) if (B.X0 < T.X1 && B.X1 > T.X0 && B.Y0 < T.Y1 && B.Y1 > T.Y0) return false;
			for (const Door& D : Open)
			{
				const Vec2 A = D.At, E = D.At - D.Out * (Wall + 260.0);
				const double W = DoorWidth * 0.5 + 25.0, X0 = std::min(A.X, E.X) - (D.Side ? W : 0), X1 = std::max(A.X, E.X) + (D.Side ? W : 0), Y0 = std::min(A.Y, E.Y) - (D.Side ? 0 : W), Y1 = std::max(A.Y, E.Y) + (D.Side ? 0 : W);
				if (B.X0 < X1 && B.X1 > X0 && B.Y0 < Y1 && B.Y1 > Y0) return false;
			}
			return true;
		};
		// The counter stands before the wall that has no door on Y (or X), with its back to it.
		const int Back = H.SignY ? 1 : 0, BackSign = Back ? -H.SignY : (H.SignX ? -H.SignX : 1);
		const double Desk = (Back ? RY : RX) - 45.0 - 85.0 - 35.0;
		if (!Level)
		{
			Piece P;
			P.What = Thing::Counter;
			P.Turn = Back ? (BackSign > 0 ? 3 : 1) : (BackSign > 0 ? 2 : 0);
			P.At = H.At + (Back ? Vec2(0, BackSign * Desk) : Vec2(BackSign * Desk, 0));
			All.push_back(P);
		}
		// Along the walls, one beside the other.
		for (int Side = 0; Side < 2; ++Side) for (int Sign = -1; Sign <= 1; Sign += 2)
		{
			// On a roof the edges to the street stay free: for the billboards, and for whoever looks down.
			if (bRoof && Sign == (Side ? H.SignY : H.SignX)) continue;
			const double Long = (Side ? RX : RY) - (Side ? (bRoof ? 290.0 : 100.0) : 0.0), Deep = Side ? RY : RX;
			double A = -Long + 8.0;
			while (A < Long)
			{
				const bool bBehind = !Level && Side == Back && Sign == BackSign && A < 160.0 && A > -330.0;
				const Thing Any = bBehind ? (K == Kind::Hospital || K == Kind::Station ? Thing::Locker : Thing::Shelf) : S.Walls[R.Range(3)];
				const Thing T = !bRoof && ToStreet(Whole, Side, Sign) && !(Side == Back && Sign == BackSign) ? AtWindow(Any) : Any;
				const Size& Z = SizeOf(T);
				if (A + Z.Along > Long) break;
				Piece P;
				P.What = T;
				P.Turn = Side ? (Sign > 0 ? 3 : 1) : (Sign > 0 ? 2 : 0);
				const double M = A + Z.Along * 0.5, N = Sign * (Deep - Z.Deep * 0.5 - 2.0);
				P.At = H.At + (Side ? Vec2(M, N) : Vec2(N, M));
				if (Free(P.Space())) All.push_back(P);
				A += Z.Along + (T == Thing::Shelf || T == Thing::Locker ? 6.0 : 40.0 + 10.0 * R.Range(6)) + (bRoof ? 160.0 : 0.0);
			}
		}
		// No roof stays bare: pipes where there is room, a step away from everything else, and only at the corners of a place to land.
		if (bRoof) for (int K1 = 0; K1 < 25 && All.size() < 3; ++K1)
		{
			Piece P;
			P.What = Thing::Duct;
			P.Turn = 1;
			P.At = H.At + Vec2((K1 % 5 - 2) * 0.5 * (RX - 210.0), (K1 / 5 - 2) * 0.5 * (RY - 210.0));
			Box B = P.Space();
			B.X0 -= 95; B.X1 += 95; B.Y0 -= 95; B.Y1 += 95;
			bool bRoom = (S.Rows > 0 || (K1 % 20 == 0 || K1 % 20 == 4)) && Free(B);
			for (const Piece& O : All) { const Box C = O.Space(); if (B.X0 < C.X1 && B.X1 > C.X0 && B.Y0 < C.Y1 && B.Y1 > C.Y0) bRoom = false; }
			if (bRoom) All.push_back(P);
		}
		if (!S.Rows) return All; // a place to land
		// In the middle: rows with room to walk on all sides.
		const Size& Z = SizeOf(S.Middle);
		const double StepA = Z.Along + 150.0, StepD = Z.Deep + 190.0, RoomA = RX - 210.0, RoomD = RY - 210.0;
		const int NA = std::max(1, std::min(4, (int)std::floor((2 * RoomA + 150.0) / StepA))), ND = std::max(1, std::min(S.Rows, (int)std::floor((2 * RoomD + 190.0) / StepD)));
		for (int I = 0; I < NA; ++I) for (int J = 0; J < ND; ++J)
		{
			Piece P;
			P.What = S.Middle;
			P.Turn = 1;
			P.At = H.At + Vec2((I - (NA - 1) * 0.5) * StepA, (J - (ND - 1) * 0.5) * StepD);
			Box B = P.Space();
			B.X0 -= 95; B.X1 += 95; B.Y0 -= 95; B.Y1 += 95;
			bool bRoom = Free(P.Space());
			for (const Piece& O : All) { const Box C = O.Space(); if (B.X0 < C.X1 && B.X1 > C.X0 && B.Y0 < C.Y1 && B.Y1 > C.Y0) bRoom = false; }
			// Neighbours of the middle keep their own distance.
			if (bRoom) All.push_back(P);
		}
		return All;
	}

	// ---- things to find ------------------------------------------------------------------------------------------------------

	/** Where the person behind the counter stands, which way they look (quarter turns), and where the customer stands. */
	struct Post { Vec2 At, Front; int Turn = 0; };
	inline Post KeeperAt(const House& H)
	{
		Post P;
		for (const Piece& C : Furniture(H)) if (C.What == Thing::Counter)
		{
			const Vec2 F = C.Turn == 0 ? Vec2(1, 0) : C.Turn == 1 ? Vec2(0, 1) : C.Turn == 2 ? Vec2(-1, 0) : Vec2(0, -1);
			P.At = C.At - F * 77.0;
			P.Front = C.At + F * 95.0;
			P.Turn = C.Turn;
			break;
		}
		return P;
	}

	/** Places on the ground floor, on every floor above it and on the roof. They are counted from the ground up. */
	constexpr int Spots = 3, SpotsUp = 2;
	inline int SpotsIn(const House& H) { return Spots + SpotsUp * H.Floors; }
	inline int LevelOfSpot(int Spot) { return Spot < Spots ? 0 : 1 + (Spot - Spots) / SpotsUp; }
	inline int FirstSpot(int Level) { return Level ? Spots + SpotsUp * (Level - 1) : 0; }
	/** Places on a floor where things lie: nothing stands there, away from the doors and from each other. */
	inline std::vector<Vec2> SpotsOf(const House& Whole, const std::vector<Piece>& Inside, int Level = 0)
	{
		const House H = PartOf(Whole, Level);
		std::vector<Vec2> Good, Out;
		const std::vector<Door> Open = Level ? std::vector<Door>() : Doors(H);
		const int Most = Level ? SpotsUp : Spots;
		const double RX = H.SizeX * 0.5 - Wall - 95.0, RY = H.SizeY * 0.5 - Wall - 95.0;
		std::vector<Box> Full;
		for (const Piece& F : Inside) Full.push_back(F.Space());
		if (Box Board; Level >= Whole.Floors && BoardOn(Whole, Board)) Full.push_back(Board);
		for (double X = -RX; X <= RX; X += 75.0) for (double Y = -RY; Y <= RY; Y += 75.0)
		{
			const Vec2 P = H.At + Vec2(X, Y);
			bool bFree = true;
			for (const Box& B : Full) if (P.X > B.X0 - 60 && P.X < B.X1 + 60 && P.Y > B.Y0 - 60 && P.Y < B.Y1 + 60) { bFree = false; break; }
			for (const Door& D : Open) if ((P - D.At).Length() < 380.0) bFree = false;
			if (bFree) Good.push_back(P);
		}
		TTMaze::Rng R(H.Pick * 2654435761u + 23u + static_cast<uint32_t>(Level * 1000));
		for (int I = 0; I < 3; ++I) R.Next();
		for (int Try = 0; Try < 60 && (int)Out.size() < Most && !Good.empty(); ++Try)
		{
			const Vec2 P = Good[R.Range((int)Good.size())];
			const double Apart = Try < 30 ? 420.0 : 250.0;
			bool bFar = true;
			for (const Vec2& O : Out) if ((O - P).Length() < Apart) bFar = false;
			if (bFar) Out.push_back(P);
		}
		return Out;
	}

	enum class Find : uint8_t { Nothing, Rounds, Medkit, Clothes, Cash, Good };
	struct Loot
	{
		Find What = Find::Nothing;
		TTWeapons::Weapon Gun = TTWeapons::Weapon::SMG;
		int Amount = 0;
		TTBag::Good Which = TTBag::Good::Kit; // for Find::Good: something for the bag
	};
	/**
	 * What lies on a place of a house. Round changes when a house is filled again. bArmed: false in explorer mode, where nothing is for a fight.
	 * bRoyale: more of it, because there everybody begins with a pistol. Level: 0 = the easiest; the harder, the emptier. Less of the places
	 * upstairs are empty, and none on the roof or on the last floor of a house that has more than two.
	 */
	inline Loot LootAt(const House& H, int Spot, int Round, bool bArmed, bool bRoyale, int Level)
	{
		TTMaze::Rng R(H.Pick * 2654435761u + static_cast<uint32_t>(Spot * 977 + Round * 7919) + 31u);
		for (int I = 0; I < 4; ++I) R.Next();
		const int Dice = R.Range(100), Which = R.Range(100), Other = R.Range(100);
		const Kind K = KindOf(H);
		const auto Good = [&](TTBag::Good G) { return Loot{Find::Good, TTWeapons::Weapon::Pistol, 1, G}; };
		const Loot Cash{Find::Cash, TTWeapons::Weapon::Pistol, 5 + 5 * (Which % 4)};
		const bool bLast = LevelOfSpot(Spot) >= H.Floors - (H.Floors > 2 ? 1 : 0);
		if (!bArmed && Dice >= 34 && Dice < 48) return Good(K == Kind::Hospital ? TTBag::Good::Vitamins : K == Kind::Cafe || Which < 50 ? TTBag::Good::Coffee : TTBag::Good::Oil);
		if (!bArmed) return Dice < 34 ? Loot{Find::Clothes, TTWeapons::Weapon::Pistol, 1} : Dice >= 66 || bLast ? Cash : Loot{};
		if (!bRoyale && Dice >= 78) return Cash; // nobody sells anything in a battle royale
		const int Full = bRoyale ? 100 : 78, All = std::max(0, std::min(70, (bRoyale ? 8 : 30) + Level)), Empty = bLast ? 0 : Spot >= Spots ? All / 2 : All;
		if (Dice < Empty) return {};
		const int Share = (Dice - Empty) * 100 / (Full - Empty);
		const int Med = K == Kind::Hospital ? 80 : K == Kind::Cafe ? 45 : K == Kind::Station ? 15 : 28, Wear = K == Kind::Shop ? 14 : K == Kind::Lobby ? 12 : 5;
		// Some of the kits are something else: food in a cafe, medicine in a hospital, oil among the tools of a store.
		if (Share < Med && !bRoyale && Other < (K == Kind::Cafe ? 65 : 35))
		{
			return Good(K == Kind::Hospital ? (Which < 60 ? TTBag::Good::Pills : TTBag::Good::Vitamins) : K == Kind::Store ? TTBag::Good::Oil : Which < 55 ? TTBag::Good::Meal : TTBag::Good::Coffee);
		}
		if (Share < Med) return {Find::Medkit, TTWeapons::Weapon::Pistol, K == Kind::Hospital ? 60 : 40};
		if (Share < Med + Wear) return {Find::Clothes, TTWeapons::Weapon::Pistol, 1};
		if (Which < 37) return {Find::Rounds, TTWeapons::Weapon::SMG, 30};
		if (Which < 59) return {Find::Rounds, TTWeapons::Weapon::Shotgun, 8};
		if (Which < 75) return {Find::Rounds, TTWeapons::Weapon::Rifle, K == Kind::Station ? 30 : 20};
		if (Which < 83) return {Find::Rounds, TTWeapons::Weapon::Sniper, K == Kind::Station ? 10 : 5};
		if (Which < 93) return {Find::Rounds, TTWeapons::Weapon::Grenade, K == Kind::Station ? 2 : 1};
		return {Find::Rounds, TTWeapons::Weapon::Bazooka, 1};
	}
	constexpr double RefillSeconds = 240.0; // a house that was left is filled again after this time

	// ---- the way in and out --------------------------------------------------------------------------------------------------

	inline bool Contains(const House& H, const Vec2& P, double More = 0.0) { return std::fabs(P.X - H.At.X) < H.SizeX * 0.5 + More && std::fabs(P.Y - H.At.Y) < H.SizeY * 0.5 + More; }

	/** A door between somebody and the eye that looks after them: it stays open, its dark glass would hide everything. */
	inline bool Between(const Door& D, const Vec2& P, const Vec2& Eye)
	{
		auto Outwards = [&](const Vec2& V) { return (V.X - D.At.X) * D.Out.X + (V.Y - D.At.Y) * D.Out.Y; };
		auto Sideways = [&](const Vec2& V) { return (V.Y - D.At.Y) * D.Out.X - (V.X - D.At.X) * D.Out.Y; };
		const double A = Outwards(P), B = Outwards(Eye);
		if (std::fabs(A) > 700.0 || std::fabs(B) > 700.0 || (A * B > 0.0 && std::fabs(B) > 50.0)) return false;
		const double Share = A * B > 0.0 ? 1.0 : A / (A - B);
		return std::fabs(Sideways(P) + (Sideways(Eye) - Sideways(P)) * Share) < 110.0;
	}

	/** Where a line enters a box, 0 to 1; 2 = not at all. */
	inline double Enters(const Box& B, double More, const Vec2& P, const Vec2& Q)
	{
		double A = 0.0, E = 1.0;
		const double S[2] = {P.X, P.Y}, D[2] = {Q.X - P.X, Q.Y - P.Y}, L[2] = {B.X0 - More, B.Y0 - More}, U[2] = {B.X1 + More, B.Y1 + More};
		for (int K = 0; K < 2; ++K)
		{
			if (std::fabs(D[K]) < 1e-9) { if (S[K] <= L[K] || S[K] >= U[K]) return 2.0; continue; }
			double T0 = (L[K] - S[K]) / D[K], T1 = (U[K] - S[K]) / D[K];
			if (T0 > T1) std::swap(T0, T1);
			A = std::max(A, T0);
			E = std::min(E, T1);
		}
		return A < E ? A : 2.0;
	}
	/** The next point on the way round a box: straight on when it is not in the way. */
	inline Vec2 Around(const Box& B, const Vec2& From, const Vec2& To)
	{
		if (Enters(B, Body - 6.0, From, To) > 1.5) return To;
		const double M = Body + 10.0;
		const double Side[4] = {From.X - B.X0, B.X1 - From.X, From.Y - B.Y0, B.Y1 - From.Y};
		const int Least = static_cast<int>(std::min_element(Side, Side + 4) - Side);
		if (Side[Least] > 6.0 - Body) // right at the box: first away from it
		{
			return Least == 0 ? Vec2(B.X0 - M, From.Y) : Least == 1 ? Vec2(B.X1 + M, From.Y) : Least == 2 ? Vec2(From.X, B.Y0 - M) : Vec2(From.X, B.Y1 + M);
		}
		const Vec2 Corner[4] = {{B.X0 - M, B.Y0 - M}, {B.X1 + M, B.Y0 - M}, {B.X1 + M, B.Y1 + M}, {B.X0 - M, B.Y1 + M}};
		Vec2 Best = To;
		double Short = 1e18;
		for (const Vec2& C : Corner)
		{
			if ((C - From).Length() < 12.0 || Enters(B, Body - 6.0, From, C) < 1.5) continue;
			const double Way = (C - From).Length() + (To - C).Length();
			if (Way < Short) { Short = Way; Best = C; }
		}
		return Best;
	}

	/** Whether somebody stands right at a box, and where they get away from it. */
	inline bool Off(const Box& B, const Vec2& P, Vec2& Away, double More = Body - 6.0)
	{
		const double M = Body + 10.0;
		const double Side[4] = {P.X - B.X0, B.X1 - P.X, P.Y - B.Y0, B.Y1 - P.Y};
		const int Least = static_cast<int>(std::min_element(Side, Side + 4) - Side);
		if (Side[Least] <= -More) return false;
		Away = Least == 0 ? Vec2(B.X0 - M, P.Y) : Least == 1 ? Vec2(B.X1 + M, P.Y) : Least == 2 ? Vec2(P.X, B.Y0 - M) : Vec2(P.X, B.Y1 + M);
		return true;
	}

	/**
	 * The ways between the houses of a block, from corner to corner. All houses together: whoever went round them one at a time walked to
	 * and fro for ever where two stand close to each other.
	 */
	class Yard
	{
	public:
		struct Path
		{
			Vec2 Next;
			double Far = 0.0;
		};

		explicit Yard(const std::vector<House>& Houses)
		{
			const double M = Body + 10.0;
			for (const House& H : Houses) Boxes.push_back({H.At.X - H.SizeX * 0.5, H.At.X + H.SizeX * 0.5, H.At.Y - H.SizeY * 0.5, H.At.Y + H.SizeY * 0.5, 0, 0});
			for (const Box& B : Boxes)
				for (const Vec2& C : {Vec2(B.X0 - M, B.Y0 - M), Vec2(B.X1 + M, B.Y0 - M), Vec2(B.X1 + M, B.Y1 + M), Vec2(B.X0 - M, B.Y1 + M)})
				{
					Vec2 Away;
					if (std::none_of(Boxes.begin(), Boxes.end(), [&](const Box& Other) { return Off(Other, C, Away, Wide); })) Corners.push_back(C);
				}
			const int N = (int)Corners.size();
			Far.resize(N * N);
			Via.resize(N * N);
			for (int A = 0; A < N; ++A) for (int B = 0; B < N; ++B)
			{
				Far[A * N + B] = Clear(Corners[A], Corners[B], Wide) ? (Corners[B] - Corners[A]).Length() : NoWay;
				Via[A * N + B] = B;
			}
			for (int K = 0; K < N; ++K) for (int A = 0; A < N; ++A) for (int B = 0; B < N; ++B)
				if (Far[A * N + K] + Far[K * N + B] < Far[A * N + B] - 0.001)
				{
					Far[A * N + B] = Far[A * N + K] + Far[K * N + B];
					Via[A * N + B] = Via[A * N + K];
				}
		}

		/** Where to walk next, and how far it is altogether. */
		Path Way(const Vec2& From, const Vec2& To) const
		{
			Vec2 Start = From, Goal = To, Away;
			bool bAtWall = false, bLeans = false;
			for (const Box& B : Boxes)
			{
				if (Off(B, Start, Away)) { Start = Away; bAtWall = true; }
				if (Off(B, Goal, Away, Wide)) { Goal = Away; bLeans = true; }
			}
			const bool bDirect = Clear(Start, Goal);
			// Right at a wall: first away from it, but not in front of somebody who leans on it.
			if (bAtWall && (!bLeans || !bDirect)) return {Start, (Start - From).Length() + (To - Start).Length()};
			if (bDirect) return {!bAtWall && bLeans && (Goal - From).Length() >= AtCorner ? Goal : To, (To - From).Length()};
			const int N = (int)Corners.size();
			std::vector<double> Last(N);
			for (int B = 0; B < N; ++B) Last[B] = Clear(Corners[B], Goal, Wide) ? (Goal - Corners[B]).Length() : NoWay;
			Path Best{To, NoWay * 0.1};
			for (int A = 0; A < N; ++A)
			{
				if (!Clear(From, Corners[A])) continue;
				const double First = (Corners[A] - From).Length();
				for (int B = 0; B < N; ++B)
				{
					const double Way = First + Far[A * N + B] + Last[B];
					if (Way < Best.Far) Best = {First >= AtCorner ? Corners[A] : A == B ? Goal : Corners[Via[A * N + B]], Way};
				}
			}
			return Best;
		}

	private:
		static constexpr double NoWay = 1e12;
		/** Who is this close to a corner goes on to the next one; the ways between corners are wider by that. */
		static constexpr double AtCorner = 12.0, Wide = Body - 6.0 + AtCorner;
		std::vector<Box> Boxes;
		std::vector<Vec2> Corners;
		std::vector<double> Far;
		std::vector<int> Via;

		bool Clear(const Vec2& P, const Vec2& Q, double More = Body - 6.0) const
		{
			for (const Box& B : Boxes) if (Enters(B, More, P, Q) < 1.5) return false;
			return true;
		}
	};

	/**
	 * How much of the way from somebody to the eye behind them is on their side of the walls, 0 to 1. Without it the eye would still stand
	 * in the street when they have just come in, and the frame of the door would hide half of the picture. It stays at least 110 cm away.
	 */
	inline double EyeShare(const House& H, const Vec2& P, const Vec2& Eye)
	{
		const double Far = (Eye - P).Length();
		if (Far < 110.0) return 1.0;
		double Share = 1.0;
		if (Contains(H, P))
		{
			const double HX = H.SizeX * 0.5 - Wall - 20.0, HY = H.SizeY * 0.5 - Wall - 20.0, D[2] = {Eye.X - P.X, Eye.Y - P.Y}, S[2] = {P.X - H.At.X, P.Y - H.At.Y}, L[2] = {HX, HY};
			for (int K = 0; K < 2; ++K) if (std::fabs(S[K] + D[K]) > L[K] && std::fabs(D[K]) > 1e-9) Share = std::min(Share, ((D[K] > 0.0 ? L[K] : -L[K]) - S[K]) / D[K]);
		}
		else Share = std::min(1.0, Enters({H.At.X - H.SizeX * 0.5, H.At.X + H.SizeX * 0.5, H.At.Y - H.SizeY * 0.5, H.At.Y + H.SizeY * 0.5, 0, 0}, 20.0, P, Eye));
		return std::max(Share, 110.0 / Far);
	}

	/** A furnished floor and the ways through it, on a grid of 25 cm. */
	class Room
	{
	public:
		House H;
		std::vector<Piece> Inside;
		std::vector<Box> Blocks;
		std::vector<Door> Open;
		std::vector<Vec2> Lie; // where things can be found

		/** Has a shot met what stands here? Up: cm above the floor. */
		bool OnWood(Vec2 P, double Up) const
		{
			for (const Piece& F : Inside)
			{
				const Box B = F.Space();
				if (F.What != Thing::Stairs && F.What != Thing::Plant && P.X > B.X0 - 4.0 && P.X < B.X1 + 4.0 && P.Y > B.Y0 - 4.0 && P.Y < B.Y1 + 4.0 && Up > 3.0 && Up < B.Z1 + 4.0) return true;
			}
			return false;
		}
		explicit Room(const House& In, int Level = 0) : H(PartOf(In, Level)), Inside(Furniture(In, Level)), Open(Level ? std::vector<Door>() : Doors(In)), Lie(SpotsOf(In, Inside, Level))
		{
			for (const Piece& P : Inside) Blocks.push_back(P.Space());
			if (Level >= In.Floors) for (const Box& B : Hut(In)) if (B.Z0 < 1.0) Blocks.push_back(B); // the house over the stairs
			if (Box Board; Level >= In.Floors && BoardOn(In, Board)) Blocks.push_back(Board);
			NX = (int)std::ceil(H.SizeX / Cell);
			NY = (int)std::ceil(H.SizeY / Cell);
			Full.assign(NX * NY, 0);
			std::vector<Box> Solid = Blocks;
			for (const Box& W : Walls(H, 0.0, Wall, Storey, !Level)) if (W.Z0 < 180.0) Solid.push_back(W);
			for (const Box& B : Solid)
				for (int I = std::max(0, CellX(B.X0 - Body)); I <= std::min(NX - 1, CellX(B.X1 + Body)); ++I)
					for (int J = std::max(0, CellY(B.Y0 - Body)); J <= std::min(NY - 1, CellY(B.Y1 + Body)); ++J)
					{
						const Vec2 P = Middle(I * NY + J);
						if (P.X > B.X0 - Body && P.X < B.X1 + Body && P.Y > B.Y0 - Body && P.Y < B.Y1 + Body) Full[I * NY + J] = 1;
					}
			for (const Door& D : Open) ToDoor.push_back(Field(D.Inside()));
		}

		/** Where somebody walks next who is at From and wants to go to To: through the doors, round the furniture and round the houses. */
		Vec2 Next(const Vec2& From, const Vec2& To, const Yard* Ways = nullptr)
		{
			const auto Round = [&](const Vec2& Q) { return Ways ? Ways->Way(From, Q).Next : Around(Whole(), From, Q); };
			const bool bHere = Contains(H, From), bThere = Contains(H, To);
			if (Open.empty()) return Across(From, To);
			if (!bHere && !bThere) return Round(To);
			if (bHere && bThere)
			{
				for (const Door& D : Open) if (Depth(D, From) < Wall + 45.0 && Beside(D, From) < DoorWidth * 0.5) return D.Inside(); // still in the opening
				return Across(From, To);
			}
			int Best = 0;
			double Short = 1e18;
			for (int K = 0; K < (int)Open.size(); ++K)
			{
				const Vec2& In = bHere ? From : To, &Out = bHere ? To : From;
				const int Steps = ToDoor[K][Near(In)];
				const double Way = (Steps < 0 ? 1e9 : Steps * Cell * 0.85) + (Ways ? Ways->Way(Out, Open[K].Outside()).Far : Outdoors(Out, Open[K].Outside()));
				if (Way < Short) { Short = Way; Best = K; }
			}
			const Door& D = Open[Best];
			const bool bInFront = Beside(D, From) < DoorWidth * 0.5 - 30.0;
			if (bHere) return bInFront && Depth(D, From) < Wall + 170.0 ? D.Outside() : Follow(ToDoor[Best], From, D.Inside());
			if (bInFront && Depth(D, From) > -190.0) return D.Inside();
			return Round(D.Outside());
		}
		/** Can somebody stand there: not in the furniture, over the stairs, in a wall or beyond the edge of a roof? */
		bool Free(const Vec2& P) const { return Contains(H, P) && !Full[std::min(NX - 1, CellX(P.X)) * NY + std::min(NY - 1, CellY(P.Y))]; }
		/** To a place on the same floor. */
		Vec2 Across(const Vec2& From, const Vec2& To)
		{
			// The steps to the last places somebody went to: several people walk through the same room.
			const int Aim = Near(To);
			for (const auto& G : ToGoal) if (G.first == Aim) return Follow(G.second, From, To);
			if (ToGoal.size() < 8) ToGoal.push_back({Aim, Field(To)});
			else { Oldest = (Oldest + 1) % 8; ToGoal[Oldest] = {Aim, Field(To)}; }
			for (const auto& G : ToGoal) if (G.first == Aim) return Follow(G.second, From, To);
			return To;
		}
		/** Steps of 25 cm between two places in the room, -1 = no way. */
		int Steps(const Vec2& From, const Vec2& To) const { return Field(To)[Near(From)]; }

	private:
		friend class Home;
		static constexpr double Cell = 25.0;
		int NX = 0, NY = 0, Oldest = 7;
		std::vector<uint8_t> Full;
		std::vector<std::pair<int, std::vector<int>>> ToGoal;
		std::vector<std::vector<int>> ToDoor;

		static double Depth(const Door& D, const Vec2& P) { return -(P - D.At).Dot(D.Out); }
		static double Beside(const Door& D, const Vec2& P) { return std::fabs(D.Side ? P.X - D.At.X : P.Y - D.At.Y); }
		Box Whole() const { return {H.At.X - H.SizeX * 0.5, H.At.X + H.SizeX * 0.5, H.At.Y - H.SizeY * 0.5, H.At.Y + H.SizeY * 0.5, 0, 0}; }
		/** How far it is round the house. */
		double Outdoors(Vec2 P, const Vec2& Q) const
		{
			double Way = 0.0;
			for (int K = 0; K < 4; ++K)
			{
				const Vec2 N = Around(Whole(), P, Q);
				Way += (N - P).Length();
				P = N;
				if ((P - Q).Length() < 1.0) break;
			}
			return Way;
		}
		int CellX(double X) const { return (int)std::floor((X - H.At.X + H.SizeX * 0.5) / Cell); }
		int CellY(double Y) const { return (int)std::floor((Y - H.At.Y + H.SizeY * 0.5) / Cell); }
		Vec2 Middle(int C) const { return H.At + Vec2((C / NY + 0.5) * Cell - H.SizeX * 0.5, (C % NY + 0.5) * Cell - H.SizeY * 0.5); }
		/** The free cell next to a place. */
		int Near(const Vec2& P) const
		{
			const int I = std::max(0, std::min(NX - 1, CellX(P.X))), J = std::max(0, std::min(NY - 1, CellY(P.Y)));
			int Best = I * NY + J;
			double Short = 1e18;
			for (int R = 0; R < 8 && Short > 1e17; ++R)
				for (int A = std::max(0, I - R); A <= std::min(NX - 1, I + R); ++A)
					for (int B = std::max(0, J - R); B <= std::min(NY - 1, J + R); ++B)
					{
						const int C = A * NY + B;
						const double Way = (Middle(C) - P).Length();
						if (!Full[C] && Way < Short) { Short = Way; Best = C; }
					}
			return Best;
		}
		/** Steps to a place from every cell. */
		std::vector<int> Field(const Vec2& To) const
		{
			std::vector<int> Far(NX * NY, -1), Queue;
			Queue.reserve(NX * NY);
			Queue.push_back(Near(To));
			Far[Queue[0]] = 0;
			for (size_t K = 0; K < Queue.size(); ++K)
			{
				const int C = Queue[K], I = C / NY, J = C % NY;
				const int Beside4[4] = {I + 1 < NX ? C + NY : -1, J + 1 < NY ? C + 1 : -1, I > 0 ? C - NY : -1, J > 0 ? C - 1 : -1};
				for (int N : Beside4) if (N >= 0 && !Full[N] && Far[N] < 0) { Far[N] = Far[C] + 1; Queue.push_back(N); }
			}
			return Far;
		}
		bool Clear(const Vec2& P, const Vec2& Q) const
		{
			for (const Box& B : Blocks) if (Enters(B, Body - 6.0, P, Q) < 1.5) return false;
			return true;
		}
		/** Down the field as far as the line to it is clear. */
		Vec2 Follow(const std::vector<int>& Far, const Vec2& From, const Vec2& To) const
		{
			if (Clear(From, To)) return To;
			int C = Near(From);
			Vec2 Best = Middle(C);
			for (int K = 0; K < 60 && Far[C] > 0; ++K)
			{
				const int I = C / NY, J = C % NY;
				const int Beside4[4] = {I + 1 < NX ? C + NY : -1, J + 1 < NY ? C + 1 : -1, I > 0 ? C - NY : -1, J > 0 ? C - 1 : -1};
				// In turns along X and Y, so that the way runs across the room and not along two sides of it.
				int To4 = -1;
				for (int N = 0; N < 4; ++N) { const int Q = Beside4[(N + K) % 4]; if (Q >= 0 && Far[Q] >= 0 && Far[Q] < Far[C]) { To4 = Q; break; } }
				if (To4 < 0) break;
				C = To4;
				if (!Clear(From, Middle(C))) break;
				Best = Middle(C);
			}
			return Best;
		}
	};

	// ---- out of the windows, and down ----------------------------------------------------------------------------------------

	/**
	 * What a fall costs, as a share of the whole health: nothing from a window of the ground floor, some from the floor above it, more from every
	 * other one; nobody survives six floors. Drop: from the highest point to the ground.
	 */
	constexpr double SafeFall = 300.0;
	inline double FallShare(double Drop) { Drop *= TTRule::Now().Gravity; return Drop <= SafeFall ? 0.0 : std::min(1.0, 0.1 + (Drop - SafeFall) / 1500.0); }
	/** Who only explores does not die of it: so much is always left. */
	constexpr double FallLeaves = 0.1;

	/** A jump through a window: out of a floor, or in from the ground or from the step of a tower. */
	struct Leap
	{
		bool bGo = false, bOut = true;
		int Level = 0, Side = 0, Sign = 1, Pane = -1;
		Vec2 From, To;               // where the body begins, and where it is when it is through
		double Z0 = 0.0, Sill = 0.0; // heights of the feet above the ground floor: at the begin, and on the way through
		static constexpr double Seconds = 0.5, Break = 0.4; // the glass breaks after this share of the time
		static double Soft(double T) { const double Q = std::max(0.0, std::min(1.0, T)); return Q * Q * (3.0 - 2.0 * Q); }
		Vec2 At(double T) const { return From + (To - From) * Soft((T - 0.1) / 0.9); }
		double Up(double T) const { return Z0 + (Sill - Z0) * Soft(T / 0.45); }
		Vec2 Out() const { const double D = bOut ? Sign : -Sign; return Side ? Vec2(0, D) : Vec2(D, 0); }
	};
	constexpr double LeapReach = 135.0, LeapSpeed = 280.0; // how far from the wall one can jump, and how fast one leaves it
	constexpr double LeanReach = 155.0;

	/** All floors of a house and its roof, and the way between them. Heights are those above the ground floor. */
	class Home
	{
	public:
		House H;
		std::vector<Flight> Flights; // from every floor to the next one, the last one to the roof
		explicit Home(const House& In) : H(In), Rooms(std::max(1, In.Floors) + 1)
		{
			for (int K = 0; K < Floors(); ++K) Flights.push_back(StairsOf(In, K));
		}

		int Floors() const { return static_cast<int>(Rooms.size()) - 1; }
		/** A floor, or the roof above the last one; it is furnished when somebody asks for it. */
		Room& On(int Level)
		{
			const int K = std::max(0, std::min(Floors(), Level));
			std::unique_ptr<Room>& R = Rooms[K];
			if (!R) R = std::make_unique<Room>(H, K);
			return *R;
		}
		int LevelAt(double Z) const { return std::max(0, std::min(Floors(), (int)std::floor(Z / Storey + 0.5))); }
		/** Somebody is within the walls of a tower but beside its upper part, on or above the roof of the lower one. */
		bool OnStep(const Vec2& P, double Z) const { return Contains(H, P) && !Contains(PartOf(H, LevelAt(Z)), P); }
		/** The flight that somebody is on, -1 = none. */
		int FlightAt(const Vec2& P, double Z) const
		{
			const int L = LevelAt(Z);
			for (int K = std::max(0, L - 1); K <= L && K < (int)Flights.size(); ++K) if (Flights[K].On(P)) return K;
			return -1;
		}

		Vec2 Next(const Vec2& From, double FromZ, const Vec2& To, double ToZ, const Yard* Ways = nullptr)
		{
			const bool bHere = Contains(H, From), bThere = Contains(H, To);
			const int On1 = bHere ? FlightAt(From, FromZ) : -1, Aim = bThere ? FlightAt(To, ToZ) : -1, Goal = bThere ? LevelAt(ToZ) : 0;
			if (On1 >= 0) return Aim == On1 ? To : (Aim >= 0 ? Aim : Goal - 1) >= On1 ? Flights[On1].Top() : Flights[On1].Foot();
			const int Here = bHere ? LevelAt(FromZ) : 0;
			const auto Walk = [&](const Vec2& P) { return Here ? On(Here).Across(From, P) : On(0).Next(From, P, Ways); };
			// A flight between two floors is as good as the nearer one of them.
			const int Floor = Aim < 0 ? Goal : Here <= Aim ? Aim : Aim + 1;
			if (Here == Floor && Aim < 0) return Walk(To);
			const bool bUp = Here < Floor || Here == Aim;
			const Flight& F = Flights[bUp ? Here : Here - 1];
			const Vec2 Begin = bUp ? F.Foot() : F.Top();
			// Right before the first step, or after the last one: straight on.
			const double Down = (bUp ? 1.0 : -1.0) * F.Down(From);
			if (bHere && F.Aside(From) < 32.0 && Down < Flight::HalfLong + 90.0 && Down > Flight::HalfLong - 1.0) return Aim == F.From ? To : bUp ? F.Top() : F.Foot();
			return Walk(Begin);
		}
		/** Height of the floor below somebody who is at Z in the house. */
		double Floor(const Vec2& P, double Z) const
		{
			if (OnStep(P, Z)) return LowFloors(H.Floors) * Storey;
			const int K = FlightAt(P, Z);
			return K < 0 ? LevelAt(Z) * Storey : K * Storey + Flights[K].Rise(P);
		}

		/** The window that somebody jumps through who moves in this direction, a unit vector. */
		Leap LeapAt(const Vec2& P, double Z, const Vec2& Dir)
		{
			Leap Best;
			const int Level = LevelAt(Z);
			if (Level >= Floors()) return Best;
			const House Part = PartOf(H, Level);
			const bool bIn = Contains(Part, P);
			// From outside only where one can stand: on the ground, and on the step of a tower.
			if (bIn ? FlightAt(P, Z) >= 0 : Level && !(OnStep(P, Z) && Level == LowFloors(H.Floors))) return Best;
			double Short = LeapReach;
			for (int Side = 0; Side < 2; ++Side) for (int Sign = -1; Sign <= 1; Sign += 2)
			{
				const Vec2 Out = Side ? Vec2(0, Sign) : Vec2(Sign, 0);
				if (Dir.Dot(Out) * (bIn ? 1.0 : -1.0) < 0.5) continue;
				const double Face = (Side ? Part.SizeY : Part.SizeX) * 0.5, Far = (P - H.At).Dot(Out), Gap = bIn ? Face - Wall - Far : Far - Face;
				if (Gap < 0.0 || Gap > Short) continue;
				const double Along = Side ? P.X - H.At.X : P.Y - H.At.Y;
				const Glass Front = GlassOf(H, Level, Side);
				const int K = std::max(0, std::min(Front.Bays - 1, (int)std::floor((Along + Front.Width * 0.5) / Front.Bay)));
				const Glass G = PaneOf(H, Front, K);
				const double Free = std::max(0.0, HalfAt(G, 40.0) - 40.0), Put = std::max(G.Mid - Free, std::min(G.Mid + Free, Along));
				if (std::fabs(Put - Along) > 75.0 || std::fabs(Put) > G.Width * 0.5 - CornerOf(H) - 40.0) continue;
				bool bDoor = false;
				if (!Level) for (const Door& D : Doors(H)) bDoor |= D.Side == Side && (Side ? D.Out.Y : D.Out.X) == Sign && std::fabs(Put - D.Along) < DoorWidth * 0.5 + 45.0;
				if (bDoor) continue;
				const auto Point = [&](double N) { return H.At + Out * N + (Side ? Vec2(Put, 0) : Vec2(0, Put)); };
				const std::vector<Box>& Blocks = On(Level).Blocks;
				Vec2 To = Point(Face + 56.0);
				bool bFree = bIn;
				// Inside there may be a table or a sofa below the window: then behind it.
				for (double N = 56.0; !bIn && !bFree && N < 230.0; N += 34.0)
				{
					To = Point(Face - Wall - N);
					bFree = std::none_of(Blocks.begin(), Blocks.end(), [&](const Box& B) { return To.X > B.X0 - 36.0 && To.X < B.X1 + 36.0 && To.Y > B.Y0 - 36.0 && To.Y < B.Y1 + 36.0; });
				}
				if (!bFree || std::any_of(Blocks.begin(), Blocks.end(), [&](const Box& B) { return B.Z1 > 120.0 && Enters(B, 10.0, P, To) < 1.5; })) continue;
				Short = Gap;
				Best.bGo = true;
				Best.bOut = bIn;
				Best.Level = Level;
				Best.Side = Side;
				Best.Sign = Sign;
				Best.Pane = K;
				Best.From = P;
				Best.To = To;
				Best.Z0 = Z;
				Best.Sill = std::max(Z, Level * Storey + G.Z0 + 6.0);
			}
			return Best;
		}
		/** A window to jump through: where one stands in the room, and where one stands outside. bOut and bIn: in which directions it can be done. */
		struct Window
		{
			int Side = 0, Sign = 1, Pane = 0;
			Vec2 In, Out;
			bool bOut = false, bIn = false;
		};
		/** Those of a floor. In from the street one comes only on the ground floor. */
		const std::vector<Window>& WindowsOn(int Level)
		{
			const int L = std::max(0, std::min(Floors() - 1, Level));
			if (Known.empty()) { Known.assign(Floors(), 0); Panes.resize(Floors()); }
			if (Known[L]) return Panes[L];
			Known[L] = 1;
			const House Part = PartOf(H, L);
			const Room& R = On(L);
			const std::vector<int> Walks = R.Field(L ? Flights[L - 1].Top() : Flights[0].Foot());
			const double Z = L * Storey;
			for (int Side = 0; Side < 2; ++Side) for (int Sign = -1; Sign <= 1; Sign += 2)
			{
				const Vec2 Out = Side ? Vec2(0, Sign) : Vec2(Sign, 0);
				const double Face = (Side ? Part.SizeY : Part.SizeX) * 0.5;
				const Glass Front = GlassOf(H, L, Side);
				for (int K = 0; K < Front.Bays; ++K)
				{
					const Glass G = PaneOf(H, Front, K);
					const double Middle = G.Mid;
					if (PaneAt(H, L, Side, Middle + G.Half * 0.5, (G.Z0 + G.Z1) * 0.5) != K) continue;
					// Right in front of it, or beside what stands there.
					Window Best;
					for (const double Off : {0.0, 50.0, -50.0, 100.0, -100.0, 150.0, -150.0})
					{
						if (std::fabs(Off) > HalfAt(G, 40.0) - 40.0) continue;
						const auto Point = [&](double N) { return H.At + Out * N + (Side ? Vec2(Middle + Off, 0) : Vec2(0, Middle + Off)); };
						Window W;
						W.Side = Side;
						W.Sign = Sign;
						W.Pane = K;
						W.In = Point(Face - Wall - 62.0);
						W.Out = Point(Face + 80.0);
						const int C = R.CellX(W.In.X) * R.NY + R.CellY(W.In.Y);
						const Leap Go = LeapAt(W.In, Z, Out), Come = L ? Leap() : LeapAt(W.Out, 0.0, Out * -1.0);
						W.bOut = !R.Full[C] && Walks[C] >= 0 && Go.bGo && Go.Pane == K;
						W.bIn = Come.bGo && Come.Pane == K && Walks[R.Near(Come.To)] >= 0;
						if (W.bIn && !W.bOut) W.In = Come.To;
						if (W.bOut + W.bIn > Best.bOut + Best.bIn) Best = W;
						if (Best.bOut && (Best.bIn || L)) break;
					}
					if (Best.bOut || Best.bIn) Panes[L].push_back(Best);
				}
			}
			return Panes[L];
		}
		/** The window that is a much shorter way between the street and a place in the house than the doors and the stairs, null = none. Highest: the last floor they jump from. */
		const Window* Shortcut(const Vec2& From, double FromZ, const Vec2& To, double ToZ, int Highest)
		{
			const bool bHere = Contains(H, From), bThere = Contains(H, To);
			const int Level = LevelAt(bHere ? FromZ : ToZ);
			if (bHere == bThere || (bHere && (Level > std::min(Highest, Floors() - 1) || FlightAt(From, FromZ) >= 0 || OnStep(From, FromZ)))) return nullptr;
			// Who wants to go on upstairs has to go to the stairs first, also through a window.
			const Vec2 In = bHere ? Level ? Flights[0].Foot() : From : Level ? Flights[0].Foot() : To, Out = bHere ? To : From;
			double Way = 1e18;
			for (const Door& D : Doors(H)) Way = std::min(Way, (In - D.Inside()).Length() + 220.0 + On(0).Outdoors(D.Outside(), Out));
			if (bHere && Level) Way += (From - Flights[Level - 1].Top()).Length() + Level * 900.0;
			const Window* Best = nullptr;
			Way -= 400.0;
			for (const Window& W : WindowsOn(bHere ? Level : 0))
			{
				if (!(bHere ? W.bOut : W.bIn)) continue;
				const double Short = ((bHere ? From : In) - W.In).Length() + 220.0 + (bHere ? Level * 200.0 : 0.0) + On(0).Outdoors(W.Out, Out);
				if (Short < Way) { Way = Short; Best = &W; }
			}
			return Best;
		}
		/**
		 * Who takes aim right at a window upstairs or at the edge of a roof leans out: the eye is there, so that they see and hit what is below them.
		 * The sill hides that from everybody who stands back. False = they do not; Up: above the ground floor.
		 */
		bool LeanAt(const Vec2& P, double Z, const Vec2& Dir, Vec2& Eye, double& Up) const
		{
			const int Level = LevelAt(Z);
			const House Part = PartOf(H, Level);
			if (!Level || !Contains(Part, P) || FlightAt(P, Z) >= 0) return false;
			const bool bRoof = Level >= Floors();
			double Short = LeanReach;
			bool bLeans = false;
			for (int Side = 0; Side < 2; ++Side) for (int Sign = -1; Sign <= 1; Sign += 2)
			{
				const Vec2 Out = Side ? Vec2(0, Sign) : Vec2(Sign, 0);
				const double Face = (Side ? Part.SizeY : Part.SizeX) * 0.5, Gap = Face - (P - H.At).Dot(Out) - (bRoof ? ParapetWide : Wall);
				if (Dir.Dot(Out) < 0.5 || Gap > Short) continue;
				double Put = Side ? P.X - H.At.X : P.Y - H.At.Y, High = 150.0;
				if (!bRoof)
				{
					const Glass Front = GlassOf(H, Level, Side), G = PaneOf(H, Front, std::max(0, std::min(Front.Bays - 1, (int)std::floor((Put + Front.Width * 0.5) / Front.Bay))));
					const double Lean = std::max(G.Z0 + 34.0, std::min(G.Z1 - 26.0, High)), Free = HalfAt(G, Lean - G.Z0) - 18.0;
					const double At = std::max(G.Mid - Free, std::min(G.Mid + Free, Put));
					if (std::fabs(At - Put) > 60.0 || std::fabs(At) > G.Width * 0.5 - CornerOf(H) - 18.0) continue;
					Put = At;
					High = Lean;
				}
				Short = Gap;
				bLeans = true;
				Eye = H.At + Out * (Face + (bRoof ? 24.0 : 16.0)) + (Side ? Vec2(Put, 0) : Vec2(0, Put));
				Up = Level * Storey + High;
			}
			return bLeans;
		}

	private:
		std::vector<std::unique_ptr<Room>> Rooms;
		std::vector<std::vector<Window>> Panes;
		std::vector<uint8_t> Known;
	};
}
