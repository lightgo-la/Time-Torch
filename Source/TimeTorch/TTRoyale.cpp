#include "TTRoyale.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimeTorch.h"
#include "TTArt.h"
#include "TTCallLogic.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTPickup.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTHumanAnim.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTZombie.h"
#include "TTZombieLogic.h"

namespace
{
	constexpr double StandingHeight = TTLogic::SidewalkHeight + 96.0;
	const FLinearColor GoodNews(0.6f, 1.f, 0.6f), Bad(1.f, 0.35f, 0.2f), Warm(1.f, 0.7f, 0.25f), News(1.f, 0.75f, 0.2f);
	const FLinearColor RingRests(0.1f, 0.45f, 1.f);
	const TCHAR* ShotOf(TTWeapons::Weapon W)
	{
		static const TCHAR* Shots[] = {TEXT("S_Pistol"), TEXT("S_SMG"), TEXT("S_Shotgun"), TEXT("S_Rifle")};
		return Shots[FMath::Clamp(static_cast<int32>(W), 0, 3)];
	}
}

// ---- one rival -----------------------------------------------------------------------------------

void ATTRival::SetupRival(ATTRoyale* InMatch, const TTRoyale::Rival& R, const TTStory::Difficulty& InSkill)
{
	Match = InMatch;
	Setup(R.Type, TTMaze::Cell(), nullptr, InSkill, R.Number);
	Health = static_cast<float>(R.Health);
	SeeTimer = FMath::FRandRange(0.f, 0.2f);
}

bool ATTRival::SeesPlayer(const APawn* Target) const
{
	float Distance = 0.f;
	return CanSeeTarget(Target, Distance);
}

void ATTRival::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ATTRoyale* M = Match.Get();
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (bDead || !M || !GM || !M->IsOn())
	{
		return;
	}
	TTRoyale::Rival& R = M->GetMatch().Rivals[Number];
	APawn* Player = GM->GetPlayerPawn();
	Health = static_cast<float>(R.Health);
	SeeTimer -= DeltaSeconds;
	if (SeeTimer <= 0.f)
	{
		SeeTimer = 0.2f;
		R.bSeesPlayer = M->IsRunning() && SeesPlayer(Player);
	}

	// In the air, through a window.
	if (IsLeaping())
	{
		R.At = TT::ToVec2(GetActorLocation());
		return;
	}
	// Red lights: it is after the player.
	const bool bHunt = R.Target == TTRoyale::Player, bWas = State == ETTRobberState::Hunt;
	if (bHunt != (State == ETTRobberState::Hunt))
	{
		State = bHunt ? ETTRobberState::Hunt : ETTRobberState::Patrol;
		UpdateLights();
		if (bHunt)
		{
			OnSeen();
		}
	}

	Watch(Player, bHunt && R.bSeesPlayer, DeltaSeconds);

	const TTRoyale::Match& Rules = M->GetMatch();
	if (bHunt && R.bSeesPlayer)
	{
		Prowl.Sees(Player->GetActorLocation());
	}
	R.Keen = Prowl.GetReach();
	const bool bAlive = Player && !GM->GetPlayerCharacter()->IsDead(), bGun = GetSpec().Gun != TTWeapons::Weapon::Knife;
	// Shots from a roof or out of a window: it finds out from where, shoots back, takes cover or goes in, as long as the ring does not call.
	if (bAlive && Prowl.IsBusy() && (R.Target == TTRoyale::Nobody || (bHunt && !R.bSeesPlayer)) && R.FleeUntil < Rules.Time)
	{
		if (Rules.HasTime(R.At) && Prowl.Chase(DeltaSeconds))
		{
			R.At = TT::ToVec2(GetActorLocation());
			return;
		}
		Prowl.Forget();
		M->GetMatch().Stuck(Number); // and on from the nearest corner
	}
	// In the rooms the rules do not say where to step.
	const bool bInHouse = bHunt && R.bSeesPlayer && GM->Houses && GM->Houses->At(GetActorLocation()) != INDEX_NONE;
	if (bInHouse && bGun && Prowl.Withdraw(Player, DeltaSeconds))
	{
		R.At = TT::ToVec2(GetActorLocation());
		return;
	}
	if (R.Target != TTRoyale::Nobody)
	{
		Prowl.End();
	}
	else if (bWas && bAlive)
	{
		Prowl.Seek(Player->GetActorLocation()); // it has lost the player in a house: it looks for them there
	}
	// Whoever runs for its life hides in a house.
	if (!Prowl.IsVisiting() && !IsZombie() && R.FleeUntil > Rules.Time && Hid != R.FleeUntil && Rules.HasTime(R.At, 5.0))
	{
		Hid = R.FleeUntil;
		Prowl.Shelter();
	}
	bWantsAimPose = Prowl.IsRaging() && IsZombie();
	if (Prowl.IsVisiting())
	{
		GetCharacterMovement()->bOrientRotationToMovement = true;
		if (!Rules.HasTime(R.At) || !Prowl.Step(DeltaSeconds))
		{
			Prowl.End();
			M->GetMatch().Stuck(Number); // and on from the nearest corner
		}
		R.At = TT::ToVec2(GetActorLocation());
		return;
	}
	GetCharacterMovement()->bOrientRotationToMovement = R.Target == TTRoyale::Nobody; // steps aside with its eyes on the other one
	if (R.Target != TTRoyale::Nobody)
	{
		const ATTRival* Other = R.Target >= 0 ? M->GetBody(R.Target) : nullptr;
		const FVector At = bHunt && Player ? Player->GetActorLocation() : Other ? Other->GetActorLocation() : TT::ToVector(M->GetMatch().Rivals[FMath::Max(0, R.Target)].At, GetActorLocation().Z);
		const FVector To = At - GetActorLocation();
		AimPitch = static_cast<float>(To.Rotation().Pitch);
		bFaces = FaceTowards(At, DeltaSeconds);
		// The arms of a zombie go up when it comes near.
		bWantsAimPose = bReaches ? To.Size() < 1000.f : GetSpec().Gun != TTWeapons::Weapon::Knife && To.Size() < GetSpec().FireRange;
		AimPitch = bReaches ? 0.f : AimPitch;
	}

	if (bInHouse && bGun && R.Speed <= 0.0)
	{
		Weaves(GetMind().Weave);
	}
	if (R.Speed > 0.0)
	{
		GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(FMath::Min(760.0, R.Speed));
		// Up the stairs behind the player, and down again when the way leads somewhere else.
		const ATTHouses* Houses = GM->Houses;
		const FVector There = Player ? Player->GetActorLocation() : FVector::ZeroVector;
		const bool bSame = bHunt && Player && Houses && Houses->At(There) != INDEX_NONE && Houses->At(TT::ToVector(R.Goal)) == Houses->At(There);
		const FVector Goal = TT::ToVector(R.Goal, bSame ? There.Z : 0.0);
		bHunt ? Prowl.Go(Goal, DeltaSeconds) : MoveTowards(Goal, DeltaSeconds);
		StuckFor = GetVelocity().Size2D() < 0.35 * R.Speed ? StuckFor + DeltaSeconds : FMath::Max(0.f, StuckFor - DeltaSeconds);
		if (StuckFor > 2.5f)
		{
			StuckFor = 0.f;
			M->GetMatch().Stuck(Number);
		}
	}
	R.At = TT::ToVec2(GetActorLocation());
}

