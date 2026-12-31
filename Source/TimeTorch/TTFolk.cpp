#include "TTFolk.h"

#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "TTCallLogic.h"
#include "TTCityGenerator.h"
#include "TTEffects.h"
#include "TTErrands.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTHumanAnim.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTPoliceOfficer.h"
#include "TTProfile.h"
#include "TTRobber.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTTrafficManager.h"
#include "TTWantedSystem.h"

namespace
{
	/** People come to the houses this near, and leave those that are farther away than the second distance. */
	constexpr double ComeWithin = 2800.0, LeaveBeyond = 4400.0;
	constexpr double PlayWithin = 8000.0, PlayBeyond = 9500.0;
	constexpr int32 MostPeople = 16;
	/** The middle of a standing person above the floor. */
	constexpr double FolkStanding = 92.0;
	/** More than any house has. */
	constexpr int32 MostFloors = 64;

	double FloorOf(int32 Level) { return ATTCityGenerator::RoomFloor + FolkStanding + Level * TTHouse::Storey; }
	const FLinearColor MoneyColor(0.5f, 1.f, 0.5f);
}

// ---- somebody with a place of their own --------------------------------------------------------

ATTGuest* ATTGuest::SpawnGuest(UWorld* World, ETTTask Task, int32 House, int32 Level, TTFolk::Role Job, const FVector& Post, float Yaw, const TTFolk::Dress* Dress)
{
	ATTGuest* G = World->SpawnActorDeferred<ATTGuest>(ATTGuest::StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), Post), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!G)
	{
		return nullptr;
	}
	const ATTHouses* Houses = ATTHouses::Get(World);
	const bool bKeeper = Task == ETTTask::Keeper;
	const TTHouse::House* H = Houses && House != INDEX_NONE ? &Houses->GetHouse(House) : nullptr;
	const TTFolk::Dress& Look = Dress ? *Dress : bKeeper && H ? TTFolk::KeeperOf(TTHouse::KindOf(*H)).Look : TTFolk::CharacterOf(Job).Look;
	G->Task = Task;
	G->House = House;
	G->Level = Level;
	G->Post = Post;
	G->PostYaw = G->LookYaw = Yaw;
	G->Front = bKeeper && H ? TT::ToVector(TTHouse::KeeperAt(*H).Front, Post.Z) : Post;
	G->Wait = FMath::FRandRange(2.f, 10.f);
	G->BodyType = Look.Who == 0 ? -1 : Look.Who == 1 ? 1 : 0;
	G->FinishSpawning(FTransform(FRotator(0.f, Yaw, 0.f), Post));
	const float Skin = FMath::FRand();
	G->SetBodyColors(FLinearColor::MakeFromHSV8(static_cast<uint8>(FMath::RandRange(0, 255)), static_cast<uint8>(FMath::RandRange(60, 200)), static_cast<uint8>(FMath::RandRange(60, 220))),
		FLinearColor::MakeFromHSV8(static_cast<uint8>(FMath::RandRange(0, 255)), static_cast<uint8>(FMath::RandRange(20, 120)), static_cast<uint8>(FMath::RandRange(30, 140))),
		FMath::Lerp(FLinearColor(0.68f, 0.46f, 0.34f), FLinearColor(0.17f, 0.09f, 0.05f), Skin));
	G->Become(Job, Look);
	G->State = ETTPedState::Idle;
	if (Task != ETTTask::Guest)
	{
		G->GetCharacterMovement()->MaxWalkSpeed = 200.f;
	}
	if (bKeeper)
	{
		G->GetCharacterMovement()->DisableMovement();
	}
	return G;
}

void ATTGuest::Face(float Yaw, float DeltaSeconds)
{
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Yaw, 0.f), DeltaSeconds, 6.f));
}

void ATTGuest::Tick(float DeltaSeconds)
{
	if (bReleased && House == INDEX_NONE)
	{
		ATTPedestrian::Tick(DeltaSeconds);
		return;
	}
	ATTHumanBase::Tick(DeltaSeconds);
	const bool bHides = Task == ETTTask::Keeper && State == ETTPedState::Flee && !IsDead() && !IsDown();
	if (const float Now = FMath::FInterpConstantTo(Duck, bHides ? 72.f : 0.f, DeltaSeconds, bHides ? 260.f : 120.f); Now != Duck)
	{
		Duck = Now;
		GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f - Duck));
	}
	if (IsDead() || IsDown())
	{
		Strum(false);
		return;
	}
	StateTime += DeltaSeconds;
	if (State == ETTPedState::Flee)
	{
		Flee(DeltaSeconds);
	}
	else if (TalkLeft > 0.f)
	{
		TickTalk(DeltaSeconds);
	}
	else
	{
		Live(DeltaSeconds);
	}
	Strum(IsPlaying());
}

void ATTGuest::Flee(float DeltaSeconds)
{
	if (StateTime > 8.f)
	{
		State = ETTPedState::Idle;
		SetTalking(0.f);
		GetCharacterMovement()->MaxWalkSpeed = Task == ETTTask::Guest ? WalkSpeed : 200.f;
		bGoes = false;
		Wait = 1.f;
		return;
	}
	if (Task == ETTTask::Keeper || (Task == ETTTask::Errand && House != INDEX_NONE))
	{
		return; // behind the counter, or in the corner of a room
	}
	if (Task == ETTTask::Busker || Task == ETTTask::Errand)
	{
		bAway = true;
		TickFlee(DeltaSeconds);
		return;
	}
	if (!bGoes)
	{
		// To the place that is the farthest from the noise.
		double Most = -1.0;
		for (const TTLogic::Vec2& P : ATTHouses::Get(this)->HomeOf(House).On(Level).Lie)
		{
			if (const double Far = (P - TT::ToVec2(FleeFrom)).Length(); Far > Most)
			{
				Most = Far;
				Goal = TT::ToVector(P, FloorOf(Level));
			}
		}
		bGoes = true;
	}
	if (FVector::Dist2D(Goal, GetActorLocation()) > 70.0)
	{
		MoveTowards(Goal, DeltaSeconds);
	}
}

