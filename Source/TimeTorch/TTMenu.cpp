#include "TTMenu.h"

#include "Components/AudioComponent.h"

#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "TTEffects.h"
#include "TTErrands.h"
#include "TTTale.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTHUD.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTRoyale.h"
#include "TTShareLogic.h"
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
	HushTape();
	LeaveWardrobe();
	Profile()->Worn = Profile()->Look;
	Screen = New;
	Selected = New == ETTScreen::Maps ? TTMap::Chosen() : 0;
	if (Screen == ETTScreen::Things)
	{
		Story()->Note(&TTLesson::Deeds::Dressed);
	}
	else if (Screen == ETTScreen::Bag)
	{
		Story()->Note(&TTLesson::Deeds::Packed);
		Sound(TEXT("S_Bag"));
	}
	bSure = false;
	Note.Reset();
	if (Screen == ETTScreen::Photo)
	{
		Photo.Turn = 0;
	}
	bNewName = true;
	// Before the first start the city lives on behind the menu; later the game waits.
	if (Story()->HasStarted())
	{
		Owner->SetPause(true);
	}
	Build();
}

bool FTTMenu::HasTwoHalves() const
{
	return (Screen == ETTScreen::Things || Screen == ETTScreen::Bag) && Story() && Story()->CanChange() && !History.Contains(ETTScreen::Wardrobe);
}

void FTTMenu::Switch()
{
	const TArray<ETTScreen> Before = History;
	Open(Screen == ETTScreen::Bag ? ETTScreen::Things : ETTScreen::Bag);
	History = Before; // back leads to where the window was opened
	Build();
}

void FTTMenu::Chosen()
{
	if (Screen == ETTScreen::Bag)
	{
		Note.Reset(); // it was about the last one
	}
	Sound(TEXT("S_UIMove"));
	Frame();
}

bool FTTMenu::MayTakePhoto() const
{
	return Story() && Story()->CanChange() && !Profile()->bAskAge;
}

void FTTMenu::LeaveWardrobe()
{
	Tried = -2;
	if ((Screen == ETTScreen::Wardrobe || Screen == ETTScreen::Things || Screen == ETTScreen::Shop) && Profile())
	{
		Profile()->CheckLook(Profile()->Worn);
		Profile()->Worn = Profile()->Look;
		Story()->ApplyHero();
	}
}

void FTTMenu::TryOn()
{
	const int32 Now = Items.IsValidIndex(Selected) ? Items[Selected].Thing : INDEX_NONE;
	if (Now == Tried)
	{
		return;
	}
	Tried = Now;
	UTTProfile* P = Profile();
	P->Look = P->Worn;
	if (Now != INDEX_NONE)
	{
		const TTWardrobe::Place Where = TTWardrobe::PlaceOf(Now);
		P->Look[Where.Slot] = static_cast<uint8>(Where.Choice);
	}
	Story()->ApplyHero();
}

bool FTTMenu::ShowsBack() const
{
	if (Screen == ETTScreen::Shop)
	{
		return Items.IsValidIndex(Selected) && Items[Selected].Thing >= 0 && TTWardrobe::PlaceOf(Items[Selected].Thing).Slot == TTWardrobe::Back;
	}
	return Screen == ETTScreen::Things && Items.IsValidIndex(Selected) && Items[Selected].Slot == TTWardrobe::Back;
}

FString FTTMenu::RuleOf(int32 Map) const
{
	const TTRule::Rule& R = TTRule::At(Map);
	const FString Words = UTF8_TO_TCHAR(Profile()->IsExplorer() ? R.Plain : R.Text);
	return Words.IsEmpty() || Map == 0 ? FString() : FString(UTF8_TO_TCHAR(R.Name)) + TEXT(": ") + Words;
}

FString FTTMenu::HowToEarn(const FString& Label, bool& bOpen) const
{
	bOpen = true;
	const UTTProfile* P = Profile();
	for (int32 S = 0; P && S < TTWardrobe::SlotCount; ++S)
	{
		if (Label == UTF8_TO_TCHAR(TTWardrobe::SlotName(S)))
		{
			const TTWardrobe::Choice& C = TTWardrobe::Choices(S)[P->GetLook(S)];
			bOpen = TTWardrobe::IsOpen(C, P->GetProgress());
			return UTF8_TO_TCHAR(TTWardrobe::HowTo(C).c_str());
		}
	}
	return FString();
}

/** Behind the title the picture changes at once. In a running game the new mode counts when the menu closes: who only looks through the modes loses nothing. */
void FTTMenu::ShowMode()
{
	if (!Story()->HasStarted())
	{
		Story()->ApplyMode();
	}
}

void FTTMenu::Learn(TTLesson::Chapter Which)
{
	UTTProfile* P = Profile();
	const TTLesson::Mode Now = P->IsExplorer() ? TTLesson::Mode::Explorer : P->IsZombies() ? TTLesson::Mode::Zombies : P->IsRoyale() ? TTLesson::Mode::Royale : TTLesson::Mode::Heist;
	const TTLesson::Mode Mode = TTLesson::ModeFor(Which, Now);
	if (Mode != Now)
	{
		P->bZombies = Mode == TTLesson::Mode::Zombies;
		P->bRoyale = Mode == TTLesson::Mode::Royale;
	}
	if (TTMap::Chosen() != 0)
	{
		P->NextPart = static_cast<int32>(Which);
		P->Save();
		P->Travel(Owner, 0);
		return;
	}
	if (Mode != Now)
	{
		ShowMode();
	}
	Close(); // in a game this changes the mode
	Story()->StartGame();
	Story()->BeginPart(Which, true);
	if (ATTGameMode* GM = ATTGameMode::Get(Owner))
	{
		GM->ShowMessage(FString(TEXT("TUTORIAL: ")) + UTF8_TO_TCHAR(TTLesson::TextFor(Which).Title), 3.f);
	}
}

FString FTTMenu::SceneName(int32 Number)
{
	const int32 Act = Number / TTTale::Scenes, Scene = Number % TTTale::Scenes;
	return FString::Printf(TEXT("%d.%d  %s"), Act + 1, Scene + 1, UTF8_TO_TCHAR(TTTale::SceneOf(Act, Scene).Title));
}

