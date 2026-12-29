// Plays the vaults by itself and reports how hard every level is. Scripts/balance_test.ps1 runs it without drawing,
// faster than real time. The player it imitates knows the way, but needs time to react and does not aim perfectly.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TTBreach.h"
#include "TTGameMode.h"
#include "TTMazeMission.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStoryDirector.h"

namespace
{
	struct FBalance
	{
		FAutomationTestBase* Test = nullptr;
		UWorld* World = nullptr;
		ATTGameMode* GM = nullptr;
		ATTPlayerController* PC = nullptr;
		FRandomStream Rng{20261216};
		int32 Level = TTStory::NormalLevel;
		int32 Runs = 2;
		int32 MaxTries = 8;
		int32 Only = 0;        // one vault (1 to 5) instead of all
		int32 First = 0;       // begins with this maze: to look at one again

		int32 Vault = 0;
		int32 Run = 0;
		int32 Tries = 0;
		double Clock = 0.0;    // the player's own time in this run
		double NextTrace = 0.0;
		double RunTime = 0.0;  // over all tries
		double TryBegan = 0.0;
		bool bWaiting = false;
		int32 Cleared = 0, Played = 0, SumTries = 0, FirstTry = 0;
		int32 DownBefore = 0, DownAfter = 0, GateShut = 0; // why tries failed: shot before or with the coin, or too late at the gate
		int32 AllBefore = 0, AllAfter = 0, AllShut = 0;
		bool bCarried = false;
		double GateLeft = -1.0; // seconds to spare at the gate
		double SumShare = 0.0;

		TSet<FKey> Down;
		TWeakObjectPtr<ATTRobber> Enemy;
		float EnemyHealth = 0.f;
		double LastHit = 0.0, MoveUntil = 0.0;
		TTMaze::Cell Goal0, LastTo;
		int32 GoalFor = -1;
		bool bGoal = false;
		double EnemySince = 0.0, LastEnemy = -100.0, NextAim = 0.0, NextClick = 0.0, NextPath = 0.0;
		FVector2D AimError = FVector2D::ZeroVector;
		std::vector<TTMaze::Cell> Path;
		size_t At = 0;

		ATTPlayerCharacter* Player() const { return GM->GetPlayerCharacter(); }

