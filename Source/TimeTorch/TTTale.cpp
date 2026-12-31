#include "TTTale.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTBag.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTHouses.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTWantedSystem.h"

using namespace TTTale;

namespace
{
	/** The middle of somebody above the floor. */
	constexpr double TaleStanding = 96.0;
	constexpr double TaleReach = 130.0, NearRoof = 4500.0;
	/** Seconds: the title of a scene, that at the beginning of an act, and how long each of them takes to go. */
	constexpr float CardFor = 2.6f, WakeFor = 4.2f, CardGoes = 1.2f;
	/** Seconds: how long the result of a vault stands there, and the longest that somebody may still be talking after it. */
	constexpr float ResultFor = 9.f, HearsOut = 60.f;
	const FLinearColor TaleGood(0.5f, 1.f, 0.5f), TaleWarm(1.f, 0.7f, 0.25f);

	/** Lamps, transmitters and clocks stand on the floor, everything else floats. */
	bool StandsOnFloor(Thing What) { return What == Thing::Lantern || What == Thing::Sender || What == Thing::Fuse || What == Thing::Cup; }
	/** The cup has its middle in the middle. */
	double RestsAt(Thing What) { return What == Thing::Cup ? 19.0 : 0.0; }
	double SizeOf(Thing What) { return What == Thing::Photo ? 0.5 : What == Thing::Clock ? 0.8 : 1.0; }
	bool Fights(Goal G) { return G == Goal::Beat || G == Goal::Hold; }
	/** THE TASK as in the panel: The task. */
	/** A name keeps its big letter. */
	FString InSmall(const FString& Text) { return Text.Left(1) + Text.Mid(1).ToLower().Replace(TEXT(" rosa"), TEXT(" Rosa")); }
}

ATTTale::ATTTale()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	for (int32 K = 0; K < 3; ++K)
	{
		Shapes[K] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Thing%d"), K));
		Shapes[K]->SetupAttachment(GetRootComponent());
		Shapes[K]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shapes[K]->SetVisibility(false);
		Lights[K] = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light%d"), K));
		Lights[K]->SetupAttachment(GetRootComponent());
		TT::SoftLight(Lights[K].Get(), 6.f, 7.f);
		Lights[K]->SetAttenuationRadius(360.f);
		Lights[K]->SetCastShadows(false);
		Lights[K]->SetVisibility(false);
	}
	for (int32 K = 0; K < TapesInAct; ++K)
	{
		TapeShapes[K] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Tape%d"), K));
		TapeShapes[K]->SetupAttachment(GetRootComponent());
		TapeShapes[K]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TapeShapes[K]->SetVisibility(false);
	}
}

ATTTale* ATTTale::Get(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	return GM ? GM->Tale.Get() : nullptr;
}

ATTGameMode* ATTTale::GameMode() const { return ATTGameMode::Get(this); }
bool ATTTale::IsExplorer() const { return GameMode()->Story->IsExplorer(); }
unsigned ATTTale::GetKept() const { return TTTalk::CheckedKept(GameMode()->Story->GetProfile()->TaleKept); }

FVector ATTTale::Stand(const Place& Where) const { return ATTErrands::Spot(Where) + FVector(0.0, 0.0, TaleStanding); }

FVector ATTTale::FrontOf(int32 House) const
{
	const FVector From = GameMode()->GetPlayerPawn() ? GameMode()->GetPlayerPawn()->GetActorLocation() : FVector::ZeroVector;
	FVector At = GameMode()->Houses->DoorOf(House, From);
	At.Z = TTLogic::SidewalkHeight + TaleStanding;
	return At;
}

int32 ATTTale::GetHouse() const
{
	if (const APawn* Pawn = Now().At == Where::Town ? GameMode()->GetPlayerPawn() : nullptr)
	{
		// Several houses: the one where the player is.
		const int32 Here = GameMode()->Houses->At(Pawn->GetActorLocation());
		for (const Place& P : Places)
		{
			if (Here != INDEX_NONE && P.House == Here)
			{
				return Here;
			}
		}
	}
	return !Places.empty() ? Places[0].House : Now().What == Goal::Leave ? Home : INDEX_NONE;
}