void ATTGuest::Live(float DeltaSeconds)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (Task == ETTTask::Keeper)
	{
		float Yaw = PostYaw;
		if (Player && !Player->IsInVehicle() && GM->Folk && GM->Folk->GetInside() == House && FMath::Abs(Player->GetActorLocation().Z - GetActorLocation().Z) < 170.0)
		{
			const float To = static_cast<float>((Player->GetActorLocation() - GetActorLocation()).Rotation().Yaw);
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(PostYaw, To)) < 75.f)
			{
				Yaw = To;
			}
		}
		Face(Yaw, DeltaSeconds);
		return;
	}
	if (Task == ETTTask::Busker || Task == ETTTask::Errand)
	{
		if (FVector::Dist2D(Post, GetActorLocation()) > (bAway ? 45.0 : 90.0))
		{
			bAway = true;
			MoveTowards(Post, DeltaSeconds);
		}
		else
		{
			bAway = false;
			const FVector To = Player ? Player->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
			Face(bLooksAtPlayer && Player && To.Size2D() < 1400.0 && FMath::Abs(To.Z) < 170.0 ? static_cast<float>(To.Rotation().Yaw) : PostYaw, DeltaSeconds);
		}
		return;
	}
	if (bGoes)
	{
		const float Left = MoveTowards(Goal, DeltaSeconds);
		Held = GetVelocity().Size2D() < 20.f ? Held + DeltaSeconds : 0.f;
		if (Left < 60.f || Held > 1.5f)
		{
			bGoes = false;
			Held = 0.f;
			Wait = FMath::FRandRange(4.f, 13.f);
			LookYaw = FMath::FRandRange(0.f, 360.f);
		}
		return;
	}
	if ((Wait -= DeltaSeconds) > 0.f)
	{
		Face(LookYaw, DeltaSeconds);
		return;
	}
	// The next place where something lies, now and then the counter; not where somebody else goes.
	ATTHouses* Houses = ATTHouses::Get(this);
	const std::vector<TTLogic::Vec2>& Lie = Houses->HomeOf(House).On(Level).Lie;
	const TTLogic::Vec2 To = Level == 0 && FMath::FRand() < 0.3f ? TTHouse::KeeperAt(Houses->GetHouse(House)).Front : Lie.empty() ? TT::ToVec2(Post) : Lie[FMath::RandRange(0, static_cast<int32>(Lie.size()) - 1)];
	Goal = TT::ToVector(To, FloorOf(Level));
	for (const TWeakObjectPtr<ATTGuest>& G : GM->Folk->GetPeople())
	{
		if (G.IsValid() && G != this && G->bGoes && FVector::Dist2D(G->Goal, Goal) < 100.0)
		{
			Wait = 1.f;
			return;
		}
	}
	bGoes = true;
}

void ATTGuest::Release()
{
	bReleased = true;
	bLooksAtPlayer = false;
	if (House == INDEX_NONE)
	{
		GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
		if (IsCalm())
		{
			ResumeWalkingNearby();
		}
	}
}

FString ATTGuest::CallOf(const FString& Moment) const
{
	const ATTHouses* Houses = Task == ETTTask::Keeper && House != INDEX_NONE ? ATTHouses::Get(this) : nullptr;
	if (!Houses)
	{
		return Super::CallOf(Moment);
	}
	return UTF8_TO_TCHAR(TTFolk::KeeperOf(TTHouse::KindOf(Houses->GetHouse(House))).Voice) + (Moment == TEXT("Boom") ? FString(TEXT("Fear")) : Moment);
}

void ATTGuest::Panic(const FVector& Source, float Seconds)
{
	const bool bNew = State != ETTPedState::Flee;
	Super::Panic(Source, Seconds);
	if (!IsDead())
	{
		TalkLeft = 0.f;
		bGoes = bGoes && !bNew;
	}
}

void ATTGuest::Strum(bool bOn)
{
	if (Task != ETTTask::Busker)
	{
		return;
	}
	if (UTTHumanAnim* Anim = Cast<UTTHumanAnim>(GetMesh()->GetAnimInstance()))
	{
		// As in the browser edition: the left hand changes the chord now and then, the right one goes up and down.
		const double T = GetWorld()->GetTimeSeconds();
		Hands[0] = {0.24, 0.24 + 0.03 * FMath::Sin(FMath::FloorToDouble(T / 1.8) * 2.1), -0.29, -0.25, 1.0, -0.75, -60.0};
		Hands[1] = {0.25, -0.14, -0.33 + 0.045 * FMath::Sin(T * 9.5), -0.3, 1.0, -0.35, 30.0};
		Anim->Pose.Arms[0] = bOn ? &Hands[0] : nullptr;
		Anim->Pose.Arms[1] = bOn ? &Hands[1] : nullptr;
	}
}

// ---- all of them -------------------------------------------------------------------------------

ATTFolk::ATTFolk()
{
	PrimaryActorTick.bCanEverTick = true;
	for (int32 I = 0; I < TTLogic::Blocks; ++I)
	{
		for (int32 J = 0; J < TTLogic::Blocks; ++J)
		{
			if (TTMap::IsOpenGround(I, J))
			{
				Stands.push_back(TTFolk::BuskerAt(I, J));
			}
		}
	}
}

ATTFolk* ATTFolk::Get(const UObject* WorldContext)
{
	const ATTGameMode* GM = ATTGameMode::Get(WorldContext);
	return GM ? GM->Folk.Get() : nullptr;
}

bool ATTFolk::IsOpen() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return GM && GM->Story && GM->Houses && !GM->Story->IsCityEmpty();
}

int32 ATTFolk::GetMoney() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return GM && GM->Story && GM->Story->GetProfile() ? GM->Story->GetProfile()->Money : 0;
}

