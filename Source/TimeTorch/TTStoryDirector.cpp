#include "TTStoryDirector.h"
#include "TimeTorch.h"

#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Rendering/SlateRenderer.h"
#include "Scalability.h"
#include "TTEffects.h"
#include "TTEnvironment.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHeistQuest.h"
#include "TTTale.h"
#include "TTHouses.h"
#include "TTPedestrian.h"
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

UAudioComponent* ATTStoryDirector::Loop(const TCHAR* Name)
{
	USoundBase* Sound = ATTEffects::Sound(Name);
	if (Sound)
	{
		// The pieces of the vault stay together only when the silent ones go on.
		Sound->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	}
	return Sound ? UGameplayStatics::SpawnSound2D(this, Sound, 0.001f, 1.f, 0.f, nullptr, false, false) : nullptr;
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

int32 ATTStoryDirector::GetVault() const
{
	const ATTGameMode* GM = GameMode();
	return IsTale() ? GM->Tale->GetVault() : Profile ? Profile->GetVault() : 1;
}

bool ATTStoryDirector::IsTale() const
{
	const ATTGameMode* GM = GameMode();
	return GM && GM->Tale && GM->Tale->IsOn();
}

void ATTStoryDirector::MakeTitleCamera()
{
	if (!TitleCamera)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TitleCamera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform::Identity, Params);
		TitleCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
	}
}

void ATTStoryDirector::Focus(float Distance, float Opening)
{
	FPostProcessSettings& S = TitleCamera->GetCameraComponent()->PostProcessSettings;
	S.bOverride_DepthOfFieldFocalDistance = S.bOverride_DepthOfFieldFstop = S.bOverride_DepthOfFieldSensorWidth = Distance > 0.f;
	S.DepthOfFieldFocalDistance = Distance;
	S.DepthOfFieldFstop = Opening;
	S.DepthOfFieldSensorWidth = 36.f;
}

void ATTStoryDirector::AimAtHero(const FVector& Body, float Yaw, float Room)
{
	const ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
	const FTTMenu& Menu = PC->Menu;
	const float Aspect = Menu.ViewSize.X / FMath::Max(1.0, Menu.ViewSize.Y), Distance = FMath::Clamp(Room - 10.f, 130.f, 290.f);
	// The camera turns away from the player instead of moving aside: next to it there may be a wall.
	float Turn = 0.f, High = 0.f;
	for (int32 K = 0; K < 4; ++K)
	{
		High = FMath::Min(108.f / (Distance * FMath::Cos(Turn)), 0.6f);
		Turn = FMath::Atan(High * Aspect * FMath::Clamp(Menu.PanelShare, 0.f, 0.75f));
	}
	// From above the highest hat down to the shoes, or as far down as the place allows.
	const float Middle = 116.f - Distance * FMath::Cos(Turn) * High;
	const FVector From = FRotator(0.f, Yaw, 0.f).Vector();
	TitleCamera->SetActorLocationAndRotation(Body + From * Distance + FVector(0.f, 0.f, Middle), FRotator(0.f, Yaw + 180.f - FMath::RadiansToDegrees(Turn), 0.f));
	TitleCamera->GetCameraComponent()->SetFieldOfView(2.f * FMath::RadiansToDegrees(FMath::Atan(High * Aspect)));
	Focus(Distance, 2.4f);
}

float ATTStoryDirector::RoomTo(float Yaw, float Most) const
{
	const ATTPlayerCharacter* Player = GameMode()->GetPlayerCharacter();
	const FVector Eye = Player->GetActorLocation() + FVector(0.f, 0.f, 22.f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTFrame), false, Player);
	return GetWorld()->SweepSingleByChannel(Hit, Eye, Eye + FRotator(0.f, Yaw, 0.f).Vector() * Most, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(22.f), Params) ? Hit.Distance : Most;
}

void ATTStoryDirector::AimPhoto(const FTTPhoto& Photo, float Yaw)
{
	const ATTPlayerCharacter* Player = GameMode()->GetPlayerCharacter();
	const FVector Body = Player->GetActorLocation();
	if (Photo.View == TTPhoto::Body)
	{
		AimAtHero(Body, Yaw, RoomTo(Yaw, 300.f));
		HeroLight->SetIntensity(1400.f);
		return;
	}
	const FTTMenu& Menu = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController())->Menu;
	const float Aspect = Menu.ViewSize.X / FMath::Max(1.0, Menu.ViewSize.Y), Half = FMath::Tan(FMath::DegreesToRadians(25.f)) * Aspect;
	const float Turn = FMath::RadiansToDegrees(FMath::Atan(Half * FMath::Clamp(Menu.PanelShare, 0.f, 0.75f)));
	const bool bSelfie = Photo.View == TTPhoto::Selfie;
	const float Far = bSelfie ? FMath::Min(72.f, RoomTo(Yaw, 120.f) - 10.f) : FMath::Max(140.f, RoomTo(Yaw, 680.f) - 30.f);
	const FVector Ground = Body - FVector(0.f, 0.f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	TitleCamera->SetActorLocationAndRotation(Ground + FRotator(0.f, Yaw, 0.f).Vector() * Far + FVector(0.f, 0.f, bSelfie ? 177.f : 150.f), FRotator(bSelfie ? -5.7f : 2.9f, Yaw + 180.f - Turn, 0.f));
	TitleCamera->GetCameraComponent()->SetFieldOfView(2.f * FMath::RadiansToDegrees(FMath::Atan(Half)));
	Focus(Far, bSelfie ? 2.f : 2.8f); // what stands behind the person is a little out of focus
	// As bright on the face from every distance.
	HeroLight->SetIntensity(1400.f * FMath::Square(FMath::Clamp(Far, 60.f, 300.f) / 290.f));
}

