#include "TTBag.h"

#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTStoryDirector.h"
#include "Engine/World.h"

int32 FTTBag::GetAll() const
{
	return Owner->Story->IsRoyale() ? Match : Owner->Story->GetProfile()->Bag;
}

void FTTBag::Set(int32 All)
{
	if (Owner->Story->IsRoyale())
	{
		Match = All;
		return;
	}
	Owner->Story->GetProfile()->Bag = All;
	Owner->Story->GetProfile()->Save();
}

bool FTTBag::HasBackpack() const
{
	return TTWardrobe::Choices(TTWardrobe::Back)[Owner->Story->GetProfile()->GetLook(TTWardrobe::Back)].What == TTWardrobe::Need::Found
		&& TTWardrobe::Choices(TTWardrobe::Back)[Owner->Story->GetProfile()->GetLook(TTWardrobe::Back)].A == TTBag::Backpack;
}

int32 FTTBag::GetRoom() const
{
	return TTBag::RoomFor(HasBackpack(), Owner->Story->IsRoyale());
}

bool FTTBag::IsOffered(TTBag::Good G) const
{
	return TTBag::IsOffered(G, Owner->Story->IsExplorer(), Owner->Story->IsRoyale());
}

TTBag::Take FTTBag::Way(TTBag::Good G, float Gives, bool bPaid) const
{
	const ATTPlayerCharacter* Player = Owner->GetPlayerCharacter();
	return Player ? TTBag::WhatWith(G, Player->GetMaxHealth() - Player->GetHealth(), Gives, Owner->Story->GetTorch().Fuel, TTBag::Fits(GetAll(), G, GetRoom()), bPaid) : TTBag::Take::Leave;
}

TTBag::Take FTTBag::Take(TTBag::Good G, float Gives, bool bPaid)
{
	const TTBag::Take What = Way(G, Gives, bPaid);
	const FString Name = UTF8_TO_TCHAR(TTBag::SpecOf(G).Name);
	if (What == TTBag::Take::Use)
	{
		Apply(G, Gives);
	}
	else if (What == TTBag::Take::Keep)
	{
		Set(TTBag::With(GetAll(), G));
		if (!bPaid)
		{
			const ATTPlayerController* PC = Cast<ATTPlayerController>(Owner->GetWorld()->GetFirstPlayerController());
			const bool bPad = PC && PC->IsUsingGamepad();
			const FString Keys = bPad ? FString(TEXT("[View] [RB] your items")) : FString(TEXT("[I] your items")) + (TTBag::Heals(G) ? TEXT("     [H] use") : TEXT(""));
			Owner->ShowGood(FString::Printf(TEXT("IN YOUR BAG: %s  %d / %d     %s"), *Name, Count(G), GetRoom(), *Keys), 2.5f, FLinearColor(0.93f, 0.72f, 1.f), G);
		}
	}
	else if (!bPaid && !TTBag::Fits(GetAll(), G, GetRoom()) && Owner->GetWorld()->GetRealTimeSeconds() - FullAt > 4.0)
	{
		FullAt = Owner->GetWorld()->GetRealTimeSeconds();
		Owner->ShowMessage(FString::Printf(TEXT("YOU CARRY %d ALREADY: %s"), Count(G), *Name), 2.f);
	}
	return What;
}

FString FTTBag::Reason(TTBag::Good G) const
{
	const ATTPlayerCharacter* Player = Owner->GetPlayerCharacter();
	if (!Player || Player->IsDead() || Owner->IsPlayerRespawning())
	{
		return TEXT("Not now.");
	}
	return Count(G) == 0 ? FString(TEXT("You have none.")) : FString(UTF8_TO_TCHAR(TTBag::Useless(G, Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth()), Owner->Story->GetTorch().Fuel)));
}

bool FTTBag::Use(TTBag::Good G)
{
	if (!Reason(G).IsEmpty())
	{
		return false;
	}
	Set(TTBag::Without(GetAll(), G));
	Apply(G, static_cast<float>(TTBag::SpecOf(G).Amount));
	return true;
}

bool FTTBag::Heal()
{
	const ATTPlayerCharacter* Player = Owner->GetPlayerCharacter();
	if (!Player || Player->IsDead() || Owner->IsPlayerRespawning() || Owner->Story->IsExplorer())
	{
		return false;
	}
	const float Missing = Player->GetMaxHealth() - Player->GetHealth();
	const int32 G = TTBag::ToHeal(GetAll(), Missing);
	if (G >= 0)
	{
		return Use(static_cast<TTBag::Good>(G));
	}
	Owner->ShowMessage(Missing <= 0.f ? TEXT("YOU ARE NOT HURT") : TEXT("NO FIRST-AID KIT IN YOUR BAG"), 1.5f);
	if (Owner->Effects)
	{
		Owner->Effects->Play2D(TEXT("S_No"), 0.7f);
	}
	return false;
}

bool FTTBag::PutDown(TTBag::Good G)
{
	if (Count(G) == 0 || !Owner->Story->CanChange())
	{
		return false;
	}
	Set(TTBag::Without(GetAll(), G));
	ATTPickup::SpawnGood(Owner->GetWorld(), Owner->Story->PlaceForThing(), G, 0.f, true);
	if (Owner->Effects)
	{
		Owner->Effects->Play2D(TEXT("S_Drop"), 0.7f);
	}
	return true;
}

void FTTBag::Apply(TTBag::Good G, float Gives)
{
	static const TCHAR* Sounds[TTBag::Goods] = {TEXT("S_Bandage"), TEXT("S_Eat"), TEXT("S_Pills"), TEXT("S_Drink"), TEXT("S_Pills"), TEXT("S_Pour")};
	if (TTBag::Heals(G))
	{
		Owner->GetPlayerCharacter()->Heal(Gives); // says how much
	}
	else if (G == TTBag::Good::Oil)
	{
		Owner->Story->RefillTorch();
		Owner->ShowMessage(TEXT("THE TORCH IS FULL"), 1.5f, FLinearColor(0.5f, 1.f, 0.5f));
	}
	else if (Owner->Folk)
	{
		Owner->Folk->Strengthen(static_cast<float>(TTBag::SpecOf(G).Amount), G == TTBag::Good::Pills);
	}
	if (Owner->Effects)
	{
		Owner->Effects->Play2D(Sounds[static_cast<int32>(G)], 0.8f);
	}
}
