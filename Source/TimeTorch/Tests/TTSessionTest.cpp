// Many short sessions in the engine, to find what the other tests do not ask for; Tests/Web/soak.mjs does the same for the browser edition.
//   -SessionRuns=250 -SessionSeed=1 -SessionSeconds=20   how many, the first number of the dice, and the length of each in game seconds
//   -SessionQc                                            looks at one thing after the other (floors, counters, cars, scenes, mazes, matches) instead of playing
//   -SessionMaps=0,4,11                                   the cities, one after the other
// Scripts/sessions.ps1 runs it without drawing, faster than real time and in several processes.
#include "CoreMinimal.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "TTCityGenerator.h"
#include "TTErrands.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTHouses.h"
#include "TTMazeMission.h"
#include "TTMenu.h"
#include "TTPedestrian.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTPoliceOfficer.h"
#include "TTProfile.h"
#include "TTRobber.h"
#include "TTRoyale.h"
#include "TTScriptLogic.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTTrafficManager.h"
#include "TTVehicle.h"
#include "TTWantedSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

struct FTTSessions
{
	FAutomationTestBase* Test = nullptr;
	UWorld* World = nullptr;
	ATTGameMode* GM = nullptr;
	int32 Runs = 40, Seed = 1, Run = -1;
	float Seconds = 20.f;
	bool bQc = false;
	TArray<int32> Maps;
	FRandomStream Dice;

	struct FFault { int32 Times = 0; FString Detail; TArray<int32> Seeds; };
	TMap<FString, FFault> Faults;
	TMap<FString, int32> Kinds;
	TSet<FString> Once; // each fault once for a run
	int64 Checks = 0, Steps = 0, From = 0;
	bool bTold = false;
	FString What;
	double Ends = 0.0, Next = 0.0, Falls = 0.0, Began = 0.0, Real = 0.0;
	int32 Goal = 0, Inside = 0, Travels = 0, Before = 0;
	uint64 Memory = 0;
	float Turn = 0.f;
	TSet<FKey> Down;
	bool bFlies = false; // on the way to another city
	int32 Goes = 0;
	uint32 Here = 0;
	/** QC: called at the end of the run. */
	TFunction<void()> After;

	bool Check(bool bOk, const TCHAR* Name, TFunctionRef<FString()> Detail)
	{
		++Checks;
		if (bOk || Once.Contains(Name)) return bOk;
		Once.Add(Name);
		FFault& F = Faults.FindOrAdd(Name);
		if (!F.Times++) F.Detail = Detail();
		if (F.Seeds.Num() < 6) F.Seeds.Add(Seed + Run);
		UE_LOG(LogTemp, Display, TEXT("SESSION fault in run %d, %s, map %d, %.1f s: %s (%s)"), Seed + Run, *What, TTMap::Chosen(), World->GetTimeSeconds() - Began, Name, *Detail());
		return false;
	}
	int32 Any(int32 N) { return Dice.RandRange(0, FMath::Max(1, N) - 1); }
	bool Chance(float Share) { return Dice.FRand() < Share; }
	ATTPlayerCharacter* Player() const { return GM->GetPlayerCharacter(); }
	APlayerController* PC() const { return World->GetFirstPlayerController(); }
	FTTMenu& Menu() const { return CastChecked<ATTPlayerController>(PC())->Menu; }