void ATTTale::Play(int32 Number)
{
	ATTGameMode* GM = GameMode();
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!Player || !GM->Houses || !GM->Story || !GM->Mission || !GM->Heist || GM->Houses->Num() == 0)
	{
		return;
	}
	Number = CheckedScene(Number);
	Hold(false);
	bOn = true;
	bFinished = bHomeward = bEnding = false;
	Wait = 0.f;
	Act = Number / Scenes;
	Scene = Number % Scenes;
	UTTProfile* Profile = GM->Story->GetProfile();
	Profile->bZombies = Profile->bRoyale = false;
	GM->CancelRespawn();
	GM->Heist->Host(true);
	// The maze of this act; whoever has played already gets another one than before.
	if (GM->Story->HasStarted())
	{
		GM->Story->ApplyMode();
	}
	else
	{
		GM->Story->StartGame();
	}
	GM->Story->HushRadio();
	if (GM->Wanted)
	{
		GM->Wanted->Clear(false);
	}
	All.clear();
	for (int32 K = 0; K < GM->Houses->Num(); ++K)
	{
		All.push_back(GM->Houses->GetHouse(K));
	}
	Home = HomeIn(All, TT::ToVec2(GM->Mission->GetEntranceLocation()));
	if (Home == INDEX_NONE)
	{
		UE_LOG(LogTimeTorch, Error, TEXT("Campaign: no house with a seventh floor on this map"));
		Stop();
		return;
	}
	// The first three scenes begin in the room, the others in front of the house.
	Back = Scene < 3 ? Stand(RoomIn(All, Home)) : FrontOf(Home);
	Lying.Reset();
	Heard = 0;
	for (int32 K = 0, Found = Profile->GetTally(TTFeat::Count::Tapes); K < TapesInAct; ++K)
	{
		if (const int32 N = Act * TapesInAct + K; !(Found >> N & 1))
		{
			Lying.Add({N, TapeIn(All, Home, Act, K)});
		}
	}
	ShowTapes();
	Prepare();
	Player->RespawnAt(Back, 0.f);
	Begin(Scene, true);
}

void ATTTale::Stop()
{
	if (!bOn)
	{
		return;
	}
	SendCrewAway();
	Leave();
	Hold(false);
	bOn = bHomeward = bEnding = false;
	Run.bOver = true;
	Places.clear();
	ShowThings();
	Lying.Reset();
	ShowTapes();
	GameMode()->Heist->Host(false);
}

void ATTTale::Begin(int32 InScene, bool bFirst)
{
	ATTGameMode* GM = GameMode();
	Scene = InScene;
	Places = PlacesFor(All, Home, Act, Scene, IsExplorer());
	if (!bFirst)
	{
		Back = GM->GetPlayerPawn()->GetActorLocation();
	}
	Run.Falls = 0;
	Set();
	CardAge = 0.f;
	bWakes = bFirst && Scene == 0;
	bTaskDue = true;
	GM->Story->GetProfile()->TaleSeen |= 1 << GetNumber();
	KeepBest(GetNumber());
	Say(When::Start, bFirst && Scene == 0);
	if (Scene == 1)
	{
		GM->Story->TellRule(); // what is different in this city, when there is time to read it
	}
	UE_LOG(LogTimeTorch, Log, TEXT("Campaign: scene %d.%d %s"), Act + 1, Scene + 1, UTF8_TO_TCHAR(Now().Title));
}

void ATTTale::Set()
{
	SendCrewAway();
	Run.Begin(Act, Scene, IsExplorer(), SecondsFor(Act, Scene, RoomIn(All, Home), Places, IsExplorer()), GetKept());
	Par = IsVault() ? FMath::FloorToDouble(GameMode()->Mission->GetParSeconds()) : ParFor(Act, Scene, RoomIn(All, Home), Places, IsExplorer());
	HealthWas = GameMode()->GetPlayerCharacter() ? GameMode()->GetPlayerCharacter()->GetHealth() : 0.f;
	Guard.Reset();
	GuardHad = 0;
	GuardWas.Reset();
	bFell = false;
	for (bool& bGone : bTaken)
	{
		bGone = false;
	}
	Leave();
	bAwaits = Now().What == Goal::Talk;
	ShowThings();
}

void ATTTale::Say(When At, bool bRecap)
{
	std::vector<TTStory::Line> Lines = bRecap ? RecapFor(Act) : std::vector<TTStory::Line>();
	for (const TTStory::Line& L : LinesFor(Act, Scene, At, IsExplorer(), GetKept()))
	{
		Lines.push_back(L);
	}
	if (!Lines.empty())
	{
		GameMode()->Story->Speak(Lines, At == When::Start);
	}
}

// ---- people --------------------------------------------------------------------------------------

void ATTTale::Invite()
{
	const Place At = PersonIn(All, Home, Act, Scene, GetKept());
	const bool bFloor = At.House >= 0 && GameMode()->Houses->GetHighest(At.House) >= At.Level;
	if (Person.IsValid() || !bFloor)
	{
		if (Person.IsValid() && !bFloor) // another house took the place of the floors of this one
		{
			Company.Add(Person);
			for (const TWeakObjectPtr<ATTGuest>& G : Company)
			{
				if (G.IsValid())
				{
					G->Destroy();
				}
			}
			Company.Reset();
			Person.Reset();
		}
		return;
	}
	Person = Bring(Who(), At);
	Company.Reset();
	const std::vector<TTTalk::Person> Others = bHomeward ? CompanyOf(GetKept()) : std::vector<TTTalk::Person>();
	for (size_t K = 0; K < Others.size(); ++K)
	{
		if (const Place Next = BesideIn(All, Home, GetKept(), static_cast<int32>(K)); Next.House >= 0)
		{
			Company.Add(Bring(Others[K], Next));
		}
	}
}

