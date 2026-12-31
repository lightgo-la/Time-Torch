#include "TTProfile.h"

#include "TTTaleLogic.h"

#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	/** Shared screens keep their own file: the results of the owner of the computer stay as they are. */
	const TCHAR* SlotName()
	{
		static const bool bShared = FParse::Param(FCommandLine::Get(), TEXT("AskAge"));
		return bShared ? TEXT("TimeTorchShared") : TEXT("TimeTorch");
	}

	/** On the way to another map: the profile that goes along, and where to. */
	UTTProfile* Traveller = nullptr;
	int32 TravelsTo = INDEX_NONE;
}

void UTTProfile::Travel(const UObject* WorldContext, int32 InMap)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || Traveller)
	{
		return;
	}
	Traveller = this;
	AddToRoot(); // nothing else holds it between the two worlds
	TravelsTo = InMap;
	UGameplayStatics::OpenLevel(World, FName(*UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())));
}

int32 UTTProfile::MapToBuild()
{
	int32 Chosen = 0;
	if (TravelsTo != INDEX_NONE)
	{
		return TravelsTo;
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("CityMap="), Chosen))
	{
		return Chosen;
	}
	if (!FParse::Param(FCommandLine::Get(), TEXT("SkipIntro")) && !FParse::Param(FCommandLine::Get(), TEXT("NewProfile")) && !FParse::Param(FCommandLine::Get(), TEXT("AskAge")) && UGameplayStatics::DoesSaveGameExist(SlotName(), 0))
	{
		if (const UTTProfile* P = Cast<UTTProfile>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0)))
		{
			Chosen = P->Map;
		}
	}
	return Chosen; // TTMap::Use takes the first map for one that does not exist
}