TTPhoto::Moment ATTStoryDirector::GetMoment() const
{
	const ATTGameMode* GM = GameMode();
	const ATTMazeMission* Mission = GM->Mission;
	const FTTResult* Shown = GetResult();
	TTPhoto::Moment M;
	M.Vault = GetVault();
	M.Level = Mission ? Mission->GetLevel() : Profile->Level;
	M.bInMaze = Mission && Mission->IsInMaze(GM->GetPlayerCharacter()->GetActorLocation());
	M.bCoin = Mission && Mission->GetState() == ETTMissionState::Escaping;
	M.bZombies = IsZombies();
	M.bExplorer = IsExplorer();
	if (Shown && !Shown->bRoyale && !IsRoyale())
	{
		M.bSecured = true;
		M.Vault = Shown->Vault;
		M.Level = Shown->Level;
		M.Rank = static_cast<int>(Shown->Rank);
		M.Points = Shown->Score;
	}
	if (IsRoyale() && GM->Royale)
	{
		const TTRoyale::Match& Match = GM->Royale->GetMatch();
		M.bRoyale = true;
		M.Level = Match.Level;
		M.Alive = Match.Alive;
		M.Crowd = Match.Crowd;
		M.bWon = GM->Royale->IsOver() && Result.bRoyale && Result.Place == 1;
	}
	return M;
}

void ATTStoryDirector::ShowTitle()
{
	MakeTitleCamera();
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
		if (IsTale())
		{
			StartLesson(TTStory::Lesson::Done); // the campaign has its own words
			return;
		}
		if (Profile->VaultsCleared == 0 && !IsRoyale())
		{
			Say(TTStory::Moment::Intro);
		}
		if (!IsRoyale())
		{
			Say(TTStory::Moment::VaultOpen);
			if (TTMap::Chosen() != 0)
			{
				const TTMap::Said& S = TTMap::HeardOn(TTMap::Chosen()).Arrival;
				Speak({{S.Id, S.Speaker, S.Text}}, false);
				TellRule();
			}
		}
	}
	StartLesson(Profile->bTutorialDone ? TTStory::Lesson::Done : TTStory::Lesson::Look);
	FollowLesson();
}

int32 ATTStoryDirector::ChosenMode() const
{
	return Profile->IsExplorer() ? 1 : Profile->IsZombies() ? 2 : Profile->IsRoyale() ? 3 : 0;
}

void ATTStoryDirector::ApplyModeIfChanged()
{
	if (bStarted && ChosenMode() != AppliedMode)
	{
		ApplyMode();
		Part = TTLesson::Chapter::Count;
		FollowLesson();
	}
}

void ATTStoryDirector::ApplyMode()
{
	AppliedMode = ChosenMode();
	if (Part != TTLesson::Chapter::Count && !TTLesson::Fits(Part, static_cast<TTLesson::Mode>(AppliedMode)))
	{
		Part = TTLesson::Chapter::Count;
	}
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
	const TTPicture::Quality& Q = TTPicture::Qualities[Profile->GetPicture()];
	Scalability::FQualityLevels Levels;
	Levels.SetFromSingleQualityLevel(Q.Rest);
	Levels.ResolutionQuality = static_cast<float>(Q.Sharpness);
	Levels.GlobalIlluminationQuality = Q.Light;
	Levels.ReflectionQuality = Q.Reflections;
	Levels.ShadowQuality = Q.Shadows;
	Levels.EffectsQuality = Q.Effects;
	// Cars and people have to be seen from as far as on every other computer, and the textures are small.
	Levels.ViewDistanceQuality = Levels.TextureQuality = Levels.FoliageQuality = 3;
	if (Scalability::GetQualityLevels() != Levels)
	{
		Scalability::SetQualityLevels(Levels);
		BusyFrames.Reset();
		PictureSince = FPlatformTime::Seconds();
	}
	if (ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->LookSpeed = Profile->LookSpeed;
		PC->bInvertY = Profile->bInvertY;
	}
	// The whole picture with menus and all: moves what somebody does not see to colors which they do see.
	if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer())
	{
		static const EColorVisionDeficiency Kinds[] = {EColorVisionDeficiency::NormalVision, EColorVisionDeficiency::Deuteranope, EColorVisionDeficiency::Protanope, EColorVisionDeficiency::Tritanope};
		const int32 Sight = FMath::Clamp<int32>(Profile->ColorSight, 0, UTTProfile::Sights - 1);
		FSlateApplication::Get().GetRenderer()->SetColorVisionDeficiencyType(Kinds[Sight], Sight > 0 ? 10 : 0, Sight > 0, false);
	}
}

// ---- radio -------------------------------------------------------------------------------------

void ATTStoryDirector::Say(TTStory::Moment Moment, bool bInterrupt)
{
	if (IsTale() && GameMode()->Tale->IsUnsaid(Moment))
	{
		return;
	}
	Speak(TTZombie::LinesFor(IsZombies(), Moment, GetVault(), IsExplorer(), Said[static_cast<int32>(Moment)]++), bInterrupt);
}

void ATTStoryDirector::Speak(const std::vector<TTStory::Line>& Lines, bool bInterrupt)
{
	if (bInterrupt)
	{
		HushRadio();
	}
	for (const TTStory::Line& L : Lines)
	{
		const TTHero::Spoken S = TTHero::Say(L, TCHAR_TO_UTF8(*Profile->HeroName), Profile->bMan);
		Queue.Add({UTF8_TO_TCHAR(S.Id.c_str()), UTF8_TO_TCHAR(S.Speaker.c_str()), UTF8_TO_TCHAR(S.Text.c_str())});
	}
}