ATTGuest* ATTTale::Bring(TTTalk::Person Whom, const Place& At)
{
	const ATTGameMode* GM = GameMode();
	const bool bElder = Whom == TTTalk::Person::Elder; // somebody the player knows well
	TTFolk::Dress Dress = TTTalk::CastOf(Whom).Look;
	if (bElder)
	{
		Dress.Who = GM->Story->GetProfile()->bMan ? 2 : 1;
	}
	ATTGuest* G = ATTGuest::SpawnGuest(GetWorld(), ETTTask::Errand, At.House, At.Level, TTFolk::Role::Citizen, Stand(At), 0.f, &Dress);
	if (G)
	{
		const TTTalk::Features Features = TTTalk::FaceOf(Whom);
		if (bElder)
		{
			G->TakeAfter(*GM->GetPlayerCharacter(), Features.Age);
		}
		else
		{
			G->SetFace(Features.Seed, Features.Age);
		}
		G->bLooksAtPlayer = true;
	}
	return G;
}

void ATTTale::Leave()
{
	bAwaits = false;
	Company.Insert(Person, 0);
	for (const TWeakObjectPtr<ATTGuest>& G : Company)
	{
		if (G.IsValid())
		{
			// Nobody disappears before the eyes of the player: they stay in their room until the player is gone.
			GameMode()->Errands->Adopt(G.Get());
		}
	}
	Company.Reset();
	Person.Reset();
}

FString ATTTale::GetPrompt(const ATTPedestrian* Whom) const
{
	return bOn && Whom && Whom == Person.Get() && Run.What() == Goal::Talk && !Run.bOver && !GameMode()->Talks.IsOn() ? FString(UTF8_TO_TCHAR(TTTalk::CastOf(Who()).Prompt)) : FString();
}

bool ATTTale::Talk(ATTPedestrian* Whom)
{
	if (GetPrompt(Whom).IsEmpty())
	{
		return false;
	}
	const TTTalk::Cast& Cast = TTTalk::CastOf(Who());
	// Everything that this conversation can leave behind: who plays an act again decides again.
	unsigned Asks = 0;
	for (const TTTalk::Said& S : Cast.With.All)
	{
		for (const TTTalk::Answer& A : S.To)
		{
			Asks |= A.Keeps;
		}
	}
	Run.Hear();
	GameMode()->Talks.Begin(Whom, Cast.With, [this, Asks, bGift = Cast.bGift](unsigned Kept)
	{
		ATTGameMode* GM = GameMode();
		UTTProfile* Profile = GM->Story->GetProfile();
		Profile->TaleKept = static_cast<int32>((GetKept() & ~Asks) | Kept);
		if (bGift)
		{
			const TTBag::Good Gift = IsExplorer() ? TTBag::Good::Coffee : TTBag::Good::Kit;
			GM->Bag.Take(Gift, static_cast<float>(TTBag::SpecOf(Gift).Amount));
		}
		Come(Run.Heard());
	});
	return true;
}

bool ATTTale::IsEmpty(int32 House, int32 Level) const
{
	if (!bOn)
	{
		return false;
	}
	if (House == Home && (Level == Seventh || (Now().Who != TTTalk::Person::None && Level == Sixth) || (Who() == TTTalk::Person::Rosa5 && Level == All[Home].Floors)))
	{
		return true;
	}
	for (const Place& P : Places)
	{
		if (P.House == House && P.Level == Level)
		{
			return true;
		}
	}
	return false;
}

// ---- machines ------------------------------------------------------------------------------------

bool ATTTale::IsThere() const
{
	const ATTGameMode* GM = GameMode();
	const APawn* Pawn = GM->GetPlayerPawn();
	const int32 House = GetHouse();
	if (!Pawn || House == INDEX_NONE)
	{
		return false;
	}
	return GM->Houses->At(Pawn->GetActorLocation()) == House
		|| (Run.What() == Goal::Beat && Now().At == Where::OtherRoof && FVector::Dist2D(TT::ToVector(All[House].At), Pawn->GetActorLocation()) < NearRoof);
}

int32 ATTTale::CountCrew() const { return GameMode()->Heist->GetMachinesLeft(); }

void ATTTale::SendCrewAway()
{
	GameMode()->Heist->SendAway();
	LooksAgain.Reset();
}

