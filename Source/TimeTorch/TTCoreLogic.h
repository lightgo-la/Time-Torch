// Time Torch - engine-independent game logic.
// This header must not include any Unreal header: it is compiled both inside the
// TimeTorch module and by the offline test harness in Tests/Offline (plain MSVC).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "TTMapLogic.h"

namespace TTLogic
{
	struct Vec2
	{
		double X = 0.0;
		double Y = 0.0;

		Vec2() = default;
		Vec2(double InX, double InY) : X(InX), Y(InY) {}

		Vec2 operator+(const Vec2& O) const { return Vec2(X + O.X, Y + O.Y); }
		Vec2 operator-(const Vec2& O) const { return Vec2(X - O.X, Y - O.Y); }
		Vec2 operator*(double S) const { return Vec2(X * S, Y * S); }
		double Dot(const Vec2& O) const { return X * O.X + Y * O.Y; }
		double Length() const { return std::sqrt(X * X + Y * Y); }
		Vec2 Normal() const
		{
			const double L = Length();
			return L > 1e-9 ? Vec2(X / L, Y / L) : Vec2(0.0, 0.0);
		}
	};

	// ------------------------------------------------------------------------------------
	// City grid. Unreal axes: X = forward ("north"), Y = right ("east"), Z = up. Units: cm.
	// ------------------------------------------------------------------------------------
	constexpr int GridLines = 9;               // road centre lines per axis -> 8 x 8 blocks
	constexpr double Pitch = 6000.0;           // distance between road centre lines (60 m)
	constexpr double RoadWidth = 1400.0;       // asphalt width (two lanes + shoulders)
	constexpr double LaneOffset = 350.0;       // lane centre from road centre line (drive on the right)
	constexpr double ParkOffset = 560.0;       // kerbside parking line from road centre line
	constexpr double SidewalkWidth = 400.0;
	constexpr double SidewalkHeight = 15.0;
	constexpr double HalfExtent = (GridLines - 1) * Pitch * 0.5; // 24000 cm = 240 m
	constexpr double IntersectionClear = RoadWidth * 0.5 + 150.0; // waypoint distance from node centre

	struct Node
	{
		int I = 0;
		int J = 0;
		Node() = default;
		Node(int InI, int InJ) : I(InI), J(InJ) {}
		bool operator==(const Node& O) const { return I == O.I && J == O.J; }
		bool operator!=(const Node& O) const { return !(*this == O); }
	};

	inline bool IsValid(const Node& N)
	{
		return N.I >= 0 && N.J >= 0 && N.I < GridLines && N.J < GridLines;
	}

	inline Vec2 NodePos(const Node& N)
	{
		return Vec2(-HalfExtent + N.I * Pitch, -HalfExtent + N.J * Pitch);
	}

	inline int ClampLine(int V) { return std::max(0, std::min(GridLines - 1, V)); }

	/** The nearest crossing with streets. */
	inline Node NearestNode(const Vec2& P)
	{
		const Node Best(ClampLine((int)std::lround((P.X + HalfExtent) / Pitch)),
		                ClampLine((int)std::lround((P.Y + HalfExtent) / Pitch)));
		if (TTMap::Arms(Best.I, Best.J)) return Best;
		Node Open = Best;
		double Least = 1e18;
		for (int I = 0; I < GridLines; ++I)
			for (int J = 0; J < GridLines; ++J)
			{
				const Vec2 To = NodePos(Node(I, J)) - P;
				if (const double Far = To.Dot(To); Far < Least && TTMap::Arms(I, J)) { Least = Far; Open = Node(I, J); }
			}
		return Open;
	}

	// Directions: 0 = +X, 1 = +Y, 2 = -X, 3 = -Y
	inline Vec2 DirVec(int D)
	{
		switch (D & 3)
		{
		case 0: return Vec2(1, 0);
		case 1: return Vec2(0, 1);
		case 2: return Vec2(-1, 0);
		default: return Vec2(0, -1);
		}
	}

	inline int Opposite(int D) { return (D + 2) & 3; }