void ATTStoryDirector::HoldRadio()
{
	if (LineLeft > 0.f)
	{
		Queue.Insert(Line, 0);
		LineLeft = 0.f;
		if (Voice)
		{
			Voice->Stop();
			Voice = nullptr;
		}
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
	if ((RadioRests -= RealSeconds) > 0.f)
	{
		return;
	}
	ATTGameMode* GM = GameMode();
	if (Queue.IsEmpty() || LineLeft > -0.35f || (GM && GM->Folk && GM->Folk->ComesFirst()))
	{
		return;
	}
	Line = Queue[0];
	Queue.RemoveAt(0);
	LineLeft = FMath::Max(2.8f, 1.4f + 0.056f * Line.Text.Len());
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
	const bool bDark = IsTale() && GM->Tale->IsDark(); // still has to be found
	const bool bBurns = (!IsRoyale() || TTRoyale::bTorchBurns) && !bDark;
	if (bCan && !bBurns && (PC->WasInputKeyJustPressed(EKeys::Q) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)))
	{
		GM->ShowMessage(bDark ? TEXT("YOU DO NOT HAVE YOUR TORCH YET") : TEXT("NO TIME TORCH IN BATTLE ROYALE"), 1.5f);
	}
	const bool bWanted = bCan && bBurns && (PC->IsInputKeyDown(EKeys::Q) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right));
	// The health of the level, and what was bought for good; in a battle royale nobody has bought anything.
	Torch.BurnScale = TTFolk::BurnScale(Profile->Upgrades, TTStory::BurnSeconds) / TTRule::Now().Burn;
	if (Player)
	{
		Player->SetMostHealth(static_cast<float>(TTStory::LevelFor(Player->GetLevel()).Own + (IsRoyale() ? 0.0 : TTFolk::VestHealth * TTFolk::StepOf(Profile->Upgrades, TTFolk::Vest))));
	}
	Torch.RefillScale = (GM && GM->Mission ? TTStory::LevelFor(GM->Mission->GetLevel()).Refill : 1.0) * TTRule::Now().Refill;
	if (Torch.Update(RealSeconds, bWanted) && GM && GM->Effects)
	{
		GM->Effects->Play2D(Torch.bLit ? TEXT("S_TorchOn") : TEXT("S_TorchOff"), 0.8f);
	}
	if (const bool bLow = Torch.bLit && Torch.Fuel < TTStory::LowFuel; bLow != bTorchLow)
	{
		bTorchLow = bLow;
		if (bLow && GM && GM->Effects)
		{
			GM->Effects->Play2D(TEXT("S_TorchLow"), 0.8f);
		}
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

void ATTStoryDirector::RestartTutorial() { BeginPart(TTLesson::Chapter::Heist); }

void ATTStoryDirector::HushRadio()
{
	Queue.Reset();
	LineLeft = FMath::Min(LineLeft, 0.1f);
}

void ATTStoryDirector::BeginPart(TTLesson::Chapter Which, bool bChosen)
{
	if (bChosen)
	{
		HushRadio();
	}
	const bool bFirst = Which == TTLesson::Chapter::Heist;
	StartLesson(bFirst ? TTStory::Lesson::Look : TTStory::Lesson::Done);
	Part = bFirst ? TTLesson::Chapter::Count : Which;
	bToGate = Which == TTLesson::Chapter::Weapons;
	SetStep(0);
}

void ATTStoryDirector::FollowLesson()
{
	if (!bStarted || (Lesson != TTStory::Lesson::Done && !IsRoyale()))
	{
		return;
	}
	if (Profile->bTutorialDone)
	{
		Profile->Lessons = TTLesson::Finish(Profile->Lessons, TTLesson::Chapter::Heist);
	}
	const TTLesson::Chapter Next = TTLesson::Next(Profile->Lessons, static_cast<TTLesson::Mode>(ChosenMode()));
	if (Next != TTLesson::Chapter::Heist && Next != TTLesson::Chapter::Count)
	{
		BeginPart(Next);
	}
}

void ATTStoryDirector::SetStep(int32 Step)
{
	PartStep = Step;
	PartDeeds = TTLesson::Deeds();
	PartAge = PartLook = 0.f;
	bPartGoal = false;
	bPartUnsaid = true;
}

void ATTStoryDirector::SkipTutorial()
{
	// Nothing begins by itself any more in this mode.
	const TTLesson::Mode Mode = static_cast<TTLesson::Mode>(ChosenMode());
	for (int32 K = 0; K < TTLesson::Chapters; ++K)
	{
		const TTLesson::Chapter C = static_cast<TTLesson::Chapter>(K);
		if (C == Part || (C != TTLesson::Chapter::Weapons && TTLesson::Fits(C, Mode)))
		{
			Profile->Lessons = TTLesson::Skip(Profile->Lessons, C);
		}
	}
	Part = TTLesson::Chapter::Count;
	if (!IsRoyale())
	{
		StartLesson(TTStory::Lesson::Done);
		Profile->bTutorialDone = true;
	}
	Profile->Save();
}

bool ATTStoryDirector::IsLearning() const
{
	const ATTGameMode* GM = GameMode();
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	return bStarted && Part != TTLesson::Chapter::Count && !IsTeaching() && !bToGate && !(IsTale() && GM->Tale->IsHomeward()) && Player && !Player->IsDead() && !GM->IsPlayerRespawning()
		&& !(Part == TTLesson::Chapter::City && GM->Mission && GM->Mission->IsInMaze(Player->GetActorLocation())) && !(GM->Royale && GM->Royale->IsOn() && GM->Royale->IsOver());
}

void ATTStoryDirector::UpdatePart(float RealSeconds, double Ran)
{
	ATTGameMode* GM = GameMode();
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	if (bToGate && Part == TTLesson::Chapter::Weapons && !Player->IsDead() && !GM->IsPlayerRespawning() && !(GM->Royale && GM->Royale->IsOn()) && GM->Mission->GetState() != ETTMissionState::Complete)
	{
		bToGate = false;
		GM->RestartVault();
		HushRadio();
	}
	if (!IsLearning())
	{
		return;
	}
	PartAge += RealSeconds;
	if (bPartUnsaid && Queue.IsEmpty() && LineLeft < -0.6f && PartAge > TTStory::SpokenAfter)
	{
		bPartUnsaid = false;
		const TTStory::Line& L = TTLesson::TextFor(GetStep()).Spoken;
		Queue.Add({UTF8_TO_TCHAR(L.Id), UTF8_TO_TCHAR(L.Speaker), UTF8_TO_TCHAR(L.Text)});
	}
	const FVector Where = Player->GetActorLocation();
	const int32 House = Player->IsInVehicle() || !GM->Houses ? INDEX_NONE : GM->Houses->At(Where);
	const bool bMatch = GM->Royale && GM->Royale->IsOn();
	FVector Unused;
	PartDeeds.Torch += Torch.bLit ? RealSeconds : 0.f;
	PartDeeds.Aimed += Player->IsAiming() ? RealSeconds : 0.f;
	PartDeeds.Ran += Ran / 100.0;
	PartDeeds.bInside = House != INDEX_NONE;
	PartDeeds.Level = PartDeeds.bInside ? GM->Houses->LevelAt(House, Where) : 0;
	PartDeeds.bArmed = false;
	for (int32 K = bMatch ? 1 : 2; K < TTWeapons::PlayerWeaponCount; ++K)
	{
		PartDeeds.bArmed |= Player->OwnsWeapon(static_cast<TTWeapons::Weapon>(K)); // better than what the player began with
	}
	PartDeeds.bInRing = bMatch && GM->Royale->GetWay(Where, Unused) <= 0.f;
	if ((PartLook -= RealSeconds) <= 0.f)
	{
		PartLook = 0.4f;
		bPartGoal = FindPartGoal(House, PartDeeds.Level, PartGoal);
	}
	if (PartAge < TTLesson::Least || !TTLesson::IsDone(GetStep(), PartDeeds))
	{
		return;
	}
	const bool bSlept = IsPractice();
	if (GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Lesson"), 0.7f);
	}
	SetStep(PartStep + 1);
	if (PartStep < TTLesson::SizeOf(Part))
	{
		if (bSlept && !IsPractice())
		{
			GM->Mission->AlertRobbers(Where, static_cast<float>(TTLesson::WakeMeters * 100.0), nullptr, true);
		}
		return;
	}
	const TTLesson::Chapter Was = Part;
	const bool bFirst = !TTLesson::IsFinished(Profile->Lessons, Was);
	Part = TTLesson::Chapter::Count;
	PartStep = 0;
	Profile->Lessons = TTLesson::Finish(Profile->Lessons, Was);
	if (bFirst && GM->Folk)
	{
		GM->Folk->Earn(TTLesson::Prize, true, true);
	}
	Profile->Save();
	GM->ShowMessage(FString(UTF8_TO_TCHAR(TTLesson::TextFor(Was).Title)) + TEXT(": DONE") + (bFirst ? FString::Printf(TEXT("   +$%d"), TTLesson::Prize) : FString()), 3.f, FLinearColor(0.5f, 1.f, 0.5f));
	FollowLesson();
}

bool ATTStoryDirector::FindPartGoal(int32 House, int32 Level, FVector& Out) const
{
	const ATTGameMode* GM = GameMode();
	const FVector Here = GM->GetPlayerCharacter()->GetActorLocation();
	double Nearest = 1e12;
	const auto Try = [&](const FVector& At, double Most = 1e11)
	{
		if (const double Far = FVector::Dist2D(At, Here); Far < FMath::Min(Nearest, Most))
		{
			Nearest = Far;
			Out = At;
		}
	};
	const auto Doors = [&](bool bShops, int32 Not = INDEX_NONE)
	{
		for (int32 K = 0; K < (GM->Houses ? GM->Houses->Num() : 0); ++K)
		{
			const TTHouse::House& H = GM->Houses->GetHouse(K);
			// Making out the doors of all houses takes a moment; those far away need none.
			if (K == Not || FVector::Dist2D(TT::ToVector(H.At), Here) > Nearest + 6000.0 || (bShops && static_cast<int32>(TTHouse::KindOf(H)) >= 2))
			{
				continue;
			}
			for (const TTHouse::Door& D : TTHouse::Doors(H))
			{
				Try(TT::ToVector(D.Outside(), 220.0));
			}
		}
	};
	const bool bInside = House != INDEX_NONE;
	switch (GetStep())
	{
	case TTLesson::Step::GoInside: case TTLesson::Step::Cover:
		if (!bInside)
		{
			Doors(false);
		}
		break;
	case TTLesson::Step::Climb:
		if (!bInside)
		{
			Doors(false);
		}
		else if (Level == 0)
		{
			Try(TT::ToVector(TTHouse::StairsOf(GM->Houses->GetHouse(House)).Foot(), Here.Z + 30.0));
		}
		break;
	case TTLesson::Step::Take:
		if (!bInside)
		{
			Doors(false);
			break;
		}
		// On this floor, or else on another one of this house. When nothing is left the marker shows the next house,
		// but never something behind the wall to the neighbours.
		for (int32 Round = 0; Round < 2 && Nearest > 1e11; ++Round)
		{
			for (TActorIterator<ATTPickup> It(GetWorld()); It; ++It)
			{
				const FVector At = It->GetActorLocation();
				if (!It->IsActorBeingDestroyed() && !It->IsToken() && GM->Houses->At(At) == House && (Round > 0 || GM->Houses->LevelAt(House, At) == Level))
				{
					Try(At + FVector(0.0, 0.0, 50.0));
				}
			}
		}
		if (Nearest > 1e11)
		{
			Doors(false, House);
		}
		break;
	case TTLesson::Step::Arm:
		for (TActorIterator<ATTPickup> It(GetWorld()); It; ++It)
		{
			if (!It->IsActorBeingDestroyed() && !It->IsToken() && FMath::Abs(It->GetActorLocation().Z - Here.Z) < 170.0
				&& It->GetKind() == ETTPickupKind::Ammo && !GM->GetPlayerCharacter()->OwnsWeapon(It->GetWeapon()))
			{
				Try(It->GetActorLocation() + FVector(0.0, 0.0, 50.0), 16000.0);
			}
		}
		break;
	case TTLesson::Step::Talk:
		// In the same way: on this floor or in the street with the player, then in the rest of the house, then in the street.
		for (int32 Round = 0; Round < 3 && Nearest > 1e11; ++Round)
		{
			for (TActorIterator<ATTPedestrian> It(GetWorld()); It; ++It)
			{
				const ATTGuest* Guest = Cast<ATTGuest>(*It);
				const FVector At = It->GetActorLocation();
				if (!It->IsDead() && !It->IsDown() && It->GetState() != ETTPedState::Flee && !(Guest && Guest->GetTask() == ETTTask::Keeper)
					&& (GM->Houses ? GM->Houses->At(At) : INDEX_NONE) == (Round < 2 ? House : INDEX_NONE) && (Round > 0 || FMath::Abs(At.Z - Here.Z) < 170.0))
				{
					Try(At + FVector(0.0, 0.0, 120.0), 8000.0);
				}
			}
		}
		break;
	case TTLesson::Step::Shop:
		for (const TWeakObjectPtr<ATTGuest>& G : GM->Folk ? GM->Folk->GetPeople() : TArray<TWeakObjectPtr<ATTGuest>>())
		{
			if (bInside && Level == 0 && G.IsValid() && G->GetTask() == ETTTask::Keeper && G->GetHouse() == House)
			{
				Try(FVector(G->GetFront().X, G->GetFront().Y, Here.Z + 60.0));
			}
		}
		if (Nearest > 1e11)
		{
			Doors(true);
		}
		break;
	default:
		break;
	}
	return Nearest < 1e11;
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
	const double RanBefore = Deeds.Sprinted;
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
	UpdatePart(RealSeconds, Deeds.Sprinted - RanBefore);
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
			FollowLesson();
			Profile->Save();
		}
	}
}

