// Offline tests for Source/TimeTorch/TTCoreLogic.h (no Unreal needed).
// Build & run: Tests\Offline\run_tests.bat
#define TT_MAP_PER_THREAD
#include "../../Source/TimeTorch/TTCoreLogic.h"
#include "../../Source/TimeTorch/TTMazeLogic.h"
#include "../../Source/TimeTorch/TTQuestLogic.h"
#include "../../Source/TimeTorch/TTHeroLogic.h"
#include "../../Source/TimeTorch/TTWardrobeLogic.h"
#include "../../Source/TimeTorch/TTPhotoLogic.h"
#include "../../Source/TimeTorch/TTShareLogic.h"
#include "../../Source/TimeTorch/TTStoryLogic.h"
#include "../../Source/TimeTorch/TTStreetLogic.h"
#include "../../Source/TimeTorch/TTFolkLogic.h"
#include "../../Source/TimeTorch/TTErrandLogic.h"
#include "../../Source/TimeTorch/TTTaleLogic.h"
#include "../../Source/TimeTorch/TTHouseLogic.h"
#include "../../Source/TimeTorch/TTTrimLogic.h"
#include "../../Source/TimeTorch/TTBlastLogic.h"
#include "../../Source/TimeTorch/TTBreachLogic.h"
#include "../../Source/TimeTorch/TTRoyaleLogic.h"
#include "../../Source/TimeTorch/TTZombieLogic.h"
#include "../../Source/TimeTorch/TTMindLogic.h"
#include "../../Source/TimeTorch/TTLessonLogic.h"
#include "../../Source/TimeTorch/TTFeatLogic.h"
#include "../../Source/TimeTorch/TTCarLogic.h"
#include "../../Source/TimeTorch/TTFaceLogic.h"
#include "../../Source/TimeTorch/TTKeyLogic.h"
#include "../../Source/TimeTorch/TTCallLogic.h"
#include "../../Source/TimeTorch/TTStepLogic.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>

using namespace TTLogic;

static std::atomic<int> GFailures{0};
static std::atomic<int> GChecks{0};

/** Does a number of jobs that do not need each other, several at the same time. */
static void InTurns(size_t Count, const std::function<void(size_t)>& Job)
{
	std::atomic<size_t> Next{0};
	std::vector<std::thread> Hands;
	for (unsigned K = 0; K < std::max(1u, std::min(10u, std::thread::hardware_concurrency() / 2)); ++K) Hands.emplace_back([&]() { for (size_t N; (N = Next++) < Count;) Job(N); });
	for (std::thread& Hand : Hands) Hand.join();
}

/** Keeps /W4 quiet about checks of compile-time constants. */
static bool Truth(bool B) { return B; }

#define CHECK(Cond, Msg)                                                                     \
	do                                                                                       \
	{                                                                                        \
		++GChecks;                                                                           \
		if (!Truth(Cond))                                                                       \
		{                                                                                    \
			++GFailures;                                                                     \
			std::printf("FAIL %s:%d  %s  [%s]\n", __FILE__, __LINE__, Msg, #Cond);            \
		}                                                                                    \
	} while (0)

static bool Near(double A, double B, double Tol) { return std::abs(A - B) <= Tol; }

// ---------------------------------------------------------------------------------------
static void TestGrid()
{
	CHECK(Near(NodePos(Node(0, 0)).X, -24000, 1e-6), "grid origin");
	CHECK(Near(NodePos(Node(4, 4)).X, 0, 1e-6) && Near(NodePos(Node(4, 4)).Y, 0, 1e-6), "centre node at origin");
	CHECK(NearestNode(Vec2(2900, -3100)) == Node(4, 3), "nearest node rounding");
	CHECK(NearestNode(Vec2(1e6, -1e6)) == Node(8, 0), "nearest node clamps");

	// Lane is on the right-hand side of travel (Unreal: +Y is right of +X).
	const Vec2 L = LanePoint(Node(4, 4), Node(5, 4), 0.5);
	CHECK(Near(L.X, 3000, 1e-6) && Near(L.Y, LaneOffset, 1e-6), "lane +X is at +Y");
	const Vec2 L2 = LanePoint(Node(5, 4), Node(4, 4), 0.5);
	CHECK(Near(L2.Y, -LaneOffset, 1e-6), "opposite lane at -Y");
	const Vec2 L3 = LanePoint(Node(4, 4), Node(4, 5), 0.5);
	CHECK(Near(L3.X, -LaneOffset, 1e-6), "lane +Y is at -X");

	for (int D = 0; D < 4; ++D)
	{
		CHECK(DirBetween(Node(4, 4), Step(Node(4, 4), D)) == D, "dir between neighbours");
		const Vec2 R = RightOf(DirVec(D));
		CHECK(Near(R.Dot(DirVec(D)), 0, 1e-9), "right is perpendicular");
		CHECK(Near(DirVec(D).X * R.Y - DirVec(D).Y * R.X, 1, 1e-9), "right is clockwise in UE frame");
	}
	CHECK(DirBetween(Node(0, 0), Node(2, 0)) == -1, "non-neighbours");

	// Every node: exits never include a U-turn and always lead somewhere valid.
	for (int I = 0; I < GridLines; ++I)
		for (int J = 0; J < GridLines; ++J)
			for (int In = 0; In < 4; ++In)
			{
				const std::vector<int> Ex = ValidExits(Node(I, J), In);
				CHECK(!Ex.empty(), "exits exist");
				for (int D : Ex)
				{
					CHECK(IsValid(Step(Node(I, J), D)), "exit stays in grid");
					if (Ex.size() > 1) CHECK(D != Opposite(In), "no U-turn when avoidable");
				}
			}

	// Shortest path length is Manhattan distance + 1 and every hop is adjacent.
	for (int K = 0; K < 200; ++K)
	{
		const Node A((int)(Hash(K, 1, 2) % GridLines), (int)(Hash(K, 3, 4) % GridLines));
		const Node B((int)(Hash(K, 5, 6) % GridLines), (int)(Hash(K, 7, 8) % GridLines));
		const std::vector<Node> P = ShortestPath(A, B);
		const int Manhattan = std::abs(A.I - B.I) + std::abs(A.J - B.J);
		CHECK((int)P.size() == Manhattan + 1, "path length");
		CHECK(P.front() == A && P.back() == B, "path endpoints");
		for (size_t S = 0; S + 1 < P.size(); ++S) CHECK(DirBetween(P[S], P[S + 1]) >= 0, "path hops adjacent");
		const std::vector<Vec2> W = RouteWaypoints(A, B);
		CHECK(W.size() == (Manhattan == 0 ? 1u : (size_t)Manhattan * 2), "waypoint count");
		for (const Vec2& Wp : W) CHECK(IsOnRoad(Wp), "waypoints lie on asphalt");
	}

	// Entry/exit points are on the right lane and outside the intersection box.
	const Vec2 E = EntryPoint(Node(3, 4), Node(4, 4));
	CHECK(Near(E.X, -IntersectionClear, 1e-6) && Near(E.Y, LaneOffset, 1e-6), "entry point");
	const Vec2 X = ExitPoint(Node(4, 4), 1);
	CHECK(Near(X.Y, IntersectionClear, 1e-6) && Near(X.X, -LaneOffset, 1e-6), "exit point");

	// Sidewalk loops are on sidewalks (not asphalt) and inside their block.
	for (int BI = 0; BI < Blocks; ++BI)
		for (int BJ = 0; BJ < Blocks; ++BJ)
		{
			const std::vector<Vec2> Loop = BlockLoop(BI, BJ);
			CHECK(Loop.size() == 4, "loop corners");
			for (const Vec2& C : Loop)
			{
				CHECK(!IsOnRoad(C), "loop corner off road");
				int OI = -1, OJ = -1;
				BlockOf(C, OI, OJ);
				CHECK(OI == BI && OJ == BJ, "loop corner in its block");
			}
		}
	CHECK(IsOnRoad(Vec2(0, 0)), "node is road");
	CHECK(IsOnRoad(Vec2(3000, 600)), "road band");
	CHECK(!IsOnRoad(Vec2(3000, 3000)), "block centre is not road");
	CHECK(!IsOnRoad(Vec2(30000, 0)), "outside city");
}

// ---------------------------------------------------------------------------------------
static void TestMapPlan(int K)
{
	TTMap::Use(K);
	const TTMap::Map& M = TTMap::Now();
	const std::string Name = std::string(M.Name) + ": ";
	auto Must = [&](bool bCond, const std::string& What) { CHECK(bCond, (Name + What).c_str()); };
	int Hospitals = 0, Stations = 0, Homes = 0, Open = 0;
	for (int R = 0; R < 17; ++R)
	{
		const std::string Line = M.Plan[R];
		Must(Line.size() == 17, "17 letters in line " + std::to_string(R));
		for (int C = 0; C < 17 && Line.size() == 17; ++C)
		{
			const char* Fits = R % 2 == 0 ? (C % 2 == 0 ? "+" : "-=.~") : C % 2 == 0 ? "|=.~" : "#123456BPLWSYHC";
			Must(std::string(Fits).find(Line[C]) != std::string::npos, "letter in line " + std::to_string(R) + ", " + std::to_string(C));
			if (R == 0 || R == 16) Must(Line[C] == (C % 2 ? '-' : '+'), "the outer street is open");
			if (R % 2 && (C == 0 || C == 16)) Must(Line[C] == '|', "the outer street is open");
		}
	}
	for (int I = 0; I < Blocks; ++I)
		for (int J = 0; J < Blocks; ++J)
		{
			const char B = TTMap::BlockAt(I, J);
			Hospitals += B == 'H';
			Stations += B == 'C';
			Homes += TTMap::HasHouses(I, J) ? 4 : B == 'B' ? 1 : 0;
			Open += TTMap::IsOpenGround(I, J);
			for (const Vec2& P : BlockLoop(I, J)) Must(!IsOnRoad(P) && !TTMap::IsRaised(P.X, P.Y), "people walk on the pavement");
			if (K == 0) Must(TTMap::IsPark(I, J) == (!(I == 1 && J == 1) && !(I == 6 && J == 6) && !(I >= 3 && I <= 4 && J >= 3 && J <= 4) && Hash(I, J, 77) % 6 == 0), "the first city has the parks it always had");
		}
	Must(Hospitals == 1 && Stations == 1, "one hospital and one police station");
	Must(Homes >= 90 && Open >= 4, std::to_string(Homes) + " houses, " + std::to_string(Open) + " places for musicians");
	// Traffic begins at the crossing in the middle.
	Must(HasStreet(Node(4, 4), 2) && HasStreet(Node(4, 4), 3), "streets at the start");
	int Crossings = 0, Reached = 0;
	for (int I = 0; I < GridLines; ++I)
		for (int J = 0; J < GridLines; ++J)
		{
			const Node N(I, J);
			const int Arms = TTMap::Arms(I, J);
			Must(Arms != 1, "no dead end at " + std::to_string(I) + ", " + std::to_string(J));
			Must(HasSignal(N) == (Arms >= 3), "signals");
			Must(IsOnRoad(NodePos(N)) == (Arms > 0 || TTMap::FillOf(I, J) == TTMap::Way::Canal), "the ground of a crossing");
			Must(NearestNode(NodePos(N)) == N || !Arms, "the nearest crossing");
			Must(TTMap::Arms(NearestNode(NodePos(N)).I, NearestNode(NodePos(N)).J) > 0, "the nearest crossing has streets");
			for (int D = 0; D < 4; ++D)
			{
				const Node To = Step(N, D);
				if (!IsValid(To)) { Must(!HasStreet(N, D), "no street leads out"); continue; }
				Must(HasStreet(N, D) == HasStreet(To, Opposite(D)), "a street has two ends");
				const TTMap::Way W = TTMap::WayFrom(I, J, D);
				const Vec2 Mid = (NodePos(N) + NodePos(To)) * 0.5, Near = NodePos(N) + DirVec(D) * 900.0;
				Must(IsOnRoad(Mid) == (W == TTMap::Way::Street || W == TTMap::Way::Canal), "the ground of a way");
				if (Arms) Must(IsOnRoad(Near) == (W == TTMap::Way::Street), "a bridge at the end of a canal");
				if (HasStreet(N, D)) for (const int Exit : ValidExits(To, D)) Must(HasStreet(To, Exit), "cars stay on streets");
			}
			if (!Arms) continue;
			++Crossings;
			const std::vector<Node> Path = ShortestPath(Node(4, 4), N);
			Reached += !Path.empty();
			for (size_t S = 0; S + 1 < Path.size(); ++S) Must(HasStreet(Path[S], DirBetween(Path[S], Path[S + 1])), "a route follows the streets");
		}
	Must(Reached == Crossings && Crossings >= 60, std::to_string(Reached) + " of " + std::to_string(Crossings) + " crossings can be reached");
	// What stands there keeps the pavements and the streets free.
	const std::vector<TTMap::Part> Parts = TTMap::Parts();
	Must((K == 0) == Parts.empty() && Parts.size() < 900, std::to_string(Parts.size()) + " parts");
	for (const TTMap::Part& P : Parts)
	{
		Must(P.SX > 0 && P.SY > 0 && P.SZ > 0 && P.Z >= -20 && P.Glow >= 0, "a part has a size");
		if (!P.bSolid || P.Z > 250) continue;
		int I = 0, J = 0;
		BlockOf(Vec2(P.X, P.Y), I, J);
		const double Reach = std::max(P.SX, P.SY) * 0.5, Off = std::max(std::fabs(P.X - TTMap::Middle(I)), std::fabs(P.Y - TTMap::Middle(J)));
		const bool bOnWay = TTMap::IsRaised(P.X, P.Y) && Reach < 40, bOutside = std::fabs(P.X) > HalfExtent + 1500;
		Must(Off + Reach < 1900 || bOnWay || bOutside, "a solid part stands in the way at " + std::to_string((int)P.X) + ", " + std::to_string((int)P.Y));
	}
	// Houses: low ones with shops everywhere, also between towers.
	int Low = 0, Most = 0;
	for (int I = 0; I < 2 * Blocks; ++I)
		for (int J = 0; J < 2 * Blocks; ++J)
		{
			if (!TTMap::HasHouses(I / 2, J / 2)) continue;
			const uint32_t Pick = Hash(I, J, 1337);
			for (const double Share : {0.0, 0.37, 1.0})
			{
				const int Floors = TTMap::FloorsFor(TTMap::BlockAt(I / 2, J / 2), Pick, Share), Style = TTMap::StyleFor(Floors, Pick);
				Must(Floors >= 2 && Floors <= 42 && Style >= 0 && Style <= 3, "floors and style");
				if (Share == 0.37) { Low += Floors <= 16; Most = std::max(Most, Floors); }
			}
		}
	Must(Low >= 24, std::to_string(Low) + " low houses, the highest has " + std::to_string(Most) + " floors");
	const TTMap::Look& V = M.View;
	Must(V.SunHeight >= 8 && V.SunHeight <= 60 && V.SunPower > 0.05 && V.Haze > 0.2 && V.LitTo >= V.LitFrom && V.Snow >= 0 && V.Snow <= 1 && V.Wet >= 0 && V.Wet <= 1, "light");
	Must(std::string(M.Name).size() <= 18 && std::string(M.Note).size() <= 90, "texts");
	const TTMap::Heard& H = TTMap::HeardOn(K);
	const std::string Id = "Map" + std::to_string(std::max(K, 1));
	Must(H.Arrival.Id == Id && H.Later.Id == Id + "Later" && std::string(H.Arrival.Speaker) == "WICK" && std::string(H.Later.Speaker) == "WICK", "the lines belong to the map");
	for (const char* Text : {H.Arrival.Text, H.Later.Text, H.Woman, H.Man}) Must(std::string(Text).size() >= 12 && std::string(Text).size() <= 110, "length of what is said");
	for (const char* Text : {M.Name, M.Note, H.Arrival.Text, H.Later.Text, H.Woman, H.Man}) for (const char* C = Text; *C; ++C) Must(*C >= 32 && *C < 127, "plain letters");
	TTMap::Use(0);
}
static void TestMaps()
{
	std::set<std::string> Names, Plans;
	for (int K = 0; K < TTMap::Count; ++K)
	{
		TestMapPlan(K);
		std::string Plan;
		for (const char* Line : TTMap::At(K).Plan) Plan += Line;
		Names.insert(TTMap::At(K).Name);
		Plans.insert(Plan);
	}
	CHECK(TTMap::Count == 13 && Names.size() == 13 && Plans.size() == 13, "twelve more maps, all different");
	for (int K = 0; K < TTMap::Count; ++K) CHECK(TTMap::InSpace(K) == (K > 10) && (TTRule::At(K).Gravity < 1.0) == TTMap::InSpace(K), "on the Moon and on Mars one wears a suit and weighs less");
	TTMap::Use(99);
	CHECK(TTMap::Chosen() == 0, "an unknown map is the first one");
}

static void TestWanted()
{
	CHECK(ApplyCrime(0, Crime::ShotsFired, false) == 0, "unwitnessed shots ignored");
	CHECK(ApplyCrime(0, Crime::ShotsFired, true) == 1, "witnessed shots -> 1");
	CHECK(ApplyCrime(2, Crime::ShotsFired, true) == 2, "shots never lower level");
	CHECK(ApplyCrime(0, Crime::Murder, true) == 1, "murder -> 1");
	CHECK(ApplyCrime(1, Crime::Murder, true) == 2, "murder escalates");
	CHECK(ApplyCrime(3, Crime::Murder, true) == 3, "clamped at max");
	CHECK(ApplyCrime(0, Crime::CopAssault, false) == 2, "cop assault -> 2 even unwitnessed");
	CHECK(ApplyCrime(2, Crime::CopKilled, false) == 3, "cop killed escalates");
	CHECK(ApplyCrime(0, Crime::CarJack, true) == 1, "carjack -> 1");
	CHECK(ApplyCrime(-5, Crime::Assault, false) == 0, "negative input clamped");
	CHECK(EvadeSeconds(0) == 0 && EvadeSeconds(1) < EvadeSeconds(2) && EvadeSeconds(2) < EvadeSeconds(3), "evade grows");
	for (int L = 0; L < MaxWanted; ++L)
	{
		CHECK(QuotaFor(L + 1).Officers >= QuotaFor(L).Officers, "officer quota monotonic");
		CHECK(QuotaFor(L + 1).Cars >= QuotaFor(L).Cars, "car quota monotonic");
	}
	CHECK(!PoliceMayShoot(1) && PoliceMayShoot(2), "shoot from level 2");
}

// ---------------------------------------------------------------------------------------
// Planar rigid-body car simulation that uses the exact tyre/intent functions of the game.
struct PlanarCar
{
	VehicleSpec S;
	Vec2 Pos, Vel;
	double Yaw = 0.0;     // radians, + turns X towards Y (right)
	double YawRate = 0.0; // rad/s
	double SteerDeg = 0.0;
	double Inertia() const { return S.MassKg * (440.0 * 440.0 + 190.0 * 190.0) / 12.0; }
	Vec2 Fwd() const { return Vec2(std::cos(Yaw), std::sin(Yaw)); }

	void Step(double Dt, double Throttle, double Steer, bool bHandbrake)
	{
		const Vec2 F = Fwd(), R = RightOf(F);
		const double FwdSpeed = Vel.Dot(F);
		const double Target = Steer * MaxSteerDeg(std::abs(FwdSpeed));
		SteerDeg += (Target - SteerDeg) * std::min(1.0, Dt * 8.0);
		double Drive = 0, Brake = 0;
		LongitudinalIntent(S, Throttle, FwdSpeed, Drive, Brake);
		Vec2 Force(0, 0);
		double Torque = 0;
		const double Lx[4] = {S.HalfWheelBase, S.HalfWheelBase, -S.HalfWheelBase, -S.HalfWheelBase};
		const double Ly[4] = {-S.HalfTrack, S.HalfTrack, -S.HalfTrack, S.HalfTrack};
		for (int W = 0; W < 4; ++W)
		{
			const bool bFront = W < 2;
			const Vec2 Off = F * Lx[W] + R * Ly[W];
			const Vec2 PV = Vel + Vec2(-Off.Y, Off.X) * YawRate;
			const double A = Yaw + (bFront ? SteerDeg / 57.29577951308232 : 0.0);
			const Vec2 WF(std::cos(A), std::sin(A));
			const Vec2 WR = RightOf(WF);
			TireInput In;
			In.VLong = PV.Dot(WF);
			In.VLat = PV.Dot(WR);
			In.NormalLoad = S.MassKg * 980.0 / 4.0;
			In.Drive = Drive / 4.0;
			In.Brake = Brake / 4.0 + ((bHandbrake && !bFront) ? S.HandbrakeAccel * S.MassKg / 2.0 : 0.0);
			In.Grip = S.Grip * ((bHandbrake && !bFront) ? S.HandbrakeGripScale : 1.0);
			In.Mu = S.Mu;
			In.WheelMass = S.MassKg / 4.0;
			const TireForce T = ComputeTire(In);
			const Vec2 WFrc = WF * T.Long + WR * T.Lat;
			Force = Force + WFrc;
			Torque += Off.X * WFrc.Y - Off.Y * WFrc.X;
		}
		Force = Force - Vel * (Vel.Length() * S.DragCoef);
		Vel = Vel + Force * (Dt / S.MassKg);
		YawRate += Torque / Inertia() * Dt;
		YawRate *= 1.0 / (1.0 + 0.6 * Dt); // angular damping as on the UE body
		Pos = Pos + Vel * Dt;
		Yaw += YawRate * Dt;
	}
	bool Finite() const
	{
		return std::isfinite(Pos.X) && std::isfinite(Pos.Y) && std::isfinite(Vel.X) && std::isfinite(Vel.Y) &&
		       std::isfinite(Yaw) && std::isfinite(YawRate);
	}
};

static void TestVehicleAt(double Dt)
{
	char Tag[64];
	std::snprintf(Tag, sizeof(Tag), "dt=1/%d", (int)std::lround(1.0 / Dt));
	auto Steps = [Dt](double Seconds) { return (int)std::lround(Seconds / Dt); };

	{ // acceleration and top speed
		PlanarCar C;
		for (int K = 0; K < Steps(6); ++K) C.Step(Dt, 1.0, 0.0, false);
		const double V6 = C.Vel.Length();
		CHECK(C.Finite(), Tag);
		CHECK(V6 > 2000 && V6 < 4300, (std::string("0-6s speed ") + Tag).c_str());
		CHECK(std::abs(C.Yaw) < 1e-6, (std::string("straight line keeps heading ") + Tag).c_str());
		for (int K = 0; K < Steps(40); ++K) C.Step(Dt, 1.0, 0.0, false);
		const double Top = C.Vel.Length();
		CHECK(Top > 3500 && Top < 4400, (std::string("top speed ~150 km/h ") + Tag).c_str());
		std::printf("  [%s] 6 s: %.0f km/h, top: %.0f km/h\n", Tag, V6 * 0.036, Top * 0.036);
	}
	{ // braking
		PlanarCar C;
		C.Vel = Vec2(2500, 0);
		double MinFwd = 1e9;
		int K = 0;
		for (; K < Steps(10); ++K)
		{
			C.Step(Dt, -1.0, 0.0, false);
			MinFwd = std::min(MinFwd, C.Vel.Dot(C.Fwd()));
			if (C.Vel.Length() < 60) break;
		}
		CHECK(C.Pos.X < 4000, (std::string("stops within 40 m from 90 km/h ") + Tag).c_str());
		CHECK(MinFwd > -150, (std::string("braking does not shoot backwards ") + Tag).c_str());
		std::printf("  [%s] brake 90->0 km/h: %.1f m\n", Tag, C.Pos.X / 100.0);
	}
	{ // steady right turn
		PlanarCar C;
		C.Vel = Vec2(2000, 0);
		double MaxRate = 0, MaxLat = 0;
		for (int K = 0; K < Steps(5); ++K)
		{
			C.Step(Dt, 0.4, 1.0, false);
			MaxRate = std::max(MaxRate, std::abs(C.YawRate));
			MaxLat = std::max(MaxLat, std::abs(C.Vel.Dot(RightOf(C.Fwd()))));
		}
		CHECK(C.Finite(), Tag);
		CHECK(C.Yaw > 1.0, (std::string("positive steer turns right (yaw +) ") + Tag).c_str());
		CHECK(MaxRate < 3.0, (std::string("yaw rate bounded ") + Tag).c_str());
		CHECK(MaxLat < 900, (std::string("no runaway slide ") + Tag).c_str());
		std::printf("  [%s] turn: max yaw rate %.2f rad/s, max slide %.0f cm/s\n", Tag, MaxRate, MaxLat);
	}
	{ // handbrake turn stays finite and slows the car down
		PlanarCar C;
		C.Vel = Vec2(2200, 0);
		for (int K = 0; K < Steps(3); ++K) C.Step(Dt, 0.0, -1.0, true);
		CHECK(C.Finite(), Tag);
		CHECK(C.Yaw < -0.3, (std::string("handbrake turn rotates left ") + Tag).c_str());
		CHECK(C.Vel.Length() < 2200, (std::string("handbrake sheds speed ") + Tag).c_str());
		CHECK(std::abs(C.YawRate) < 6.0, (std::string("handbrake spin bounded ") + Tag).c_str());
	}
	{ // parked car with no input stays put
		PlanarCar C;
		for (int K = 0; K < Steps(5); ++K) C.Step(Dt, 0.0, 0.0, true);
		CHECK(C.Vel.Length() < 1.0 && C.Pos.Length() < 1.0, (std::string("parked car stays ") + Tag).c_str());
	}
	{ // reverse works from standstill
		PlanarCar C;
		for (int K = 0; K < Steps(3); ++K) C.Step(Dt, -1.0, 0.0, false);
		CHECK(C.Vel.Dot(C.Fwd()) < -300, (std::string("reverse from standstill ") + Tag).c_str());
	}
}

static void TestSuspension(double Dt)
{
	// Quarter-car: one corner's share of the mass on one spring/damper, explicit force like in the game tick.
	VehicleSpec S;
	const double M = S.MassKg / 4.0;
	double Height = S.RestLength + S.WheelRadius + 20.0; // attach height above ground, starts dropped from 20 cm
	double V = 0.0, LastComp = 0.0, MaxHeight = 0.0;
	for (int K = 0; K < (int)(6.0 / Dt); ++K)
	{
		const double Comp = std::max(0.0, S.RestLength + S.WheelRadius - Height);
		const double F = SuspensionForce(Comp, (Comp - LastComp) / Dt, S.SpringK, S.DamperC);
		LastComp = Comp;
		V += (F / M - 980.0) * Dt;
		Height += V * Dt;
		if (K > (int)(1.0 / Dt)) MaxHeight = std::max(MaxHeight, Height);
	}
	const double Expected = S.RestLength + S.WheelRadius - (M * 980.0 / S.SpringK);
	char Msg[96];
	std::snprintf(Msg, sizeof(Msg), "suspension settles to %.1f cm (dt=1/%d)", Expected, (int)std::lround(1.0 / Dt));
	CHECK(Near(Height, Expected, 1.0) && std::isfinite(Height), Msg);
	CHECK(MaxHeight < Expected + 12.0, "no persistent bouncing");
	std::printf("  [dt=1/%d] ride height %.1f cm (expected %.1f)\n", (int)std::lround(1.0 / Dt), Height, Expected);
}

static void TestSteering()
{
	CHECK(SteerTowards(Vec2(0, 0), Vec2(1, 0), Vec2(1000, 300)) > 0, "target on the right -> steer right");
	CHECK(SteerTowards(Vec2(0, 0), Vec2(1, 0), Vec2(1000, -300)) < 0, "target on the left -> steer left");
	CHECK(Near(SteerTowards(Vec2(0, 0), Vec2(1, 0), Vec2(1000, 0)), 0, 1e-9), "straight ahead");
	CHECK(SteerTowards(Vec2(0, 0), Vec2(1, 0), Vec2(-1000, 10)) == 1.0, "behind -> full lock");
	CHECK(MaxSteerDeg(0) > MaxSteerDeg(3000), "less lock at speed");
	CHECK(ThrottleForSpeed(1000, 0) == 1.0, "accelerate");
	CHECK(ThrottleForSpeed(0, 40) == 0.0, "never reverse when slowing");
	CHECK(ThrottleForSpeed(0, 1500) == -1.0, "brake hard");
	double D = 0, B = 0;
	LongitudinalIntent(VehicleSpec(), -1.0, 1000, D, B);
	CHECK(D == 0 && B > 0, "back while moving forward = brake");
	LongitudinalIntent(VehicleSpec(), -1.0, 0, D, B);
	CHECK(D < 0 && B == 0, "back while stopped = reverse");
	TireInput In;
	In.VLat = 1e6;
	In.NormalLoad = 1000;
	const TireForce T = ComputeTire(In);
	CHECK(std::abs(T.Lat) <= In.Mu * In.NormalLoad + 1e-6, "friction circle clamp");
	In.NormalLoad = 0;
	CHECK(ComputeTire(In).Lat == 0.0, "airborne wheel has no grip");
}

// ---------------------------------------------------------------------------------------
static void TestMaze()
{
	using namespace TTMaze;
	CHECK(OriginX > CityEdge + 500, "maze is clear of the ring road");
	CHECK(NorthWorldEdge > OriginX + MaxSize + 1000 && MaxSize * 0.5 < TTLogic::HalfExtent, "world boundary encloses the largest maze");
	CHECK(CellSize - WallThickness >= 3 * 34.0, "corridors fit a character (capsule radius 34)");

	int TotalLoops = 0;
	for (uint32_t Seed = 1; Seed <= 60; ++Seed)
	{
		const Maze M = Generate(Seed);
		// Walls are consistent from both sides.
		for (int I = 0; I < M.W; ++I)
			for (int J = 0; J < M.H; ++J)
				for (int D = 0; D < 4; ++D)
				{
					const Cell C(I, J), N = Maze::Step(C, D);
					if (M.InBounds(N)) CHECK(M.IsOpen(C, D) == M.IsOpen(N, TTLogic::Opposite(D)), "wall symmetric");
					else if (!(C == M.Entrance && D == 2)) CHECK(!M.IsOpen(C, D), "outer wall closed except the entrance");
				}
		CHECK(M.IsOpen(M.Entrance, 2), "entrance opens to the outside");
		// Every cell reachable; the box is the farthest one and deep inside.
		const std::vector<int> Dist = Distances(M, M.Entrance);
		int Max = 0;
		for (int V : Dist)
		{
			CHECK(V >= 0, "all cells reachable");
			Max = std::max(Max, V);
		}
		CHECK(Dist[M.Index(M.Box)] == Max, "box is the farthest cell");
		CHECK(Max >= 30, "box is deep inside the maze");
		// Braiding adds loops: passages exceed a spanning tree.
		int Passages = 0;
		for (int I = 0; I < M.W; ++I)
			for (int J = 0; J < M.H; ++J)
				for (int D = 0; D < 2; ++D) Passages += M.CanMove(Cell(I, J), D) ? 1 : 0;
		TotalLoops += Passages - (M.W * M.H - 1);
		// Path is a chain of open, adjacent cells.
		const std::vector<Cell> P = Path(M, M.Entrance, M.Box);
		CHECK((int)P.size() == Max + 1, "path length equals BFS distance");
		for (size_t K = 0; K + 1 < P.size(); ++K)
		{
			int Dir = -1;
			for (int D = 0; D < 4; ++D)
				if (Maze::Step(P[K], D) == P[K + 1]) Dir = D;
			CHECK(Dir >= 0 && M.CanMove(P[K], Dir), "path steps through open passages");
		}
		// Robbers: guard next to the box, nobody near the entrance, spaced out, distinct.
		const std::vector<Cell> R = PlaceRobbers(M, 10, Seed);
		CHECK(R.size() == 10, "ten robbers placed");
		CHECK(Manhattan(R[0], M.Box) == 1 && Dist[M.Index(R[0])] == Max - 1, "guard stands next to the box on the way out");
		for (size_t A = 1; A < R.size(); ++A)
		{
			CHECK(Dist[M.Index(R[A])] >= 5, "no robber camps the entrance");
			CHECK(R[A] != M.Box, "no robber on the box");
			for (size_t B = 0; B < A; ++B) CHECK(Manhattan(R[A], R[B]) >= 3 || B == 0, "robbers spaced out");
		}
		// The guard's beat: everywhere it can wander stays a short walk from the box.
		const std::vector<int> FromBox = Distances(M, M.Box);
		// With loops there can be several shortest ways: on one of them.
		for (int K = 1; K <= 2; ++K)
			CHECK(Dist[M.Index(R[K])] + FromBox[M.Index(R[K])] == Max, "two machines stand on the way to the box");
		CHECK(Dist[M.Index(R[1])] <= 12, "the first one soon after the gate");
		const std::vector<Cell> Beat = CellsWithin(M, R[0], 2);
		CHECK(Beat.size() >= 3, "the guard has room to walk");
		for (const Cell& C : Beat) CHECK(FromBox[M.Index(C)] <= 3, "the guard stays within three steps of the box");
		// Supplies sit in dead ends.
		for (const Cell& S : PlaceSupplies(M, 4))
		{
			CHECK(M.OpenCount(S) == 1 && S != M.Box && S != M.Entrance, "supply in a dead end");
		}
	}
	CHECK(TotalLoops > 60 * 5, "braiding creates loops");
	const Maze Perfect = Generate(7, 0.0);
	int PerfectPassages = 0;
	for (int I = 0; I < Perfect.W; ++I)
		for (int J = 0; J < Perfect.H; ++J)
			for (int D = 0; D < 2; ++D) PerfectPassages += Perfect.CanMove(Cell(I, J), D) ? 1 : 0;
	CHECK(PerfectPassages == Perfect.W * Perfect.H - 1, "no braiding = perfect maze (tree)");

	// Determinism.
	CHECK(Generate(42).Open == Generate(42).Open, "same seed, same maze");
	CHECK(Generate(42).Open != Generate(43).Open, "different seed, different maze");

	// World mapping round trip and wall geometry.
	for (int L = 0; L < TTStory::LevelCount; ++L)
	{
	const Maze M = TTStory::MazeFor(3, L);
	for (int I = 0; I < M.W; ++I)
		for (int J = 0; J < M.H; ++J)
		{
			Cell Out;
			CHECK(WorldToCell(M, CellCenter(M, Cell(I, J)), Out) && Out == Cell(I, J), "cell centre maps back");
			CHECK(IsInside(M, CellCenter(M, Cell(I, J))) && IsInCompound(CellCenter(M, Cell(I, J))), "cell centre is inside");
		}
	Cell Outside;
	CHECK(!WorldToCell(M, EntranceOutside(), Outside) && !IsInside(M, EntranceOutside()), "entrance spot is outside");
	CHECK(Near(CellCenter(M, M.Entrance).Y, DoorY, 1e-6), "the gate stands at the same place on every level");
	for (const WallBox& Wb : WallBoxes(M))
	{
		CHECK(IsInside(M, Wb.Center, WallThickness), "walls lie on the maze");
		// No wall box covers a cell centre (corridors are walkable).
		Cell C;
		if (WorldToCell(M, Wb.Center, C))
		{
			const Vec2 Ctr = CellCenter(M, C);
			const bool bCovers = std::abs(Wb.Center.X - Ctr.X) < Wb.SizeX * 0.5 && std::abs(Wb.Center.Y - Ctr.Y) < Wb.SizeY * 0.5;
			CHECK(!bCovers, "wall does not block a cell centre");
		}
	}
	// The entrance gap has no wall box.
	const Vec2 Door(OriginX, CellCenter(M, M.Entrance).Y);
	for (const WallBox& Wb : WallBoxes(M))
	{
		const bool bBlocks = std::abs(Wb.Center.X - Door.X) < Wb.SizeX * 0.5 && std::abs(Wb.Center.Y - Door.Y) < Wb.SizeY * 0.5;
		CHECK(!bBlocks, "entrance is open");
	}
	}
}

/** The levels: mazes of different size, with what is placed in them. */
static void TestLevelMazes()
{
	using namespace TTMaze;
	using namespace TTStory;
	double Way[LevelCount] = {}, Ends[LevelCount] = {}, Crossings[LevelCount] = {};
	constexpr int Seeds = 24;
	for (int L = 0; L < LevelCount; ++L)
	{
		CHECK(LevelFor(L).Cells % 2 == 1 && LevelFor(L).Cells <= MaxCells, "odd, and the compound has room");
		CHECK(std::string(LevelFor(L).Text).find(std::to_string(LevelFor(L).Cells) + " x " + std::to_string(LevelFor(L).Cells)) != std::string::npos, "the text names the size");
		for (uint32_t Seed = 1; Seed <= Seeds; ++Seed)
		{
			const Maze M = MazeFor(Seed * 7919u, L);
			CHECK(M.W == LevelFor(L).Cells && M.H == M.W, "size of the level");
			const std::vector<int> Dist = Distances(M, M.Entrance);
			for (int V : Dist) CHECK(V >= 0, "all cells reachable");
			Way[L] += Dist[M.Index(M.Box)];
			Ends[L] += (double)DeadEnds(M).size();
			for (int I = 0; I < M.W; ++I)
				for (int J = 0; J < M.H; ++J) Crossings[L] += M.OpenCount(Cell(I, J)) >= 3 ? 1 : 0;
			for (int V = 1; V <= 9; ++V)
			{
				const std::vector<Cell> R = PlaceRobbers(M, ForVault(V, L).Robbers, Seed);
				CHECK((int)R.size() == ForVault(V, L).Robbers, "room for the whole crew");
				CHECK(Dist[M.Index(R[1])] <= 12, "a machine soon after the gate on every level");
				const Job& Todo = JobFor(V);
				const std::vector<Cell> T = PlaceTokens(M, Todo.Keys + Todo.Pieces);
				CHECK((int)T.size() == Todo.Keys + Todo.Pieces, "every key card and piece has a place");
				for (size_t A = 0; A < T.size(); ++A)
				{
					CHECK(T[A] != M.Box && T[A] != M.Entrance && Dist[M.Index(T[A])] >= 3, "not at the gate, not on the box");
					for (size_t B = 0; B < A; ++B) CHECK(T[A] != T[B], "each in its own cell");
				}
				const int Tour = TourSteps(M, T, &M.Box);
				CHECK(Tour >= 2 * Dist[M.Index(M.Box)], "a detour is never shorter");
				CHECK(ParSeconds(Tour, 5, L) > Tour * CellSize / 680.0, "the good time can be run");
				// The gate: with the shortest way at a walk-run mix, and still some pressure.
				const double Gate = GateSeconds(Dist[M.Index(M.Box)], L), Sprint = Dist[M.Index(M.Box)] * CellSize / 680.0;
				CHECK(Gate > Sprint * 1.4 && Gate < Sprint * 6.0 + 12.0, "the gate can be reached");
			}
			const std::vector<Cell> S = PlaceSupplies(M, SuppliesFor(L));
			CHECK((int)S.size() >= 3, "supplies in every maze");
		}
		std::printf("  %-10s %2d x %-2d  way to the box %4.0f cells, dead ends %4.0f, crossings %4.0f, machines %d..%d\n", LevelFor(L).Name, LevelFor(L).Cells, LevelFor(L).Cells,
			Way[L] / Seeds, Ends[L] / Seeds, Crossings[L] / Seeds, ForVault(1, L).Robbers, ForVault(99, L).Robbers);
		if (L > 0) CHECK(LevelFor(L).Cells > LevelFor(L - 1).Cells && Ends[L] > Ends[L - 1] && Crossings[L] > Crossings[L - 1], "each level is larger and more tangled");
		if (L >= StepsPerTier) CHECK(Way[L] > Way[L - StepsPerTier] * 1.1, "each tier has a longer way");
	}
}

static void TestJobs()
{
	using namespace TTStory;
	std::set<std::string> Names;
	for (int V = 1; V <= Chapters; ++V) Names.insert(JobFor(V).Name);
	CHECK((int)Names.size() == Chapters, "every chapter asks for something else");
	for (int V = 1; V < 60; ++V)
	{
		const Job& A = JobFor(V);
		CHECK(std::string(A.Name) != JobFor(V + 1).Name, "never the same twice in a row");
		CHECK(A.Keys == 0 || A.Pieces == 0, "one kind of thing to look for");
		CHECK(V == 1 || A.Keys + A.Pieces > 0 || A.bGateCloses, "only the first vault is plain");
	}
	CHECK(&JobFor(-3) == &JobFor(1), "a damaged save starts with the first job");
	for (int L = 0; L < LevelCount; ++L)
	{
		const double Side = LevelFor(L).Cells * TTMaze::CellSize, Near = CoinAlarm(JobFor(3), L);
		CHECK(CoinAlarm(JobFor(1), L) > 2.0 * Side && CoinAlarm(JobFor(4), L) > 2.0 * Side, "the whole maze hears that the coin is gone");
		CHECK(L < 2 * StepsPerTier ? Near > 2.0 * Side : Near >= LevelFor(L).Radio && Near < Side, "with a closing gate only the machines around, from HARD on");
		CHECK(CoinAlarm(JobFor(5), L) == Near, "the same in every vault with a closing gate");
	}
	CHECK(GateSeconds(60, 0) > GateSeconds(60, 1) && GateSeconds(60, 1) > GateSeconds(60, 4), "less time for the gate on harder levels");
}

// ---------------------------------------------------------------------------------------
// The whole project speaks English: code, comments, texts of the game, web page and documents.
static void TestEnglishOnly()
{
	namespace fs = std::filesystem;
	const fs::path Root = fs::path(__FILE__).parent_path() / ".." / "..";
	const std::set<std::string> Kinds = {".h", ".cpp", ".cs", ".py", ".ps1", ".bat", ".mjs", ".cjs", ".ini", ".yml", ".md", ".html", ".css"};
	int Files = 0;
	auto Look = [&](const fs::path& File)
	{
		if (!Kinds.count(File.extension().string()) || File.filename() == "YOUTUBE.md") return; // the words for the page of the video are in two languages
		++Files;
		std::ifstream In(File, std::ios::binary);
		std::stringstream Buffer;
		Buffer << In.rdbuf();
		const std::string Text = Buffer.str();
		int Row = 1, Wrong = 0;
		for (size_t K = 0; K < Text.size(); ++K)
		{
			const unsigned char C = Text[K];
			Row += C == '\n';
			// UTF-8 letters of Hangul, kana and Chinese start with E3 to ED; arrows, lines and accents do not.
			if (C >= 0xE3 && C <= 0xED) { Wrong = Row; break; }
		}
		if (Wrong) std::printf("  not English: %s line %d\n", File.filename().string().c_str(), Wrong);
		CHECK(Wrong == 0, "every file is in English");
	};
	for (const char* Folder : {"Source", "Scripts", "Tests", "Config", "docs", "Submission", ".github", "site"})
	{
		if (!fs::exists(Root / Folder)) continue;
		for (const fs::directory_entry& E : fs::recursive_directory_iterator(Root / Folder)) if (E.is_regular_file()) Look(E.path());
	}
	// Not deeper in Web: Epic's server is downloaded there.
	for (const char* Folder : {".", "Web"})
		for (const fs::directory_entry& E : fs::directory_iterator(Root / Folder)) if (E.is_regular_file()) Look(E.path());
	CHECK(Files > 40, "the project was found");

	// And no text is missing.
	using namespace TTStory;
	for (int M = 0; M < (int)Moment::Count; ++M)
		for (int K = 2; K <= 2 * Chapters + 5; ++K)
			for (const Line& X : Lines((Moment)M, K / 2, K % 2 == 1)) CHECK(*X.Text && *X.Speaker, "every radio line has words and a speaker");
	for (int K = 0; K < (int)Lesson::Done; ++K) CHECK(*TextFor((Lesson)K).Title && *TextFor((Lesson)K).Keyboard && *TextFor((Lesson)K).Gamepad, "every lesson is explained for both ways to play");
	for (int L = 0; L < LevelCount; ++L) CHECK(*LevelFor(L).Name && *LevelFor(L).Text, "every level is described");
}

static void TestWeapons()
{
	using namespace TTWeapons;
	CHECK(DamagePerSecond(Weapon::SMG) > DamagePerSecond(Weapon::Pistol), "SMG out-damages pistol");
	CHECK(Spec(Weapon::Shotgun).Damage * Spec(Weapon::Shotgun).Pellets > Spec(Weapon::Rifle).Damage, "shotgun blast is the biggest single hit");
	CHECK(Spec(Weapon::Rifle).Range > Spec(Weapon::SMG).Range && Spec(Weapon::SMG).Range > Spec(Weapon::Shotgun).Range, "range ordering");

	Ammo P = StartingAmmo(Weapon::Pistol);
	for (int K = 0; K < 12; ++K) CHECK(TryFire(P, Weapon::Pistol), "pistol fires its magazine");
	CHECK(!TryFire(P, Weapon::Pistol), "empty magazine does not fire");
	Reload(P, Weapon::Pistol);
	CHECK(P.Mag == 12 && P.Reserve == -1, "pistol has unlimited reserve");

	Ammo S = StartingAmmo(Weapon::Shotgun);
	TryFire(S, Weapon::Shotgun);
	TryFire(S, Weapon::Shotgun);
	Reload(S, Weapon::Shotgun);
	CHECK(S.Mag == 6 && S.Reserve == 16, "reload takes only what is needed");
	S.Reserve = 1;
	S.Mag = 0;
	Reload(S, Weapon::Shotgun);
	CHECK(S.Mag == 1 && S.Reserve == 0, "reload limited by reserve");
	CHECK(!CanReload(S, Weapon::Shotgun) || S.Mag == 6, "no reserve, no reload");
	AddReserve(S, 12);
	CHECK(S.Reserve == 12, "ammo pickup adds reserve");
	AddReserve(P, 50);
	CHECK(P.Reserve == -1, "unlimited stays unlimited");
	Ammo K = StartingAmmo(Weapon::Knife);
	CHECK(TryFire(K, Weapon::Knife) && TryFire(K, Weapon::Knife), "knife never runs out");

	for (int T = 0; T < (int)RobberType::Count; ++T)
	{
		const RobberType R = (RobberType)T;
		CHECK(HitChance(R, 0.0) > 0.0 && HitChance(R, 0.0) <= 1.0, "hit chance in range");
		CHECK(HitChance(R, Robber(R).FireRange + 1.0) == 0.0, "no hits beyond fire range");
		CHECK(HitChance(R, Robber(R).FireRange * 0.9) <= HitChance(R, 100.0), "hit chance falls with distance");
		CHECK(Robber(R).SightRange >= Robber(R).FireRange, "robbers see at least as far as they shoot");
	}
	CHECK(Robber(RobberType::Rusher).RunSpeed > Robber(RobberType::Thug).RunSpeed, "rushers are fast");
	CHECK(Robber(RobberType::Boss).Health > 2 * Robber(RobberType::Thug).Health, "the vault guard is tough");
	const std::vector<RobberType> Roster = MazeRoster();
	CHECK(Roster.size() == 10 && Roster[0] == RobberType::Boss, "roster: guard first, ten robbers");
}

static void TestTorch()
{
	using namespace TTStory;
	for (const double Dt : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 240.0})
	{
		Torch T;
		double Lit = 0.0;
		for (double X = 0; X < 30.0; X += Dt)
		{
			T.Update(Dt, true);
			Lit += T.bLit ? Dt : 0.0;
			CHECK(T.Fuel >= 0.0 && T.Fuel <= 1.0, "fuel stays in range");
		}
		CHECK(Near(Lit, BurnSeconds, 0.1), "a held key burns exactly one tank, it does not flicker on again");
		T.Update(Dt, false);
		CHECK(!T.bSpent, "releasing the key arms the torch again");
		T.Fuel = MinFuelToLight * 0.5;
		T.Update(Dt, true);
		CHECK(!T.bLit, "a nearly empty torch cannot be lit");
		for (double X = 0; X < RefillSeconds + 0.1; X += Dt) T.Update(Dt, false);
		CHECK(Near(T.Fuel, 1.0, 1e-9), "refills completely");
	}
	Torch T;
	T.Fuel = 0.2;
	T.Refill(5.0);
	CHECK(T.Fuel == 1.0, "refill is capped");
}