		void Hold(const FKey& Key, bool bDown)
		{
			if (Down.Contains(Key) == bDown)
			{
				return;
			}
			if (bDown) Down.Add(Key); else Down.Remove(Key);
			PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f));
		}

		void Release()
		{
			for (const FKey& Key : Down.Array()) Hold(Key, false);
		}

		ATTRobber* FindEnemy() const
		{
			ATTRobber* Best = nullptr;
			float Nearest = 2600.f;
			const FVector Eye = Player()->GetActorLocation() + FVector(0.f, 0.f, 60.f);
			for (TActorIterator<ATTRobber> It(World); It; ++It)
			{
				if (It->IsDead() || It->IsActorBeingDestroyed()) continue;
				const float Dist = FVector::Dist(It->GetActorLocation(), Eye);
				FHitResult Hit;
				if (Dist < Nearest && !World->LineTraceSingleByObjectType(Hit, Eye, It->GetAimPoint(), TT::StaticObjects()))
				{
					Nearest = Dist;
					Best = *It;
				}
			}
			return Best;
		}

		void Turn(const FRotator& To, double Dt, float Speed)
		{
			PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), To, static_cast<float>(Dt), Speed));
		}

		void Fight(ATTRobber* R, double Dt)
		{
			if (Enemy.Get() != R)
			{
				Enemy = R;
				EnemySince = LastHit = Clock;
				EnemyHealth = R->GetHealth();
			}
			if (R->GetHealth() < EnemyHealth)
			{
				EnemyHealth = R->GetHealth();
				LastHit = Clock;
			}
			if (Clock - LastHit > 4.0)
			{
				MoveUntil = Clock + 2.5; // something is in the way: try from another place
				LastHit = Clock + 2.5;
			}
			LastEnemy = Clock;
			Path.clear();
			Hold(EKeys::LeftShift, false);
			Hold(EKeys::W, false);
			Hold(EKeys::RightMouseButton, true);
			// Steps from side to side while shooting; the torch burns whenever it can.
			Hold(EKeys::D, FMath::Fmod(Clock, 1.8) < 0.9);
			Hold(EKeys::A, FMath::Fmod(Clock, 1.8) >= 0.9);
			Hold(EKeys::Q, true);
			// The best weapon that has ammunition for this distance.
			const float Dist = FVector::Dist(R->GetActorLocation(), Player()->GetActorLocation());
			auto Has = [this](TTWeapons::Weapon W) { return Player()->OwnsWeapon(W) && Player()->GetAmmo(W).Mag + Player()->GetAmmo(W).Reserve > 0; };
			const TTWeapons::Weapon Best = Has(TTWeapons::Weapon::Shotgun) && Dist < 700.f ? TTWeapons::Weapon::Shotgun : Has(TTWeapons::Weapon::Rifle) ? TTWeapons::Weapon::Rifle
				: Has(TTWeapons::Weapon::SMG) && Dist < 1800.f ? TTWeapons::Weapon::SMG : TTWeapons::Weapon::Pistol;
			static const FKey Slots[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four};
			for (int32 K = 0; K < 4; ++K) Hold(Slots[K], K == static_cast<int32>(Best) && Player()->GetCurrentWeapon() != Best);
			if (Clock - EnemySince < 0.35)
			{
				return; // reaction
			}
			if (Clock > NextAim)
			{
				NextAim = Clock + 0.35;
				AimError = FVector2D(Rng.FRandRange(-1.f, 1.f) + Rng.FRandRange(-1.f, 1.f), Rng.FRandRange(-1.f, 1.f) + Rng.FRandRange(-1.f, 1.f)) * 0.9;
			}
			FRotator To = (R->GetAimPoint() - PC->PlayerCameraManager->GetCameraLocation()).Rotation();
			To.Yaw += AimError.X;
			To.Pitch += AimError.Y;
			Turn(To, Dt, 10.f);
			const float Off = FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - To.Yaw));
			if (Clock > NextClick)
			{
				const bool bShoot = Off < 4.f && !Down.Contains(EKeys::LeftMouseButton);
				Hold(EKeys::LeftMouseButton, bShoot);
				NextClick = Clock + (!bShoot ? 0.1 : TTWeapons::Spec(Player()->GetCurrentWeapon()).bAutomatic ? 0.6 : 0.2);
			}
		}

		void Walk(double Dt)
		{
			for (const FKey& Key : {EKeys::RightMouseButton, EKeys::LeftMouseButton, EKeys::Q, EKeys::A, EKeys::D}) Hold(Key, false);
			ATTMazeMission* Mission = GM->Mission;
			const FVector Here = Player()->GetActorLocation();
			// What was carried along heals first.
			if (Player()->GetHealth() < 95.f && GM->Bag.Count(TTBag::Good::Kit) > 0)
			{
				GM->Bag.Heal();
			}
			// Catches breath when hurt, unless a gate is closing.
			const float Full = Player()->GetMaxHealth() * static_cast<float>(TTStory::LevelFor(Level).Regen);
			if (Player()->GetHealth() < FMath::Min(90.f, Full - 2.f) && Clock - LastEnemy > 1.0 && Mission->GetGateLeft() < 0.f)
			{
				Hold(EKeys::W, false);
				Hold(EKeys::LeftShift, false);
				return;
			}
			TTMaze::Cell From, To = Mission->GetMaze().Entrance;
			const int32 Left = Mission->GetGoals(Here).Num() * 10 + Mission->GetTokensLeft() + (Mission->IsCarryingBox() ? 1000 : 0);
			if (Left != GoalFor)
			{
				bGoal = false;
				GoalFor = Left;
			}
			const bool bInside = Mission->CellAt(Here, From);
			if (Path.empty() || Clock > NextPath)
			{
				NextPath = Clock + 2.0;
				At = 1;
				if (!Mission->IsCarryingBox())
				{
					// Stays with one goal: the nearest one changes on the way.
					const TArray<FVector> Goals = Mission->GetGoals(Here);
					if (!bGoal && !Goals.IsEmpty()) bGoal = Mission->CellAt(Goals[0], Goal0);
					To = Goal0;
				}
				// Hurt: picks up a medkit that is not far away.
				if (bInside && Player()->GetHealth() < 95.f)
				{
					size_t Shortest = 16;
					for (TActorIterator<ATTPickup> It(World); It; ++It)
					{
						TTMaze::Cell C;
						if (It->GetKind() != ETTPickupKind::Health || It->IsActorBeingDestroyed() || !Mission->CellAt(It->GetActorLocation(), C)) continue;
						const size_t Steps = TTMaze::Path(Mission->GetMaze(), From, C).size();
						if (Steps < Shortest)
						{
							Shortest = Steps;
							To = C;
						}
					}
				}
				Path = TTMaze::Path(Mission->GetMaze(), bInside ? From : Mission->GetMaze().Entrance, To);
				if (Path.empty()) Path.push_back(To);
				LastTo = To;
				if (!bInside) At = 0;
			}
			while (At < Path.size() && FVector::Dist2D(Here, Mission->CellWorld(Path[At])) < (At + 1 == Path.size() ? 60.f : 130.f)) ++At;
			FVector Goal = At < Path.size() ? Mission->CellWorld(Path[At]) : Mission->IsCarryingBox() ? Mission->GetEntranceLocation() : Mission->CellWorld(LastTo);
			// Where a wall fell, straight through the gap.
			TArray<FVector> Gap;
			if (At > 0 && At < Path.size() && GM->Breach) GM->Breach->AddGap(Path[At - 1], Path[At], Here.Z, Gap);
			if (Gap.Num() == 2)
			{
				const FVector Way = (Gap[1] - Gap[0]).GetSafeNormal2D(), Off = Here - Gap[0];
				const double Done = FVector::DotProduct(Off, Way), Aside = (Off - Way * Done).Size2D();
				if (Done < 150.0) Goal = Aside > 35.0 && Done < 20.0 ? Gap[0] : Gap[1] + Way * 20.0;
			}
			const FRotator Want(-4.f, (Goal - Here).Rotation().Yaw, 0.f);
			Turn(Want, Dt, 9.f);
			const float Off = FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - Want.Yaw));
			Hold(EKeys::W, Off < 60.f);
			Hold(EKeys::LeftShift, Off < 30.f);
		}

		void Begin()
		{
			Release();
			GM->Story->GetProfile()->Bag = 0;
			Path.clear();
			Clock = RunTime = NextTrace = TryBegan = 0.0;
			LastEnemy = NextClick = NextPath = NextAim = MoveUntil = -1.0;
			Tries = 1;
			DownBefore = DownAfter = GateShut = 0;
			bCarried = false;
			GateLeft = -1.0;
			bGoal = false;
			UTTProfile* Profile = GM->Story->GetProfile();
			Profile->Level = static_cast<uint8>(Level);
			Profile->VaultsCleared = Vault;
			GM->Story->ClearRewinds();
			GM->Mission->StartRun(1000u * (Vault + 1) + 77u * Run + 13u);
			Player()->RespawnAt(GM->Mission->GetEntranceLocation(), 0.f);
		}

		void Finish(bool bCleared)
		{
			const FTTResult* R = GM->Story->GetResult();
			++Played;
			Cleared += bCleared ? 1 : 0;
			FirstTry += bCleared && Tries == 1 ? 1 : 0;
			SumTries += Tries;
			SumShare += bCleared && R && R->Par > 0.f ? R->Seconds / R->Par : 0.0;
			UE_LOG(LogTemp, Display, TEXT("BALANCE run %s vault %d: %s, %d tries, %.0f s of play, last run %.0f s of %.0f s, rank %s, machines down %d of %d, failed: %d before the coin, %d with it, %d gate shut; %.0f s left at the gate"), UTF8_TO_TCHAR(TTStory::LevelFor(Level).Name), Vault + 1,
				bCleared ? TEXT("cleared") : TEXT("given up"), Tries, RunTime, bCleared && R ? R->Seconds : 0.f, GM->Mission->GetParSeconds(), bCleared && R ? UTF8_TO_TCHAR(TTStory::RankName(R->Rank)) : TEXT("-"),
				GM->Mission->GetRobbersTotal() - GM->Mission->GetRobbersAlive(), GM->Mission->GetRobbersTotal(), DownBefore, DownAfter, GateShut, bCleared ? GateLeft : -1.0);
			AllBefore += DownBefore;
			AllAfter += DownAfter;
			AllShut += GateShut;
			if (++Run >= Runs)
			{
				Run = First;
				Vault = Only > 0 ? TTStory::Chapters : Vault + 1;
			}
		}

		bool Tick()
		{
			const double Dt = FApp::GetDeltaTime();
			if (Tries == 0)
			{
				Begin();
				return false;
			}
			Clock += Dt;
			if (Clock > NextTrace)
			{
				NextTrace = Clock + 30.0;
				UE_LOG(LogTemp, Verbose, TEXT("BALANCE trace %.0f: %s health %.0f, path %d/%d, %s"), Clock, *Player()->GetActorLocation().ToCompactString(), Player()->GetHealth(), static_cast<int32>(At), static_cast<int32>(Path.size()), Enemy.IsValid() && FindEnemy() ? TEXT("fighting") : TEXT("walking"));
			}
			RunTime += Dt;
			if (GM->IsPlayerRespawning())
			{
				if (!bWaiting)
				{
					bWaiting = true;
					const ATTRobber* Last = Enemy.Get();
					UE_LOG(LogTemp, Display, TEXT("BALANCE try %d of vault %d maze %d over after %.0f s with %d of %d machines down, %.0f m from the gate; the last one was a %s with %.0f of %.0f health"), Tries, Vault + 1, Run, RunTime - TryBegan,
						GM->Mission->GetRobbersTotal() - GM->Mission->GetRobbersAlive(), GM->Mission->GetRobbersTotal(), FVector::Dist2D(Player()->GetActorLocation(), GM->Mission->GetEntranceLocation()) / 100.0,
						Last ? UTF8_TO_TCHAR(TTWeapons::Robber(Last->GetType()).Name) : TEXT("-"), Last ? Last->GetHealth() : 0.f, Last ? Last->GetMaxHealth() : 0.f);
					TryBegan = RunTime;
					(Player()->GetHealth() > 0.f ? GateShut : bCarried ? DownAfter : DownBefore) += 1; // not shot: the gate was faster
					Release();
					if (++Tries > MaxTries)
					{
						--Tries;
						Finish(false);
						Tries = -1;
					}
				}
				return false;
			}
			bWaiting = false;
			bCarried = GM->Mission->IsCarryingBox();
			if (GM->Mission->GetGateLeft() >= 0.f) GateLeft = GM->Mission->GetGateLeft();
			const bool bDone = GM->Mission->GetState() == ETTMissionState::Complete;
			const bool bStuck = Tries > 0 && RunTime > 9000.0;
			if (bDone || bStuck || Tries < 0)
			{
				if (bStuck && !bDone)
				{
					const FVector L = Player()->GetActorLocation();
					UE_LOG(LogTemp, Display, TEXT("BALANCE stuck at %s, health %.0f, %s, path %d/%d, enemy %s"), *L.ToCompactString(), Player()->GetHealth(), *GM->Mission->GetObjectiveText(), static_cast<int32>(At), static_cast<int32>(Path.size()), FindEnemy() ? *FindEnemy()->GetActorLocation().ToCompactString() : TEXT("-"));
				}
				if (Tries > 0) Finish(bDone);
				Tries = 0;
				if (Vault >= TTStory::Chapters)
				{
					Release();
					UE_LOG(LogTemp, Display, TEXT("BALANCE result %s: cleared %d of %d, first try %d, %.1f tries on average, %.2f of the good time; failed: %d before the coin, %d with it, %d gate shut"), UTF8_TO_TCHAR(TTStory::LevelFor(Level).Name), Cleared, Played, FirstTry,
						static_cast<double>(SumTries) / Played, SumShare / FMath::Max(1, Cleared), AllBefore, AllAfter, AllShut);
					Test->TestTrue(TEXT("every vault was played"), Played == (Only > 0 ? 1 : TTStory::Chapters) * (Runs - First));
					Test->TestTrue(TEXT("at least half of the vaults can be cleared"), Cleared * 2 >= Played);
					return true;
				}
				return false;
			}
			ATTRobber* R = FindEnemy();
			if (R && Clock >= MoveUntil)
			{
				Fight(R, Dt);
			}
			else
			{
				Walk(Dt);
			}
			return false;
		}
	};
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTTBalanceCommand, TSharedPtr<FBalance>, State);
bool FTTBalanceCommand::Update() { return State->Tick(); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTBalanceTest, "TimeTorch.Balance.Vaults", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTBalanceTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FBalance> B = MakeShared<FBalance>();
	B->Test = this;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.World() && Context.World()->IsGameWorld() && ATTGameMode::Get(Context.World())) B->World = Context.World();
	}
	if (!TestNotNull(TEXT("running game world"), B->World)) return false;
	B->GM = ATTGameMode::Get(B->World);
	B->PC = Cast<ATTPlayerController>(B->World->GetFirstPlayerController());
	FParse::Value(FCommandLine::Get(), TEXT("BalanceLevel="), B->Level);
	FParse::Value(FCommandLine::Get(), TEXT("BalanceRuns="), B->Runs);
	FParse::Value(FCommandLine::Get(), TEXT("BalanceTries="), B->MaxTries);
	FParse::Value(FCommandLine::Get(), TEXT("BalanceVault="), B->Only);
	if (FParse::Value(FCommandLine::Get(), TEXT("BalanceFirst="), B->First))
	{
		B->Run = B->First;
		B->Runs += B->First;
	}
	B->Only = FMath::Clamp(B->Only, 0, TTStory::Chapters);
	B->Vault = FMath::Max(0, B->Only - 1);
	FMath::RandInit(4242);
	ADD_LATENT_AUTOMATION_COMMAND(FTTBalanceCommand(B));
	return true;
}

#endif