// ---- vault -------------------------------------------------------------------------------------

void ATTStoryDirector::OnVaultOpened()
{
	Rewinds = 0;
	bHurt = bGuardSpoke = bGuardFell = false;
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
	if (Result.Vault == TTStory::Chapters && !IsTale())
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
	if (GameMode() && GameMode()->Folk)
	{
		Result.Money = TTFolk::ForVault(Result.Level, static_cast<int32>(Result.Rank));
		GameMode()->Folk->Earn(Result.Money, true);
	}
	if (!IsTale())
	{
		++Profile->VaultsCleared; // the vaults of the campaign are not those of the jobs
	}
	NoteEarned(Before);
	Count(TTFeat::Count::Vaults);
	Count(TTFeat::Count::Maps, 1 << TTMap::Chosen());
	if (!IsExplorer())
	{
		Count(TTFeat::Count::Unhurt, bHurt || Rewinds > 0 ? 0 : 1);
		Count(TTFeat::Count::Masters, Result.Level >= TTStory::LevelCount - TTStory::StepsPerTier ? 1 : 0);
	}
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
		GM->Effects->Play2D(TEXT("S_Cloth"), 0.7f);
	}
	if (GM)
	{
		const ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
		GM->ShowFound(FString::Printf(TEXT("YOU PUT ON: %s     %s"), UTF8_TO_TCHAR(TTWardrobe::Choices(Where.Slot)[Where.Choice].Name), PC && PC->IsUsingGamepad() ? TEXT("[View] your things") : TEXT("[C] your things     [G] put it down")), 3.f, FLinearColor(0.93f, 0.72f, 1.f), TTWardrobe::Choices(Where.Slot)[Where.Choice].A);
	}
}

