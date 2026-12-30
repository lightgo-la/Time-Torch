#include "TTProwl.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "TTBreach.h"
#include "TTCallLogic.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTGameMode.h"
#include "TTGlass.h"
#include "TTHouses.h"
#include "TTHumanAnim.h"
#include "TTMazeMission.h"
#include "TTPlayerCharacter.h"
#include "TTProfile.h"
#include "TTRobber.h"
#include "TTRoyale.h"
#include "TTShared.h"
#include "TTStoryDirector.h"

namespace
{
	/** Through the rooms, cm/s: faster than a stroll, so that something happens. */
	constexpr float Pace = 210.f;
	/** Where the middle of somebody is who stands on a floor. */
	double StandAt(int32 Level) { return ATTCityGenerator::RoomFloor + 96.0 + Level * TTHouse::Storey; }
}

int32 FTTProwlers::LevelNow(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	if (GM && GM->Royale && GM->Royale->IsOn())
	{
		return GM->Royale->GetMatch().Level;
	}
	return !GM ? 0 : GM->Mission ? GM->Mission->GetLevel() : GM->Story && GM->Story->GetProfile() ? GM->Story->GetProfile()->Level : 0;
}

// ---- on the way ----------------------------------------------------------------------------------

float FTTProwl::Go(const FVector& Where, float DeltaSeconds)
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	const FVector Here = Me.GetActorLocation();
	const float Far = static_cast<float>(FVector::Dist2D(Here, Where));
	if (!Houses || Me.IsInAir())
	{
		return Me.MoveTowards(Where, DeltaSeconds);
	}
	if (Me.GetMind().bWindows && (LookIn -= DeltaSeconds) <= 0.f)
	{
		LookIn = 0.7f;
		FindWindow(Where);
	}
	if (bWindow)
	{
		const bool bInside = Houses->At(Here) == WindowHouse;
		const FVector At = TT::ToVector(bInside ? Window.In : Window.Out, bInside ? Here.Z : StandAt(0));
		if (FVector::Dist2D(Here, At) > 35.0)
		{
			Me.MoveTowards(At, DeltaSeconds);
			return Far;
		}
		const double Way = bInside ? Window.Sign : -Window.Sign;
		TTHouse::Leap Leap;
		int32 Through = INDEX_NONE;
		bWindow = false;
		if (Houses->LeapAt(Here, Window.Side ? FVector(0.0, Way, 0.0) : FVector(Way, 0.0, 0.0), Leap, Through) && Through == WindowHouse && Leap.Pane == Window.Pane)
		{
			Me.BeginLeap(Leap, Through);
			return Far;
		}
		LookIn = 4.f; // something stands there
	}
	return Me.MoveTowards(Where, DeltaSeconds);
}

void FTTProwl::FindWindow(const FVector& Where)
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	const FVector From = Me.GetActorLocation();
	const int32 Here = Houses->At(From), There = Houses->At(Where);
	bWindow = false;
	// Out of one house first, the other one comes later.
	if (Here == There || (Here != INDEX_NONE && There != INDEX_NONE))
	{
		return;
	}
	const int32 It = Here != INDEX_NONE ? Here : There;
	const TTHouse::Home::Window* Best = Houses->HomeOf(It).Shortcut(TT::ToVec2(From), ATTHouses::AboveGround(From.Z), TT::ToVec2(Where), ATTHouses::AboveGround(Where.Z), Me.IsZombie() ? TTMind::ZombieJumpsFrom : TTMind::JumpsFrom);
	if (Best && (Here == INDEX_NONE || Houses->LevelAt(It, From) < Houses->GetFloorsBuilt(It)))
	{
		bWindow = true;
		Window = *Best;
		WindowHouse = It;
	}
}

// ---- in a house ----------------------------------------------------------------------------------