void ATTFolk::Earn(int32 Amount, bool bQuiet, bool bAlways)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	if (!GM || !GM->Story || !GM->Story->GetProfile() || (GM->Story->IsRoyale() && !bAlways) || Amount == 0)
	{
		return;
	}
	UTTProfile* Profile = GM->Story->GetProfile();
	Profile->Money = TTFolk::Purse(Profile->Money, Amount);
	if (Amount > TTFolk::ForMachine)
	{
		Profile->Save();
	}
	if (!bQuiet)
	{
		GM->ShowMessage(FString::Printf(TEXT("+$%d"), Amount), 1.4f, MoneyColor);
		if (GM->Effects)
		{
			GM->Effects->Play2D(TEXT("S_Cash"), 0.7f);
		}
	}
}

void ATTFolk::Fill()
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM->GetPlayerPawn();
	ATTHouses* Houses = GM->Houses;
	const FVector Here = Pawn->GetActorLocation();
	const bool bOpen = IsOpen();
	const auto Far = [&](int32 House) { return FVector::Dist2D(TT::ToVector(Houses->GetHouse(House).At), Here); };
	const int32 Mine = Inside == INDEX_NONE ? 0 : Houses->LevelAt(Inside, Here);
	// On the ground floor of all houses near the player, and on the floors around the one the player is on.
	const auto Stays = [&](int32 House, int32 Level) { return bOpen && (Level == 0 ? House == Inside || Far(House) < LeaveBeyond : House == Inside && FMath::Abs(Level - Mine) <= 2); };
	for (int32 K = People.Num() - 1; K >= 0; --K)
	{
		ATTGuest* G = People[K].Get();
		if (!G || !(G->GetHouse() == INDEX_NONE ? bOpen && FVector::Dist2D(G->GetActorLocation(), Here) < PlayBeyond : Stays(G->GetHouse(), G->GetLevel())))
		{
			if (G)
			{
				G->Destroy();
			}
			People.RemoveAtSwap(K);
		}
	}
	for (auto It = Came.CreateIterator(); It; ++It)
	{
		if (!Stays(It.Key() / MostFloors, It.Key() % MostFloors))
		{
			It.RemoveCurrent();
		}
	}
	if (!bOpen)
	{
		return;
	}
	// A few at a time, so that no picture takes longer than the others.
	int32 Budget = 2;
	const auto Add = [&](ATTGuest* G)
	{
		--Budget;
		if (G)
		{
			People.Add(G);
		}
	};
	// Everybody comes once: who was hurt is not replaced before the player has gone away.
	const auto Invite = [&](int32 House, int32 Level)
	{
		if (GM->Tale && GM->Tale->IsEmpty(House, Level))
		{
			return;
		}
		const TTHouse::Kind Kind = TTHouse::LookOf(Houses->GetHouse(House), Level);
		int32& Count = Came.FindOrAdd(House * MostFloors + Level);
		const int32 Keepers = Level ? 0 : 1;
		for (; Count < TTFolk::Guests(Kind, Level) + Keepers && Budget > 0; ++Count)
		{
			if (Count < Keepers)
			{
				const TTHouse::Post P = TTHouse::KeeperAt(Houses->GetHouse(House));
				Add(ATTGuest::SpawnGuest(GetWorld(), ETTTask::Keeper, House, 0, TTFolk::Role::Citizen, TT::ToVector(P.At, FloorOf(0)), P.Turn * 90.f));
				continue;
			}
			const int32 K = Count - Keepers;
			const std::vector<TTLogic::Vec2>& Lie = Houses->HomeOf(House).On(Level).Lie;
			if (!Lie.empty())
			{
				const TTLogic::Vec2 At = Lie[K % Lie.size()] + TTLogic::Vec2(K % 2 ? 50.0 : 0.0, 40.0);
				Add(ATTGuest::SpawnGuest(GetWorld(), ETTTask::Guest, House, Level, TTFolk::GuestOf(Kind, K + Number++), TT::ToVector(At, FloorOf(Level)), FMath::FRandRange(0.f, 360.f)));
			}
		}
	};
	if (Inside != INDEX_NONE)
	{
		Invite(Inside, 0);
		for (int32 Level = FMath::Max(1, Mine - 1); Level <= FMath::Min(Mine + 1, Houses->GetFloorsBuilt(Inside) - 1); ++Level)
		{
			Invite(Inside, Level);
		}
	}
	TArray<int32> Next;
	for (int32 K = 0; K < Houses->Num(); ++K)
	{
		if (K != Inside && Far(K) < ComeWithin)
		{
			Next.Add(K);
		}
	}
	Next.Sort([&](int32 A, int32 B) { return Far(A) < Far(B); });
	for (const int32 K : Next)
	{
		if (Budget > 0 && People.Num() < MostPeople)
		{
			Invite(K, 0);
		}
	}
	for (const TTHouse::Post& P : Stands)
	{
		const FVector At = TT::ToVector(P.At, FloorOf(0));
		if (Budget > 0 && FVector::Dist2D(At, Here) < PlayWithin && !People.ContainsByPredicate([&](const TWeakObjectPtr<ATTGuest>& G) { return G->GetTask() == ETTTask::Busker && FVector::Dist2D(G->GetPost(), At) < 100.0; }))
		{
			Add(ATTGuest::SpawnGuest(GetWorld(), ETTTask::Busker, INDEX_NONE, 0, TTFolk::Role::Busker, At, P.Turn * 90.f));
		}
	}
}

void ATTFolk::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const APawn* Pawn = GM ? GM->GetPlayerPawn() : nullptr;
	if (!Pawn || !GM->Story || !GM->Story->GetProfile() || !GM->Houses || GM->Houses->Num() == 0)
	{
		return;
	}
	const float RealSeconds = DeltaSeconds / FMath::Max(0.01f, GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation());
	Clock += RealSeconds;
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	const int32 Now = IsOpen() && GM->Story->HasStarted() && Player && !Player->IsInVehicle() ? GM->Houses->At(Pawn->GetActorLocation()) : INDEX_NONE;
	if (Now != Inside)
	{
		Inside = Now;
		EnteredAt = Clock;
		if (Inside != INDEX_NONE && GM->Effects)
		{
			GM->Effects->Play(TEXT("S_Bell"), Pawn->GetActorLocation(), 0.5f);
		}
	}
	if ((FillTimer -= RealSeconds) <= 0.f)
	{
		FillTimer = 0.15f;
		Fill();
	}
	Greet(RealSeconds);
	Remark(RealSeconds);
	Banter(RealSeconds);
	PlayGuitar();
}