bool ATTStoryDirector::CanChange() const
{
	const ATTGameMode* GM = GameMode();
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	return bStarted && Player && !Player->IsDead() && !Player->IsInVehicle() && !GM->IsPlayerRespawning();
}

void ATTStoryDirector::Wear(int32 Slot, int32 Choice)
{
	Profile->Look[Slot] = static_cast<uint8>(Choice);
	LastPutOn = Choice > 0 ? Slot : -1;
	ApplyHero();
}

void ATTStoryDirector::FrameHero(bool bOn, bool bBack, const FTTPhoto* Photo, const float* From)
{
	const ATTGameMode* GM = GameMode();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!PC || !PC->PlayerCameraManager || !Player || (!bFramed && (!bOn || !CanChange())))
	{
		return;
	}
	if (!bOn)
	{
		bFramed = false;
		Player->SetPhotoPose(-1, 0);
		Player->SetPosing(false);
		Player->ShowClothes(false);
		Player->SetActorRotation(FacedBefore);
		HeroLight->SetVisibility(false);
		PC->SetViewTarget(ViewBefore.IsValid() && ViewBefore != TitleCamera ? ViewBefore.Get() : PC->GetPawn());
	}
	else
	{
		if (!bFramed)
		{
			bFramed = true;
			MakeTitleCamera();
			if (!HeroLight)
			{
				HeroLight = NewObject<UPointLightComponent>(TitleCamera);
				HeroLight->SetupAttachment(TitleCamera->GetRootComponent());
				HeroLight->SetRelativeLocation(FVector(20.f, 60.f, 60.f));
				HeroLight->SetLightColor(FLinearColor(1.f, 0.9f, 0.78f));
				HeroLight->SetAttenuationRadius(600.f);
				HeroLight->SetIntensity(1400.f);
				HeroLight->SetCastShadows(false);
				HeroLight->RegisterComponent();
			}
			// A night in the city and the depth of a maze are too dark to choose clothes.
			HeroLight->SetVisibility(IsZombies() || (GM->Mission && GM->Mission->IsInMaze(Player->GetActorLocation())));
			FacedBefore = Player->GetActorRotation();
			ViewBefore = PC->GetViewTarget();
			// Where the player looks, unless a wall is in the way: then where there is the most room.
			FrameRoom = 0.f;
			for (const float Turn : {0.f, 25.f, -25.f, 50.f, -50.f, 75.f, -75.f, 100.f, -100.f, 125.f, -125.f, 150.f, -150.f, 180.f})
			{
				const float Yaw = (From ? *From : static_cast<float>(FacedBefore.Yaw)) + Turn;
				const float Room = RoomTo(Yaw, 300.f);
				if (Room > FrameRoom + 10.f)
				{
					FrameRoom = Room;
					FrameYaw = Yaw;
				}
				if (Room >= 290.f)
				{
					break;
				}
			}
			Player->SetPosing(true);
		}
		Player->SetPhotoPose(Photo ? Photo->Pose : -1, Photo ? Photo->View : 0);
		Player->ShowClothes(!Photo);
		if (Photo)
		{
			const float Yaw = FrameYaw + Photo->Turn * 360.f / TTPhoto::Turns;
			Player->SetActorRotation(FRotator(0.f, Yaw + static_cast<float>(TTPhoto::Poses[Photo->Pose].Turn), 0.f));
			AimPhoto(*Photo, Yaw);
		}
		else
		{
			Player->SetActorRotation(FRotator(0.f, FrameYaw + (bBack ? 145.f : 0.f), 0.f));
			AimAtHero(Player->GetActorLocation(), FrameYaw, FrameRoom);
			HeroLight->SetIntensity(1400.f);
		}
		PC->SetViewTarget(TitleCamera);
	}
	// The cameras rest while the game waits.
	PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	PC->PlayerCameraManager->UpdateCamera(0.f);
}

bool ATTStoryDirector::PutDown()
{
	if (!CanChange())
	{
		return false;
	}
	Profile->CheckLook();
	const int32 Slot = TTWardrobe::SlotToEmpty(Profile->Look, LastPutOn);
	return Slot >= 0 && PutDown(TTWardrobe::Choices(Slot)[Profile->Look[Slot]].A);
}