static void TestFaces()
{
	using namespace TTFace;
	// The people of the campaign keep their faces: Rosa is the same in all acts, and nobody else looks like her.
	{
		using TTTalk::Person;
		CHECK(TTTalk::FaceOf(Person::Rosa1).Seed == TTTalk::FaceOf(Person::Rosa2).Seed && TTTalk::FaceOf(Person::Rosa1).Seed == TTTalk::FaceOf(Person::Rosa3).Seed, "one Rosa");
		std::set<unsigned> Seeds;
		for (int P = 0; P < TTTalk::People; ++P) { Seeds.insert(TTTalk::FaceOf(static_cast<Person>(P)).Seed); CHECK(TTTalk::FaceOf(static_cast<Person>(P)).Age > 0 && TTTalk::FaceOf(static_cast<Person>(P)).Age <= 1, "an age"); }
		CHECK(TTTalk::FaceOf(Person::Rosa1).Seed == TTTalk::FaceOf(Person::Rosa4).Seed && TTTalk::FaceOf(Person::Rosa1).Seed == TTTalk::FaceOf(Person::Rosa5).Seed, "also at the end");
		CHECK(static_cast<int>(Seeds.size()) == TTTalk::People - 4, "everybody else has a face of their own");
	}
	// Everything is used, and stays inside its limits.
	int Cut[2][Cuts] = {}, Beards[5] = {}, Marks_[5] = {}, Eyes[6] = {}, Rests[static_cast<int>(Mood::Count)] = {};
	double Sum[Parts] = {};
	for (unsigned Seed = 0; Seed < 4000; ++Seed)
	{
		const bool bWoman = Seed % 2 == 1;
		const Face F = Make(Seed * 7919u + 13u, bWoman);
		CHECK(F.Cut >= 0 && F.Cut < Cuts && F.Beard >= 0 && F.Beard < 5 && F.Mark >= 0 && F.Mark < 5 && F.Iris >= 0 && F.Iris < 6 && F.Age >= 0 && F.Age <= 1, "faces: check 1");
		CHECK(!bWoman || F.Beard == 0, "faces: check 2");
		CHECK(bWoman || F.Cut != 4 || F.Age >= 0.25, "faces: check 3"); // nobody loses the hair that early
		for (int K = 0; K < Parts; ++K) { CHECK(F.Shape[K] >= -1 && F.Shape[K] <= 1, "faces: check 4"); Sum[K] += F.Shape[K]; }
		++Cut[bWoman][F.Cut]; ++Beards[F.Beard]; ++Marks_[F.Mark]; ++Eyes[F.Iris]; ++Rests[static_cast<int>(F.Rests)];
	}
	for (int K = 0; K < Cuts; ++K) CHECK(Cut[0][K] > 100 && Cut[1][K] > 200, "faces: check 5");
	for (int K = 0; K < 5; ++K) CHECK(Beards[K] > 80 && Marks_[K] > 80, "faces: check 6");
	for (int K = 0; K < 6; ++K) CHECK(Eyes[K] > 400, "faces: check 7");
	CHECK(Rests[static_cast<int>(Mood::Calm)] > 1200 && Rests[static_cast<int>(Mood::Smile)] > 700 && Rests[static_cast<int>(Mood::Sad)] > 100, "faces: check 8");
	for (int K = 0; K < Parts; ++K) CHECK(Sum[K] / 4000 > -0.3 && Sum[K] / 4000 < 0.3, "faces: check 9");
	// What somebody shows, by what matters most.
	CHECK(OfPerson(true, 0, true, 0, true, true, true, Mood::Smile) == Mood::Asleep, "faces: check 10");
	CHECK(OfPerson(false, 0.3, true, 0, true, true, true, Mood::Smile) == Mood::Pain, "faces: check 11");
	CHECK(OfPerson(false, 9, true, 0.3, false, false, false, Mood::Calm) == Mood::Surprise && OfPerson(false, 9, true, 2, false, false, false, Mood::Calm) == Mood::Fear, "faces: check 12");
	CHECK(OfPerson(false, 9, false, 9, true, false, false, Mood::Calm) == Mood::Anger && OfPerson(false, 9, false, 9, true, true, false, Mood::Calm) == Mood::Shout, "faces: check 13");
	CHECK(OfPerson(false, 9, false, 9, false, false, true, Mood::Calm) == Mood::Smile && OfPerson(false, 9, false, 9, false, false, true, Mood::Sad) == Mood::Sad, "faces: check 14");
	CHECK(OfPlayer(false, 9, 1, false, false, false, false, true) == Mood::Laugh && OfPlayer(false, 9, 0.2, false, false, false, false, false) == Mood::Tired && OfPlayer(false, 9, 0.2, false, true, false, false, false) == Mood::Focus, "faces: check 15");
	CHECK(OfMachine(false, 9, true, 0.1, false) == Mood::Surprise && OfMachine(false, 9, true, 3, false) == Mood::Anger && OfMachine(false, 9, true, 3, true) == Mood::Laugh && OfMachine(true, 0, true, 0, true) == Mood::Asleep, "faces: check 16");
	CHECK(OfSleeper(false, 9, false, false) == Mood::Tired && OfSleeper(false, 9, true, false) == Mood::Anger && OfSleeper(false, 9, true, true) == Mood::Shout, "faces: check 17");
	// Every kind of machine has two fronts at most, and all five are used; those who sleep walk in three kinds.
	bool bScreens[static_cast<int>(Screen::Count)] = {}, bWalkers[3] = {};
	for (int T = 0; T < 9; ++T) for (unsigned Seed = 0; Seed < 60; ++Seed)
	{
		const Screen Q = ScreenOf(T, Seed);
		CHECK(Q == Screens[T][0] || Q == Screens[T][1], "faces: check 18");
		bScreens[static_cast<int>(Q)] = true;
		const int Z = static_cast<int>(&SleeperOf(T, Seed) - Sleepers);
		CHECK(T >= 3 && T < 8 ? Z == T : Z >= 0 && Z < 3, "faces: check 19");
		if (Z < 3) bWalkers[Z] = true;
	}
	for (bool b : bScreens) CHECK(b, "faces: check 20");
	for (bool b : bWalkers) CHECK(b, "faces: check 21");
	// The faces of the player: one for every choice in the wardrobe, the first without anything special.
	CHECK(TTWardrobe::CountOf(TTWardrobe::Face) == OwnCount, "faces: check 22");
	for (int W = 0; W < 2; ++W) for (int K = 0; K < OwnCount; ++K)
	{
		const Face F = OwnFace(K, W == 1);
		CHECK(F.Cut >= 0 && F.Cut < Cuts && (W == 0 || F.Beard == 0) && F.Rests == Mood::Calm, "faces: check 23");
		double Off = 0;
		for (double V : F.Shape) Off += V * V;
		CHECK(K == 0 ? Off == 0 && F.Beard == 0 && F.Mark == 0 : Off > 0.2, "faces: check 24");
	}
}

static void TestCars()
{
	using namespace TTCar;
	std::set<std::string> Names;
	for (int I = 0; I < Count; ++I)
	{
		const Kind& K = Of(I);
		CHECK(Names.insert(K.Name).second && K.Mesh && *K.Mesh, "Every kind has a name of its own and a shape");
		CHECK(K.Front < K.Long && K.Rear > -K.Long && K.Front - K.Rear > K.Long * 0.7 && (K.Rear2 == 0 || K.Rear2 < K.Rear), "The axles are below the body");
		CHECK(K.Radius > 20 && K.Radius < 60 && K.High > K.Radius * 2, "The wheels fit below the roof");
		CHECK(K.Top > 5.5 && K.Top <= 50 && K.Push > 3 && K.Brake >= 10 && K.Weight > 0 && K.Tough > 0 && K.Cover > 0 && K.Cover <= 1, "It drives, it stops, and it can be hurt");
		CHECK(K.Earth + K.Space > 0 && !(K.Earth && K.Space), "It is seen in the cities or in space, not in both");
		CHECK(IsBike(I) == (K.Driver == Seat::Saddle) && (K.Track > 0 || K.Rear2 == 0), "Something on two wheels has a saddle");
		CHECK(K.Trailer < Loads && (K.Driver == Seat::Hidden || (K.HipZ > 50 && K.HandX > K.HipX && K.FootZ > 20 && K.FootZ < K.HipZ)), "Who sits there reaches the bars and the rests");
		// The heavier, the tougher and the slower. A scooter is light and slow all the same: its motor is small.
		for (int J = 0; J < Count; ++J)
		{
			if (!IsBike(I) && Of(J).Weight > K.Weight * 1.9)
			{
				CHECK(Of(J).Tough > K.Tough && Of(J).Push < K.Push + 1.5, "A heavier one is tougher and gets going more slowly");
			}
		}
		// The top speed of the table is the one of the drag.
		double V = 0;
		for (int N = 0; N < 60 * 120; ++N) { V += (K.Push - Drag(K) * V * V) / 60; }
		CHECK(std::fabs(V - K.Top) < 0.4, "The speed settles where the table says");
		CHECK(Inertia(K) > 0, "It can be turned");
	}
	CHECK(&Of(-1) == &Kinds[0] && &Of(Count) == &Kinds[0], "An unknown kind is a sedan");
	for (const bool bSpace : {false, true})
	{
		const Kind& P = Of(Police(bSpace));
		CHECK(P.Driver == Seat::Hidden && (bSpace ? P.Space : P.Earth) > 0, "The police drives what is common there");
		int Seen[Count] = {};
		int Sum = 0;
		for (const Kind& K : Kinds) { Sum += bSpace ? K.Space : K.Earth; }
		for (unsigned R = 0; R < static_cast<unsigned>(Sum); ++R)
		{
			++Seen[Pick(bSpace, R, true)];
			CHECK(Of(Pick(bSpace, R, false)).Trailer < 0, "No trailer where there is no room for it");
		}
		for (int I = 0; I < Count; ++I) { CHECK(Seen[I] == (bSpace ? Of(I).Space : Of(I).Earth), "Every kind comes as often as the table says"); }
		for (unsigned R = 0; R < 200; ++R)
		{
			CHECK(!IsBike(Parked(bSpace, 0, R)) && !IsLong(Parked(bSpace, 0, R)) && IsBike(Parked(bSpace, 1, R)), "First a car for everybody, then something with two wheels");
			for (int Place = 0; Place < 8; ++Place) { CHECK(Of(Parked(bSpace, Place, R)).Trailer < 0 && (bSpace ? Of(Parked(bSpace, Place, R)).Space : Of(Parked(bSpace, Place, R)).Earth) > 0, "Kerbside there is what belongs there, without a trailer"); }
		}
	}
	// A trailer that stands across comes back behind the tractor when it goes straight on, and never swings to the other side.
	for (const Load& L : Trailers)
	{
		CHECK(L.Axle1 < L.Axle2 && L.Axle2 < L.Tail && L.Skirt < L.Axle1 && L.Low < L.Roof, "Its wheels are below it");
		const double Axle = (L.Axle1 + L.Axle2) * 0.5;
		for (double Yaw = -MaxFold; Yaw <= MaxFold; Yaw += 0.05)
		{
			double Now = Yaw;
			for (int N = 0; N < 60 * 8; ++N)
			{
				const double Next = Follow(Now, 800, 0, std::sin(Now), std::cos(Now), Axle, 1.0 / 60);
				CHECK(std::fabs(Next) <= std::fabs(Now) + 1e-12 && Next * Now >= -1e-12, "It only gets straighter");
				Now = Next;
			}
			CHECK(std::fabs(Now) < 0.02, "After 64 metres it is behind the tractor again");
		}
	}
}

