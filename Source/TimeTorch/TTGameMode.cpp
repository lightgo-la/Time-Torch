#include "TTGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimeTorch.h"
#include "TTBreach.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTEnvironment.h"
#include "TTErrands.h"
#include "TTHeistQuest.h"
#include "TTFolk.h"
#include "TTHouses.h"
#include "TTHUD.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTRoyale.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTTrafficManager.h"
#include "TTVehicle.h"
#include "TTWantedSystem.h"

ATTGameMode::ATTGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true; // a shared screen that was left in a menu
	DefaultPawnClass = ATTPlayerCharacter::StaticClass();
	PlayerControllerClass = ATTPlayerController::StaticClass();
	HUDClass = ATTHUD::StaticClass();
}

ATTGameMode* ATTGameMode::Get(const UObject* WorldContext)
{
	return Cast<ATTGameMode>(UGameplayStatics::GetGameMode(WorldContext));
}

void ATTGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	UWorld* World = GetWorld();
	// The menus show the player in a paused world, from a camera of their own. Without this the engine keeps the last picture of the game
	// as the one before: light and edges never settle, which left motion blur and small dark blue blocks in the picture.
	World->bIsCameraMoveableWhenPaused = true;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	Environment = World->SpawnActor<ATTEnvironment>(ATTEnvironment::StaticClass(), FTransform::Identity, Params);
	ATTEnvironment::RemoveOtherEnvironmentActors(World, Environment);

	Effects = World->SpawnActor<ATTEffects>(ATTEffects::StaticClass(), FTransform::Identity, Params);
	City = World->SpawnActor<ATTCityGenerator>(ATTCityGenerator::StaticClass(), FTransform::Identity, Params);
	if (City)
	{
		TTMap::Use(UTTProfile::MapToBuild());
		City->Build();
		Environment->SetMap(City);
		Houses = World->SpawnActor<ATTHouses>(ATTHouses::StaticClass(), FTransform::Identity, Params);
		Houses->Begin(City);
		Breach = World->SpawnActor<ATTBreach>(ATTBreach::StaticClass(), FTransform::Identity, Params);
		StartSpot = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), City->GetPlayerStart(), Params);
	}
}

AActor* ATTGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (StartSpot)
	{
		return StartSpot;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

void ATTGameMode::StartPlay()
{
	Bag.Init(this);
	Talks.Init(this);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Traffic = GetWorld()->SpawnActor<ATTTrafficManager>(ATTTrafficManager::StaticClass(), FTransform::Identity, Params);
	Wanted = GetWorld()->SpawnActor<ATTWantedSystem>(ATTWantedSystem::StaticClass(), FTransform::Identity, Params);
	Story = GetWorld()->SpawnActor<ATTStoryDirector>(ATTStoryDirector::StaticClass(), FTransform::Identity, Params);
	Mission = GetWorld()->SpawnActor<ATTMazeMission>(ATTMazeMission::StaticClass(), FTransform::Identity, Params);
	Heist = GetWorld()->SpawnActor<ATTHeistQuest>(ATTHeistQuest::StaticClass(), FTransform::Identity, Params);
	Royale = GetWorld()->SpawnActor<ATTRoyale>(ATTRoyale::StaticClass(), FTransform::Identity, Params);
	Folk = GetWorld()->SpawnActor<ATTFolk>(ATTFolk::StaticClass(), FTransform::Identity, Params);
	Errands = GetWorld()->SpawnActor<ATTErrands>(ATTErrands::StaticClass(), FTransform::Identity, Params);
	Tale = GetWorld()->SpawnActor<ATTTale>(ATTTale::StaticClass(), FTransform::Identity, Params);
	Super::StartPlay();
	StartTime = GetWorld()->GetTimeSeconds();
}

float ATTGameMode::GetPlayTime() const
{
	return GetWorld()->GetTimeSeconds() - StartTime;
}

ATTPlayerCharacter* ATTGameMode::GetPlayerCharacter() const
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return nullptr;
	}
	APawn* Pawn = PC->GetPawn();
	if (ATTPlayerCharacter* Character = Cast<ATTPlayerCharacter>(Pawn))
	{
		return Character;
	}
	if (const ATTVehicle* Vehicle = Cast<ATTVehicle>(Pawn))
	{
		return Vehicle->GetPlayerDriver();
	}
	return nullptr;
}

APawn* ATTGameMode::GetPlayerPawn() const
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	return PC ? PC->GetPawn() : nullptr;
}