UTTProfile* UTTProfile::LoadOrCreate()
{
	if (UTTProfile* P = Traveller)
	{
		P->RemoveFromRoot();
		Traveller = nullptr;
		TravelsTo = INDEX_NONE;
		return P;
	}
	const bool bSkip = FParse::Param(FCommandLine::Get(), TEXT("SkipIntro"));
	const bool bTemp = bSkip || FParse::Param(FCommandLine::Get(), TEXT("NewProfile"));
	UTTProfile* P = nullptr;
	if (!bTemp && UGameplayStatics::DoesSaveGameExist(SlotName(), 0))
	{
		P = Cast<UTTProfile>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
	}
	if (!P)
	{
		P = CastChecked<UTTProfile>(UGameplayStatics::CreateSaveGameObject(StaticClass()));
		P->LevelSteps = TTStory::StepsPerTier;
	}
	P->bSkipIntro = bSkip;
	P->bTemporary = bTemp;
	P->bAskAge = FParse::Param(FCommandLine::Get(), TEXT("AskAge"));
	if (P->Country.IsEmpty())
	{
		// The country of the system, not the language the game runs in.
		const FCulturePtr System = FInternationalization::Get().GetCulture(FPlatformMisc::GetDefaultLocale());
		P->Country = System.IsValid() ? System->GetRegion() : FString();
	}
	P->SetHeroName(P->HeroName);
	if (bSkip)
	{
		P->bHeroChosen = true;
		P->SetAudience(TTStory::Audience::OldEnough);
		P->bTutorialDone = true;
	}
	else if (P->bAskAge)
	{
		P->ForgetPlayer();
	}
	// A damaged or edited file must not break the game.
	P->Audience = FMath::Min<uint8>(P->Audience, 2);
	P->VaultsCleared = FMath::Clamp(P->VaultsCleared, 0, 100000);
	P->TaleScene = TTTale::CheckedScene(P->TaleScene);
	P->TaleDone = TTTale::CheckedDone(P->TaleDone);
	P->TaleKept = static_cast<int32>(TTTalk::CheckedKept(P->TaleKept));
	P->TaleSeen = TTTale::CheckedSeen(P->TaleSeen) | TTTale::SeenBy(P->TaleScene, P->TaleDone);
	P->Volume = FMath::Clamp(P->Volume, 0.f, 1.f);
	P->MusicVolume = FMath::Clamp(P->MusicVolume, 0.f, 1.f);
	P->LookSpeed = FMath::Clamp(P->LookSpeed, 0.2f, 3.f);
	P->TextScale = FMath::Clamp(P->TextScale, 1.f, 1.5f);
	P->MaxFps = P->MaxFps <= 0 ? 0 : FMath::Clamp(P->MaxFps, 30, 240);
	P->Picture = FMath::Clamp(P->Picture, 0, TTPicture::Auto);
	P->FoundPicture = FMath::Clamp(P->FoundPicture, 0, TTPicture::Best);
	if (bSkip)
	{
		// Tests and measurements always draw the same way.
		P->Picture = TTPicture::Best;
	}
	if (int32 Asked = 0; FParse::Value(FCommandLine::Get(), TEXT("Picture="), Asked))
	{
		P->Picture = FMath::Clamp(Asked, 0, TTPicture::Auto);
	}
	std::vector<std::string> Names;
	for (const FString& Name : P->KeyNames)
	{
		Names.push_back(TCHAR_TO_UTF8(*Name));
	}
	P->Keys = TTKey::Checked(Names);
	P->ColorSight = P->ColorSight < Sights ? P->ColorSight : 0;
	P->BestRank = FMath::Min<uint8>(P->BestRank, 4);
	if (P->LevelSteps == 0)
	{
		const TArray<uint8> Old = MoveTemp(P->LevelRanks);
		P->LevelRanks.Reset();
		P->LevelRanks.SetNumZeroed(TTStory::LevelCount);
		for (int32 K = 0; K < FMath::Min(Old.Num(), TTStory::TierCount); ++K)
		{
			P->LevelRanks[TTStory::FromOldLevel(K)] = Old[K];
		}
		// NORMAL was the default and is not in the file, so the new default stands there.
		P->Level = static_cast<uint8>(TTStory::FromOldLevel(P->Level));
		P->LevelSteps = TTStory::StepsPerTier;
	}
	P->Level = FMath::Min<uint8>(P->Level, TTStory::LevelCount - 1);
	P->LevelRanks.SetNumZeroed(TTStory::LevelCount);
	P->bZombies &= !P->bRoyale;
	P->RoyaleCrowd = TTRoyale::CrowdFor(P->RoyaleCrowd);
	P->Map = P->Map > 0 && P->Map < TTMap::Count ? P->Map : 0;
	if (P->RoyaleBest.IsEmpty()) P->RoyaleBest.Append(P->RoyalePlaces);
	P->RoyalePlaces.Empty();
	P->RoyaleBest.SetNumZeroed(TTRoyale::CrowdCount * TTStory::LevelCount);
	P->RoyaleScores.SetNumZeroed(TTRoyale::CrowdCount * TTStory::LevelCount);
	for (uint8& Best : P->LevelRanks)
	{
		Best = FMath::Min<uint8>(Best, 4);
	}
	const auto Points = [](int32 Value) { return FMath::Clamp(Value, 0, 1000000000); };
	P->TotalScore = Points(P->TotalScore);
	P->BestScore = Points(P->BestScore);
	P->BestSeconds = FMath::IsFinite(P->BestSeconds) ? FMath::Clamp(P->BestSeconds, 0.f, 360000.f) : 0.f;
	for (int32 K = 0; K < P->RoyaleBest.Num(); ++K)
	{
		P->RoyaleBest[K] = FMath::Clamp(P->RoyaleBest[K], 0, TTRoyale::Crowds[K / TTStory::LevelCount] + 1);
		P->RoyaleScores[K] = Points(P->RoyaleScores[K]);
	}
	if (P->Tally.IsEmpty())
	{
		// Results from before anything was counted.
		P->Tally.SetNumZeroed(TTFeat::Counts);
		P->Tally[static_cast<int32>(TTFeat::Count::Vaults)] = P->VaultsCleared;
		for (int32 K = TTStory::LevelCount - TTStory::StepsPerTier; K < TTStory::LevelCount; ++K)
		{
			P->Tally[static_cast<int32>(TTFeat::Count::Masters)] += P->LevelRanks[K] > 0 ? 1 : 0;
		}
		for (const int32 Place : P->RoyaleBest)
		{
			P->Tally[static_cast<int32>(TTFeat::Count::Crowns)] += Place == 1 ? 1 : 0;
		}
	}
	P->Tally.SetNumZeroed(TTFeat::Counts);
	for (int32& Value : P->Tally)
	{
		Value = Points(Value);
	}
	P->Lessons = TTLesson::Checked(bSkip ? TTLesson::Everything : P->Lessons);
	P->FoundItems &= (1 << TTWardrobe::ItemCount) - 1;
	P->Upgrades = TTFolk::CheckedUpgrades(P->Upgrades);
	P->Bag = TTBag::Checked(P->Bag);
	P->CheckLook();
	return P;
}

