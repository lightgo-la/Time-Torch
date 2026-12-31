#include "TTProwl.h"

#include "Components/CapsuleComponent.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "TTBreach.h"
#include "TTCallLogic.h"
#include "TTCityGenerator.h"
#include "TTCoverLogic.h"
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
	constexpr float ProwlPace = 210.f;
	/** Where the middle of somebody is who stands on a floor. */
	double ProwlStandAt(int32 Level) { return ATTCityGenerator::RoomFloor + 96.0 + Level * TTHouse::Storey; }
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
		const FVector At = TT::ToVector(bInside ? Window.In : Window.Out, bInside ? Here.Z : ProwlStandAt(0));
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
	Me.GetCharacterMovement()->MaxWalkSpeed = bSeeks ? Run : FMath::Min(ProwlPace, Run);
	const FVector Here = Me.GetActorLocation();
	if (K >= static_cast<int32>(Stops.size()))
	{
		// Enough: out again, and on in the street.
		if (Houses->At(Here) != House)
		{
			End();
			return false;
		}
		Go(FVector(Back.X, Back.Y, ProwlStandAt(0)), DeltaSeconds);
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
	const FVector At = TT::ToVector(S.At, ProwlStandAt(S.Level));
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

// ---- somebody up there shoots at it ---------------------------------------------------------------

bool FTTProwl::Struck(const FVector& From)
{
	const ATTHouses* Houses = ATTHouses::Get(&Me);
	const int32 It = Houses ? Houses->At(From) : INDEX_NONE;
	if (It == INDEX_NONE)
	{
		return false;
	}
	const TTMind::Mind& Mind = Me.GetMind();
	const float Now = Me.Now();
	if (!Mark.bOn || Mark.House != It)
	{
		Mark = FMark();
		Mark.bOn = true;
		Mark.House = It;
		Mark.Knows = Now + static_cast<float>(Mind.Trace) * FMath::FRandRange(0.7f, 1.3f);
	}
	// The flash at the window: every other shot shows the place again.
	Mark.At = From;
	Mark.Level = Houses->LevelAt(It, From);
	Mark.More = 0;
	Mark.Until = FMath::Max(Now, Mark.Knows) + static_cast<float>(Mind.Memory) + (Mark.bStorms ? 12.f + 6.f * Mark.Level : 0.f);
	Mark.Pin = static_cast<float>(Mind.Pin);
	return true;
}

bool FTTProwl::Hear(const FVector& From)
{
	const bool bNews = !Mark.bOn;
	if (!Struck(From))
	{
		return false;
	}
	if (bNews)
	{
		Mark.Knows = Me.Now() + static_cast<float>(Me.GetMind().Trace) * FMath::FRandRange(1.f, 2.f);
	}
	return true;
}

void FTTProwl::Sees(const FVector& Where)
{
	if (Mark.bOn)
	{
		Mark.bOn = Struck(Where);
		Mark.bSure = true;
		Mark.Knows = FMath::Min(Mark.Knows, Me.Now());
	}
	if (bVisits && bSeeks)
	{
		End();
	}
}

void FTTProwl::Forget()
{
	Mark.bOn = bCovers = false;
	Me.SetLow(false);
	if (bVisits && bSeeks)
	{
		End();
	}
}

float FTTProwl::GetReach() const
{
	return Mark.bOn && Me.Now() >= Mark.Knows ? static_cast<float>(Me.GetMind().Reach) : 1.f;
}

void FTTProwl::LookOn(int32 Level)
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	double Least = 1.0e18;
	TTLogic::Vec2 Best = Houses->GetHouse(Mark.House).At;
	for (const TTLogic::Vec2& P : Houses->HomeOf(Mark.House).On(Level).Lie)
	{
		if (const double Far = (P - TT::ToVec2(Mark.At)).Length(); Far < Least)
		{
			Least = Far;
			Best = P;
		}
	}
	Mark.Level = Level;
	Mark.At = TT::ToVector(Best, ProwlStandAt(Level));
}