static void TestRules()
{
	const int Was = TTMap::Chosen();
	std::set<std::string> Names;
	TTMap::Use(0);
	const TTStory::Difficulty Home = TTStory::ForVault(2, 12);
	const double Heard = TTRoyale::SkillFor(12).Hearing;
	for (int K = 0; K < TTMap::Count; ++K)
	{
		const TTRule::Rule& R = TTRule::At(K);
		TTMap::Use(K);
		CHECK(&TTRule::Now() == &R && Names.insert(R.Name).second && *R.Text, "Every map has a rule with a name of its own");
		// What helps the player, and what it costs: always both, and never much.
		const double Helps[] = {1 / R.Sight, 1 / R.Noise, 1 / R.Accuracy, R.Reaction, 1 / R.Damage, 1 / R.Health, 1 / R.Speed, R.Pace, R.Burn, 1 / R.Refill, 1 / R.Price, std::sqrt(1 / R.Gravity)};
		int Good = 0, Bad = 0;
		double All = 1.0;
		for (const double H : Helps) { Good += H > 1.001; Bad += H < 0.999; All *= H; CHECK(H > 0.6 && H < 2.01, "No rule turns the game over"); }
		CHECK(K == 0 ? Good == 0 && Bad == 0 : Good > 0 && Bad > 0, "Something helps and something costs; nothing in the first city");
		const bool bPlain = R.Pace != 1.0 || R.Burn != 1.0 || R.Refill != 1.0 || R.Price != 1.0 || R.Gravity != 1.0;
		CHECK(bPlain == (*R.Plain != 0), "Explorers hear about it when it touches them");
		const TTStory::Difficulty D = TTStory::ForVault(2, 12);
		CHECK(std::fabs(D.Sight - Home.Sight * R.Sight) < 1e-9 && std::fabs(D.Health - Home.Health * R.Health) < 1e-9 && std::fabs(D.Speed - Home.Speed * R.Speed) < 1e-9 && std::fabs(D.Damage - Home.Damage * R.Damage) < 1e-9
			&& std::fabs(D.Accuracy - Home.Accuracy * R.Accuracy) < 1e-9 && std::fabs(D.Reaction - Home.Reaction * R.Reaction) < 1e-9 && D.Robbers == Home.Robbers, "The monsters of a map are what the level says and the map makes of it");
		CHECK(std::fabs(TTRoyale::SkillFor(12).Hearing - Heard * R.Noise) < 1e-6, "Also in a battle royale");
		// A jump stays below the walls of the maze with a hand between, and a fall costs what it would from so much of the height.
		CHECK(520.0 * 520.0 / (2.0 * 980.0 * R.Gravity) < TTMaze::WallHeight - 60.0, "Nobody jumps over the maze");
		CHECK(std::fabs(TTHouse::FallShare(1100.0) - (1100.0 * R.Gravity <= TTHouse::SafeFall ? 0.0 : std::min(1.0, 0.1 + (1100.0 * R.Gravity - TTHouse::SafeFall) / 1500.0))) < 1e-9, "Who weighs less falls softer");
		for (const double Far : {700.0, 1200.0, 1700.0})
		{
			// The bow of a grenade is as wide as before; it only takes less strength.
			const double Raise = TTKind::ThrowPitch(), Force = TTKind::ThrowShare(Far, -80.0);
			TTBlast::Flight F = TTBlast::Launch(TTWeapons::Weapon::Grenade, {0, 0, 150}, {std::cos(Raise), 0, std::sin(Raise)});
			F.Speed = {F.Speed.X * Force, F.Speed.Y * Force, F.Speed.Z * Force};
			while (F.At.Z > 70.0 || F.Speed.Z > 0) F.At = TTBlast::Step(F, TTBlast::Of(TTWeapons::Weapon::Grenade), 0.004);
			CHECK(std::fabs(F.At.X - Far) < 25.0, "A thrown grenade comes down where it should, whatever it weighs");
		}
		for (const int Price : {15, 25, 45, 90, 205, 250, 750}) CHECK(TTRule::Cost(Price) <= Price && TTRule::Cost(Price) % 5 == 0 && TTRule::Cost(Price) >= Price * R.Price - 2.6, "Prices stay round");
		for (const TTFolk::Offer& O : TTFolk::OffersOf(TTHouse::Kind::Store, 3, true, 0, 0)) CHECK(O.Price > 0 && O.Price % 5 == 0, "Every price is asked for");
	}
	TTMap::Use(Was);
}

static void TestKeys()
{
	using namespace TTKey;
	std::set<std::string> Names, Engine, Web;
	for (const Key& K : Keys())
	{
		CHECK(Names.insert(K.Name).second && Engine.insert(K.Engine).second && (!*K.Web || Web.insert(K.Web).second), "Every key is there once");
		CHECK(std::string("1234567PT").find(K.Name) == std::string::npos, "What the game needs for something else cannot be chosen");
	}
	std::set<int> Used;
	for (int K = 0; K < Actions; ++K) CHECK(First()[K] >= 0 && Used.insert(First()[K]).second && *Keys()[First()[K]].Web, "Every action has a key of its own from the start, in both editions");
	Set S = First();
	for (int K = 0; K < (int)Keys().size(); ++K) CHECK(Means(S, K) == K, "In the beginning every key means itself");
	// The torch on E, which nobody used: Q does nothing any more.
	Assign(S, Action::Torch, Find("E"));
	CHECK(Means(S, Find("E")) == Find("Q") && Means(S, Find("Q")) == -1 && Means(S, Find("J")) == Find("J"), "A free key takes over, the old one rests");
	// F for running: whoever had F gets Shift.
	Assign(S, Action::Run, Find("F"));
	CHECK(Means(S, Find("F")) == Find("Shift") && Means(S, Find("Shift")) == Find("F"), "Two actions change places");
	CHECK(Written("Hold [Q], then [F] or [Shift] - not [LT] or [1]", S) == "Hold [E], then [Shift] or [F] - not [LT] or [1]" && Written("a [ and ] b", S) == "a [ and ] b" && Written("[", S) == "[", "Texts name the keys as they are now");
	std::vector<std::string> Saved;
	for (int K = 0; K < Actions; ++K) Saved.push_back(NameOf(S, (Action)K));
	CHECK(Checked(Saved) == S && Checked({}) == First() && Checked({"nonsense", "S"}) == First(), "Saved and read again");
	CHECK(Checked({"S"}) == First(), "Two actions on one key: as in the beginning");
	// However often somebody changes them, every action keeps a key of its own.
	TTMaze::Rng R(5);
	for (int N = 0; N < 2000; ++N)
	{
		Assign(S, (Action)R.Range(Actions), R.Range((int)Keys().size()));
		std::set<int> Now(S.begin(), S.end()), Meant;
		for (const int K : S) Meant.insert(Means(S, K));
		CHECK((int)Now.size() == Actions && (int)Meant.size() == Actions && !Meant.count(-1), "Every action can be reached");
	}
}

static void TestFeats()
{
	using namespace TTFeat;
	std::set<std::string> Titles;
	int Calm = 0;
	for (const Feat& F : Feats())
	{
		CHECK(Titles.insert(F.Title).second && F.Need > 0 && std::string(F.Text).size() <= 52, "Every achievement has a name of its own and fits on the page");
		Calm += F.bWeapons ? 0 : 1;
		CHECK(!Has(F, 0) && Has(F, IsBits(F.What) ? (1 << F.Need) - 1 : F.Need), "An achievement comes with its number");
		if (F.What != Count::Maps) CHECK(!Has(F, F.Need - 1), "... and not before");
	}
	CHECK(Calm >= 8, "Explorer mode has achievements as well");
	CHECK(Add(Count::Vaults, 3, 2) == 5 && Add(Count::Vaults, -4, 1) == 1 && Add(Count::Shots, Most, 5) == Most && Add(Count::Shots, 7, -3) == 7, "Counting only goes up");
	CHECK(Worth(Count::Maps, Add(Count::Maps, Add(Count::Maps, 1, 1), 8)) == 2, "A map counts once");
	CHECK(Accuracy(0, 0) == 0 && Accuracy(3, 2) == 67 && Accuracy(4, 9) == 100 && Value(Count::Hits, 2, 3) == "67 %" && Value(Count::Hits, 0, 0) == "-", "Accuracy");
	CHECK(TimeText(59) == "0 min" && TimeText(7300) == "2 h 1 min" && Value(Count::Maps, 5, 0) == "2", "Words of the records");
	const Feat Long = {"", "", Count::Seconds, 5 * 3600, false};
	CHECK(TTFeat::Progress(Long, 7300) == "2 / 5 h" && TTFeat::Progress(Long, 5 * 3600) == "DONE" && TTFeat::Progress(Feats()[0], 0) == "0 / 1", "How far an achievement is");
	for (const Feat& F : Feats()) if (F.What == Count::Maps && F.Need > 3) CHECK(F.Need == TTMap::Count, "WORLD TOUR means all maps");
}

static void TestKinds()
{
	using namespace TTKind;
	using TTWeapons::RobberType;
	// They come one after the other, and never fewer of them on a harder level or in a later vault.
	for (int L = 0; L < TTStory::LevelCount; ++L)
	{
		CHECK(BeamSeconds(L) >= 0.8 && BeamSeconds(L) > 2.0 * BeamStill && (L == 0 || BeamSeconds(L) <= BeamSeconds(L - 1)), "time to get out of the beam");
		CHECK(ThrowEvery(L) >= 5.0 && (L == 0 || ThrowEvery(L) <= ThrowEvery(L - 1)), "grenades come one at a time");
		for (int V = 1; V < 12; ++V)
		{
			CHECK(TTWeapons::SpecialsKnown(V, L) <= TTWeapons::SpecialsKnown(V + 1, L), "more kinds in later vaults");
			std::set<RobberType> Seen;
			for (const RobberType T : TTStory::Crew(V, L)) if (T >= RobberType::Sniper) Seen.insert(T);
			CHECK((int)Seen.size() <= TTWeapons::SpecialsKnown(V, L) && (TTWeapons::SpecialsKnown(V, L) == 0 || !Seen.empty()), "only known kinds, and some of them");
			std::set<RobberType> Dead;
			for (const RobberType T : TTZombie::Horde(V, L)) if (T >= RobberType::Sniper) { Dead.insert(T); CHECK(T == Screamer || T == Spitter || T == Bloater, "zombies have three special kinds"); }
			CHECK(L + V < 3 || !Dead.empty(), "special zombies");
		}
	}
	std::set<RobberType> All;
	for (const RobberType T : TTStory::Crew(3, 20)) All.insert(T);
	CHECK(All.size() == (size_t)RobberType::Count, "a large crew has every kind");
	// A grenade that is thrown with this aim comes down there.
	const TTBlast::Kind& K = TTBlast::Of(TTWeapons::Weapon::Grenade);
	for (double Far = ThrowNear; Far <= ThrowFar; Far += 50.0)
	{
		for (const double Up : {-150.0, -100.0, 0.0})
		{
			const double A = ThrowPitch(), Share = ThrowShare(Far, Up);
			TTBlast::Flight F = TTBlast::Launch(TTWeapons::Weapon::Grenade, {0.0, 0.0, 0.0}, {std::cos(A), 0.0, std::sin(A)});
			F.Speed = {F.Speed.X * Share, 0.0, F.Speed.Z * Share};
			double Least = 1e9, When = 0.0;
			while (F.Age < 3.0 && F.At.X < Far + 100.0) { F.At = TTBlast::Step(F, K, 1.0 / 240.0); if (const double Off = std::hypot(F.At.X - Far, F.At.Z - Up); Off < Least) { Least = Off; When = F.Age; } }
			CHECK(Least < 60.0 && When < K.Fuse, "the grenade gets there before it bursts");
		}
	}
	// The shield: in front it stops, at the side and behind it does not, also across the seam of the circle.
	CHECK(Stops(0.0, 0.0) && Stops(0.0, 60.0) && Stops(0.0, -60.0) && !Stops(0.0, 70.0) && !Stops(0.0, 180.0) && Stops(175.0, -175.0) && Stops(-170.0, 540.0) && !Stops(90.0, -90.0), "the shield covers the front");
	CHECK(BurstAt(100.0, 0.0) == 100.0 && BurstAt(100.0, BurstRadius) == 0.0 && BurstAt(100.0, 200.0) > BurstAt(100.0, 300.0), "a burst is strongest in the middle");
	CHECK(SpitFar / SpitSpeed > 0.8, "there is time to step aside");
}

static void TestProgress()
{
	using namespace TTStory;
	for (int V = -2; V < 40; ++V)
	{
		const Difficulty A = ForVault(V), B = ForVault(V + 1);
		CHECK(B.Robbers >= A.Robbers && B.Accuracy >= A.Accuracy && B.Reaction <= A.Reaction && B.Damage >= A.Damage, "vaults never get easier");
		CHECK(A.Robbers >= 6 && A.Robbers <= 10 && A.Reaction > 0.3 && A.Accuracy <= 1.4, "difficulty stays playable");
		const std::vector<TTWeapons::RobberType> C = Crew(V);
		CHECK((int)C.size() == A.Robbers && C[0] == TTWeapons::RobberType::Boss, "the guard is always there");
	}
	std::vector<TTWeapons::RobberType> Full = Crew(99), All = TTWeapons::MazeRoster();
	CHECK(Crew(99, LevelCount - 1).size() == 70, "the largest crew");
	for (int L = 0; L < LevelCount; ++L)
	{
		const std::vector<TTWeapons::RobberType> C = Crew(1, L);
		CHECK((int)std::count(C.begin(), C.end(), TTWeapons::RobberType::Boss) == LevelFor(L).Elites, "vault guards of the level");
	}
	{
		// Every fifth one is special, the others are the whole roster in the order of the crew.
		const std::vector<TTWeapons::RobberType> Plain = Crew(1, 0);
		for (size_t K = 0; K < Plain.size(); ++K) CHECK(Plain[K] < TTWeapons::RobberType::Sniper, "no special ones at the beginning");
		int Special = 0;
		for (size_t K = 0; K < Full.size(); ++K)
		{
			if (Full[K] >= TTWeapons::RobberType::Sniper) { ++Special; CHECK(K % 5 == 3, "only every fifth one is special"); }
			else { const auto At = std::find(All.begin(), All.end(), Full[K]); CHECK(At != All.end(), "the others are of the roster"); if (At != All.end()) All.erase(At); }
		}
		CHECK(Special == 2 && All.size() == 2, "two special ones among ten");
	}

	for (int Steps = 1; Steps < 120; Steps += 7)
	{
		const double Par = ParSeconds(Steps, 8);
		CHECK(Par > ParSeconds(Steps, 5) && Par > 12.0, "par grows with the crew");
		CHECK(RankFor(Par * 0.9, Par, 0) == Rank::S && RankFor(Par * 1.3, Par, 0) == Rank::A, "ranks S, A");
		CHECK(RankFor(Par * 2.0, Par, 0) == Rank::B && RankFor(Par * 9.0, Par, 0) == Rank::C, "ranks B, C");
		CHECK(RankFor(Par * 0.9, Par, 1) < Rank::S, "no S after a rewind");
		CHECK(RankFor(Par * 0.01, Par, 1) == Rank::A, "no S after a rewind, even on a very fast run");
		CHECK(ScoreFor(3, Par, Par, 5, 0) > ScoreFor(3, Par * 1.5, Par, 5, 0), "faster scores more");
		CHECK(ScoreFor(4, Par, Par, 5, 0) > ScoreFor(3, Par, Par, 5, 0), "later vaults score more");
		CHECK(ScoreFor(1, 1e9, Par, 0, 99) > 0, "a finished run is always worth something");
	}
	CHECK(RankFor(0.0, 10.0, 0) == Rank::None, "no time, no rank");

	for (int L = 0; L < LevelCount; ++L)
	{
		CHECK(std::string(LevelFor(L).Name).size() > 3 && std::string(LevelFor(L).Text).size() > 20, "levels are named and explained");
		for (int V = 1; V < 12; ++V)
		{
			const Difficulty A = ForVault(V, L);
			CHECK(A.Robbers >= 3 && A.Robbers <= LevelFor(L).MaxRobbers && A.Reaction > 0.25 && (int)Crew(V, L).size() == A.Robbers, "every level is playable");
			if (L == 0) continue;
			const Difficulty B = ForVault(V, L - 1);
			CHECK(A.Robbers >= B.Robbers && A.Accuracy > B.Accuracy && A.Reaction < B.Reaction && A.Damage > B.Damage, "each level is harder than the one before");
			CHECK(A.Health > B.Health && A.Speed > B.Speed && A.Cadence < B.Cadence && A.Sight > B.Sight && A.Radio > B.Radio && A.Tactics >= B.Tactics && A.Size > B.Size && A.Shooters >= B.Shooters, "and its machines are better and larger");
			CHECK(ParSeconds(30, 6, L) < ParSeconds(30, 6, L - 1), "and leaves less time");
			CHECK(ScoreFor(V, 60, 90, 4, 0, L) > ScoreFor(V, 60, 90, 4, 0, L - 1), "but is worth more");
			CHECK(LevelFor(L).Refill > LevelFor(L - 1).Refill && LevelFor(L).Regen < LevelFor(L - 1).Regen, "torch and recovery follow");
			CHECK(LevelFor(L).Own <= LevelFor(L - 1).Own && LevelFor(L).Health >= LevelFor(L - 1).Health && LevelFor(L).Own >= 100.0, "the harder, the less health for the player and the more for them");
		}
	}
	CHECK(&LevelFor(-5) == &LevelFor(0) && &LevelFor(99) == &LevelFor(LevelCount - 1), "a damaged save cannot break the level");
	CHECK(LevelCount >= 21 && std::string(LevelFor(0).Name) == "BEGINNER 1" && std::string(LevelFor(NormalLevel).Name) == "NORMAL 1" && std::string(LevelFor(LevelCount - 1).Name) == "MASTER 5", "five tiers of five steps");
	CHECK(ForVault(1).Robbers == 6 && ForVault(2).Robbers > 6 && ForVault(1, LevelCount - 1).Robbers == 54 && ForVault(1, 0).Robbers == 3, "crew sizes of the first vault");
	// The largest machine, a vault guard of the last level, fits through every corridor and below the walls.
	const double Largest = LevelFor(LevelCount - 1).Size * 1.12;
	CHECK(2 * 34.0 * Largest * 1.5 < TTMaze::CellSize - TTMaze::WallThickness && 180.0 * Largest < TTMaze::WallHeight, "room for giants");
	CHECK(FromOldLevel(0) == 0 && FromOldLevel(1) == NormalLevel && FromOldLevel(4) == 20 && FromOldLevel(5) == NormalLevel && FromOldLevel(200) == NormalLevel, "old saves keep their tier");
}

static void TestStory()
{
	using namespace TTStory;
	std::vector<std::string> Ids;
	for (int M = 0; M < (int)Moment::Count; ++M)
	{
		for (int N = 2 * Turns; N < (2 * Chapters + 6) * Turns; ++N)
		{
			const int K = N / Turns;
			const std::vector<Line> L = Lines((Moment)M, K / 2, K % 2 == 1, N % Turns);
			CHECK(!L.empty(), "every moment has a line");
			for (const Line& X : L)
			{
				CHECK(std::string(X.Text).size() > 10 && std::string(X.Text).size() < 170, "line fits the subtitle box");
				for (const char* C = X.Text; *C; ++C) CHECK(*C >= 32 && *C < 127, "plain ASCII: the engine font shows it");
				const std::string Key = std::string(X.Id) + "|" + X.Text;
				bool bClash = false;
				for (const std::string& O : Ids) bClash |= O != Key && O.substr(0, O.find('|')) == X.Id;
				CHECK(!bClash, "one id, one text");
				Ids.push_back(Key);
			}
		}
	}

	// What happens often does not sound the same twice in a row, and starts again after the last words.
	for (Moment M : {Moment::Rewind, Moment::Wanted, Moment::Arrested, Moment::GuardDown})
		for (int T = 0; T < 7; ++T)
		{
			CHECK(std::string(Lines(M, 2, false, T)[0].Id) != Lines(M, 2, false, T + 1)[0].Id, "other words the next time");
			CHECK(std::string(Lines(M, 2, false, T)[0].Id) == Lines(M, 2, false, T + Turns)[0].Id, "the words come round again");
		}
	for (int V = 1; V <= Chapters + 1; ++V) CHECK(std::string(Lines(Moment::Guard, V)[0].Speaker) == "ELDER", "the guard speaks in every vault");

	// Music: the coin before the chase, the chase before the vault, and it calms down slowly.
	Music Song;
	CHECK(Song.Update(0.1, false, false, false) == Track::City, "it begins calmly");
	CHECK(Song.Update(0.1, true, false, false) == Track::Vault, "music of the vault");
	CHECK(Song.Update(0.1, true, true, false) == Track::Chase, "seen: the chase begins at once");
	CHECK(Song.Update(Music::Calm - 0.5, true, false, false) == Track::Chase, "still tense");
	CHECK(Song.Update(1.0, true, false, false) == Track::Vault, "calm again");
	CHECK(Song.Update(0.1, true, true, true) == Track::Escape && Song.Update(0.1, true, false, true) == Track::Escape, "the way out has its own music");
	CHECK(Song.Update(Music::Calm, false, false, true) == Track::City, "outside the escape is over");
	CHECK(Song.Update(0.1, false, true, false) == Track::Chase, "the police bring the chase into the city");

	// The tutorial can be finished in order, and nothing is done before the player did something.
	Deeds None;
	for (int S = 0; S < (int)Lesson::Done; ++S)
	{
		CHECK(!IsLessonDone((Lesson)S, None), "no step completes by itself");
		CHECK(std::string(TextFor((Lesson)S).Keyboard).size() > 3 && std::string(TextFor((Lesson)S).Gamepad).size() > 3, "both input devices are explained");
	}
	Deeds D;
	D.Turned = 90; D.Walked = 400; D.Sprinted = 500; D.TorchSeconds = 1; D.bInCar = true; D.Driven = 4000;
	for (const Lesson S : {Lesson::Look, Lesson::Move, Lesson::Sprint, Lesson::Torch, Lesson::EnterCar, Lesson::Drive}) CHECK(IsLessonDone(S, D), "city part");
	CHECK(!IsLessonDone(Lesson::LeaveCar, D), "still in the car");
	D.bInCar = false; D.bNearMaze = true; D.Aimed = 1; D.bInMaze = true; D.bHasBox = true; D.bSecured = true;
	for (const Lesson S : {Lesson::LeaveCar, Lesson::Aim, Lesson::EnterMaze, Lesson::TakeBox, Lesson::Escape}) CHECK(IsLessonDone(S, D), "maze part");
	CHECK(!IsLessonDone(Lesson::Done, D), "done is the end");
}

static void TestAge()
{
	using namespace TTStory;
	for (const Region& R : Regions())
	{
		CHECK(R.MinAge >= 12 && R.MinAge <= 18, "plausible age");
		for (int Year = 2026; Year < 2040; ++Year)
		{
			for (int Birth = Year; Birth >= Year - 120; --Birth)
			{
				const Audience A = AudienceFor(Birth, Year, R);
				// Even someone born on 31 December must really be old enough.
				CHECK((A == Audience::OldEnough) == (Year - Birth - 1 >= R.MinAge), "age limit");
			}
			CHECK(AudienceFor(Year + 1, Year, R) == Audience::Unknown && AudienceFor(Year, Year, R) == Audience::Unknown && AudienceFor(1800, Year, R) == Audience::Unknown, "impossible years are rejected");
		}
	}
	CHECK(std::string(RegionFor("KR").Code) == "KR" && std::string(RegionFor("FR").Code) == "EU" && std::string(RegionFor("CA").Code) == "US", "regions");
	for (const Region& R : Regions())
	{
		for (const char* Mark : {"PEGI", "ESRB", "USK", "CERO", "GRAC", "IARC", "ClassInd", "Mature"})
			CHECK(std::string(R.Name).find(Mark) == std::string::npos, "no names of rating boards: the game has no rating");
	}
	CHECK(std::string(RegionFor("DE").Code) == "DE" && std::string(RegionFor("").Code) == "*" && std::string(RegionFor("ZZ").Code) == "*", "fallback region");
	CHECK(UseExplorerMode(Audience::Unknown, false) && UseExplorerMode(Audience::Younger, false), "explorer mode until the age is known");
	CHECK(!UseExplorerMode(Audience::OldEnough, false) && UseExplorerMode(Audience::OldEnough, true), "adults may choose it");
}

/** Passers-by and police are spread evenly, also when some places are not allowed. */
static void TestSpread()
{
	uint32_t Pick = 7;
	auto Next = [&Pick]() { return Pick = Pick * 1664525u + 1013904223u; };
	std::vector<int> Folk(Blocks * Blocks, 0);
	for (int K = 0; K < TTLogic::People; ++K) ++Folk[EmptiestArea(Folk, Next() >> 8)];
	CHECK(*std::min_element(Folk.begin(), Folk.end()) == 1 && *std::max_element(Folk.begin(), Folk.end()) == 1, "one passer-by in every block");
	for (int K = 0; K < 30; ++K) ++Folk[EmptiestArea(Folk, Next() >> 8)];
	CHECK(*std::max_element(Folk.begin(), Folk.end()) == 2 && CrowdedArea(Folk, 2) == -1, "never two more than elsewhere");
	Folk[5] += 3;
	CHECK(CrowdedArea(Folk, 3) == 5, "the crowded block is found");
	std::set<int> Chosen;
	const std::vector<int> Even(4, 1);
	for (int K = 0; K < 60; ++K) Chosen.insert(EmptiestArea(Even, Next() >> 8));
	CHECK(Chosen.size() == 4, "chance decides among equal areas");
	CHECK(EmptiestArea({}, 3) == -1 && CrowdedArea({}, 1) == -1, "no areas");
	int Size[Quarters] = {};
	for (int I = 0; I < Blocks; ++I)
		for (int J = 0; J < Blocks; ++J) ++Size[QuarterOf(I, J)];
	for (int Q : Size) CHECK(Q == Blocks * Blocks / 4, "quarters are equally large");
	CHECK(Patrol == Quarters, "an officer for every quarter");
}

static void TestHeist()
{
	using namespace TTQuest;
	for (int V = 0; V < 12; ++V)
	{
		const size_t Usual = (size_t)std::min(5, 3 + (std::max(1, V) - 1) / 2);
		std::set<std::vector<TTWeapons::RobberType>> Kinds;
		std::set<size_t> Sizes;
		for (uint32_t K = 0; K < 400; ++K)
		{
			const auto Crew = CrewFor(V, K * 2654435761u);
			int Rifles = 0;
			for (TTWeapons::RobberType T : Crew)
			{
				CHECK(T != TTWeapons::RobberType::Boss, "the vault guard stays in the vault");
				Rifles += T == TTWeapons::RobberType::Rifleman;
			}
			CHECK(Crew.size() >= 3 && Crew.size() + 1 >= Usual && Crew.size() <= std::min<size_t>(5, Usual + 1), "size of the crew");
			CHECK(Rifles <= (V < 3 ? 0 : 1), "at most one rifle, and none in the first vaults");
			Kinds.insert(Crew);
			Sizes.insert(Crew.size());
		}
		CHECK(Kinds.size() >= 9 && Sizes.size() >= 2, "a different crew every time");
	}
	for (int X = -260; X <= 260; X += 13)
		for (int Y = -260; Y <= 260; Y += 13)
		{
			const Vec2 P(X * 100.0, Y * 100.0);
			for (uint32_t K = 0; K < 9; ++K)
			{
				Spot S;
				CHECK(FindSpot(P, K * 977u, S), "there is a shop to rob from everywhere in the city");
				const double Away = (S.At - P).Length();
				CHECK(Away >= Nearest && Away <= Farthest && !IsOnRoad(S.At), "on a sidewalk, neither near nor far");
				CHECK(std::abs(S.Along.Length() - 1.0) < 1e-9 && !IsOnRoad(S.At + S.Along * 1500.0) && !IsOnRoad(S.At - S.Along * 1500.0), "room on both sides");
			}
		}
	const double Longest = Gap + GapMore + 0.1;
	Heist H;
	CHECK(H.Update(1000.0, false, 0) == Event::None && H.Now == Phase::Quiet, "nothing happens while the player is not free");
	CHECK(H.Answer(true) == Event::None && H.Now == Phase::Quiet, "no answer without a question");
	CHECK(H.Update(FirstWait + 0.1, true, 0) == Event::Offered && H.Now == Phase::Offered, "the first robbery");
	CHECK(H.Update(1.0, true, 3) == Event::None && H.Answer(false) == Event::Refused && H.Now == Phase::Quiet && H.Left >= Gap && H.Left <= Gap + GapMore, "no is a no");
	CHECK(H.Update(Longest, true, 0) == Event::Offered && H.Update(OfferSeconds + 0.1, true, 3) == Event::Refused, "no answer is a no");
	CHECK(H.Update(Longest, true, 0) == Event::Offered && H.Update(0.1, false, 3) == Event::Refused, "the question goes away when the player walks into the vault");
	CHECK(H.Update(Longest, true, 0) == Event::Offered && H.Answer(true) == Event::None && H.Now == Phase::Active && H.Left == LimitSeconds, "yes");
	CHECK(H.Update(5.0, false, 1) == Event::None && H.Update(0.1, false, 0) == Event::Won && H.Stopped == 1, "all machines down");
	CHECK(H.Update(Longest, true, 0) == Event::Offered && H.Answer(true) == Event::None && H.Update(LimitSeconds + 0.1, true, 1) == Event::Lost && H.Stopped == 1, "too late");
	CHECK(H.Leave() == Event::None && H.Update(Longest, true, 0) == Event::Offered && H.Leave() == Event::Refused, "leaving before the answer");
	CHECK(H.Update(Longest, true, 0) == Event::Offered && H.Answer(true) == Event::None && H.Leave() == Event::Lost, "going down loses it");

	// Chance decides when they come, and most times one comes between two vaults.
	int Soon = 0;
	double Least = 1e9, Most = 0.0;
	for (uint32_t K = 0; K < 3000; ++K)
	{
		Heist R;
		R.Shuffle(K * 2654435761u);
		CHECK(R.Left >= FirstWait && R.Left <= FirstWait + FirstMore, "the first one");
		R.Update(100.0, true, 0);
		R.VaultSecured();
		CHECK(R.Now == Phase::Offered && !R.bBetween, "a vault does not change a question");
		R.Answer(false);
		Least = std::min(Least, R.Left);
		Most = std::max(Most, R.Left);
		const double Before = R.Left;
		R.VaultSecured();
		Soon += R.bBetween;
		CHECK(R.bBetween ? R.Left >= SoonWait && R.Left <= SoonWait + SoonMore : R.Left == Before, "soon after the vault, or as before");
		R.Update(1000.0, true, 0);
		CHECK(R.Leave() == Event::Refused && !R.bBetween, "over");
	}
	CHECK(Least < Gap + 5.0 && Most > Gap + GapMore - 5.0, "the time between them varies");
	CHECK(Soon > 1850 && Soon < 2150, "two times out of three");
}