void ATTFolk::Remark(float RealSeconds)
{
	if ((Quiet -= RealSeconds) > 0.f)
	{
		return;
	}
	Quiet = 0.4f;
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	if (!Player || !IsOpen() || Player->IsDead() || Player->IsInVehicle() || GetLine() || !GM->Effects || GM->Effects->IsRadioBusy() || (GM->Wanted && GM->Wanted->GetWantedLevel() > 0))
	{
		return;
	}
	const FVector Here = Player->GetActorLocation();
	ATTPedestrian* Best = nullptr;
	double Least = 1.0e9;
	for (TActorIterator<ATTPedestrian> It(GetWorld()); It; ++It)
	{
		const ATTPoliceOfficer* Officer = Cast<ATTPoliceOfficer>(*It);
		const ATTGuest* Guest = Cast<ATTGuest>(*It);
		const double Far = FVector::Dist2D(It->GetActorLocation(), Here);
		if (Far > (Officer ? TTCalls::ChatReach : TTCalls::PassReach) || Far >= Least || FMath::Abs(It->GetActorLocation().Z - Here.Z) > 170.0 || It->IsDead() || It->IsDown() || It->GetState() == ETTPedState::Flee || It->IsTalking()
			|| Clock - It->PassedAt < TTCalls::PassAgain || (Officer && !Officer->IsOnPatrol()) || (Guest && (Guest->GetTask() == ETTTask::Keeper || Guest->GetTask() == ETTTask::Errand)))
		{
			continue;
		}
		Least = Far;
		Best = *It;
	}
	if (Best)
	{
		Best->PassedAt = Clock;
		Quiet = FMath::FRandRange(static_cast<float>(TTCalls::PassLeast), static_cast<float>(TTCalls::PassMost));
		Best->Shout(Best->IsA<ATTPoliceOfficer>() ? TEXT("Chat") : TEXT("Pass"));
		Best->Speaks(1.4f);
	}
}

void ATTFolk::WallFell(int32 House) const
{
	for (const TWeakObjectPtr<ATTGuest>& G : People)
	{
		if (G.IsValid() && G->GetTask() == ETTTask::Keeper && G->GetHouse() == House && !G->IsDead() && !G->IsDown())
		{
			G->Shout(TEXT("Wall"));
			return;
		}
	}
}

void ATTFolk::Greet(float RealSeconds)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const FVector Here = GM->GetPlayerPawn()->GetActorLocation();
	if (Inside == INDEX_NONE)
	{
		if (Greeted != INDEX_NONE && FVector::Dist2D(TT::ToVector(GM->Houses->GetHouse(Greeted).At), Here) > 2500.0)
		{
			Greeted = INDEX_NONE;
		}
		return;
	}
	if (Greeted == Inside || Clock - EnteredAt < 0.6 || (GM->Wanted && GM->Wanted->GetWantedLevel() > 0))
	{
		return;
	}
	for (const TWeakObjectPtr<ATTGuest>& G : People)
	{
		if (G.IsValid() && G->GetTask() == ETTTask::Keeper && G->GetHouse() == Inside && G->IsCalm() && FVector::Dist2D(G->GetActorLocation(), Here) < 900.0 && FMath::Abs(G->GetActorLocation().Z - Here.Z) < 200.0)
		{
			Greeted = Inside;
			KeeperSpeaks(G.Get(), TEXT("Hi"));
			return;
		}
	}
}

void ATTFolk::PlayGuitar()
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const FVector Here = GM->GetPlayerPawn()->GetActorLocation();
	const ATTGuest* Best = nullptr;
	// While the player looks for the pages of the lost song, that is what is heard; afterwards the musicians play it.
	const bool bSong = GM->Errands && GM->Errands->GetSong() > 0;
	const FString Plays = GM->Errands && GM->Errands->KnowsSong() ? TEXT("M_Song4") : TEXT("M_Busker");
	if (Guitar && GuitarPlays != Plays)
	{
		Guitar->Stop();
		Guitar = nullptr;
	}
	for (const TWeakObjectPtr<ATTGuest>& G : People)
	{
		if (!bSong && G.IsValid() && G->IsPlaying() && FVector::Dist2D(G->GetActorLocation(), Here) < 6000.0 && (!Best || FVector::DistSquared(G->GetActorLocation(), Here) < FVector::DistSquared(Best->GetActorLocation(), Here)))
		{
			Best = G.Get();
		}
	}
	if (!Guitar && Best && GM->Effects)
	{
		if (USoundBase* Sound = ATTEffects::Sound(*Plays))
		{
			GuitarPlays = Plays;
			Guitar = UGameplayStatics::SpawnSoundAtLocation(this, Sound, Best->GetActorLocation(), FRotator::ZeroRotator, 0.001f, 1.f, 0.f, GM->Effects->GetAttenuation(), nullptr, false);
		}
	}
	if (!Guitar)
	{
		return;
	}
	if (Best)
	{
		Guitar->SetWorldLocation(Best->GetActorLocation());
	}
	Guitar->SetVolumeMultiplier(Best ? FMath::Max(0.001f, 1.6f * GM->Story->GetProfile()->MusicVolume) : 0.001f);
	Guitar->SetPitchMultiplier(FMath::Lerp(1.f, 0.62f, GM->Story->GetTorchGlow()));
	if (Best && !Guitar->IsPlaying())
	{
		Guitar->Play();
	}
}

FString ATTFolk::GetMusic() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (const int32 Song = GM->Errands ? GM->Errands->GetSong() : 0; Song > 0)
	{
		return FString::Printf(TEXT("M_Song%d"), Song);
	}
	return Inside == INDEX_NONE || !IsOpen() ? FString() : FString(UTF8_TO_TCHAR(TTFolk::MusicOf(TTHouse::KindOf(GM->Houses->GetHouse(Inside)))));
}