void FTTProwl::Decide()
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	const TTMind::Mind& Mind = Me.GetMind();
	Mark.bDecided = true;
	const int32 Level = Mark.bSure ? Mark.Level : TTMind::FloorFor(Mind, Mark.Level, Houses->GetHighest(Mark.House), FMath::FRand(), FMath::FRand());
	if (Level != Mark.Level)
	{
		LookOn(Level);
	}
	int32 Many = 0;
	for (TActorIterator<ATTRobber> It(Me.GetWorld()); It; ++It)
	{
		Many += *It != &Me && !It->IsDead() && It->Prowl.IsStorming(Mark.House);
	}
	Mark.bStorms = Many < Mind.Many && Me.MayLeave() && FVector::Dist2D(Me.GetActorLocation(), Mark.At) < TTMind::StormFar
		&& TTMind::GoesIn(Mind, Me.Number, Me.GetSpec().Gun == TTWeapons::Weapon::Knife);
	if (Mark.bStorms)
	{
		Mark.Until += 12.f + 6.f * Level; // the stairs take their time
	}
	Me.CallOut(Mark.At);
}

FString FTTProwl::Describe() const
{
	const float Now = Me.Now();
	return bVisits ? FString::Printf(TEXT("%s house %d, stop %d of %d (floor %d), %.0f s left, stuck %.1f, window %d"), bSeeks ? TEXT("seeks in") : TEXT("visits"), House, K, static_cast<int32>(Stops.size()), K >= 0 && K < static_cast<int32>(Stops.size()) ? Stops[K].Level : -1, Until - Now, Stuck, bWindow)
		 : Mark.bOn ? FString::Printf(TEXT("%s house %d floor %d, decided %d, knows in %.1f, %.0f s left, tries %d, stuck %.1f, window %d, covers %d"), Mark.bStorms ? TEXT("storms") : TEXT("answers"), Mark.House, Mark.Level, Mark.bDecided, Mark.Knows - Now, Mark.Until - Now, Mark.Tries, Stuck, bWindow, bCovers)
		 : FString(TEXT("nothing"));
}

bool FTTProwl::Chase(float DeltaSeconds)
{
	if (bVisits && !bSeeks)
	{
		End();
	}
	if (Me.IsInAir())
	{
		return IsBusy();
	}
	if (bVisits)
	{
		Me.bWantsAimPose = Me.IsZombie() || Me.GetSpec().Gun != TTWeapons::Weapon::Knife; // round every corner with the weapon up
		if (Step(DeltaSeconds))
		{
			return true;
		}
		Forget();
		return false;
	}
	const float Now = Me.Now();
	if (!Mark.bOn || Now > Mark.Until || !ATTHouses::Get(&Me))
	{
		Forget();
		return false;
	}
	const FVector Here = Me.GetActorLocation(), Eye = Mark.At + FVector(0.0, 0.0, 60.0);
	if (Now < Mark.Knows)
	{
		if (Me.IsZombie())
		{
			return false; // more or less there
		}
		// The better ones get out of the line of fire at once. All look around.
		if (Cover(Eye, static_cast<float>(TTMind::DuckAgain), DeltaSeconds))
		{
			return true;
		}
		const FVector Way = (Mark.At - Here).GetSafeNormal2D().RotateAngleAxis(40.0 * FMath::Sin(2.2 * Now + Me.Number), FVector::UpVector);
		Me.bWantsAimPose = Me.GetSpec().Gun != TTWeapons::Weapon::Knife;
		Me.FaceTowards(Here + Way * 300.0, DeltaSeconds);
		return true;
	}
	if (!Mark.bDecided)
	{
		Decide();
	}
	return Mark.bStorms ? Storm(DeltaSeconds) : Answer(DeltaSeconds);
}