FString FTTMenu::StarOf(int32 Number) const
{
	// The time depends on the city: it is told when the scene begins.
	const TTTale::Extra E = TTTale::ExtraOf(Number / TTTale::Scenes, Number % TTTale::Scenes, Profile()->IsExplorer());
	return E == TTTale::Extra::Quick ? FString(TEXT("BE QUICK")) : FString(UTF8_TO_TCHAR(TTTale::TextOf(E, 0.0).c_str()));
}

void FTTMenu::HearTape(int32 Number)
{
	Hear(TEXT("VO_") + FString(UTF8_TO_TCHAR(TTTale::TapeOf(Number).Id)));
}

void FTTMenu::Hear(const FString& Recording)
{
	HushTape();
	Story()->HushRadio();
	if (USoundBase* Sound = ATTEffects::Sound(*Recording))
	{
		if (UAudioComponent* Voice = UGameplayStatics::CreateSound2D(Owner, Sound))
		{
			Voice->bIsUISound = true; // is heard while the game waits
			Voice->Play();
			TapeVoice = Voice;
		}
	}
}

void FTTMenu::HushTape()
{
	if (TapeVoice.IsValid())
	{
		TapeVoice->Stop();
	}
	TapeVoice.Reset();
}

void FTTMenu::PlayTale(int32 Number)
{
	UTTProfile* P = Profile();
	P->bZombies = P->bRoyale = false;
	P->TaleScene = TTTale::CheckedScene(Number);
	P->Save();
	if (const int32 Map = TTTale::ActOf(Number / TTTale::Scenes).Map; TTMap::Chosen() != Map)
	{
		Note = FString::Printf(TEXT("On the way to %s ..."), UTF8_TO_TCHAR(TTMap::At(Map).Name));
		P->NextScene = P->TaleScene;
		P->Travel(Owner, Map);
		return;
	}
	Close();
	ATTGameMode::Get(Owner)->Tale->Play(P->TaleScene);
}

void FTTMenu::ChooseMap(int32 Map)
{
	UTTProfile* P = Profile();
	P->Map = Map;
	P->Save();
	if (Map == TTMap::Chosen())
	{
		Back();
		return;
	}
	Note = FString::Printf(TEXT("On the way to %s ..."), UTF8_TO_TCHAR(TTMap::At(Map).Name));
	P->Travel(Owner, Map);
}

void FTTMenu::Close()
{
	HushTape();
	LeaveWardrobe();
	if (Profile())
	{
		Profile()->Save();
	}
	Screen = ETTScreen::None;
	Items.Reset();
	History.Reset();
	Frame();
	if (Story())
	{
		Story()->ApplyModeIfChanged();
	}
	Owner->SetPause(false);
	Owner->FlushPressedKeys();
}