/** The city, the weapons, the zombies and the battle royale. */
static void TestTutorialParts()
{
	using namespace TTLesson;
	using Part = TTLesson::Step; // there is another Step in the maze
	int Total = 0;
	std::set<std::string> Ids;
	for (int K = 1; K < Chapters; ++K)
	{
		const Chapter C = (Chapter)K;
		CHECK((int)First(C) == Total && SizeOf(C) >= 4, "the parts follow each other");
		Total += SizeOf(C);
	}
	CHECK(Total == Steps && SizeOf(Chapter::Heist) == (int)TTStory::Lesson::Done, "no step is left out");
	for (int K = 0; K < Chapters; ++K)
	{
		const Chapter C = (Chapter)K;
		CHECK(*TextFor(C).Title && *TextFor(C).About, "every part says what it is about");
		for (int M = 0; M < 4; ++M)
		{
			CHECK(Fits(C, ModeFor(C, (Mode)M)), "chosen from the title, a part begins in a mode it fits");
			CHECK(!Fits(C, (Mode)M) || ModeFor(C, (Mode)M) == (Mode)M, "and the mode stays when it fits");
			CHECK(!IsOffered(C, true) || Fits(C, Mode::Explorer), "nothing with weapons in explorer mode");
		}
		CHECK(IsFinished(Finish(0, C), C) && IsSettled(Finish(0, C), C) && !IsFinished(Skip(0, C), C) && IsSettled(Skip(0, C), C) && Skip(Finish(0, C), C) == Finish(0, C), "finished and skipped are kept apart");
	}
	for (int K = 0; K < Steps; ++K)
	{
		const StepText& T = TextFor((Part)K);
		CHECK(!IsDone((Part)K, Deeds()), "no step ends by itself");
		CHECK(std::string(T.Title).size() > 2 && std::string(T.Keyboard).size() > 3 && std::string(T.Gamepad).size() > 3 && std::string(T.Touch).size() > 3, "every way to play is explained");
		CHECK(std::string(T.Keyboard).size() < 56 && std::string(T.Gamepad).size() < 66 && std::string(T.Touch).size() < 56, "short enough for the screen");
		CHECK(Ids.insert(T.Spoken.Id).second && std::string(T.Spoken.Speaker) == "WICK" && std::string(T.Spoken.Text).size() > 10, "Wick says something else to every step");
	}
	Deeds All;
	All.Aimed = All.Torch = 1.0; All.Ran = 21.0; All.Taken = All.Talked = All.Shopped = All.Packed = All.Dressed = All.Photos = All.Reloads = All.Changes = All.Beaten = All.Level = 1; All.Fired = Shots;
	All.bInside = All.bArmed = All.bInRing = true;
	for (int K = 0; K < Steps; ++K) CHECK(IsDone((Part)K, All), "every step can be done");
	Deeds Two; Two.Fired = Shots - 1;
	CHECK(!IsDone(Part::Fire, Two) && IsDone(Part::Noise, Two), "three shots to learn it, one to call them");
	// What begins by itself, for a new player and for one who skips
	CHECK(Next(0, Mode::Heist) == Chapter::Heist && Next(0, Mode::Zombies) == Chapter::Heist && Next(0, Mode::Royale) == Chapter::Royale, "the first vault comes first");
	const int One = Finish(0, Chapter::Heist);
	CHECK(Next(One, Mode::Heist) == Chapter::City && Next(One, Mode::Explorer) == Chapter::City && Next(One, Mode::Zombies) == Chapter::Zombies, "then the city, or the zombies");
	CHECK(Next(Skip(One, Chapter::City), Mode::Heist) == Chapter::Count && Next(Everything, Mode::Royale) == Chapter::Count, "what is settled does not come back, and the weapons wait until they are chosen");
	CHECK(IsPractice(Chapter::Weapons, Part::Aim) && IsPractice(Chapter::Weapons, Part::Change) && !IsPractice(Chapter::Weapons, Part::Beat) && !IsPractice(Chapter::City, Part::GoInside), "the machines sleep only while the player learns to shoot");
	CHECK(Checked(-1) == (Everything | Everything << Skipped) && Checked(1 << 20) == 0, "a damaged file does no harm");
}

static void TestSpokenLessons()
{
	using namespace TTStory;
	std::vector<std::string> Ids;
	for (int K = 0; K <= (int)Lesson::Done; ++K)
	{
		const Line& L = SpokenFor((Lesson)K);
		const std::string Id = L.Id, Text = L.Text;
		CHECK(Id.empty() == Text.empty() && (Id.empty() || std::string(L.Speaker) == "WICK"), "Wick teaches");
		CHECK(Text.find('[') == std::string::npos && Text.find("mouse") == std::string::npos && Text.find("Ember") == std::string::npos, "no keys and no name: right for everybody");
		if (!Id.empty()) CHECK(std::find(Ids.begin(), Ids.end(), Id) == Ids.end(), "its own recording");
		Ids.push_back(Id);
	}
	CHECK(Ids.back().empty() && !Ids.front().empty(), "from the first step on, and quiet at the end");
}

static void TestWardrobe()
{
	using namespace TTWardrobe;
	const Progress None;
	for (int S = 0; S < SlotCount; ++S)
	{
		CHECK((CountOf(S) >= 3 && CountOf(S) < 256), "wardrobe");
		CHECK((IsOpen(Choices(S).front(), None)), "wardrobe"); // what is worn at the start is free
		int Free = 0;
		for (const Choice& C : Choices(S))
		{
			CHECK((IsOpen(C, None) == (C.What == Need::Nothing) && HowTo(C).empty() == (C.What == Need::Nothing)), "wardrobe");
			Free += C.What == Need::Nothing;
		}
		CHECK((Free >= (S > Gun ? 1 : 3)), "wardrobe");
		int At = 0, Steps = 0;
		do { const int To = Next(S, At, 1, false); CHECK((Next(S, To, -1, false) == At), "wardrobe"); At = To; } while (At && ++Steps < 99);
		CHECK((Steps == CountOf(S) - 1), "wardrobe");
		At = 0;
		do { At = Next(S, At, 1, true); CHECK((Choices(S)[At].What != Need::Place), "wardrobe"); } while (At); // nothing from a mode with weapons
	}
	Progress P;
	P.Vaults = 2;
	CHECK((Earned(None, P).empty()), "wardrobe");
	P.Vaults = 3;
	CHECK((Earned(None, P) == std::vector<std::string>{"COURIER"}), "wardrobe");
	Progress Q = P;
	Q.Ranks[4] = 4; // the best rank for beginners is not enough
	CHECK((Earned(P, Q).empty()), "wardrobe");
	Q.Ranks[5] = 3;
	CHECK((Earned(P, Q) == std::vector<std::string>{"VAULT RUNNER"}), "wardrobe");
	Q.Ranks[24] = 4;
	CHECK((Earned(P, Q).size() == 3), "wardrobe");
	Progress R = Q;
	R.Place = 11;
	CHECK((Earned(Q, R).empty()), "wardrobe");
	R.Place = 10;
	CHECK((Earned(Q, R) == std::vector<std::string>{"EMBER WEAPONS"}), "wardrobe");
	R.Place = 1;
	CHECK((Earned(Q, R).size() == 2), "wardrobe");
	// Things that lie around: every number once, none twice in the hands of the player.
	unsigned Owned = 0;
	for (int K = 0; K < ItemCount; ++K)
	{
		const Place W = PlaceOf(K);
		CHECK((IsThing(W.Slot) && Choices(W.Slot)[W.Choice].A == K && Choices(W.Slot)[W.Choice].Shape[0]), "a place for each item");
		const int New = NextItem(Owned, 0, 977u * K + 5u);
		CHECK((New >= 0 && New < ItemCount && !(Owned >> New & 1u)), "an item that is missing");
		Owned |= 1u << New;
	}
	CHECK((NextItem(Owned, Owned, 7u) == 7), "all are owned: any");
	CHECK((NextItem(0u, Owned & ~8u, 12345u) == 3), "not one that already lies somewhere");
	// The character window: every item is in exactly one row, and choosing it twice takes it off again.
	unsigned Shown = 0;
	for (const int Slot : ThingSlots())
	{
		CHECK((IsThing(Slot)), "only things in the character window");
		int Tiles = 0;
		for (int C = 1; C < static_cast<int>(Choices(Slot).size()); ++C)
		{
			if (!(PlaceOf(Choices(Slot)[C].A).Slot == Slot && PlaceOf(Choices(Slot)[C].A).Choice == C)) continue;
			++Tiles;
			Shown |= 1u << Choices(Slot)[C].A;
			CHECK((Toggled(0, C) == C && Toggled(C, C) == 0 && Toggled(C, C + 1) == C + 1), "on, off, another one");
		}
		CHECK((Tiles >= 3 && Tiles <= 4), "the page has four columns");
	}
	CHECK((CountFound(Shown) == ItemCount && CountFound(0u) == 0 && CountFound(5u) == 2), "every item has a tile");
	std::vector<int> Look(SlotCount, 0);
	CHECK((SlotToEmpty(Look, -1) == -1 && SlotToEmpty(Look, Neck) == -1), "nothing to take off");
	Look[Cap] = 2;
	CHECK((SlotToEmpty(Look, Cap) == -1), "a plain cap stays in the wardrobe");
	Look[Cap] = 6; Look[Back] = 1; Look[Shoes] = 2;
	CHECK((SlotToEmpty(Look, Shoes) == Shoes && SlotToEmpty(Look, -1) == Back && SlotToEmpty(Look, Neck) == Back), "the last one first");
	CHECK((HowTo(Choices(Outfit)[Keeper]) == "Reach rank S in a vault on HARD 1 or higher."), "wardrobe");
}

static void TestHero()
{
	using namespace TTHero;
	auto Korean = [](const char* Keys) { std::u32string N; for (; *Keys; ++Keys) TypeKorean(N, (char)std::tolower(*Keys), std::isupper((unsigned char)*Keys) != 0); return N; };
	CHECK(Korean("alswns") == U"\uBBFC\uC900", "syllables, a consonant that closes");
	CHECK(Korean("wldnjs") == U"\uC9C0\uC6D0", "a joined vowel");
	CHECK(Korean("rkqtdl") == U"\uAC12\uC774", "a joined ending");
	CHECK(Korean("rkqtl") == U"\uAC11\uC2DC", "a joined ending opens again");
	CHECK(Korean("Rkcl") == U"\uAE4C\uCE58" && Korean("dPfls") == U"\uC608\uB9B0" && Korean("dkEk") == U"\uC544\uB530", "keys with shift");
	CHECK(Korean("rr") == U"\u3131\u3131" && Korean("kl") == U"\u314F\u3163" && Korean("hk") == U"\u3158", "letters without a syllable");
	// Every syllable can be typed, and taken back key by key.
	const char* Starts[19] = {"r", "R", "s", "e", "E", "f", "a", "q", "Q", "t", "T", "d", "w", "W", "c", "z", "x", "v", "g"};
	const char* Vowels[21] = {"k", "o", "i", "O", "j", "p", "u", "P", "h", "hk", "ho", "hl", "y", "n", "nj", "np", "nl", "b", "m", "ml", "l"};
	const char* Ends[28] = {"", "r", "R", "rt", "s", "sw", "sg", "e", "f", "fr", "fa", "fq", "ft", "fx", "fv", "fg", "a", "q", "qt", "t", "T", "d", "w", "c", "z", "x", "v", "g"};
	for (int S = 0; S < 19; ++S)
		for (int V = 0; V < 21; ++V)
			for (int E = 0; E < 28; ++E)
			{
				const std::string Keys = std::string(Starts[S]) + Vowels[V] + Ends[E];
				std::u32string N = Korean(Keys.c_str());
				CHECK(N.size() == 1 && N[0] == 0xAC00 + (char32_t)((S * 21 + V) * 28 + E), Keys.c_str());
				for (size_t K = 0; K < Keys.size(); ++K) Erase(N);
				CHECK(N.empty(), "taken back");
			}
	std::u32string N;
	for (const char C : std::string("anna-lee kim ok")) TypeLatin(N, C, false);
	CHECK(N == U"Anna-Lee Kim", "capitals and the longest name");
	for (int K = 0; K < 40; ++K) TypeKorean(N, "rksk"[K % 4], false);
	CHECK((int)N.size() == LongestName, "Korean does not get longer either");
	Erase(N); Erase(N); Erase(N); Erase(N);
	CHECK(N == U"Anna-Lee", "erase");
	Erase(N = U"");
	CHECK(Clean(U"") == U"Ember" && Clean(U"  \u202E \n") == U"Ember" && Clean(U"  A   b ") == U"A b" && Clean(U"abcdefghijklmnop") == U"abcdefghijkl" && Clean(U"abcdefghijk mn") == U"abcdefghijk", "clean names");
	for (const char* P : Names) CHECK(std::string(P).size() <= (size_t)LongestName, "suggested names");
	CHECK(std::string(Names[0]) == DefaultName, "the default is suggested first");
	int Named = 0;
	for (int M = 0; M < (int)TTStory::Moment::Count; ++M)
		for (int V = 1; V <= TTStory::Chapters + 1; ++V)
			for (int T = 0; T < TTStory::Turns; ++T)
				for (const TTStory::Line& L : TTStory::Lines((TTStory::Moment)M, V, false, T))
				{
					const std::string Text = L.Text, Who = L.Speaker;
					const bool bNamed = Text.find("Ember") != std::string::npos;
					Named += bNamed;
					CHECK(Text.find("Ember") == Text.rfind("Ember"), "at most once in a line");
					CHECK(Say(L, "Ember", false).Id == L.Id && Say(L, "Ember", false).Text == Text, "Ember is as recorded first");
					CHECK(Say(L, "Ember", true).Id == std::string(L.Id) + (Who == "WICK" ? "" : "_M"), "a man speaks as a man");
					const Spoken S = Say(L, "Zoe", true);
					CHECK(S.Text.find("Ember") == std::string::npos && (S.Text.find("Zoe") != std::string::npos) == bNamed, "the subtitle has the name");
					CHECK(S.Id == std::string(L.Id) + (Who == "WICK" ? (bNamed ? "_N" : "") : bNamed ? "_MN" : "_M"), "the take without the name");
				}
	CHECK(Named > 5, "somebody says the name");
}

/** Signs, posters and billboards: everything drawn hangs somewhere, and no two drawings overlap on their picture. */
/** Every house can be entered: doors in the walls, room to walk, things that can be reached, and a way in and out for everybody. */
// Keepers, shops, money and characters.
static void TestFolk()
{
	using namespace TTFolk;
	CHECK((Purse(40, -60) == 0 && Purse(9990, 50) == MostMoney && Purse(40, 5) == 45), "money stays between nothing and the most");
	int Cheapest = 1 << 20;
	std::set<int> Sold;
	for (int K = 0; K < TTHouse::Kinds; ++K)
	{
		const TTHouse::Kind Kind = static_cast<TTHouse::Kind>(K);
		for (int Shop = 0; Shop < 202; ++Shop)
			for (const bool bArmed : {false, true})
			{
				const std::vector<Offer> All = OffersOf(Kind, Shop, bArmed, 0, 0u);
				CHECK((!All.empty() && All.size() <= 7), "every counter sells something, and not more than fits on the page");
				for (const Offer& O : All)
				{
					Cheapest = std::min(Cheapest, O.Price);
					const bool bClothes = O.What == Ware::Clothes;
					if (bClothes) Sold.insert(O.Which);
					CHECK((O.Price > 0 && *O.About && (bClothes ? O.Which >= 0 && O.Which < TTWardrobe::ItemCount : *O.Name != 0)), "wares have a price, a name and a use");
					CHECK((bArmed || (O.What != Ware::Rounds && O.What != Ware::Kit && O.What != Ware::Treatment && O.What != Ware::Pills && O.What != Ware::Police)), "nothing of a fight for younger players");
				}
			}
		for (const Offer& O : OffersOf(Kind, 7, true, 0, ~0u)) CHECK((O.What != Ware::Clothes), "nobody buys the same thing twice");
		CHECK((Guests(Kind, 0) >= 1 && Guests(Kind, 1) >= 1), "guests on both floors");
	}
	CHECK((Cheapest <= StartMoney), "the first money is enough for something");
	CHECK(((int)Sold.size() == TTWardrobe::ItemCount), ("all clothes are sold somewhere " + std::to_string(Sold.size())).c_str());
	CHECK((*Useless(Ware::Kit, 1.0, 0.0, 0) && !*Useless(Ware::Kit, 0.5, 0.0, 0) && *Useless(Ware::Torch, 0.0, 1.0, 0) && *Useless(Ware::Police, 0.0, 0.0, 0) && !*Useless(Ware::Police, 0.0, 0.0, 2)), "nobody pays for nothing");
	std::set<Role> Seen;
	for (int N = 0; N < 20; ++N) Seen.insert(RoleOf(N));
	CHECK((Seen.size() == 7 && !Seen.count(Role::Busker) && RoleOf(-3) == RoleOf(17)), "all characters walk by, the musician stays");
	for (int R = 0; R < Roles; ++R)
	{
		const Character& C = CharacterOf(static_cast<Role>(R));
		for (int L = 0; L < Lines; ++L) CHECK((*C.Man[L] && (*C.Woman[L] || C.Look.Who == 2)), "everybody has something to say");
	}
	CHECK((ForVault(39, 4) > ForVault(0, 0) && ForVault(0, 0) > ForMachine), "harder vaults pay more");
}

static void TestBag()
{
	using namespace TTBag;
	int Bag = 0;
	for (int K = 0; K < Goods; ++K)
	{
		const Good G = static_cast<Good>(K);
		CHECK((*SpecOf(G).Name && *SpecOf(G).About && *SpecOf(G).Shape), "every good has a name, a use and a shape");
		for (int N = 0; N < Most; ++N) { CHECK((Fits(Bag, G, Most) && CountOf(Bag, G) == N), "there is room"); Bag = With(Bag, G); }
		CHECK((!Fits(Bag, G, Most) && Fits(Bag, G, MostWithBackpack) && CountOf(Bag, G) == Most), "no more than three, five with the backpack");
		CHECK((!IsOffered(G, true, false) || !Heals(G)), "nothing of a fight in explorer mode");
		CHECK((IsOffered(G, false, false) && (IsOffered(G, false, true) == (G == Good::Kit))), "a match has only kits");
	}
	CHECK((Checked(Bag) == Bag && Checked(-1) == 0 && Checked(0x6) == 0 && Checked(0x555555) == 0x555555 && Checked(0x1000000) == 0), "a damaged number is an empty bag");
	for (int K = 0; K < Goods; ++K) for (int N = 0; N < Most + 2; ++N) Bag = Without(Bag, static_cast<Good>(K));
	CHECK(Bag == 0, "an empty bag stays empty");
	CHECK((RoomFor(true, true) == Most && RoomFor(true, false) == MostWithBackpack), "a match gives everybody the same room");
	const TTWardrobe::Place Where = TTWardrobe::PlaceOf(Backpack);
	CHECK((Where.Slot == TTWardrobe::Back && std::string(TTWardrobe::Choices(Where.Slot)[Where.Choice].Name) == "BACKPACK"), "the backpack is the backpack");

	CHECK((WhatWith(Good::Kit, 60.0, 50.0, 1.0, true, false) == Take::Use && WhatWith(Good::Kit, 10.0, 50.0, 1.0, true, false) == Take::Keep), "who is hurt uses a kit, for a scratch it is kept");
	CHECK((WhatWith(Good::Kit, 10.0, 50.0, 1.0, false, false) == Take::Use && WhatWith(Good::Kit, 0.0, 50.0, 1.0, false, false) == Take::Leave), "a full bag");
	CHECK((WhatWith(Good::Coffee, 0.0, 0.0, 1.0, false, false) == Take::Leave && WhatWith(Good::Coffee, 0.0, 0.0, 1.0, false, true) == Take::Use), "nobody drinks what lies on the ground without need");
	CHECK((WhatWith(Good::Oil, 0.0, 0.0, 0.3, true, true) == Take::Use && WhatWith(Good::Oil, 0.0, 0.0, 0.9, true, true) == Take::Keep && WhatWith(Good::Oil, 0.0, 0.0, 1.0, false, true) == Take::Leave), "oil");
	const int Kit = With(0, Good::Kit), Both = With(Kit, Good::Meal);
	CHECK((ToHeal(Both, 0.0) == -1 && ToHeal(0, 50.0) == -1 && ToHeal(Both, 30.0) == static_cast<int>(Good::Meal) && ToHeal(Both, 60.0) == static_cast<int>(Good::Kit) && ToHeal(Kit, 5.0) == static_cast<int>(Good::Kit)), "the smaller thing when it is enough");

	// The counters say the same as the bag.
	int InBag = 0;
	for (int K = 0; K < TTHouse::Kinds; ++K)
		for (const TTFolk::Offer& O : TTFolk::OffersOf(static_cast<TTHouse::Kind>(K), 3, true, 0, 0u))
			if (const int G = TTFolk::GoodOf(O.What); G >= 0)
			{
				const Spec& S = SpecOf(static_cast<Good>(G));
				InBag |= 1 << G;
				CHECK((std::string(S.Name) == O.Name && std::string(S.About) == O.About && S.Amount == O.Amount), "a ware is the same in the shop and in the bag");
			}
	CHECK(InBag == (1 << Goods) - 1, "every good is sold somewhere");
	// All of them lie around in the houses as well.
	int Lying[2] = {};
	for (int I = 0; I < 40; ++I)
		for (int J = 0; J < 40; ++J)
		{
			TTHouse::House H;
			H.Pick = TTLogic::Hash(I, J, 77);
			H.Floors = 2;
			H.SizeX = H.SizeY = 1700;
			H.bHospital = J % 7 == 0; // medicine lies only there
			H.SignX = H.SignY = 1;
			for (const bool bArmed : {false, true})
				if (const TTHouse::Loot L = TTHouse::LootAt(H, J % 5, I, bArmed, false, 10); L.What == TTHouse::Find::Good) Lying[bArmed] |= 1 << static_cast<int>(L.Which);
		}
	CHECK((Lying[1] == (1 << Goods) - 1 - (1 << static_cast<int>(Good::Kit)) && Lying[0] == (7 << Healing)), ("goods in the houses " + std::to_string(Lying[1]) + " " + std::to_string(Lying[0])).c_str());
}

static void TestErrands()
{
	using namespace TTErrand;
	// Everybody comes once before anybody comes again, and nobody comes while the player is hunted.
	Board B;
	B.Shuffle(5u);
	std::vector<int> Came;
	for (int K = 0; K < 200000 && Came.size() < 60; ++K)
	{
		if (B.Update(0.1, false, 0.0) != Event::None) CHECK((false), "nothing begins while the player is busy");
		if (B.Now != Phase::Quiet || B.Update(0.1, true, 0.0) != Event::Posted) continue;
		Came.push_back((int)B.Which);
		CHECK((B.Win() == Event::None && B.Now == Phase::Posted), "nobody is paid for nothing");
		CHECK((B.Ask() && !B.Ask()), "the question comes once");
		B.Answer(true, 30.0);
		const Event Done = Came.size() % 3 ? B.Win() == Event::Won ? Event::Won : Event::None : B.Leave();
		CHECK((Done == (Came.size() % 3 ? Event::Won : Event::Lost) && B.Now == Phase::Quiet && B.Left >= Gap - 1e-9 && B.Left <= Gap + GapMore + 1e-9), "an end, and then some rest");
	}
	CHECK((Came.size() == 60), "jobs come again and again");
	std::set<int> Two;
	for (size_t K = 0; K < Came.size(); ++K)
	{
		CHECK((!K || Came[K] != Came[K - 1]), "never the same one twice in a row");
		if (K < (size_t)Kinds) Two.insert(Came[K]);
	}
	CHECK(((int)Two.size() == Kinds), "all six come before one comes again");
	Board No;
	No.Shuffle(9u);
	while (No.Update(0.5, true, 0.0) != Event::Posted) {}
	No.Ask();
	CHECK((No.Answer(false, 0.0) == Event::Refused && No.Now == Phase::Posted && No.Ask()), "who says no may come back");
	CHECK((No.Update(AskSeconds + 0.1, true, 0.0) == Event::Refused), "no answer is a no");
	No.Ask();
	CHECK((No.Update(0.1, true, AskReach + 1.0) == Event::Refused), "and so is walking away");
	CHECK((No.Update(0.1, true, TTErrand::Left + 1.0) == Event::Moved && No.Now == Phase::Quiet), "who is far away gives up");
	No = Board();
	No.Shuffle(9u);
	while (No.Update(0.5, true, 0.0) != Event::Posted) {}
	No.Ask();
	No.Answer(true, 10.0);
	CHECK((No.Update(9.0, false, 1.0e6) == Event::None && No.Update(1.1, false, 0.0) == Event::Lost), "the time runs, also while the player is hunted");

	std::vector<TTHouse::House> Town;
	for (int I = 0; I < 14; ++I)
		for (int J = 0; J < 14; ++J)
		{
			TTHouse::House H;
			H.At = TTLogic::Vec2(I * 3000.0 - 19500.0, J * 3000.0 - 19500.0);
			H.SizeX = H.SizeY = 1800.0;
			H.Pick = TTLogic::Hash(I, J, 1337);
			H.Floors = 1 + (I * J) % 30;
			H.bHospital = I == 3 && J == 5;
			H.bStation = I == 5 && J == 3;
			Town.push_back(H);
		}
	const auto Good = [&Town](const Place& P, int Lowest, int Highest) {
		if (P.House < 0) return false;
		const TTHouse::House& H = Town[P.House];
		return P.Level >= Lowest && P.Level <= Highest && P.Level < H.Floors && TTHouse::Contains(H, P.At);
	};
	std::set<int> Machines;
	for (int K = 0; K < 400; ++K)
	{
		const TTLogic::Vec2 From((K * 7919 % 40000) - 20000.0, (K * 104729 % 40000) - 20000.0);
		const uint32_t Dice = 11u + (uint32_t)K * 40503u;
		const Place Parcel = ParcelFor(Town, From, K % 9, Dice), Signal = SignalFor(Town, From, K % 9, Dice);
		CHECK((Good(Parcel, 1, 12) && Good(Signal, 0, 8)), "a parcel goes upstairs, a transmitter is in a house");
		CHECK((ParcelSeconds(From, Parcel) > Travel({-1, 0, From}, Parcel) * 1.1), "there is time for the way");
		const std::vector<Place> Papers = PagesFor(Town, From, Dice), Clocks = BombsFor(Town, From, K % 9, Dice);
		CHECK(((int)Papers.size() == Pages && Papers[0].House != Papers[1].House && Papers[1].House != Papers[2].House && Papers[0].House != Papers[2].House), "three pages in three houses");
		CHECK(((int)Clocks.size() == Bombs), "four bombs");
		Place Before{-1, 0, From};
		for (int N = 0; N < (int)Clocks.size(); ++N)
		{
			CHECK((BombSeconds(Before, Clocks[N], N) > Travel(Before, Clocks[N]) * 1.2 + StillSeconds), "every bomb can be reached");
			Before = Clocks[N];
		}
		const Sight S = SightFor(Town, TTLogic::Vec2(26300.0, 0.0), From, Dice);
		const TTLogic::Vec2 To = S.At - From;
		const double Ahead = std::atan2(To.Y, To.X), Far = To.Length();
		const TTLogic::Vec2 Near = S.At - To * ((S.Half + 500.0) / Far);
		CHECK((InPicture(Near, Ahead, S) && !InPicture(Near, Ahead + 3.1, S)), "a picture shows what the camera looks at");
		CHECK((Strength(To, 0.0) <= Strength(To * 0.5, 0.0) && BarsOf(1.0) == SignalBars && BarsOf(0.0) == 0 && BeepGap(1.0) > 0.1), "louder when nearer");
		// All three words fit one person, any two of them fit two.
		const Party P = PartyFor(Dice);
		const Look& M = P.Looks[P.Machine];
		Machines.insert(P.Machine);
		int All = 0, Pairs[3] = {};
		for (const Look& L : P.Looks)
		{
			const bool bTop = L.Top == M.Top, bHat = L.Hat == M.Hat, bExtra = L.Extra == M.Extra;
			All += bTop && bHat && bExtra;
			Pairs[0] += bTop && bHat;
			Pairs[1] += bHat && bExtra;
			Pairs[2] += bTop && bExtra;
		}
		CHECK((All == 1 && Pairs[0] == 2 && Pairs[1] == 2 && Pairs[2] == 2), "the machine can be found, and only with all three words");
		CHECK((std::set<int>(P.Places, P.Places + Crowd).size() == (size_t)Crowd && std::set<int>(P.Clues, P.Clues + Witnesses).size() == (size_t)Witnesses), "everybody has a place, every witness another word");
	}
	CHECK(((int)Machines.size() == Suspects), "the machine can be anybody");
	for (int K = 0; K < Kinds; ++K)
	{
		const Words& W = WordsOf(static_cast<Kind>(K));
		CHECK((*W.Voice && *W.Name && *W.Question && *W.Ask && *W.Ty && *W.No && W.Pay >= 100 && W.Pay <= 200), "every job has its words and its pay");
	}
	// What was bought for good.
	int Have = 0, Paid = 0;
	for (int K = 0; K < 9; ++K)
		for (const int Which : {TTFolk::Wick, TTFolk::Vest})
		{
			if (TTFolk::StepOf(Have, Which) < TTFolk::UpgradeSteps) Paid += TTFolk::UpgradePrice(TTFolk::StepOf(Have, Which));
			Have = TTFolk::Upgraded(Have, Which);
			CHECK((TTFolk::CheckedUpgrades(Have) == Have), "upgrades can be saved");
		}
	CHECK((TTFolk::StepOf(Have, TTFolk::Wick) == 3 && TTFolk::StepOf(Have, TTFolk::Vest) == 3 && Paid == 3000), "three steps each");
	CHECK((TTFolk::CheckedUpgrades(-1) == 0 && TTFolk::CheckedUpgrades(99) == 0), "nonsense is nothing");
	CHECK((std::fabs(TTStory::BurnSeconds / TTFolk::BurnScale(Have, TTStory::BurnSeconds) - TTStory::BurnSeconds - 1.5) < 1e-9), "one and a half seconds more light");
	TTStory::Torch Plain, Long;
	Long.BurnScale = TTFolk::BurnScale(Have, TTStory::BurnSeconds);
	CHECK((Long.BurnScale < Plain.BurnScale), "the torch burns longer");
}

/** Every way through a conversation: it ends, and nobody says the same twice. Kept: what can be remembered in the end. */
static void Walk(TTTalk::Chat C, int Deep, std::set<unsigned>& Kept, std::set<int>& Heard)
{
	Heard.insert(C.At);
	CHECK((Deep < 12), "a conversation ends");
	if (C.bOver) { Kept.insert(C.Kept); return; }
	const int Many = static_cast<int>(C.Open().size());
	CHECK((Many >= 1 && Many <= TTTalk::MostAnswers), "there is always something to say");
	for (int K = 0; K < Many; ++K)
	{
		TTTalk::Chat Next = C;
		CHECK((Next.Choose(K) && (Next.bOver || !(C.Seen >> Next.At & 1u))), "an answer leads on");
		Walk(Next, Deep + 1, Kept, Heard);
	}
	TTTalk::Chat Same = C;
	CHECK((!Same.Choose(Many) && !Same.Choose(-1) && Same.At == C.At), "no such answer");
}

