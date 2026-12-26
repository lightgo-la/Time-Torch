#include "TTStoryDirector.h"
#include "TimeTorch.h"

#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "TTEffects.h"
#include "TTEnvironment.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTRoyale.h"
#include "TTShareLogic.h"
#include "TTRobber.h"
#include "TTZombieLogic.h"
#include "TTWantedSystem.h"
#include "TTVehicle.h"
#include "TTPickup.h"
#include "TTRoyaleLogic.h"
#include "TTShared.h"
#include "TTWardrobeLogic.h"

ATTStoryDirector::ATTStoryDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ATTGameMode* ATTStoryDirector::GameMode() const
{
	return ATTGameMode::Get(this);
}

void ATTStoryDirector::PostInitializeComponents()
{
	// Not in BeginPlay: the vault and the HUD read the profile, and the order in which actors begin play is not fixed.
	Super::PostInitializeComponents();
	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		Profile = UTTProfile::LoadOrCreate();
	}
}

void ATTStoryDirector::BeginPlay()
{
	Super::BeginPlay();

	auto Loop = [this](const TCHAR* Name) -> UAudioComponent*
	{
		USoundBase* Sound = ATTEffects::Sound(Name);
		if (Sound)
		{
			// The pieces of the vault stay together only when the silent ones go on.
			Sound->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
		}
		return Sound ? UGameplayStatics::SpawnSound2D(this, Sound, 0.001f, 1.f, 0.f, nullptr, false, false) : nullptr;
	};
	static const TCHAR* Names[] = {TEXT("M_City"), TEXT("M_Vault"), TEXT("M_Chase"), TEXT("M_Escape")};
	for (int32 I = 0; I < static_cast<int32>(TTStory::Track::Count); ++I)
	{
		Tracks[I] = Loop(Names[I]);
	}
	StillCity = Loop(TEXT("M_Still"));
	Ambience = Loop(TEXT("A_City"));
	VaultAir = Loop(TEXT("A_Vault"));
	ApplySettings();
}

void ATTStoryDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Glow > 0.f)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	if (Profile)
	{
		Profile->Save(); // also what was chosen a moment before the window was closed
	}
	Super::EndPlay(Reason);
}

bool ATTStoryDirector::IsExplorer() const { return Profile && Profile->IsExplorer(); }
bool ATTStoryDirector::IsZombies() const { return Profile && Profile->IsZombies(); }
bool ATTStoryDirector::IsRoyale() const { return Profile && Profile->IsRoyale(); }

FString FTTResult::Title() const
{
	return !bRoyale ? FString::Printf(TEXT("VAULT %d SECURED"), Vault) : Place == 1 ? FString(TEXT("LAST ONE STANDING")) : FString::Printf(TEXT("PLACE %d OF %d"), Place, Crowd + 1);
}

std::string FTTResult::ShareWords() const
{
	const double Whole = FMath::RoundToDouble(Seconds);
	return bRoyale ? TTRoyale::ShareText(Place, Crowd, Level, Out, TTShare::Clock(Whole), Score) : TTShare::Text(Vault, Level, Whole, Rank, Score);
}

int32 ATTStoryDirector::GetVault() const { return Profile ? Profile->GetVault() : 1; }

void ATTStoryDirector::ShowTitle()
{
	if (!TitleCamera)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TitleCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
		TitleCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		TitleCamera->GetCameraComponent()->SetFieldOfView(62.f);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(TitleCamera);
	}
}

void ATTStoryDirector::StartGame()
{
	if (bStarted)
	{
		return;
	}
	bStarted = true;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && TitleCamera)
	{
		PC->SetViewTargetWithBlend(PC->GetPawn(), 1.6f, VTBlend_EaseInOut, 2.f);
	}
	if (!Profile->bSkipIntro)
	{
		ApplyMode();
		Queue.Reset();
		if (Profile->VaultsCleared == 0 && !IsRoyale())
		{
			Say(TTStory::Moment::Intro);
		}
		if (!IsRoyale())
		{
			Say(TTStory::Moment::VaultOpen);
		}
	}
	StartLesson(Profile->bTutorialDone ? TTStory::Lesson::Done : TTStory::Lesson::Look);
}