void ATTRival::OnFell(float Drop)
{
	if (ATTRoyale* M = Match.Get())
	{
		TTRoyale::Rival& R = M->GetMatch().Rivals[Number];
		R.Health = TTMind::AfterFall(R.Health, R.MaxHealth, Drop);
		Health = static_cast<float>(R.Health);
	}
	Thud(Drop);
}

float ATTRival::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// What they do to each other is up to the rules.
	if (bDead || !Match.IsValid() || DamageAmount <= 0.f || (DamageCauser && DamageCauser->IsA<ATTRobber>()))
	{
		return 0.f;
	}
	Match->Hurt(Number, DamageAmount);
	if (!bDead)
	{
		if (const APawn* Shooter = EventInstigator ? EventInstigator->GetPawn() : nullptr; Shooter && Shooter->IsPlayerControlled())
		{
			Prowl.Struck(Shooter->GetActorLocation());
		}
		Cry(TEXT("Hurt"), static_cast<float>(TTCalls::HurtShare));
	}
	Flinch(DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation() + GetActorForwardVector());
	return DamageAmount;
}

void ATTRival::AttackPlayer(APawn* Target)
{
	if (bDead || !Target || !bFaces) // still turning round
	{
		return;
	}
	LastShot = Now();
	RoundsInMag = 99; // the rules count
	Attack(Target, GetSpec().Gun == TTWeapons::Weapon::Knife ? ReachTo(Target) : static_cast<float>(FVector::Dist(GetActorLocation(), Target->GetActorLocation())));
	if (const ATTHumanBase* Body = Cast<ATTHumanBase>(Target); Body && Body->IsDead())
	{
		Cry(TEXT("Won")); // only people have something to say to that
	}
}

