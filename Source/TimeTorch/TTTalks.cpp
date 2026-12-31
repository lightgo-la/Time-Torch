#include "TTTalks.h"

#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTPedestrian.h"
#include "TTPlayerCharacter.h"
#include "TTPoliceOfficer.h"
#include "TTProfile.h"
#include "TTStoryDirector.h"

void FTTTalks::Begin(ATTPedestrian* InWho, const TTTalk::Talk& What, TFunction<void(unsigned)> InDone)
{
	Close();
	if (!InWho || What.All.empty())
	{
		return;
	}
	Who = InWho;
	Done = MoveTemp(InDone);
	Chat.Begin(What);
	bNamed = false;
	bOn = true;
	Say();
}

void FTTTalks::Say()
{
	const TTTalk::Said& Line = Chat.Line();
	const FString Text = UTF8_TO_TCHAR(Line.Text.c_str());
	FString Id = UTF8_TO_TCHAR(Line.Id.c_str());
	// The machine in the coat and the old guard speak with the voice of the player.
	if ((Id.StartsWith(TEXT("T_Coat")) || Id.StartsWith(TEXT("T_Elder"))) && Owner->Story->GetProfile()->bMan)
	{
		Id += TEXT("M");
	}
	Marked = 0;
	Left = 1.4f + Text.Len() * 0.06f;
	Who->TalkTo(2.f);
	Owner->Folk->Speak(Who.Get(), Id, UTF8_TO_TCHAR(Chat.With.Who.c_str()), Text, true);
}

TArray<FString> FTTTalks::GetAnswers() const
{
	TArray<FString> Out;
	if (bOn)
	{
		for (const int K : Chat.Open())
		{
			Out.Add(UTF8_TO_TCHAR(Chat.Line().To[K].Text));
		}
	}
	return Out;
}

void FTTTalks::Mark(int32 By)
{
	if (const int32 N = static_cast<int32>(Chat.Open().size()); IsAsking() && N > 0)
	{
		Marked = (Marked + By % N + N) % N;
	}
}

bool FTTTalks::Choose(int32 K)
{
	const int32 Before = Chat.At;
	if (!IsAsking() || !Who.IsValid() || !Chat.Choose(K == INDEX_NONE ? Marked : K))
	{
		return false;
	}
	if (Chat.At == Before)
	{
		Finish(); // that was a goodbye: nothing more to hear
	}
	else
	{
		const bool bTells = Chat.With.Story >= 0 && Chat.At >= Chat.With.Ends - 1;
		if (bTells && !bNamed)
		{
			bNamed = true;
			Chat.With.Who = TTTalk::NameOf(Chat.With.Story, Chat.With.Who);
		}
		Say();
		if (bTells)
		{
			Owner->Folk->Tells(Who.Get(), Chat.With.Story, Chat.At == Chat.With.Ends);
		}
	}
	return true;
}

void FTTTalks::Finish()
{
	const TFunction<void(unsigned)> Then = MoveTemp(Done);
	const unsigned Kept = Chat.Kept;
	Close();
	if (Then)
	{
		Then(Kept);
	}
}

void FTTTalks::Close()
{
	if (Who.IsValid() && bOn)
	{
		Who->TalkTo(0.6f);
	}
	bOn = false;
	Who.Reset();
	Done = nullptr;
}

void FTTTalks::Tick(float RealSeconds)
{
	if (!bOn)
	{
		return;
	}
	const ATTPlayerCharacter* Player = Owner->GetPlayerCharacter();
	ATTPedestrian* P = Who.Get();
	const ATTPoliceOfficer* Officer = Cast<ATTPoliceOfficer>(P);
	const FVector To = Player && P ? P->GetActorLocation() - Player->GetActorLocation() : FVector::ZeroVector;
	if (!Player || !P || Player->IsDead() || Player->IsInVehicle() || Owner->IsPlayerRespawning() || P->IsDead() || P->IsDown() || P->GetState() == ETTPedState::Flee || (Officer && !Officer->IsOnPatrol())
		|| To.Size2D() > TTTalk::Away || FMath::Abs(To.Z) > 170.0)
	{
		Close();
		return;
	}
	P->TalkTo(1.f); // stands still and looks at the player
	if (Chat.bOver && (Left -= RealSeconds) <= 0.f)
	{
		Finish();
	}
}