	/** Right-hand side of a planar direction in Unreal's left-handed frame (X fwd, Y right). */
	inline Vec2 RightOf(const Vec2& D) { return Vec2(-D.Y, D.X); }

	inline Node Step(const Node& N, int D)
	{
		const Vec2 V = DirVec(D);
		return Node(N.I + (int)V.X, N.J + (int)V.Y);
	}

	/** Cars can drive from N in direction D: there is a crossing, and the way to it is a street (TTMapLogic.h). */
	inline bool HasStreet(const Node& N, int D) { return IsValid(N) && IsValid(Step(N, D)) && TTMap::WayFrom(N.I, N.J, D) == TTMap::Way::Street; }

	/** Direction from A to an adjacent node B (-1 when not adjacent). */
	inline int DirBetween(const Node& A, const Node& B)
	{
		for (int D = 0; D < 4; ++D)
		{
			if (Step(A, D) == B) return D;
		}
		return -1;
	}

	/** Yaw in degrees for a direction index (Unreal: yaw 0 = +X, 90 = +Y). */
	inline double DirYaw(int D) { return 90.0 * (D & 3); }

	/** Point on the right-hand lane of the road from A to B (T = 0 at A, 1 at B). */
	inline Vec2 LanePoint(const Node& A, const Node& B, double T, double Offset = LaneOffset)
	{
		const Vec2 PA = NodePos(A), PB = NodePos(B);
		const Vec2 D = (PB - PA).Normal();
		return PA + (PB - PA) * T + RightOf(D) * Offset;
	}

	/** Lane point just before entering intersection B when travelling A -> B. */
	inline Vec2 EntryPoint(const Node& A, const Node& B)
	{
		const int D = DirBetween(A, B);
		const Vec2 Dir = DirVec(D < 0 ? 0 : D);
		return NodePos(B) - Dir * IntersectionClear + RightOf(Dir) * LaneOffset;
	}

	/** Lane point just after leaving intersection At in direction D. */
	inline Vec2 ExitPoint(const Node& At, int D)
	{
		const Vec2 Dir = DirVec(D);
		return NodePos(At) + Dir * IntersectionClear + RightOf(Dir) * LaneOffset;
	}

	/** Exits a car may take at an intersection, never a U-turn unless it is the only way. */
	inline std::vector<int> ValidExits(const Node& At, int IncomingDir)
	{
		std::vector<int> Out;
		for (int D = 0; D < 4; ++D)
		{
			if (D == Opposite(IncomingDir)) continue;
			if (HasStreet(At, D)) Out.push_back(D);
		}
		if (Out.empty()) Out.push_back(Opposite(IncomingDir));
		return Out;
	}

	/** Breadth-first shortest path on the road grid, inclusive of both ends. */
	inline std::vector<Node> ShortestPath(const Node& From, const Node& To)
	{
		std::vector<Node> Path;
		if (!IsValid(From) || !IsValid(To)) return Path;
		const int Count = GridLines * GridLines;
		std::vector<int> Prev(Count, -2);
		auto Index = [](const Node& N) { return N.I * GridLines + N.J; };
		std::deque<Node> Queue;
		Queue.push_back(From);
		Prev[Index(From)] = -1;
		while (!Queue.empty())
		{
			const Node Cur = Queue.front();
			Queue.pop_front();
			if (Cur == To) break;
			for (int D = 0; D < 4; ++D)
			{
				const Node Nx = Step(Cur, D);
				if (!HasStreet(Cur, D) || Prev[Index(Nx)] != -2) continue;
				Prev[Index(Nx)] = Index(Cur);
				Queue.push_back(Nx);
			}
		}
		if (Prev[Index(To)] == -2) return Path;
		for (int At = Index(To); At != -1; At = Prev[At])
		{
			Path.push_back(Node(At / GridLines, At % GridLines));
		}
		std::reverse(Path.begin(), Path.end());
		return Path;
	}