void ATTRival::ShootAt(const FVector& Where, bool bHit)
{
	ATTEffects* FX = ATTEffects::Get(this);
	if (bDead || !FX)
	{
		return;
	}
	LastShot = Now();
	const TTWeapons::Weapon Held = GetSpec().Gun;
	if (Held == TTWeapons::Weapon::Knife)
	{
		PlayAction(ETTAction::Strike, 0.8f);
		OnStrike();
		return;
	}
	ShowShot();
	const FVector From = GetMuzzleLocation(), Aim = bHit ? Where : Where + FMath::VRand() * 130.f;
	FX->Play(ShotOf(Held), From, 0.7f, 0.92f);
	Cry(TEXT("Fire"), static_cast<float>(0.5 * TTCalls::FireShare));
	FX->Tracer(From, Aim, FLinearColor(3.f, 0.4f, 0.2f));
	if (ATTHouses* Houses = ATTHouses::Get(this))
	{
		Houses->GlassOn(From, Aim);
	}
	if (bHit)
	{
		FX->Impact(Aim, (From - Aim).GetSafeNormal(), true);
	}
}

// ---- one of the people ---------------------------------------------------------------------------

ATTPersonRival::ATTPersonRival()
{
	bAndroid = false;
	BodyType = -1;
	ShortSleeves = -1.f;
}

void ATTPersonRival::Become(int32 InWho)
{
	Who = InWho;
	const TTFolk::Dress& Look = TTRoyale::CharacterFor(Who).Look;
	BodyType = Look.Who == 1 ? 1 : 0;
	FaceSeed = Number * 7919 + 13; // the same one each time it comes near
	SkinColor = FMath::Lerp(FLinearColor(0.68f, 0.46f, 0.34f), FLinearColor(0.17f, 0.09f, 0.05f), FMath::FRand());
	DressBody();
	Dress(Look);
	// The clothes tell who it is, but no two are quite the same.
	const FLinearColor Top = ShirtColor * (0.75f + 0.5f * (Number * 7 % 11) / 10.f);
	SetBodyColors(FLinearColor(Top.R, Top.G, Top.B), PantsColor, SkinColor);
}

FString ATTPersonRival::GetVoice() const { return UTF8_TO_TCHAR(TTCalls::PersonVoice(Who).c_str()); }
void ATTPersonRival::OnSeen() { Cry(TEXT("Seen")); }
void ATTPersonRival::OnSwitchedOff()
{
	Cry(TEXT("Down"));
	if (ATTEffects* FX = ATTEffects::Get(this))
	{
		FX->Play(TEXT("S_Thud"), GetActorLocation(), 0.6f);
	}
}

// ---- one of the zombies ---------------------------------------------------------------------------

ATTStoppedRival::ATTStoppedRival()
{
	bAndroid = false;
	bReaches = true;
	BodyType = -1;
	ShortSleeves = -1.f;
}

void ATTStoppedRival::BeginPlay()
{
	FTTStopped::Colour(ShirtColor, PantsColor, SkinColor);
	Super::BeginPlay();
	FTTStopped::AddEyes(this, Head, Eyes);
	UpdateLights();
	MoanIn = FMath::FRandRange(1.f, 9.f);
}

const TTWeapons::RobberSpec& ATTStoppedRival::GetSpec() const { return TTZombie::Spec(Type); }

void ATTStoppedRival::Setup(TTWeapons::RobberType InType, const TTMaze::Cell& InHome, ATTMazeMission* InMission, const TTStory::Difficulty& InSkill, int32 InNumber)
{
	Super::Setup(InType, InHome, InMission, InSkill, InNumber);
	SetGun(ETTGunLook::None);
}

void ATTStoppedRival::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	MoanIn -= DeltaSeconds;
	if (MoanIn <= 0.f && !bDead)
	{
		MoanIn = FMath::FRandRange(5.f, 14.f);
		FTTStopped::Moan(this);
	}
}

void ATTStoppedRival::UpdateLights() { FTTStopped::LightEyes(this, Eyes, State == ETTRobberState::Hunt, State == ETTRobberState::Dead); }
FString ATTStoppedRival::GetVoice() const { return UTF8_TO_TCHAR(TTCalls::ZombieVoice(BodyType == 1)); }
void ATTStoppedRival::OnSeen() { Cry(TEXT("Seen")); }
void ATTStoppedRival::OnStrike() { Recoil = 1.f; FTTStopped::Claw(this); }
void ATTStoppedRival::OnSwitchedOff() { Cry(TEXT("Down")); }

// ---- the match -----------------------------------------------------------------------------------