/** They come through time: on the roof of the scene, or some floors below the player, and from there on foot. */
void ATTTale::Send(TTWeapons::RobberType Type)
{
	ATTGameMode* GM = GameMode();
	const FVector Here = GM->GetPlayerPawn()->GetActorLocation();
	const int32 House = GetHouse();
	const bool bInside = GM->Houses->At(Here) == House, bRoof = Now().At == Where::OtherRoof, bWaiting = Act == 3 && Scene == 0; // these are in the house already
	const int32 Mine = bInside ? GM->Houses->LevelAt(House, Here) : 0;
	GM->Houses->Open(House);
	const int32 Level = bRoof ? All[House].Floors : bWaiting ? FMath::Max(1, Mine - 1 - Run.Sent % 3) : FMath::Max(0, Mine - 3);
	TArray<FVector> Spots;
	for (const Vec2& At : SpotsAt(All[House], Level))
	{
		const FVector Spot = Stand({House, Level, At});
		bool bFree = true;
		for (const TWeakObjectPtr<ATTRobber>& M : GM->Heist->GetMachines())
		{
			bFree &= !M.IsValid() || M->IsDead() || FVector::Dist(M->GetActorLocation(), Spot) > 130.0;
		}
		if (bFree)
		{
			Spots.Add(Spot);
		}
	}
	Spots.Sort([&](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Here) > FVector::DistSquared2D(B, Here); });
	const FVector At = Spots.IsEmpty() ? FrontOf(House) : Spots[Level == Mine ? 0 : FMath::RandRange(0, FMath::Min(2, Spots.Num() - 1))];
	if (ATTRobber* M = GM->Heist->Send(Type, At, TTStory::ForVault(GetVault(), GetNumber()), Run.Sent))
	{
		M->Prowl.Start(House, &Here);
		if (GetNumber() == LastRoof && Run.Sent == 1)
		{
			Guard = M;
			GuardHad = 0;
			M->HoldsAt = 1.f; // does not fall before both times are used up
		}
	}
}

void ATTTale::RewindGuard()
{
	ATTRobber* M = Guard.Get();
	if (!M || M->IsDead())
	{
		return;
	}
	ATTGameMode* GM = GameMode();
	const float Time = GetWorld()->GetTimeSeconds();
	if (GuardWas.IsEmpty() || Time - GuardWas.Last().Time > 0.2f)
	{
		GuardWas.Add({Time, M->GetActorLocation()});
	}
	while (GuardWas.Num() > 1 && Time - GuardWas[1].Time >= RewindBack)
	{
		GuardWas.RemoveAt(0);
	}
	if (!Rewinds_(GuardHad, M->GetHealth() / FMath::Max(1.f, M->GetMaxHealth())))
	{
		return;
	}
	GM->Effects->TimeBurst(M->GetActorLocation() - FVector(0.0, 0.0, 90.0));
	M->SetActorLocation(GuardWas[0].At, false, nullptr, ETeleportType::TeleportPhysics);
	M->GiveBack(static_cast<float>(RewindGives) * M->GetMaxHealth());
	GM->Effects->TimeBurst(GuardWas[0].At - FVector(0.0, 0.0, 90.0));
	GM->Effects->Play2D(TEXT("S_Rewind"), 0.7f);
	GuardWas.Reset();
	GM->Story->Speak({RewindLine(GuardHad++)}, true);
	M->HoldsAt = GuardHad < Rewinds ? 1.f : 0.f;
	GM->ShowMessage(GuardHad < Rewinds ? TEXT("TIME GOES BACK FOR IT - ONCE MORE LEFT") : TEXT("TIME GOES BACK FOR IT - NOT ONE MORE"), 2.6f, TaleWarm);
}

// ---- Rosa's tapes --------------------------------------------------------------------------------

void ATTTale::ShowTapes()
{
	for (int32 K = 0; K < TapesInAct; ++K)
	{
		const bool bShown = Lying.IsValidIndex(K);
		TapeShapes[K]->SetVisibility(bShown);
		if (bShown)
		{
			TapeShapes[K]->SetStaticMesh(TTArt::Mesh(TEXT("SM_Tape")));
			TapeShapes[K]->SetWorldLocationAndRotation(ATTErrands::Spot(Lying[K].At), FRotator(0.0, Lying[K].Number * 74.0, 0.0));
		}
	}
}

bool ATTTale::Holds(const FVector& Where) const
{
	const auto Near = [&Where](const FVector& At) { return FVector::Dist2D(At, Where) < 120.0 && FMath::Abs(At.Z - Where.Z) < 150.0; };
	for (const FTape& T : Lying)
	{
		if (Near(Stand(T.At)))
		{
			return true;
		}
	}
	for (const int32 K : GetThings())
	{
		if (Near(Stand(Places[K])))
		{
			return true;
		}
	}
	return false;
}