void ATTStoryDirector::ApplyMode()
{
	ATTGameMode* GM = GameMode();
	if (!GM)
	{
		return;
	}
	ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	if (Player)
	{
		Player->UpdateGunVisual();
	}
	if (GM->Mission)
	{
		if (bStarted)
		{
			ClearRewinds();
			// A new run begins at the gate, not next to the coin. A battle royale looks for its own place.
			if (Player && !Player->IsDead() && !GM->IsPlayerRespawning() && !IsRoyale() && GM->Mission->IsInMaze(Player->GetActorLocation(), 400.f))
			{
				Player->RespawnAt(GM->Mission->GetEntranceLocation(), 0.f);
			}
		}
		GM->Mission->RestartRun();
	}
}

void ATTStoryDirector::ApplyHero()
{
	const ATTGameMode* GM = GameMode();
	if (ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr)
	{
		Player->SetHero(*Profile);
	}
}

void ATTStoryDirector::ApplySettings()
{
	if (FAudioDevice* Audio = GetWorld()->GetAudioDeviceRaw())
	{
		Audio->SetTransientPrimaryVolume(Profile->Volume);
	}
	if (!Profile->bSkipIntro && GEngine)
	{
		GEngine->SetMaxFPS(static_cast<float>(Profile->MaxFps));
	}
	if (ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->LookSpeed = Profile->LookSpeed;
		PC->bInvertY = Profile->bInvertY;
	}
}

// ---- radio -------------------------------------------------------------------------------------

void ATTStoryDirector::Say(TTStory::Moment Moment, bool bInterrupt)
{
	Speak(TTZombie::LinesFor(IsZombies(), Moment, GetVault(), IsExplorer(), Said[static_cast<int32>(Moment)]++), bInterrupt);
}

void ATTStoryDirector::Speak(const std::vector<TTStory::Line>& Lines, bool bInterrupt)
{
	if (bInterrupt)
	{
		Queue.Reset();
		LineLeft = FMath::Min(LineLeft, 0.1f);
	}
	for (const TTStory::Line& L : Lines)
	{
		const TTHero::Spoken S = TTHero::Say(L, TCHAR_TO_UTF8(*Profile->HeroName), Profile->bMan);
		Queue.Add({UTF8_TO_TCHAR(S.Id.c_str()), UTF8_TO_TCHAR(S.Speaker.c_str()), UTF8_TO_TCHAR(S.Text.c_str())});
	}
}

void ATTStoryDirector::UpdateRadio(float RealSeconds)
{
	if (LineLeft > 0.f)
	{
		LineLeft -= RealSeconds;
		if (LineLeft <= 0.f && Voice)
		{
			Voice->Stop();
			Voice = nullptr;
		}
		return;
	}
	// Short pause between two lines.
	LineLeft -= RealSeconds;
	if (Queue.IsEmpty() || LineLeft > -0.35f)
	{
		return;
	}
	Line = Queue[0];
	Queue.RemoveAt(0);
	LineLeft = FMath::Max(2.8f, 1.4f + 0.056f * Line.Text.Len());
	ATTGameMode* GM = GameMode();
	if (GM && GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Radio"), 0.5f);
	}
	// Optional recordings made with Scripts/voices.py; without them a garbled voice speaks on the radio.
	if (USoundBase* Spoken = ATTEffects::Sound(*(TEXT("VO_") + Line.Id)))
	{
		LineLeft = Spoken->GetDuration() + 0.6f;
		Voice = UGameplayStatics::SpawnSound2D(this, Spoken, 1.f);
	}
	else if (USoundBase* Murmur = ATTEffects::Sound(Line.Speaker == TEXT("WICK") ? TEXT("V_Wick") : TEXT("V_Ember")))
	{
		// A long recording, started somewhere in the middle and stopped with the line.
		Voice = UGameplayStatics::SpawnSound2D(this, Murmur, 0.5f, Profile->bMan && Line.Speaker != TEXT("WICK") ? 0.7f : 1.f, FMath::FRandRange(0.f, 6.f));
	}
}