ATTRoyale::ATTRoyale()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATTRoyale::Introduce(const ATTPlayerCharacter* Player)
{
	// In the first seconds the people nearby call out who they are.
	const int32 N = FMath::CountBits64(static_cast<uint64>(Called));
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (N >= TTScript::IntroMost || Match.Time < TTScript::IntroAfter + N * TTScript::IntroEvery || Match.Time > TTScript::IntroAfter + (TTScript::IntroMost + 2) * TTScript::IntroEvery || !GM->Folk || GM->Folk->GetLine())
	{
		return;
	}
	const FVector Here = Player->GetActorLocation();
	const ATTPersonRival* Best = nullptr;
	double Least = TTScript::IntroReach;
	for (const TWeakObjectPtr<ATTRival>& Body : Bodies)
	{
		const ATTPersonRival* One = Cast<ATTPersonRival>(Body.Get());
		const double Far = One ? FVector::Dist2D(One->GetActorLocation(), Here) : 1e9;
		if (Far < Least && !One->IsDead() && !(Called >> One->GetWho() & 1))
		{
			Least = Far;
			Best = One;
		}
	}
	if (!Best)
	{
		return;
	}
	Called |= 1 << Best->GetWho();
	const FVector Side = Here + (Best->GetActorLocation() - Here).GetSafeNormal2D() * FMath::Min(Least, TTScript::IntroHeard);
	GM->Folk->Speak(nullptr, FString::Printf(TEXT("R%d_Intro1"), Best->GetWho()), UTF8_TO_TCHAR(TTRoyale::CharacterFor(Best->GetWho()).Title), UTF8_TO_TCHAR(TTScript::IntroOf(Best->GetWho())), false, &Side);
}

void ATTRoyale::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!Player || !GM->Story || !GM->Story->HasStarted())
	{
		return;
	}
	if (GM->Story->IsRoyale() != bOn)
	{
		bOn ? End() : Begin();
	}
	if (!bOn)
	{
		return;
	}
	if (bOver)
	{
		// After the last words the menu; closing it starts the next match.
		ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
		const double Since = GetWorld()->GetRealTimeSeconds() - OverAt;
		if (PC && !PC->Menu.IsOpen())
		{
			if (bMenuShown)
			{
				Begin();
				return;
			}
			if ((Since > 3.0 && GM->Story->IsSilent()) || Since > 16.0)
			{
				bMenuShown = true;
				PC->Menu.Open(ETTScreen::Match);
				return;
			}
		}
	}
	else
	{
		Match.PlayerAt = TT::ToVec2(GM->GetPlayerPawn()->GetActorLocation());
	}
	Match.bPlayerThere = !bOver && !Player->IsDead();
	Match.PlayerHealth = Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth());
	ChooseTimer -= DeltaSeconds;
	if (ChooseTimer <= 0.f)
	{
		ChooseTimer = 0.2f;
		ChooseBodies();
	}
	Match.Update(DeltaSeconds);
	Introduce(Player);
	// Those with nothing better to do look into the houses, but nobody whom the ring calls.
	if (!bOver)
	{
		TArray<ATTRobber*> Around;
		for (const TWeakObjectPtr<ATTRival>& Body : Bodies)
		{
			if (Body.IsValid())
			{
				Around.Add(Body.Get());
			}
		}
		Prowlers.Update(this, DeltaSeconds, Around, [this](const ATTRobber& One)
		{
			const TTRoyale::Rival& R = Match.Rivals[One.GetNumber()];
			return R.bHeld && R.Target == TTRoyale::Nobody && R.FleeUntil < Match.Time && R.HeardUntil < Match.Time && Match.HasTime(R.At, 20.0);
		}, 0.5f);
	}
	HandleEvents();
	if (!bOver)
	{
		HurtByRing(DeltaSeconds);
	}
	UpdateRing();
}

void ATTRoyale::Restart()
{
	if (bOn)
	{
		Begin();
	}
}

void ATTRoyale::Clear()
{
	for (const TWeakObjectPtr<ATTRival>& B : Bodies)
	{
		if (B.IsValid())
		{
			B->Destroy();
		}
	}
	Bodies.Reset();
	for (const TWeakObjectPtr<ATTPickup>& T : Things)
	{
		if (T.IsValid())
		{
			T->Destroy();
		}
	}
	Things.Reset();
	if (Fence)
	{
		Fence->ClearInstances();
	}
}