	void Hold(const FKey& K, bool bOn)
	{
		if (bOn == Down.Contains(K)) return;
		if (bOn) Down.Add(K); else Down.Remove(K);
		PC()->InputKey(FInputKeyEventArgs::CreateSimulated(K, bOn ? IE_Pressed : IE_Released, bOn ? 1.f : 0.f));
	}
	void Tap(const FKey& K) { Hold(K, true); Hold(K, false); }
	void LetGo() { for (const FKey& K : Down.Array()) Hold(K, false); }
	void Teleport(const FVector& Where, float Yaw) const
	{
		Player()->SetActorLocationAndRotation(Where, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		Player()->GetCharacterMovement()->StopMovementImmediately();
		PC()->SetControlRotation(FRotator(0.f, Yaw, 0.f));
	}
	double StandAt(int32 Level) const { return ATTCityGenerator::RoomFloor + Level * TTHouse::Storey + 95.0; }

	/** Everything back to a city in which nothing goes on, with other settings. */
	void Clean()
	{
		LetGo();
		Menu().Close();
		GM->Talks.Close();
		GM->CancelRespawn();
		if (Player()->IsInVehicle()) Player()->ExitVehicle();
		if (GM->Tale->IsOn()) GM->Tale->Stop();
		if (GM->Errands->IsActive()) GM->Errands->Answer(false);
		GM->Wanted->Clear(false);
		UTTProfile* Who = GM->Story->GetProfile();
		Who->bZombies = Who->bRoyale = Who->bExplorer = false;
		Who->Level = static_cast<uint8>(Any(TTStory::LevelCount));
		Who->VaultsCleared = Any(5);
		Who->Money = Any(700);
		Who->Upgrades = Any(16);
		GM->Heist->bEnabled = GM->Errands->bEnabled = !bQc;
		Player()->SetCanBeDamaged(!bQc);
	}

	void Begin()
	{
		++Run;
		Dice.Initialize((Seed + Run) * 7919);
		Once.Reset();
		After = nullptr;
		Goal = Inside = 0;
		Falls = 0.0;
		Began = World->GetTimeSeconds();
		Real = FPlatformTime::Seconds();
		Ends = Began + Seconds;
		Next = 0.0;
		Clean();
		if (bQc) Inspect(); else Set();
		Kinds.FindOrAdd(What)++;
		if (Run == 10) Memory = FPlatformMemory::GetStats().UsedPhysical;
		From = Steps;
		bTold = false;
	}

	/** Somewhere on a floor of a house. */
	void GoInside(int32 House, int32 Level)
	{
		TTHouse::Home& Home = GM->Houses->HomeOf(House);
		const auto& Lie = Home.On(Level).Lie;
		if (Lie.empty()) return;
		GM->Houses->Open(House);
		Teleport(TT::ToVector(Lie[Any(static_cast<int32>(Lie.size()))], StandAt(Level)), Dice.FRandRange(-180.f, 180.f));
	}

	/** QA: a mode and a place to begin. */
	void Set()
	{
		UTTProfile* Who = GM->Story->GetProfile();
		const int32 Kind = Any(12);
		What = Kind < 3 ? TEXT("vault") : Kind < 6 ? TEXT("city") : Kind < 7 ? TEXT("explorer") : Kind < 8 ? TEXT("zombies") : Kind < 10 ? TEXT("match") : TEXT("tale");
		if (What == TEXT("tale"))
		{
			// The scenes of the act that plays in this city.
			for (int32 Act = 0; Act < TTTale::Acts; ++Act) if (TTTale::ActOf(Act).Map == TTMap::Chosen())
			{
				Who->bExplorer = Chance(0.25f);
				GM->Tale->Play(Act * TTTale::Scenes + Any(TTTale::Scenes));
				return;
			}
			What = TEXT("city");
		}
		Who->bExplorer = What == TEXT("explorer");
		Who->bZombies = What == TEXT("zombies");
		Who->bRoyale = What == TEXT("match");
		Who->RoyaleCrowd = TTRoyale::CrowdAt(Any(TTRoyale::CrowdCount));
		GM->Story->ApplyMode();
		if (What == TEXT("match")) return;
		Player()->RespawnAt(GM->Mission->GetEntranceLocation(), 0.f);
		if (What == TEXT("vault")) return;
		if (Chance(0.6f)) GoInside(Any(GM->Houses->Num()), 0);
		if (Chance(0.35f)) { const int32 House = Any(GM->Houses->Num()); GoInside(House, Any(static_cast<int32>(GM->Houses->GetHouse(House).Floors) + 1)); }
		if (Chance(0.4f)) for (int32 K = 1; K < TTWeapons::PlayerWeaponCount; ++K) Player()->GiveAmmo(static_cast<TTWeapons::Weapon>(K), 30);
		if (Chance(0.25f)) GM->Heist->StartNow(); else if (Chance(0.4f)) GM->Errands->StartNow(static_cast<TTErrand::Kind>(Any(TTErrand::Kinds)));
	}

	template <class T> AActor* Nearest(float Reach, TFunctionRef<bool(const T*)> Fits) const
	{
		AActor* Best = nullptr;
		for (TActorIterator<T> It(World); It; ++It)
		{
			const float Far = static_cast<float>(FVector::Dist(It->GetActorLocation(), Player()->GetActorLocation()));
			if (Far < Reach && Fits(*It)) { Reach = Far; Best = *It; }
		}
		return Best;
	}

	/** QA: does something, mostly at the wrong time. */
	void Act(float Dt)
	{
		if (Menu().IsOpen())
		{
			// At a counter something is bought; every other page is closed.
			if (Menu().GetScreen() == ETTScreen::Shop && Menu().Items.Num() > 0 && Chance(0.8f))
			{
				Menu().Selected = Any(Menu().Items.Num());
				if (TFunction<void(int32)> Do = Menu().Items[Menu().Selected].Act) Do(0);
			}
			else Menu().Close();
			return;
		}
		const double Now = World->GetTimeSeconds();
		if (Now > Next)
		{
			Next = Now + Dice.FRandRange(0.4f, 5.f);
			Goal = Any(8);
			Turn = Dice.FRandRange(-90.f, 90.f);
			const int32 Way = Any(5), Side = Any(5);
			Hold(EKeys::W, Way < 3); Hold(EKeys::S, Way == 3);
			Hold(EKeys::A, Side == 3); Hold(EKeys::D, Side == 4);
			Hold(EKeys::LeftShift, Chance(0.4f));
			Hold(EKeys::RightMouseButton, Chance(0.3f));
			Hold(EKeys::Q, Chance(0.25f));
		}
		AActor* To = nullptr;
		if (Goal <= 2) To = Nearest<ATTRobber>(6000.f, [](const ATTRobber* R) { return !R->IsDead(); });
		else if (Goal == 3) To = Nearest<ATTPedestrian>(4000.f, [](const ATTPedestrian* P) { return !P->IsDead(); });
		else if (Goal == 4) To = Nearest<ATTVehicle>(4000.f, [this](const ATTVehicle* V) { return V != Player()->GetCurrentVehicle(); });
		else if (Goal == 5) To = Nearest<ATTPickup>(4000.f, [](const ATTPickup*) { return true; });
		if (To) PC()->SetControlRotation((To->GetActorLocation() - Player()->GetActorLocation() - FVector(0, 0, 50)).Rotation());
		else PC()->SetControlRotation(PC()->GetControlRotation() + FRotator(0.f, Turn * Dt, 0.f));
		Hold(EKeys::LeftMouseButton, Goal <= 2 ? Chance(0.6f) : Chance(0.03f));
		if (Chance(0.05f)) Tap(EKeys::F);
		if (Chance(0.04f)) Tap(EKeys::SpaceBar);
		if (Chance(0.01f)) Tap(EKeys::R);
		if (Chance(0.01f)) Tap(EKeys::X);
		if (Chance(0.005f)) Tap(EKeys::Z);
		if (Chance(0.004f)) Tap(EKeys::H);
		if (Chance(0.004f)) Tap(EKeys::G);
		if (Chance(0.002f)) Tap(EKeys::I);
		if (Chance(0.02f)) { const FKey Numbers[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven}; Tap(Numbers[Any(7)]); }
		if (GM->Talks.IsAsking() && Chance(0.06f)) GM->Talks.Choose(Any(6));
		if ((GM->Heist->IsOffered() || GM->Errands->IsAsked()) && Chance(0.05f)) Tap(Chance(0.7f) ? EKeys::Y : EKeys::N);
	}

	static bool Finite(const FVector& V) { return !V.ContainsNaN() && FMath::Abs(V.X) < 1.0e6 && FMath::Abs(V.Y) < 1.0e6 && FMath::Abs(V.Z) < 1.0e6; }

	/** Does it all make sense? */
	void Look()
	{
		const ATTPlayerCharacter* P = Player();
		const FVector At = P->GetActorLocation();
		Check(Finite(At) && Finite(P->GetVelocity()), TEXT("the player has no place"), [&]() { return At.ToString(); });
		Check(At.Z > -450.0 && At.Z < 16000.0 && FMath::Abs(At.X) < 60000.0 && FMath::Abs(At.Y) < 60000.0, TEXT("outside of the world"), [&]() { return At.ToString(); });
		Check(P->GetHealth() <= P->GetMaxHealth() + 0.01f && P->GetHealth() >= 0.f && (P->GetHealth() > 0.f || P->IsDead()), TEXT("health out of its range"), [&]() { return FString::Printf(TEXT("%.2f of %.2f, dead %d"), P->GetHealth(), P->GetMaxHealth(), P->IsDead()); });
		Check(!(GM->Story->IsExplorer() && P->IsDead()), TEXT("somebody falls in explorer mode"), []() { return FString(); });
		Check(GM->Folk->GetMoney() >= 0 && GM->Folk->GetMoney() <= TTFolk::MostMoney, TEXT("money out of its range"), [&]() { return FString::FromInt(GM->Folk->GetMoney()); });
		for (int32 K = 0; K < TTWeapons::PlayerWeaponCount; ++K)
		{
			const TTWeapons::Weapon W = static_cast<TTWeapons::Weapon>(K);
			const TTWeapons::Ammo& A = P->GetAmmo(W);
			Check(A.Mag >= 0 && A.Mag <= TTWeapons::Spec(W).MagSize && A.Reserve >= -1 && (A.Reserve >= 0 || TTWeapons::Spec(W).StartReserve < 0), TEXT("rounds out of their range"), [&]() { return FString::Printf(TEXT("weapon %d: %d, %d"), K, A.Mag, A.Reserve); });
		}
		Check(P->OwnsWeapon(P->GetCurrentWeapon()), TEXT("a weapon the player does not own"), [&]() { return FString::FromInt(static_cast<int32>(P->GetCurrentWeapon())); });
		const double Fuel = GM->Story->GetTorch().Fuel;
		Check(Fuel >= -1.0e-6 && Fuel <= 1.0 + 1.0e-6, TEXT("the torch out of its range"), [&]() { return FString::SanitizeFloat(Fuel); });
		Check(GM->Wanted->GetWantedLevel() >= 0 && GM->Wanted->GetWantedLevel() <= TTLogic::MaxWanted, TEXT("stars out of their range"), [&]() { return FString::FromInt(GM->Wanted->GetWantedLevel()); });
		Check(!GM->Heist->IsOffered() || !GM->Errands->IsAsked(), TEXT("two questions at the same time"), []() { return FString(); });
		Check(P->IsInVehicle() || !P->GetCharacterMovement()->IsActive() || PC()->GetPawn() == P || GM->IsPlayerRespawning(), TEXT("nobody is played"), []() { return FString(); });
		if (GM->Talks.IsOn()) Check(!GM->Talks.GetLine().Text.empty() && !GM->Talks.GetTitle().empty() && (!GM->Talks.IsAsking() || (GM->Talks.GetAnswers().Num() > 0 && GM->Talks.GetAnswers().Num() <= TTTalk::MostAnswers)), TEXT("a talk without words"), [&]() { return FString(UTF8_TO_TCHAR(GM->Talks.GetTitle().c_str())); });
		const auto Sense = [](const FString& T) { return !T.Contains(TEXT("nan")) || T.Contains(TEXT("nance")) || T.Contains(TEXT("nand")) ; };
		Check(Sense(GM->GetMessage()) && !GM->GetMessage().Contains(TEXT("%")), TEXT("a message that makes no sense"), [&]() { return GM->GetMessage(); });
		// A fall ends some time.
		if (P->GetCharacterMovement()->IsFalling() && !P->IsInVehicle() && !P->IsDead()) Falls += World->GetDeltaSeconds(); else Falls = 0.0;
		Check(Falls < 12.0, TEXT("a fall without an end"), [&]() { return At.ToString(); });

		if (Steps % 15) return;
		// Nobody on foot is inside something solid for more than a moment.
		if (!P->IsInVehicle() && !P->IsDead() && !GM->IsPlayerRespawning())
		{
			FCollisionQueryParams Not(SCENE_QUERY_STAT(TTSessions), false, P);
			const bool bIn = World->OverlapAnyTestByObjectType(At, FQuat::Identity, TT::StaticObjects(), FCollisionShape::MakeSphere(6.f), Not) && World->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(6.f), Not);
			Inside = bIn ? Inside + 1 : 0;
			Check(Inside < 4, TEXT("the player stands in something solid"), [&]()
			{
				TArray<FOverlapResult> All;
				World->OverlapMultiByChannel(All, At, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(6.f), Not);
				return At.ToString() + (All.IsEmpty() || !All[0].GetComponent() ? FString() : TEXT(" in ") + All[0].GetComponent()->GetName());
			});
		}
		int32 Bodies = 0, Cars = 0;
		for (TActorIterator<ATTHumanBase> It(World); It; ++It)
		{
			const FVector B = It->GetActorLocation();
			++Bodies;
			Check(Finite(B), TEXT("somebody has no place"), [&]() { return It->GetName() + TEXT(" ") + B.ToString(); });
			Check(B.Z > -700.0, TEXT("somebody has fallen out of the world"), [&]() { return It->GetName() + TEXT(" ") + B.ToString(); });
			Check(It->GetHealth() <= It->GetMaxHealth() + 0.01f, TEXT("somebody is healthier than possible"), [&]() { return FString::Printf(TEXT("%s %.1f of %.1f"), *It->GetName(), It->GetHealth(), It->GetMaxHealth()); });
		}
		for (TActorIterator<ATTVehicle> It(World); It; ++It)
		{
			const FVector B = It->GetActorLocation();
			++Cars;
			Check(Finite(B) && B.Z > -700.0 && B.Z < 3000.0, TEXT("a car has left the world"), [&]() { return It->GetName() + TEXT(" ") + B.ToString(); });
		}
		Check(Bodies < 700 && Cars < 200, TEXT("too many bodies"), [&]() { return FString::Printf(TEXT("%d people and machines, %d cars"), Bodies, Cars); });
	}