bool FTTProwl::Start(int32 InHouse, const FVector* Seeks)
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	if (!Houses || InHouse == INDEX_NONE)
	{
		return false;
	}
	const TTMind::Mind& Mind = Me.GetMind();
	const FVector Here = Me.GetActorLocation();
	const bool bInside = Houses->At(Here) == InHouse;
	const int32 Top = Houses->GetHighest(InHouse), From = Seeks ? FMath::Min(Top, Houses->LevelAt(InHouse, *Seeks)) : bInside ? FMath::Min(Top, Houses->LevelAt(InHouse, Here)) : 0;
	Stops = TTMind::RoundsIn(Houses->HomeOf(InHouse), static_cast<uint32>(FMath::Rand()), From, Seeks ? 1 + Mind.Search / 3 : Mind.Floors, Top);
	if (Seeks && static_cast<int32>(Stops.size()) > Mind.Search + 1)
	{
		Stops.resize(Mind.Search + 1);
	}
	if (Stops.empty())
	{
		return false;
	}
	House = InHouse;
	bVisits = true;
	bSeeks = Seeks != nullptr;
	K = -1;
	Next();
	Back = bInside ? Houses->DoorOf(InHouse, Here) : Here;
	Until = static_cast<float>(Me.Now() + (Seeks ? Mind.Memory + 12.0 : 90.0));
	return true;
}

void FTTProwl::Next()
{
	++K;
	Blows = 0;
	Stuck = 0.f;
	bFacing = false;
}

void FTTProwl::End()
{
	bWindow &= !bVisits; // who only hunts keeps the window it is on the way to
	bVisits = bFacing = false;
}

bool FTTProwl::IsHeld(float DeltaSeconds)
{
	Stuck = Me.IsInAir() || Me.GetVelocity().Size2D() > 35.0 ? FMath::Max(0.f, Stuck - DeltaSeconds) : Stuck + DeltaSeconds;
	if (Stuck < 1.6f)
	{
		return false;
	}
	Stuck = 0.f;
	return true;
}

FVector FTTProwl::ThingAt(const TTMind::Stop& S) const
{
	double Least = 1.0e18;
	FVector Best = Me.GetActorForwardVector();
	for (const TTHouse::Piece& P : ATTHouses::Get(&Me)->HomeOf(House).On(S.Level).Inside)
	{
		if (const double Far = (P.At - S.At).Length(); Far < Least)
		{
			Least = Far;
			Best = TT::ToVector(P.At - S.At).GetSafeNormal2D();
		}
	}
	return Best;
}

void FTTProwl::Strike(const TTMind::Stop& S)
{
	const FVector At = Me.GetActorLocation() + Facing * 70.0;
	const bool bZombie = Me.IsZombie();
	Me.PlayAction(ETTAction::Strike, 0.8f);
	if (ATTEffects* FX = ATTEffects::Get(&Me))
	{
		FX->Play(bZombie ? TEXT("S_Claw") : TEXT("S_HitCoat"), At, 0.7f, FMath::FRandRange(0.9f, 1.1f));
		if (S.Pane < 0)
		{
			FX->Play(TEXT("S_Thud"), At, 0.6f, FMath::FRandRange(0.85f, 1.15f));
			FX->Play(TEXT("S_Smash"), At, 0.75f, FMath::FRandRange(0.9f, 1.1f));
		}
		FX->Chips(At, (FVector(0.0, 0.0, 0.4) - Facing).GetSafeNormal(), ETTMatter::Plaster, true);
	}
	if (bZombie)
	{
		Me.Cry(TEXT("Moan"), 0.35f);
	}
}

