#include "TTMenu.h"

#include "Kismet/KismetSystemLibrary.h"
#include "Misc/DateTime.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTMazeMission.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTStoryDirector.h"

namespace
{
	FString OnOff(bool b) { return b ? TEXT("ON") : TEXT("OFF"); }
	FString Percent(float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f)); }
	float StepValue(float V, int32 Dir, float Step, float Min, float Max)
	{
		return FMath::Clamp(FMath::RoundToFloat((V + Dir * Step) / Step) * Step, Min, Max);
	}
}

ATTStoryDirector* FTTMenu::Story() const
{
	const ATTGameMode* GM = ATTGameMode::Get(Owner);
	return GM ? GM->Story.Get() : nullptr;
}

UTTProfile* FTTMenu::Profile() const
{
	const ATTStoryDirector* S = Story();
	return S ? S->GetProfile() : nullptr;
}

void FTTMenu::Sound(const TCHAR* Name) const
{
	if (ATTEffects* FX = ATTEffects::Get(Owner))
	{
		FX->Play2D(Name, 0.5f);
	}
}

void FTTMenu::Open(ETTScreen New)
{
	if (!Profile())
	{
		return;
	}
	if (Screen == ETTScreen::None)
	{
		History.Reset();
		Owner->FlushPressedKeys();
		Pointer = ViewSize * 0.5;
		bPointerUsed = false;
	}
	else
	{
		History.Add(Screen);
	}
	Screen = New;
	Selected = 0;
	Note.Reset();
	// Before the first start the city lives on behind the menu; later the game waits.
	if (Story()->HasStarted())
	{
		Owner->SetPause(true);
	}
	Build();
}

void FTTMenu::Close()
{
	Screen = ETTScreen::None;
	Items.Reset();
	History.Reset();
	Owner->SetPause(false);
	Owner->FlushPressedKeys();
}

void FTTMenu::Back()
{
	if (Screen == ETTScreen::Age || Screen == ETTScreen::Title)
	{
		return;
	}
	if (Profile())
	{
		Profile()->Save();
	}
	if (!History.IsEmpty())
	{
		Screen = History.Pop();
	}
	else if (Screen == ETTScreen::Advice || !Story()->HasStarted())
	{
		Screen = ETTScreen::Title;
	}
	else
	{
		Close();
		return;
	}
	Selected = 0;
	Build();
}