void ATTRoyale::Begin()
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	const UTTProfile* Profile = GM->Story->GetProfile();
	Clear();
	GM->CancelRespawn(); // somebody who had just gone down in the other mode
	bOn = true;
	bOver = bMenuShown = bClosing = false;
	if (Light)
	{
		Light->SetVectorParameterValue(TT::ColorParam(), RingRests); // the last match ended while it closed
	}
	ChooseTimer = Burn = WarnAfter = 0.f;
	Called = 0;

	const uint32 Seed = static_cast<uint32>(FMath::Rand()) * 32768u + static_cast<uint32>(FMath::Rand());
	const TTLogic::Vec2 Start = TTRoyale::StartFor(Seed);
	Match.Begin(Seed, Profile->RoyaleCrowd, Profile->Level, Start);
	Bodies.SetNum(static_cast<int32>(Match.Rivals.size()));
	// Towards the middle of the city, so that the first look goes down a street.
	const FRotator View(0.f, FMath::Abs(Start.X) > FMath::Abs(Start.Y) ? (Start.X > 0.0 ? 180.f : 0.f) : (Start.Y > 0.0 ? -90.f : 90.f), 0.f);
	Player->RespawnAt(TT::ToVector(Start, StandingHeight), View.Yaw);
	Player->ResetWeapons(true);
	GM->Bag.EmptyForMatch();
	for (const TTRoyale::Supply& S : Match.Supplies)
	{
		Things.Add(ATTPickup::SpawnPickup(GetWorld(), TT::ToVector(S.At, TTLogic::SidewalkHeight + 50.0), S.bHealth ? ETTPickupKind::Health : ETTPickupKind::Ammo, S.Gun, S.Amount, 0.f));
	}
	GM->Houses->Clear();
	GM->Story->OnMatchBegins();
	GM->ShowMessage((Match.Zombies ? FString(UTF8_TO_TCHAR(TTRoyale::WhoFor(Match.Crowd).c_str())).ToUpper() : FString::Printf(TEXT("%d RIVALS"), Match.Crowd)) + TEXT(" - FIND A BETTER WEAPON BEFORE THEY FIND YOU"), 5.f, Warm);
	Speak(TTRoyale::Moment::Open, true);
	UE_LOG(LogTimeTorch, Log, TEXT("Battle royale: %d rivals, level %d, seed %u"), Match.Crowd, Match.Level, Seed);
}

void ATTRoyale::End()
{
	Clear();
	bOn = bOver = bMenuShown = false;
	ATTGameMode* GM = ATTGameMode::Get(this);
	GM->Story->HideResult();
	if (ATTPlayerCharacter* Player = GM->GetPlayerCharacter(); Player && GM->City)
	{
		const FTransform Start = GM->City->GetPlayerStart();
		Player->RespawnAt(Start.GetLocation(), static_cast<float>(Start.Rotator().Yaw));
		Player->ResetWeapons(false);
	}
}

int32 ATTRoyale::CountBodies() const
{
	int32 N = 0;
	for (const TWeakObjectPtr<ATTRival>& B : Bodies)
	{
		N += B.IsValid() && !B->IsDead() ? 1 : 0;
	}
	return N;
}

void ATTRoyale::ChooseBodies()
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const TTLogic::Vec2 P = TT::ToVec2(GM->GetPlayerPawn()->GetActorLocation());
	const ATTPlayerCharacter* Hero = GM->GetPlayerCharacter();
	const bool bScoped = Hero && Hero->IsScoped();
	const FVector View = Hero ? FRotator(0.0, Hero->GetControlRotation().Yaw, 0.0).Vector() : FVector::ForwardVector;
	struct FNear { int32 Who; double Far; };
	TArray<FNear> Near;
	for (const TTRoyale::Rival& R : Match.Rivals)
	{
		// Who has a body keeps it a little longer, so that nobody flickers at the border.
		const TTLogic::Vec2 To = R.At - P;
		double Far = To.Length() * (R.bHeld ? 0.88 : 1.0), Most = TTRoyale::BodyRange;
		if (const double Ahead = To.X * View.X + To.Y * View.Y; bScoped && Ahead > 0.0 && FMath::Abs(To.X * View.Y - To.Y * View.X) < Ahead * 0.35 + 300.0)
		{
			// Seen through the telescope they come first, and from further away.
			Most = TTRoyale::ScopeRange;
			Far = Far < Most ? Far * 0.4 : Far;
		}
		if (!R.bDead && Far < Most)
		{
			// In a large crowd there are not enough bodies for all: first those in the same street, then those behind the houses.
			Near.Add({R.Number, Far * (TTRoyale::Sees(P, R.At) ? 1.0 : 1.6)});
		}
	}
	Near.Sort([](const FNear& A, const FNear& B) { return A.Far < B.Far; });
	Near.SetNum(FMath::Min(Near.Num(), TTRoyale::BodiesFor(Match.Crowd)));
	TArray<bool> Wanted;
	Wanted.Init(false, Bodies.Num());
	for (const FNear& N : Near)
	{
		Wanted[N.Who] = true;
	}
	for (int32 K = 0; K < Bodies.Num(); ++K)
	{
		ATTRival* Body = Bodies[K].Get();
		if (Body && !Body->IsDead() && !Wanted[K])
		{
			Body->Destroy();
			Bodies[K].Reset();
		}
	}
	const TTStory::Difficulty Skill = TTStory::ForVault(1, Match.Level);
	int32 New = 0;
	for (const FNear& N : Near)
	{
		TTRoyale::Rival& R = Match.Rivals[N.Who];
		// A few at a time, the nearest first: a whole street full of new bodies would stop the picture.
		if (!Bodies[N.Who].IsValid() && New < 4)
		{
			++New;
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
			const FRotator Look(0.f, FMath::RadiansToDegrees(FMath::Atan2(R.Face.Y, R.Face.X)), 0.f);
			// Something stands there: the rules go on moving it, and the next time it works.
			if (ATTRival* Body = GetWorld()->SpawnActor<ATTRival>(R.bZombie ? ATTStoppedRival::StaticClass() : R.Who >= 0 ? ATTPersonRival::StaticClass() : ATTRival::StaticClass(), TT::ToVector(R.At, StandingHeight), Look, Params))
			{
				Body->SetupRival(this, R, Skill);
				if (ATTPersonRival* Person = Cast<ATTPersonRival>(Body))
				{
					Person->Become(R.Who);
				}
				Bodies[N.Who] = Body;
			}
		}
	}
	for (TTRoyale::Rival& R : Match.Rivals)
	{
		R.bHeld = !R.bDead && Bodies[R.Number].IsValid();
		R.bSeesPlayer &= R.bHeld;
	}
}

