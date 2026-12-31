#include "TTErrands.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTHouses.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTTrafficManager.h"
#include "TTWantedSystem.h"

namespace
{
	using TTErrand::Place;
	/** The middle of a standing person above the floor. */
	constexpr double ErrandStanding = 92.0;
	/** Who has nothing more to do leaves when the player is so far away. */
	constexpr double GoneBeyond = 4500.0;
	const FLinearColor GoodColor(0.5f, 1.f, 0.5f), BadColor(1.f, 0.45f, 0.3f);

	Place PlaceInStreet(const TTLogic::Vec2& At)
	{
		Place P;
		P.At = At;
		return P;
	}
	FVector OnPavement(const TTLogic::Vec2& At) { return TT::ToVector(At, TTLogic::SidewalkHeight + ErrandStanding); }
}

ATTErrands::ATTErrands()
{
	using TTErrand::Pages;
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	for (int32 K = 0; K < Pages; ++K)
	{
		Shapes[K] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Thing%d"), K));
		Shapes[K]->SetupAttachment(GetRootComponent());
		Shapes[K]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shapes[K]->SetVisibility(false);
		Lights[K] = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light%d"), K));
		Lights[K]->SetupAttachment(GetRootComponent());
		TT::SoftLight(Lights[K].Get(), 6.f, 6.f);
		Lights[K]->SetAttenuationRadius(320.f);
		Lights[K]->SetCastShadows(false);
		Lights[K]->MaxDrawDistance = 6000.f;
		Lights[K]->MaxDistanceFadeRange = 1000.f;
		Lights[K]->SetVisibility(false);
	}
	Board.Shuffle(static_cast<uint32>(FMath::Rand()));
}

ATTErrands* ATTErrands::Get(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	return GM ? GM->Errands.Get() : nullptr;
}

void ATTErrands::StartNow(TTErrand::Kind Which)
{
	using namespace TTErrand;
	Stop();
	Board.Had = ((1u << Kinds) - 1u) & ~(1u << static_cast<int32>(Which));
	Board.Left = 0.0;
}

FVector ATTErrands::Spot(const TTErrand::Place& Where)
{
	return TT::ToVector(Where.At, Where.House < 0 ? TTLogic::SidewalkHeight : ATTCityGenerator::RoomFloor + Where.Level * TTHouse::Storey);
}

void ATTErrands::Message(const FString& Text, float Seconds, bool bGood) const
{
	ATTGameMode::Get(this)->ShowMessage(Text, Seconds, bGood ? GoodColor : BadColor);
}

/** Not hunted, nothing else going on, and the way of driving is known. In explorer mode too: nobody shoots there. */
bool ATTErrands::IsFree() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!bEnabled || !Pawn || !GM->Story || !GM->Story->HasStarted() || !GM->Mission || !GM->Heist || !GM->Wanted || GM->Wanted->GetWantedLevel() > 0)
	{
		return false;
	}
	const ETTMissionState State = GM->Mission->GetState();
	return (State == ETTMissionState::GoToMaze || State == ETTMissionState::Complete) && Pawn->GetActorLocation().X < TTLogic::HalfExtent + TTLogic::RoadWidth
		&& GM->Heist->IsQuiet() && !GM->Story->GetResult() && GM->Story->GetLesson() >= TTStory::Lesson::LeaveCar && !GM->Story->IsLearning();
}

// ---- people ------------------------------------------------------------------------------------

const ATTErrands::FHelper* ATTErrands::Find(const ATTPedestrian* Who) const
{
	return Who ? Helpers.FindByPredicate([Who](const FHelper& H) { return H.Who.Get() == Who; }) : nullptr;
}

ATTGuest* ATTErrands::FindPart(EPart Part) const
{
	const FHelper* H = Helpers.FindByPredicate([Part](const FHelper& One) { return One.Part == Part; });
	return H ? H->Who.Get() : nullptr;
}

ATTGuest* ATTErrands::GetHelper(int32 InNumber) const
{
	const FHelper* H = Helpers.FindByPredicate([InNumber](const FHelper& One) { return One.Number == InNumber; });
	return H ? H->Who.Get() : nullptr;
}