void FTTMenu::Build()
{
	TArray<FBox2D> Rects;
	for (const FTTMenuItem& I : Items)
	{
		Rects.Add(I.Rect);
	}
	Items.Reset();
	UTTProfile* P = Profile();
	auto Button = [this](const TCHAR* Label, TFunction<void(int32)> Action)
	{
		FTTMenuItem& I = Items.AddDefaulted_GetRef();
		I.Label = Label;
		I.Act = MoveTemp(Action);
	};
	auto Value = [this](const TCHAR* Label, const FString& V, TFunction<void(int32)> Action)
	{
		FTTMenuItem& I = Items.AddDefaulted_GetRef();
		I.Label = Label;
		I.Value = V;
		I.Act = MoveTemp(Action);
		I.bAdjustable = true;
	};
	auto Level = [&Value, this, P]()
	{
		Value(DifficultyLabel(), UTF8_TO_TCHAR(TTStory::LevelFor(P->Level).Name), [this, P](int32 D)
		{
			P->Level = static_cast<uint8>((P->Level + (D < 0 ? TTStory::LevelCount - 1 : 1)) % TTStory::LevelCount);
			// On the title screen the crew is simply replaced. Later a run keeps its level to the end.
			if (!Story()->HasStarted() || Screen == ETTScreen::Title)
			{
				Story()->ApplyMode();
			}
		});
	};
	auto Go = [this](ETTScreen S) { return [this, S](int32) { Open(S); }; };
	auto Quit = [this](int32) { UKismetSystemLibrary::QuitGame(Owner, Owner, EQuitPreference::Quit, false); };

	switch (Screen)
	{
	case ETTScreen::Age:
		Value(TEXT("YEAR OF BIRTH"), (Year + TEXT("____")).Left(4), [this](int32 D) { ChangeYear(D); });
		Value(TEXT("REGION"), UTF8_TO_TCHAR(P->GetRegion().Name), [this, P](int32 D)
		{
			if (D == 0)
			{
				Move(1); // Enter goes on to CONTINUE, the arrows change the region
				return;
			}
			const std::vector<TTStory::Region>& R = TTStory::Regions();
			const int32 Count = static_cast<int32>(R.size());
			int32 K = 0;
			while (K < Count - 1 && &R[K] != &P->GetRegion())
			{
				++K;
			}
			K = (K + (D < 0 ? -1 : 1) + Count) % Count;
			// The European group is stored as one of its countries.
			P->Country = FString(R[K].Code) == TEXT("EU") ? FString(TEXT("FR")) : FString(R[K].Code);
		});
		Button(TEXT("CONTINUE"), [this](int32) { ConfirmAge(); });
		break;
	case ETTScreen::Advice:
		Button(TEXT("CONTINUE"), [this](int32) { Back(); });
		break;
	case ETTScreen::Title:
		Button(P->VaultsCleared > 0 ? TEXT("CONTINUE") : TEXT("START"), [this](int32)
		{
			Close();
			Story()->StartGame();
		});
		Level();
		Button(TEXT("HOW TO PLAY"), Go(ETTScreen::Controls));
		Button(TEXT("SETTINGS"), Go(ETTScreen::Settings));
		Button(TEXT("AGE AND CONTENT"), Go(ETTScreen::Ratings));
		Button(TEXT("CREDITS"), Go(ETTScreen::Credits));
		if (!P->bAskAge)
		{
			Button(TEXT("QUIT"), Quit);
		}
		break;
	case ETTScreen::Pause:
		Button(TEXT("RESUME"), [this](int32) { Close(); });
		Button(TEXT("RESTART THE VAULT"), [this](int32)
		{
			Close();
			if (ATTGameMode* GM = ATTGameMode::Get(Owner))
			{
				GM->RestartVault();
			}
		});
		if (Story()->IsTeaching())
		{
			Button(TEXT("SKIP THE TUTORIAL"), [this](int32) { Story()->SkipTutorial(); Close(); });
		}
		else
		{
			Button(TEXT("REPLAY THE TUTORIAL"), [this](int32) { Story()->RestartTutorial(); Close(); });
		}
		Button(TEXT("HOW TO PLAY"), Go(ETTScreen::Controls));
		Button(TEXT("SETTINGS"), Go(ETTScreen::Settings));
		Button(TEXT("AGE AND CONTENT"), Go(ETTScreen::Ratings));
		Button(TEXT("CREDITS"), Go(ETTScreen::Credits));
		if (!P->bAskAge)
		{
			Button(TEXT("QUIT"), Quit);
		}
		break;
	case ETTScreen::Settings:
		Value(TEXT("VOLUME"), Percent(P->Volume), [P](int32 D) { P->Volume = StepValue(P->Volume, D, 0.1f, 0.f, 1.f); });
		Value(TEXT("MUSIC"), Percent(P->MusicVolume), [P](int32 D) { P->MusicVolume = StepValue(P->MusicVolume, D, 0.1f, 0.f, 1.f); });
		Value(TEXT("LOOK SPEED"), Percent(P->LookSpeed), [P](int32 D) { P->LookSpeed = StepValue(P->LookSpeed, D, 0.1f, 0.2f, 3.f); });
		Value(TEXT("INVERT UP / DOWN"), OnOff(P->bInvertY), [P](int32) { P->bInvertY = !P->bInvertY; });
		Value(TEXT("TEXT SIZE"), Percent(P->TextScale), [P](int32 D) { P->TextScale = StepValue(P->TextScale, D, 0.25f, 1.f, 1.5f); });
		Value(TEXT("RADIO SUBTITLES"), OnOff(P->bSubtitles), [P](int32) { P->bSubtitles = !P->bSubtitles; });
		Value(TEXT("CALM EFFECTS"), OnOff(P->bCalmEffects), [P](int32) { P->bCalmEffects = !P->bCalmEffects; });
		Value(TEXT("FRAME LIMIT"), P->MaxFps > 0 ? FString::FromInt(P->MaxFps) : FString(TEXT("NONE")), [P](int32 D)
		{
			static const int32 Limits[] = {30, 60, 90, 120, 144, 0};
			int32 K = 0;
			while (K < 5 && Limits[K] != P->MaxFps)
			{
				++K;
			}
			P->MaxFps = Limits[(K + (D < 0 ? 5 : 1)) % 6];
		});
		Level();
		// Younger players always play in explorer mode, so there is nothing to choose.
		if (P->GetAudience() == TTStory::Audience::OldEnough)
		{
			Value(TEXT("EXPLORER MODE (NO WEAPONS)"), OnOff(P->bExplorer), [this, P](int32)
			{
				P->bExplorer = !P->bExplorer;
				Story()->ApplyMode();
			});
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Controls:
	case ETTScreen::Ratings:
	case ETTScreen::Credits:
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	default:
		break;
	}
	for (int32 K = 0; K < Items.Num() && K < Rects.Num(); ++K)
	{
		Items[K].Rect = Rects[K];
	}
	Selected = FMath::Clamp(Selected, 0, FMath::Max(0, Items.Num() - 1));
}

void FTTMenu::ChangeYear(int32 Step)
{
	if (Step == 0)
	{
		Move(1);
		return;
	}
	const int32 Now = FDateTime::Now().GetYear();
	// Starts at the current year, so the question does not suggest an answer.
	const int32 Current = Year.Len() == 4 ? FCString::Atoi(*Year) : Now + (Step < 0 ? 1 : 0);
	Year = FString::FromInt(FMath::Clamp(Current + Step, Now - 120, Now));
}

void FTTMenu::ConfirmAge()
{
	UTTProfile* P = Profile();
	const TTStory::Audience A = Year.Len() == 4
		? TTStory::AudienceFor(FCString::Atoi(*Year), FDateTime::Now().GetYear(), P->GetRegion()) : TTStory::Audience::Unknown;
	if (A == TTStory::Audience::Unknown)
	{
		Note = TEXT("Please enter the four digits of your year of birth.");
		Selected = 0;
		return;
	}
	Year.Reset();
	Note.Reset();
	P->SetAudience(A);
	P->Save();
	Story()->ApplyMode();
	History.Reset();
	Screen = ETTScreen::Advice;
	Selected = 0;
}

void FTTMenu::Move(int32 Step)
{
	if (Items.Num() > 0)
	{
		Selected = (Selected + Step + Items.Num()) % Items.Num();
		bPointerUsed = false;
		Sound(TEXT("S_UIMove"));
	}
}

void FTTMenu::Act(int32 Direction)
{
	if (!Items.IsValidIndex(Selected) || (Direction != 0 && !Items[Selected].bAdjustable))
	{
		return;
	}
	Sound(TEXT("S_UIPick"));
	// The action may rebuild the list, so nothing of the item is used afterwards.
	const TFunction<void(int32)> Action = Items[Selected].Act;
	const ETTScreen Before = Screen;
	const bool bToggle = Direction == 0 && Items[Selected].bAdjustable && Screen == ETTScreen::Settings;
	Action(bToggle ? 1 : Direction);
	if (IsOpen())
	{
		Build();
		if (Before == ETTScreen::Settings)
		{
			Story()->ApplySettings();
		}
	}
}

void FTTMenu::HandleKey(const FKey& Key, EInputEvent Event, float Amount)
{
	if (Key.IsAnalog())
	{
		if (Key == EKeys::MouseX || Key == EKeys::MouseY)
		{
			const double Delta = Amount * (Owner->MouseSensitivity / 0.12) * (ViewSize.Y / 1080.0) * 1.3;
			if (Delta == 0.0)
			{
				return;
			}
			if (Key == EKeys::MouseX)
			{
				Pointer.X = FMath::Clamp(Pointer.X + Delta, 0.0, ViewSize.X);
			}
			else
			{
				Pointer.Y = FMath::Clamp(Pointer.Y - Delta, 0.0, ViewSize.Y);
			}
			bPointerUsed = true;
			for (int32 K = 0; K < Items.Num(); ++K)
			{
				if (K != Selected && Items[K].Rect.bIsValid && Items[K].Rect.IsInside(Pointer))
				{
					Selected = K;
					Sound(TEXT("S_UIMove"));
				}
			}
		}
		else if (Key == EKeys::Gamepad_LeftY)
		{
			if (FMath::Abs(Amount) < 0.3f)
			{
				bStickReady = true;
			}
			else if (FMath::Abs(Amount) > 0.6f && bStickReady)
			{
				bStickReady = false;
				Move(Amount > 0.f ? -1 : 1);
			}
		}
		return;
	}
	if (Event != IE_Pressed && Event != IE_Repeat)
	{
		return;
	}
	if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up)
	{
		Move(-1);
	}
	else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Tab || Key == EKeys::Gamepad_DPad_Down)
	{
		Move(1);
	}
	else if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::MouseScrollDown)
	{
		Act(-1);
	}
	else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::MouseScrollUp)
	{
		Act(1);
	}
	else if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder)
	{
		if (Screen == ETTScreen::Age && Selected == 0)
		{
			Act(Key == EKeys::Gamepad_LeftShoulder ? -10 : 10);
		}
	}
	else if (Event == IE_Repeat)
	{
		return;
	}
	else if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		Act(0);
	}
	else if (Key == EKeys::LeftMouseButton)
	{
		const FTTMenuItem* I = Items.IsValidIndex(Selected) ? &Items[Selected] : nullptr;
		if (I && I->Rect.bIsValid && I->Rect.IsInside(Pointer))
		{
			// A value has an arrow on each side.
			const double Middle = I->Rect.Min.X + I->Rect.GetSize().X * 0.75;
			Act(I->bAdjustable ? (Pointer.X < Middle ? -1 : 1) : 0);
		}
	}
	else if (Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		Back();
	}
	else if (Screen == ETTScreen::Age)
	{
		static const FKey Digits[10] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
			EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
		static const FKey Pad[10] = {EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
			EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine};
		for (int32 K = 0; K < 10; ++K)
		{
			if (Key == Digits[K] || Key == Pad[K])
			{
				Year = (Year.Len() >= 4 ? FString() : Year) + FString::FromInt(K);
				Selected = 0;
			}
		}
		if (Key == EKeys::BackSpace)
		{
			Year.LeftChopInline(1);
			Selected = 0;
		}
		Build();
	}
}