void ATTTale::Listen(const FVector& Here)
{
	ATTGameMode* GM = GameMode();
	for (int32 K = 0; K < Lying.Num(); ++K)
	{
		const FTape T = Lying[K];
		const FVector At = Stand(T.At);
		const double Far = FVector::Dist2D(At, Here);
		if (FMath::Abs(At.Z - Here.Z) > 170.0 || Far > TapeHeard)
		{
			continue;
		}
		if (!(Heard >> T.Number & 1u))
		{
			Heard |= 1u << T.Number;
			GM->ShowMessage(TEXT("A TAPE IS RUNNING SOMEWHERE ON THIS FLOOR"), 3.f, TaleWarm);
			GM->Effects->Play2D(TEXT("S_TorchLow"), 0.4f);
		}
		if (Far > TaleReach)
		{
			continue;
		}
		Lying.RemoveAt(K);
		ShowTapes();
		const Tape& Is = TapeOf(T.Number);
		GM->Effects->Play2D(TEXT("S_Cloth"), 0.8f);
		GM->Story->Speak({{Is.Id, "ROSA", Is.Text}}, false);
		GM->Story->Count(TTFeat::Count::Tapes, 1 << T.Number);
		GM->Story->TellTape(T.Number);
		GM->Story->GetProfile()->Save();
		return;
	}
}

FString ATTTale::TapesName(const UTTProfile& P, bool bSmall)
{
	const FString Name = UTF8_TO_TCHAR(TapesTitle(IsPast(P.TaleSeen, P.TaleDone, TruthTold)));
	return bSmall ? InSmall(Name) : Name;
}

FString ATTTale::TapeVoice(const UTTProfile& P) { return UTF8_TO_TCHAR(TTTale::TapeVoice(IsPast(P.TaleSeen, P.TaleDone, TruthTold))); }

bool ATTTale::IsUnsaid(TTStory::Moment Moment) const
{
	return bOn && (TTTale::IsUnsaid(Moment, Act) || (!IsVault() && (Moment == TTStory::Moment::Guard || Moment == TTStory::Moment::GuardDown)));
}

FString ATTTale::GetStarText() const { return bHomeward ? FString() : UTF8_TO_TCHAR(TextOf(ExtraOf(Act, Scene, IsExplorer()), Par).c_str()); }
bool ATTTale::HasStar() const { return Earned(ExtraOf(Act, Scene, IsExplorer()), Run, Par); }

void ATTTale::Hunt(ATTRobber& M, float DeltaSeconds)
{
	const ATTGameMode* GM = GameMode();
	const APawn* Pawn = GM->GetPlayerPawn();
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	if (!Pawn || !Player || Player->IsDead() || GM->IsPlayerRespawning())
	{
		return;
	}
	const FVector Here = Pawn->GetActorLocation();
	const float Time = GetWorld()->GetTimeSeconds();
	float& Next = LooksAgain.FindOrAdd(&M);
	if (const int32 House = GM->Houses->At(Here); House != INDEX_NONE && Time > Next)
	{
		Next = Time + 8.f;
		if (M.Prowl.Start(House, &Here))
		{
			return;
		}
	}
	M.Prowl.Go(Here, DeltaSeconds);
}

bool ATTTale::Excuses(TTLogic::Crime Crime, const FVector& Where) const
{
	if (!bOn || (Crime != TTLogic::Crime::ShotsFired && Crime != TTLogic::Crime::Assault && Crime != TTLogic::Crime::CopAssault))
	{
		return false;
	}
	const APawn* Pawn = GameMode()->GetPlayerPawn();
	for (const TWeakObjectPtr<ATTRobber>& M : GameMode()->Heist->GetMachines())
	{
		if (M.IsValid() && Pawn && FVector::Dist2D(M->GetActorLocation(), Pawn->GetActorLocation()) < 7000.0)
		{
			return true;
		}
	}
	const int32 House = GetHouse();
	return House != INDEX_NONE && Fights(Now().What) && FVector::Dist2D(TT::ToVector(All[House].At), Where) < 6000.0;
}

// ---- one step ------------------------------------------------------------------------------------