void ATTRoyale::Noise(const FVector& Where)
{
	if (IsRunning())
	{
		Match.Noise(TT::ToVec2(Where));
		// Shots out of a house: some of those around want to know who that is.
		for (const TWeakObjectPtr<ATTRival>& Body : Bodies)
		{
			ATTRival* One = Body.Get();
			if (One && !One->IsDead() && Match.Rivals[One->GetNumber()].Target == TTRoyale::Nobody && !One->Prowl.IsBusy() && TTMind::IsOneOf(One->GetNumber() + 5, One->GetMind().Storm)
				&& FVector::Dist2D(One->GetActorLocation(), Where) < Match.GetSkill().Hearing)
			{
				One->Prowl.Hear(Where);
			}
		}
	}
}

void ATTRoyale::Hurt(int32 Who, float Damage)
{
	if (bOn && Bodies.IsValidIndex(Who))
	{
		Match.Hurt(Who, Damage, TTRoyale::Player);
		HandleEvents();
	}
}

void ATTRoyale::HandleEvents()
{
	const std::vector<TTRoyale::Happening> Now = MoveTemp(Match.Events);
	Match.Events.clear();
	for (const TTRoyale::Happening& E : Now)
	{
		Happened(E);
	}
}

void ATTRoyale::Happened(const TTRoyale::Happening& E)
{
	using TTRoyale::Event;
	ATTGameMode* GM = ATTGameMode::Get(this);
	switch (E.What)
	{
	case Event::AtPlayer:
		if (ATTRival* Body = GetBody(E.Who); Body && !bOver)
		{
			Body->AttackPlayer(GM->GetPlayerPawn());
		}
		break;
	case Event::Shot:
		if (ATTRival* Body = GetBody(E.Who))
		{
			const ATTRival* Other = GetBody(E.Whom);
			if (Other && E.bHit)
			{
				Other->Cry(TEXT("Hurt"), static_cast<float>(0.5 * TTCalls::HurtShare));
			}
			Body->ShootAt(Other ? Other->GetActorLocation() + FVector(0.f, 0.f, 25.f) : TT::ToVector(Match.Rivals[E.Whom].At, StandingHeight + 25.0), E.bHit);
		}
		else
		{
			DistantShot(Match.Rivals[E.Who]);
		}
		break;
	case Event::Down:
		if (const ATTRival* By = E.Whom >= 0 ? GetBody(E.Whom) : nullptr)
		{
			By->Cry(TEXT("Won"), 0.4f);
		}
		if (ATTRival* Body = GetBody(E.Who))
		{
			Body->Die(E.Whom == TTRoyale::Player ? GetWorld()->GetFirstPlayerController() : nullptr);
		}
		LeaveBehind(Match.Rivals[E.Who]);
		if (E.Whom == TTRoyale::Player && !bOver)
		{
			GM->ShowMessage(FString::Printf(TEXT("%d %s - %d LEFT"), Match.PlayerOut, *FString(TTRoyale::OutWord(Match.Crowd)).ToUpper(), Match.Alive), 1.6f, GoodNews);
		}
		break;
	case Event::Closes:
		if (!bOver)
		{
			GM->ShowMessage(TEXT("THE RING IS CLOSING"), 3.f, News);
			if (GM->Effects)
			{
				GM->Effects->Play2D(TEXT("S_RingWarn"), 0.8f);
			}
			if (E.Who < 3)
			{
				Speak(TTRoyale::Moment::Ring, false);
			}
		}
		break;
	case Event::Ten:
	case Event::Last:
		if (!bOver)
		{
			GM->ShowMessage(E.What == Event::Ten ? TEXT("TEN RIVALS LEFT") : TEXT("ONE LEFT"), 2.5f, News);
			Speak(E.What == Event::Ten ? TTRoyale::Moment::Ten : TTRoyale::Moment::Last, true);
		}
		break;
	case Event::Won:
		if (!bOver)
		{
			Speak(TTRoyale::Moment::Won, true);
			Finish();
		}
		break;
	}
}