void ATTErrands::ForEachHelper(TFunctionRef<void(ATTGuest*)> Do) const
{
	for (const FHelper& H : Helpers)
	{
		if (H.Who.IsValid())
		{
			Do(H.Who.Get());
		}
	}
	for (const TWeakObjectPtr<ATTGuest>& G : Leaving)
	{
		if (G.IsValid())
		{
			Do(G.Get());
		}
	}
	if (const ATTTale* Tale = ATTTale::Get(this); Tale && Tale->GetPerson())
	{
		Do(Tale->GetPerson());
		for (const TWeakObjectPtr<ATTGuest>& G : Tale->GetCompany())
		{
			if (G.IsValid())
			{
				Do(G.Get());
			}
		}
	}
}

ATTGuest* ATTErrands::Hire(EPart Part, int32 InNumber, const TTFolk::Dress& Look, bool bWoman, TTFolk::Role Job, const FVector& At, float Yaw, int32 House, int32 Level)
{
	TTFolk::Dress Dress = Look;
	Dress.Who = bWoman ? 1 : 2;
	ATTGuest* G = ATTGuest::SpawnGuest(GetWorld(), ETTTask::Errand, House, Level, Job, At, Yaw, &Dress);
	if (G)
	{
		G->bLooksAtPlayer = Part == EPart::Giver;
		Helpers.Add({G, Part, InNumber, false});
	}
	return G;
}

void ATTErrands::Dismiss()
{
	for (const FHelper& H : Helpers)
	{
		if (H.Who.IsValid())
		{
			H.Who->Release();
			Leaving.Add(H.Who);
		}
	}
	Helpers.Reset();
}

void ATTErrands::Adopt(ATTGuest* Who)
{
	Who->Release();
	Leaving.Add(Who);
}

void ATTErrands::Tidy()
{
	const APawn* Pawn = ATTGameMode::Get(this)->GetPlayerPawn();
	const bool bEmpty = ATTGameMode::Get(this)->Story->IsCityEmpty(); // among zombies and in a match nobody walks home
	for (int32 K = Leaving.Num() - 1; K >= 0; --K)
	{
		ATTGuest* G = Leaving[K].Get();
		const FVector Off = G ? G->GetActorLocation() - Pawn->GetActorLocation() : FVector::ZeroVector;
		if (!G || bEmpty || Off.Size2D() > GoneBeyond || FMath::Abs(Off.Z) > 500.0)
		{
			if (G)
			{
				G->Destroy();
			}
			Leaving.RemoveAtSwap(K);
		}
	}
}

bool ATTErrands::IsGiver(const ATTPedestrian* Who) const
{
	using namespace TTErrand;
	if (!Who || !bPost)
	{
		return false;
	}
	if (Board.Which == Kind::Score)
	{
		const ATTGuest* G = Cast<ATTGuest>(Who);
		return G && G->GetTask() == ETTTask::Busker && FVector::Dist2D(G->GetActorLocation(), TT::ToVector(Post.At)) < 600.0;
	}
	return Who == FindPart(EPart::Giver);
}

FString ATTErrands::GetPrompt(const ATTPedestrian* Who) const
{
	if (!Who)
	{
		return FString();
	}
	if (const ATTTale* Tale = ATTTale::Get(this); Tale && Who == Tale->GetPerson())
	{
		return Tale->GetPrompt(Who);
	}
	if (IsPosted() && IsGiver(Who))
	{
		return FString(TEXT("Ask: ")) + UTF8_TO_TCHAR(GetJob().Name);
	}
	const FHelper* H = Find(Who);
	if (!H || H->bDone)
	{
		return FString();
	}
	return H->Part == EPart::Witness ? FString(TEXT("Ask: who was it?")) : H->Part == EPart::Suspect ? FString(TEXT("Accuse: you are the machine!")) : FString();
}