bool FTTProwl::Storm(float DeltaSeconds)
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	const FVector Here = Me.GetActorLocation();
	const bool bInside = Houses->At(Here) == Mark.House;
	Me.bWantsAimPose = bInside && !Me.IsZombie() && Me.GetSpec().Gun != TTWeapons::Weapon::Knife;
	Me.AimPitch = 0.f;
	if (!bInside && Waits(DeltaSeconds))
	{
		return true;
	}
	bool bHeld = IsHeld(DeltaSeconds);
	if (bHeld && ++Mark.Tries < 4)
	{
		// Somebody or something is in the way: to the side, now left, now right, and once more.
		bHeld = false;
		Mark.Aside = Me.Now() + 0.7f;
	}
	if (Me.Now() < Mark.Aside)
	{
		Me.GetCharacterMovement()->MaxWalkSpeed = 260.f;
		Me.MoveTowards(Here + (Mark.At - Here).GetSafeNormal2D().RotateAngleAxis(Mark.Tries % 2 ? 110.0 : -110.0, FVector::UpVector) * 200.0, DeltaSeconds);
		return true;
	}
	if (bInside && (bHeld || (FVector::Dist2D(Here, Mark.At) < 130.0 && FMath::Abs(Here.Z - Mark.At.Z) < 170.0)))
	{
		// Nobody there. Perhaps it was the floor above, or the one below?
		Mark.Guess = Mark.More ? Mark.Guess : Mark.Level;
		if (const int32 Other = bHeld || Mark.bSure ? -1 : TTMind::NextFloor(Me.GetMind(), Mark.Guess, Houses->GetHighest(Mark.House), Mark.More); Other >= 0)
		{
			++Mark.More;
			LookOn(Other);
			Mark.Until = FMath::Max(Mark.Until, static_cast<float>(Me.Now()) + 12.f);
			return true;
		}
		// Then through the rooms around it.
		const FVector Was = Mark.At;
		const int32 In = Mark.House;
		Mark.bOn = false;
		return Start(In, &Was);
	}
	if (bHeld)
	{
		Mark.bStorms = false; // no way through
		return true;
	}
	Me.GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(760.0, Me.GetSpec().RunSpeed * Me.Skill.Speed));
	Go(Mark.At, DeltaSeconds);
	return true;
}

bool FTTProwl::Waits(float DeltaSeconds)
{
	const FVector Here = Me.GetActorLocation(), Door = ATTHouses::Get(&Me)->DoorOf(Mark.House, Here);
	const double Far = FVector::Dist2D(Here, Door);
	const int32 Team = Me.GetMind().Team;
	if (Team < 2 || Mark.Waited > TTMind::GatherSeconds || Far > TTMind::DoorNear || Far < TTMind::DoorHere)
	{
		return false;
	}
	int32 Near = 1, Coming = 0;
	for (TActorIterator<ATTRobber> It(Me.GetWorld()); It; ++It)
	{
		if (*It != &Me && !It->IsDead() && It->Prowl.IsStorming(Mark.House) && FMath::Abs(It->GetActorLocation().Z - Here.Z) < 170.0)
		{
			const double Way = FVector::Dist2D(It->GetActorLocation(), Door);
			(Way < TTMind::DoorNear + 100.0 ? Near : Coming) += Way < TTMind::GatherComing;
		}
	}
	if (Near >= Team || Coming == 0)
	{
		return false;
	}
	Mark.Waited += DeltaSeconds;
	Stuck = 0.f;
	Me.bWantsAimPose = Me.GetSpec().Gun != TTWeapons::Weapon::Knife;
	Me.FaceTowards(Door, DeltaSeconds);
	return true;
}