FString ATTFolk::GetAir() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	return Inside == INDEX_NONE || !IsOpen() ? FString() : FString(UTF8_TO_TCHAR(TTFolk::AirOf(TTHouse::KindOf(GM->Houses->GetHouse(Inside)))));
}

void ATTFolk::ForEachPerson(TFunctionRef<void(ATTGuest*)> Do) const
{
	for (const TWeakObjectPtr<ATTGuest>& G : People)
	{
		if (G.IsValid())
		{
			Do(G.Get());
		}
	}
	if (const ATTErrands* Errands = ATTErrands::Get(this))
	{
		Errands->ForEachHelper(Do);
	}
}

void ATTFolk::PanicAround(const FVector& Location, float Radius)
{
	ForEachPerson([&](ATTGuest* G)
	{
		if (!G->IsDead() && FVector::Dist2D(G->GetActorLocation(), Location) < Radius)
		{
			G->Panic(Location, 8.f);
		}
	});
}

int32 ATTFolk::CountWitnesses(const FVector& Location, float Radius) const
{
	int32 N = 0;
	ForEachPerson([&](const ATTGuest* G) { N += !G->IsDead() && FVector::Dist2D(G->GetActorLocation(), Location) < Radius; });
	return N;
}

// ---- words -------------------------------------------------------------------------------------

int32 ATTFolk::NextLine(const FString& Key, int32 Count)
{
	int32 N = FMath::RandRange(0, Count - 1);
	if (const int32* Last = Said.Find(Key); Last && *Last == N)
	{
		N = (N + 1) % Count;
	}
	Said.Add(Key, N);
	return N;
}

void ATTFolk::KeeperSpeaks(ATTGuest* Keeper, const TCHAR* Part)
{
	const TTFolk::Keeper& K = TTFolk::KeeperOf(TTHouse::KindOf(ATTHouses::Get(this)->GetHouse(Keeper->GetHouse())));
	const FString Group = FString(UTF8_TO_TCHAR(K.Voice)) + Part;
	const bool bHi = FCString::Strcmp(Part, TEXT("Hi")) == 0, bThanks = FCString::Strcmp(Part, TEXT("Ty")) == 0;
	const int32 N = NextLine(Group, bHi ? TTFolk::Hellos : bThanks ? TTFolk::Thanks : 1);
	KeeperSays = UTF8_TO_TCHAR(bHi ? K.Hi[N] : bThanks ? K.Ty[N] : K.No);
	Speak(Keeper, FString::Printf(TEXT("%s%d"), *Group, N + 1), UTF8_TO_TCHAR(K.Title), KeeperSays);
}

void ATTFolk::Speak(ATTPedestrian* Who, const FString& Recording, const FString& Title, const FString& Text, bool bFirst, const FVector* Where)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	const bool bPaused = GetWorld()->IsPaused();
	if (bFirst)
	{
		GM->Story->HoldRadio();
	}
	else if ((GM->Story->GetLine() || ComesFirst()) && !bPaused)
	{
		GM->ShowMessage(Title + TEXT(": ") + Text, 2.6f, FLinearColor(1.f, 0.95f, 0.85f)); // the radio comes first: only to read
		return;
	}
	if (Voice)
	{
		Voice->Stop();
		Voice = nullptr;
	}
	float Seconds = 1.2f + Text.Len() * 0.055f;
	if (USoundBase* Sound = ATTEffects::Sound(*Recording))
	{
		const float Pitch = FMath::Lerp(1.f, 0.7f, GM->Story->GetTorchGlow());
		Voice = bPaused || (!Who && !Where) ? UGameplayStatics::SpawnSound2D(this, Sound, 1.f, Pitch)
			: UGameplayStatics::SpawnSoundAtLocation(this, Sound, (Who ? Who->GetActorLocation() : *Where) + FVector(0.f, 0.f, 60.f), FRotator::ZeroRotator, 1.3f, Pitch, 0.f, GM->Effects ? GM->Effects->GetAttenuation() : nullptr);
		Seconds = FMath::Max(1.f, Sound->GetDuration() / Pitch + 0.4f);
	}
	if (GM->Effects)
	{
		GM->Effects->Hush(Seconds);
	}
	if (bFirst)
	{
		FirstUntil = Clock + Seconds;
	}
	if (!bPaused)
	{
		if (Who)
		{
			Who->Speaks(Seconds);
		}
		Line = {Recording, Title, Text};
		LineUntil = Clock + Seconds;
	}
}

// ---- the use key -------------------------------------------------------------------------------

bool ATTFolk::CanUse() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM ? GM->GetPlayerCharacter() : nullptr;
	return Player && IsOpen() && !Player->IsInVehicle() && !Player->IsDead() && !GM->IsPlayerRespawning();
}

ATTGuest* ATTFolk::GetKeeper() const
{
	if (!CanUse())
	{
		return nullptr;
	}
	const FVector Here = ATTGameMode::Get(this)->GetPlayerCharacter()->GetActorLocation();
	for (const TWeakObjectPtr<ATTGuest>& G : People)
	{
		if (G.IsValid() && G->GetTask() == ETTTask::Keeper && G->IsCalm() && FMath::Abs(G->GetActorLocation().Z - Here.Z) < 170.0 && FVector::Dist2D(G->GetFront(), Here) < TTFolk::CounterReach)
		{
			return G.Get();
		}
	}
	return nullptr;
}