bool FTTProwl::Step(float DeltaSeconds)
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	const float Now = Me.Now();
	if (!bVisits || !Houses || Now > Until)
	{
		End();
		return false;
	}
	if (Me.IsInAir())
	{
		return true;
	}
	const TTMind::Mind& Mind = Me.GetMind();
	const float Run = static_cast<float>(FMath::Min(Me.IsZombie() ? 320.0 : 450.0, Me.GetSpec().RunSpeed * Me.Skill.Speed));
	Me.GetCharacterMovement()->MaxWalkSpeed = bSeeks ? Run : FMath::Min(Pace, Run);
	const FVector Here = Me.GetActorLocation();
	if (K >= static_cast<int32>(Stops.size()))
	{
		// Enough: out again, and on in the street.
		if (Houses->At(Here) != House)
		{
			End();
			return false;
		}
		Go(FVector(Back.X, Back.Y, StandAt(0)), DeltaSeconds);
		if (IsHeld(DeltaSeconds))
		{
			Back = Houses->DoorOf(House, Here);
		}
		return true;
	}
	const TTMind::Stop& S = Stops[K];
	if (S.Level > Houses->GetHighest(House))
	{
		Next(); // that floor is not there any more
		return true;
	}
	const FVector At = TT::ToVector(S.At, StandAt(S.Level));
	if (FVector::Dist2D(Here, At) > 45.0 || FMath::Abs(Here.Z - At.Z) > 90.0)
	{
		Go(At, DeltaSeconds);
		if (IsHeld(DeltaSeconds))
		{
			Next(); // others are in the way, or something has fallen there
		}
		return true;
	}
	const FVector Out = S.Side ? FVector(0.0, S.Sign, 0.0) : FVector(S.Sign, 0.0, 0.0);
	if (!bFacing)
	{
		bFacing = true;
		Facing = S.Pane >= 0 ? Out : ThingAt(S);
		NextBlow = Now + 0.35f;
		Most = bSeeks ? 0 : S.Pane >= 0 ? 1 : FMath::RandRange(2, 3);
	}
	Me.FaceTowards(Here + Facing * 100.0, DeltaSeconds);
	if (Now < NextBlow)
	{
		return true;
	}
	if (Blows >= Most)
	{
		Next();
		return true;
	}
	++Blows;
	NextBlow = Now + static_cast<float>(Mind.Rage) * FMath::FRandRange(0.4f, 0.7f);
	if (S.Pane >= 0)
	{
		Houses->Shatter({{House, S.Level, S.Side, S.Sign, S.Pane, At + Out * 80.0 + FVector(0.0, 0.0, 40.0)}});
		// The last one may be the way out.
		TTHouse::Leap Leap;
		int32 Through = INDEX_NONE;
		if (Mind.bWindows && K == static_cast<int32>(Stops.size()) - 1 && S.Level <= (Me.IsZombie() ? TTMind::ZombieJumpsFrom : TTMind::JumpsFrom) && Houses->LeapAt(Here, Out, Leap, Through) && Leap.bOut)
		{
			Me.BeginLeap(Leap, Through);
			Next();
			return true;
		}
	}
	Strike(S);
	return true;
}

// ---- who goes in ---------------------------------------------------------------------------------

bool FTTProwl::Seek(const FVector& Where)
{
	const ATTHouses* Houses = ATTHouses::Get(&Me);
	const int32 It = Houses ? Houses->At(Where) : INDEX_NONE;
	return It != INDEX_NONE && Start(It, &Where);
}

bool FTTProwl::Shelter()
{
	const ATTHouses* Houses = ATTHouses::Get(&Me);
	int32 Best = INDEX_NONE;
	double Least = 0.6 * TTMind::HouseNear;
	for (int32 It = 0; Houses && It < Houses->Num(); ++It)
	{
		if (const double Far = (Houses->GetHouse(It).At - TT::ToVec2(Me.GetActorLocation())).Length(); Far < Least)
		{
			Least = Far;
			Best = It;
		}
	}
	return Best != INDEX_NONE && Start(Best);
}