bool ATTErrands::Talk(ATTPedestrian* Who)
{
	using namespace TTErrand;
	ATTGameMode* GM = ATTGameMode::Get(this);
	const Words& Job = GetJob();
	if (GM->Tale && Who && Who == GM->Tale->GetPerson())
	{
		return GM->Tale->Talk(Who);
	}
	if (IsPosted() && IsGiver(Who) && IsFree())
	{
		Board.Ask();
		Who->TalkTo(6.f);
		GM->Folk->Speak(Who, FString(UTF8_TO_TCHAR(Job.Voice)) + TEXT("Ask"), UTF8_TO_TCHAR(TTFolk::CharacterOf(Job.Giver).Title), UTF8_TO_TCHAR(Job.Ask), true);
		return true;
	}
	FHelper* H = const_cast<FHelper*>(Find(Who));
	if (!H)
	{
		return false;
	}
	if (H->Part == EPart::Witness)
	{
		const int32 Which = Party.Clues[H->Number - Suspects];
		const Look& Machine = Party.Looks[Party.Machine];
		const Clue& What = ClueOf(Machine, Which);
		static const TCHAR* Voices[] = {TEXT("E_Top"), TEXT("E_Hat"), TEXT("E_Extra")};
		const int32 Of = Which == 0 ? Machine.Top : Which == 1 ? Machine.Hat : Machine.Extra;
		Known[Which] = UTF8_TO_TCHAR(What.Short);
		H->bDone = true;
		Who->TalkTo(3.f);
		GM->Folk->Speak(Who, FString::Printf(TEXT("%s%d"), Voices[Which], Of + 1), TEXT("WITNESS"), UTF8_TO_TCHAR(What.Text), true);
		GM->Effects->Play2D(TEXT("S_Token"), 0.5f);
		return true;
	}
	if (H->Part != EPart::Suspect)
	{
		return true;
	}
	if (H->Number == Party.Machine)
	{
		Unmask(FHelper(*H));
		return true;
	}
	if (H->bDone)
	{
		return false;
	}
	H->bDone = true;
	Who->TalkTo(3.f);
	GM->Folk->Speak(Who, Who->IsWoman() ? TEXT("E_WrongW") : TEXT("E_WrongM"), TEXT("PASSER-BY"), UTF8_TO_TCHAR(WrongText(Who->IsWoman())), true);
	Board.Left = FMath::Max(1.0, Board.Left - WrongSeconds);
	Message(FString::Printf(TEXT("WRONG: %d SECONDS LOST"), FMath::RoundToInt32(WrongSeconds)), 2.f, false);
	return true;
}

/** The right one: a machine steps out of the clothes. */
void ATTErrands::Unmask(const FHelper& Machine)
{
	using namespace TTErrand;
	ATTGameMode* GM = ATTGameMode::Get(this);
	const FVector At = Machine.Who.IsValid() ? Machine.Who->GetActorLocation() : TT::ToVector(Post.At, OnPavement({}).Z);
	if (Machine.Who.IsValid())
	{
		Machine.Who->Destroy();
	}
	Helpers.RemoveAll([&Machine](const FHelper& H) { return H.Number == Machine.Number; });
	// The machines have the voice of the player.
	GM->Folk->Speak(nullptr, GM->GetPlayerCharacter()->IsMan() ? TEXT("BM_Found") : TEXT("B_Found"), TEXT("MACHINE"), UTF8_TO_TCHAR(FoundText), true);
	bFound = true;
	if (GM->Story->IsExplorer())
	{
		GM->Effects->TimeBurst(At - FVector(0.0, 0.0, 90.0));
		GM->Effects->Play(TEXT("S_SendHome"), At, 0.8f);
		Pause = 2.6;
		Win();
		return;
	}
	bFight = true;
	Board.Left = FMath::Max(Board.Left, UnmaskSeconds);
	GM->Heist->Single(At, [this]()
	{
		bFight = false;
		Win();
	});
	GM->Traffic->PanicAround(At, 2500.f);
	GM->ShowMessage(TEXT("THE MACHINE IS FOUND - SWITCH IT OFF"), 2.5f, FLinearColor(0.45f, 0.65f, 1.f));
}

// ---- begin and end -----------------------------------------------------------------------------

/** Somebody comes who needs help. */
void ATTErrands::Begin()
{
	using namespace TTErrand;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const FVector Here = GM->GetPlayerPawn()->GetActorLocation();
	const Words& Job = GetJob();
	bPost = false;
	if (Board.Which == Kind::Score)
	{
		const std::vector<TTHouse::Post>& Stands = GM->Folk->GetStands();
		const int32 Best = NearestOf(Stands, TT::ToVec2(Here));
		if (Best < 0 || (Stands[Best].At - TT::ToVec2(Here)).Length() > TTErrand::Left - 500.0)
		{
			Board.Leave();
			Board.Left = 1.0; // no musician near: another job
			return;
		}
		Post = Stands[Best];
	}
	else
	{
		const std::vector<TTHouse::Post> Posts = PostsAround(TT::ToVec2(Here), Nearest, Farthest);
		if (Posts.empty())
		{
			Board.Leave();
			return;
		}
		// Nobody appears before the eyes of the player, if it can be helped.
		for (int32 Try = 0; Try < 8; ++Try)
		{
			Post = Posts[Board.Roll(static_cast<int32>(Posts.size()))];
			if (!GM->Traffic->CanPlayerSee(OnPavement(Post.At)))
			{
				break;
			}
		}
		Hire(EPart::Giver, INDEX_NONE, TTFolk::CharacterOf(Job.Giver).Look, Job.bWoman, Job.Giver, OnPavement(Post.At), Post.Turn * 90.f);
	}
	bPost = true;
	if (!bTold)
	{
		bTold = true;
		Message(TEXT("SOMEBODY NEEDS HELP: FOLLOW THE GREEN MARK"), 3.5f, true);
	}
	GM->Effects->Play2D(TEXT("S_Lesson"), 0.4f);
	UE_LOG(LogTimeTorch, Log, TEXT("Side job: %s at %s"), UTF8_TO_TCHAR(Job.Name), *TT::ToVector(Post.At).ToCompactString());
}