// ---- torch -------------------------------------------------------------------------------------

void ATTStoryDirector::UpdateTorch(float RealSeconds)
{
	ATTGameMode* GM = GameMode();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const bool bCan = bStarted && PC && Player && !Player->IsDead() && !GM->IsPlayerRespawning();
	const bool bBurns = !IsRoyale() || TTRoyale::bTorchBurns;
	if (bCan && !bBurns && (PC->WasInputKeyJustPressed(EKeys::Q) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)))
	{
		GM->ShowMessage(TEXT("NO TIME TORCH IN BATTLE ROYALE"), 1.5f);
	}
	const bool bWanted = bCan && bBurns && (PC->IsInputKeyDown(EKeys::Q) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right));
	Torch.RefillScale = GM && GM->Mission ? TTStory::LevelFor(GM->Mission->GetLevel()).Refill : 1.0;
	if (Torch.Update(RealSeconds, bWanted) && GM && GM->Effects)
	{
		GM->Effects->Play2D(Torch.bLit ? TEXT("S_TorchOn") : TEXT("S_TorchOff"), 0.8f);
	}
	const float Before = Glow;
	Glow = FMath::FInterpConstantTo(Glow, Torch.bLit ? 1.f : 0.f, RealSeconds, 5.f);
	if (Glow != Before)
	{
		const float World = FMath::Lerp(1.f, static_cast<float>(TTStory::WorldSpeedLit), Glow);
		UGameplayStatics::SetGlobalTimeDilation(this, World);
		if (Player)
		{
			Player->CustomTimeDilation = FMath::Lerp(1.f, static_cast<float>(TTStory::PlayerSpeedLit), Glow) / World;
			Player->SetTorch(Glow);
		}
		if (GM && GM->Environment)
		{
			GM->Environment->SetTorch(Glow, Profile->bCalmEffects);
		}
	}
}

// ---- tutorial ----------------------------------------------------------------------------------

void ATTStoryDirector::StartLesson(TTStory::Lesson Next)
{
	if (Next == TTStory::Lesson::Aim && IsExplorer())
	{
		Next = TTStory::Lesson::EnterMaze;
	}
	Lesson = Next;
	Deeds = TTStory::Deeds();
	bLessonUnsaid = *TTStory::SpokenFor(Next).Id != 0 && (!IsZombies() || TTZombie::IsSpoken(Next));
	LessonAge = 0.f;
}

void ATTStoryDirector::RestartTutorial() { StartLesson(TTStory::Lesson::Look); }

void ATTStoryDirector::SkipTutorial()
{
	StartLesson(TTStory::Lesson::Done);
	Profile->bTutorialDone = true;
	Profile->Save();
}