ATTPedestrian* ATTFolk::GetNeighbour() const
{
	if (!CanUse())
	{
		return nullptr;
	}
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	const FVector Here = Player->GetActorLocation(), Ahead = Player->GetActorForwardVector();
	ATTPedestrian* Best = nullptr;
	double Least = 1.0e9;
	const auto Try = [&](ATTPedestrian* P)
	{
		const ATTPoliceOfficer* Officer = Cast<ATTPoliceOfficer>(P);
		if (!P || P->IsDead() || P->IsDown() || P->GetState() == ETTPedState::Flee || P->IsTalking() || (Officer && !Officer->IsOnPatrol()))
		{
			return;
		}
		const FVector To = P->GetActorLocation() - Here;
		const double Far = To.Size2D();
		// Who belongs to a side job comes before the passers-by.
		const double Order = Far + (GM->Errands && !GM->Errands->GetPrompt(P).IsEmpty() ? 0.0 : 1000.0);
		if (Far < TTFolk::TalkReach && Order < Least && FMath::Abs(To.Z) < 170.0 && FVector::DotProduct(To, Ahead) > 0.2 * Far)
		{
			Least = Order;
			Best = P;
		}
	};
	ForEachPerson([&](ATTGuest* G)
	{
		if (G->GetTask() != ETTTask::Keeper)
		{
			Try(G);
		}
	});
	if (GM->Traffic)
	{
		for (const TWeakObjectPtr<ATTPedestrian>& P : GM->Traffic->GetPeople())
		{
			Try(P.Get());
		}
	}
	// The police has its own list. Nobody has time for a talk while they look for the player.
	if (GM->Wanted && GM->Wanted->GetWantedLevel() == 0)
	{
		for (const TWeakObjectPtr<ATTPoliceOfficer>& P : GM->Wanted->GetOfficers())
		{
			Try(P.Get());
		}
	}
	return Best;
}

FString ATTFolk::GetPrompt(bool bCar) const
{
	if (const ATTGuest* Keeper = GetKeeper())
	{
		const TTHouse::Kind Kind = TTHouse::KindOf(ATTHouses::Get(this)->GetHouse(Keeper->GetHouse()));
		const bool bSells = Kind == TTHouse::Kind::Shop || Kind == TTHouse::Kind::Cafe || Kind == TTHouse::Kind::Store;
		return (bSells ? FString(TEXT("Buy something: ")) : FString(TEXT("Ask for help: "))) + UTF8_TO_TCHAR(TTFolk::KeeperOf(Kind).Place);
	}
	const ATTPedestrian* Near = GetNeighbour();
	const ATTErrands* Errands = ATTErrands::Get(this);
	const FString Job = Errands ? Errands->GetPrompt(Near) : FString();
	return !Job.IsEmpty() ? Job : !bCar && Near ? FString(TEXT("Talk")) : FString();
}

bool ATTFolk::OpenShop()
{
	ATTGuest* Keeper = GetKeeper();
	ATTPlayerController* PC = Cast<ATTPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Keeper || !PC)
	{
		return false;
	}
	Seller = Keeper;
	if (KeeperSays.IsEmpty() || Greeted != Keeper->GetHouse())
	{
		KeeperSays = UTF8_TO_TCHAR(GetSellerWords()->Hi[0]);
	}
	ATTGameMode::Get(this)->Story->Note(&TTLesson::Deeds::Shopped);
	PC->Menu.Open(ETTScreen::Shop);
	return true;
}

bool ATTFolk::Use(bool bCar)
{
	ATTPedestrian* Who = GetNeighbour();
	ATTErrands* Errands = ATTErrands::Get(this);
	if (!Who || (bCar && (!Errands || Errands->GetPrompt(Who).IsEmpty())))
	{
		return false;
	}
	FirstUntil = 0.0; // whom the player asks now is heard, even while the last words of the talk before still sound; only the radio stays first
	if (Errands && Errands->Talk(Who))
	{
		ATTGameMode::Get(this)->Story->Note(&TTLesson::Deeds::Talked);
		return true;
	}
	ATTGameMode* GM = ATTGameMode::Get(this);
	GM->Story->Note(&TTLesson::Deeds::Talked);
	const auto Again = [&](int32 N, const FString& Title) { const TTTalk::Said S = TTTalk::AgainOf(N); Speak(Who, UTF8_TO_TCHAR(S.Id.c_str()), Title, UTF8_TO_TCHAR(S.Text.c_str())); };
	if (Who->IsA<ATTPoliceOfficer>())
	{
		const int32 Own = TTScript::StoryOnPatrol(Who->IsWoman());
		if (HasStory(Who, Own))
		{
			GM->Talks.Begin(Who, TTTalk::PatrolTalk(Who->IsWoman()));
		}
		else
		{
			Who->TalkTo(3.f);
			Again(Own, Tellers.FindRef(Own) == Who ? FString(UTF8_TO_TCHAR(TTScript::StoryOf(Own).Name)) : FString(TEXT("OFFICER")));
		}
		return true;
	}
	const TTFolk::Character& C = TTFolk::CharacterOf(Who->GetJob());
	const int32 Story = TTScript::StoryFor(Who->GetJob(), Who->IsWoman());
	const bool bTells = HasStory(Who, Story), bKnown = Story >= 0 && (Told >> Story & 1) && Tellers.FindRef(Story) == Who;
	const FString Group = FString(UTF8_TO_TCHAR(C.Voice)) + (Who->IsWoman() ? TEXT("W") : TEXT("M"));
	const int32 N = NextLine(Group, TTFolk::Lines);
	FString Id = FString::Printf(TEXT("%s%d"), *Group, N + 1), Text = UTF8_TO_TCHAR(Who->IsWoman() ? C.Woman[N] : C.Man[N]);
	if (bKnown)
	{
		const TTTalk::Said S = TTTalk::AgainOf(Story);
		Id = UTF8_TO_TCHAR(S.Id.c_str());
		Text = UTF8_TO_TCHAR(S.Text.c_str());
	}
	else if (const int32 Map = TTMap::Chosen(); Map != 0 && NextLine(TEXT("Map"), 3) == 0)
	{
		// On another map everybody has something to say about it now and then.
		const TTMap::Heard& H = TTMap::HeardOn(Map);
		Id = FString::Printf(TEXT("N_Map%d%s1"), Map, Who->IsWoman() ? TEXT("W") : TEXT("M"));
		Text = UTF8_TO_TCHAR(Who->IsWoman() ? H.Woman : H.Man);
	}
	const FString Title = bKnown ? FString(UTF8_TO_TCHAR(TTTalk::NameOf(Story, C.Title).c_str())) : FString(UTF8_TO_TCHAR(C.Title));
	if (bTells || TTTalk::HasTime(Who->GetJob()))
	{
		TTTalk::Talk Talk = TTTalk::CityTalk(Who->GetJob(), Who->IsWoman(), TCHAR_TO_UTF8(*Id), TCHAR_TO_UTF8(*Text), GM->Story->IsExplorer(), bTells ? Story : INDEX_NONE);
		Talk.Who = TCHAR_TO_UTF8(*Title);
		GM->Talks.Begin(Who, Talk);
	}
	else
	{
		Speak(Who, Id, Title, Text);
	}
	return true;
}