void ATTErrands::Answer(bool bYes)
{
	if (!IsAsked())
	{
		return;
	}
	if (!bYes)
	{
		Board.Answer(false);
		return;
	}
	Board.Answer(true, 1.0);
	Board.Left = Start();
	Message(UTF8_TO_TCHAR(GetJob().Name), 2.5f, true);
}

double ATTErrands::Start()
{
	using namespace TTErrand;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const std::vector<TTHouse::House>& All = GM->City->GetHouses();
	const TTLogic::Vec2 Here = TT::ToVec2(GM->GetPlayerPawn()->GetActorLocation());
	const int32 Done = Board.Done[static_cast<int32>(Board.Which)];
	Places.Reset();
	Bombs.Reset();
	Number = 0;
	Still = Loud = 0.0;
	bFirstPicture = bFound = bFight = bPicture = false;
	for (FString& K : Known)
	{
		K.Reset();
	}
	switch (Board.Which)
	{
	case Kind::Parcel:
		// Who gets it is there as soon as their floor is (TickParcel).
		Goal = ParcelFor(All, Here, Done, NextDice());
		return ParcelSeconds(Here, Goal);
	case Kind::Photo:
		Sight = SightFor(All, TT::ToVec2(GM->Mission->GetEntranceLocation()), Here, NextDice() >> 12);
		return PhotoSeconds;
	case Kind::Signal:
		Places.Add(SignalFor(All, Here, Done, NextDice()));
		Beep = 0.5;
		return SignalSeconds;
	case Kind::Disguise:
	{
		Party = PartyFor(NextDice());
		int32 BI = 0, BJ = 0;
		TTLogic::BlockOf(Post.At, BI, BJ);
		const std::vector<TTHouse::Post> Round = PartyPlaces(BI, BJ);
		ATTGuest* Giver = FindPart(EPart::Giver);
		for (int32 K = 0; K < Crowd; ++K)
		{
			const TTHouse::Post& At = Round[Party.Places[K]];
			TTFolk::Dress Dress;
			bool bWoman = Party.bWomen[K];
			if (K < Suspects)
			{
				const Clue &Top = TopClue(Party.Looks[K].Top), &Hat = HatClue(Party.Looks[K].Hat), &Extra = ExtraClue(Party.Looks[K].Extra);
				Dress.Top = Top.Color;
				Dress.Things[0] = {Hat.Shape, Hat.Color};
				Dress.Things[1] = {Extra.Shape, Extra.Color};
			}
			else
			{
				bWoman = Party.Clues[K - Suspects] != 1; // as in the recordings
			}
			Hire(K < Suspects ? EPart::Suspect : EPart::Witness, K, Dress, bWoman, TTFolk::Role::Citizen, OnPavement(At.At), At.Turn * 90.f);
			// Who asked for help stands among them.
			if (Giver && FVector::Dist2D(Giver->GetPost(), TT::ToVector(At.At)) < 150.0)
			{
				Giver->MovePost(FRotator(0.0, Post.Turn * 90.0 + 90.0, 0.0).Vector() * 220.0);
			}
		}
		return DisguiseSeconds;
	}
	case Kind::Bombs:
		for (const Place& P : BombsFor(All, Here, Done, NextDice()))
		{
			Bombs.Add(P);
		}
		Places.Add(Bombs[0]);
		return BombSeconds(PlaceInStreet(Here), Bombs[0], 0);
	default:
		for (const Place& P : PagesFor(All, Post.At, NextDice()))
		{
			Places.Add(P);
		}
		Number = Places.Num();
		Song = 1;
		return ScoreSeconds;
	}
}