static void TestTalk()
{
	using namespace TTTalk;
	std::set<std::string> Ids;
	const auto Try = [&Ids](const Talk& T) {
		Chat C;
		C.Begin(T);
		std::set<unsigned> Kept;
		std::set<int> Heard;
		Walk(C, 0, Kept, Heard);
		CHECK((Heard.size() == T.All.size()), "all words can be heard");
		for (const Said& S : T.All)
		{
			CHECK((!S.Text.empty() && S.Text.size() < 135), "short enough to read");
			for (const Answer& A : S.To) CHECK((A.Next >= Bye && A.Next < static_cast<int>(T.All.size()) && std::string(A.Text).size() < 56), "answers fit on the screen");
		}
		return Kept;
	};
	for (int P = 0; P < TTTalk::People; ++P)
	{
		const Cast& C = CastOf(static_cast<Person>(P));
		const std::set<unsigned> Kept = Try(C.With);
		const Person Who = static_cast<Person>(P);
		for (const Said& S : C.With.All) CHECK((Ids.insert(S.Id).second || (Who == Person::Rosa5 && S.Id != C.With.All[0].Id)), "every recording has its own name"); // at the end she says the same in both places
		const unsigned Bit = Who == Person::Coat ? Twelve : Who == Person::Vera ? Forgave : Who == Person::Elder ? Hour : Who == Person::Rosa2 ? Asked : 0u;
		CHECK((Kept == (Bit ? std::set<unsigned>{0u, Bit} : std::set<unsigned>{0u})), "what the player decides is remembered");
	}
	for (int R = 0; R < TTFolk::Roles; ++R)
		if (HasTime(static_cast<TTFolk::Role>(R)))
			for (bool bWoman : {false, true})
			{
				Try(CityTalk(static_cast<TTFolk::Role>(R), bWoman, "Hello", "Hello."));
				Chat C;
				C.Begin(CityTalk(static_cast<TTFolk::Role>(R), bWoman, "Hello", "Hello.", true));
				CHECK((C.Open().size() == 3), "explorers do not ask for the machines");
			}
	CHECK((CheckedKept(-1) == Everything && CheckedKept(99) <= Everything), "nothing unknown is remembered");
	// Everybody has a story: a woman and a man in every role, the keepers, and two officers.
	std::set<int> Told;
	std::set<std::string> Names;
	for (int R = 0; R < TTFolk::Roles; ++R)
		for (bool bWoman : {true, false})
		{
			const TTFolk::Role Is = static_cast<TTFolk::Role>(R);
			const int Story = TTScript::StoryFor(Is, bWoman);
			if (Story < 0) { CHECK((TTFolk::CharacterOf(Is).Woman[0][0] == 0 && bWoman), "only who does not exist has no story"); continue; }
			CHECK((Told.insert(Story).second && std::string(TTScript::StoryOf(Story).Voice) == TTCalls::StreetVoice(Is, bWoman)), "each voice has a story of its own");
			for (bool bExplorer : {false, true})
			{
				const Talk T = CityTalk(Is, bWoman, "Hello", "Hello.", bExplorer, Story);
				CHECK((T.Story == Story && T.Ends == static_cast<int>(T.All.size()) - 1 && T.All[T.Ends].Text == TTScript::StoryOf(Story).Second), "the story ends the conversation about it");
				if (!bExplorer) Try(T);
				Chat C;
				C.Begin(T);
				const std::vector<int> Open = C.Open();
				int Ask = -1;
				for (size_t K = 0; K < Open.size(); ++K) if (std::string(C.Line().To[Open[K]].Text) == TTScript::WhoAreYou) Ask = static_cast<int>(K);
				CHECK((static_cast<int>(Open.size()) <= MostAnswers && Ask >= 0 && C.Choose(Ask) && C.At == T.Ends - 1 && C.Choose(0) && C.At == T.Ends), "who asks twice has heard it");
			}
		}
	for (int K = 0; K < TTHouse::Kinds; ++K) CHECK((Told.insert(TTScript::StoryAt(static_cast<TTHouse::Kind>(K))).second && std::string(TTScript::StoryOf(TTScript::StoryAt(static_cast<TTHouse::Kind>(K))).Voice) == TTFolk::KeeperOf(static_cast<TTHouse::Kind>(K)).Voice), "every keeper has a story");
	for (bool bWoman : {true, false}) { CHECK((Told.insert(TTScript::StoryOnPatrol(bWoman)).second), "and the officers"); Try(PatrolTalk(bWoman)); }
	CHECK((static_cast<int>(Told.size()) == TTScript::Stories && TTScript::Stories < 31), "all stories are told by somebody, and each is a bit");
	for (int K = 0; K < TTScript::Stories; ++K)
	{
		const TTScript::Story& S = TTScript::StoryOf(K);
		CHECK((Names.insert(S.Name).second && std::string(S.First).size() < 110 && std::string(S.Second).size() < 135 && std::string(S.Again).size() < 60 && std::string(S.Asked).size() < 56), "names of their own, and short enough to read");
	}
	for (int K = 0; K < TTScript::Banters; ++K) CHECK((TTScript::BanterOf(K).From != TTScript::BanterOf(K).To && TTScript::BanterOf(K).From < TTCalls::BotVoices && TTScript::BanterOf(K).To < TTCalls::BotVoices), "two different voices talk to each other");
}

static void TestTale()
{
	using namespace TTTale;
	std::vector<TTHouse::House> Town;
	for (int I = 0; I < 14; ++I)
		for (int J = 0; J < 14; ++J)
		{
			TTHouse::House H;
			H.At = TTLogic::Vec2(I * 3000.0 - 19500.0, J * 3000.0 - 19500.0);
			H.SizeX = H.SizeY = 1800.0;
			H.Pick = TTLogic::Hash(I, J, 1337);
			H.Floors = 1 + (I * J) % 30;
			H.bHospital = I == 3 && J == 5;
			Town.push_back(H);
		}
	const TTLogic::Vec2 Gate(26300.0, 0.0);
	const int Home = HomeIn(Town, Gate);
	CHECK((Home >= 0 && Town[Home].Floors > Seventh + 1 && HomeIn({}, Gate) == -1), "there is a house with a seventh floor");
	const Place Room = RoomIn(Town, Home);
	CHECK((Room.Level == 6 && TTHouse::Contains(Town[Home], Room.At)), "the campaign begins on the seventh floor");
	std::set<std::string> Ids, Titles;
	std::set<int> Maps, Met;
	for (int A = 0; A < Acts; ++A)
	{
		const Act& This = ActOf(A);
		CHECK((Maps.insert(This.Map).second && This.Map < TTMap::Count), "every act has a city of its own");
		CHECK((This.All[Scenes - 1].What == Goal::Vault), "every act ends in a vault");
		CHECK((LevelOfAct(A) / 5 == A && LevelOf(A, 0) == A * 5), "an act for each difficulty");
		for (int S = 0; S < Scenes; ++S)
		{
			const Scene& Now = SceneOf(A, S);
			CHECK((Titles.insert(Now.Title).second && std::string(Now.Task).size() < 48), "every scene has its own title");
			if (Now.Who != Person::None) CHECK((Met.insert(static_cast<int>(Now.Who)).second), "everybody has one scene");
			const bool bFight = Now.What == Goal::Beat || Now.What == Goal::Hold;
			CHECK((bFight ? *Now.Crew != 0 : *Now.Crew == 0 || Now.What == Goal::Take || Now.What == Goal::Leave), "who has to be fought, and who gets in the way");
			for (bool bPlain : {false, true})
			{
				const Goal What = GoalFor(Now, bPlain);
				CHECK((!bPlain || (What != Goal::Beat && What != Goal::Hold)), "nobody fights in explorer mode");
				CHECK((*TaskFor(Now, bPlain) != 0), "there is always something to do");
				const std::vector<Place> To = PlacesFor(Town, Home, A, S, bPlain);
				CHECK((To.size() == (What == Goal::Take ? static_cast<size_t>(Now.Count) : What == Goal::Vault || What == Goal::Leave ? 0u : 1u)), "a place for everything");
				for (const Place& P : To) CHECK((P.House >= 0 && P.Level <= Town[P.House].Floors && TTHouse::Contains(Town[P.House], P.At)), "everything is in a house or on its roof");
				if (Now.At == Where::OtherRoof) CHECK((To[0].Level == Town[To[0].House].Floors && To[0].House != Home), "the roof of another house");
				if (Now.At == Where::Town) for (size_t K = 1; K < To.size(); ++K) CHECK((To[K].House != To[K - 1].House), "each in another house");
				const Place Who = PersonIn(Town, Home, A, S);
				CHECK(((Now.Who == Person::None) == (Who.House < 0)), "a place for whoever waits");
				if (Who.House >= 0) CHECK((TTHouse::Contains(Town[Who.House], Who.At)), "in a house or on its roof");
				const double Seconds = SecondsFor(A, S, Room, To, bPlain);
				CHECK(((Seconds > 0.0) == (Now.Seconds > 0.0 && What == Now.What)), "a clock where there is one");
				if (Now.Seconds == 1.0 && Seconds > 0.0)
				{
					double Way = What == Goal::Leave ? TTErrand::Travel(Room, {-1, 0, Room.At}) : 0.0;
					Place At = Room;
					for (const Place& P : To) { Way += TTErrand::Travel(At, P); At = P; }
					CHECK((Seconds > Way * 1.3 + 15.0), "enough time for the way");
				}
				// It can be done, whatever it is about.
				Run R;
				R.Begin(A, S, bPlain, Seconds, 0);
				int Alive = 0, Most = 0, Sent = 0;
				Event End = Event::None;
				for (int K = 0; K < 20000 && !R.bOver; ++K)
				{
					if (R.What() == Goal::Vault) { End = R.End(Event::Done); break; }
					if (R.What() == Goal::Talk) { R.Hear(); End = R.Heard(); break; }
					if (R.What() == Goal::Take && K % 20 == 19) ++R.Got;
					if (Alive && K % 50 == 49) --Alive;
					End = R.Update(0.1, Alive, R.What() != Goal::Leave || K < 40);
					if (End == Event::Send) { ++Alive; ++Sent; }
					Most = std::max(Most, Alive);
				}
				CHECK((R.bOver && End == Event::Done), "every scene can be finished");
				CHECK((Most <= Together(A)), "not too many at once");
				CHECK((What != Goal::Beat || Sent == R.CrewSize()), "all of them come");
				// Whoever does nothing at all runs out of time, where there is a clock.
				Run Idle;
				Idle.Begin(A, S, bPlain, Seconds, 0);
				Event Final = Event::None;
				for (int K = 0; K < 20000 && !Idle.bOver; ++K) Final = Idle.Update(0.1, 1, true);
				CHECK((What == Goal::Hold ? Final == Event::Done || Idle.bMeets : (Final == Event::Failed) == (Seconds > 0.0)), "the clock decides");
				// The star: a way that can be made in time, for the way or for the crew.
				const Extra Star = ExtraOf(A, S, bPlain);
				const double Par = ParFor(A, S, Room, To, bPlain);
				CHECK((!bPlain || Star == Extra::Quick || Star == Extra::Steady), "explorers get no task with weapons");
				if (Star == Extra::Quick)
				{
					double Way = What == Goal::Leave ? TTErrand::Travel(Room, {-1, 0, Room.At}) : 0.0;
					Place At = Room;
					for (const Place& P : To) { Way += TTErrand::Travel(At, P); At = P; }
					CHECK((Par > (What == Goal::Beat || What == Goal::Hold ? 20.0 : Way * 1.2 + 10.0)), "quick can be done");
				}
				CHECK((!TextOf(Star, Par).empty() && TextOf(Star, Par).size() < 42), "the task for the star");
				CHECK((Earned(Star, Run(), 1.0)), "whoever does nothing wrong gets it");
				if (!bPlain && What != Goal::Vault) CHECK((HalfFor(A, S).size() == 1), "somebody speaks in the middle");
				for (const When W : {When::Start, When::Meet, When::End, When::Half})
					for (unsigned Kept = 0; Kept <= TTTalk::Everything; ++Kept)
						for (const TTStory::Line& L : LinesFor(A, S, W, bPlain, Kept))
						{
							Ids.insert(L.Id);
							CHECK((std::string(L.Text).size() > 10 && std::string(L.Text).size() < 150), "radio lines fit under the picture");
						}
				CHECK((!LinesFor(A, S, When::Start, bPlain).empty()), "every scene begins with a word");
				if (Now.Who != Person::None && Now.What != Goal::Talk) CHECK((!LinesFor(A, S, When::Meet, bPlain).empty()), "somebody is announced");
			}
		}
	}
	CHECK((static_cast<int>(Met.size()) == TTTalk::People - 1 && Ids.size() > 80), "everybody of the story appears");
	// Home, after the last vault.
	std::set<std::string> Tasks;
	std::set<int> Things_;
	for (int N = 0; N < Last; ++N)
	{
		const Scene& Now = SceneOf(N / Scenes, N % Scenes);
		if (GoalFor(Now, true) == Now.What) continue;
		CHECK((Tasks.insert(Now.Plain).second && !LookFor(N / Scenes, N % Scenes).empty()), "explorers have a task and words of their own");
		Things_.insert(static_cast<int>(ThingOf(N / Scenes, N % Scenes, true)));
	}
	CHECK((Tasks.size() == 10 && Things_.size() >= 6 && *Things_.rbegin() < ThingKinds), "and other things to find");
	for (unsigned Kept = 0; Kept <= TTTalk::Everything; ++Kept)
	{
		const Person Who = WhoIn(4, 4, Kept);
		const Place Her = PersonIn(Town, Home, 4, 4, Kept);
		CHECK((Who == (Kept & TTTalk::Asked ? Person::Rosa5 : Person::Rosa4) && Her.House == Home), "Rosa waits at the end");
		CHECK((Her.Level == (Kept & TTTalk::Asked ? Town[Home].Floors : Sixth)), "at her table, or on the roof");
		CHECK((CompanyOf(Kept).size() == (Kept & TTTalk::Twelve ? 2u : 1u) && CompanyOf(Kept)[0] == Person::Elder), "and not alone");
		for (int K = 0; K < 2; ++K)
		{
			const Place P = BesideIn(Town, Home, Kept, K);
			CHECK((P.House == Home && P.Level == Her.Level && std::fabs((P.At - Her.At).Length() - 134.0) < 3.0), "right next to her");
		}
		CHECK((std::string(ClockAfter(Kept)) != ClockBefore && LinesFor(4, 4, When::End, false, Kept).size() > TurnsWith), "the clock goes on");
		for (int N = 0; N < Last - 1; ++N) CHECK((WhoIn(N / Scenes, N % Scenes, Kept) == SceneOf(N / Scenes, N % Scenes).Who), "everybody else is where they are");
	}
	CHECK((TTTalk::CastOf(Person::Rosa4).With.All[0].Text != TTTalk::CastOf(Person::Rosa5).With.All[0].Text && TTTalk::CastOf(Person::Rosa4).With.All[3].Id == TTTalk::CastOf(Person::Rosa5).With.All[3].Id), "only the first words are different");
	{
		Run R;
		R.Begin(4, 4, false, 0.0, 0);
		CHECK((R.What() == Goal::Vault && R.Reach() == Event::Meet && R.What() == Goal::Talk && !R.bOver && R.Heard() == Event::Done && R.bOver), "first the vault, then her");
		R.Begin(3, 4, false, 0.0, 0);
		CHECK((R.Reach() == Event::Done && R.bOver), "the other acts end with the vault");
	}
	using Kind = TTWeapons::RobberType;
	for (int A = 0; A < Acts; ++A)
	{
		const std::vector<Kind> Was = TTStory::Crew(A + 1, LevelOfAct(A)), Is = VaultCrewOf(A, Was);
		CHECK((Was.size() == Is.size() && std::count(Was.begin(), Was.end(), Kind::Boss) > 0), "a guard in every vault");
		CHECK(((std::count(Is.begin(), Is.end(), Kind::Boss) > 0) == (A < Acts - 1)), "but not in the last one of the campaign");
		CHECK(((GateHeld(A) > 1.0) == (A == Acts - 1)), "there it holds the gate");
		CHECK((IsUnsaid(TTStory::Moment::Guard, A) == (A == Acts - 1) && IsUnsaid(TTStory::Moment::Enter, A) == (A == 3) && !IsUnsaid(TTStory::Moment::GateCloses, A)), "what is not said again");
	}
	CHECK((TruthTold < Last && SceneOf(TruthTold / Scenes, TruthTold % Scenes).Who == Person::Vera && std::string(TapeVoice(false)) != TapeVoice(true) && std::string(TapesTitle(false)).find("ROSA") == std::string::npos), "nobody knows the voice before the truth");
	CHECK((CrewOf(4, 3, 0).size() == CrewOf(4, 3, TTTalk::Twelve).size() + 2 && CrewOf(0, 1, TTTalk::Twelve).size() == 2), "whoever was let go helps");
	CHECK((std::string(LinesFor(4, 4, When::End, false, 0)[0].Id) != LinesFor(4, 4, When::End, false, TTTalk::Hour)[0].Id), "two endings");
	// What is said in the middle is said once, and at the right time.
	{
		Run R;
		R.Begin(2, 0, false, 0.0, 0);
		int Halves = 0;
		for (int K = 0; K < 400 && !R.bOver; ++K)
		{
			if (K % 100 == 99) ++R.Got;
			if (R.Update(0.1, 0, true) != Event::Half) continue;
			++Halves;
			CHECK((R.Got == 2), "after two of three pages");
		}
		CHECK((Halves == 1 && R.bOver && R.Sent == 3 && std::fabs(R.Took - 30.0) < 0.3), "once, and they come to stop the player");
		R.Begin(2, 0, true, 0.0, 0);
		for (int K = 0; K < 100; ++K) CHECK((R.Update(0.1, 0, true) != Event::Send), "nobody comes in explorer mode");
		R.Hurt = 0.4; R.Shots = 1; R.Falls = 1; R.Took = 50.0;
		for (const Extra E : {Extra::Whole, Extra::Quick, Extra::Quiet, Extra::Steady}) CHECK((!Earned(E, R, 49.0)), "a star can be missed");
	}
	for (int A = 0; A < Acts; ++A)
	{
		CHECK((RecapFor(A).size() == (A ? 1u : 0u)), "what happened before");
		for (int K = 0; K < TapesInAct; ++K)
		{
			const Place P = TapeIn(Town, Home, A, K);
			CHECK((P.House == Home && P.Level > 0 && P.Level <= Town[Home].Floors && TTHouse::Contains(Town[Home], P.At)), "the tapes are in the house with the room");
			for (int S = 0; S < Scenes; ++S) for (const Place& Q : PlacesFor(Town, Home, A, S)) CHECK((Q.House != P.House || Q.Level != P.Level || (Q.At - P.At).Length() > 100.0), "not where something else is");
		}
		CHECK((TapeIn(Town, Home, A, 0).Level != TapeIn(Town, Home, A, 1).Level), "on two floors");
	}
	for (int N = 0; N < Tapes; ++N) CHECK((Ids.insert(TapeOf(N).Id).second && std::string(TapeOf(N).Text).size() < 150), "every tape is another one, and fits under the picture");
	for (int N = 0; N < Choices; ++N)
	{
		const Choice& C = ChoiceOf(N);
		const Person Who = SceneOf(C.Scene / Scenes, C.Scene % Scenes).Who;
		unsigned Bits = 0;
		CHECK((Who != Person::None), "somebody asked");
		if (Who != Person::None) for (const TTTalk::Said& Said : TTTalk::CastOf(Who).With.All) for (const TTTalk::Answer& Answer : Said.To) Bits |= Answer.Keeps;
		CHECK((Bits == C.Bit), "what is written down was decided in this scene");
	}
	CHECK((SeenBy(0, 0) == 0 && SeenBy(7, 0) == 0xE0 && SeenBy(0, 1) == 0x1F && SeenBy(6, 1) == 0x7F && CheckedSeen(-1) == (1 << Last) - 1), "what was seen before it was counted");
	CHECK((IsPast(0x3, 0, 0) && !IsPast(0x3, 0, 1) && IsPast(0, 1, 4) && !IsPast(0x1F, 0, 4)), "past or not");
	CHECK((SceneOf(LastRoof / Scenes, LastRoof % Scenes).Who == Person::Elder && SceneOf(4, 3).Crew[0] == 'B'), "the last roof has a guard");
	CHECK((Rewinds_(0, 0.5) && !Rewinds_(1, 0.5) && Rewinds_(1, 0.2) && !Rewinds_(2, 0.1) && !Rewinds_(0, 0.0) && !Rewinds_(0, 0.9)), "it goes back twice");
	CHECK((CheckedScene(-3) == 0 && CheckedScene(24) == 24 && CheckedScene(25) == 0 && CheckedDone(255) == 31), "a saved game can be read");
}