bool ATTStoryDirector::PutDown(int32 Item)
{
	ATTGameMode* GM = GameMode();
	ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!CanChange() || !(Profile->FoundItems >> Item & 1))
	{
		return false;
	}
	const TTWardrobe::Place Where = TTWardrobe::PlaceOf(Item);
	const TTWardrobe::Choice& C = TTWardrobe::Choices(Where.Slot)[Where.Choice];
	if (Profile->GetLook(Where.Slot) == Where.Choice)
	{
		Profile->Look[Where.Slot] = 0;
	}
	Profile->FoundItems &= ~(1 << C.A);
	LastPutOn = -1;
	ApplyHero();
	Profile->Save();
	ATTPickup::SpawnClothes(GetWorld(), PlaceForThing(), C.A, 0.f, true);
	if (GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Drop"), 0.7f);
	}
	GM->ShowFound(FString::Printf(TEXT("YOU PUT DOWN: %s"), UTF8_TO_TCHAR(C.Name)), 2.f, FLinearColor(0.93f, 0.72f, 1.f), C.A);
	return true;
}

FVector ATTStoryDirector::PlaceForThing()
{
	const ATTPlayerCharacter* Player = GameMode()->GetPlayerCharacter();
	// In front of the feet, or right here when there is a wall.
	// In the character window it lies beside and behind the player, not between the camera and the player.
	static const float Fan[2][5] = {{0.f, 35.f, -35.f, 70.f, -70.f}, {110.f, -110.f, 145.f, -145.f, 180.f}};
	const FVector Ahead = FRotator(0.f, (bFramed ? FrameYaw : Player->GetActorRotation().Yaw) + Fan[bFramed ? 1 : 0][LaidDown++ % 5], 0.f).Vector();
	const FVector Here = Player->GetActorLocation(), There = Here + Ahead * 120.f;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPutDown), false, Player);
	const bool bWall = GetWorld()->LineTraceSingleByChannel(Hit, Here, There + Ahead * 40.f, ECC_Visibility, Params);
	return (bWall ? Here : There) - FVector(0.f, 0.f, 45.f);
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

void ATTStoryDirector::Count(TTFeat::Count What, int32 By)
{
	int32* Saved = Profile && Profile->Tally.IsValidIndex(static_cast<int32>(What)) ? &Profile->Tally[static_cast<int32>(What)] : nullptr;
	if (!Saved || By <= 0)
	{
		return;
	}
	const int32 Was = *Saved, Known = NewFeats.Num();
	*Saved = TTFeat::Add(What, Was, By);
	for (int32 K = 0; K < static_cast<int32>(TTFeat::Feats().size()); ++K)
	{
		const TTFeat::Feat& F = TTFeat::Feats()[K];
		if (F.What == What && !TTFeat::Has(F, Was) && TTFeat::Has(F, *Saved))
		{
			NewFeats.Add(K);
		}
	}
	if (NewFeats.Num() > Known)
	{
		Profile->Save();
	}
}

bool ATTStoryDirector::GetNotice(FNotice& Out) const
{
	if (FeatLeft <= 0.f || NewFeats.Num() == 0)
	{
		return false;
	}
	Out.Share = FMath::Clamp(FMath::Min(FeatLeft, FeatFor - FeatLeft) / 0.3f, 0.f, 1.f);
	if (NewFeats[0] <= FirstStory)
	{
		Out.Head = FString::Printf(TEXT("STORIES OF THE CITY   %d / %d"), TTFeat::Worth(TTFeat::Count::Stories, Profile->GetTally(TTFeat::Count::Stories)), TTScript::Stories);
		Out.Title = UTF8_TO_TCHAR(TTScript::StoryOf(FirstStory - NewFeats[0]).Name);
		Out.Text = TEXT("You can hear it again under RECORDS.");
		return true;
	}
	if (NewFeats[0] <= FirstTape)
	{
		Out.Head = FString::Printf(TEXT("%s   %d / %d"), *ATTTale::TapesName(*Profile), TTFeat::Worth(TTFeat::Count::Tapes, Profile->GetTally(TTFeat::Count::Tapes)), TTTale::Tapes);
		Out.Title = UTF8_TO_TCHAR(TTTale::TapeOf(FirstTape - NewFeats[0]).Title);
		Out.Text = TEXT("You can hear it again in the case file.");
		return true;
	}
	const TTRule::Rule& R = TTRule::Now();
	const bool bRule = NewFeats[0] == INDEX_NONE;
	const TTFeat::Feat& F = TTFeat::Feats()[bRule ? 0 : NewFeats[0]];
	Out.Head = bRule ? TEXT("THE RULE OF THIS MAP") : TEXT("ACHIEVEMENT");
	Out.Title = UTF8_TO_TCHAR(bRule ? R.Name : F.Title);
	Out.Text = UTF8_TO_TCHAR(bRule ? IsExplorer() ? R.Plain : R.Text : F.Text);
	return true;
}

void ATTStoryDirector::TellRule()
{
	const TTRule::Rule& R = TTRule::Now();
	if (TTMap::Chosen() != 0 && *(IsExplorer() ? R.Plain : R.Text) && !NewFeats.Contains(INDEX_NONE))
	{
		NewFeats.Add(INDEX_NONE);
	}
}

void ATTStoryDirector::UpdateRecords(float RealSeconds)
{
	if (FeatLeft > 0.f)
	{
		FeatLeft -= RealSeconds;
		if (FeatLeft <= 0.f)
		{
			NewFeats.RemoveAt(0);
		}
	}
	else if (NewFeats.Num() > 0)
	{
		const bool bRule = NewFeats[0] == INDEX_NONE;
		FeatLeft = FeatFor = bRule ? 9.f : 5.f;
		if (const ATTGameMode* GM = GameMode(); GM && GM->Effects && !bRule)
		{
			GM->Effects->Play2D(TEXT("S_Unlock"), 0.7f);
		}
	}
	// Written down from time to time, and with every vault, purchase and achievement.
	Played += FMath::Min(RealSeconds, 1.f);
	if (Played >= 30.f)
	{
		Played -= 30.f;
		Count(TTFeat::Count::Seconds, 30);
		Profile->Save();
	}
}