void ATTErrands::Finish(TTErrand::Event What)
{
	using namespace TTErrand;
	if (What == Event::None || What == Event::Refused)
	{
		return;
	}
	ATTGameMode* GM = ATTGameMode::Get(this);
	const Words& Job = GetJob();
	const auto Says = [this, &Job](const TCHAR* Part, const char* Text)
	{
		// Who asked for help says it when the player stands there, otherwise it comes over the radio.
		const FString Recording = FString(UTF8_TO_TCHAR(Job.Voice)) + Part, Title = UTF8_TO_TCHAR(TTFolk::CharacterOf(Job.Giver).Title), Said = UTF8_TO_TCHAR(Text);
		LaterAt = Clock + Pause;
		Later = [this, Giver = TWeakObjectPtr<ATTGuest>(FindPart(EPart::Giver)), Recording, Title, Said]()
		{
			const ATTGameMode* Game = ATTGameMode::Get(this);
			const APawn* Pawn = Game->GetPlayerPawn();
			ATTGuest* Near = Giver.IsValid() && Pawn && Giver->IsCalm() && FVector::Dist(Giver->GetActorLocation(), Pawn->GetActorLocation()) < 1000.0 ? Giver.Get() : nullptr;
			if (Near)
			{
				Near->TalkTo(4.f);
			}
			Game->Folk->Speak(Near, Recording, Title, Said, true);
		};
		Pause = 0.0;
	};
	if (What == Event::Won)
	{
		GM->Story->RefillTorch();
		GM->Story->Count(TTFeat::Count::Errands);
		GM->Folk->Earn(Job.Pay, true);
		Message(FString::Printf(TEXT("%s: DONE   +$%d"), UTF8_TO_TCHAR(Job.Name), Job.Pay), 3.5f, true);
		GM->Effects->Play2D(TEXT("S_Win"), 0.6f);
		GM->Effects->Play2D(TEXT("S_Cash"), 0.6f);
		Says(TEXT("Ty"), Job.Ty);
		Song = Board.Which == Kind::Score ? Pages + 1 : 0;
		if (Song)
		{
			bWholeSong = true;
			SongUntil = Clock + 25.0;
		}
	}
	else if (What == Event::Lost)
	{
		const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
		if (Player && !Player->IsDead() && !GM->IsPlayerRespawning())
		{
			Message(FString::Printf(TEXT("%s: TOO LATE"), UTF8_TO_TCHAR(Job.Name)), 3.f, false);
			GM->Effects->Play2D(Board.Which == Kind::Bombs ? TEXT("S_Freeze") : TEXT("S_Lose"), Board.Which == Kind::Bombs ? 0.9f : 0.5f);
			Says(TEXT("No"), Job.No);
		}
		Song = 0;
	}
	if (bFight)
	{
		bFight = false;
		GM->Heist->EndSingle();
	}
	Places.Reset();
	bPost = false;
	Dismiss();
	ShowThings();
}

// ---- one step ----------------------------------------------------------------------------------

bool ATTErrands::Reaches(const FVector& What) const
{
	using namespace TTErrand;
	const ATTPlayerCharacter* Player = ATTGameMode::Get(this)->GetPlayerCharacter();
	const FVector Off = Player ? Player->GetActorLocation() - FVector(0.0, 0.0, ErrandStanding) - What : FVector::ZeroVector;
	return Player && !Player->IsInVehicle() && !Player->IsDead() && FMath::Abs(Off.Z) < 170.0 && Off.Size2D() < HandReach;
}