void FTTProwlers::Update(const UObject* WorldContext, float DeltaSeconds, const TArray<ATTRobber*>& All, TFunctionRef<bool(const ATTRobber&)> May, float Pause)
{
	if ((Wait -= DeltaSeconds) > 0.f)
	{
		return;
	}
	Wait = Pause * static_cast<float>(TTMind::VisitEvery) * FMath::FRandRange(0.6f, 1.4f);
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!Player || Player->IsDead() || !GM->Houses)
	{
		return;
	}
	const FVector P = GM->GetPlayerPawn()->GetActorLocation();
	int32 Inside = 0;
	TArray<ATTRobber*> Free;
	for (ATTRobber* R : All)
	{
		if (!R || R->IsDead())
		{
			continue;
		}
		if (R->Prowl.IsVisiting())
		{
			++Inside;
		}
		else if (!R->IsInAir() && May(*R) && FVector::Dist2D(R->GetActorLocation(), P) < 7000.0)
		{
			Free.Add(R);
		}
	}
	if (Inside >= TTMind::VisitsAtOnce || Free.IsEmpty() || FMath::FRand() > 2.0 * TTMind::MindFor(LevelNow(WorldContext), false).Homes)
	{
		return;
	}
	ATTRobber* One = Free[FMath::RandRange(0, Free.Num() - 1)];
	const ATTHouses* Houses = GM->Houses;
	const TTLogic::Vec2 Here = TT::ToVec2(One->GetActorLocation()), Its = TT::ToVec2(P);
	const int32 Home = Player->IsInVehicle() ? INDEX_NONE : Houses->At(P);
	if (Home != INDEX_NONE && (Houses->GetHouse(Home).At - Here).Length() < TTMind::HouseNear && FMath::RandBool())
	{
		One->Prowl.Start(Home);
		return;
	}
	// Rather one that the player can see.
	struct FNear { int32 House; double Far; };
	TArray<FNear> Near;
	for (int32 It = 0; It < Houses->Num(); ++It)
	{
		const TTLogic::Vec2 At = Houses->GetHouse(It).At;
		if (const double Far = (At - Here).Length(); Far < TTMind::HouseNear)
		{
			Near.Add({It, Far + 0.5 * (At - Its).Length()});
		}
	}
	if (!Near.IsEmpty())
	{
		Near.Sort([](const FNear& A, const FNear& B) { return A.Far < B.Far; });
		One->Prowl.Start(Near[FMath::Min(Near.Num() - 1, FMath::FloorToInt32(FMath::Square(FMath::FRand()) * FMath::Min(4, Near.Num())))].House);
	}
}

bool FTTProwlers::Hideout(const UObject* WorldContext, FVector& Where, int32& House)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	const APlayerController* PC = WorldContext->GetWorld()->GetFirstPlayerController();
	ATTHouses* Houses = GM ? GM->Houses.Get() : nullptr;
	if (!Pawn || !PC || !Houses)
	{
		return false;
	}
	const FVector P = Pawn->GetActorLocation();
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	const int32 Home = Houses->At(P);
	TArray<int32> Near;
	for (int32 It = 0; It < Houses->Num(); ++It)
	{
		if ((Houses->GetHouse(It).At - TT::ToVec2(P)).Length() < 6000.0)
		{
			Near.Add(It);
		}
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTHideout), false, Pawn);
	for (int32 Try = 0; Try < 12 && !Near.IsEmpty(); ++Try)
	{
		const int32 It = Home != INDEX_NONE && FMath::RandBool() ? Home : Near[FMath::RandRange(0, Near.Num() - 1)];
		const int32 Level = It == Home ? Houses->LevelAt(It, P) + (FMath::RandBool() ? 1 : -1) : FMath::FRand() < 0.6f ? 0 : 1;
		if (Level < 0 || Level >= Houses->GetFloorsBuilt(It))
		{
			continue;
		}
		const std::vector<TTLogic::Vec2>& Lie = Houses->HomeOf(It).On(Level).Lie;
		if (Lie.empty())
		{
			continue;
		}
		const FVector At = TT::ToVector(Lie[FMath::RandRange(0, static_cast<int32>(Lie.size()) - 1)], StandAt(Level));
		if ((FVector::Dist2D(At, P) < 700.0 && FMath::Abs(At.Z - P.Z) < 170.0) || TTGlass::Sees(WorldContext, Eye, At + FVector(0.0, 0.0, 50.0), Params) || TTGlass::Sees(WorldContext, P + FVector(0.0, 0.0, 60.0), At, Params))
		{
			continue;
		}
		Where = At;
		House = It;
		return true;
	}
	return false;
}