void ATTTale::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ATTGameMode* GM = GameMode();
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!bOn || bFinished || !Player || !Pawn)
	{
		return;
	}
	const float RealSeconds = DeltaSeconds / FMath::Max(0.01f, GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation());
	CardAge += RealSeconds;
	if (bTaskDue && CardAge > (bWakes ? WakeFor : CardFor))
	{
		bTaskDue = false;
		GM->ShowMessage(bHomeward ? FString(UTF8_TO_TCHAR(TTTalk::CastOf(Who()).Prompt)).ToUpper() : FString(UTF8_TO_TCHAR(IsVault() ? Now().Task : TaskFor(Now(), IsExplorer()))), 4.f, TaleWarm);
	}
	if (GM->IsPlayerRespawning() || Player->IsDead())
	{
		return;
	}
	if (Wait > 0.f)
	{
		if (const FTTRadioLine* Line = bEnding && !bTurned ? GM->Story->GetLine() : nullptr; Line && Line->Id.StartsWith(TurnsWithLine))
		{
			bTurned = true;
			GM->Effects->Play2D(TEXT("S_Lesson"), 0.9f);
		}
		if (GM->Talks.IsOn() || (Wait -= RealSeconds) > 0.f)
		{
			return;
		}
		// After a vault and at the very end the words come first: the page about the act would cut them off.
		if (Scene + 1 == Scenes && GM->Story->IsTalking() && (Late += RealSeconds) < HearsOut)
		{
			Wait = 0.01f;
			return;
		}
		Late = 0.f;
		if (bEnding && !bTurned) // nobody was heard; the clock goes on all the same
		{
			bTurned = true;
			Wait = 4.f;
		}
		else if (IsVault() && Run.bMeets)
		{
			GoHome();
		}
		else if (Scene + 1 < Scenes)
		{
			Begin(Scene + 1, false);
		}
		else
		{
			bFinished = true;
			Hold(false);
		}
		return;
	}
	Run.Hurt += FMath::Max(0.f, HealthWas - Player->GetHealth()) / FMath::Max(1.f, Player->GetMaxHealth());
	HealthWas = Player->GetHealth();
	if (IsVault())
	{
		Run.Falls = FMath::Max(Run.Falls, GM->Story->GetRewinds());
		Run.Took = GM->Mission->GetRunSeconds();
		if (GM->Mission->GetState() == ETTMissionState::Complete && !Run.bOver)
		{
			Come(Run.Reach());
		}
		return;
	}
	const FVector Here = Pawn->GetActorLocation();
	const int32 House = GM->Houses->At(Here);
	if (bAwaits)
	{
		Invite();
	}
	if (Run.What() == Goal::Take && !Player->IsInVehicle())
	{
		for (size_t K = 0; K < Places.size(); ++K)
		{
			const FVector At = Stand(Places[K]);
			if (bTaken[K] || FVector::Dist2D(At, Here) > TaleReach || FMath::Abs(At.Z - Here.Z) > 170.0)
			{
				continue;
			}
			bTaken[K] = true;
			++Run.Got;
			const Thing What = ThingOf(Act, Scene, IsExplorer());
			GM->Effects->Play2D(What == Thing::Sender || What == Thing::Fuse ? TEXT("S_Unlock") : What == Thing::Page ? TEXT("S_Paper") : TEXT("S_Cloth"), 0.8f);
			if (Run.Got < Now().Count)
			{
				GM->ShowMessage(FString::Printf(TEXT("%d OF %d"), Run.Got, Now().Count), 1.6f);
			}
			ShowThings();
		}
	}
	if (!Player->IsInVehicle())
	{
		Listen(Here);
	}
	RewindGuard();
	// Whoever has come as far as the other house begins there again.
	if (!Places.empty() && Places[0].House != Home && House == Places[0].House)
	{
		Back = FrontOf(House);
	}
	const Event What = Run.Update(RealSeconds, CountCrew(), Now().What == Goal::Leave ? House == Home : IsThere());
	if (What == Event::Send)
	{
		Send(TypeOf(Run.Crew[static_cast<size_t>(Run.Sent - 1) % Run.Crew.size()]));
	}
	else
	{
		Come(What);
	}
	for (int32 K = 0; K < 3; ++K)
	{
		if (Shapes[K]->IsVisible())
		{
			const double T = GetWorld()->GetTimeSeconds();
			const Thing Is = ThingOf(Act, Scene, IsExplorer());
			const bool bFloats = !StandsOnFloor(Is);
			Shapes[K]->SetWorldLocationAndRotation(ATTErrands::Spot(Places[K]) + FVector(0.0, 0.0, bFloats ? 80.0 + 6.0 * FMath::Sin(T * 2.2 + K) : RestsAt(Is)), FRotator(0.0, bFloats ? T * 70.0 : 0.0, 0.0));
		}
	}
}

void ATTTale::Come(Event What)
{
	ATTGameMode* GM = GameMode();
	if (What == Event::Half)
	{
		Say(When::Half);
	}
	else if (What == Event::Meet)
	{
		Say(When::Meet);
		if (IsVault())
		{
			Reward();
			KeepBest(GetNumber()); // the act is won, whatever comes after it
			Wait = ResultFor;
			return;
		}
		bAwaits = true;
		GM->ShowMessage(FString(UTF8_TO_TCHAR(TTTalk::CastOf(Who()).Prompt)).ToUpper(), 3.f, TaleWarm);
		GM->Effects->Play2D(TEXT("S_Paper"), 0.6f);
	}
	else if (What == Event::Failed)
	{
		Again(TEXT("TOO LATE - TIME REWINDS"));
	}
	if (What != Event::Done)
	{
		return;
	}
	if (bHomeward)
	{
		// The picture is black, and somebody tells how it was. With the second line the clock goes on.
		TurnsWithLine = UTF8_TO_TCHAR(LinesFor(Act, Scene, When::End, IsExplorer(), GetKept())[TurnsWith].Id);
		bEnding = true;
		bTurned = false;
		CardAge = 0.f;
		Wait = 6.f;
		Hold(true);
		Say(When::End);
		KeepBest((GetNumber() + 1) % Last);
		return;
	}
	SendCrewAway();
	Leave();
	ShowThings();
	Say(When::End);
	Wait = IsVault() ? ResultFor : static_cast<float>(Pause);
	Reward();
	KeepBest((GetNumber() + 1) % Last);
}