bool FTTProwl::Answer(float DeltaSeconds)
{
	const FVector Here = Me.GetActorLocation(), Eye = Mark.At + FVector(0.0, 0.0, 60.0);
	const TTWeapons::RobberSpec& Spec = Me.GetSpec();
	const bool bGun = Spec.Gun != TTWeapons::Weapon::Knife;
	const float Far = static_cast<float>(FVector::Dist(Here, Mark.At));
	Me.GetCharacterMovement()->bOrientRotationToMovement = true;
	if (bCovers)
	{
		if (Cover(Eye, 0.f, DeltaSeconds))
		{
			return true;
		}
		Mark.Pin = static_cast<float>(Me.GetMind().Pin); // and once more
	}
	if ((LineIn -= DeltaSeconds) <= 0.f)
	{
		LineIn = 0.3f;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TTPin), false, &Me);
		Params.AddIgnoredActor(ATTGameMode::Get(&Me)->GetPlayerPawn());
		bLine = bGun && Far <= Me.GetFireRange() && TTGlass::Sees(&Me, Here + FVector(0.0, 0.0, 50.0 * Me.GetActorScale3D().Z), Eye - FVector(0.0, 0.0, 20.0), Params);
	}
	Me.bWantsAimPose = bGun;
	Me.AimPitch = static_cast<float>((Eye - Here).Rotation().Pitch);
	const bool bFaces = Me.FaceTowards(Mark.At, DeltaSeconds);
	if (bLine && Mark.Pin > 0.f)
	{
		// Nobody to be seen, but whoever looks out of there now will be sorry.
		Mark.Pin -= DeltaSeconds;
		const ATTGameMode* GM = ATTGameMode::Get(&Me);
		if (bFaces && Me.Now() >= Me.NextShotTime && (!GM->Mission || GM->Mission->ClaimShot(&Me, Me.Skill.Shooters)))
		{
			const FVector At = Eye - FVector(0.0, 0.0, 20.0);
			Me.Attack(nullptr, Far, &At);
		}
		return true;
	}
	if (Cover(Eye, static_cast<float>(TTMind::DuckAgain), DeltaSeconds))
	{
		return true;
	}
	return true; // it keeps an eye on the window
}

bool FTTProwl::Withdraw(const APawn* Target, float DeltaSeconds)
{
	const TTMind::Mind& Mind = Me.GetMind();
	const FVector Eye = Target->GetActorLocation() + FVector(0.0, 0.0, 60.0);
	if (bCovers && FVector::Dist2D(Me.GetActorLocation(), CoverAt) < 70.0)
	{
		bCovers = false; // found: it fights
		Me.SetLow(false);
	}
	return (bCovers || (Me.GetSpec().Gun != TTWeapons::Weapon::Knife && (Me.Health < Mind.Cover * Me.MaxHealth || Me.RoundsInMag <= 0))) && Cover(Eye, static_cast<float>(TTMind::CoverAgain), DeltaSeconds);
}

bool FTTProwl::Cover(const FVector& Eye, float Again, float DeltaSeconds)
{
	const float Now = Me.Now();
	const FVector Here = Me.GetActorLocation();
	if (!bCovers)
	{
		if (Me.GetMind().Cover <= 0.0 || Me.IsZombie() || Me.GetType() == TTWeapons::RobberType::Boss || Now < BraveUntil)
		{
			return false;
		}
		BraveUntil = Now + Again;
		if (!FindCover(Eye, CoverAt, bLow))
		{
			return false;
		}
		bCovers = true;
		CoverUntil = Now + static_cast<float>(TTMind::CoverSeconds + FVector::Dist2D(Here, CoverAt) / 300.0);
	}
	if (Now > CoverUntil)
	{
		bCovers = false;
		Me.SetLow(false);
		Me.RoundsInMag = FMath::Max(Me.RoundsInMag, TTWeapons::Spec(Me.GetSpec().Gun).MagSize);
		return false;
	}
	Me.GetCharacterMovement()->bOrientRotationToMovement = true;
	if (FVector::Dist2D(Here, CoverAt) > (bLow ? 28.0 : 60.0))
	{
		Me.SetLow(false);
		Me.bWantsAimPose = false;
		Me.GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(760.0, Me.GetSpec().RunSpeed * Me.Skill.Speed));
		Me.MoveTowards(CoverAt, DeltaSeconds);
		return true;
	}
	Me.bWantsAimPose = Me.GetSpec().Gun != TTWeapons::Weapon::Knife;
	Me.SetLow(bLow);
	Me.FaceTowards(Eye, DeltaSeconds);
	CoverUntil = FMath::Min(CoverUntil, Now + static_cast<float>(TTMind::CoverSeconds));
	return true;
}