void ATTStoryDirector::UpdateLesson(float RealSeconds)
{
	ATTGameMode* GM = GameMode();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!Pawn || !Player || !PC || !GM->Mission)
	{
		return;
	}
	const FVector Where = Pawn->GetActorLocation();
	const FRotator View = PC->GetControlRotation();
	if (LastPawn == Pawn)
	{
		// Teleports and camera resets are not the player's doing.
		const double Moved = FVector::Dist2D(Where, LastLocation);
		const double Turned = FMath::Abs(FRotator::NormalizeAxis(View.Yaw - LastView.Yaw)) + FMath::Abs(FRotator::NormalizeAxis(View.Pitch - LastView.Pitch));
		Deeds.Turned += Turned < 60.0 ? Turned : 0.0;
		if (Moved < 500.0)
		{
			(Player->IsInVehicle() ? Deeds.Driven : Deeds.Walked) += Moved;
			Deeds.Sprinted += Player->IsSprinting() && !Player->IsInVehicle() ? Moved : 0.0;
		}
	}
	LastPawn = Pawn;
	LastLocation = Where;
	LastView = View;
	if (!IsTeaching() || GM->IsPlayerRespawning())
	{
		return;
	}
	LessonAge += RealSeconds;
	if (bLessonUnsaid && Queue.IsEmpty() && LineLeft < -0.6f && LessonAge > TTStory::SpokenAfter)
	{
		bLessonUnsaid = false;
		const TTStory::Line& L = TTStory::SpokenFor(Lesson);
		Queue.Add({UTF8_TO_TCHAR(L.Id), UTF8_TO_TCHAR(L.Speaker), UTF8_TO_TCHAR(L.Text)});
	}
	Deeds.TorchSeconds += Torch.bLit ? RealSeconds : 0.f;
	Deeds.Aimed += Player->IsAiming() ? RealSeconds : 0.f;
	Deeds.bInCar = Player->IsInVehicle();
	Deeds.bInMaze = GM->Mission->IsInMaze(Where);
	Deeds.bNearMaze = Deeds.bInMaze || FVector::Dist2D(Where, GM->Mission->GetEntranceLocation()) < 4000.f;
	Deeds.bHasBox = GM->Mission->IsCarryingBox();
	if (TTStory::IsLessonDone(Lesson, Deeds))
	{
		if (GM->Effects)
		{
			GM->Effects->Play2D(TEXT("S_Lesson"), 0.7f);
		}
		StartLesson(static_cast<TTStory::Lesson>(static_cast<uint8>(Lesson) + 1));
		if (Lesson == TTStory::Lesson::Done)
		{
			Profile->bTutorialDone = true;
			Profile->Save();
		}
	}
}

// ---- vault -------------------------------------------------------------------------------------

void ATTStoryDirector::OnVaultOpened()
{
	Rewinds = 0;
	bGuardSpoke = bGuardFell = false;
	// With a robbery on the way Wick speaks about that one.
	const ATTGameMode* GM = GameMode();
	if (bStarted && !Profile->bSkipIntro && !(GM && GM->Heist && GM->Heist->IsBetweenVaults()))
	{
		Say(TTStory::Moment::VaultOpen);
	}
}

void ATTStoryDirector::OnVaultEntered()
{
	if (Rewinds == 0)
	{
		Say(TTStory::Moment::Enter, true);
	}
}

void ATTStoryDirector::OnBoxTaken()
{
	Torch.Refill(1.0);
	const ATTGameMode* GM = GameMode();
	Say(GM && GM->Mission && GM->Mission->GetJob().bGateCloses ? TTStory::Moment::GateCloses : TTStory::Moment::BoxTaken, true);
}

void ATTStoryDirector::OnToken(TTStory::Moment Moment)
{
	Torch.Refill(0.5);
	Say(Moment, true);
	const ATTGameMode* GM = GameMode();
	if (GM && GM->Effects)
	{
		GM->Effects->Play2D(Moment == TTStory::Moment::Unlocked ? TEXT("S_Unlock") : TEXT("S_Token"), 0.8f);
	}
}

void ATTStoryDirector::OnSecured(float Seconds, float Par, int32 RobbersSent, int32 Robbers)
{
	Result = FTTResult();
	Result.Vault = GetVault();
	Result.Level = GameMode() && GameMode()->Mission ? GameMode()->Mission->GetLevel() : TTStory::NormalLevel;
	Result.Seconds = Seconds;
	Result.Par = Par;
	Result.RobbersSent = RobbersSent;
	Result.Robbers = Robbers;
	Result.Rewinds = Rewinds;
	Result.Rank = TTStory::RankFor(Seconds, Par, Rewinds);
	Result.Score = TTStory::ScoreFor(Result.Vault, Seconds, Par, RobbersSent, Rewinds, Result.Level);
	Result.bZombies = IsZombies();
	Result.bBestScore = !Result.bZombies && Result.Score > Profile->BestScore;
	ResultLeft = 9.f;

	Say(TTStory::Moment::Secured, true);
	if (Result.Vault == TTStory::Chapters)
	{
		Say(TTStory::Moment::Ending);
	}
	const TTWardrobe::Progress Before = Profile->GetProgress();
	Profile->TotalScore += Result.Score;
	if (!Result.bZombies)
	{
		// The best results belong to the heist: more zombies than machines would give more points.
		Profile->BestScore = FMath::Max(Profile->BestScore, Result.Score);
		Profile->BestSeconds = Profile->BestSeconds <= 0.f ? Seconds : FMath::Min(Profile->BestSeconds, Seconds);
		Profile->BestRank = FMath::Max(Profile->BestRank, static_cast<uint8>(Result.Rank));
		if (Profile->LevelRanks.IsValidIndex(Result.Level))
		{
			uint8& Best = Profile->LevelRanks[Result.Level];
			Best = FMath::Max(Best, static_cast<uint8>(Result.Rank));
		}
	}
	++Profile->VaultsCleared;
	NoteEarned(Before);
	Profile->Save();
	Deeds.bSecured = true;
	Rewinds = 0;

	ATTGameMode* GM = GameMode();
	if (GM && GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Win"), 0.9f);
	}
}