void FTTMenu::Back()
{
	if (Screen == ETTScreen::Age || Screen == ETTScreen::Title || (Screen == ETTScreen::Act && History.IsEmpty()))
	{
		return;
	}
	bSure = false;
	HushTape();
	LeaveWardrobe();
	if (Screen == ETTScreen::Hero)
	{
		Profile()->SetHeroName(Profile()->HeroName);
		Profile()->bHeroChosen = true;
	}
	if (Profile())
	{
		Profile()->Save();
	}
	if (Screen == ETTScreen::Advice && !Profile()->bHeroChosen)
	{
		Screen = ETTScreen::Hero;
		bNewName = true;
	}
	else if (!History.IsEmpty())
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
	// Younger players always play in explorer mode.
	auto Mode = [&Value, this, P]()
	{
		if (P->GetAudience() == TTStory::Audience::OldEnough && !P->bExplorer)
		{
			Value(ModeLabel(), P->bRoyale ? TEXT("BATTLE ROYALE") : P->bZombies ? TEXT("ZOMBIES") : TEXT("HEIST"), [this, P](int32 D)
			{
				const int32 Next = ((P->bRoyale ? 2 : P->bZombies ? 1 : 0) + (D < 0 ? 2 : 1)) % 3;
				P->bZombies = Next == 1;
				P->bRoyale = Next == 2;
				ShowMode();
			});
			if (P->bRoyale)
			{
				Value(CrowdLabel(), FString::FromInt(P->RoyaleCrowd), [P](int32 D)
				{
					P->RoyaleCrowd = TTRoyale::NextCrowd(P->RoyaleCrowd, D);
				});
			}
		}
	};
	auto Go = [this](ETTScreen S) { return [this, S](int32) { Open(S); }; };
	auto Maps = [&Button, &Go, this]()
	{
		Button(MapLabel(), Go(ETTScreen::Maps));
		Items.Last().Value = UTF8_TO_TCHAR(TTMap::Now().Name);
	};
	auto Quit = [this, P](int32) { P->Save(); UKismetSystemLibrary::QuitGame(Owner, Owner, EQuitPreference::Quit, false); };

	switch (Screen)
	{
	case ETTScreen::Shop:
		if (ATTFolk* Folk = ATTFolk::Get(Owner))
		{
			for (const TTFolk::Offer& O : Folk->GetOffers())
			{
				FTTMenuItem& I = Items.AddDefaulted_GetRef();
				const FString Why = Folk->Reason(O);
				I.Label = ATTFolk::NameOf(O);
				I.Price = FString::Printf(TEXT("$%d"), O.Price);
				I.bOfUse = Why.IsEmpty();
				I.About = I.bOfUse ? Folk->AboutOf(O) : Why;
				I.Thing = O.What == TTFolk::Ware::Clothes ? O.Which : INDEX_NONE;
				I.Act = [this, Folk, P, O](int32)
				{
					FString Answer;
					if (Folk->Buy(O, Answer) && O.What == TTFolk::Ware::Clothes)
					{
						P->Worn = P->Look;
						Tried = -2;
					}
					Note = Answer;
				};
			}
		}
		if (ATTFolk* Folk = ATTFolk::Get(Owner); Folk && Folk->GetSeller())
		{
			Button(*Folk->GetWord(), [this, Folk](int32) { Folk->HaveWord(); Note.Reset(); Build(); });
		}
		Button(TEXT("LEAVE"), [this](int32) { Back(); });
		break;
	case ETTScreen::Photo:
	{
		auto Next = [this](int32 Step) { Photo.Pose = TTPhoto::NextPose(Photo.Pose, Step, Photo.View, Story()->IsExplorer(), Story()->IsRoyale()); };
		Next(0);
		Button(TEXT("TAKE THE PHOTO"), [this](int32) { TakePhoto(); });
		Value(TEXT("VIEW"), UTF8_TO_TCHAR(TTPhoto::ViewNames[Photo.View]), [this](int32 D) { Photo.View = (Photo.View + (D < 0 ? TTPhoto::ViewCount - 1 : 1)) % TTPhoto::ViewCount; });
		Value(TEXT("POSE"), UTF8_TO_TCHAR(TTPhoto::Poses[Photo.Pose].Name), [Next](int32 D) { Next(D < 0 ? -1 : 1); });
		Value(TEXT("TURN"), FString::Printf(TEXT("%d\u00B0"), Photo.Turn * 360 / TTPhoto::Turns), [this](int32 D) { Photo.Turn = (Photo.Turn + (D < 0 ? TTPhoto::Turns - 1 : 1)) % TTPhoto::Turns; });
		Value(TEXT("STAMP"), OnOff(Photo.bStamp), [this](int32) { Photo.bStamp = !Photo.bStamp; });
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	}
	case ETTScreen::Shot:
		AddPosts(TTPhoto::Words(Story()->GetMoment()));
		Button(TEXT("OPEN THE FOLDER"), [this](int32)
		{
			if (!Profile()->bTemporary)
			{
				FPlatformProcess::ExploreFolder(*Folder());
			}
			Note = TEXT("The folder with your pictures is open.");
		});
		Button(TEXT("TAKE ANOTHER ONE"), [this](int32) { Back(); });
		Button(TEXT("DONE"), [this](int32) { Back(); Back(); });
		break;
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
	case ETTScreen::Hero:
		// Enter goes on to the next line, the arrows change it.
		Value(TEXT("CHARACTER"), P->bMan ? TEXT("MAN") : TEXT("WOMAN"), [this, P](int32 D)
		{
			if (D == 0)
			{
				Move(1);
				return;
			}
			P->bMan = !P->bMan;
			Story()->ApplyHero();
		});
		Value(TEXT("NAME"), P->HeroName + (Selected == 1 ? TEXT("_") : TEXT("")), [this, P](int32 D)
		{
			if (D == 0)
			{
				Move(1);
				return;
			}
			int32 K = 0;
			while (K < TTHero::NameCount && P->HeroName != TTHero::Names[K])
			{
				++K;
			}
			P->HeroName = TTHero::Names[K == TTHero::NameCount ? 0 : (K + (D < 0 ? TTHero::NameCount - 1 : 1)) % TTHero::NameCount];
			bNewName = true;
		});
		Value(TEXT("LETTERS"), bKorean ? TEXT("\uD55C\uAE00") : TEXT("ABC"), [this](int32 D)
		{
			if (D == 0)
			{
				Move(1);
				return;
			}
			bKorean = !bKorean;
		});
		Button(WardrobeLabel(), Go(ETTScreen::Wardrobe));
		Button(TEXT("CONTINUE"), [this](int32) { Back(); });
		break;
	case ETTScreen::Things:
		for (const int32 S : TTWardrobe::ThingSlots())
		{
			for (int32 K = 0; K < TTWardrobe::CountOf(S); ++K)
			{
				const TTWardrobe::Choice& C = TTWardrobe::Choices(S)[K];
				if (C.What != TTWardrobe::Need::Found)
				{
					continue;
				}
				FTTMenuItem& I = Items.AddDefaulted_GetRef();
				I.Label = UTF8_TO_TCHAR(C.Name);
				I.Slot = S;
				I.Choice = K;
				I.bOwned = TTWardrobe::IsOpen(C, P->GetProgress());
				I.bWorn = P->GetLook(S) == K;
				I.Act = [this, P, S, K, bOwned = I.bOwned](int32)
				{
					// What is only tried on gives way to the player's own thing again.
					const int32 Own = P->Worn.IsValidIndex(S) ? P->Worn[S] : 0;
					Story()->Wear(S, !bOwned && P->GetLook(S) == K ? Own : TTWardrobe::Toggled(P->GetLook(S), K));
					if (bOwned && P->Worn.IsValidIndex(S))
					{
						P->Worn[S] = P->Look[S];
					}
				};
			}
		}
		Button(TEXT("TAKE EVERYTHING OFF"), [this, P](int32)
		{
			for (const int32 S : TTWardrobe::ThingSlots())
			{
				// What is only tried on goes away as well, but an earned cap below it stays.
				const int32 Own = P->Worn.IsValidIndex(S) ? P->Worn[S] : 0;
				const bool bThing = TTWardrobe::Choices(S)[Own].What == TTWardrobe::Need::Found;
				Story()->Wear(S, bThing ? 0 : Own);
				if (bThing)
				{
					P->Worn[S] = 0;
				}
			}
		});
		if (HasTwoHalves())
		{
			Button(BagLabel(), [this](int32) { Switch(); });
		}
		if (!History.Contains(ETTScreen::Wardrobe))
		{
			Button(WardrobeLabel(), Go(ETTScreen::Wardrobe));
		}
		Button(TEXT("DONE"), [this](int32) { Back(); });
		break;
	case ETTScreen::Bag:
		if (ATTGameMode* GM = ATTGameMode::Get(Owner))
		{
			const FTTBag& Bag = GM->Bag;
			for (int32 K = 0; K < TTBag::Goods; ++K)
			{
				const TTBag::Good G = static_cast<TTBag::Good>(K);
				if (!Bag.IsOffered(G))
				{
					continue;
				}
				const FString Why = Bag.Reason(G);
				FTTMenuItem& I = Items.AddDefaulted_GetRef();
				I.Label = UTF8_TO_TCHAR(TTBag::SpecOf(G).Name);
				I.Slot = BagRow + (K < TTBag::Healing ? 0 : 1);
				I.Choice = K;
				I.bOwned = Bag.Count(G) > 0;
				I.Price = FString::Printf(TEXT("%d / %d"), Bag.Count(G), FMath::Max(Bag.Count(G), Bag.GetRoom()));
				I.About = FString(UTF8_TO_TCHAR(TTBag::SpecOf(G).About)) + (Why.IsEmpty() ? FString() : TEXT(" ") + Why);
				I.bOfUse = Why.IsEmpty();
				I.Act = [this, GM, G, Name = I.Label](int32)
				{
					const FString No = GM->Bag.Reason(G);
					Note = GM->Bag.Use(G) ? Name + TEXT(": used. ") + UTF8_TO_TCHAR(TTBag::SpecOf(G).About) : No;
				};
			}
			ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
			for (int32 K = 0; K < TTWeapons::PlayerWeaponCount && Player && !Story()->IsExplorer(); ++K)
			{
				const TTWeapons::Weapon Gun = static_cast<TTWeapons::Weapon>(K);
				const TTWeapons::Ammo& Rounds = Player->GetAmmo(Gun);
				FTTMenuItem& I = Items.AddDefaulted_GetRef();
				I.Label = UTF8_TO_TCHAR(TTWeapons::Spec(Gun).Name);
				I.Slot = BagRow + 2;
				I.Choice = K;
				I.bOwned = Player->OwnsWeapon(Gun);
				I.bWorn = Player->GetCurrentWeapon() == Gun;
				I.Price = !I.bOwned ? FString(TEXT("not found")) : Rounds.Reserve < 0 ? FString::Printf(TEXT("%d / unlimited"), Rounds.Mag) : FString::Printf(TEXT("%d / %d"), Rounds.Mag, Rounds.Reserve);
				I.About = !I.bOwned ? TEXT("Not found yet.") : I.bWorn ? TEXT("In your hand.") : FString();
				I.bOfUse = I.bOwned;
				I.Act = [this, Player, Gun, bOwned = I.bOwned, Name = I.Label](int32)
				{
					if (bOwned)
					{
						Player->SelectWeapon(Gun);
					}
					Note = bOwned ? Name + TEXT(": in your hand.") : TEXT("Not found yet.");
				};
			}
		}
		Button(TEXT("CLOTHES"), [this](int32) { Switch(); });
		Button(TEXT("DONE"), [this](int32) { Back(); });
		break;
	case ETTScreen::Wardrobe:
		for (int32 S = 0; S < TTWardrobe::SlotCount; ++S)
		{
			if ((TTWardrobe::IsThing(S) && S != TTWardrobe::Cap) || (S == TTWardrobe::Gun && Story()->IsExplorer()))
			{
				continue; // things have a window of their own, and there are no weapons in this mode
			}
			const TTWardrobe::Choice& C = TTWardrobe::Choices(S)[P->GetLook(S)];
			const bool bOpen = TTWardrobe::IsOpen(C, P->GetProgress());
			Value(UTF8_TO_TCHAR(TTWardrobe::SlotName(S)), FString(UTF8_TO_TCHAR(C.Name)) + (bOpen ? TEXT("") : TEXT("  (LOCKED)")), [this, P, S](int32 D)
			{
				P->Look[S] = static_cast<uint8>(TTWardrobe::Next(S, P->GetLook(S), D, Story()->IsExplorer()));
				Story()->ApplyHero();
			});
		}
		if (!History.Contains(ETTScreen::Things))
		{
			Button(ThingsLabel(), Go(ETTScreen::Things));
		}
		Button(TEXT("DONE"), [this](int32) { Back(); });
		break;
	case ETTScreen::Title:
		Button(TaleLabel(), Go(ETTScreen::Tale));
		Button(P->IsRoyale() ? TEXT("START THE MATCH") : P->VaultsCleared > 0 ? TEXT("CONTINUE") : TEXT("START"), [this](int32)
		{
			Close();
			Story()->StartGame();
		});
		if (P->GetAudience() == TTStory::Audience::OldEnough && P->bExplorer)
		{
			Button(FullGameLabel(), [this, P](int32)
			{
				P->bExplorer = false;
				ShowMode();
			});
		}
		Mode();
		Level();
		Maps();
		Button(TEXT("YOUR CHARACTER"), Go(ETTScreen::Hero));
		Button(TutorialLabel(), Go(ETTScreen::Tutorial));
		Button(RecordsLabel(), Go(ETTScreen::Records));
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
		if (MayTakePhoto())
		{
			Button(PhotoLabel(), Go(ETTScreen::Photo));
		}
		if (Story()->GetShareable())
		{
			Button(TEXT("SHARE THE LAST RESULT"), Go(ETTScreen::Share));
		}
		if (ATTTale* Tale = ATTTale::Get(Owner); Tale && Tale->IsOn())
		{
			if (Tale->IsVault())
			{
				Button(TEXT("RESTART THE VAULT"), [this](int32) { Close(); ATTGameMode::Get(Owner)->RestartVault(); });
			}
			else
			{
				Button(TEXT("BEGIN THIS SCENE AGAIN"), [this, Tale](int32) { Close(); Tale->Again(); });
			}
			Button(TEXT("LEAVE THE STORY"), [this, P](int32) { P->Travel(Owner, P->Map); });
		}
		else if (P->IsRoyale())
		{
			Button(TEXT("START A NEW MATCH"), [this](int32)
			{
				Close();
				if (const ATTGameMode* GM = ATTGameMode::Get(Owner); GM && GM->Royale)
				{
					GM->Royale->Restart();
				}
			});
		}
		else
		{
			Button(TEXT("RESTART THE VAULT"), [this](int32)
			{
				Close();
				if (ATTGameMode* GM = ATTGameMode::Get(Owner))
				{
					GM->RestartVault();
				}
			});
		}
		if (Story()->IsTeaching() || Story()->GetPart() != TTLesson::Chapter::Count)
		{
			Button(TEXT("SKIP THE TUTORIAL"), [this](int32) { Story()->SkipTutorial(); Close(); });
		}
		else if (!Story()->IsTale())
		{
			Button(TutorialLabel(), Go(ETTScreen::Tutorial));
		}
		if (!Story()->IsTale())
		{
			Maps();
		}
		Button(TEXT("YOUR CHARACTER"), Go(ETTScreen::Hero));
		if (Story()->CanChange())
		{
			Button(BagLabel(), Go(ETTScreen::Bag));
			Button(ThingsLabel(), Go(ETTScreen::Things));
		}
		Button(RecordsLabel(), Go(ETTScreen::Records));
		Button(TEXT("HOW TO PLAY"), Go(ETTScreen::Controls));
		Button(TEXT("SETTINGS"), Go(ETTScreen::Settings));
		Button(TEXT("AGE AND CONTENT"), Go(ETTScreen::Ratings));
		Button(TEXT("CREDITS"), Go(ETTScreen::Credits));
		if (!P->bAskAge)
		{
			Button(TEXT("QUIT"), Quit);
		}
		break;
	case ETTScreen::Match:
		Button(TEXT("PLAY AGAIN"), [this](int32) { Close(); });
		if (Story()->GetShareable())
		{
			Button(TEXT("SHARE YOUR RESULT"), Go(ETTScreen::Share));
		}
		if (const FTTResult* R = Story()->GetLast(); R && R->bRoyale && R->Place == 1 && MayTakePhoto())
		{
			Button(PhotoLabel(), Go(ETTScreen::Photo));
		}
		Mode();
		Level();
		Maps();
		Button(TEXT("SETTINGS"), Go(ETTScreen::Settings));
		if (!P->bAskAge)
		{
			Button(TEXT("QUIT"), Quit);
		}
		break;
	case ETTScreen::Share:
		if (const FTTResult* R = Story()->GetShareable())
		{
			AddPosts(R->ShareWords());
			Button(TEXT("SAVE THE PICTURE"), [this](int32) { SavePicture(); });
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Settings:
		Value(TEXT("VOLUME"), Percent(P->Volume), [P](int32 D) { P->Volume = StepValue(P->Volume, D, 0.1f, 0.f, 1.f); });
		Value(TEXT("MUSIC"), Percent(P->MusicVolume), [P](int32 D) { P->MusicVolume = StepValue(P->MusicVolume, D, 0.1f, 0.f, 1.f); });
		Value(TEXT("LOOK SPEED"), Percent(P->LookSpeed), [P](int32 D) { P->LookSpeed = StepValue(P->LookSpeed, D, 0.1f, 0.2f, 3.f); });
		Value(TEXT("INVERT UP / DOWN"), OnOff(P->bInvertY), [P](int32) { P->bInvertY = !P->bInvertY; });
		Button(KeysLabel(), Go(ETTScreen::Keys));
		Value(TEXT("TEXT SIZE"), Percent(P->TextScale), [P](int32 D) { P->TextScale = StepValue(P->TextScale, D, 0.25f, 1.f, 1.5f); });
		Value(TEXT("RADIO SUBTITLES"), OnOff(P->bSubtitles), [P](int32) { P->bSubtitles = !P->bSubtitles; });
		{
			static const TCHAR* Sights[UTTProfile::Sights] = {TEXT("NORMAL"), TEXT("GREEN-WEAK"), TEXT("RED-WEAK"), TEXT("BLUE-WEAK")};
			Value(ColorLabel(), Sights[P->ColorSight], [P](int32 D) { P->ColorSight = static_cast<uint8>((P->ColorSight + (D < 0 ? UTTProfile::Sights - 1 : 1)) % UTTProfile::Sights); });
		}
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
		Value(TEXT("PICTURE"), P->Picture == TTPicture::Auto ? FString::Printf(TEXT("AUTO (%s)"), UTF8_TO_TCHAR(TTPicture::Qualities[P->GetPicture()].Name)) : FString(UTF8_TO_TCHAR(TTPicture::Qualities[P->Picture].Name)), [P](int32 D)
		{
			P->Picture = (P->Picture + (D < 0 ? TTPicture::Auto : 1)) % (TTPicture::Auto + 1);
		});
		Mode();
		Level();
		// Younger players always play in explorer mode, so there is nothing to choose.
		if (P->GetAudience() == TTStory::Audience::OldEnough)
		{
			Value(TEXT("EXPLORER MODE (NO WEAPONS)"), OnOff(P->bExplorer), [this, P](int32)
			{
				P->bExplorer = !P->bExplorer;
				ShowMode();
			});
		}
		// Also the way to answer the first question again.
		if (!P->bAskAge)
		{
			Button(bSure ? SureLabel() : DeleteLabel(), [this](int32)
			{
				if (!bSure)
				{
					bSure = true;
				}
				else if (ATTGameMode* GM = ATTGameMode::Get(Owner))
				{
					GM->AskAgain(true);
				}
			});
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Maps:
		for (int32 K = 0; K < TTMap::Count; ++K)
		{
			FTTMenuItem& I = Items.AddDefaulted_GetRef();
			I.Label = UTF8_TO_TCHAR(TTMap::At(K).Name);
			I.About = UTF8_TO_TCHAR(TTMap::At(K).Note);
			I.Rule = RuleOf(K);
			I.Slot = MapRow + K / MapsPerRow;
			I.Choice = K;
			I.bOwned = true;
			I.bWorn = K == TTMap::Chosen();
			I.Act = [this, K](int32) { ChooseMap(K); };
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Tutorial:
		for (int32 K = 0; K < TTLesson::Chapters; ++K)
		{
			const TTLesson::Chapter C = static_cast<TTLesson::Chapter>(K);
			if (!TTLesson::IsOffered(C, P->IsExplorer()))
			{
				continue;
			}
			const bool bDone = C == TTLesson::Chapter::Heist ? P->bTutorialDone : TTLesson::IsFinished(P->Lessons, C);
			Button(UTF8_TO_TCHAR(TTLesson::TextFor(C).Title), [this, C](int32) { Learn(C); });
			Items.Last().Price = bDone ? TEXT("DONE") : TEXT("");
			Items.Last().About = UTF8_TO_TCHAR(TTLesson::TextFor(C).About);
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Tale:
		if (P->TaleScene > 0)
		{
			Button(*(FString(TEXT("CONTINUE: ")) + SceneName(P->TaleScene)), [this, P](int32) { PlayTale(P->TaleScene); });
		}
		for (int32 A = 0; A < TTTale::Acts; ++A)
		{
			const TTTale::Act& Is = TTTale::ActOf(A);
			Button(*FString::Printf(TEXT("ACT %s: %s"), UTF8_TO_TCHAR(TTTale::NumeralOf(A)), UTF8_TO_TCHAR(Is.Name)), [this, A](int32) { ActShown = A; Open(ETTScreen::Scenes); });
			FString Tier = UTF8_TO_TCHAR(TTStory::LevelFor(TTTale::LevelOfAct(A)).Name);
			Tier.LeftChopInline(2); // without the number of the level
			Items.Last().About = FString::Printf(TEXT("%s, %s. %s"), *Tier, UTF8_TO_TCHAR(TTMap::At(Is.Map).Name), UTF8_TO_TCHAR(Is.About));
			Items.Last().Price = P->TaleDone >> A & 1 ? TEXT("DONE") : TEXT("");
		}
		if (P->TaleSeen)
		{
			Button(FileLabel(), Go(ETTScreen::File));
			Items.Last().About = TEXT("Whom you have met, what you said, and what was found.");
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Scenes:
		for (int32 K = 0; K < TTTale::Scenes; ++K)
		{
			const int32 N = ActShown * TTTale::Scenes + K;
			const bool bOpen = K == 0 || (P->TaleSeen >> N & 1);
			const TTTale::Scene& Is = TTTale::SceneOf(ActShown, K);
			Button(bOpen ? *SceneName(N) : *FString::Printf(TEXT("%d.%d  . . ."), ActShown + 1, K + 1), [this, N, bOpen](int32) { if (bOpen) { PlayTale(N); } });
			Items.Last().Star = P->GetTally(TTFeat::Count::Stars) >> N & 1;
			Items.Last().bOfUse = bOpen;
			Items.Last().About = bOpen ? FString(UTF8_TO_TCHAR(TTTale::TaskFor(Is, P->IsExplorer()))) + TEXT("\nFOR THE STAR: ") + StarOf(N) : FString(TEXT("You have not come as far as this."));
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::File:
		for (int32 K = 0; K < TTTale::Tapes; ++K)
		{
			if (P->GetTally(TTFeat::Count::Tapes) >> K & 1)
			{
				Button(*FString::Printf(TEXT("TAPE %d: %s"), K + 1, UTF8_TO_TCHAR(TTTale::TapeOf(K).Title)), [this, K](int32) { HearTape(K); });
				Items.Last().About = UTF8_TO_TCHAR(TTTale::TapeOf(K).Text);
			}
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Act:
		if (const ATTTale* Tale = ATTTale::Get(Owner))
		{
			const int32 A = Tale->GetAct();
			if (A + 1 < TTTale::Acts)
			{
				Button(*FString::Printf(TEXT("GO ON WITH ACT %s"), UTF8_TO_TCHAR(TTTale::NumeralOf(A + 1))), [this, A](int32) { PlayTale((A + 1) * TTTale::Scenes); });
			}
			Button(AgainLabel(), [this, A](int32) { ActShown = A; Open(ETTScreen::Scenes); });
			Button(FileLabel(), Go(ETTScreen::File));
			if (Story()->GetShareable())
			{
				Button(TEXT("SHARE YOUR RESULT"), Go(ETTScreen::Share));
			}
			if (A + 1 == TTTale::Acts)
			{
				Button(TEXT("CREDITS"), Go(ETTScreen::Credits));
			}
			Button(TEXT("BACK TO THE TITLE"), [this, P](int32) { P->Travel(Owner, P->Map); });
		}
		break;
	case ETTScreen::Keys:
		for (int32 K = 0; K < TTKey::Actions; ++K)
		{
			const TTKey::Words& W = TTKey::Of(static_cast<TTKey::Action>(K));
			if (W.bWeapons && P->IsExplorer())
			{
				continue;
			}
			Button(UTF8_TO_TCHAR(W.Title), [this, K](int32)
			{
				WaitFor = K;
				Note = TEXT("Press the new key. Esc: leave it as it is.");
				Build();
			});
			Items.Last().Value = WaitFor == K ? FString(TEXT("...")) : FString(UTF8_TO_TCHAR(TTKey::NameOf(P->Keys, static_cast<TTKey::Action>(K))));
		}
		Button(TEXT("ALL KEYS AS IN THE BEGINNING"), [this, P](int32) { P->ResetKeys(); P->Save(); Note = TEXT("Every key is as in the beginning."); Build(); });
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::People:
		for (int32 K = 0; K < TTScript::Stories; ++K)
		{
			const TTScript::Story& Is = TTScript::StoryOf(K);
			const bool bHeard = (P->GetTally(TTFeat::Count::Stories) >> K & 1) != 0;
			Button(bHeard ? *FString(UTF8_TO_TCHAR(Is.Name)) : *FString::Printf(TEXT("%d.  . . ."), K + 1), [this, K, bHeard](int32)
			{
				if (bHeard)
				{
					Heard = Heard == K * 2 ? K * 2 + 1 : K * 2; // the first part, then the second
					Hear(FString::Printf(TEXT("%sWho%d"), UTF8_TO_TCHAR(TTScript::StoryOf(K).Voice), Heard % 2 + 1));
				}
			});
			Items.Last().bOfUse = bHeard;
			Items.Last().About = bHeard ? FString(UTF8_TO_TCHAR(Is.First)) + TEXT("\n") + UTF8_TO_TCHAR(Is.Asked) + TEXT("\n") + UTF8_TO_TCHAR(Is.Second) : FString(TEXT("Not heard yet: ")) + UTF8_TO_TCHAR(TTScript::WhereIs(K));
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Records:
		Button(*FString::Printf(TEXT("%s   %d / %d"), PeopleLabel(), TTFeat::Worth(TTFeat::Count::Stories, P->GetTally(TTFeat::Count::Stories)), TTScript::Stories), [this](int32) { Heard = INDEX_NONE; Open(ETTScreen::People); });
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Credits:
		if (!P->IsExplorer()) // the youngest stay in the game; the addresses are there to read
		{
			Button(TEXT("DEVELOPER ON GITHUB"), [this](int32) { OpenLink(UTF8_TO_TCHAR(TTShare::Developer)); });
			Button(TEXT("SOURCE CODE"), [this](int32) { OpenLink(UTF8_TO_TCHAR(TTShare::Code)); });
			Button(TEXT("THE HACKATHON"), [this](int32) { OpenLink(UTF8_TO_TCHAR(TTShare::Hackathon)); });
		}
		Button(TEXT("BACK"), [this](int32) { Back(); });
		break;
	case ETTScreen::Controls:
	case ETTScreen::Ratings:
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
	Frame();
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
		// Tiles for the same place on the body stand in one row; everything else is a row by itself.
		TArray<int32> Rows;
		int32 Row = 0;
		for (int32 K = 0; K < Items.Num(); ++K)
		{
			if (K == 0 || !Items[K].IsTile() || Items[K].Slot != Items[K - 1].Slot)
			{
				Rows.Add(K);
			}
			Row = K == Selected ? Rows.Num() - 1 : Row;
		}
		const int32 Next = (Row + Step + Rows.Num()) % Rows.Num(), End = Next + 1 < Rows.Num() ? Rows[Next + 1] : Items.Num();
		Selected = FMath::Min(Rows[Next] + FMath::Max(0, Selected - Rows[Row]), End - 1);
		bPointerUsed = false;
		Chosen();
		if (Screen == ETTScreen::Hero)
		{
			Build(); // the name shows where the next letter goes
		}
	}
}

void FTTMenu::MoveAside(int32 Step)
{
	int32 First = Selected, Count = 0;
	while (First > 0 && Items[First - 1].Slot == Items[Selected].Slot) --First;
	while (First + Count < Items.Num() && Items[First + Count].Slot == Items[Selected].Slot) ++Count;
	Selected = First + (Selected - First + Step + Count) % Count;
	bPointerUsed = false;
	Chosen();
}

void FTTMenu::LayDown()
{
	if ((Screen != ETTScreen::Things && Screen != ETTScreen::Bag) || !Items.IsValidIndex(Selected) || !Items[Selected].IsTile())
	{
		return;
	}
	const FTTMenuItem I = Items[Selected];
	if (Screen == ETTScreen::Bag)
	{
		ATTGameMode* GM = ATTGameMode::Get(Owner);
		if (I.Slot < BagRow + 2 && GM)
		{
			Note = GM->Bag.PutDown(static_cast<TTBag::Good>(I.Choice)) ? TEXT("Put down: ") + I.Label + TEXT(". Walk over it to take it again.") : FString(TEXT("You have none."));
			Sound(TEXT("S_UIPick"));
			Build();
		}
		return;
	}
	if (!I.bOwned)
	{
		Note = TEXT("You do not have this yet.");
	}
	else if (Story()->PutDown(TTWardrobe::Choices(I.Slot)[I.Choice].A))
	{
		if (TArray<uint8>& Worn = Profile()->Worn; Worn.IsValidIndex(I.Slot) && Worn[I.Slot] == I.Choice)
		{
			Worn[I.Slot] = 0; // it cannot come back any more
		}
		Note = TEXT("Put down: ") + I.Label + TEXT(". Walk over it to take it again.");
	}
	else
	{
		Note = TEXT("Things can be put down while you are on foot in the game.");
	}
	Sound(TEXT("S_UIPick"));
	Build();
}

void FTTMenu::Frame()
{
	if (Story() && Story()->HasStarted())
	{
		const bool bPhoto = Screen == ETTScreen::Photo || Screen == ETTScreen::Shot;
		const bool bShop = Screen == ETTScreen::Shop;
		float From = 0.f;
		if (bShop)
		{
			TryOn();
			// The counter and the keeper are behind the player.
			const ATTGameMode* GM = ATTGameMode::Get(Owner);
			const ATTGuest* Keeper = GM && GM->Folk ? GM->Folk->GetSeller() : nullptr;
			const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
			From = Keeper && Player ? static_cast<float>((Keeper->GetActorLocation() - Player->GetActorLocation()).Rotation().Yaw) + 149.f : 0.f;
		}
		Story()->FrameHero(bPhoto || bShop || Screen == ETTScreen::Hero || Screen == ETTScreen::Wardrobe || Screen == ETTScreen::Things || Screen == ETTScreen::Bag, ShowsBack(), bPhoto ? &Photo : nullptr, bShop ? &From : nullptr);
	}
}

void FTTMenu::Act(int32 Direction)
{
	if (Direction != 0 && Items.IsValidIndex(Selected) && Items[Selected].IsTile())
	{
		MoveAside(Direction);
		return;
	}
	if (!Items.IsValidIndex(Selected) || (Direction != 0 && !Items[Selected].bAdjustable))
	{
		return;
	}
	Sound(TEXT("S_UIPick"));
	// The action may rebuild the list, so nothing of the item is used afterwards.
	const TFunction<void(int32)> Action = Items[Selected].Act;
	const ETTScreen Before = Screen;
	bSure &= Items[Selected].Label == SureLabel();
	const bool bToggle = Direction == 0 && Items[Selected].bAdjustable && (Screen == ETTScreen::Settings || Screen == ETTScreen::Photo);
	Note = Screen == ETTScreen::Things ? FString() : Note;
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

void FTTMenu::OpenLink(const FString& Address)
{
	Shared = Address;
	if (!Profile()->bTemporary)
	{
		FString Error;
		FPlatformProcess::LaunchURL(*Address, nullptr, &Error);
		if (!Error.IsEmpty())
		{
			Note = Screen == ETTScreen::Credits ? TEXT("The browser did not open. The addresses stand above.") : TEXT("The browser did not open. COPY THE TEXT works as well.");
			return;
		}
	}
	Note = TEXT("Opened in your browser. You decide there what is posted.");
}

void FTTMenu::SavePicture()
{
	const FTTResult* R = Story()->GetShareable();
	ATTHUD* HUD = Cast<ATTHUD>(Owner->GetHUD());
	if (!R || !HUD)
	{
		return;
	}
	Shared = Folder() / FString::Printf(TEXT("TimeTorch_%s%d_%s.png"), R->bRoyale ? TEXT("Place") : TEXT("Vault"), R->bRoyale ? R->Place : R->Vault, *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")));
	HUD->SaveCard(Shared);
	Note = Profile()->bTemporary ? Folder() : FString(TEXT("Saved in your documents, folder Time Torch."));
}

FString FTTMenu::Folder() const
{
	return FPaths::ConvertRelativePathToFull(Profile()->bTemporary ? FPaths::ProjectSavedDir() / TEXT("Share") : FPaths::Combine(FPlatformProcess::UserDir(), TEXT("Time Torch")));
}

void FTTMenu::TakePhoto()
{
	if (ATTHUD* HUD = Cast<ATTHUD>(Owner->GetHUD()))
	{
		Shared = Folder() / FString::Printf(TEXT("TimeTorch_Photo_%s.png"), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S")));
		HUD->SavePhoto(Shared, Photo.bStamp);
		Sound(TEXT("S_Shutter"));
		Story()->Note(&TTLesson::Deeds::Photos);
		Story()->Count(TTFeat::Count::Photos);
		// For a side job: what is behind the player, and how high up it is.
		if (const ATTGameMode* GM = ATTGameMode::Get(Owner); GM && GM->Errands && GM->Houses && GM->GetPlayerPawn() && Owner->PlayerCameraManager)
		{
			const FVector At = GM->GetPlayerPawn()->GetActorLocation();
			const int32 House = GM->Houses->At(At);
			GM->Errands->TakePicture(static_cast<float>(Owner->PlayerCameraManager->GetCameraRotation().Yaw), House == INDEX_NONE ? 0 : GM->Houses->LevelAt(House, At));
		}
		Open(ETTScreen::Shot);
	}
}

void FTTMenu::AddPosts(const std::string& Words)
{
	if (!TTShare::MayPost(Profile()->GetAudience()))
	{
		return;
	}
	auto Add = [this](const FString& Label, TFunction<void(int32)> Action)
	{
		FTTMenuItem& I = Items.AddDefaulted_GetRef();
		I.Label = Label;
		I.Act = MoveTemp(Action);
	};
	for (const TTShare::Site& Site : TTShare::Sites)
	{
		const FString Address = UTF8_TO_TCHAR(TTShare::Link(Site, Words).c_str());
		Add(FString(TEXT("POST ON ")) + UTF8_TO_TCHAR(Site.Name), [this, Address](int32) { OpenLink(Address); });
	}
	const FString Copy = UTF8_TO_TCHAR((Words + " " + TTShare::Page).c_str());
	Add(TEXT("COPY THE TEXT"), [this, Copy](int32)
	{
		Shared = Copy;
		if (!Profile()->bTemporary)
		{
			FPlatformApplicationMisc::ClipboardCopy(*Copy);
		}
		Note = TEXT("Copied, with the link to the game.");
	});
}

bool FTTMenu::TypeName(const FKey& Key)
{
	const FString Letter = Key.GetFName().ToString();
	const bool bLetter = Letter.Len() == 1 && FChar::IsAlpha(Letter[0]) && Letter[0] < 128;
	const bool bHere = Selected == 1;
	// W, A, S and D choose and change as everywhere else, unless the name is being written.
	if (!bHere && (!bLetter || Key == EKeys::W || Key == EKeys::A || Key == EKeys::S || Key == EKeys::D))
	{
		return false;
	}
	static const FKey Digits[10] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	char Char = bLetter ? static_cast<char>(FChar::ToLower(Letter[0])) : Key == EKeys::SpaceBar ? ' ' : Key == EKeys::Hyphen ? '-' : Key == EKeys::Apostrophe ? '\'' : '\0';
	for (int32 K = 0; K < 10; ++K)
	{
		Char = Key == Digits[K] ? static_cast<char>('0' + K) : Char;
	}
	if (!Char && Key != EKeys::BackSpace)
	{
		return false;
	}
	UTTProfile* P = Profile();
	std::u32string Name;
	for (const TCHAR C : P->HeroName)
	{
		Name += static_cast<char32_t>(C);
	}
	if (Key == EKeys::BackSpace)
	{
		TTHero::Erase(Name);
	}
	else
	{
		if (bNewName)
		{
			Name.clear();
		}
		bKorean ? TTHero::TypeKorean(Name, Char, bShift) : TTHero::TypeLatin(Name, Char, bShift);
	}
	bNewName = false;
	P->HeroName.Reset();
	for (const char32_t C : Name)
	{
		P->HeroName += static_cast<TCHAR>(C);
	}
	Selected = 1;
	bPointerUsed = false;
	Build();
	return true;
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
					Chosen();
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
		else if (Key == EKeys::Gamepad_LeftX && Items.IsValidIndex(Selected) && Items[Selected].IsTile())
		{
			if (FMath::Abs(Amount) < 0.3f)
			{
				bSideReady = true;
			}
			else if (FMath::Abs(Amount) > 0.6f && bSideReady)
			{
				bSideReady = false;
				MoveAside(Amount > 0.f ? 1 : -1);
			}
		}
		return;
	}
	if (Key == EKeys::LeftShift || Key == EKeys::RightShift)
	{
		bShift = Event != IE_Released;
	}
	if (Event != IE_Pressed && Event != IE_Repeat)
	{
		return;
	}
	if (Screen == ETTScreen::Keys && WaitFor != INDEX_NONE)
	{
		if (Event != IE_Pressed)
		{
			return;
		}
		UTTProfile* P = Profile();
		const int32 At = ATTPlayerController::PlaceOf(Key);
		if (Key == EKeys::Escape || Key.IsGamepadKey() || Key.IsMouseButton())
		{
			Note.Reset();
		}
		else if (At == INDEX_NONE)
		{
			Note = TEXT("The game needs this key for something else. Press another one.");
			return;
		}
		else
		{
			P->SetKey(static_cast<TTKey::Action>(WaitFor), At);
			P->Save();
			Note = FString::Printf(TEXT("%s: %s"), UTF8_TO_TCHAR(TTKey::Of(static_cast<TTKey::Action>(WaitFor)).Title), UTF8_TO_TCHAR(TTKey::Keys()[At].Name));
			Sound(TEXT("S_Lesson"));
		}
		WaitFor = INDEX_NONE;
		Build();
		return;
	}
	const FKey Means = Owner->GetMeaning(Key); // for the keys that also close a window which they have opened
	if (Screen == ETTScreen::Hero && TypeName(Key))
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
		else if (HasTwoHalves() && Event == IE_Pressed)
		{
			Switch();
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
	else if ((Screen == ETTScreen::Things || Screen == ETTScreen::Bag) && (Means == EKeys::G || Key == EKeys::Gamepad_FaceButton_Left))
	{
		LayDown();
	}
	else if ((Screen == ETTScreen::Things || Screen == ETTScreen::Bag) && (Means == EKeys::C || Means == EKeys::I || Key == EKeys::Gamepad_Special_Left))
	{
		if (HasTwoHalves() && Means == (Screen == ETTScreen::Bag ? EKeys::C : EKeys::I))
		{
			Switch(); // the key of the other half
		}
		else
		{
			Back(); // the key that opened it
		}
	}
	else if (Screen == ETTScreen::Shop && (Means == EKeys::F || Key == EKeys::Gamepad_FaceButton_Top))
	{
		Back();
	}
	else if (Screen == ETTScreen::Photo && (Means == EKeys::V || Key == EKeys::Gamepad_RightThumbstick))
	{
		Back();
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