static void TestHouses()
{
	using namespace TTHouse;
	std::vector<House> All;
	TTMaze::Rng Rng(99);
	for (int I = 0; I < 16; ++I)
		for (int J = 0; J < 16; ++J)
		{
			House H;
			H.At = Vec2(I * 1900.0 - 9000.0, J * 1900.0);
			H.SizeX = 1560.0 + 240.0 * Rng.Unit();
			H.SizeY = 1560.0 + 240.0 * Rng.Unit();
			H.SignX = I % 2 ? 1 : -1;
			H.SignY = J % 2 ? 1 : -1;
			H.Pick = TTLogic::Hash(I, J, 1337);
			H.Floors = 2 + Rng.Range(41);
			H.Style = (I + J) % 4;
			All.push_back(H);
		}
	House Hospital, Station;
	Hospital.SizeX = 3000; Hospital.SizeY = 2600; Hospital.SignX = 1; Hospital.SignY = 0; Hospital.Pick = 5; Hospital.bHospital = true; Hospital.Floors = 7; Hospital.At = Vec2(0, -9000);
	Station.SizeX = 3200; Station.SizeY = 3000; Station.SignX = -1; Station.SignY = 0; Station.Pick = 6; Station.bStation = true; Station.Floors = 4; Station.At = Vec2(0, 40000);
	All.push_back(Hospital);
	All.push_back(Station);
	const size_t Halls = All.size(); // the halls of all maps: one house in the place of four
	for (int K = 0; K < TTMap::Count; ++K)
	{
		TTMap::Use(K);
		for (int I = 0; I < TTLogic::Blocks; ++I)
			for (int J = 0; J < TTLogic::Blocks; ++J)
				if (TTMap::BlockAt(I, J) == 'B') All.push_back(HallOf(I, J));
	}
	TTMap::Use(0);
	CHECK((All.size() > Halls + 15), "halls");

	std::set<int> SeenKinds, SeenThings;
	int Places = 0, Full = 0, Pieces = 0, FloorCount = 0, UpperPieces = 0;
	double Longest = 0.0, TopWay = 0.0;
	int RoofPieces[Roofs] = {}, Leaps = 0, Ins = 0, Blind = 0, FrontCount = 0;
	std::mutex Notes; // the numbers of all houses together
	auto Test = [&](const House& H)
	{
		{ const std::lock_guard<std::mutex> Lock(Notes); SeenKinds.insert(static_cast<int>(KindOf(H))); }
		int Places1 = 0, Full1 = 0, FloorCount1 = 0, UpperPieces1 = 0, Roofs1[Roofs] = {}, Leaps1 = 0, Back1 = 0, Blind1 = 0, Fronts1 = 0;
		double Longest1 = 0.0, TopWay1 = 0.0;
		const std::vector<Door> Open = Doors(H);
		CHECK((Open.size() == (H.SignY ? 2u : 1u)), "doors");
		Room Floor(H);
		const std::vector<Piece>& Inside = Floor.Inside;
		const std::vector<Box>& Solids = Floor.Blocks;
		const std::vector<Box> Around4 = Walls(H, 0.0, Wall, Storey);
		CHECK((Inside.size() >= 6 && Inside.size() < (H.SizeX > 3000.0 ? 80u : 60u)), ("furniture " + std::to_string(Inside.size())).c_str());
		for (size_t A = 0; A < Solids.size(); ++A)
		{
			const Box& B = Solids[A];
			CHECK((B.X0 >= H.At.X - H.SizeX * 0.5 + Wall && B.X1 <= H.At.X + H.SizeX * 0.5 - Wall && B.Y0 >= H.At.Y - H.SizeY * 0.5 + Wall && B.Y1 <= H.At.Y + H.SizeY * 0.5 - Wall), "furniture stands in the room");
			for (size_t C = A + 1; C < Solids.size(); ++C) CHECK((B.X0 >= Solids[C].X1 || B.X1 <= Solids[C].X0 || B.Y0 >= Solids[C].Y1 || B.Y1 <= Solids[C].Y0), "furniture overlaps");
		}
		// The walls close the house, but for the doors.
		auto Solid = [&](const Vec2& P, double R)
		{
			for (const Box& B : Around4) if (B.Z0 < 180 && P.X > B.X0 - R && P.X < B.X1 + R && P.Y > B.Y0 - R && P.Y < B.Y1 + R) return true;
			for (const Box& B : Solids) if (P.X > B.X0 - R && P.X < B.X1 + R && P.Y > B.Y0 - R && P.Y < B.Y1 + R) return true;
			return false;
		};
		for (const Door& D : Open)
		{
			CHECK((!Solid(D.At - D.Out * (Wall * 0.5), Body) && !Solid(D.Inside(), Body) && !Solid(D.Outside(), Body)), "a door is open");
			CHECK((Contains(H, D.Inside()) && !Contains(H, D.Outside())), "sides of a door");
			// It stays open as long as it is between the player and the camera, and only then.
			const Vec2 Beside(-D.Out.Y * 200.0, D.Out.X * 200.0), In = D.At - D.Out * 330.0, Eye = D.At + D.Out * 60.0;
			CHECK((Between(D, In, Eye) && Between(D, Eye, In) && Between(D, In, D.At - D.Out * 20.0) && !Between(D, In, D.At - D.Out * 90.0)), "a door between the player and the camera");
			// The eye comes to the side of the wall where the player is, and stays where it is when nothing is between.
			const double In1 = EyeShare(H, In, In + D.Out * 380.0), Out1 = EyeShare(H, D.At + D.Out * 150.0, D.At - D.Out * 230.0);
			CHECK((Near(In1 * 380.0, 330.0 - Wall - 20.0, 1e-6) && Near(Out1 * 380.0, 130.0, 1e-6)), "the eye stays on the side of the player");
			CHECK((Near(EyeShare(H, D.At - D.Out * 40.0, D.At + D.Out * 340.0) * 380.0, 110.0, 1e-6) && EyeShare(H, D.Outside(), D.Outside() + D.Out * 380.0) == 1.0 &&
				EyeShare(H, D.At - D.Out * 440.0, D.At - D.Out * 60.0) == 1.0), "not too close, and not without a wall");
			CHECK((!Between(D, In + Beside, Eye + Beside) && !Between(D, D.At + D.Out * 200.0, D.At + D.Out * 580.0)), "a door beside the player and the camera");
		}
		for (const Door& D : Open) CHECK((Floor.Steps(D.Inside(), Open[0].Inside()) >= 0), "one door leads to the other");
		// The floors above: everything stands in the room and beside the openings, and somebody gets up to every place there and down again.
		Home Whole(H);
		const std::string Name = "house " + std::to_string(&H - &All[0]) + ", " + std::to_string(H.Floors) + " floors";
		const int Low = LowFloors(H.Floors);
		CHECK((Whole.Floors() == H.Floors && (int)Whole.Flights.size() == H.Floors && Low <= H.Floors && (Low == H.Floors) == (H.Floors <= 18) && (Low == H.Floors || Low % 2 == 0)), Name.c_str());
		CHECK((Inside[0].What == Thing::Stairs && Floor.Steps(Open[0].Inside(), Whole.Flights[0].Foot()) > 0 && Floor.Steps(Open[0].Inside(), KeeperAt(H).Front) > 0), "the stairs and the counter can be reached");
		// Everything solid of a floor: its walls, what is below it, the furniture and the sides of the flight that leads on. The last one is the roof.
		std::vector<std::vector<Box>> Built(H.Floors + 1);
		for (int L = 0; L <= H.Floors; ++L)
		{
			const bool bRoof = L == H.Floors;
			const House Part = PartOf(H, L);
			const double X0 = Part.At.X - Part.SizeX * 0.5 + Wall, X1 = Part.At.X + Part.SizeX * 0.5 - Wall, Y0 = Part.At.Y - Part.SizeY * 0.5 + Wall, Y1 = Part.At.Y + Part.SizeY * 0.5 - Wall;
			auto Build = [&](const Box& B, double Lift) { Box Q = B; Q.Z0 += Lift; Q.Z1 += Lift; Built[L].push_back(Q); };
			const std::vector<Box> Closed = Walls(Part, 0.0, Wall, Storey, L == 0);
			CHECK((L == 0 || Closed.size() == 4), "no doors upstairs");
			for (const Box& B : bRoof ? Rim(Part) : Closed) Build(B, L * Storey);
			if (bRoof) for (const Box& B : Hut(H)) Build(B, L * Storey);
			Room& R = Whole.On(L);
			FloorCount1 += 1;
			UpperPieces1 += L > 1 && !bRoof ? (int)R.Inside.size() : 0;
			CHECK(((int)R.Lie.size() == (L ? SpotsUp : Spots)), ("places on floor " + std::to_string(L) + " of " + Name).c_str());
			if (bRoof) Roofs1[static_cast<int>(RoofOf(H))] += (int)R.Inside.size();
			CHECK((R.Inside.size() >= (bRoof ? 2u : L ? 8u : 6u)), ("floor " + std::to_string(L) + " is furnished, " + Name + ": " + std::to_string(R.Inside.size())).c_str());
			if (L)
			{
				const std::vector<Box> Slab = Slabs(H, L), Under = Slabs(H, L, Wall, true);
				double Area = 0.0;
				for (const Box& B : Slab) { Area += (B.X1 - B.X0) * (B.Y1 - B.Y0); Build(B, (L - 1) * Storey); }
				CHECK((Near(Area, (X1 - X0) * (Y1 - Y0) - 160.0 * 560.0, 1.0)), "one opening in every floor");
				Area = 0.0;
				for (const Box& B : Under) Area += (B.X1 - B.X0) * (B.Y1 - B.Y0);
				const House Below = PartOf(H, L - 1);
				CHECK((Near(Area, (Below.SizeX - 2 * Wall) * (Below.SizeY - 2 * Wall) - 160.0 * 560.0, 1.0)), "and in every ceiling");
			}
			for (size_t A = 0; A < R.Inside.size(); ++A)
			{
				const Box& B = R.Blocks[A];
				CHECK((B.X0 >= X0 && B.X1 <= X1 && B.Y0 >= Y0 && B.Y1 <= Y1), ("furniture stands in the room, floor " + std::to_string(L) + " of " + Name).c_str());
				CHECK(((R.Inside[A].What == Thing::Stairs) == (A < (L && !bRoof ? 2u : 1u))), "the stairs come first");
				if (Box Board; bRoof && A && BoardOn(H, Board)) CHECK((B.X0 > Board.X1 || B.X1 < Board.X0 || B.Y0 > Board.Y1 || B.Y1 < Board.Y0), "nothing stands in the billboard");
				if (bRoof && A) for (const Box& O : Hut(H)) CHECK((B.X0 > O.X1 || B.X1 < O.X0 || B.Y0 > O.Y1 || B.Y1 < O.Y0), "nothing stands in the house over the stairs");
				CHECK((bRoof || R.Inside[A].What <= Thing::Stairs), "machinery stands on the roof");
				for (size_t C = A + 1; C < R.Inside.size(); ++C) { const Box& O = R.Blocks[C]; CHECK((B.X0 > O.X1 - 1e-6 || B.X1 < O.X0 + 1e-6 || B.Y0 > O.Y1 - 1e-6 || B.Y1 < O.Y0 + 1e-6), "furniture overlaps"); }
				if (R.Inside[A].What != Thing::Stairs) Build(B, L * Storey);
			}
			if (!bRoof)
			{
				const Flight& F = Whole.Flights[L];
				CHECK((F.From == L && Near(F.Rise(F.Foot()), 0, 1e-9) && Near(F.Rise(F.Top()), Storey, 1e-9) && Near(F.Rise(F.At), Storey * 0.5, 1e-9) && F.On(F.At) && !F.On(F.Foot()) && !F.On(F.Top())), "a flight of stairs");
				CHECK((Near(Whole.Floor(F.At, (L + 0.5) * Storey), (L + 0.5) * Storey, 1e-9) && Near(Whole.Floor(F.Foot(), L * Storey), L * Storey, 1e-9) && Near(Whole.Floor(F.Top(), (L + 1) * Storey), (L + 1) * Storey, 1e-9)), "heights on the stairs");
				int Beside = 0, Round = 0;
				for (const Box& B : F.Rails())
				{
					Build(B, L * Storey);
					// Beside every step there is a handrail as high as a hip, and round the opening upstairs a railing.
					const double Step = F.Rise(Vec2((B.X0 + B.X1) * 0.5, (B.Y0 + B.Y1) * 0.5));
					if (B.Z0 >= Storey) { ++Round; CHECK(Near(B.Z1 - B.Z0, Flight::RailHigh, 1e-9), "a railing upstairs"); }
					else if (B.Z1 != 260.0) { ++Beside; CHECK(Near(B.Z1 - Step, Flight::RailHigh, 1.0), "a handrail beside the steps"); }
				}
				CHECK((Beside == 20 && Round == 3), "handrails on both sides, a railing on three");
				// Who comes up stands beside the foot of the next flight.
				if (L) CHECK(((F.Foot() - Whole.Flights[L - 1].Top()).Length() < 480.0 && R.Steps(Whole.Flights[L - 1].Top(), F.Foot()) >= 0), "from one flight to the next");
			}
			for (const Vec2& P : R.Lie) CHECK((R.Steps(L ? Whole.Flights[L - 1].Top() : Whole.Flights[0].Foot(), P) >= 0), "a thing upstairs can be reached");
		}
		// The front hides all of it: closed walls up to the roof, and a roof without a hole but for the part that goes on.
		{
			const std::vector<Box> Front = Shell(H, 18.0), Tip = Low < H.Floors ? Shell(H, 18.0, true) : std::vector<Box>();
			double Area = 0.0;
			for (const std::vector<Box>* Part : {&Front, &Tip})
				for (size_t K = 0; K < Part->size(); ++K)
				{
					const Box& B = (*Part)[K];
					CHECK((B.X1 > B.X0 && B.Y1 > B.Y0 && B.Z1 > B.Z0 && B.Z1 <= H.Floors * Storey + 1e-6 && B.Z0 >= Storey - 1e-6), "the front");
					if (K >= 4) Area += (B.X1 - B.X0) * (B.Y1 - B.Y0);
				}
			// The step of a tower and its top have the size of the whole house together.
			CHECK((Near(Area, (H.SizeX - 36.0) * (H.SizeY - 36.0) - 160.0 * 560.0, 1.0) && Near(Front[0].Z1, Low * Storey, 1e-6)), "the roofs, with one opening for the stairs");
		}
		// Heights as for a body: what ends below the knee or begins over the head does not stop anybody.
		auto Hits = [&](const Vec2& P, double Z)
		{
			const double R = Body - 8.0;
			const int At = Whole.LevelAt(Z);
			for (int L = std::max(0, At - 1); L <= std::min(H.Floors, At + 1); ++L)
				for (const Box& B : Built[L]) if (B.Z1 > Z + 45.0 && B.Z0 < Z + 170.0 && P.X > B.X0 - R && P.X < B.X1 + R && P.Y > B.Y0 - R && P.Y < B.Y1 + R) return true;
			return false;
		};
		auto Climb = [&](Vec2 P, double Z, const Vec2& Goal, double GoalZ)
		{
			const int Most = 1500 + static_cast<int>(std::fabs(GoalZ - Z) / Storey * 500.0);
			for (int Step = 0; Step < Most; ++Step)
			{
				if ((P - Goal).Length() < 45.0 && std::fabs(Z - GoalZ) < 60.0) return true;
				const Vec2 Q = P + (Whole.Next(P, Z, Goal, GoalZ) - P).Normal() * 6.0, QX(Q.X, P.Y), QY(P.X, Q.Y);
				const Vec2 N = !Hits(Q, Z) ? Q : !Hits(QX, Z) ? QX : !Hits(QY, Z) ? QY : P;
				TopWay1 = std::max(TopWay1, (double)Step * 6.0);
				P = N;
				Z = Contains(H, P) ? Whole.Floor(P, Z) : 0.0;
			}
			return false;
		};
		const Vec2 Street = H.At + Vec2(H.SignX * (H.SizeX * 0.5 + 300.0), -H.SizeY * 0.3);
		const Vec2 Highest = Whole.On(H.Floors).Lie[0];
		CHECK((Climb(Street, 0, Highest, H.Floors * Storey)), ("from the street to the roof, " + Name).c_str());
		CHECK((Climb(Highest, H.Floors * Storey, Street, 0)), ("from the roof to the street, " + Name).c_str());
		for (int L = 1; L <= H.Floors; ++L)
		{
			const Flight& F = Whole.Flights[L - 1];
			const Room &Up = Whole.On(L), &Down = Whole.On(L - 1);
			for (size_t K = 0; K < Up.Lie.size(); ++K)
			{
				const Vec2 A = Up.Lie[K], B = Down.Lie[K];
				CHECK((!Hits(A, L * Storey)), ("nothing stands where things lie, floor " + std::to_string(L) + " of " + Name).c_str());
				CHECK((Climb(B, (L - 1) * Storey, A, L * Storey)), ("up to floor " + std::to_string(L) + " of " + Name).c_str());
				CHECK((Climb(A, L * Storey, B, (L - 1) * Storey)), ("down from floor " + std::to_string(L) + " of " + Name).c_str());
			}
			CHECK((Climb(Up.Lie[0], L * Storey, F.At, (L - 0.5) * Storey) && Climb(Down.Lie[0], (L - 1) * Storey, F.At, (L - 0.5) * Storey)), ("to somebody on the stairs to floor " + std::to_string(L) + " of " + Name).c_str());
		}
		// Every place has its number, and something lies on the last floor.
		CHECK((SpotsIn(H) == Spots + SpotsUp * H.Floors && LevelOfSpot(SpotsIn(H) - 1) == H.Floors && LevelOfSpot(FirstSpot(H.Floors - 1)) == H.Floors - 1 && LevelOfSpot(FirstSpot(1) - 1) == 0), "the numbers of the places");
		for (int K = FirstSpot(H.Floors > 2 ? H.Floors - 1 : H.Floors); K < SpotsIn(H); ++K)
			CHECK((LootAt(H, K, 3, true, false, 39).What != Find::Nothing && LootAt(H, K, 4, false, false, 0).What != Find::Nothing && LootAt(H, K, 5, true, true, 20).What != Find::Nothing), "something lies on the last floor and on the roof");
		// Who moves towards a window from right before it jumps through it, on every floor and on all sides, and lands on the other side in the open.
		for (int L = 0; L < H.Floors; ++L)
		{
			const House Part = PartOf(H, L);
			int Ways[4] = {0, 0, 0, 0};
			for (int Side = 0; Side < 2; ++Side) for (int Sign = -1; Sign <= 1; Sign += 2)
			{
				const Vec2 Out = Side ? Vec2(0, Sign) : Vec2(Sign, 0);
				const double Face = (Side ? Part.SizeY : Part.SizeX) * 0.5, Wide = (Side ? Part.SizeX : Part.SizeY) * 0.5;
				const Glass G = GlassOf(H, L, Side);
				for (double Along = -Wide + 80.0; Along < Wide - 80.0; Along += 60.0) for (double Back : {45.0, 125.0, 150.0})
				{
					const Vec2 P = H.At + Out * (Face - Wall - Back) + (Side ? Vec2(Along, 0) : Vec2(0, Along));
					const Leap J = Whole.LeapAt(P, L * Storey, Out);
					CHECK((!Whole.LeapAt(P, L * Storey, Out * -1.0).bGo || Back > 1000.0), "nobody jumps through a window behind them");
					Vec2 Eye;
					double Up = 0.0;
					if (Whole.LeanAt(P, L * Storey, Out, Eye, Up)) CHECK((L > 0 && !Contains(Part, Eye) && PaneAt(H, L, Side, Side ? Eye.X - H.At.X : Eye.Y - H.At.Y, Up - L * Storey) >= 0), "who leans out looks through the window");
					if (!J.bGo) continue;
					Ways[Side * 2 + (Sign + 1) / 2] += 1;
					++Leaps1;
					const double Put = Side ? J.To.X - H.At.X : J.To.Y - H.At.Y;
					CHECK((Back < 140.0 && J.bOut && J.Level == L && J.Side == Side && J.Sign == Sign && !Contains(Part, J.To) && (J.To - J.From).Length() < 330.0), "a jump out of a window");
					CHECK((PaneAt(H, L, Side, Put, G.Z0 + 40.0) == J.Pane && PaneAt(H, L, Side, Put - 38.0, G.Z0 + 40.0) == J.Pane && PaneAt(H, L, Side, Put + 38.0, G.Z0 + 40.0) == J.Pane), "a body fits through the window");
					CHECK((J.At(0.0).X == P.X && J.At(0.0).Y == P.Y && Near(J.Up(0.0), L * Storey, 1e-9) && (J.At(1.0) - J.To).Length() < 1e-9 && Near(J.Up(1.0), L * Storey + G.Z0 + 6.0, 1e-9)), "from the floor over the sill");
					for (double T = 0.0; T <= 1.0; T += 0.05) if (const double N = (J.At(T) - H.At).Dot(Out); N > Face - Wall - 10.0) CHECK((J.Up(T) > L * Storey + G.Z0 * 0.8), "not through the wall below it");
					// And back in where one can stand outside.
					if (L == 0 || (L == Low && Low < H.Floors))
					{
						const Leap In = Whole.LeapAt(J.To, L * Storey, Out * -1.0);
						if (In.bGo) { ++Back1; CHECK((!In.bOut && Contains(Part, In.To) && In.Pane == J.Pane && !Hits(In.To, L * Storey)), "a jump in through a window"); }
					}
				}
			}
			for (int K = 0; K < 4; ++K) Blind1 += !Ways[K];
			Fronts1 += 4;
			CHECK((Ways[0] + Ways[1] + Ways[2] + Ways[3] > 6), ("a way out of the windows of floor " + std::to_string(L) + " of " + Name + ": " + std::to_string(Ways[0]) + " " + std::to_string(Ways[1]) + " " + std::to_string(Ways[2]) + " " + std::to_string(Ways[3])).c_str());
		}
		// At the edge of the roof one looks down over the low wall, and not in the middle.
		{
			const House Part = PartOf(H, H.Floors);
			Vec2 Eye;
			double Up = 0.0;
			const Vec2 Edge = H.At + Vec2(H.SignX ? H.SignX * (Part.SizeX * 0.5 - 70.0) : 0.0, H.SignX ? 0.0 : H.SignY * (Part.SizeY * 0.5 - 70.0)), Out = H.SignX ? Vec2(H.SignX, 0) : Vec2(0, H.SignY);
			CHECK((Whole.LeanAt(Edge, H.Floors * Storey, Out, Eye, Up) && !Contains(Part, Eye) && Near(Up, H.Floors * Storey + 150.0, 1e-9) && !Whole.LeanAt(Edge, H.Floors * Storey, Out * -1.0, Eye, Up) && !Whole.LeanAt(H.At, H.Floors * Storey, Out, Eye, Up)), "leaning over the edge of the roof");
			CHECK((!Whole.LeapAt(Edge, H.Floors * Storey, Out).bGo), "there are no windows on the roof");
			if (Low < H.Floors)
			{
				const Vec2 Step = H.At + Vec2(H.SignX * (H.SizeX * 0.5 - 60.0), 0); // the stairs are on the other side
				CHECK((Whole.OnStep(Step, H.Floors * Storey) && Near(Whole.Floor(Step, (H.Floors - 2) * Storey), Low * Storey, 1e-9) && !Whole.OnStep(Step, 0) && Near(Whole.Floor(Step, Storey), Storey, 1e-9)), "beside the upper part of a tower is the roof of the lower one");
			}
		}
		const std::vector<Vec2>& Lie = Floor.Lie;
		CHECK(((int)Lie.size() == Spots), ("places for things " + std::to_string(Lie.size())).c_str());
		for (const Vec2& P : Lie) CHECK((!Solid(P, 40.0) && Floor.Steps(Open[0].Inside(), P) > 0), "a thing can be reached");
		for (int S = 0; S < Spots; ++S)
			for (int Round = 0; Round < 3; ++Round)
			{
				++Places1;
				Full1 += LootAt(H, S, Round, true, false, TTStory::NormalLevel).What != Find::Nothing;
				CHECK((LootAt(H, S, Round, false, false, 0).What == Find::Nothing || LootAt(H, S, Round, false, false, 0).What == Find::Clothes || LootAt(H, S, Round, false, false, 0).What == Find::Cash || (LootAt(H, S, Round, false, false, 0).What == Find::Good && TTBag::IsOffered(LootAt(H, S, Round, false, false, 0).Which, true, false))), "explorer mode: only clothes, money and what is good for the way");
				CHECK((LootAt(H, S, Round, true, true, 0).What != Find::Cash && LootAt(H, S, Round, true, true, 0).What != Find::Good), "no money and no wares in a battle royale");
			}

		// Somebody walks from the street to a thing and back out to the other side, by the rules for everybody.
		auto Walk = [&](Vec2 P, const Vec2& Goal)
		{
			double Way = 0.0;
			for (int Step = 0; Step < 1400; ++Step)
			{
				if ((P - Goal).Length() < 45.0) return Way;
				const Vec2 Next = Floor.Next(P, Goal);
				Vec2 Q = P + (Next - P).Normal() * 6.0;
				// Slides along what is in the way, as the capsule does.
				if (Solid(Q, Body - 8.0)) { const Vec2 A(Q.X, P.Y), B(P.X, Q.Y); Q = !Solid(A, Body - 8.0) ? A : !Solid(B, Body - 8.0) ? B : P; }
				Way += (Q - P).Length();
				P = Q;
			}
			return -1.0;
		};
		for (int K = 0; K < Spots; ++K)
		{
			const Vec2 From = H.At + Vec2(H.SignX * (H.SizeX * 0.5 + 300.0 + 100.0 * K), (K - 1) * H.SizeY * 0.6);
			const double In = Walk(From, Lie[K]), Back = Walk(Lie[K], From);
			CHECK((In > 0), ("the way in, house " + std::to_string(&H - &All[0]) + " place " + std::to_string(K)).c_str());
			CHECK((Back > 0), ("the way out, house " + std::to_string(&H - &All[0]) + " place " + std::to_string(K)).c_str());
			Longest1 = std::max(Longest1, std::max(In, Back));
		}
		const std::lock_guard<std::mutex> Lock(Notes);
		for (const Piece& P : Inside) SeenThings.insert(static_cast<int>(P.What));
		for (const Piece& P : Whole.On(H.Floors).Inside) SeenThings.insert(static_cast<int>(P.What));
		for (int K = 0; K < Roofs; ++K) RoofPieces[K] += Roofs1[K];
		Leaps += Leaps1; Ins += Back1; Blind += Blind1; FrontCount += Fronts1;
		Pieces += (int)Inside.size();
		Places += Places1; Full += Full1; FloorCount += FloorCount1; UpperPieces += UpperPieces1;
		Longest = std::max(Longest, Longest1); TopWay = std::max(TopWay, TopWay1);
	};
	InTurns(All.size(), [&](size_t N) { Test(All[N]); });
	// Whoever goes round the four houses of a block arrives, also in the gap between two of them and at somebody who leans on a wall.
	int Walks = 0, Lost = 0;
	std::string Where;
	for (int Block = 0; Block < 48; ++Block)
	{
		std::vector<House> Four(4);
		for (int K = 0; K < 4; ++K)
		{
			Four[K].At = Vec2(K % 2 ? 950.0 : -950.0, K / 2 ? 950.0 : -950.0);
			Four[K].SizeX = 1560.0 + 240.0 * Rng.Unit();
			Four[K].SizeY = 1560.0 + 240.0 * Rng.Unit();
		}
		const Yard Ways(Four);
		auto Inside = [&](const Vec2& P, double More) { return std::any_of(Four.begin(), Four.end(), [&](const House& H) { return Contains(H, P, More); }); };
		auto Beside = [&](const House& H, double More)
		{
			const int Side = Rng.Range(4);
			const double S = Side % 2 ? 1.0 : -1.0, U = Rng.Unit() - 0.5;
			return H.At + (Side < 2 ? Vec2(S * (H.SizeX * 0.5 + More), U * H.SizeY) : Vec2(U * H.SizeX, S * (H.SizeY * 0.5 + More)));
		};
		for (int K = 0; K < 64; ++K)
		{
			Vec2 P = Beside(Four[K % 4], 35.0 + 200.0 * Rng.Unit());
			const Vec2 From = P, Goal = Beside(Four[K / 4 % 4], K / 16 % 2 ? 35.0 : 35.0 + 200.0 * Rng.Unit());
			if (Inside(P, 34.0) || Inside(Goal, 34.0)) continue;
			++Walks;
			int Step = 0;
			for (; Step < 1500 && (P - Goal).Length() > 20.0; ++Step)
			{
				const Vec2 Q = P + (Ways.Way(P, Goal).Next - P).Normal() * 6.0, QX(Q.X, P.Y), QY(P.X, Q.Y);
				P = !Inside(Q, 34.0) ? Q : !Inside(QX, 34.0) ? QX : !Inside(QY, 34.0) ? QY : P;
			}
			if (Step < 1500) continue;
			++Lost;
			Where += " (" + std::to_string(From.X) + " " + std::to_string(From.Y) + " to " + std::to_string(Goal.X) + " " + std::to_string(Goal.Y) + ", stays at " + std::to_string(P.X) + " " + std::to_string(P.Y) + ", block " + std::to_string(Block) + ")";
		}
	}
	CHECK((Walks > 2500 && Lost == 0), ("round the houses of a block: " + std::to_string(Lost) + " of " + std::to_string(Walks) + " never arrive" + Where).c_str());
	CHECK((SeenKinds.size() == Kinds && SeenThings.size() == Things), ("every kind of house and of furniture is used " + std::to_string(SeenKinds.size()) + " " + std::to_string(SeenThings.size())).c_str());
	std::printf("Houses: %d, %.1f pieces of furniture, %.0f%% of the places hold something on NORMAL, longest way %.0f m\n", (int)All.size(), double(Pieces) / All.size(), 100.0 * Full / Places, Longest / 100.0);
	std::printf("Floors: %d, %.1f pieces of furniture on each above the second, longest way from the street to the last one %.0f m\n", FloorCount, double(UpperPieces) / (FloorCount - 2 * (int)All.size()), TopWay / 100.0);
	std::printf("Jumps: %d out of the windows, %d in again, %d of %d fronts without a way out; things on the roofs %d %d %d %d %d %d\n", Leaps, Ins, Blind, FrontCount, RoofPieces[0], RoofPieces[1], RoofPieces[2], RoofPieces[3], RoofPieces[4], RoofPieces[5]);
	CHECK((Blind * 10 < FrontCount && *std::min_element(RoofPieces, RoofPieces + Roofs) > 10), "nearly every front has a window to jump through, and every kind of roof is used");
	// Falls: a kerb, a jump and a window of the ground floor cost nothing, the floor above it something, and six floors everything.
	CHECK((FallShare(140.0) == 0.0 && FallShare(118.0 + 170.0) == 0.0 && FallShare(Storey + 16.0) > 0.1 && FallShare(Storey + 124.0) < 0.25 && FallShare(2 * Storey) > 0.3 && FallShare(3 * Storey + 124.0) < 0.7 && FallShare(4 * Storey + 124.0) < 1.0 && FallShare(5 * Storey + 30.0) == 1.0), "what a fall costs");
	for (double D = 0.0; D < 3000.0; D += 10.0) CHECK((FallShare(D + 10.0) >= FallShare(D)), "the higher, the worse");
	int Before = 101;
	for (int Level : {0, 20, 39})
	{
		int N = 0;
		for (const House& H : All) for (int S = 0; S < Spots; ++S) N += LootAt(H, S, 0, true, false, Level).What != Find::Nothing;
		const int Share = 100 * N / ((int)All.size() * Spots);
		CHECK((Share < Before && Share > 15), ("harder levels find less " + std::to_string(Share)).c_str());
		Before = Share;
	}
}

/** Windows are at the same places outside and inside, and nothing high stands before those to the street. */
/** How clever they are, and what they do in the houses. */
/** What hangs on the fronts: on every house, in its place, and never in the way. */
static void TestTrims()
{
	using namespace TTTrim;
	TTMaze::Rng Rng(5);
	size_t Most = 0, Together = 0;
	int Kinds[Decos] = {}, Accents[Decors] = {}, Houses = 0;
	for (int I = 0; I < 240; ++I)
	{
		House H;
		H.SizeX = 1560.0 + 240.0 * Rng.Unit();
		H.SizeY = 1560.0 + 240.0 * Rng.Unit();
		H.SignX = I % 2 ? 1 : -1;
		H.SignY = I / 2 % 2 ? 1 : -1;
		H.Pick = TTLogic::Hash(I, 7, 1337);
		H.Floors = 3 + Rng.Range(I % 5 ? 12 : 30);
		H.Style = I % 4;
		H.bBase = I / 4 % 3 == 2;
		const std::vector<Ornament> All = TrimsOf(H);
		++Houses;
		Most = std::max(Most, All.size());
		Together += All.size();
		int Bare = 0, Named = 0;
		for (const Ornament& O : All)
		{
			++Kinds[static_cast<int>(O.What)];
			const TTHouse::Glass G = TTHouse::GlassOf(H, O.Level, O.Side);
			CHECK((std::fabs(O.Along) + O.Wide * 0.5 < G.Width * 0.5 + 13.0), "nothing hangs beside a front");
			CHECK((O.Level >= 0 && O.Level < H.Floors && O.Up >= 0.0 && O.Level * 340.0 + O.Up + O.High <= H.Floors * 340.0 + 40.0), "nothing hangs above a front");
			CHECK((O.Paint >= 0 && O.Paint < Paints && O.Wide > 0.0 && O.High > 0.0), "size and colour");
			for (const TTHouse::Door& D : TTHouse::Doors(H))
				if (!O.Level && D.Side == O.Side && (O.Side ? D.Out.Y : D.Out.X) * O.Sign > 0.0 && std::fabs(O.Along - D.Along) < O.Wide * 0.5 + TTHouse::DoorWidth * 0.5) CHECK((O.Up >= TTHouse::DoorHeight), "nothing hangs in a door");
			// One looks, shoots and jumps through the windows: only flowers, and cloth from above, are in front of the glass.
			const int Pane = TTHouse::PaneAt(H, O.Level, O.Side, O.Along, O.Up + O.High * 0.5);
			CHECK((Pane < 0 || O.What == Deco::Flowers || O.What == Deco::Fin || O.What == Deco::Awning || O.What == Deco::Blind), "windows stay free");
			if (H.bBase) CHECK((Pane < 0 || O.What == Deco::Awning || O.What == Deco::Blind), "in space nothing but the shields hangs before a window");
			CHECK((H.bBase || O.What != Deco::Strut), "round corners only in space");
			// The places for names: a name, or cloth.
			if (O.What == Deco::Awning || O.What == Deco::Blind)
			{
				const int K = static_cast<int>(std::floor((O.Along + G.Width * 0.5) / G.Bay));
				const bool bSign = O.Sign == (O.Side ? H.SignY : H.SignX);
				Named += bSign && TTStreet::ShopAt(H.Pick, O.Side, K) >= 0;
				Bare += bSign;
			}
			CHECK((!Falls(O, O.Level + 1, -9000.0, 9000.0, 0.0, 340.0)), "only its own floor");
		}
		CHECK((Named == 0), "no awning over a name");
		if (H.bBase)
		{
			// Every corner of a house has one tube, up to the step of a tower and from there to its roof.
			std::vector<std::pair<int, int>> Corners;
			double Long = 0.0;
			for (const Ornament& O : All) if (O.What == Deco::Strut)
			{
				const TTHouse::House Part = TTHouse::PartOf(H, O.Level);
				const double X = O.Side ? O.Along : O.Sign * Part.SizeX * 0.5, Y = O.Side ? O.Sign * Part.SizeY * 0.5 : O.Along;
				CHECK((std::fabs(X) > Part.SizeX * 0.5 - 31.0 && std::fabs(Y) > Part.SizeY * 0.5 - 31.0), "a tube stands at a corner");
				if (!O.Level) Corners.push_back({X > 0.0, Y > 0.0});
				Long += O.High;
			}
			std::sort(Corners.begin(), Corners.end());
			CHECK((Corners.size() == 4 && std::unique(Corners.begin(), Corners.end()) == Corners.end()), "one tube at every corner");
			CHECK((std::fabs(Long - 4.0 * H.Floors * TTHouse::Storey) < 0.1), "from the ground to the roof");
		}
		for (int Level = 0; Level < H.Floors; ++Level)
		{
			const std::vector<TTHouse::Piece> Inside = TTHouse::Furniture(H, Level);
			int Clocks = 0;
			for (const Accent& A : AccentsOf(H, Level, Inside))
			{
				++Accents[static_cast<int>(A.What)];
				Clocks += A.What == Decor::Clock;
				const TTHouse::House P = TTHouse::PartOf(H, Level);
				CHECK((std::fabs(A.At.X - P.At.X) <= P.SizeX * 0.5 - TTHouse::Wall + 0.1 && std::fabs(A.At.Y - P.At.Y) <= P.SizeY * 0.5 - TTHouse::Wall + 0.1), "rugs and pictures are in the room");
				if (A.Side < 0) continue;
				if (A.What == Decor::Curtain || A.What == Decor::Blind)
				{
					CHECK((TTHouse::PaneAt(H, Level, A.Side, A.Along, 170.0) >= 0), "cloth hangs at a window");
					CHECK((A.What == Decor::Curtain ? A.Up < TTHouse::Ceiling - 108.0 : A.Up <= TTHouse::Ceiling && A.Up - 100.0 * A.High > 200.0), "one still sees and shoots through it");
				}
				else if (A.What == Decor::Radiator) CHECK((A.Up + 26.0 < TTHouse::GlassOf(H, Level, A.Side).Z0), "a heater below a window");
				else
				{
					const double Half = A.What == Decor::Picture || A.What == Decor::Print || A.What == Decor::Notice ? 37.0 : A.What == Decor::Exit ? 30.0 : 8.0;
					CHECK((TTHouse::PaneAt(H, Level, A.Side, A.Along - Half, A.Up) < 0 && TTHouse::PaneAt(H, Level, A.Side, A.Along + Half, A.Up) < 0), "no picture before a window");
				}
			}
			CHECK((Clocks < 2), "one clock is enough");
		}
		for (int Side = 0; Side < 2; ++Side) for (int K = 0; K < TTHouse::GlassOf(H, 0, Side).Bays; ++K) Bare -= K != TTHouse::DoorBay(H, Side) && TTStreet::ShopAt(H.Pick, Side, K) < 0;
		CHECK((Bare == 0), "no bare board without a name");
	}
	for (int K = 0; K < Decos; ++K) CHECK((Kinds[K] > 20), ("too few of " + std::to_string(K)).c_str());
	std::printf("Fronts: %d pieces on a house, at most %d; by kind", static_cast<int>(Together / Houses), static_cast<int>(Most));
	for (int K : Kinds) std::printf(" %d", K / Houses);
	std::printf("; in the rooms");
	for (int K : Accents) { CHECK((K > 100), "every kind of picture"); std::printf(" %.1f", double(K) / Houses); }
	std::printf("\n");
}

/** They play like people: every level a little better than the one before, and nobody better than a person can be. */
static void TestHand(const TTMind::Hand& H, const TTMind::Hand& W, int L)
{
	using namespace TTMind;
	CHECK(H.Again <= W.Again && H.Turn >= W.Turn && H.First <= W.First && H.Settle <= W.Settle && H.Delay <= W.Delay && H.Lead >= W.Lead && H.Read <= W.Read && H.Kick <= W.Kick && H.Burst >= W.Burst && H.Guess <= W.Guess && H.Raise <= W.Raise && H.Early >= W.Early && H.Swerve >= W.Swerve, "every level is at least as good as the one before");
	CHECK(H.Again >= 0.2 && H.Turn <= 600.0 && H.Settle >= 0.3 && H.Delay >= 0.12 && H.Lead < 1.0 && H.Read >= 0.2 && H.Kick > 0.0 && H.Guess >= 100.0 && H.Raise >= 0.2 && H.Early < 0.8 && H.Swerve < 1.0, "nobody is quicker or surer than a person");
	// The first shots go wide, calm ones are the best, a long burst and running spoil the aim.
	const double Best = TTStory::ForVault(9, L).Accuracy * TTWeapons::Robber(TTWeapons::RobberType::Rifleman).Accuracy, Calmly = WanderFor(H, Best, 9.0, 0, 0.0);
	CHECK(WanderFor(H, Best, 0.0, 0, 0.0) > 1.5 * Calmly && WanderFor(H, Best, 9.0, H.Burst - 1, 0.0) > Calmly && Near(WanderFor(H, Best, 9.0, 0, RunsAt), 2.0 * Calmly, 0.02 * Calmly), "what spoils an aim");
	CHECK(Calmly > 1.0 && HitShare(Calmly, 2000.0) < 0.75 && HitShare(Calmly, 500.0) > HitShare(Calmly, 1500.0), "even the best ones miss");
	// Somebody walks to one side for some time: they read it. Then the way changes, and they are behind.
	const Vec2 Goes(0.0, 400.0);
	Vec2 Read;
	double Before = 1e9;
	for (int K = 0; K < 60; ++K) { Read = ReadOn(H, Read, Goes, 0.05); const double Off = Beside(H, Read, Goes).Length(); CHECK(Off <= Before + 1e-9, "they learn"); Before = Off; }
	const double Turned = Beside(H, Read, Goes * -1.0).Length();
	CHECK(Before < 90.0 && Turned > 60.0 && Turned > 1.5 * Before && HitShare(Calmly, 1000.0, Turned) < 0.6 * HitShare(Calmly, 1000.0), "who changes direction is missed");
	// Bursts: as many rounds in a minute as single shots.
	const TTWeapons::WeaponSpec &Rifle = TTWeapons::Spec(TTWeapons::Weapon::Rifle), &Pistol = TTWeapons::Spec(TTWeapons::Weapon::Pistol);
	const int Burst = BurstFor(H, Rifle, 0.2);
	double Sum = 0.0;
	for (int K = Burst - 1; K >= 0; --K) Sum += NextRound(Rifle, 1.0, Burst, K, 1.05);
	CHECK(Near(Sum, Burst * Rifle.Interval * Pace * 1.05, 1e-9) && Burst >= 2 && Burst <= 5 && BurstFor(H, Rifle, 0.9) < Burst + 1 && BurstFor(H, Pistol, 0.1) == 1 && Near(NextRound(Pistol, 1.0, 1, 0, 1.0), Pace * Pistol.Interval, 1e-9), "short bursts, then a pause");
}