void ATTErrands::Tick(float DeltaSeconds)
{
	using namespace TTErrand;
	Super::Tick(DeltaSeconds);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Player || !Pawn || !GM->Story || !GM->Mission || !GM->Folk || !GM->Heist || !GM->Houses || !GM->Effects || !GM->Traffic || !GM->Wanted)
	{
		return;
	}
	Clock += DeltaSeconds / FMath::Max(0.01f, GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation());
	Tidy();
	if (Later && Clock >= LaterAt)
	{
		const TFunction<void()> Say = MoveTemp(Later);
		Later = nullptr;
		Say();
	}
	if (Song > Pages && !IsActive() && Clock > SongUntil)
	{
		Song = 0;
	}
	if (!bEnabled || (GM->Tale && GM->Tale->IsOn()) || GM->Story->IsCityEmpty() || Player->IsDead() || GM->IsPlayerRespawning() || GM->Mission->IsInMaze(Pawn->GetActorLocation(), 400.f))
	{
		Stop();
		return;
	}
	// While the question is on the screen the player listens.
	const bool bFree = IsAsked() ? GM->Wanted->GetWantedLevel() == 0 && !GM->Heist->IsOffered() : IsFree();
	const Event What = Board.Update(DeltaSeconds, bFree, bPost ? FVector::Dist2D(TT::ToVector(Post.At), Pawn->GetActorLocation()) : 0.0);
	if (What == Event::Posted)
	{
		Begin();
	}
	else
	{
		Finish(What);
	}
	if (IsActive())
	{
		switch (Board.Which)
		{
		case Kind::Parcel: TickParcel(); break;
		case Kind::Photo: TickPicture(); break;
		case Kind::Signal: TickSignal(DeltaSeconds); break;
		case Kind::Bombs: TickBombs(DeltaSeconds * Player->CustomTimeDilation); break; // in their own time
		case Kind::Score: TickScore(); break;
		default: break; // the player talks to people, see Talk()
		}
	}
	ShowThings();
}

void ATTErrands::TickParcel()
{
	using namespace TTErrand;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	ATTGuest* Taker = FindPart(EPart::Taker);
	const bool bFloor = Goal.House < 0 || GM->Houses->GetFloorsBuilt(Goal.House) > Goal.Level;
	if (Taker && !bFloor)
	{
		// Another house took the place of the floors of this one.
		Helpers.RemoveAll([](const FHelper& H) { return H.Part == EPart::Taker; });
		Taker->Destroy();
		Taker = nullptr;
	}
	if (!Taker && bFloor)
	{
		Taker = Hire(EPart::Taker, INDEX_NONE, TTFolk::CharacterOf(TTFolk::Role::Office).Look, false, TTFolk::Role::Office, Spot(Goal) + FVector(0.0, 0.0, ErrandStanding), Board.Roll(4) * 90.f, Goal.House, Goal.Level);
	}
	if (!Taker || Taker->IsDown() || !Reaches(Taker->GetActorLocation() - FVector(0.0, 0.0, ErrandStanding)))
	{
		return;
	}
	Taker->TalkTo(4.f);
	GM->Folk->Speak(Taker, TEXT("E_Handed"), TEXT("OFFICE WORKER"), UTF8_TO_TCHAR(HandedText), true);
	GM->Effects->Play2D(TEXT("S_Paper"), 0.8f);
	Pause = 4.4; // one after the other
	Win();
}

void ATTErrands::TakePicture(float Yaw, int32 Level)
{
	using namespace TTErrand;
	if (IsActive() && Board.Which == Kind::Photo)
	{
		bPicture = true;
		PictureYaw = Yaw;
		PictureLevel = Level;
	}
}

void ATTErrands::TickPicture()
{
	using namespace TTErrand;
	if (!bPicture)
	{
		return;
	}
	bPicture = false;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const TTLogic::Vec2 Here = TT::ToVec2(GM->GetPlayerCharacter()->GetActorLocation());
	const FString Name = UTF8_TO_TCHAR(Sight.Name);
	if (bFirstPicture)
	{
		if (PictureLevel >= HighFloor)
		{
			Win();
		}
		else
		{
			Message(FString::Printf(TEXT("HIGHER: FLOOR %d OR ABOVE, IN ANY HOUSE"), HighFloor + 1), 3.5f, false);
		}
	}
	else if (!InPicture(Here, FMath::DegreesToRadians(PictureYaw), Sight))
	{
		Message((Sight.At - Here).Length() > Sight.Reach ? TEXT("GO NEARER TO ") + Name : FString::Printf(TEXT("TURN UNTIL %s IS BEHIND YOU"), *Name), 3.5f, false);
	}
	else
	{
		bFirstPicture = true;
		Message(TEXT("ONE OF TWO. NOW ONE FROM HIGH UP"), 3.5f, true);
		GM->Effects->Play2D(TEXT("S_Token"), 0.5f);
	}
}