int32 ATTStoryDirector::ChooseItem() const
{
	unsigned Lying = 0;
	for (TActorIterator<ATTPickup> It(GetWorld()); It; ++It)
	{
		if (It->GetKind() == ETTPickupKind::Clothes && !It->IsActorBeingDestroyed())
		{
			Lying |= 1u << It->GetItem();
		}
	}
	return TTWardrobe::NextItem(static_cast<unsigned>(Profile->FoundItems), Lying, static_cast<unsigned>(FMath::Rand()));
}

void ATTStoryDirector::MaybeDropClothes(const FVector& Location)
{
	if (FMath::RandRange(1, TTWardrobe::MachineChance) == 1)
	{
		ATTPickup::SpawnClothes(GetWorld(), Location, ChooseItem(), 120.f);
	}
}

void ATTStoryDirector::PutOn(int32 Item)
{
	const TTWardrobe::Place Where = TTWardrobe::PlaceOf(Item);
	Profile->FoundItems |= 1 << Item;
	Profile->CheckLook();
	Profile->Look[Where.Slot] = static_cast<uint8>(Where.Choice);
	LastPutOn = Where.Slot;
	ApplyHero();
	Profile->Save();
	ATTGameMode* GM = GameMode();
	if (GM && GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Pickup"), 0.7f);
	}
	if (GM)
	{
		const ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
		GM->ShowMessage(FString::Printf(TEXT("YOU PUT ON: %s     %s take it off"), UTF8_TO_TCHAR(TTWardrobe::Choices(Where.Slot)[Where.Choice].Name), PC && PC->IsUsingGamepad() ? TEXT("[D-pad left]") : TEXT("[G]")), 3.f, FLinearColor(0.93f, 0.72f, 1.f));
	}
}

bool ATTStoryDirector::PutDown()
{
	ATTGameMode* GM = GameMode();
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!bStarted || !Player || Player->IsDead() || Player->IsInVehicle())
	{
		return false;
	}
	Profile->CheckLook();
	const int32 Slot = TTWardrobe::SlotToEmpty(Profile->Look, LastPutOn);
	if (Slot < 0)
	{
		return false;
	}
	const TTWardrobe::Choice& C = TTWardrobe::Choices(Slot)[Profile->Look[Slot]];
	Profile->Look[Slot] = 0;
	Profile->FoundItems &= ~(1 << C.A);
	LastPutOn = -1;
	ApplyHero();
	Profile->Save();
	// In front of the feet, or right here when there is a wall.
	const FVector Here = Player->GetActorLocation(), There = Here + Player->GetActorForwardVector() * 120.f;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPutDown), false, Player);
	const bool bWall = GetWorld()->LineTraceSingleByChannel(Hit, Here, There + Player->GetActorForwardVector() * 40.f, ECC_Visibility, Params);
	ATTPickup::SpawnClothes(GetWorld(), (bWall ? Here : There) - FVector(0.f, 0.f, 45.f), C.A, 0.f, true);
	GM->ShowMessage(FString::Printf(TEXT("YOU PUT DOWN: %s"), UTF8_TO_TCHAR(C.Name)), 2.f, FLinearColor(0.93f, 0.72f, 1.f));
	return true;
}