	/**
	 * Driving waypoints from intersection Start (which the car is approaching) to intersection Goal.
	 * Each hop contributes the exit point of one intersection and the entry point of the next.
	 */
	inline std::vector<Vec2> RouteWaypoints(const Node& Start, const Node& Goal)
	{
		std::vector<Vec2> Out;
		const std::vector<Node> Path = ShortestPath(Start, Goal);
		if (Path.empty()) return Out;
		if (Path.size() == 1)
		{
			Out.push_back(NodePos(Path[0]));
			return Out;
		}
		for (size_t K = 0; K + 1 < Path.size(); ++K)
		{
			const int D = DirBetween(Path[K], Path[K + 1]);
			Out.push_back(ExitPoint(Path[K], D));
			Out.push_back(EntryPoint(Path[K], Path[K + 1]));
		}
		return Out;
	}

	constexpr int Blocks = GridLines - 1;

	// ------------------------------------------------------------------------------------
	// Traffic lights. M_Signal (Scripts/art/materials.py) draws the lamps from the same numbers.
	// ------------------------------------------------------------------------------------
	enum class Light { Red, Yellow, Green };
	constexpr double SignalCycle = 20.0;  // 7.5 s green, 2 s yellow, 0.5 s red for everybody, then the other street

	/** Where only two streets meet nobody needs lights. */
	inline bool HasSignal(const Node& N)
	{
		int Arms = 0;
		for (int D = 0; D < 4; ++D) Arms += HasStreet(N, D) ? 1 : 0;
		return Arms >= 3;
	}

	/** Neighbours are shifted so that a car that starts at green finds the next one green as well. */
	inline double SignalOffset(const Node& N) { return ((N.I + N.J) % 2) * 5.0; }

	/** Light for somebody who drives towards N in direction Dir. */
	inline Light SignalFor(const Node& N, int Dir, double Time)
	{
		if (!HasSignal(N)) return Light::Green;
		double T = std::fmod(Time + SignalOffset(N) + (Dir & 1) * SignalCycle * 0.5, SignalCycle);
		if (T < 0.0) T += SignalCycle;
		return T < 7.5 ? Light::Green : T < 9.5 ? Light::Yellow : Light::Red;
	}

	/** Four sidewalk corners (centre of the walkway) of block (BI, BJ), counter-clockwise from -X/-Y. */
	inline std::vector<Vec2> BlockLoop(int BI, int BJ)
	{
		const Vec2 A = NodePos(Node(BI, BJ));
		const Vec2 B = NodePos(Node(BI + 1, BJ + 1));
		const double Inset = RoadWidth * 0.5 + SidewalkWidth * 0.5;
		return {Vec2(A.X + Inset, A.Y + Inset), Vec2(B.X - Inset, A.Y + Inset),
		        Vec2(B.X - Inset, B.Y - Inset), Vec2(A.X + Inset, B.Y - Inset)};
	}

	/** Block containing P (clamped to the grid). */
	inline void BlockOf(const Vec2& P, int& OutBI, int& OutBJ)
	{
		OutBI = std::max(0, std::min(Blocks - 1, (int)std::floor((P.X + HalfExtent) / Pitch)));
		OutBJ = std::max(0, std::min(Blocks - 1, (int)std::floor((P.Y + HalfExtent) / Pitch)));
	}

	/** True when P lies between the blocks at the height of the streets: on asphalt or in a canal. What is closed for cars and paved or green is as high as the pavement. */
	inline bool IsOnRoad(const Vec2& P)
	{
		const double Limit = HalfExtent + RoadWidth * 0.5;
		if (std::abs(P.X) > Limit || std::abs(P.Y) > Limit) return false;
		auto NearLine = [](double V) {
			const double Rel = std::fmod(V + HalfExtent, Pitch);
			const double R = Rel < 0 ? Rel + Pitch : Rel;
			return R <= RoadWidth * 0.5 || R >= Pitch - RoadWidth * 0.5;
		};
		return (NearLine(P.X) || NearLine(P.Y)) && !TTMap::IsRaised(P.X, P.Y);
	}