static void TestMinds()
{
	using namespace TTHouse;
	for (const bool bZombie : {false, true}) for (int L = 0; L < TTStory::LevelCount; ++L)
	{
		const TTMind::Mind M = TTMind::MindFor(L, bZombie), W = TTMind::MindFor(std::max(0, L - 1), bZombie);
		CHECK(M.Memory >= W.Memory && M.Search >= W.Search && M.Foresee >= W.Foresee && M.Cover >= W.Cover && M.Weave >= W.Weave && M.Flank >= W.Flank && M.Team >= W.Team && M.Homes >= W.Homes && M.Floors >= W.Floors && M.Rage <= W.Rage && M.bWindows >= W.bWindows, "every level is at least as clever as the one before");
		CHECK(M.Memory >= 6.0 && M.Memory < 25.0 && M.Search >= 1 && M.Foresee < 2.0 && M.Cover < 0.5 && M.Weave < 300.0 && M.Flank < 0.7 && M.Homes < 0.6 && M.Floors <= 5 && M.Rage > 1.0, "nobody is perfect");
		if (bZombie) CHECK(M.Cover == 0.0 && M.Weave == 0.0 && (L >= 2 * TTStory::StepsPerTier || (M.Foresee == 0.0 && M.Flank == 0.0)) && M.Foresee < TTMind::MindFor(L, false).Foresee + 1e-9 && M.Flank <= TTMind::MindFor(L, false).Flank && M.Search <= TTMind::MindFor(L, false).Search, "zombies learn later and less");
		TestHand(TTMind::HandFor(L, bZombie), TTMind::HandFor(std::max(0, L - 1), bZombie), L);
	}
	// Shot at from a roof or out of a window: the better ones know sooner from where, on which floor, shoot further and go in more often.
	for (const bool bZombie : {false, true}) for (int L = 0; L < TTStory::LevelCount; ++L)
	{
		const TTMind::Mind M = TTMind::MindFor(L, bZombie), W = TTMind::MindFor(std::max(0, L - 1), bZombie);
		CHECK(M.Trace <= W.Trace && M.Astray <= W.Astray && M.Reach >= W.Reach && M.Storm >= W.Storm && M.Many >= W.Many && M.Pin >= W.Pin, "every level answers better than the one before");
		CHECK(M.Trace >= 0.5 && M.Trace < 4.0 && M.Astray > 0.0 && M.Astray <= 0.6 && M.Reach >= 1.0 && M.Reach <= 1.61 && M.Many >= 2 && M.Many <= 10 && (L >= TTStory::StepsPerTier || M.Pin == 0.0), "but nobody knows it at once");
		if (bZombie) CHECK(M.Trace > TTMind::MindFor(L, false).Trace && M.Reach == 1.0 && M.Pin == 0.0 && TTMind::GoesIn(M, L, true), "zombies only come up");
		int Inside = 0;
		for (int K = 0; K < 20; ++K) Inside += TTMind::GoesIn(M, K, false);
		CHECK(bZombie ? Inside == 20 : Near(Inside, M.Storm * 20.0, 1.0) && Inside >= 4 && Inside < 15, "some go in, the others keep an eye on the windows");
		for (int Level = 0; Level <= 5; ++Level) for (int K = 0; K <= 10; ++K)
		{
			const double Dice = K / 10.0;
			const int Right = TTMind::FloorFor(M, Level, 5, Dice, 0.2), Other = TTMind::FloorFor(M, Level, 5, Dice, 0.8);
			CHECK(Dice >= M.Astray ? Right == Level && Other == Level : std::abs(Right - Level) == 1 && std::abs(Other - Level) == 1 && std::min(Right, Other) >= 0 && std::max(Right, Other) <= 5, "the right floor or the one next to it");
		}
		CHECK(TTMind::FloorFor(M, 0, 0, 0.0, 0.9) == 0, "a house without another floor");
		for (int Guess = 0; Guess <= 5; ++Guess)
		{
			std::set<int> Seen = {Guess};
			int Done = 0;
			for (int Next = 0; (Next = TTMind::NextFloor(M, Guess, 5, Done)) >= 0; ++Done)
			{
				CHECK(Next <= 5 && std::abs(Next - Guess) == 1 && Seen.insert(Next).second, "the floors beside the one where nobody was, each once");
				if (!Done && Guess < 5) CHECK(Next == Guess + 1, "... the one above first");
			}
			CHECK(Done >= 1 && Done <= TTMind::FloorsMore(M), "at least one more floor");
		}
		CHECK(TTMind::NextFloor(M, 0, 0, 0) < 0, "a house without another floor has none beside it");
	}
	CHECK(TTMind::MindFor(0, false).Flank == 0.0 && !TTMind::MindFor(4, false).bWindows && TTMind::MindFor(5, true).bWindows, "beginners meet simple ones");
	int Some = 0;
	for (int K = 0; K < 60; ++K) Some += TTMind::IsOneOf(K, 0.5);
	CHECK(Some == 30, "half of them");
	CHECK(Near(TTMind::AfterFall(100.0, 100.0, 420.0), 100.0 - 60.0 * FallShare(420.0), 1e-9) && TTMind::AfterFall(100.0, 100.0, 250.0) == 100.0 && Near(TTMind::AfterFall(10.0, 100.0, 9000.0), 8.0, 1e-9) && TTMind::AfterFall(3.0, 100.0, 9000.0) == 3.0, "a fall never finishes them");

	std::vector<House> All;
	TTMaze::Rng Rng(7);
	for (int K = 0; K < 160; ++K)
	{
		House H;
		H.At = Vec2(K * 2500.0, 0.0);
		H.SizeX = 1560.0 + 240.0 * Rng.Unit();
		H.SizeY = 1560.0 + 240.0 * Rng.Unit();
		H.SignX = K % 2 ? 1 : -1;
		H.SignY = K % 4 < 2 ? 1 : -1;
		H.Pick = TTLogic::Hash(K, K / 7, 1337);
		H.Floors = 2 + K % 41;
		H.Style = K % 4;
		if (K == 158) { H.SizeX = 3000; H.SizeY = 2600; H.SignX = 1; H.SignY = 0; H.bHospital = true; H.Floors = 7; }
		if (K == 159) { H.SizeX = 3200; H.SizeY = 3000; H.SignX = -1; H.SignY = 0; H.bStation = true; H.Floors = 4; }
		All.push_back(H);
	}
	std::atomic<int> Windows{0}, Floors{0}, Shorter{0}, Asked{0}, Stops{0}, Panes{0}, Blind{0};
	InTurns(All.size(), [&](size_t N)
	{
		const House& H = All[N];
		Home Whole(H);
		for (int L = 0; L < H.Floors; ++L)
		{
			const House Part = PartOf(H, L);
			const Room& R = Whole.On(L);
			++Floors;
			Blind += Whole.WindowsOn(L).empty();
			for (const Home::Window& W : Whole.WindowsOn(L))
			{
				++Windows;
				const Vec2 Out = W.Side ? Vec2(0, W.Sign) : Vec2(W.Sign, 0);
				CHECK(Contains(Part, W.In) && !Contains(Part, W.Out) && (W.bOut || W.bIn) && (!W.bIn || L == 0), "one side in the room, the other one outside");
				CHECK(R.Steps(L ? Whole.Flights[L - 1].Top() : Whole.Flights[0].Foot(), W.In) >= 0, "there is a way from the stairs to the window");
				if (W.bOut) { const Leap J = Whole.LeapAt(W.In, L * Storey, Out); CHECK(J.bGo && J.bOut && J.Pane == W.Pane && J.Side == W.Side && J.Sign == W.Sign, "the jump out works from there"); }
				if (W.bIn) { const Leap J = Whole.LeapAt(W.Out, 0.0, Out * -1.0); CHECK(J.bGo && !J.bOut && J.Pane == W.Pane, "the jump in works from there"); }
			}
		}
		// Rounds: from floor to floor, never to one that is not there, and every place can be reached.
		for (uint32_t Seed = 0; Seed < 12; ++Seed)
		{
			const int Highest = std::min(H.Floors, 1 + (int)Seed % 6), From = (int)Seed % (Highest + 1), Most = 1 + (int)Seed % 5;
			const std::vector<TTMind::Stop> Rounds = TTMind::RoundsIn(Whole, Seed + (uint32_t)N * 31u, From, Most, Highest);
			CHECK(!Rounds.empty() && (int)Rounds.size() <= 3 * Most && Rounds.front().Level == From, "it begins on the floor where it stands");
			std::set<int> Seen;
			int Before = From;
			for (const TTMind::Stop& S : Rounds)
			{
				++Stops;
				Panes += S.Pane >= 0;
				Seen.insert(S.Level);
				CHECK(S.Level >= 0 && S.Level <= Highest && std::abs(S.Level - Before) <= 1 && Contains(PartOf(H, S.Level), S.At), "one floor after the other");
				CHECK(Whole.On(S.Level).Steps(S.Level ? Whole.Flights[S.Level - 1].Top() : Whole.Flights[0].Foot(), S.At) >= 0, "every place can be reached");
				Before = S.Level;
			}
			CHECK((int)Seen.size() == std::min(Most, From == 0 ? Highest + 1 : From == Highest ? From + 1 : (int)Seen.size()), "as many floors as it is clever, or as there are");
		}
		// A window is taken only if it is shorter, never from too high up, and leads to the right side.
		for (int A = 0; A < 48; ++A)
		{
			const Vec2 In = Whole.On(A % 2).Lie[A % Whole.On(A % 2).Lie.size()], Out = H.At + Vec2(std::cos(A * 0.4), std::sin(A * 0.4)) * 2600.0;
			++Asked;
			const Home::Window* W = Whole.Shortcut(In, A % 2 * Storey, Out, 0.0, 2);
			if (W)
			{
				++Shorter;
				double Door = 1e18;
				if (A % 2 == 0) { for (const TTHouse::Door& D : Doors(H)) Door = std::min(Door, (In - D.Inside()).Length() + (D.Outside() - Out).Length()); CHECK((In - W->In).Length() + (W->Out - Out).Length() < Door + 900.0, "it is a shorter way"); }
				CHECK(W->bOut, "one gets out there");
			}
			CHECK(!Whole.Shortcut(In, 3 * Storey, Out, 0.0, 2) && !Whole.Shortcut(In, 0.0, Whole.On(0).Lie[0], 0.0, 2), "not from the third floor on, and not within the house");
			if (const Home::Window* C = Whole.Shortcut(Out, 0.0, In, A % 2 * Storey, 2)) CHECK(C->bIn, "one gets in there");
		}
	});
	std::printf("Monsters in the houses: %d windows on %d floors (%d without), %d of %d ways are shorter through a window, %d places to rage, %d of them windows\n", Windows.load(), Floors.load(), Blind.load(), Shorter.load(), Asked.load(), Stops.load(), Panes.load());
	CHECK(Blind * 50 < Floors, "nearly every floor has a window to jump through");
	CHECK(Windows > 3 * Floors && Shorter > Asked / 5 && Shorter < Asked && Panes > Stops / 8, "windows are used");
}

static void TestWindows()
{
	using namespace TTHouse;
	int High = 0, Open = 0, All = 0;
	for (int N = 0; N < 240; ++N)
	{
		House H;
		H.At = Vec2(N * 2500.0, 0);
		H.SizeX = N % 40 == 0 ? 3200.0 : 1500.0 + N % 23 * 30.0;
		H.SizeY = N % 40 == 0 ? 3000.0 : 1950.0 - N % 19 * 25.0;
		H.SignX = N % 2 ? 1 : -1;
		H.SignY = N % 4 > 1 ? 1 : -1;
		H.Pick = TTLogic::Hash(N, 3, 77);
		H.Floors = 2 + N * 7 % 38;
		H.Style = N % 4;
		H.bBase = N / 4 % 3 == 2;
		for (int Level : {0, 1, LowFloors(H.Floors) - 1, std::min(H.Floors - 1, LowFloors(H.Floors)), H.Floors - 1}) for (int Side = 0; Side < 2; ++Side)
		{
			const Glass Front = GlassOf(H, Level, Side);
			CHECK(Front.Half > 40.0 && Front.Half < Front.Bay * 0.5 && Front.Z1 - Front.Z0 > 150.0, "a window is large enough to shoot through");
			CHECK(PaneAt(H, Level, Side, Front.Width * 0.5 - 10.0, 150.0) == -1, "no window where the walls meet");
			CHECK(PaneAt(H, Level, Side, 0.0, 5.0) == -1 && PaneAt(H, Level, Side, 0.0, 335.0) == -1, "no window at the floor and at the ceiling");
			CHECK(PaneAt(H, H.Floors, Side, 0.0, 150.0) == -1 && PaneAt(H, -1, Side, 0.0, 150.0) == -1, "no window above the roof");
			for (int K = 0; K < Front.Bays; ++K)
			{
				const Glass G = PaneOf(H, Front, K);
				const double Mid = G.Mid;
				CHECK((H.bBase ? G.Half > 40.0 && std::fabs(Mid) + G.Half < G.Width * 0.5 - CornerOf(H) + 0.01 : G.Half == Front.Half && Mid == (K + 0.5) * G.Bay - G.Width * 0.5), "in space every window ends before the corner of the house");
				const double Half = (G.Z0 + G.Z1) * 0.5, Ends = G.Width * 0.5 - CornerOf(H);
				if (std::fabs(Mid) < Ends) CHECK(PaneAt(H, Level, Side, Mid, Half) == K, "a window in the middle of every bay");
				CHECK(PaneAt(H, Level, Side, Mid, Half) == PaneAt(H, Level, Side, Mid + G.Half - G.Frame - 1.0, Half) || std::fabs(Mid) + G.Half > Ends, "up to its frame");
				for (const double Up : {10.0, 40.0, 80.0}) if (std::fabs(Mid) + G.Half < Ends + 0.01 && G.Z1 - G.Z0 - Up > G.Frame) CHECK((PaneAt(H, Level, Side, Mid + HalfAt(G, Up) - 0.5, G.Z0 + Up) == K && PaneAt(H, Level, Side, Mid + HalfAt(G, Up) + 0.5, G.Z0 + Up) == -1), "as wide as it says at every height");
				CHECK(PaneAt(H, Level, Side, Mid + G.Half + 1.0, 150.0) == -1, "the wall between two windows is solid");
				// In space the corners of a window belong to its frame, everywhere else to the glass.
				if (std::fabs(Mid) + G.Half < Ends + 0.01) for (const double Up : {G.Z0 + G.Frame + 2.0, std::min(G.Z1 - G.Frame, Ceiling) - 2.0}) for (const double Way : {-1.0, 1.0})
					CHECK((PaneAt(H, Level, Side, Mid + Way * (G.Half - G.Frame - 2.0), Up) == (H.bBase && !(Up > 300.0) ? -1 : K) || Up > 300.0), "round corners only in space");
			}
		}
		// From the street into the first two floors: at least a third of the windows is not hidden by furniture.
		for (int Level = 0; Level < 2; ++Level)
		{
			for (const Piece& P : Furniture(H, Level))
			{
				if (P.What == Thing::Stairs || P.What == Thing::Counter) continue;
				const Box B = P.Space();
				for (int Side = 0; Side < 2; ++Side) for (int Sign = -1; Sign <= 1; Sign += 2)
				{
					const int Back = H.SignY ? 1 : 0, BackSign = Back ? -H.SignY : -H.SignX;
					if (!ToStreet(H, Side, Sign) || (Side == Back && Sign == BackSign)) continue;
					const double Face = Side ? H.At.Y + Sign * (H.SizeY * 0.5 - Wall) : H.At.X + Sign * (H.SizeX * 0.5 - Wall), Edge = Side ? (Sign > 0 ? B.Y1 : B.Y0) : (Sign > 0 ? B.X1 : B.X0);
					if (std::fabs(Face - Edge) < 10.0 && SizeOf(P.What).High > LowThing && P.What != Thing::Plant && P.Turn % 2 == Side) ++High;
				}
			}
			const std::vector<Piece> Inside = Furniture(H, Level);
			for (int K = 0; K < 60; ++K)
			{
				const double Along = (K - 29.5) / 60.0 * H.SizeY;
				if (PaneAt(H, Level, 0, Along, 140.0) < 0) continue;
				++All;
				const double X = H.At.X + H.SignX * (H.SizeX * 0.5 - Wall - 50.0), Y = H.At.Y + Along;
				bool bFree = true;
				for (const Piece& P : Inside) { const Box B = P.Space(); if (B.Z1 > 140.0 && X > B.X0 && X < B.X1 && Y > B.Y0 && Y < B.Y1) bFree = false; }
				Open += bFree;
			}
		}
	}
	CHECK(High == 0, "no shelf stands before a window to the street");
	CHECK(Open > All * 0.8, "who stands on the street sees into the rooms");
	CHECK(HallOf(3, 4).Style == TTMap::StyleFor(HallOf(3, 4).Floors, HallOf(3, 4).Pick), "a hall knows its front");
}

/** Grenades and rockets fly, bounce and burst as they should. */
static void TestBlast()
{
	using namespace TTBlast;
	CHECK(Is(Weapon::Grenade) && Is(Weapon::Bazooka) && !Is(Weapon::Rifle) && !Is(Weapon::Knife), "two weapons that burst");
	CHECK(static_cast<int>(Weapon::Sniper) == TTWeapons::PlayerWeaponCount - 1 && static_cast<int>(Weapon::Knife) == TTWeapons::PlayerWeaponCount, "the player has every weapon but the knife");
	for (const Weapon W : {Weapon::Grenade, Weapon::Bazooka})
	{
		const Kind& K = Of(W);
		CHECK(DamageAt(W, 0.0) == TTWeapons::Spec(W).Damage && DamageAt(W, K.Core) == TTWeapons::Spec(W).Damage && DamageAt(W, K.Radius) == 0.0, "full in the middle, nothing outside");
		double Last = 1e9;
		for (double D = 0.0; D < K.Radius; D += 10.0) { const double Now = DamageAt(W, D); CHECK(Now <= Last && Now > 0.0, "less further away"); Last = Now; }
		CHECK(DamageAt(W, 0.0) * Own < TTStory::LevelFor(TTStory::LevelCount - 1).Own, "one mistake does not end it, not even on the hardest level");
		CHECK(TTWeapons::StartingAmmo(W).Reserve == 0 && TTWeapons::StartingAmmo(W).Mag == 1, "one of them comes with the first find");
	}
	// Thrown straight ahead a grenade lands 12 to 30 m away and lies still soon after.
	Flight F = Launch(Weapon::Grenade, {0, 0, 150.0}, {1, 0, 0});
	const Kind& G = Of(Weapon::Grenade);
	int Hops = 0;
	double First = 0.0;
	while (F.Age < G.Fuse)
	{
		F.At = Step(F, G, 1.0 / 120.0);
		if (F.At.Z < G.Body) { F.At.Z = G.Body; Bounce(F, G, {0, 0, 1}); if (!Hops++) First = F.At.X; }
	}
	CHECK(First > 1000.0 && First < 2400.0 && F.At.X < 3200.0 && Hops > 1, "a throw of a few houses' width that hops");
	CHECK(F.At.X > G.Radius * 1.4, "who throws straight ahead is out of its reach");
	Flight Back = Launch(Weapon::Grenade, {0, 0, 150.0}, {1, 0, 0});
	Bounce(Back, G, {-1, 0, 0});
	CHECK(Back.Speed.X < 0.0 && std::fabs(Back.Speed.X) < G.Speed * 0.5, "it comes back from a wall, more slowly");
	Flight R = Launch(Weapon::Bazooka, {0, 0, 150.0}, {1, 0, 0});
	while (R.At.X < 4000.0) R.At = Step(R, Of(Weapon::Bazooka), 1.0 / 120.0);
	CHECK(R.At.Z > 120.0 && R.Age < 1.0, "a rocket flies almost straight");
	int Grenades = 0, Rockets = 0, Long = 0;
	for (int N = 0; N < 400; ++N)
	{
		TTHouse::House H;
		H.SizeX = H.SizeY = 1700.0; H.Pick = TTLogic::Hash(N, 1, 5); H.Floors = 3;
		for (int Spot = 0; Spot < TTHouse::SpotsIn(H); ++Spot)
		{
			const TTHouse::Loot L = TTHouse::LootAt(H, Spot, 0, true, N % 2 > 0, 5);
			Grenades += L.What == TTHouse::Find::Rounds && L.Gun == Weapon::Grenade;
			Rockets += L.What == TTHouse::Find::Rounds && L.Gun == Weapon::Bazooka;
			Long += L.What == TTHouse::Find::Rounds && L.Gun == Weapon::Sniper;
			CHECK(!Is(TTHouse::LootAt(H, Spot, 0, false, false, 5).Gun), "none of them in explorer mode");
		}
	}
	CHECK(Grenades > Rockets && Rockets > 5 && Long > 5, "all are found in houses, rockets less often than grenades");
	{
		// The rifle with the telescope: one shot for most, and slow, so that it is no better than the others close by.
		const TTWeapons::WeaponSpec& Far = TTWeapons::Spec(Weapon::Sniper);
		int Zooms = 0;
		for (int W = 0; W < (int)Weapon::Count; ++W) { Zooms += TTWeapons::ZoomOf((Weapon)W) > 1.0; CHECK((Weapon)W == Weapon::Sniper || TTWeapons::Spec((Weapon)W).Range * 3.0 < Far.Range, "nothing reaches so far"); }
		CHECK(Zooms == 1 && TTWeapons::ZoomOf(Weapon::Sniper) >= 4.0 && Far.Damage > TTWeapons::Robber(TTWeapons::RobberType::Rifleman).Health && Far.Damage < TTWeapons::Robber(TTWeapons::RobberType::Boss).Health, "one shot, but not for the guard");
		CHECK(TTWeapons::DamagePerSecond(Weapon::Sniper) < TTWeapons::DamagePerSecond(Weapon::Rifle) * 0.5 && Far.SpreadDeg > TTWeapons::Spec(Weapon::Rifle).SpreadDeg * 3.0, "without the telescope others are better");
		CHECK(TTWeapons::HeardOf(Weapon::Sniper) > TTWeapons::HeardOf(Weapon::Rifle) && TTWeapons::HeardOf(Weapon::Grenade) < 1000.0, "it is heard further away, a throw hardly");
		int Maze = 0, Street = 0;
		for (int K = 0; K < TTWeapons::MazeSupplies; ++K) Maze += TTWeapons::InMaze(K).Gun == Weapon::Sniper;
		for (int K = 0; K < 15; ++K) Street += TTRoyale::KindFor(K).Gun == Weapon::Sniper;
		CHECK(Maze == 1 && Street == 1, "it lies in the maze and in a battle royale");
		for (int Shop = 0; Shop < 2; ++Shop)
		{
			int Rounds = 0;
			for (const TTFolk::Offer& O : TTFolk::OffersOf(TTHouse::Kind::Store, Shop, true, 0, 0)) Rounds |= O.What == TTFolk::Ware::Rounds ? 1 << O.Which : 0;
			CHECK((Rounds >> 5 & 1) && (Rounds >> 4 & 1) && (Rounds >> 6 & 1) == !Shop, "rockets in every store, rounds for the telescope in every other one");
		}
	}
}

/** Walls break in panels: what they endure, what is left around a hole and what goes through. */
static void TestBreach()
{
	using namespace TTBreach;
	using TTWeapons::Weapon;
	// The panels cover a front from corner to corner, and nothing else.
	for (double Wide = 900.0; Wide < 3400.0; Wide += 70.0)
	{
		const int N = ColumnsOf(Wide);
		double Area = 0.0;
		for (int C = 0; C < N; ++C) for (int R = 0; R < Rows; ++R)
		{
			const Rect Q = HouseRect(Wide, {C, R});
			Area += (Q.A1 - Q.A0) * (Q.Z1 - Q.Z0);
			const Panel Back = HousePanelAt(Wide, (Q.A0 + Q.A1) * 0.5, (Q.Z0 + Q.Z1) * 0.5);
			CHECK(Back.Column == C && Back.Row == R, "a panel is where it says");
			CHECK(Q.A1 - Q.A0 > 90.0 && Q.A1 - Q.A0 < 170.0, "one goes through a hole one panel wide");
		}
		CHECK(std::fabs(Area - (Wide - 2.0 * Pillar) * TTHouse::Ceiling) < 1.0, "no gap between the panels");
		CHECK(!HousePanelAt(Wide, Wide * 0.5 - Pillar + 1.0, 100.0).IsValid() && !HousePanelAt(Wide, 0.0, TTHouse::Ceiling + 1.0).IsValid() && !HousePanelAt(Wide, 0.0, -1.0).IsValid(), "corners and floors stay");
	}
	CHECK(HouseRow(WalkRows) > 200.0 && MazeRow * WalkRows > 260.0, "two rows are high enough, in the maze for a vault guard as well");
	for (int C = 0; C < MazeColumns; ++C) for (int R = 0; R < Rows; ++R)
	{
		const Rect Q = MazeRect({C, R});
		const Panel Back = MazePanelAt((Q.A0 + Q.A1) * 0.5, (Q.Z0 + Q.Z1) * 0.5);
		CHECK(Back.Column == C && Back.Row == R, "the same in the maze");
		CHECK(std::fabs((Q.A0 + Q.A1) * 0.5 - GapAlong(C)) < 1e-9 && Q.A1 - Q.A0 > 110.0, "the way leads through the middle of the hole");
	}
	CHECK(!MazePanelAt(MazeHalf + 1.0, 100.0).IsValid(), "the posts stay");
	// Any holes in any order: what is left and the holes together are the whole wall, and nothing overlaps.
	TTMaze::Rng R(77);
	for (int Try = 0; Try < 300; ++Try)
	{
		const double Wide = 1000.0 + R.Range(2000);
		const Rect Whole{-Wide * 0.5, Wide * 0.5, 0.0, TTHouse::Storey};
		std::vector<Rect> Holes;
		for (int K = 0, N = 1 + R.Range(9); K < N; ++K) Holes.push_back(HouseRect(Wide, {R.Range(ColumnsOf(Wide)), R.Range(Rows)}));
		const std::vector<Rect> Left = Rest(Whole, Holes);
		for (int K = 0; K < 60; ++K)
		{
			const double A = (R.Unit() - 0.5) * Wide * 0.999, Z = R.Unit() * TTHouse::Storey * 0.999;
			int In = 0, Gone = 0;
			for (const Rect& Q : Left) In += Q.Has(A, Z);
			for (const Rect& Q : Holes) Gone += Q.Has(A, Z);
			CHECK(In == (Gone ? 0 : 1), "a place is either wall or hole");
		}
	}
	// How long it takes. Seconds of fire for a way through (two panels), with changes of the magazine.
	auto Seconds = [](Weapon W, double Health)
	{
		const TTWeapons::WeaponSpec& S = TTWeapons::Spec(W);
		int Shots = 0;
		for (int K = 0; K < WalkRows; ++K) Shots += (int)std::ceil(Health / (S.Damage * S.Pellets * WallShare(W)));
		return Shots * S.Interval + (Shots - 1) / S.MagSize * S.ReloadSeconds;
	};
	for (int Tier = 0; Tier < 5; ++Tier)
	{
		const double Health = MazeHealth(Tier, false);
		CHECK(!Tier || Health > MazeHealth(Tier - 1, false), "harder tiers have harder walls");
		CHECK(MazeHealth(Tier, true) == 2.0 * Health, "the wall around the maze is the strongest");
		CHECK(Seconds(Weapon::Pistol, Health) > 7.0, "nobody shoots a way through the maze with a pistol while walking");
		CHECK(Seconds(Weapon::Shotgun, Health) < 14.0 && Seconds(Weapon::Shotgun, Health) < Seconds(Weapon::Pistol, Health) * 0.5, "a shotgun opens walls");
		CHECK(BlastOnWall(Weapon::Bazooka, 100.0) > Health, "a rocket makes a hole in every wall inside the maze");
		CHECK(BlastOnWall(Weapon::Grenade, 60.0) > Health, "and so does a grenade beside it");
	}
	for (int Style = 0; Style < 4; ++Style)
	{
		CHECK(BlastOnWall(Weapon::Bazooka, 150.0) > HouseHealth(Style) && BlastOnWall(Weapon::Grenade, 120.0) > HouseHealth(Style), "explosives open houses");
		CHECK(Seconds(Weapon::Pistol, HouseHealth(Style)) > 8.0 && HouseSoft(Style) <= 1.0, "a pistol needs long");
	}
	CHECK(BlastOnWall(Weapon::Bazooka, BlastReach(Weapon::Bazooka)) == 0.0 && BlastOnWall(Weapon::Rifle, 0.0) == 0.0 && WallShare(Weapon::Knife) == 0.0, "nothing further away, and not with a blade");
	int Through = 0;
	for (int W = 0; W < (int)Weapon::Count; ++W) Through += Pierce((Weapon)W) > 0.0;
	CHECK(Through == 2 && Pierce(Weapon::Sniper) > Pierce(Weapon::Rifle) && Pierce(Weapon::Sniper) < 1.0 && Pierce(Weapon::Rifle) * MazeSoft(4) > 0.2 && Pierce(Weapon::Rifle) * MazeSoft(0) < 1.0, "only the two rifles shoot through walls, and weaker behind them");
	CHECK(Stage(1.0) == 0 && Stage(0.5) == 1 && Stage(0.2) == 2 && Stage(0.0) == 3, "cracks come first");
}