void ATTStoryDirector::OnMatchBegins()
{
	ResultLeft = 0.f;
	Rewinds = 0;
	Torch = TTStory::Torch();
	TellRule();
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
	Count(TTFeat::Count::Matches);
	Count(TTFeat::Count::Crowns, Place == 1 ? 1 : 0);
	Profile->TotalScore += Result.Score;
	Profile->Save();
	ATTGameMode* GM = GameMode();
	if (GM && GM->Effects)
	{
		GM->Effects->Play2D(Place == 1 ? TEXT("S_Champion") : TEXT("S_Lose"), 0.9f);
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

void ATTStoryDirector::OnArrested()
{
	Say(TTStory::Moment::Arrested, true);
	RadioRests = 1.8f; // first the officer
}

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
	Count(TTFeat::Count::Robberies);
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

bool ATTStoryDirector::IsWanted() const
{
	const ATTGameMode* GM = GameMode();
	return GM && GM->Wanted && GM->Wanted->GetWantedLevel() > 0;
}

bool ATTStoryDirector::IsHunted() const
{
	if (IsWanted())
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

bool ATTStoryDirector::IsOnRoof() const
{
	const ATTGameMode* GM = GameMode();
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	const int32 House = Player && GM->Houses ? GM->Houses->At(Player->GetActorLocation()) : INDEX_NONE;
	return House != INDEX_NONE && GM->Houses->LevelAt(House, Player->GetActorLocation()) >= GM->Houses->GetHouse(House).Floors;
}

void ATTStoryDirector::HearMap(float RealSeconds)
{
	const ATTGameMode* GM = GameMode();
	const int32 Map = TTMap::Chosen();
	if (!bStarted || GetWorld()->IsPaused() || VaultMix > 0.1f || (GM && GM->Folk && GM->Folk->GetInside() != INDEX_NONE && !IsOnRoof()))
	{
		return;
	}
	if ((FarIn -= RealSeconds) < 0.f)
	{
		FarIn = FMath::FRandRange(static_cast<float>(TTMap::FarLeast), static_cast<float>(TTMap::FarMost));
		if (GM && GM->Effects)
		{
			// The first city has five of them, and so has every city in which the clocks have stopped.
			const TCHAR* Kind = IsZombies() && (Map == 0 || FMath::RandBool()) ? TEXT("S_Dead") : Map ? nullptr : TEXT("S_City");
			GM->Effects->Play2D(*(Kind ? FString::Printf(TEXT("%s%d"), Kind, FMath::RandRange(1, 5)) : FString::Printf(TEXT("S_Map%d"), Map)), FMath::FRandRange(0.3f, 0.5f));
		}
	}
	if (Map == 0 || bMapTold || IsRoyale() || IsHunted() || IsWanted() || (SinceArrival += RealSeconds) < TTMap::LaterSeconds || !Queue.IsEmpty() || LineLeft > 0.f)
	{
		return;
	}
	bMapTold = true;
	const TTMap::Said& S = TTMap::HeardOn(Map).Later;
	Speak({{S.Id, S.Speaker, S.Text}}, false);
}

void ATTStoryDirector::UpdateMusic(float RealSeconds)
{
	const ATTGameMode* GM = GameMode();
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	const bool bVault = bStarted && Pawn && GM->Mission && GM->Mission->IsInMaze(Pawn->GetActorLocation(), 400.f);
	VaultMix = FMath::FInterpConstantTo(VaultMix, bVault ? 1.f : 0.f, RealSeconds, 0.6f);
	// The last ten of a battle royale have a piece of their own, and so has a hunt in the city.
	const int32 Left = bStarted && GM && GM->Royale && GM->Royale->IsRunning() ? GM->Royale->GetMatch().Alive : 1000;
	const TTStory::Track Now = Music.Update(RealSeconds, bVault, bStarted && Left > 10 && IsHunted() && (bVault || (!IsZombies() && !IsWanted())), bVault && GM->Mission->IsCarryingBox());
	HuntLeft -= RealSeconds;
	if (bStarted && !bVault && (IsWanted() || (IsZombies() && IsHunted())))
	{
		HuntPiece = IsWanted() ? TEXT("M_Wanted") : TEXT("M_Horde");
		HuntLeft = IsWanted() ? 3.f : 6.f;
	}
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
	// The shops and the battle royale have their own music, in place of that of the city.
	const bool bRoof = IsOnRoof();
	const FString Shop = GM && GM->Folk && !bRoof ? GM->Folk->GetMusic() : FString();
	const FString Place = !GM ? FString() : !bStarted ? FString(TEXT("M_Title")) : IsRoyale() ? FString(Left <= 10 ? TEXT("M_Final") : TEXT("M_Royale")) : HuntLeft > 0.f && !Shop.StartsWith(TEXT("M_Song")) ? HuntPiece
		: Shop.IsEmpty() && TTMap::Chosen() != 0 && !IsZombies() ? FString::Printf(TEXT("M_Map%d"), TTMap::Chosen()) : Shop;
	// The air of the map, in the houses only a little of it.
	const bool bIndoors = GM && GM->Folk && !bRoof && GM->Folk->GetInside() != INDEX_NONE;
	const FString Land = TTMap::Chosen() != 0 ? FString::Printf(TEXT("A_Map%d"), TTMap::Chosen()) : FString();
	const float LandLoudness = 0.6f * (1.f - VaultMix) * (bIndoors ? 0.2f : IsZombies() ? 0.7f : 1.f);
	// What is heard beside the music: the air of a room, of the stopped city or between the walls of some levels; the edge of the ring and the own heart.
	const ATTPlayerCharacter* Hero = GM ? GM->GetPlayerCharacter() : nullptr;
	const int32 Tier = Hero ? Hero->GetLevel() / TTStory::StepsPerTier : 1;
	const FString Walls = Tier == 0 ? TEXT("A_Hedge") : Tier == 3 ? TEXT("A_Steel") : Tier == 4 ? TEXT("A_Deep") : TEXT("");
	TArray<FString> Airs;
	if (bStarted && Hero)
	{
		Airs = {Land, bRoof ? FString(IsZombies() ? TEXT("") : TEXT("A_Roof")) : GM->Folk ? GM->Folk->GetAir() : FString(), bVault ? Walls : IsZombies() ? FString(TEXT("A_Still")) : FString()};
		if (!Hero->IsDead())
		{
			Airs.Add(GM->Royale && GM->Royale->IsRunning() && GM->Royale->IsPlayerOutside() ? TEXT("S_RingBurn") : TEXT(""));
			Airs.Add(Hero->GetHealth() < 0.3f * Hero->GetMaxHealth() ? TEXT("S_Heart") : TEXT(""));
		}
		Airs.RemoveAll([](const FString& Name) { return Name.IsEmpty(); });
	}
	TArray<FString> Needed = Airs;
	Needed.Add(Place);
	if (Place.StartsWith(TEXT("M_Song")))
	{
		// The four recordings of the lost song begin together: with every page another one of them is heard.
		Needed.Append({TEXT("M_Song1"), TEXT("M_Song2"), TEXT("M_Song3"), TEXT("M_Song4")});
	}
	for (const FString& Name : Needed)
	{
		if (!Name.IsEmpty() && !Places.Contains(Name))
		{
			Places.Add(Name, Loop(*Name));
			PlaceMix.Add(Name, 0.f);
		}
	}
	float Elsewhere = 1.f;
	for (const TPair<FString, TObjectPtr<UAudioComponent>>& P : Places)
	{
		float& Share = PlaceMix[P.Key];
		Share = FMath::FInterpConstantTo(Share, P.Key == Place || Airs.Contains(P.Key) ? 1.f : 0.f, RealSeconds, P.Key.StartsWith(TEXT("S_")) ? 4.f : 0.9f);
		const bool bMusic = P.Key.StartsWith(TEXT("M_"));
		Set(P.Value, bMusic ? Profile->MusicVolume * Mix[static_cast<int32>(TTStory::Track::City)] * Share * Duck * (P.Key.StartsWith(TEXT("M_Song")) || P.Key == TEXT("M_Final") || P.Key == HuntPiece ? 1.25f : 0.9f) : (P.Key == Land ? LandLoudness : 0.5f) * Share);
		if (bMusic && P.Value)
		{
			Elsewhere = FMath::Min(Elsewhere, 1.f - Share);
		}
	}
	for (int32 I = 0; I < static_cast<int32>(TTStory::Track::Count); ++I)
	{
		// Danger comes quickly and leaves slowly. Without a recording of the chase the music of the vault stays.
		const TTStory::Track T = static_cast<TTStory::Track>(I);
		const bool bOn = Tracks[static_cast<int32>(Now)] ? T == Now : T == (bVault ? TTStory::Track::Vault : TTStory::Track::City);
		Mix[I] = FMath::FInterpConstantTo(Mix[I], bOn ? 1.f : 0.f, RealSeconds, Now == TTStory::Track::Chase || Now == TTStory::Track::Escape ? 1.6f : 0.6f);
		const float Volume = Profile->MusicVolume * Mix[I] * Duck * static_cast<float>(TTStory::LoudnessOf(T)) * (T == TTStory::Track::City ? Elsewhere : 1.f);
		const bool bStill = T == TTStory::Track::City && StillCity && IsZombies();
		Set(Tracks[I], bStill ? 0.f : Volume);
		if (T == TTStory::Track::City)
		{
			Set(StillCity, bStill ? Volume : 0.f);
		}
	}
	Set(Ambience, IsZombies() ? 0.f : 0.45f * (1.f - VaultMix * 0.8f) * (bIndoors ? 0.4f : 1.f) * (Land.IsEmpty() ? 1.f : 0.4f));
	Set(VaultAir, Walls.IsEmpty() ? 0.5f * VaultMix : 0.f);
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
			AimAtHero(Player->GetActorLocation(), Player->GetActorRotation().Yaw + (PC->Menu.ShowsBack() ? 145.f : 0.f), 300.f);
		}
		else
		{
			const float Degrees = FMath::Fmod(205.f + TitleTime * 1.1f, 360.f);
			const float A = FMath::DegreesToRadians(Degrees);
			const int32 Near = FMath::FloorToInt32(Degrees);
			const FVector Eye(FMath::Cos(A) * TitleRadius, FMath::Sin(A) * TitleRadius,
				FMath::Lerp(TitleHeights[Near % 360], TitleHeights[(Near + 1) % 360], Degrees - Near));
			TitleCamera->SetActorLocationAndRotation(Eye, (FVector(0.f, 0.f, 3200.f) - Eye).Rotation());
			TitleCamera->GetCameraComponent()->SetFieldOfView(62.f);
			Focus(0.f, 0.f);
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
		UpdateRecords(RealSeconds);
	}
	HearMap(RealSeconds);
	UpdateMusic(RealSeconds);
	UpdatePicture();
}

void ATTStoryDirector::UpdatePicture()
{
	// With a fixed step (films, tests) the clock says nothing about the computer.
	if (Profile->Picture != TTPicture::Auto || !FApp::CanEverRender() || FApp::IsBenchmarking())
	{
		return;
	}
	static const bool bNoWindow = FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen"));
	const double Now = FPlatformTime::Seconds();
	// The first seconds after the start or a change load shaders and say nothing.
	if (PictureSince <= 0.0)
	{
		PictureSince = Now;
	}
	if (Now - PictureSince < 4.0 || (!bNoWindow && !FApp::HasFocus()))
	{
		BusyFrames.Reset();
		return;
	}
	// Only the work of the graphics card counts, not the waiting for the screen. A card that does not tell is judged by the whole frame.
	const double Card = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	BusyFrames.Add(static_cast<float>(Card > 0.0 ? Card : (FApp::GetCurrentTime() - FApp::GetLastTime() - FApp::GetIdleTime()) * 1000.0));
	if (Now - PictureSince < 7.0 || BusyFrames.Num() < 30)
	{
		return;
	}
	// The middle one: a single long frame does not count.
	BusyFrames.Sort();
	const float Busy = BusyFrames[BusyFrames.Num() / 2];
	BusyFrames.Reset();
	PictureWatch.Now = Profile->FoundPicture;
	const bool bChange = PictureWatch.Look(Busy, TTPicture::Budget(Profile->MaxFps));
	PictureSince = PictureWatch.SlowLooks > 0 ? Now - 4.0 : Now; // too slow: look again at once
	if (bChange)
	{
		UE_LOG(LogTimeTorch, Display, TEXT("Picture: %.1f ms on the graphics card with %s, now %s"), Busy, UTF8_TO_TCHAR(TTPicture::Qualities[Profile->FoundPicture].Name), UTF8_TO_TCHAR(TTPicture::Qualities[PictureWatch.Now].Name));
		Profile->FoundPicture = PictureWatch.Now;
		Profile->Save();
		ApplySettings();
	}
}