void ATTGameMode::ShowMessage(const FString& Text, float Seconds, const FLinearColor& Color)
{
	MessageText = Text;
	MessageColor = Color;
	MessageThing = MessageWeapon = MessageGood = INDEX_NONE;
	MessageStart = GetWorld()->GetAudioTimeSeconds(); // not slowed down by the torch, but it stops in the menu
	MessageDuration = FMath::Max(0.1f, Seconds);
}

void ATTGameMode::ShowFound(const FString& Text, float Seconds, const FLinearColor& Color, int32 Thing, int32 Weapon)
{
	ShowMessage(Text, Seconds, Color);
	MessageThing = Thing;
	MessageWeapon = Weapon;
}

void ATTGameMode::ShowGood(const FString& Text, float Seconds, const FLinearColor& Color, TTBag::Good Good)
{
	ShowMessage(Text, Seconds, Color);
	MessageGood = static_cast<int32>(Good);
}

float ATTGameMode::GetMessageAlpha() const
{
	if (MessageText.IsEmpty())
	{
		return 0.f;
	}
	const float Age = static_cast<float>(GetWorld()->GetAudioTimeSeconds() - MessageStart);
	if (Age >= MessageDuration)
	{
		return 0.f;
	}
	return FMath::Clamp((MessageDuration - Age) / 0.5f, 0.f, 1.f);
}

FString ATTGameMode::RewindText(const TCHAR* Start) const
{
	const bool bHelp = Story && Mission && Story->GetRewinds() == TTStory::RewindsUntilHelp && !TTStory::StaysHome(Mission->GetLevel(), 0) && Mission->GetRobbersTotal() > 0;
	return bHelp ? FString(Start) + TEXT(" - WHAT GOES DOWN NOW STAYS DOWN") : FString(Start);
}

void ATTGameMode::OnGateShut()
{
	ATTPlayerCharacter* Player = GetPlayerCharacter();
	if (!Player || !Mission || IsPlayerRespawning())
	{
		return;
	}
	if (Story)
	{
		Story->OnRewind(true);
	}
	BeginRespawn(Player, Mission->GetEntranceLocation(), RewindText(TEXT("THE GATE IS SHUT - TIME REWINDS")), FLinearColor(1.f, 0.7f, 0.25f), 2.2f);
}

void ATTGameMode::OnPlayerDown(ATTPlayerCharacter* Player)
{
	if (Royale && Royale->IsOn())
	{
		Royale->OnPlayerDown(); // one life
		return;
	}
	if (Tale && Tale->IsOn() && Tale->Again())
	{
		return;
	}
	// Already on the way back (the gate was shut a moment ago): that counts once.
	if (City && !IsPlayerRespawning())
	{
		// In the maze the torch pulls the player back to the gate: the next try starts right away.
		if (Mission && Mission->GetState() != ETTMissionState::Complete && Mission->IsInMaze(Player->GetActorLocation(), 400.f))
		{
			if (Story)
			{
				Story->OnRewind();
			}
			BeginRespawn(Player, Mission->GetEntranceLocation(), RewindText(TEXT("TIME REWINDS")), FLinearColor(1.f, 0.7f, 0.25f), 2.2f);
			return;
		}
		BeginRespawn(Player, City->GetHospitalLocation(), TEXT("YOU WENT DOWN"), FLinearColor(1.f, 0.55f, 0.3f));
	}
}

void ATTGameMode::Rewind(const FVector& Where, const FString& Text)
{
	BeginRespawn(GetPlayerCharacter(), Where, Text, FLinearColor(1.f, 0.7f, 0.25f), 2.2f);
}

void ATTGameMode::RestartVault()
{
	ATTPlayerCharacter* Player = GetPlayerCharacter();
	if (!Player || !Mission || IsPlayerRespawning() || Player->IsDead() || Mission->GetState() == ETTMissionState::Complete || (Royale && Royale->IsOn()))
	{
		return;
	}
	if (Story)
	{
		Story->ClearRewinds();
	}
	if (Wanted)
	{
		Wanted->Clear(false);
	}
	// Move first: the new box and pickups may appear exactly where the player stands.
	Player->RespawnAt(Mission->GetEntranceLocation(), 0.f);
	Mission->RestartRun();
}