/** Keeps the streets supplied: the first ones near the player, later ones out of sight. */
void ATTStoryDirector::UpdateClothes(float RealSeconds)
{
	ClothesIn -= RealSeconds;
	const ATTGameMode* GM = GameMode();
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (ClothesIn > 0.f || !Pawn)
	{
		return;
	}
	const bool bFirst = InStreets.IsEmpty();
	ClothesIn = 15.f;
	InStreets.RemoveAll([](const TWeakObjectPtr<ATTPickup>& P) { return !P.IsValid(); });
	const FVector Here = Pawn->GetActorLocation();
	for (int32 Try = 0; Try < 400 && InStreets.Num() < TTWardrobe::InCity; ++Try)
	{
		const FVector At = TT::ToVector(TTRoyale::Corner(FMath::RandRange(0, TTRoyale::Corners - 1), FMath::RandRange(0, TTRoyale::Corners - 1)), TTLogic::SidewalkHeight + 50.0);
		const double Far = FVector::Dist2D(At, Here);
		const bool bNear = bFirst && InStreets.Num() < 3;
		if (Far < (bNear ? 600.0 : 6000.0) || (bNear && Far > 9000.0 && Try < 200))
		{
			continue;
		}
		bool bTaken = false;
		for (TActorIterator<ATTPickup> It(GetWorld()); It && !bTaken; ++It)
		{
			bTaken = FVector::Dist2D(It->GetActorLocation(), At) < 300.0;
		}
		if (!bTaken)
		{
			InStreets.Add(ATTPickup::SpawnClothes(GetWorld(), At, ChooseItem(), 0.f));
			if (!bFirst)
			{
				break; // one after the other
			}
		}
	}
}

void ATTStoryDirector::NoteEarned(const TTWardrobe::Progress& Before)
{
	for (const std::string& Name : TTWardrobe::Earned(Before, Profile->GetProgress()))
	{
		Result.NewClothes += (Result.NewClothes.IsEmpty() ? TEXT("") : TEXT(", ")) + FString(UTF8_TO_TCHAR(Name.c_str()));
	}
}

void ATTStoryDirector::OnMatchBegins()
{
	ResultLeft = 0.f;
	Rewinds = 0;
	Torch = TTStory::Torch();
}

void ATTStoryDirector::OnMatchOver(int32 Place, int32 Crowd, int32 Out, int32 Level, float Seconds)
{
	Result = FTTResult();
	Result.bRoyale = true;
	Result.Place = Place;
	Result.Crowd = Crowd;
	Result.Out = Out;
	Result.Level = Level;
	Result.Seconds = Seconds;
	Result.Rank = TTRoyale::RankFor(Place, Crowd);
	Result.Score = TTRoyale::ScoreFor(Place, Crowd, Out, Level);
	ResultLeft = 30.f; // until the menu opens
	const int32 Slot = Profile->RoyaleSlot(Crowd, Level);
	const TTWardrobe::Progress Before = Profile->GetProgress();
	if (Profile->RoyaleScores.IsValidIndex(Slot) && Profile->RoyaleBest.IsValidIndex(Slot))
	{
		Result.bBestScore = Result.Score > Profile->RoyaleScores[Slot];
		Profile->RoyaleScores[Slot] = FMath::Max(Profile->RoyaleScores[Slot], Result.Score);
		int32& Best = Profile->RoyaleBest[Slot];
		Best = Best == 0 ? Place : FMath::Min(Best, Place);
	}
	NoteEarned(Before);
	Profile->TotalScore += Result.Score;
	Profile->Save();
	ATTGameMode* GM = GameMode();
	if (GM && GM->Effects)
	{
		GM->Effects->Play2D(Place == 1 ? TEXT("S_Win") : TEXT("S_Rewind"), 0.9f);
	}
}

void ATTStoryDirector::OnRewind(bool bGateShut)
{
	++Rewinds;
	Torch.Refill(1.0);
	Say(bGateShut ? TTStory::Moment::GateShut : TTStory::Moment::Rewind, true);
	ATTGameMode* GM = GameMode();
	if (GM && GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Rewind"), 0.9f);
	}
}