// ---- stories -----------------------------------------------------------------------------------

bool ATTFolk::HasStory(const ATTPedestrian* Who, int32 N) const
{
	if (N < 0 || (Told >> N & 1))
	{
		return false;
	}
	const TWeakObjectPtr<ATTPedestrian> Teller = Tellers.FindRef(N);
	return !Teller.IsValid() || Teller->IsDead() || Teller == Who;
}

void ATTFolk::Tells(ATTPedestrian* Who, int32 N, bool bWhole)
{
	Tellers.Add(N, Who);
	if (!bWhole || (Told >> N & 1))
	{
		return;
	}
	Told |= 1 << N;
	ATTStoryDirector* Director = ATTGameMode::Get(this)->Story;
	if (Director->GetProfile()->GetTally(TTFeat::Count::Stories) >> N & 1)
	{
		return;
	}
	Earn(TTScript::ForListening, true);
	Director->Count(TTFeat::Count::Stories, 1 << N);
	Director->TellStory(N);
}

int32 ATTFolk::WordOf(int32& Story) const
{
	Story = Seller.IsValid() ? TTScript::StoryAt(TTHouse::KindOf(ATTHouses::Get(this)->GetHouse(Seller->GetHouse()))) : INDEX_NONE;
	return Story < 0 ? 0 : (Told >> Story & 1) ? 3 : Tellers.Contains(Story) ? 2 : 1;
}

FString ATTFolk::GetWord() const
{
	int32 N = INDEX_NONE;
	const int32 Part = WordOf(N);
	return Part == 0 ? FString() : FString(UTF8_TO_TCHAR((Part == 1 ? TTScript::WhoAreYou : Part == 2 ? TTScript::StoryOf(N).Asked : "Have a word"))).ToUpper();
}

void ATTFolk::HaveWord()
{
	int32 N = INDEX_NONE;
	const int32 Part = WordOf(N);
	if (Part == 0)
	{
		return;
	}
	const TTScript::Story& S = TTScript::StoryOf(N);
	KeeperSays = UTF8_TO_TCHAR((Part == 1 ? S.First : Part == 2 ? S.Second : S.Again));
	Speak(Seller.Get(), FString::Printf(TEXT("%sWho%d"), UTF8_TO_TCHAR(S.Voice), Part), UTF8_TO_TCHAR(S.Name), KeeperSays);
	if (Part < 3)
	{
		Tells(Seller.Get(), N, Part == 2);
	}
}

FString ATTFolk::GetSellerName() const
{
	int32 N = INDEX_NONE;
	const int32 Part = WordOf(N);
	return Part == 0 ? FString() : FString(UTF8_TO_TCHAR((Part > 1 ? TTScript::StoryOf(N).Name : GetSellerWords()->Title)));
}

void ATTFolk::Banter(float RealSeconds)
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	const auto Say = [&](const ATTRobber* M, int32 Speaks, const TCHAR* Part, const char* Text)
	{
		FString Of = UTF8_TO_TCHAR(TTCalls::BotVoice(Speaks));
		if (Speaks == 0 && Player && Player->IsMan())
		{
			Of = TEXT("BM_"); // the ones with pistols speak like the player
		}
		const FVector At = M->GetActorLocation();
		Speak(nullptr, FString::Printf(TEXT("%s%s%d"), *Of, Part, Chat + 1), TEXT("MACHINE"), UTF8_TO_TCHAR(Text), false, &At);
	};
	if (AnswerAt > 0.0)
	{
		if (Clock >= AnswerAt)
		{
			AnswerAt = 0.0;
			if (Answers.IsValid() && Answers->IsCalm())
			{
				Say(Answers.Get(), TTScript::BanterOf(Chat).To, TEXT("TalkB"), TTScript::BanterOf(Chat).Answer);
			}
		}
		return;
	}
	if ((ChatIn -= RealSeconds) > 0.f)
	{
		return;
	}
	ChatIn = 1.5f;
	if (!Player || Player->IsDead() || Player->IsInVehicle() || !GM->Story->HasStarted() || GM->Story->IsRoyale() || GetLine() || GM->Story->GetLine() || !GM->Effects || GM->Effects->IsRadioBusy())
	{
		return;
	}
	TArray<ATTRobber*> Near;
	for (TActorIterator<ATTRobber> It(GetWorld()); It; ++It)
	{
		if (It->IsCalm() && FVector::Dist(It->GetActorLocation(), Player->GetActorLocation()) < TTScript::BanterEars)
		{
			Near.Add(*It);
		}
	}
	for (ATTRobber* One : Near)
	{
		for (ATTRobber* Other : Near)
		{
			if (One == Other || FVector::Dist(One->GetActorLocation(), Other->GetActorLocation()) > TTScript::BanterReach)
			{
				continue;
			}
			TArray<int32> Fits;
			for (int32 K = 0; K < TTScript::Banters; ++K)
			{
				if (K != Chat && TTScript::BanterOf(K).From == TTCalls::SpeaksLike(static_cast<int>(One->GetType())) && TTScript::BanterOf(K).To == TTCalls::SpeaksLike(static_cast<int>(Other->GetType())))
				{
					Fits.Add(K);
				}
			}
			if (Fits.IsEmpty())
			{
				continue;
			}
			Chat = Fits[FMath::RandRange(0, Fits.Num() - 1)];
			Say(One, TTScript::BanterOf(Chat).From, TEXT("TalkA"), TTScript::BanterOf(Chat).Says);
			AnswerAt = FMath::Max(LineUntil, Clock + 1.0) + TTScript::BanterWait;
			Answers = Other;
			ChatIn = FMath::FRandRange(static_cast<float>(TTScript::BanterLeast), static_cast<float>(TTScript::BanterMost));
			return;
		}
	}
}