bool FTTProwl::FindCover(const FVector& Eye, FVector& Out, bool& bOutLow) const
{
	ATTHouses* Houses = ATTHouses::Get(&Me);
	const ATTGameMode* GM = ATTGameMode::Get(&Me);
	const FVector Here = Me.GetActorLocation();
	// The chest when it crouches, above or below the middle it has now.
	const double LowTop = TTCover::LowMarks[0] * Me.GetActorScale3D().Z - Me.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TTDuck), false, &Me);
	Params.AddIgnoredActor(GM ? GM->GetPlayerPawn() : nullptr);
	TArray<FVector> Places;
	bool bStraight = false;
	const ATTMazeMission* M = Me.Mission.Get();
	TTMaze::Cell At;
	if (M && M->CellAt(Here, At))
	{
		for (const TTMaze::Cell& C : TTMaze::CellsWithin(M->GetMaze(), At, 2))
		{
			const FVector P = M->CellWorld(C);
			Places.Add(FVector(P.X, P.Y, Here.Z));
		}
	}
	else if (const int32 In = Houses ? Houses->At(Here) : INDEX_NONE; In != INDEX_NONE)
	{
		TTHouse::Home& Home = Houses->HomeOf(In);
		const int32 Level = Houses->LevelAt(In, Here);
		for (const TTLogic::Vec2& P : Home.On(Level).Lie)
		{
			Places.Add(TT::ToVector(P, Here.Z));
		}
		// Or a few steps to the stairs.
		if (Level < Home.Floors())
		{
			Places.Add(TT::ToVector(Home.Flights[Level].Foot(), Here.Z));
		}
		if (Level > 0)
		{
			Places.Add(TT::ToVector(Home.Flights[Level - 1].Top(), Here.Z));
		}
	}
	else
	{
		bStraight = true;
		for (const double Far : {350.0, 700.0, 1200.0})
		{
			for (int32 Side = 0; Side < 8; ++Side)
			{
				const FVector P = Here + FRotator(0.0, 45.0 * Side + 20.0, 0.0).Vector() * Far;
				if (!Houses || Houses->At(P, 60.0) == INDEX_NONE)
				{
					Places.Add(P);
				}
			}
		}
	}
	Places.Sort([&Here](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Here) < FVector::DistSquared2D(B, Here); });
	for (const FVector& P : Places)
	{
		// On their feet where they are out of sight altogether, crouched behind something low.
		const bool bUp = TTGlass::Sees(&Me, Eye, P + FVector(0.0, 0.0, 40.0), Params);
		if ((bUp && TTGlass::Sees(&Me, Eye, P + FVector(0.0, 0.0, LowTop), Params)) || (bStraight && !TTGlass::Sees(&Me, Here, P, Params)))
		{
			continue;
		}
		if (bUp && !bStraight && !TTGlass::Sees(&Me, Here + FVector(0.0, 0.0, 40.0), P + FVector(0.0, 0.0, 40.0), Params))
		{
			continue; // straight there, not round corners
		}
		Out = P;
		bOutLow = bUp;
		return true;
	}
	return false;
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
		const FVector At = TT::ToVector(Lie[FMath::RandRange(0, static_cast<int32>(Lie.size()) - 1)], ProwlStandAt(Level));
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