void ATTStoryDirector::OnArrested() { Say(TTStory::Moment::Arrested, true); }

void ATTStoryDirector::OnWanted()
{
	if (Clock >= WantedLineAfter)
	{
		WantedLineAfter = static_cast<float>(Clock) + 90.f;
		Say(TTStory::Moment::Wanted);
	}
}

void ATTStoryDirector::OnGuard(bool bDown)
{
	bool& bDone = bDown ? bGuardFell : bGuardSpoke;
	if (!bDone)
	{
		bDone = true;
		bGuardSpoke = true;
		// Not over the news that the coin is taken: then the words wait for their turn.
		Say(bDown ? TTStory::Moment::GuardDown : TTStory::Moment::Guard, bDown && GetLine() && Line.Speaker == TEXT("ELDER"));
	}
}

void ATTStoryDirector::OnHeistWon()
{
	Torch.Refill(1.0);
	Say(TTStory::Moment::HeistWon);
	if (ATTGameMode* GM = GameMode(); GM && GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Win"), 0.6f);
	}
}

// ---- music -------------------------------------------------------------------------------------

const FTTResult* ATTStoryDirector::GetShareable() const
{
	return (Result.Vault > 0 || Result.bRoyale) && !Profile->bAskAge ? &Result : nullptr;
}

bool ATTStoryDirector::IsHunted() const
{
	const ATTGameMode* GM = GameMode();
	if (GM && GM->Wanted && GM->Wanted->GetWantedLevel() > 0)
	{
		return true;
	}
	for (TActorIterator<ATTRobber> It(GetWorld()); It; ++It)
	{
		if (It->IsHunting())
		{
			return true;
		}
	}
	return false;
}

void ATTStoryDirector::UpdateMusic(float RealSeconds)
{
	const ATTGameMode* GM = GameMode();
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	const bool bVault = bStarted && Pawn && GM->Mission && GM->Mission->IsInMaze(Pawn->GetActorLocation(), 400.f);
	VaultMix = FMath::FInterpConstantTo(VaultMix, bVault ? 1.f : 0.f, RealSeconds, 0.6f);
	// The fewer rivals are left in a battle royale, the closer it gets.
	const int32 Left = bStarted && GM && GM->Royale && GM->Royale->IsRunning() ? GM->Royale->GetMatch().Alive : 1000;
	const TTStory::Track Now = Music.Update(RealSeconds, bVault || Left <= 10, bStarted && IsHunted(), (bVault && GM->Mission->IsCarryingBox()) || Left <= 3);
	// The radio comes first.
	const float Duck = GetLine() ? 0.55f : 1.f;
	auto Set = [this](UAudioComponent* C, float Volume)
	{
		if (!C)
		{
			return;
		}
		C->SetVolumeMultiplier(FMath::Max(0.001f, Volume));
		C->SetPitchMultiplier(FMath::Lerp(1.f, 0.62f, Glow));
		if (!C->IsPlaying())
		{
			C->Play();
		}
	};
	for (int32 I = 0; I < static_cast<int32>(TTStory::Track::Count); ++I)
	{
		// Danger comes quickly and leaves slowly. Without a recording of the chase the music of the vault stays.
		const TTStory::Track T = static_cast<TTStory::Track>(I);
		const bool bOn = Tracks[static_cast<int32>(Now)] ? T == Now : T == (bVault ? TTStory::Track::Vault : TTStory::Track::City);
		Mix[I] = FMath::FInterpConstantTo(Mix[I], bOn ? 1.f : 0.f, RealSeconds, Now == TTStory::Track::Chase || Now == TTStory::Track::Escape ? 1.6f : 0.6f);
		const float Volume = Profile->MusicVolume * Mix[I] * Duck * static_cast<float>(TTStory::LoudnessOf(T));
		const bool bStill = T == TTStory::Track::City && StillCity && IsZombies();
		Set(Tracks[I], bStill ? 0.f : Volume);
		if (T == TTStory::Track::City)
		{
			Set(StillCity, bStill ? Volume : 0.f);
		}
	}
	Set(Ambience, IsZombies() ? 0.f : 0.45f * (1.f - VaultMix * 0.8f));
	Set(VaultAir, 0.5f * VaultMix);
}