void ATTRoyale::DistantShot(const TTRoyale::Rival& R)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const TTWeapons::Weapon W = TTRoyale::SpecOf(R).Gun;
	if (GM->Effects && W != TTWeapons::Weapon::Knife && (R.At - TT::ToVec2(GM->GetPlayerPawn()->GetActorLocation())).Length() < 16000.0)
	{
		GM->Effects->Play(ShotOf(W), TT::ToVector(R.At, StandingHeight), 0.7f, 0.92f, true);
	}
}

void ATTRoyale::LeaveBehind(const TTRoyale::Rival& R)
{
	const TTRoyale::Supply L = TTRoyale::LootOf(R);
	Things.RemoveAll([](const TWeakObjectPtr<ATTPickup>& T) { return !T.IsValid(); });
	if (L.Amount > 0) // not every zombie had something in the pockets
	{
		Things.Add(ATTPickup::SpawnPickup(GetWorld(), TT::ToVector(R.At, TTLogic::SidewalkHeight + 50.0), L.bHealth ? ETTPickupKind::Health : ETTPickupKind::Ammo, L.Gun, L.Amount, 90.f));
	}
	if (const ATTGameMode* GM = ATTGameMode::Get(this); GM && GM->Story)
	{
		GM->Story->MaybeDropClothes(TT::ToVector(R.At, TTLogic::SidewalkHeight + 50.0) + FVector(-90.f, 0.f, 0.f));
	}
}

void ATTRoyale::HurtByRing(float DeltaSeconds)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	if (!Player || Player->IsDead() || !IsPlayerOutside())
	{
		return;
	}
	Burn += DeltaSeconds;
	if (Burn < 0.5f)
	{
		return;
	}
	const float Damage = static_cast<float>(Match.Circle.Hurt) * Burn;
	Burn = 0.f;
	const float RealNow = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	if (RealNow > WarnAfter)
	{
		WarnAfter = RealNow + 4.f;
		GM->ShowMessage(TEXT("OUTSIDE THE RING - RUN"), 2.f, Bad);
	}
	Player->TakeDamage(Damage, FDamageEvent(), nullptr, nullptr); // also inside a car
}

void ATTRoyale::OnPlayerDown()
{
	if (!IsRunning())
	{
		return;
	}
	Match.PlayerFalls();
	ATTGameMode::Get(this)->ShowMessage(FString::Printf(TEXT("PLACE %d OF %d"), Match.Place, Match.Crowd + 1), 4.f, Bad);
	Speak(TTRoyale::Moment::Out, true);
	Finish();
}

void ATTRoyale::Finish()
{
	bOver = true;
	OverAt = GetWorld()->GetRealTimeSeconds();
	ATTGameMode::Get(this)->Story->OnMatchOver(Match.Place, Match.Crowd, Match.PlayerOut, Match.Level, static_cast<float>(Match.Time));
}

void ATTRoyale::Speak(TTRoyale::Moment Moment, bool bInterrupt)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	GM->Story->Speak(TTRoyale::LinesFor(Moment, Said[static_cast<int32>(Moment)]++), bInterrupt);
}

bool ATTRoyale::IsPlayerOutside() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	return bOn && Pawn && Match.IsOutside(TT::ToVec2(Pawn->GetActorLocation()));
}