	// ---- QC -------------------------------------------------------------------------------------

	void Inspect()
	{
		UTTProfile* Who = GM->Story->GetProfile();
		const int32 Kind = (Seed + Run) % 8;
		What.Reset();
		Ends = Began + 1.2;
		if (Kind <= 1)
		{
			What = TEXT("floor");
			const int32 House = Any(GM->Houses->Num()), Level = Any(static_cast<int32>(GM->Houses->GetHouse(House).Floors) + 1);
			GM->Story->ApplyMode();
			GoInside(House, Level);
			After = [this, House, Level]()
			{
				const FVector At = Player()->GetActorLocation();
				Check(GM->Houses->LevelAt(House, At) == Level && FMath::Abs(At.Z - StandAt(Level)) < 25.0 && !Player()->GetCharacterMovement()->IsFalling(), TEXT("floor: one stands on it"), [&]() { return FString::Printf(TEXT("map %d house %d floor %d: %s, should be %.0f"), TTMap::Chosen(), House, Level, *At.ToString(), StandAt(Level)); });
			};
		}
		else if (Kind == 2)
		{
			What = TEXT("counter");
			GM->Story->ApplyMode();
			const std::vector<TTHouse::House>& All = GM->City->GetHouses();
			TArray<int32> Shops;
			for (int32 K = 0; K < static_cast<int32>(All.size()); ++K) if (static_cast<int32>(TTHouse::KindOf(All[K])) < TTHouse::Kinds) Shops.Add(K);
			const int32 House = Shops[Any(Shops.Num())];
			const TTHouse::Post Post = TTHouse::KeeperAt(All[House]);
			Teleport(TT::ToVector(Post.Front, 115.0), static_cast<float>(TT::ToVector(Post.At - Post.Front).Rotation().Yaw));
			After = [this, House]()
			{
				if (!Check(GM->Folk->GetKeeper() != nullptr, TEXT("counter: a keeper is there"), [&]() { return FString::Printf(TEXT("map %d house %d"), TTMap::Chosen(), House); })) return;
				GM->Folk->OpenShop();
				for (int32 K = 0; K < 8; ++K)
				{
					const std::vector<TTFolk::Offer> Offers = GM->Folk->GetOffers();
					if (Offers.empty()) break;
					const TTFolk::Offer& O = Offers[Any(static_cast<int32>(Offers.size()))];
					const int32 Had = GM->Folk->GetMoney(), Price = O.Price;
					const FString Name = ATTFolk::NameOf(O);
					FString Answer;
					const bool bGot = GM->Folk->Buy(O, Answer);
					Check(GM->Folk->GetMoney() == Had - (bGot ? Price : 0) && GM->Folk->GetMoney() >= 0, TEXT("counter: pays exactly what it costs"), [&]() { return FString::Printf(TEXT("%s: %d -> %d, %d"), *Name, Had, GM->Folk->GetMoney(), Price); });
					Check(!Answer.IsEmpty() && !Name.IsEmpty(), TEXT("counter: has words for it"), [&]() { return Name; });
				}
				Menu().Close();
			};
		}
		else if (Kind == 3)
		{
			What = TEXT("car");
			GM->Story->ApplyMode();
			TArray<ATTVehicle*> Cars;
			for (TActorIterator<ATTVehicle> It(World); It; ++It) Cars.Add(*It);
			if (!Check(Cars.Num() > 0, TEXT("car: there are cars"), []() { return FString(); })) return;
			ATTVehicle* Car = Cars[Any(Cars.Num())];
			Player()->EnterVehicle(Car);
			Hold(EKeys::W, true);
			Ends = Began + 4.0;
			After = [this]()
			{
				LetGo();
				Check(Player()->IsInVehicle(), TEXT("car: somebody sits in it"), [&]() { return Player()->GetActorLocation().ToString(); });
				Player()->ExitVehicle();
				const FVector At = Player()->GetActorLocation();
				Check(!Player()->IsInVehicle() && At.Z > -300.0 && At.Z < 700.0, TEXT("car: gets out onto the ground"), [&]() { return At.ToString(); });
			};
		}
		else if (Kind == 4)
		{
			What = TEXT("scene");
			for (int32 Act = 0; Act < TTTale::Acts; ++Act) if (TTTale::ActOf(Act).Map == TTMap::Chosen())
			{
				const int32 Number = Act * TTTale::Scenes + Any(TTTale::Scenes);
				GM->Tale->Play(Number);
				Ends = Began + 6.0;
				After = [this, Number]()
				{
					Check(GM->Tale->IsOn() && GM->Tale->GetNumber() == Number, TEXT("scene: is played"), [&]() { return FString::Printf(TEXT("%d, now %d"), Number, GM->Tale->GetNumber()); });
					Check(GM->Tale->IsVault() || !GM->Tale->GetObjective().IsEmpty(), TEXT("scene: says what to do"), [&]() { return FString::FromInt(Number); });
					Check(GM->Tale->IsVault() || GM->Tale->GetMarks().Num() > 0 || GM->Tale->CountCrew() > 0 || GM->Tale->GetPerson() || GM->Tale->GetThings().Num() > 0, TEXT("scene: something is there"), [&]() { return FString::FromInt(Number); });
				};
				return;
			}
			What = TEXT("maze");
		}
		if (Kind == 5 || What == TEXT("maze"))
		{
			What = TEXT("maze");
			GM->Story->ApplyMode();
			Player()->RespawnAt(GM->Mission->GetEntranceLocation(), 0.f);
			After = [this]()
			{
				int32 Machines = 0;
				for (TActorIterator<ATTRobber> It(World); It; ++It) if (!It->IsDead())
				{
					++Machines;
					const FVector At = It->GetActorLocation();
					Check(At.Z > 0.0 && At.Z < 16000.0, TEXT("maze: machines stand on something"), [&]() { return At.ToString(); });
				}
				Check(Machines > 0, TEXT("maze: there are machines"), []() { return FString(); });
				Check(!GM->Mission->GetObjectiveText().IsEmpty(), TEXT("maze: says what to do"), []() { return FString(); });
			};
		}
		else if (Kind == 6)
		{
			What = TEXT("match");
			Who->bRoyale = true;
			Who->RoyaleCrowd = TTRoyale::CrowdAt(Any(TTRoyale::CrowdCount));
			GM->Story->ApplyMode();
			Ends = Began + 4.0;
			After = [this]()
			{
				const TTRoyale::Match& M = GM->Royale->GetMatch();
				Check(GM->Royale->IsRunning() && M.Alive > 0 && M.Alive <= GM->Story->GetProfile()->RoyaleCrowd, TEXT("match: is on"), [&]() { return FString::Printf(TEXT("%d of %d"), M.Alive, GM->Story->GetProfile()->RoyaleCrowd); });
				const FVector At = Player()->GetActorLocation();
				Check(At.Z > -300.0 && !Player()->GetCharacterMovement()->IsFalling(), TEXT("match: the player stands"), [&]() { return At.ToString(); });
			};
		}
		else if (Kind == 7)
		{
			What = TEXT("errand");
			GM->Errands->bEnabled = true;
			GM->Story->ApplyMode();
			const TTErrand::Kind Job = static_cast<TTErrand::Kind>(Any(TTErrand::Kinds));
			GM->Errands->StartNow(Job);
			Ends = Began + 4.0;
			After = [this]()
			{
				Check(GM->Errands->IsPosted() || GM->Errands->IsAsked() || GM->Errands->IsActive() || GM->Errands->GetBoard().Now == TTErrand::Phase::Quiet, TEXT("errand: is somewhere"), []() { return FString(); });
				for (const FTTErrandMark& M : GM->Errands->GetMarks()) Check(Finite(M.At), TEXT("errand: places"), [&]() { return M.At.ToString(); });
			};
		}
	}