	/** Deterministic 32-bit hash used for city layout. */
	inline uint32_t Hash(int A, int B, int C)
	{
		uint32_t H = 2166136261u;
		const int Vals[3] = {A, B, C};
		for (int V : Vals)
		{
			H ^= (uint32_t)V;
			H *= 16777619u;
			H ^= H >> 13;
		}
		return H;
	}

	// ------------------------------------------------------------------------------------
	// Wanted level rules
	// ------------------------------------------------------------------------------------
	enum class Crime : uint8_t
	{
		ShotsFired,
		Assault,
		Murder,
		CarJack,
		HitPedestrian,
		CopAssault,
		CopKilled,
	};

	constexpr int MaxWanted = 3;

	inline int ApplyCrime(int Level, Crime C, bool Witnessed)
	{
		int L = std::max(0, std::min(MaxWanted, Level));
		switch (C)
		{
		case Crime::ShotsFired:
		case Crime::Assault:
		case Crime::CarJack:
			if (Witnessed) L = std::max(L, 1);
			break;
		case Crime::Murder:
		case Crime::HitPedestrian:
			if (Witnessed) L = std::max(L + 1, 1);
			break;
		case Crime::CopAssault:
			L = std::max(L, 2);
			break;
		case Crime::CopKilled:
			L = std::max(L + 1, 2);
			break;
		}
		return std::min(MaxWanted, L);
	}

	/** Seconds without being seen by police before the wanted level clears. */
	inline double EvadeSeconds(int Level)
	{
		static const double Table[MaxWanted + 1] = {0.0, 12.0, 20.0, 30.0};
		return Table[std::max(0, std::min(MaxWanted, Level))];
	}

	struct PoliceQuota
	{
		int Officers = 0; // engaged officers on foot
		int Cars = 0;     // police cars (patrolling at level 0, pursuing above)
	};

	inline PoliceQuota QuotaFor(int Level)
	{
		switch (std::max(0, std::min(MaxWanted, Level)))
		{
		case 0: return {0, 2};
		case 1: return {2, 2};
		case 2: return {3, 3};
		default: return {5, 5};
		}
	}

	// ------------------------------------------------------------------------------------
	// People are spread evenly over the map: passers-by over the blocks, the patrol over the quarters.
	// ------------------------------------------------------------------------------------
	constexpr int People = Blocks * Blocks; // one passer-by for every block
	constexpr int Quarters = 4;
	constexpr int Patrol = Quarters;        // one officer on foot for every quarter

	inline int BlockIndex(int BI, int BJ) { return BI * Blocks + BJ; }
	/** 0 south-west, 1 south-east, 2 north-west, 3 north-east. */
	inline int QuarterOf(int BI, int BJ) { return (BI >= Blocks / 2 ? 2 : 0) + (BJ >= Blocks / 2 ? 1 : 0); }

	/** Where the next one goes: an area with the fewest people. Pick is any number and chooses among equal ones. */
	inline int EmptiestArea(const std::vector<int>& Counts, uint32_t Pick)
	{
		if (Counts.empty()) return -1;
		const int Least = *std::min_element(Counts.begin(), Counts.end());
		int N = (int)(Pick % (uint32_t)std::count(Counts.begin(), Counts.end(), Least));
		for (size_t K = 0; K < Counts.size(); ++K)
			if (Counts[K] == Least && N-- == 0) return (int)K;
		return -1;
	}

	/** An area that has at least Gap people more than the emptiest one: somebody there may leave. -1 = well spread. */
	inline int CrowdedArea(const std::vector<int>& Counts, int Gap)
	{
		if (Counts.empty()) return -1;
		const auto Most = std::max_element(Counts.begin(), Counts.end());
		return *Most - *std::min_element(Counts.begin(), Counts.end()) >= Gap ? (int)(Most - Counts.begin()) : -1;
	}

	/** Officers only open fire from wanted level 2; at level 1 they try to arrest. */
	inline bool PoliceMayShoot(int Level) { return Level >= 2; }

	constexpr double ArrestSeconds = 2.5;
	constexpr double ArrestRadius = 230.0;