float ATTRoyale::GetWay(const FVector& From, FVector& Out) const
{
	const TTLogic::Vec2 P = TT::ToVec2(From);
	const double Far = Match.WayToRing(P);
	if (Far > 0.0)
	{
		const TTLogic::Vec2 Away = P - Match.Circle.NextMiddle;
		Out = TT::ToVector(Match.Circle.NextMiddle + Away * ((Match.Circle.NextRadius - 400.0) / Away.Length()), StandingHeight);
	}
	return static_cast<float>(Far);
}

FString ATTRoyale::GetObjectiveText() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM->GetPlayerPawn();
	if (bOver)
	{
		return Match.Place == 1 ? TEXT("The last one standing") : TEXT("The match goes on without you");
	}
	FVector Unused;
	const int32 Far = Pawn ? FMath::RoundToInt32(GetWay(Pawn->GetActorLocation(), Unused) / 100.f) : 0, Left = FMath::CeilToInt32(Match.Circle.Left);
	if (IsPlayerOutside())
	{
		return FString::Printf(TEXT("GET INTO THE RING - %d m"), Far);
	}
	if (Match.Circle.Stage >= TTRoyale::Stages)
	{
		return TEXT("The ring stands still - finish it");
	}
	if (Match.Circle.bCloses)
	{
		return Far > 0 ? FString::Printf(TEXT("The ring is closing - run %d m"), Far) : FString::Printf(TEXT("The ring is closing - you are safe (%d s)"), Left);
	}
	return FString::Printf(TEXT("The ring closes in %d s"), Left) + (Far > 0 ? FString::Printf(TEXT(" - %d m to go"), Far) : FString());
}

void ATTRoyale::GetContacts(TArray<FVector>& Others, TArray<FVector>& Hunters) const
{
	const bool bAll = TTStory::LevelFor(Match.Level).Tactics == 0;
	for (const TWeakObjectPtr<ATTRival>& B : Bodies)
	{
		if (B.IsValid() && !B->IsDead())
		{
			if (B->IsHunting())
			{
				Hunters.Add(B->GetActorLocation());
			}
			else if (bAll || B->IsLoud())
			{
				Others.Add(B->GetActorLocation());
			}
		}
	}
}

// ---- the ring ------------------------------------------------------------------------------------

void ATTRoyale::UpdateRing()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	if (!Fence)
	{
		Light = TTArt::Make(this, TEXT("M_Solid"), RingRests, {0.4f, 0.f, 9.f});
		Fence = TTArt::Layer(this, TEXT("Ring"), LoadObject<UStaticMesh>(nullptr, TT::CylinderPath()), Light, false);
		Fence->SetCastShadow(false);
	}
	if (Match.Circle.bCloses != bClosing)
	{
		bClosing = Match.Circle.bCloses;
		Light->SetVectorParameterValue(TT::ColorParam(), bClosing ? FLinearColor(1.f, 0.24f, 0.05f) : RingRests);
	}
	constexpr int32 NearCount = 60, FarCount = 72;
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const double Radius = Match.Circle.Radius, Gap = 500.0 / Radius;
	const FVector Middle = TT::ToVector(Match.Circle.Middle);
	const double Angle = FMath::Atan2(Eye.Y - Middle.Y, Eye.X - Middle.X);
	const int32 Around = FMath::Min(NearCount, FMath::FloorToInt32(UE_TWO_PI / Gap));
	TArray<FTransform> Posts;
	Posts.Reserve(NearCount + FarCount);
	// The cylinder of the engine is 1 m wide and high.
	auto Add = [&](double A, double Wide, double Tall)
	{
		Posts.Add(FTransform(FQuat::Identity, Middle + FVector(FMath::Cos(A) * Radius, FMath::Sin(A) * Radius, Tall * 50.0), FVector(Wide, Wide, Tall)));
	};
	for (int32 K = 0; K < NearCount; ++K)
	{
		// The posts keep their places while the player walks along them.
		Add((FMath::RoundToDouble(Angle / Gap) + K - NearCount / 2) * Gap, K < Around ? 0.13 : 0.0, 14.0);
	}
	for (int32 K = 0; K < FarCount; ++K)
	{
		const double A = UE_TWO_PI * K / FarCount;
		const FVector At = Middle + FVector(FMath::Cos(A), FMath::Sin(A), 0.0) * Radius;
		// High ones show from afar where it is; near ones would only be in the way.
		Add(A, Radius > 3000.0 && FVector::Dist2D(At, Eye) > 9000.0 ? 1.1 : 0.0, 75.0);
	}
	if (Fence->GetInstanceCount() != Posts.Num())
	{
		Fence->ClearInstances();
		Fence->AddInstances(Posts, false, true);
	}
	else
	{
		Fence->BatchUpdateInstancesTransforms(0, Posts, true, true, true);
	}
}