void ATTTale::GoHome()
{
	ATTGameMode* GM = GameMode();
	bHomeward = true;
	bFell = false;
	Back = Stand(RoomIn(All, Home));
	GM->CancelRespawn();
	if (GM->Wanted)
	{
		GM->Wanted->Clear(false);
	}
	Prepare();
	GM->GetPlayerCharacter()->RespawnAt(Back, 0.f);
	HealthWas = GM->GetPlayerCharacter()->GetHealth();
	bAwaits = true;
	CardAge = 0.f;
	bWakes = bTaskDue = true;
	UE_LOG(LogTimeTorch, Log, TEXT("Campaign: home"));
}

void ATTTale::Hold(bool bStill)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (APawn* Pawn = PC ? PC->GetPawn() : nullptr; Pawn && (bStill || bEnding))
	{
		bStill ? Pawn->DisableInput(PC) : Pawn->EnableInput(PC);
	}
}

void ATTTale::Reward()
{
	ATTGameMode* GM = GameMode();
	const bool bStar = HasStar();
	if (bStar)
	{
		GM->Story->Count(TTFeat::Count::Stars, 1 << GetNumber());
	}
	if (IsVault())
	{
		GM->Folk->Earn(PrizeOf(Act));
		GM->Story->GetProfile()->TaleDone = CheckedDone(GM->Story->GetProfile()->TaleDone | 1 << Act);
		GM->Story->Count(TTFeat::Count::Acts, 1 << Act);
	}
	else
	{
		GM->ShowMessage(bStar ? TEXT("DONE  -  STAR EARNED") : TEXT("DONE"), bStar ? 2.4f : 1.6f, TaleGood);
	}
}

void ATTTale::KeepBest(int32 NextScene)
{
	UTTProfile* Profile = GameMode()->Story->GetProfile();
	Profile->TaleScene = NextScene;
	Profile->Save();
}

bool ATTTale::Again(const TCHAR* Text)
{
	ATTGameMode* GM = GameMode();
	if (!bOn || GM->IsPlayerRespawning() || !GM->GetPlayerCharacter())
	{
		return false;
	}
	++Run.Falls;
	if (IsVault())
	{
		return false;
	}
	bFell = true;
	GM->Talks.Close();
	GM->Story->RefillTorch();
	GM->Rewind(Back, Text);
	return true;
}

void ATTTale::Prepare()
{
	// The floors have to be there before somebody stands on them.
	if (const int32 House = bOn ? GameMode()->Houses->At(Back) : INDEX_NONE; House != INDEX_NONE)
	{
		GameMode()->Houses->Open(House);
	}
}

void ATTTale::Returned()
{
	if (bOn && bFell)
	{
		if (bHomeward)
		{
			bFell = false; // the vault is done; only the way to her begins again
		}
		else
		{
			Set();
		}
	}
}

// ---- what the screen shows -----------------------------------------------------------------------

TArray<int32> ATTTale::GetThings() const
{
	TArray<int32> Out;
	for (size_t K = 0; bOn && Run.What() == Goal::Take && !Run.bOver && K < Places.size(); ++K)
	{
		if (!bTaken[K])
		{
			Out.Add(static_cast<int32>(K));
		}
	}
	return Out;
}

void ATTTale::ShowThings()
{
	static const TCHAR* Meshes[] = {TEXT("SM_Torch"), TEXT("SM_Page"), TEXT("SM_Lantern"), TEXT("SM_Beacon"), TEXT("SM_Bomb"), TEXT("SM_Hand"), TEXT("SM_KeyCard"), TEXT("SM_Coffee"), TEXT("SM_InPicture"), TEXT("SM_InClock")};
	static_assert(UE_ARRAY_COUNT(Meshes) == ThingKinds);
	const TArray<int32> There = GetThings();
	for (int32 K = 0; K < 3; ++K)
	{
		const bool bShown = There.Contains(K);
		Shapes[K]->SetVisibility(bShown);
		Lights[K]->SetVisibility(bShown);
		if (bShown)
		{
			const Thing What = ThingOf(Act, Scene, IsExplorer());
			Shapes[K]->SetStaticMesh(TTArt::Mesh(Meshes[static_cast<int32>(What)]));
			Shapes[K]->SetWorldLocation(ATTErrands::Spot(Places[K]));
			Shapes[K]->SetWorldScale3D(FVector(SizeOf(What)));
			Lights[K]->SetWorldLocation(ATTErrands::Spot(Places[K]) + FVector(30.0, 0.0, 95.0));
			Lights[K]->SetLightColor(What == Thing::Sender || What == Thing::Fuse ? FLinearColor(1.f, 0.16f, 0.08f) : What == Thing::Page ? FLinearColor(0.35f, 1.f, 0.45f) : FLinearColor(1.f, 0.6f, 0.2f));
		}
	}
}