	// ------------------------------------------------------------------------------------
	// Arcade vehicle model (raycast suspension + clamped tyre forces). Units: kg, cm, s.
	// ------------------------------------------------------------------------------------
	struct VehicleSpec
	{
		double MassKg = 1500.0;
		double HalfWheelBase = 140.0;
		double HalfTrack = 80.0;
		double AttachZ = -10.0;      // wheel attach height relative to body centre
		double WheelRadius = 35.0;
		double RestLength = 40.0;    // suspension travel above the wheel
		double SpringK = 24500.0;    // N/cm * 100 -> kg/s^2 (UE force units are kg*cm/s^2)
		double DamperC = 3000.0;
		double EngineAccel = 700.0;  // cm/s^2 at full throttle
		double ReverseAccel = 350.0;
		double BrakeAccel = 1400.0;
		double CoastBrakeAccel = 120.0;
		double HandbrakeAccel = 900.0;
		double DragCoef = 0.06;      // F = DragCoef * v^2
		double Grip = 10.0;          // 1/s lateral velocity removal rate per wheel
		double Mu = 1.3;             // friction coefficient (friction circle)
		double HandbrakeGripScale = 0.25;
	};

	inline double SuspensionForce(double Compression, double CompressionVel, double K, double C)
	{
		if (Compression <= 0.0) return 0.0;
		return std::max(0.0, K * Compression + C * CompressionVel);
	}

	struct TireInput
	{
		double VLong = 0.0;      // contact-point velocity along the wheel heading
		double VLat = 0.0;       // contact-point velocity to the wheel's right
		double NormalLoad = 0.0; // suspension force
		double Drive = 0.0;      // signed driving force
		double Brake = 0.0;      // braking force magnitude (opposes VLong)
		double Grip = 10.0;
		double Mu = 1.3;
		double WheelMass = 375.0;
	};

	struct TireForce
	{
		double Long = 0.0;
		double Lat = 0.0;
	};

	inline TireForce ComputeTire(const TireInput& In)
	{
		TireForce F;
		F.Long = In.Drive;
		if (In.Brake > 0.0)
		{
			// Fade the brake near standstill so it never pushes the car backwards.
			const double Fade = std::min(1.0, std::abs(In.VLong) / 50.0);
			F.Long -= (In.VLong >= 0.0 ? 1.0 : -1.0) * In.Brake * Fade;
		}
		F.Lat = -In.VLat * In.WheelMass * In.Grip;
		const double Max = In.Mu * std::max(0.0, In.NormalLoad);
		const double Mag = std::sqrt(F.Long * F.Long + F.Lat * F.Lat);
		if (Mag > Max)
		{
			const double S = Mag > 1e-9 ? Max / Mag : 0.0;
			F.Long *= S;
			F.Lat *= S;
		}
		return F;
	}

	/** Steering lock shrinks with speed so the car stays controllable at high speed. */
	inline double MaxSteerDeg(double AbsSpeed)
	{
		const double T = std::min(1.0, AbsSpeed / 3000.0);
		return 35.0 + (12.0 - 35.0) * T;
	}

	/** Longitudinal intent from a throttle axis in [-1, 1]. Returns whole-car drive/brake forces. */
	inline void LongitudinalIntent(const VehicleSpec& S, double Throttle, double FwdSpeed, double& OutDrive, double& OutBrake)
	{
		OutDrive = 0.0;
		OutBrake = 0.0;
		const double M = S.MassKg;
		if (Throttle > 0.05)
		{
			if (FwdSpeed > -80.0) OutDrive = Throttle * S.EngineAccel * M;
			else OutBrake = Throttle * S.BrakeAccel * M;
		}
		else if (Throttle < -0.05)
		{
			if (FwdSpeed > 80.0) OutBrake = -Throttle * S.BrakeAccel * M;
			else OutDrive = Throttle * S.ReverseAccel * M;
		}
		else
		{
			OutBrake = S.CoastBrakeAccel * M;
		}
	}