void ATTGameMode::UpdateMenus()
{
	ATTPlayerController* Controls = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
	UTTProfile* Profile = Story ? Story->GetProfile() : nullptr;
	if (!Controls || !Profile || !Controls->GetPawn())
	{
		return;
	}
	if (!bMenuShown)
	{
		bMenuShown = true;
		Story->ApplySettings();
		auto GoOnWithTutorial = [Controls, Profile]()
		{
			if (Profile->NextPart != INDEX_NONE)
			{
				const TTLesson::Chapter Part = static_cast<TTLesson::Chapter>(Profile->NextPart);
				Profile->NextPart = INDEX_NONE;
				Controls->Menu.Learn(Part);
			}
			if (Profile->NextScene != INDEX_NONE)
			{
				const int32 Scene = Profile->NextScene;
				Profile->NextScene = INDEX_NONE;
				Controls->Menu.PlayTale(Scene);
			}
		};
		if (Profile->bSkipIntro)
		{
			Story->StartGame();
			GoOnWithTutorial();
			return;
		}
		Story->ShowTitle();
		Controls->Menu.Open(Profile->GetAudience() == TTStory::Audience::Unknown ? ETTScreen::Age : Profile->bHeroChosen ? ETTScreen::Title : ETTScreen::Hero);
		GoOnWithTutorial();
	}
	else if (Tale && Tale->IsFinished() && !Controls->Menu.IsOpen())
	{
		Controls->Menu.Open(ETTScreen::Act);
	}
	else if (Profile->bAskAge && Profile->GetAudience() != TTStory::Audience::Unknown && Controls->GetIdleSeconds() > 180.0)
	{
		AskAgain(false);
	}
}

void ATTGameMode::AskAgain(bool bDeleteAll)
{
	ATTPlayerController* Controls = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
	UTTProfile* Profile = Story ? Story->GetProfile() : nullptr;
	if (!Controls || !Profile)
	{
		return;
	}
	Profile->ForgetPlayer();
	Story->ApplyHero();
	if (Controls->Menu.IsOpen())
	{
		Controls->Menu.Close(); // writes the file
	}
	if (bDeleteAll)
	{
		Profile->DeleteSaved();
	}
	if (TTMap::Chosen() != 0)
	{
		Profile->Travel(this, 0); // the next one starts in the first city, there with the same question
		return;
	}
	Story->ApplyMode();
	Controls->Menu.Open(ETTScreen::Age);
}

void ATTGameMode::OnPlayerArrested(ATTPlayerCharacter* Player)
{
	if (City)
	{
		BeginRespawn(Player, City->GetStationLocation(), TEXT("ARRESTED"), FLinearColor(0.35f, 0.55f, 1.f));
		if (Story)
		{
			Story->OnArrested();
		}
	}
}

void ATTGameMode::BeginRespawn(ATTPlayerCharacter* Player, const FVector& Where, const FString& Text, const FLinearColor& Color, float Seconds)
{
	if (!Player || IsPlayerRespawning())
	{
		return;
	}
	// Leave any vehicle first so input is only ever disabled on the character.
	if (Player->IsInVehicle())
	{
		Player->ExitVehicle();
	}
	RespawnTarget = Player;
	RespawnLocation = Where;
	RespawnTimer = Seconds;
	ShowMessage(Text, Seconds, Color);
	if (APlayerController* PC = Player->GetOwningPlayerController())
	{
		if (APawn* Pawn = PC->GetPawn())
		{
			Pawn->DisableInput(PC);
		}
	}
}

void ATTGameMode::CancelRespawn()
{
	if (!IsPlayerRespawning())
	{
		return;
	}
	RespawnTimer = 0.f;
	RespawnTarget.Reset();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->GetPawn())
	{
		PC->GetPawn()->EnableInput(PC);
	}
}

void ATTGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateMenus();
	if (GetWorld()->IsPaused())
	{
		return; // only the menus go on
	}
	Talks.Tick(DeltaSeconds / FMath::Max(0.01f, GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation()));
	if (RespawnTimer <= 0.f)
	{
		return;
	}
	RespawnTimer -= DeltaSeconds;
	if (RespawnTimer > 0.f)
	{
		return;
	}
	RespawnTimer = 0.f;
	if (Wanted)
	{
		Wanted->Clear(false);
	}
	if (ATTPlayerCharacter* Player = RespawnTarget.Get())
	{
		if (Tale)
		{
			Tale->Prepare();
		}
		Player->RespawnAt(RespawnLocation, 0.f);
		if (APlayerController* PC = Player->GetOwningPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				Pawn->EnableInput(PC);
			}
		}
	}
	if (Mission && Mission->GetState() != ETTMissionState::Complete)
	{
		// Same maze, fresh crew and the box back in its cell. After the player has left: somebody who still stands there would take it.
		Mission->ResetRun();
	}
	if (Tale)
	{
		Tale->Returned();
	}

	RespawnTarget.Reset();
}