void ATTErrands::TickSignal(float DeltaSeconds)
{
	using namespace TTErrand;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const FVector Here = GM->GetPlayerPawn()->GetActorLocation(), Off = Spot(Places[0]) + FVector(0.0, 0.0, ErrandStanding) - Here;
	Loud = Strength(TT::ToVec2(Off), Off.Z);
	if ((Beep -= DeltaSeconds) <= 0.0)
	{
		Beep = BeepGap(Loud);
		if (Loud > 0.0)
		{
			// Near the ear, on the side it comes from: how loud it is is the rule of the game, not that of the air.
			const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
			const FVector Ear = Camera ? Camera->GetCameraLocation() : Here;
			GM->Effects->Play(TEXT("S_Beep"), Ear + Off.GetSafeNormal2D() * 150.0, static_cast<float>(0.15 + 0.85 * Loud), FMath::Lerp(1.f, 0.7f, GM->Story->GetTorchGlow()));
		}
	}
	if (Reaches(Spot(Places[0])))
	{
		GM->Effects->Play2D(TEXT("S_Unlock"), 0.6f);
		Win();
	}
}

void ATTErrands::TickBombs(float DeltaSeconds)
{
	using namespace TTErrand;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	Still = Reaches(Spot(Places[0])) && GM->GetPlayerCharacter()->GetVelocity().Size2D() < 60.0 ? Still + DeltaSeconds : 0.0;
	if (Still < StillSeconds)
	{
		return;
	}
	Still = 0.0;
	GM->Effects->Play2D(TEXT("S_Unlock"), 0.6f);
	if (++Number >= Bombs.Num())
	{
		Win();
		return;
	}
	Places[0] = Bombs[Number];
	Board.Left = BombSeconds(Bombs[Number - 1], Bombs[Number], Number);
	GM->Story->RefillTorch(0.35);
	Message(FString::Printf(TEXT("%d OF %d STOPPED"), Number, Bombs.Num()), 2.f, true);
}

void ATTErrands::TickScore()
{
	using namespace TTErrand;
	const int32 K = Places.IndexOfByPredicate([this](const Place& P) { return Reaches(Spot(P)); });
	if (K == INDEX_NONE)
	{
		return;
	}
	Places.RemoveAt(K);
	Song = 1 + Number - Places.Num();
	ATTGameMode::Get(this)->Effects->Play2D(TEXT("S_Paper"), 0.8f);
	if (Places.IsEmpty())
	{
		Win();
		return;
	}
	Message(Song == 2 ? TEXT("THE BASS JOINS IN") : Song == 3 ? TEXT("THE DRUMS JOIN IN") : TEXT("ONE MORE PAGE"), 2.5f, true);
}

void ATTErrands::ShowThings()
{
	using namespace TTErrand;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const TCHAR* Name = Board.Which == Kind::Signal ? TEXT("SM_Beacon") : Board.Which == Kind::Bombs ? TEXT("SM_Bomb") : TEXT("SM_Page");
	const bool bFloats = Board.Which == Kind::Score;
	const double T = GetWorld()->GetTimeSeconds();
	for (int32 K = 0; K < Pages; ++K)
	{
		const bool bThere = IsActive() && Places.IsValidIndex(K);
		if (Shapes[K]->IsVisible() != bThere)
		{
			Shapes[K]->SetVisibility(bThere);
			Lights[K]->SetVisibility(bThere);
			if (bThere)
			{
				Shapes[K]->SetStaticMesh(TTArt::Mesh(Name));
				Lights[K]->SetLightColor(Board.Which == Kind::Score ? FLinearColor(0.35f, 1.f, 0.45f) : FLinearColor(1.f, 0.16f, 0.08f));
			}
		}
		if (bThere)
		{
			const FVector At = Spot(Places[K]);
			Shapes[K]->SetWorldLocationAndRotation(At + FVector(0.0, 0.0, bFloats ? 80.0 + 6.0 * FMath::Sin(T * 2.2 + K) : 0.0), FRotator(0.0, bFloats ? T * 80.0 : 0.0, 0.0));
			Lights[K]->SetWorldLocation(At + FVector(30.0, 0.0, 95.0));
			// The lamp of the transmitter blinks, that of a bomb goes with the seconds.
			const bool bLit = bFloats || GM->Effects->IsCalm() || (Board.Which == Kind::Bombs ? FMath::Fmod(T, 1.0) < 0.5 : FMath::Fmod(T, 0.8) < 0.2);
			Lights[K]->SetIntensity(bLit ? 6.f : 0.7f);
		}
	}
	const bool bTicks = IsActive() && Board.Which == Kind::Bombs && !Places.IsEmpty();
	if (bTicks && !Ticking)
	{
		if (USoundBase* Sound = ATTEffects::Sound(TEXT("S_Ticking")))
		{
			Ticking = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Spot(Places[0]), FRotator::ZeroRotator, 1.f, 1.f, 0.f, GM->Effects->GetAttenuation(), nullptr, false);
		}
	}
	if (Ticking)
	{
		if (bTicks)
		{
			Ticking->SetWorldLocation(Spot(Places[0]) + FVector(0.0, 0.0, 40.0));
			Ticking->SetPitchMultiplier(FMath::Lerp(1.f, 0.5f, GM->Story->GetTorchGlow()));
			if (!Ticking->IsPlaying())
			{
				Ticking->Play();
			}
		}
		else if (Ticking->IsPlaying())
		{
			Ticking->Stop();
		}
	}
}