// ------------------------------------------------------------------------------------------------

static constexpr float TitleRadius = 25500.f;

void ATTStoryDirector::FindTitleHeights()
{
	constexpr int32 Reach = 12; // degrees
	float Roof[360], High[360];
	for (int32 I = 0; I < 360; ++I)
	{
		Roof[I] = 4600.f;
		const FVector Out = FRotator(0.f, I, 0.f).Vector();
		for (float R = TitleRadius - 2000.f; R <= TitleRadius + 1000.f; R += 500.f)
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Out * R + FVector(0, 0, 60000), Out * R, ECC_Visibility))
			{
				Roof[I] = FMath::Max(Roof[I], Hit.ImpactPoint.Z + 900.f);
			}
		}
	}
	// The highest roof nearby, then the mean of that: it rises early, softly, and never below a roof.
	for (int32 I = 0; I < 360; ++I)
	{
		High[I] = 0.f;
		for (int32 K = -Reach; K <= Reach; ++K)
		{
			High[I] = FMath::Max(High[I], Roof[(I + K + 360) % 360]);
		}
	}
	TitleHeights.Init(0.f, 360);
	for (int32 I = 0; I < 360; ++I)
	{
		for (int32 K = -Reach; K <= Reach; ++K)
		{
			TitleHeights[I] += High[(I + K + 360) % 360] / (2 * Reach + 1);
		}
	}
	UE_LOG(LogTimeTorch, Log, TEXT("Title camera between %.0f and %.0f m high"), FMath::Min(TitleHeights) / 100.f, FMath::Max(TitleHeights) / 100.f);
}

void ATTStoryDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The torch, the radio and the menus run on the player's clock, not on the slowed one.
	const float RealSeconds = DeltaSeconds / FMath::Max(0.01f, GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation());
	Clock += RealSeconds;

	if (!bStarted && TitleCamera)
	{
		TitleTime += RealSeconds;
		if (TitleHeights.Num() == 0)
		{
			FindTitleHeights();
		}
		const ATTGameMode* GM = GameMode();
		const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
		const ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
		if (Player && PC && (PC->Menu.GetScreen() == ETTScreen::Hero || PC->Menu.GetScreen() == ETTScreen::Wardrobe || PC->Menu.GetScreen() == ETTScreen::Things))
		{
			// Face to face with the player, who stands to the right of the menu. What is worn on the back is seen from behind.
			const FVector From = Player->GetActorForwardVector().RotateAngleAxis(PC->Menu.ShowsBack() ? 145.f : 0.f, FVector::UpVector);
			const FRotator View((-From).Rotation());
			TitleCamera->SetActorLocationAndRotation(Player->GetActorLocation() + From * 270.f - View.RotateVector(FVector::RightVector) * 78.f + FVector(0.f, 0.f, 22.f), View);
		}
		else
		{
			const float Degrees = FMath::Fmod(205.f + TitleTime * 1.1f, 360.f);
			const float A = FMath::DegreesToRadians(Degrees);
			const int32 Near = FMath::FloorToInt32(Degrees);
			const FVector Eye(FMath::Cos(A) * TitleRadius, FMath::Sin(A) * TitleRadius,
				FMath::Lerp(TitleHeights[Near % 360], TitleHeights[(Near + 1) % 360], Degrees - Near));
			TitleCamera->SetActorLocationAndRotation(Eye, (FVector(0.f, 0.f, 3200.f) - Eye).Rotation());
		}
	}
	ResultLeft -= RealSeconds;
	if (ATTGameMode* GM = GameMode(); GM && GM->Environment)
	{
		GM->Environment->SetNight(IsZombies());
	}
	UpdateTorch(RealSeconds);
	if (bStarted)
	{
		UpdateRadio(RealSeconds);
		UpdateLesson(RealSeconds);
		UpdateClothes(RealSeconds);
	}
	UpdateMusic(RealSeconds);
}