void UTTProfile::ForgetPlayer()
{
	SetAudience(TTStory::Audience::Unknown);
	bMan = bHeroChosen = false;
	HeroName = TTHero::DefaultName;
	// The next one starts from the beginning, in the normal game.
	bExplorer = bZombies = bRoyale = bTutorialDone = false;
	RoyaleCrowd = TTRoyale::SmallCrowd;
	Map = 0;
	Level = TTStory::NormalLevel;
	TaleScene = TaleDone = TaleKept = TaleSeen = 0;
	VaultsCleared = TotalScore = BestScore = FoundItems = Lessons = Upgrades = Bag = 0;
	Money = TTFolk::StartMoney;
	BestSeconds = 0.f;
	BestRank = 0;
	LevelRanks.Init(0, TTStory::LevelCount);
	RoyaleBest.Init(0, TTRoyale::CrowdCount * TTStory::LevelCount);
	RoyaleScores.Init(0, TTRoyale::CrowdCount * TTStory::LevelCount);
	Tally.Init(0, TTFeat::Counts);
	ResetKeys();
	Look.Reset();
	CheckLook();
	Worn = Look;
}

void UTTProfile::SetKey(TTKey::Action Action, int32 Key)
{
	TTKey::Assign(Keys, Action, Key);
	KeyNames.Reset();
	for (int32 K = 0; K < TTKey::Actions; ++K)
	{
		KeyNames.Add(UTF8_TO_TCHAR(TTKey::NameOf(Keys, static_cast<TTKey::Action>(K))));
	}
}

void UTTProfile::ResetKeys()
{
	Keys = TTKey::First();
	KeyNames.Reset();
}

int32 UTTProfile::CountFeats() const
{
	int32 N = 0;
	for (const TTFeat::Feat& F : TTFeat::Feats())
	{
		N += TTFeat::Has(F, GetTally(F.What)) ? 1 : 0;
	}
	return N;
}

TTWardrobe::Progress UTTProfile::GetProgress() const
{
	TTWardrobe::Progress Out;
	Out.Vaults = VaultsCleared;
	Out.Found = static_cast<unsigned>(FoundItems);
	for (int32 K = 0; K < FMath::Min(LevelRanks.Num(), TTStory::LevelCount); ++K)
	{
		Out.Ranks[K] = LevelRanks[K];
	}
	for (const int32 Place : RoyaleBest)
	{
		Out.Place = Place > 0 && (Out.Place == 0 || Place < Out.Place) ? Place : Out.Place;
	}
	return Out;
}

void UTTProfile::CheckLook(const TArray<uint8>& Before)
{
	const TTWardrobe::Progress Done = GetProgress();
	Look.SetNumZeroed(TTWardrobe::SlotCount);
	for (int32 S = 0; S < TTWardrobe::SlotCount; ++S)
	{
		if (Look[S] >= TTWardrobe::CountOf(S) || !TTWardrobe::IsOpen(TTWardrobe::Choices(S)[Look[S]], Done))
		{
			Look[S] = Before.IsValidIndex(S) ? Before[S] : 0;
		}
	}
}

void UTTProfile::SetHeroName(const FString& Name)
{
	std::u32string Raw;
	for (const TCHAR C : Name)
	{
		Raw += static_cast<char32_t>(C);
	}
	HeroName.Reset();
	for (const char32_t C : TTHero::Clean(Raw))
	{
		HeroName += static_cast<TCHAR>(C);
	}
}

void UTTProfile::DeleteSaved()
{
	ForgetPlayer();
	const UTTProfile& New = *GetDefault<UTTProfile>();
	Volume = New.Volume;
	MusicVolume = New.MusicVolume;
	LookSpeed = New.LookSpeed;
	TextScale = New.TextScale;
	MaxFps = New.MaxFps;
	Picture = New.Picture;
	bInvertY = New.bInvertY;
	bSubtitles = New.bSubtitles;
	bCalmEffects = New.bCalmEffects;
	ColorSight = New.ColorSight;
	if (!bTemporary)
	{
		UGameplayStatics::DeleteGameInSlot(SlotName(), 0);
	}
}

void UTTProfile::Save() const
{
	if (!bTemporary)
	{
		// What is only tried on at this moment must not get into the file.
		UTTProfile* Me = const_cast<UTTProfile*>(this);
		const TArray<uint8> Shown = Look;
		Me->CheckLook(Worn);
		UGameplayStatics::SaveGameToSlot(Me, SlotName(), 0);
		Me->Look = Shown;
	}
}

const TTStory::Region& UTTProfile::GetRegion() const
{
	return TTStory::RegionFor(TCHAR_TO_UTF8(*Country));
}