// ---- the counter -------------------------------------------------------------------------------

const TTFolk::Keeper* ATTFolk::GetSellerWords() const
{
	return Seller.IsValid() ? &TTFolk::KeeperOf(TTHouse::KindOf(ATTHouses::Get(this)->GetHouse(Seller->GetHouse()))) : nullptr;
}

std::vector<TTFolk::Offer> ATTFolk::GetOffers() const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	if (!Seller.IsValid())
	{
		return {};
	}
	return TTFolk::OffersOf(TTHouse::KindOf(GM->Houses->GetHouse(Seller->GetHouse())), Seller->GetHouse(), !GM->Story->IsExplorer(), GM->Wanted ? GM->Wanted->GetWantedLevel() : 0, static_cast<unsigned>(GM->Story->GetProfile()->FoundItems), GM->Story->GetProfile()->Upgrades);
}

FString ATTFolk::NameOf(const TTFolk::Offer& Offer)
{
	if (Offer.What != TTFolk::Ware::Clothes)
	{
		return UTF8_TO_TCHAR(Offer.Name);
	}
	const TTWardrobe::Place Where = TTWardrobe::PlaceOf(Offer.Which);
	return UTF8_TO_TCHAR(TTWardrobe::Choices(Where.Slot)[Where.Choice].Name);
}

FString ATTFolk::Reason(const TTFolk::Offer& Offer) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	const int32 Good = TTFolk::GoodOf(Offer.What);
	if (!Player || (Good >= 0 && GM->Bag.Way(static_cast<TTBag::Good>(Good), static_cast<float>(Offer.Amount), true) == TTBag::Take::Keep))
	{
		return FString();
	}
	const FString Why = UTF8_TO_TCHAR(TTFolk::Useless(Offer.What, Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth()), GM->Story->GetTorch().Fuel, GM->Wanted ? GM->Wanted->GetWantedLevel() : 0));
	return Good >= 0 && !Why.IsEmpty() ? FString::Printf(TEXT("%s And you carry %d already."), *Why, GM->Bag.Count(static_cast<TTBag::Good>(Good))) : Why;
}

FString ATTFolk::AboutOf(const TTFolk::Offer& Offer) const
{
	const ATTGameMode* GM = ATTGameMode::Get(this);
	const FString About = UTF8_TO_TCHAR(Offer.About);
	const int32 Good = TTFolk::GoodOf(Offer.What);
	if (Good < 0)
	{
		return About;
	}
	const TTBag::Good G = static_cast<TTBag::Good>(Good);
	return About + (GM->Bag.Way(G, static_cast<float>(Offer.Amount), true) == TTBag::Take::Keep ? FString::Printf(TEXT(" It goes into your bag: you carry %d of %d."), GM->Bag.Count(G), GM->Bag.GetRoom()) : FString(TEXT(" You use it at once.")));
}

void ATTFolk::Strengthen(float Seconds, bool bTough)
{
	double& Until = bTough ? ToughUntil : QuickUntil;
	Until = FMath::Max(Until, Clock) + Seconds;
}

bool ATTFolk::Buy(const TTFolk::Offer& Offer, FString& Answer)
{
	ATTGameMode* GM = ATTGameMode::Get(this);
	ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
	UTTProfile* Profile = GM->Story->GetProfile();
	Answer = Reason(Offer);
	if (!Player || !Seller.IsValid() || !Answer.IsEmpty())
	{
		return false;
	}
	if (Profile->Money < Offer.Price)
	{
		KeeperSpeaks(Seller.Get(), TEXT("No"));
		Answer = FString::Printf(TEXT("You have $%d. That is not enough."), Profile->Money);
		return false;
	}
	Profile->Money = TTFolk::Purse(Profile->Money, -Offer.Price);
	const TCHAR* Sound = TEXT("S_Coins");
	switch (Offer.What)
	{
	case TTFolk::Ware::Clothes:
		GM->Story->PutOn(Offer.Which);
		break;
	case TTFolk::Ware::Treatment:
		Player->Heal(Player->GetMaxHealth());
		break;
	case TTFolk::Ware::Rounds:
		Player->GiveAmmo(static_cast<TTWeapons::Weapon>(Offer.Which), Offer.Amount);
		break;
	case TTFolk::Ware::Police:
		if (GM->Wanted)
		{
			GM->Wanted->Clear(true);
		}
		break;
	case TTFolk::Ware::Upgrade:
		Profile->Upgrades = TTFolk::Upgraded(Profile->Upgrades, Offer.Which); // the story director puts it into the torch and the vest
		Sound = TEXT("S_Unlock");
		break;
	default:
		break;
	}
	const int32 Good = TTFolk::GoodOf(Offer.What);
	const TTBag::Take Way = Good >= 0 ? GM->Bag.Take(static_cast<TTBag::Good>(Good), static_cast<float>(Offer.Amount), true) : TTBag::Take::Leave;
	Profile->Save();
	if (GM->Effects)
	{
		GM->Effects->Play2D(TEXT("S_Coins"), 0.7f);
		if (FCString::Strcmp(Sound, TEXT("S_Coins")) != 0)
		{
			GM->Effects->Play2D(Sound, 0.7f);
		}
	}
	KeeperSpeaks(Seller.Get(), TEXT("Ty"));
	Answer = NameOf(Offer) + (Way == TTBag::Take::Keep ? FString::Printf(TEXT(": in your bag, %d of %d."), GM->Bag.Count(static_cast<TTBag::Good>(Good)), GM->Bag.GetRoom())
		: Way == TTBag::Take::Use ? FString(TEXT(": used at once.")) : FString(TEXT(": yours.")));
	return true;
}