FString ATTTale::GetTitle() const
{
	return FString::Printf(TEXT("%s  -  %d.%d  %s"), UTF8_TO_TCHAR(TTTale::CampaignName), Act + 1, Scene + 1, UTF8_TO_TCHAR(Now().Title));
}

FString ATTTale::GetObjective() const
{
	if (!bOn || IsVault())
	{
		return FString();
	}
	if (Wait > 0.f || Run.bOver)
	{
		return TEXT("...");
	}
	const FString Task = InSmall(UTF8_TO_TCHAR(TaskFor(Now(), IsExplorer())));
	const FString Clock = Run.Left > 0.0 && !Run.bHeard ? FString::Printf(TEXT("  -  %d s"), FMath::CeilToInt32(Run.Left)) : FString();
	switch (Run.What())
	{
	case Goal::Take: return (Now().Count > 1 ? FString::Printf(TEXT("%s  (%d of %d)"), *Task, Run.Got, Now().Count) : Task) + Clock;
	case Goal::Beat: return FString::Printf(TEXT("%s  (%d left)"), *Task, Run.CrewSize() - Run.Sent + CountCrew());
	case Goal::Hold: return IsThere() ? Task + Clock : FString(TEXT("Get back into the building"));
	case Goal::Talk: return UTF8_TO_TCHAR(TTTalk::CastOf(Who()).Prompt) + Clock;
	default: return Task + Clock;
	}
}

TArray<FTTErrandMark> ATTTale::GetMarks() const
{
	TArray<FTTErrandMark> Out;
	const ATTGameMode* GM = GameMode();
	const APawn* Pawn = GM->GetPlayerPawn();
	if (!bOn || !Pawn || IsVault() || Wait > 0.f || Run.bOver)
	{
		return Out;
	}
	const FVector Here = Pawn->GetActorLocation();
	const auto Add = [&](const FVector& Middle, const TCHAR* Text)
	{
		const int32 Level = FMath::Max(0, FMath::RoundToInt32((Middle.Z - TaleStanding - ATTCityGenerator::RoomFloor) / TTHouse::Storey));
		Out.Add({Middle + FVector(0.0, 0.0, 70.0), FMath::Abs(Middle.Z - Here.Z) > 170.0 ? FString::Printf(TEXT("FLOOR %d"), Level + 1) : FString(Text)});
	};
	switch (Run.What())
	{
	case Goal::Take:
		for (const int32 K : GetThings())
		{
			Add(Stand(Places[K]), TEXT("HERE"));
		}
		break;
	case Goal::Talk:
		Add(Stand(PersonIn(All, Home, Act, Scene, GetKept())), TEXT("TALK"));
		break;
	case Goal::Leave:
		Out.Add({FrontOf(Home) + FVector(0.0, 0.0, 120.0), TEXT("WAY OUT")});
		break;
	default:
		if (IsThere())
		{
			for (const TWeakObjectPtr<ATTRobber>& M : GM->Heist->GetMachines())
			{
				if (M.IsValid() && !M->IsDead())
				{
					Add(M->GetActorLocation(), TEXT("MACHINE"));
				}
			}
		}
		if (Out.IsEmpty() && !Places.empty())
		{
			Add(Stand(Places[0]), TEXT("HERE"));
		}
		break;
	}
	return Out;
}

bool ATTTale::GetCard(FCard& Out) const
{
	if (bOn && bEnding)
	{
		Out.Head = TEXT("THE CITY CLOCK");
		Out.Title = UTF8_TO_TCHAR(bTurned ? ClockAfter(GetKept()) : ClockBefore);
		Out.Share = Out.Dark = FMath::Clamp(CardAge / 1.8f, 0.f, 1.f);
		return !bFinished;
	}
	const float For = bWakes ? WakeFor : CardFor;
	if (!bOn || CardAge > For + CardGoes)
	{
		return false;
	}
	const float Goes = 1.f - FMath::Clamp((CardAge - For) / CardGoes, 0.f, 1.f);
	Out.Head = bHomeward ? FString(UTF8_TO_TCHAR(CampaignName)) : Scene ? FString::Printf(TEXT("%d.%d"), Act + 1, Scene + 1) : FString::Printf(TEXT("ACT %s  -  %s"), UTF8_TO_TCHAR(NumeralOf(Act)), UTF8_TO_TCHAR(ActOf(Act).Name));
	Out.Title = bHomeward ? FString(TEXT("SEVEN PAST SEVEN")) : FString(UTF8_TO_TCHAR(Now().Title));
	Out.Text = bHomeward ? FString(TEXT("For the last time.")) : Scene ? TEXT("FOR THE STAR: ") + GetStarText() : FString(UTF8_TO_TCHAR(ActOf(Act).About));
	Out.Share = FMath::Min(Goes, bWakes ? 1.f : FMath::Clamp(CardAge / 0.6f, 0.f, 1.f));
	Out.Dark = bWakes ? Goes : 0.f;
	return true;
}
