// Unreal automation tests (Session Frontend > Automation, filter "TimeTorch").
// The same rules are covered more exhaustively, without the engine, by Tests/Offline/logic_tests.cpp.
#include "Misc/AutomationTest.h"
#include "TTCoreLogic.h"
#include "TTMazeLogic.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTGridTest, "TimeTorch.Logic.Grid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTGridTest::RunTest(const FString& Parameters)
{
	const TTLogic::Vec2 Lane = TTLogic::LanePoint(TTLogic::Node(4, 4), TTLogic::Node(5, 4), 0.5);
	TestEqual(TEXT("Lane +X drives on the +Y (right) side"), Lane.Y, TTLogic::LaneOffset);
	const std::vector<TTLogic::Node> Path = TTLogic::ShortestPath(TTLogic::Node(0, 0), TTLogic::Node(8, 8));
	TestEqual(TEXT("Corner to corner path length"), static_cast<int32>(Path.size()), 17);
	for (int32 D = 0; D < 4; ++D)
	{
		for (const int Exit : TTLogic::ValidExits(TTLogic::Node(4, 4), D))
		{
			TestNotEqual(TEXT("No U-turn at a 4-way intersection"), Exit, TTLogic::Opposite(D));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTWantedTest, "TimeTorch.Logic.Wanted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTWantedTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Unwitnessed shots"), TTLogic::ApplyCrime(0, TTLogic::Crime::ShotsFired, false), 0);
	TestEqual(TEXT("Witnessed shots"), TTLogic::ApplyCrime(0, TTLogic::Crime::ShotsFired, true), 1);
	TestEqual(TEXT("Cop assault"), TTLogic::ApplyCrime(0, TTLogic::Crime::CopAssault, false), 2);
	TestEqual(TEXT("Clamped"), TTLogic::ApplyCrime(3, TTLogic::Crime::CopKilled, true), 3);
	TestTrue(TEXT("Officers shoot from level 2"), !TTLogic::PoliceMayShoot(1) && TTLogic::PoliceMayShoot(2));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTVehicleTest, "TimeTorch.Logic.Vehicle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTVehicleTest::RunTest(const FString& Parameters)
{
	TTLogic::TireInput In;
	In.VLat = 100000.0;
	In.NormalLoad = 1000.0;
	const TTLogic::TireForce F = TTLogic::ComputeTire(In);
	TestTrue(TEXT("Friction circle"), FMath::Abs(F.Lat) <= In.Mu * In.NormalLoad + 1e-6);
	TestTrue(TEXT("Steer right towards a target on the right"),
		TTLogic::SteerTowards(TTLogic::Vec2(0, 0), TTLogic::Vec2(1, 0), TTLogic::Vec2(1000, 300)) > 0.0);
	TestEqual(TEXT("Never reverse while slowing"), TTLogic::ThrottleForSpeed(0.0, 40.0), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTMazeTest, "TimeTorch.Logic.Maze",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTMazeTest::RunTest(const FString& Parameters)
{
	const TTMaze::Maze M = TTMaze::Generate(2026);
	const std::vector<int> Dist = TTMaze::Distances(M, M.Entrance);
	bool bAllReachable = true;
	for (const int D : Dist)
	{
		bAllReachable &= D >= 0;
	}
	TestTrue(TEXT("Every maze cell is reachable"), bAllReachable);
	TestTrue(TEXT("Entrance opens to the outside"), M.IsOpen(M.Entrance, 2));
	const std::vector<TTMaze::Cell> Robbers = TTMaze::PlaceRobbers(M, 10, 2026);
	TestEqual(TEXT("Ten robbers"), static_cast<int32>(Robbers.size()), 10);
	TestEqual(TEXT("Guard next to the box"), TTMaze::Manhattan(Robbers[0], M.Box), 1);
	TTWeapons::Ammo A = TTWeapons::StartingAmmo(TTWeapons::Weapon::Shotgun);
	TTWeapons::TryFire(A, TTWeapons::Weapon::Shotgun);
	TTWeapons::Reload(A, TTWeapons::Weapon::Shotgun);
	TestEqual(TEXT("Shotgun reload refills from reserve"), A.Mag, 6);
	return true;
}

#endif