	bool Tick()
	{
		UWorld* Now = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts()) if (Context.World() && Context.World()->IsGameWorld() && ATTGameMode::Get(Context.World())) Now = Context.World();
		if (!Now || !ATTGameMode::Get(Now)->GetPlayerCharacter() || Now->GetTimeSeconds() < 1.5) return false;
		if (Now->GetUniqueID() != Here) { Here = Now->GetUniqueID(); World = Now; GM = ATTGameMode::Get(Now); Down.Reset(); bFlies = false; } // a new world may lie where the old one was
		if (bFlies && GM != ATTGameMode::Get(Now)) { World = Now; GM = ATTGameMode::Get(Now); Down.Reset(); bFlies = false; }
		if (bFlies && TTMap::Chosen() == Goes && Now->GetTimeSeconds() < 30.0) { World = Now; GM = ATTGameMode::Get(Now); Down.Reset(); bFlies = false; }
		if (bFlies) return false;
		if (Run >= 0 && (World->GetTimeSeconds() < Ends || Menu().IsOpen()))
		{
			// The clock stands while a page is open.
			++Steps;
			if (!bQc) Act(World->GetDeltaSeconds());
			else if (Menu().IsOpen()) Menu().Close();
			Look();
			return false;
		}
		if (Run >= 0 && After) { After(); After = nullptr; }
		if (Run >= 0 && !bTold)
		{
			bTold = true;
			UE_LOG(LogTemp, Display, TEXT("SESSION %d of %d: %s, map %d, %lld steps, %.1f s of the game, %.1f s in all, %d actors, %llu MB"), Run + 1, Runs, *What, TTMap::Chosen(), Steps - From, World->GetTimeSeconds() - Began, FPlatformTime::Seconds() - Real, World->GetActorCount(), FPlatformMemory::GetStats().UsedPhysical >> 20);
		}
		if (Run + 1 < Runs)
		{
			// So many runs in every city.
			const int32 Each = FMath::Max(1, FMath::DivideAndRoundUp(Runs, FMath::Max(1, Maps.Num()))), Map = Maps.IsEmpty() ? TTMap::Chosen() : Maps[FMath::Min((Run + 1) / Each, Maps.Num() - 1)];
			if (Map != TTMap::Chosen())
			{
				LetGo();
				Menu().Close();
				bFlies = true;
				Goes = Map;
				Ends = 0.0; // the clock of the next city starts at zero
				++Travels;
				UTTProfile* Who = GM->Story->GetProfile();
				Who->bZombies = Who->bRoyale = Who->bExplorer = false;
				Who->Map = Map;
				Who->Travel(World, Map);
				return false;
			}
			Begin();
			return false;
		}
		LetGo();
		FString Of;
		for (const auto& K : Kinds) Of += FString::Printf(TEXT("%s %d, "), *K.Key, K.Value);
		UE_LOG(LogTemp, Display, TEXT("SESSIONS %s: %d runs, %lld checks, %lld steps, %d journeys: %sMB %llu -> %llu"), bQc ? TEXT("qc") : TEXT("qa"), Runs, Checks, Steps, Travels, *Of, Memory >> 20, FPlatformMemory::GetStats().UsedPhysical >> 20);
		for (const auto& F : Faults)
		{
			FString Which;
			for (const int32 N : F.Value.Seeds) Which += FString::Printf(TEXT(" %d"), N);
			UE_LOG(LogTemp, Display, TEXT("SESSIONS FAULT %d x %s   e.g. %s   seeds%s"), F.Value.Times, *F.Key, *F.Value.Detail, *Which);
			Test->AddError(FString::Printf(TEXT("%d x %s (%s)"), F.Value.Times, *F.Key, *F.Value.Detail));
		}
		if (Faults.IsEmpty()) UE_LOG(LogTemp, Display, TEXT("SESSIONS no faults"));
		return true;
	}
};

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTTSessionsCommand, TSharedPtr<FTTSessions>, Sessions);
bool FTTSessionsCommand::Update() { return Sessions->Tick(); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTTSessionsTest, "TimeTorch.Sessions.World", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTTSessionsTest::RunTest(const FString& Parameters)
{
	TSharedPtr<FTTSessions> S = MakeShared<FTTSessions>();
	S->Test = this;
	FParse::Value(FCommandLine::Get(), TEXT("SessionRuns="), S->Runs);
	FParse::Value(FCommandLine::Get(), TEXT("SessionSeed="), S->Seed);
	FParse::Value(FCommandLine::Get(), TEXT("SessionSeconds="), S->Seconds);
	S->bQc = FParse::Param(FCommandLine::Get(), TEXT("SessionQc"));
	FString Which;
	FParse::Value(FCommandLine::Get(), TEXT("SessionMaps="), Which, false);
	TArray<FString> All;
	Which.ParseIntoArray(All, TEXT(","));
	for (const FString& M : All) S->Maps.Add(FMath::Clamp(FCString::Atoi(*M), 0, TTMap::Count - 1));
	ADD_LATENT_AUTOMATION_COMMAND(FTTSessionsCommand(S));
	return true;
}

#endif