/** Everybody in the streets has a voice for every moment, everything that can be said was recorded, and every ground has a step. */
static void TestCalls()
{
	namespace fs = std::filesystem;
	const fs::path Sounds = fs::path(__FILE__).parent_path() / ".." / ".." / "Sounds";
	const auto Has = [&](const std::string& Name) { return fs::exists(Sounds / (Name + ".wav")); };
	std::set<std::string> Names;
	int Lines = 0;
	for (const TTCalls::Group& G : TTCalls::All())
	{
		CHECK(Names.insert(G.Name).second && G.Count > 0 && G.Gap >= 0.0, "each group once");
		for (int K = 1; K <= G.Count; ++K, ++Lines) CHECK(Has(G.Name + std::to_string(K)), (G.Name + std::to_string(K) + " was recorded").c_str());
		CHECK(!Has(G.Name + std::to_string(G.Count + 1)), "nothing was recorded that is never heard");
	}
	CHECK(Lines > 480, "there is a lot to hear");
	for (int R = 0; R < TTFolk::Roles; ++R) for (const bool bWoman : {false, true})
	{
		const TTFolk::Role Who = static_cast<TTFolk::Role>(R);
		if (bWoman && Who == TTFolk::Role::Busker) continue; // the musicians are men
		for (const char* What : {"Fear", "Hurt", "Down", "Boom", "Pass"}) CHECK(TTCalls::Find(TTCalls::StreetVoice(Who, bWoman) + What), "everybody has words for every moment");
	}
	for (int K = 0; K < TTHouse::Kinds; ++K) for (const char* What : {"Fear", "Hurt", "Down", "Wall"}) CHECK(TTCalls::Find(std::string(TTFolk::KeeperOf(static_cast<TTHouse::Kind>(K)).Voice) + What), "and every keeper");
	for (const char* What : {"P_Halt", "P_Lost", "P_Got", "P_Fire", "P_Hurt", "P_Down", "P_Boom", "P_Chat", "C_Fear"}) for (const bool bWoman : {false, true}) CHECK(TTCalls::Find(TTCalls::BySex(What, bWoman)), "officers are women and men");
	for (int T = 0; T < TTCalls::BotVoices; ++T) CHECK(TTCalls::Find(std::string(TTCalls::BotVoice(T)) + "Wall"), "machines mind their walls");
	for (const char* Voice : {"H_", "HM_"}) for (const char* What : {"Throw", "Break", "Reload"}) CHECK(TTCalls::Find(std::string(Voice) + What) && TTCalls::ChannelOf(std::string(Voice) + What) == 2, "the player speaks beside the others");

	std::set<std::string> Steps = {TTSteps::Rubble};
	for (int T = 0; T < TTStory::TierCount; ++T) Steps.insert(TTSteps::InMaze(T));
	for (int K = 0; K < TTHouse::Kinds; ++K) Steps.insert(TTSteps::InHouse(static_cast<TTHouse::Kind>(K)));
	for (int K = 0; K < TTMap::Count; ++K) for (const bool bGrass : {false, true}) Steps.insert(TTSteps::Outside(TTMap::At(K), bGrass));
	for (const bool bZombie : {false, true}) for (const bool bMachine : {false, true})
	{
		const TTSteps::Tread T = TTSteps::TreadOf(bMachine, bZombie);
		if (T.Step) Steps.insert(T.Step);
		CHECK((T.Step == nullptr) == (!bZombie && !bMachine) && T.Stride > 40.0 && T.Loud > 0.1 && T.Loud <= 0.6, "only people sound like the ground");
	}
	CHECK(Steps.size() == 11, "nine grounds, feet of metal and feet that drag");
	for (int K = 0; K < TTMap::Count; ++K) CHECK((std::string(TTSteps::Outside(TTMap::At(K), false)) == "S_Wet") == (TTMap::At(K).View.Weather == TTMap::Air::Rain), "it splashes where it rains");
	{
		// A shot at what stands in a room sounds of wood, one at the wall, at the floor or above a table does not.
		int Things = 0;
		for (int K = 0; K < 12; ++K) for (int Level = 0; Level < 2; ++Level)
		{
			TTHouse::House H;
			H.At = {K * 4000.0, -3000.0};
			H.SizeX = 1400.0 + 40.0 * K;
			H.SizeY = 1300.0 + 30.0 * K;
			H.Floors = 3 + K % 4;
			H.Style = K % 4;
			H.Pick = 977 * K + 13;
			const TTHouse::Room Room(H, Level);
			for (const TTHouse::Piece& P : Room.Inside)
			{
				const TTHouse::Box B = P.Space();
				const bool bWood = P.What != TTHouse::Thing::Stairs && P.What != TTHouse::Thing::Plant;
				Things += bWood;
				if (bWood) CHECK(Room.OnWood({B.X0, P.At.Y}, B.Z1 * 0.5) && Room.OnWood(P.At, B.Z1) && !Room.OnWood(P.At, B.Z1 + 20.0) && !Room.OnWood(P.At, 0.0), "wood");
			}
			CHECK(!Room.OnWood({H.At.X - Room.H.SizeX * 0.5 + 5.0, H.At.Y}, 260.0), "a wall is no wood");
		}
		CHECK(Things > 10, "rooms are furnished");
	}
	for (const std::string& Step : Steps) CHECK(Has(Step) && Has(Step + "2") && Has(Step + "3"), "and three steps for each");
	CHECK(TTSteps::IsHard("S_Tile") && TTSteps::IsHard("S_Rubble") && !TTSteps::IsHard("S_Snow"), "shells ring where it is hard");
	CHECK(std::string(TTSteps::Outside(TTMap::At(1), false)) == "S_Snow" && std::string(TTSteps::Outside(TTMap::At(4), true)) == "S_Sand" && std::string(TTSteps::Outside(TTMap::At(11), true)) == "S_Sand" && std::string(TTSteps::Outside(TTMap::At(12), false)) == "S_Step" && std::string(TTSteps::Outside(TTMap::At(0), true)) == "S_Grass", "winter, desert and lawn");
}

static void TestStreet()
{
	using namespace TTStreet;
	std::set<int> Seen[4];
	int Windows = 0, WithSign = 0, WithPoster = 0, Low = 0, WithBoard = 0;
	for (int I = 0; I < 16; ++I)
		for (int J = 0; J < 16; ++J)
		{
			const uint32_t House = TTLogic::Hash(I, J, 1337);
			for (int Side = 0; Side < 2; ++Side)
			{
				for (int Bay = 0; Bay < 4; ++Bay)
				{
					const int Shop = ShopAt(House, Side, Bay), Poster = PosterAt(House, Side, Bay);
					CHECK((Shop >= -1 && Shop < Shops && Poster >= -1 && Poster < Posters), "street");
					CHECK((Shop < 0 || Poster < 0), "a window with a name keeps its view");
					CHECK(((Shop < 0) != (ShopAt(House, Side, Bay + 1) < 0)), "every other window has a name");
					++Windows;
					WithSign += Shop >= 0;
					WithPoster += Poster >= 0;
					Seen[0].insert(Shop);
					Seen[1].insert(Poster);
				}
				CHECK((StopPoster(House, Side) >= 0 && StopPoster(House, Side) < Posters), "street");
				Seen[3].insert(StopPoster(House, Side));
			}
			CHECK((StopPoster(House, 0) != StopPoster(House, 1)), "two different posters at a bus stop");
			CHECK((BoardAt(House, 10) == -1), "no billboard where nobody can read it");
			const int Board = BoardAt(House, 5);
			CHECK((Board >= -1 && Board < Boards && BoardSide(House) >= 0 && BoardSide(House) < 2), "street");
			Seen[2].insert(Board);
			++Low;
			WithBoard += Board >= 0;
		}
	CHECK((Seen[0].size() == Shops + 1 && Seen[1].size() == Posters + 1 && Seen[2].size() == Boards + 1 && Seen[3].size() == Posters), "every drawing is used");
	CHECK((WithSign * 2 == Windows && WithPoster * 5 > Windows && WithPoster * 5 < Windows * 2 && WithBoard * 4 > Low && WithBoard * 2 < Low), "neither empty nor crowded");

	auto Apart = [](const std::vector<Cell>& Cells)
	{
		for (size_t A = 0; A < Cells.size(); ++A)
		{
			const Cell& P = Cells[A];
			CHECK((P.U >= 0 && P.V >= 0 && P.W > 0 && P.H > 0 && P.U + P.W <= 1 && P.V + P.H <= 1), "inside the picture");
			for (size_t B = A + 1; B < Cells.size(); ++B)
			{
				const Cell& Q = Cells[B];
				CHECK((P.U + P.W <= Q.U || Q.U + Q.W <= P.U || P.V + P.H <= Q.V || Q.V + Q.H <= P.V), "drawings do not overlap");
			}
		}
	};
	std::vector<Cell> Signs, Sheets, Icons;
	for (int K = 0; K < Shops; ++K) Signs.push_back(ShopCell(K));
	for (int K = 0; K < Boards; ++K) Signs.push_back(BoardCell(K));
	for (int K = 0; K < Posters; ++K) Sheets.push_back(PosterCell(K));
	for (int K = 0; K < TTWardrobe::ItemCount; ++K) Icons.push_back(ThingIcon(K));
	for (int K = 0; K < TTWeapons::PlayerWeaponCount; ++K) Icons.push_back(WeaponIcon(K));
	Apart(Signs);
	Apart(Sheets);
	Apart(Icons);
}

static void TestShare()
{
	using namespace TTShare;
	const std::string T = Text(3, 5, 102.9, TTStory::Rank::S, 2350);
	CHECK(T == "I brought the coin out of vault 3 in 1:42 on NORMAL 1: rank S, 2350 points. Can you beat that? #TimeTorch", T.c_str());
	CHECK(Text(999, 24, 3599.0, TTStory::Rank::S, 9999999).size() + 24 <= 280, "fits into one post, with the link");
	CHECK(Encode("a b&c#d?=%/\xEA\xB0\x80") == "a%20b%26c%23d%3F%3D%25%2F%EA%B0%80", "nothing breaks the address");
	for (const Site& S : Sites)
	{
		const std::string L = Link(S, T);
		CHECK(L.rfind("https://", 0) == 0 && L.find(' ') == std::string::npos && L.find('#') == std::string::npos && L.find(Encode(Page)) != std::string::npos, "a safe address with the game in it");
		CHECK((L.find(Encode(T)) != std::string::npos) == (S.TextKey != nullptr), "the text, where the network takes one");
	}
	CHECK(MayPost(TTStory::Audience::OldEnough) && !MayPost(TTStory::Audience::Unknown), "networks only for who is old enough");
}

static void TestPhoto()
{
	using namespace TTPhoto;
	std::set<std::string> Names;
	for (int P = 0; P < PoseCount; ++P)
	{
		Names.insert(Poses[P].Name);
		for (int V = 0; V < ViewCount; ++V)
		{
			for (int Left = 0; Left < 2; ++Left)
			{
				const Arm& A = ArmFor(P, V, Left == 1);
				const double Long = std::sqrt(A.Ahead * A.Ahead + A.Out * A.Out + A.Up * A.Up);
				CHECK(Long < 0.536 && (!IsUsed(A) || Long > 0.2), "the hand is within reach of the arm");
				CHECK(!IsUsed(A) || A.ElbowAhead != 0 || A.ElbowOut != 0 || A.ElbowUp != 0, "the elbow points somewhere");
			}
			CHECK((&ArmFor(P, V, true) == &HoldsCamera) + (&ArmFor(P, V, false) == &HoldsCamera) == (V == Selfie), "one hand holds the camera of a selfie");
			CHECK((&ArmFor(P, V, true) == &LiftsTorch) == (Poses[P].bTorch && V != Selfie) && &ArmFor(P, V, false) != &LiftsTorch, "the torch is beside the head where there is room");
			for (int K = 0; K < 4; ++K)
			{
				const bool bExplorer = K & 1, bRoyale = K & 2;
				CHECK(!IsAllowed(P, V, bExplorer, bRoyale) || (!(Poses[P].bTorch && bRoyale) && !(Poses[P].bWeapon && bExplorer)), "no torch in a match, no weapon for explorers");
				const int Kept = NextPose(P, 0, V, bExplorer, bRoyale);
				CHECK(IsAllowed(Kept, V, bExplorer, bRoyale) && (Kept == P) == IsAllowed(P, V, bExplorer, bRoyale), "a pose stays unless this view cannot have it");
				if (Kept == P) CHECK(NextPose(NextPose(P, 1, V, bExplorer, bRoyale), -1, V, bExplorer, bRoyale) == P, "there and back");
			}
		}
	}
	CHECK((int)Names.size() == PoseCount, "every pose has a name of its own");
	Moment M;
	M.Vault = 3; M.Level = 5;
	CHECK(Title(M) == "VAULT 3: ON THE WAY" && Under(M) == "NORMAL 1", Title(M).c_str());
	M.bInMaze = M.bCoin = true;
	CHECK(Title(M) == "VAULT 3: THE COIN IS MINE", Title(M).c_str());
	M.bSecured = true; M.Rank = (int)TTStory::Rank::S; M.Points = 2350;
	CHECK(Title(M) == "VAULT 3 SECURED: RANK S" && Under(M) == "NORMAL 1, 2350 points", Under(M).c_str());
	M.bRoyale = true; M.Alive = 7; M.Crowd = 500;
	CHECK(Title(M) == "STILL STANDING: 7 RIVALS LEFT" && Under(M) == "NORMAL 1, battle royale with 500 rivals", Under(M).c_str());
	CHECK(Words(M).size() + 80 <= 280 && Words(M).find("#TimeTorch") != std::string::npos, "fits into one post, with the link");
	M.bWon = true;
	CHECK(Title(M) == "THE LAST ONE STANDING", Title(M).c_str());
	CHECK(Date(2026, 12, 26, 9, 5) == "26 December 2026, 09:05", Date(2026, 12, 26, 9, 5).c_str());
}

static void TestZombies()
{
	using namespace TTZombie;
	std::set<std::string> Ids;
	for (int L = 0; L < TTStory::LevelCount; ++L)
		for (int V = 1; V <= 20; ++V)
		{
			const auto Crowd = Horde(V, L);
			const TTStory::Difficulty D = SkillFor(V, L), Machines = TTStory::ForVault(V, L);
			CHECK((int)Crowd.size() == D.Robbers && D.Robbers >= Machines.Robbers && D.Robbers <= std::max(MostInMaze, Machines.Robbers), "a crowd, but not more than the computer can move");
			CHECK(Crowd.front() == RobberType::Boss && std::count(Crowd.begin(), Crowd.end(), RobberType::Boss) <= TTStory::LevelFor(L).Elites, "the giant is next to the coin");
			for (RobberType T : Crowd) CHECK(TTWeapons::Spec(Spec(T).Gun).MagSize == 0, "nobody of them shoots");
			// Who walks can get away from the slow ones, who runs from all but the hardest quick ones.
			CHECK(Spec(RobberType::Thug).RunSpeed * D.Speed < 680.0, "the slow ones can be left behind");
		}
	CHECK(Spec(RobberType::Thug).RunSpeed < 360.0 && Spec(RobberType::Rusher).RunSpeed > 360.0, "walking is enough for the slow ones only");
	int Health = 0, Guns = 0;
	for (int K = 0; K < 40; ++K) { const Loot X = LootOf(K, RobberType::Thug); Health += X.Amount > 0 && X.bHealth; Guns += X.Amount > 0 && !X.bHealth; }
	CHECK(Health == 10 && Guns == 25, "every fourth has a medkit, half of them ammunition and every eighth a grenade");
	for (int M = 0; M < (int)TTStory::Moment::Count; ++M)
		for (int V = 1; V <= 20; ++V)
		{
			for (const TTStory::Line& X : LinesFor(true, (TTStory::Moment)M, V, false, 0)) if (HasLines((TTStory::Moment)M)) Ids.insert(X.Id);
			const auto Plain = LinesFor(false, (TTStory::Moment)M, V, false, 1), Same = TTStory::Lines((TTStory::Moment)M, V, false, 1);
			CHECK(Plain.size() == Same.size() && std::string(Plain.front().Id) == Same.front().Id, "the heist keeps its words");
		}
	for (const std::string& Id : Ids) CHECK(Id.rfind("Dead", 0) == 0, "their own recordings");
	CHECK(Ids.size() == 14, "all lines are used");
	CHECK(OwnLines(TTStory::Moment::Guard, 1).empty() && !IsSpoken(TTStory::Lesson::Aim) && IsSpoken(TTStory::Lesson::Torch), "nobody speaks of machines");
}

static void TestRoyale()
{
	using namespace TTRoyale;
	CHECK(CrowdFor(100) == 100 && CrowdFor(50) == 50 && CrowdFor(0) == 50 && CrowdFor(77) == 50 && CrowdFor(150) == 150 && CrowdFor(200) == 200 && CrowdFor(300) == 300 && CrowdFor(500) == 500 && CrowdFor(1000) == 1000 && CrowdFor(1500) == 1500 && CrowdFor(250) == 50, "50 to 1500");
	CHECK(NextCrowd(1500, 1) == 50 && NextCrowd(50, -1) == 1500 && NextCrowd(1000, 1) == 1500 && NextCrowd(500, 1) == 1000 && NextCrowd(200, 1) == 300 && NextCrowd(50, 1) == 100, "around");
	CHECK(!bTorchBurns, "no Time Torch here");
	for (int L = 0; L < TTStory::LevelCount; ++L)
	{
		const std::string About = AboutLevel(L, 100);
		CHECK(About.find("against 100") != std::string::npos && About.find("torch") == std::string::npos && About.find("maze") == std::string::npos && About.size() < 200 && About.find("health") != std::string::npos, "what a level means here");
	}
	for (int M = 0; M < (int)Moment::Count; ++M) for (int T = 0; T < TurnsOf((Moment)M); ++T) for (const TTStory::Line& X : LinesFor((Moment)M, T))
		CHECK(std::string(X.Text).find("torch") == std::string::npos, "nobody speaks of the torch here");
	for (int Crowd : Crowds)
	{
		double Before = FirstRadius + 1.0;
		const Vec2 Final(12000.0, -6000.0);
		for (double T = 0.0; T < RingSeconds(Crowd) + 20.0; T += 0.5)
		{
			const Ring R = RingAt(T, Crowd, Final);
			CHECK(R.Radius <= Before + 1e-6 && R.NextRadius <= R.Radius + 1e-6, "the ring never grows");
			CHECK((R.NextMiddle - R.Middle).Length() + R.NextRadius <= R.Radius + 1.0, "the next circle lies inside");
			Before = R.Radius;
		}
		CHECK(std::fabs(Before - 1500.0) < 1e-6, "at the end 15 m");
	}
	Skill Last = SkillFor(0);
	for (int L = 0; L < TTStory::LevelCount; ++L)
	{
		const Skill S = SkillFor(L);
		CHECK(L == 0 || (S.PlayerWeight < Last.PlayerWeight && S.Truce < Last.Truce && S.Hearing > Last.Hearing && S.Stroll > Last.Stroll && S.Rest < Last.Rest && S.Dodge >= Last.Dodge && S.Flee >= Last.Flee && S.Follow >= Last.Follow && S.Weakest >= Last.Weakest), "every level is harder than the one before");
		Last = S;
		CHECK(AboutLevel(L, 1000).find("500 machines and 500 zombies") != std::string::npos && AboutLevel(L, 1000).size() < 220, "a thousand are two crowds");
		CHECK(AboutLevel(L, 1500).find("500 machines, 500 zombies and 500 people") != std::string::npos && AboutLevel(L, 1500).size() < 240, "and 1500 are three");
		for (int Crowd : Crowds)
		{
			int Kings = 0, Rifles = 0;
			for (int K = 0; K < Crowd; ++K) { Kings += TypeFor(K, Crowd, L) == RobberType::Boss; Rifles += TypeFor(K, Crowd, L) == RobberType::Rifleman; }
			CHECK(Kings == TTStory::LevelFor(L).Elites * Crowd / 50 && Rifles * 2 < Crowd, "a mixed crowd");
			Match M;
			M.Begin(L + 1, Crowd, L, StartFor(L + 1));
			int Dead = 0, Giants = 0, Runners = 0, Folk[Characters] = {}, Persons = 0;
			for (const Rival& R : M.Rivals) if (R.Who != Nobody) { ++Persons; ++Folk[R.Who]; CHECK(!R.bZombie && R.Type != RobberType::Boss, "a person is no zombie"); }
			CHECK(Persons == (Crowd == 1500 ? 500 : 0) && (Persons == 0 || *std::min_element(Folk, Folk + Characters) >= 41), "500 people among 1500, and as many of every character");
			for (const Rival& R : M.Rivals) if (R.bZombie) { ++Dead; Giants += R.Type == RobberType::Boss; Runners += R.Type == RobberType::Rusher; CHECK(TTWeapons::Spec(SpecOf(R).Gun).MagSize == 0, "no zombie has a weapon"); }
			CHECK(Dead == (Crowd >= 1000 ? 500 : 0) && Dead == M.Zombies && Giants * 5 <= Dead && Runners * 3 <= Dead, "500 zombies among a thousand, none among fewer");
			CHECK(ScoreFor(1, Crowd, 5, L) > ScoreFor(2, Crowd, 5, L) && ScoreFor(2, Crowd, 5, L) > ScoreFor(Crowd, Crowd, 5, L), "a better place gives more points");
		}
	}
	// A whole match on every level with every crowd, the largest ones first.
	auto Play = [](int L, int Crowd)
	{
		Match M;
		const Vec2 Start = StartFor(L * 31 + Crowd);
		M.Begin(L * 31 + Crowd, Crowd, L, Start);
		CHECK((int)M.Rivals.size() == Crowd && M.Alive == Crowd, "everybody is there");
		for (const Rival& R : M.Rivals) CHECK((R.At - Start).Length() > 6500.0, "nobody next to the player");
		// The player does nothing and is not there: the others find an end by themselves.
		M.PlayerFalls();
		int Alive = Crowd, Wrong = 0;
		double T = 0.0;
		for (; T < 900.0 && M.Alive > 1 && (M.Alive > M.Zombies || M.Alive > 12); T += 0.5)
		{
			M.Update(0.5);
			Wrong += M.Alive > Alive;
			Alive = M.Alive;
			M.Events.clear();
			for (const Rival& R : M.Rivals) Wrong += !std::isfinite(R.At.X + R.At.Y) || std::fabs(R.At.X) > TTLogic::HalfExtent + 100.0 || std::fabs(R.At.Y) > TTLogic::HalfExtent + 100.0;
		}
		CHECK(Wrong == 0, "nobody leaves the city or comes back");
		// Zombies leave each other alone: a few of them may be what the player has to finish.
		CHECK((M.Alive <= 1 || (M.Alive == M.Zombies && M.Alive <= 12)) && T > 100.0 && T < RingSeconds(Crowd) + 120.0, "no match is over at once, none takes forever");
		CHECK(M.Place == Crowd + 1, "the place of the player stays");
	};
	std::vector<std::pair<int, int>> Matches;
	for (int Crowd : {1500, 1000, 500, 300, 200, 150, 100, 50}) for (int L = 0; L < TTStory::LevelCount; ++L) Matches.push_back({L, Crowd});
	InTurns(Matches.size(), [&](size_t N) { Play(Matches[N].first, Matches[N].second); });
	CHECK(RankFor(1, 50) == TTStory::Rank::S && RankFor(5, 50) == TTStory::Rank::A && RankFor(16, 50) == TTStory::Rank::B && RankFor(17, 50) == TTStory::Rank::C, "ranks");
	std::set<std::string> Ids;
	for (int M = 0; M < (int)Moment::Count; ++M)
		for (int T = 0; T < 6; ++T)
			for (const TTStory::Line& X : LinesFor((Moment)M, T)) Ids.insert(X.Id);
	CHECK(Ids.size() == 11, "all lines are used");
	for (const std::string& Id : Ids) CHECK(Id.rfind("Roy", 0) == 0, "their own recordings");
}

/** The picture of the Windows version: AUTO finds a quality that is fast enough and does not swing between two of them. */
static void TestSecondChance()
{
	for (int L = 0; L < TTStory::LevelCount; ++L)
	{
		const bool bUpper = TTStory::LevelFor(L).bStaysHome;
		CHECK(TTStory::StaysHome(L, 0) == bUpper && TTStory::StaysHome(L, 1) == bUpper, "the first two tries meet the whole crew, except on the upper levels");
		CHECK(TTStory::StaysHome(L, 2) && TTStory::StaysHome(L, 9), "from the third try on nobody has to beat the same machine again");
	}
}

static void TestPicture()
{
	using namespace TTPicture;
	CHECK(Budget(60) == 1000.0 / 60 && Budget(0) == Budget(144) && Budget(30) == 1000.0 / 30, "a frame has the time of the limit, at least that of 60 pictures");
	for (int K = 0; K < Count; ++K)
	{
		const Quality& Q = Qualities[K];
		CHECK(Q.Sharpness >= 50.0 && Q.Sharpness <= 100.0 && Q.Shadows >= 1 && Q.Cost >= 1.0, "every quality keeps shadows and a readable picture");
		CHECK(K == 0 || (Q.Cost > Qualities[K - 1].Cost && Q.Sharpness > Qualities[K - 1].Sharpness), "a finer quality costs more");
		CHECK(Fitting(K, 0.0, 16.7) == K && Fitting(K, 16.7, 16.7) == K && Fitting(K, 18.5, 16.7) == K, "what is nearly fast enough stays");
	}
	CHECK(Fitting(Best, 200.0, 16.7) == 0 && Fitting(0, 200.0, 16.7) == 0, "a very slow computer gets the simplest picture at once");
	CHECK(Fitting(0, 1.0, 16.7) == Best, "a fast computer gets the finest one");
	CHECK(Fitting(-3, 200.0, 16.7) == 0 && Fitting(99, 5.0, 16.7) == Best, "a damaged value does no harm");
	// Computers of every speed, starting with every quality, at every frame limit: it comes to rest, and what it chose is fast enough or the simplest.
	for (const int Limit : {30, 60, 144, 0})
	{
		for (int Start = 0; Start < Count; ++Start)
		{
			for (double Speed = 0.5; Speed < 80.0; Speed *= 1.03)
			{
				const double Time = Budget(Limit);
				int Now = Start, Changes = 0;
				for (int Look = 0; Look < 12; ++Look)
				{
					// The measured time is up to a tenth away from the table.
					const int Next = Fitting(Now, Speed * Qualities[Now].Cost * (Look % 2 ? 1.1 : 0.9), Time);
					Changes += Next != Now;
					Now = Next;
				}
				CHECK(Changes <= 2, "the quality comes to rest");
				CHECK(Now == 0 || Speed * Qualities[Now].Cost * 0.9 <= Time * 1.15, "the quality is fast enough");
			}
		}
	}
	// An hour of play on a computer that also does other work: single slow moments change nothing, long ones do so only a few times.
	for (double Speed = 0.5; Speed < 80.0; Speed *= 1.1)
	{
		Watch Calm;
		int CalmChanges = 0;
		for (int Look = 0; Look < 500; ++Look)
		{
			CalmChanges += Calm.Look(Speed * Qualities[Calm.Now].Cost * (Look % 7 == 3 ? 12.0 : 1.0), Budget(60));
		}
		CHECK(CalmChanges <= 1, "one slow moment does not change the picture");
		CHECK(Calm.Now == 0 || Speed * Qualities[Calm.Now].Cost <= Budget(60) * 1.15, "the quality of a session is fast enough");
		Watch Busy;
		int BusyChanges = 0;
		for (int Look = 0; Look < 500; ++Look)
		{
			BusyChanges += Busy.Look(Speed * Qualities[Busy.Now].Cost * (Look / 5 % 2 ? 9.0 : 1.0), Budget(60));
		}
		CHECK(BusyChanges <= 6, "the picture does not go up and down all the time");
		const int Before = Busy.Now;
		Busy.Look(Speed * Qualities[Busy.Now].Cost, Budget(30));
		CHECK(Busy.Now >= Before && Busy.Ceiling == Best, "another frame limit is another chance");
	}
}

int main(int argc, char** argv)
{
	std::printf("Time Torch offline logic tests\n");
	// None of them needs another one, so they share the processor. -Times: how long each of them takes. Names of tests: only these.
	const bool bTimes = argc > 1 && std::string(argv[1]) == "-Times";
	std::vector<std::pair<const char*, std::function<void()>>> All = {
		{"TestGrid", TestGrid},
		{"TestMaps", TestMaps},
		{"TestWanted", TestWanted},
		{"TestSpread", TestSpread},
		{"TestHeist", TestHeist},
		{"TestSpokenLessons", TestSpokenLessons},
		{"TestTutorialParts", TestTutorialParts},
		{"TestHero", TestHero},
		{"TestWardrobe", TestWardrobe},
		{"TestStreet", TestStreet},
		{"TestHouses", TestHouses},
		{"TestWindows", TestWindows},
		{"TestMinds", TestMinds},
		{"TestTrims", TestTrims},
		{"TestBlast", TestBlast},
		{"TestBreach", TestBreach},
		{"TestCalls", TestCalls},
		{"TestFolk", TestFolk},
		{"TestBag", TestBag},
		{"TestErrands", TestErrands}, {"TestTalk", TestTalk}, {"TestTale", TestTale},
		{"TestShare", TestShare},
		{"TestPhoto", TestPhoto},
		{"TestZombies", TestZombies},
		{"TestRoyale", TestRoyale},
		{"TestPicture", TestPicture},
		{"TestSecondChance", TestSecondChance},
		{"TestSteering", TestSteering},
		{"TestMaze", TestMaze},
		{"TestLevelMazes", TestLevelMazes},
		{"TestJobs", TestJobs},
		{"TestWeapons", TestWeapons},
		{"TestTorch", TestTorch},
		{"TestKinds", TestKinds}, {"TestFeats", TestFeats}, {"TestKeys", TestKeys}, {"TestRules", TestRules}, {"TestCars", TestCars}, {"TestFaces", TestFaces},
		{"TestProgress", TestProgress},
		{"TestStory", TestStory},
		{"TestAge", TestAge},
		{"TestEnglishOnly", TestEnglishOnly},
	};
	for (double Dt : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0}) All.push_back({"TestVehicle", [Dt]() { TestVehicleAt(Dt); TestSuspension(Dt); }});
	std::set<std::string> Only;
	for (int K = 1; K < argc; ++K) if (*argv[K] != '-') Only.insert(argv[K]);
	if (!Only.empty()) All.erase(std::remove_if(All.begin(), All.end(), [&](const auto& T) { return !Only.count(T.first); }), All.end());
	InTurns(All.size(), [&](size_t N)
	{
		const auto Begin = std::chrono::steady_clock::now();
		All[N].second();
		if (bTimes) std::printf("%s: %.1f s\n", All[N].first, std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count());
	});
	std::printf("%d checks, %d failures\n", GChecks.load(), GFailures.load());
	return GFailures == 0 ? 0 : 1;
}