	/** Signed steering in [-1, 1] that turns a car at Pos heading Fwd towards Target (+ = right). */
	inline double SteerTowards(const Vec2& Pos, const Vec2& Fwd, const Vec2& Target, double FullLockDeg = 30.0)
	{
		const Vec2 To = Target - Pos;
		const Vec2 F = Fwd.Normal();
		const double LocalX = To.Dot(F);
		const double LocalY = To.Dot(RightOf(F));
		const double AngleDeg = std::atan2(LocalY, LocalX) * 57.29577951308232;
		return std::max(-1.0, std::min(1.0, AngleDeg / FullLockDeg));
	}

	/** Simple speed controller that never asks for reverse while trying to slow down. */
	inline double ThrottleForSpeed(double TargetSpeed, double FwdSpeed)
	{
		const double Err = TargetSpeed - FwdSpeed;
		double T = std::max(-1.0, std::min(1.0, Err / 400.0));
		if (T < 0.0 && FwdSpeed < 80.0) T = 0.0;
		return T;
	}
} // namespace TTLogic

/** How finely the Windows version draws. AUTO measures the frames and chooses one of the four itself. */
namespace TTPicture
{
	/** Groups of the engine's own quality settings, 0 (low) to 3. Cost: work of the graphics card compared with LOW, measured in the city at 1080p (4.6 ms on an RTX 4060 Ti). */
	struct Quality
	{
		const char* Name;
		double Sharpness; // percent of the dots of a side that are really calculated
		int Light;
		int Reflections;
		int Shadows;
		int Effects;
		int Rest;
		double Cost;
	};
	constexpr Quality Qualities[] = {
		{"LOW", 50.0, 0, 0, 1, 1, 0, 1.0},
		{"MEDIUM", 67.0, 1, 1, 1, 1, 1, 1.3},
		{"HIGH", 83.0, 2, 2, 2, 2, 2, 1.85},
		{"BEST", 100.0, 3, 3, 3, 3, 3, 2.95},
	};
	constexpr int Count = 4;
	constexpr int Best = Count - 1;
	/** The choice of the player: one of the four, or this. */
	constexpr int Auto = Count;

	/** The time the graphics card may take for a frame. Nobody has to see more than 60 pictures a second to keep the finest ones. */
	inline double Budget(int MaxFps)
	{
		return 1000.0 / (MaxFps <= 0 ? 60 : std::max(30, std::min(60, MaxFps)));
	}

	/** Which quality fits when the graphics card needs BusyMs for a frame drawn with Now. A slow processor is no reason: a simpler picture would not help it. Between "too slow" and "much faster than needed" it stays. */
	inline int Fitting(int Now, double BusyMs, double BudgetMs)
	{
		Now = std::max(0, std::min(Best, Now));
		if (!(BusyMs > 0.0)) return Now;
		const auto Expected = [&](int K) { return BusyMs * Qualities[K].Cost / Qualities[Now].Cost; };
		if (BusyMs > BudgetMs * 1.15)
		{
			int K = Now;
			while (K > 0 && Expected(K) > BudgetMs) --K;
			return K;
		}
		int K = Now;
		while (K < Best && Expected(K + 1) < BudgetMs * 0.8) ++K;
		return K;
	}

	/** Watches one session. Other programs use the graphics card too, so one slow look changes nothing, and a quality that was too slow does not come back. */
	struct Watch
	{
		int Now = Best;
		int Ceiling = Best;
		int SlowLooks = 0;
		double Budget = 0.0;

		/** One look at the time of a frame; true when the quality changes. */
		bool Look(double BusyMs, double BudgetMs)
		{
			if (BudgetMs != Budget) // another frame limit: everything may be tried again
			{
				Budget = BudgetMs;
				Ceiling = Best;
				SlowLooks = 0;
			}
			const int Was = Now;
			const int Next = Fitting(Now, BusyMs, BudgetMs);
			if (Next < Now)
			{
				if (++SlowLooks < 2) return false;
				Ceiling = Now - 1;
			}
			SlowLooks = 0;
			Now = std::max(0, std::min(Next, Ceiling));
			return Now != Was;
		}
	};
} // namespace TTPicture