// ---- what the screen shows -----------------------------------------------------------------------

TArray<FTTErrandMark> ATTErrands::GetMarks() const
{
	using namespace TTErrand;
	TArray<FTTErrandMark> Out;
	const auto Add = [&Out](const FVector& At, const FString& Text) { Out.Add({At, Text}); };
	const auto AddPlace = [&Add](const Place& P, const TCHAR* Text) { Add(Spot(P) + FVector(0.0, 0.0, 200.0), P.Level ? FString::Printf(TEXT("FLOOR %d"), P.Level + 1) : FString(Text)); };
	if (IsPosted() || IsAsked())
	{
		if (bPost)
		{
			Add(OnPavement(Post.At) + FVector(0.0, 0.0, 150.0), TEXT("JOB"));
		}
		return Out;
	}
	if (!IsActive())
	{
		return Out;
	}
	switch (Board.Which)
	{
	case Kind::Parcel:
		AddPlace(Goal, TEXT("PARCEL"));
		break;
	case Kind::Photo:
		if (!bFirstPicture)
		{
			Add(TT::ToVector(Sight.At, 800.0), TEXT("PHOTO"));
		}
		break;
	case Kind::Signal:
		break; // it has to be heard
	case Kind::Disguise:
		if (bFight)
		{
			for (const TWeakObjectPtr<ATTRobber>& M : ATTGameMode::Get(this)->Heist->GetMachines())
			{
				if (M.IsValid() && !M->IsDead())
				{
					Add(M->GetActorLocation() + FVector(0.0, 0.0, 130.0), TEXT("MACHINE"));
				}
			}
			break;
		}
		for (const FHelper& H : Helpers)
		{
			if (H.Part == EPart::Witness && !H.bDone && H.Who.IsValid())
			{
				Add(H.Who->GetActorLocation() + FVector(0.0, 0.0, 130.0), TEXT("WITNESS"));
			}
		}
		break;
	default:
		for (const Place& P : Places)
		{
			AddPlace(P, TEXT("BOMB"));
		}
		break;
	}
	return Out;
}

FString ATTErrands::GetStatus(int32& OutBars) const
{
	using namespace TTErrand;
	OutBars = -1;
	switch (Board.Which)
	{
	case Kind::Parcel:
		return FString::Printf(TEXT("Bring it to floor %d"), Goal.Level + 1);
	case Kind::Photo:
		return bFirstPicture ? FString::Printf(TEXT("A picture from floor %d or higher"), HighFloor + 1) : FString::Printf(TEXT("A picture with %s behind you"), *FString(UTF8_TO_TCHAR(Sight.Name)).ToLower());
	case Kind::Signal:
		OutBars = BarsOf(Loud);
		return TEXT("Follow the beeping");
	case Kind::Disguise:
	{
		if (bFound)
		{
			return TEXT("Switch it off");
		}
		FString All;
		bool bAny = false;
		for (const FString& K : Known)
		{
			bAny |= !K.IsEmpty();
			All += (All.IsEmpty() ? TEXT("") : TEXT(", ")) + (K.IsEmpty() ? FString(TEXT("?")) : K);
		}
		return bAny ? TEXT("Wanted: ") + All : FString(TEXT("Ask the three witnesses"));
	}
	case Kind::Bombs:
		return Still > 0.0 ? FString(TEXT("Stand still...")) : FString::Printf(TEXT("Bomb %d of %d: stand still beside it"), Number + 1, Bombs.Num());
	default:
		return FString::Printf(TEXT("Pages: %d of %d"), Number - Places.Num(), Number);
	}
}
