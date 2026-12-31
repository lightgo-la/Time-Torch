#include "TTHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "TTArt.h"
#include "TTCityGenerator.h"
#include "TTFolk.h"
#include "TTGameMode.h"
#include "TTHouses.h"
#include "TTErrands.h"
#include "TTHeistQuest.h"
#include "TTRobber.h"
#include "TTMazeMission.h"
#include "TTPhotoLogic.h"
#include "TTPlayerCharacter.h"
#include "TTPlayerController.h"
#include "TTProfile.h"
#include "TTRoyale.h"
#include "TTShared.h"
#include "TTStoryDirector.h"
#include "TTTale.h"
#include "TTStreetLogic.h"
#include "TTVehicle.h"
#include "TTWardrobeLogic.h"
#include "TTWantedSystem.h"
#include "TTShareLogic.h"
#include "UnrealClient.h"
#include "UObject/ConstructorHelpers.h"
#include "TTPickup.h"
#include "EngineUtils.h"

namespace
{
	const FLinearColor Ink(0.012f, 0.014f, 0.02f, 0.72f);
	const FLinearColor Gold(1.f, 0.62f, 0.16f, 1.f);
	const FLinearColor AlarmColor(1.f, 0.25f, 0.13f, 1.f);
	const FLinearColor HelpColor(0.35f, 1.f, 0.45f, 1.f); // somebody needs help
	const FLinearColor Pale(0.93f, 0.92f, 0.88f, 1.f);
	const FLinearColor Dim(0.55f, 0.56f, 0.58f, 1.f);

	FLinearColor Fade(FLinearColor C, float A)
	{
		C.A *= A;
		return C;
	}

	FString ClockText(float Seconds)
	{
		const int32 S = FMath::Max(0, FMath::RoundToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60);
	}
}

// ---- text and panels ---------------------------------------------------------------------------

FSlateFontInfo ATTHUD::FontFor(float Size, bool bBold) const
{
	// Slate sizes are points at 96 dpi. Whole sizes keep the glyph cache small.
	const float Points = FMath::Max(6.f, FMath::RoundToFloat(Size * UIScale * 0.75f));
	return FSlateFontInfo(Roboto.Get(), Points, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
}

FVector2D ATTHUD::Measure(const FString& Text, float Size, bool bBold) const
{
	if (!FSlateApplication::IsInitialized() || !FSlateApplication::Get().GetRenderer())
	{
		return FVector2D(Text.Len() * Size * UIScale * 0.5, Size * UIScale);
	}
	return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, FontFor(Size, bBold)));
}

void ATTHUD::Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bBold, float Align)
{
	const float Left = Align > 0.f ? X - static_cast<float>(Measure(Text, Size, bBold).X) * Align : X;
	FCanvasTextItem Item(FVector2D(FMath::RoundToFloat(Left), FMath::RoundToFloat(Y)), FText::FromString(Text), FontFor(Size, bBold), Color);
	Item.BlendMode = SE_BLEND_Translucent;
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.75f * Color.A), FVector2D(1.0, 1.0));
	Canvas->DrawItem(Item);
}

TArray<FString> ATTHUD::Wrap(const FString& Text, float Size, float Width, bool bBold) const
{
	TArray<FString> Words, Lines;
	Text.ParseIntoArray(Words, TEXT(" "));
	for (const FString& W : Words)
	{
		const FString Longer = Lines.IsEmpty() ? W : Lines.Last() + TEXT(" ") + W;
		if (Lines.IsEmpty() || Measure(Longer, Size, bBold).X > Width)
		{
			Lines.Add(W);
		}
		else
		{
			Lines.Last() = Longer;
		}
	}
	return Lines;
}

void ATTHUD::Panel(float X, float Y, float W, float H, float Alpha, bool bAccent)
{
	DrawRect(Fade(Ink, Alpha), X, Y, W, H);
	if (bAccent)
	{
		DrawRect(Fade(Gold, Alpha), X, Y, 4.f * UIScale, H);
	}
}

void ATTHUD::DrawOutline(float X, float Y, float W, float H, const FLinearColor& Color, float T)
{
	DrawRect(Color, X, Y, W, T);
	DrawRect(Color, X, Y + H - T, W, T);
	DrawRect(Color, X, Y, T, H);
	DrawRect(Color, X + W - T, Y, T, H);
}

void ATTHUD::Bar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X, Y, W, H);
	DrawRect(Color, X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), H);
}

// ---- frame -------------------------------------------------------------------------------------

ATTHUD::ATTHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Found(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	Roboto = Found.Object;
}

void ATTHUD::DrawHUD()
{
	Super::DrawHUD();
	ATTGameMode* GM = ATTGameMode::Get(this);
	ATTPlayerController* PC = Cast<ATTPlayerController>(PlayerOwner);
	if (!Canvas || !GM || !GM->Story || !GM->Story->GetProfile() || !PC)
	{
		return;
	}
	UIScale = FMath::Max(0.5f, Canvas->ClipY / 1080.f);
	TextScale = GM->Story->GetProfile()->TextScale;
	bGamepad = PC->IsUsingGamepad();
	PC->Menu.ViewSize = FVector2D(Canvas->ClipX, Canvas->ClipY);

	if (!CardFile.IsEmpty())
	{
		// The picture is taken at the end of a frame; the first one is only there to be sure that no menu is left.
		const FTTResult* Last = GM->Story->GetShareable();
		// A photo comes later: the picture gets sharp in the frames after the camera has moved.
		const int32 Shoot = bPhoto ? 20 : 1;
		if ((bPhoto || Last) && CardFrames < Shoot + 3)
		{
			if (!bPhoto)
			{
				DrawCard(*Last);
			}
			else if (bStamped)
			{
				DrawStamp(GM->Story->GetMoment());
			}
			if (CardFrames++ == Shoot)
			{
				FScreenshotRequest::RequestScreenshot(CardFile, false, false);
			}
			return;
		}
		if (bPhoto)
		{
			ShotFile = CardFile;
			ShotPicture = nullptr;
			FlashAt = GetWorld()->GetRealTimeSeconds();
		}
		CardFile.Reset();
	}
	if (GM->Story->HasStarted() && !PC->Menu.IsOpen())
	{
		const APawn* Pawn = PC->GetPawn();
		const ATTPlayerCharacter* Player = GM->GetPlayerCharacter();
		if (GM->IsPlayerRespawning())
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
		}
		const float Margin = 32.f * UIScale;
		const float MapSize = 236.f * UIScale;
		const float MapY = Canvas->ClipY - Margin - MapSize;
		if (Player)
		{
			DrawScope(Player);
		}
		const ATTTale* Tale = GM->Tale && GM->Tale->IsOn() ? GM->Tale.Get() : nullptr;
		if (!Tale || Tale->IsVault())
		{
			DrawMarker(GM, Pawn);
		}
		if (Pawn && Tale)
		{
			for (const FTTErrandMark& M : Tale->GetMarks())
			{
				DrawPointer(Pawn, M.At, FString::Printf(TEXT("%s   %d m"), *M.Text, FMath::RoundToInt32(FVector::Dist2D(Pawn->GetActorLocation(), M.At) / 100.0)), M.Text == TEXT("MACHINE") ? AlarmColor : Gold);
			}
		}
		if (const FVector* Goal = Pawn && GM->Story->IsLearning() ? GM->Story->GetPartGoal() : nullptr)
		{
			DrawPointer(Pawn, *Goal, FString::Printf(TEXT("%d m"), FMath::RoundToInt32(FVector::Dist2D(Pawn->GetActorLocation(), *Goal) / 100.0)), FLinearColor(0.6f, 0.85f, 1.f));
		}
		if (Pawn && GM->Heist && (GM->Heist->IsOffered() || GM->Heist->IsActive()))
		{
			DrawPointer(Pawn, GM->Heist->GetSpot() + FVector(0.f, 0.f, 230.f), FString::Printf(TEXT("ROBBERY   %d m"), FMath::RoundToInt32(FVector::Dist2D(Pawn->GetActorLocation(), GM->Heist->GetSpot()) / 100.0)), AlarmColor);
		}
		if (Pawn && GM->Errands)
		{
			for (const FTTErrandMark& M : GM->Errands->GetMarks())
			{
				DrawPointer(Pawn, M.At, FString::Printf(TEXT("%s   %d m"), *M.Text, FMath::RoundToInt32(FVector::Dist2D(Pawn->GetActorLocation(), M.At) / 100.0)), HelpColor);
			}
		}
		DrawWanted(GM);
		DrawMinimap(GM, Pawn, Margin, MapY, MapSize);
		if (Player)
		{
			DrawVitals(GM, Player, Margin, MapY - 44.f * UIScale, MapSize);
			DrawPrompt(Player, Pawn);
			DrawCrosshair(Player);
			DrawWeapon(Player);
		}
		DrawVehicleInfo(Pawn);
		DrawObjective(GM, Pawn);
		DrawQuests(GM, Pawn);
		DrawLesson(GM);
		DrawScene(GM);
		DrawRadio(GM); // also over a black picture
		DrawTalk(GM);
		DrawFeat(GM);
		if (const FTTResult* Result = GM->Story->GetResult())
		{
			DrawResult(*Result);
		}
		else
		{
			DrawMessage(GM);
		}
	}
	if (PC->Menu.IsOpen())
	{
		DrawMenu(GM, PC->Menu);
	}
	if (PC->Menu.GetScreen() != ETTScreen::Shot)
	{
		ShotPicture = nullptr;
		ShotFile.Reset();
	}
	if (const float Light = 0.75f * (1.f - static_cast<float>(GetWorld()->GetRealTimeSeconds() - FlashAt) / 0.4f); Light > 0.f && !GM->Story->GetProfile()->bCalmEffects)
	{
		DrawRect(FLinearColor(1.f, 1.f, 1.f, Light), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	}
}

// ---- in the game -------------------------------------------------------------------------------

void ATTHUD::DrawMarker(const ATTGameMode* GM, const APawn* Pawn)
{
	if (const ATTRoyale* Royale = GM->Royale; Royale && Royale->IsOn())
	{
		FVector Ring;
		if (const float Far = Pawn && !Royale->IsOver() ? Royale->GetWay(Pawn->GetActorLocation(), Ring) : 0.f; Far > 0.f)
		{
			DrawPointer(Pawn, Ring + FVector(0.f, 0.f, 220.f), FString::Printf(TEXT("RING   %d m"), FMath::RoundToInt32(Far / 100.f)), Gold);
		}
		return;
	}
	const ATTMazeMission* Mission = GM->Mission;
	if (!Mission || !Pawn || Mission->GetState() == ETTMissionState::Complete)
	{
		return;
	}
	// The gate on the way there and back, in the maze the next thing to find. The way around the walls stays the puzzle.
	FVector Gate = Mission->GetEntranceLocation() + FVector(0.f, 0.f, 420.f);
	float Closest = 900.f;
	FString Name;
	if (Mission->GetState() == ETTMissionState::Searching)
	{
		const TArray<FVector> Goals = Mission->GetGoals(Pawn->GetActorLocation());
		if (Goals.IsEmpty())
		{
			return;
		}
		Gate = Goals[0] + FVector(0.f, 0.f, 130.f);
		Closest = 450.f;
		const bool bKey = Mission->GetJob().Keys > 0 && Mission->GetTokensLeft() > 0;
		const bool bPiece = Mission->GetJob().Pieces > 0;
		Name = FString(bKey ? TEXT("KEY CARD") : bPiece ? TEXT("PIECE OF THE COIN") : TEXT("BITCOIN BOX")) + TEXT("   ");
	}
	const float Distance = static_cast<float>(FVector::Dist2D(Pawn->GetActorLocation(), Gate));
	if (Distance < Closest)
	{
		return;
	}
	DrawPointer(Pawn, Gate, Name + FString::Printf(TEXT("%d m"), FMath::RoundToInt(Distance / 100.f)), Gold);
}

void ATTHUD::DrawPointer(const APawn* Pawn, const FVector& Where, const FString& Text, const FLinearColor& Color)
{
	FVector At = Project(Where);
	const float Edge = 70.f * UIScale;
	if (At.Z <= 0.0)
	{
		// Behind the camera: point to the side to turn to.
		const FVector To = Where - Pawn->GetActorLocation();
		const FVector Right = FRotationMatrix(PlayerOwner->GetControlRotation()).GetUnitAxis(EAxis::Y);
		At.X = FVector::DotProduct(To, Right) > 0.0 ? Canvas->ClipX - Edge : Edge;
		At.Y = Canvas->ClipY * 0.4;
	}
	const float X = FMath::Clamp(static_cast<float>(At.X), Edge, Canvas->ClipX - Edge);
	const float Y = FMath::Clamp(static_cast<float>(At.Y), 190.f * UIScale, Canvas->ClipY * 0.6f);
	const float R = 9.f * UIScale;
	for (int32 K = 0; K <= 8; ++K)
	{
		// A filled diamond out of nine rows.
		const float T = K / 8.f * 2.f - 1.f;
		const float Half = R * (1.f - FMath::Abs(T));
		DrawRect(Color, X - Half, Y + T * R, Half * 2.f + 1.f, R / 4.f + 1.f);
	}
	const float Half = static_cast<float>(Measure(Text, 18.f, true).X) * 0.5f + 12.f * UIScale;
	Label(Text, FMath::Clamp(X, Half, Canvas->ClipX - Half), Y + R + 5.f * UIScale, 18.f, Pale, true, 0.5f);
}

void ATTHUD::DrawWanted(const ATTGameMode* GM)
{
	const ATTWantedSystem* Wanted = GM->Wanted;
	if (!Wanted || Wanted->GetWantedLevel() <= 0)
	{
		return;
	}
	const int32 Level = Wanted->GetWantedLevel();
	const bool bEvading = Wanted->IsEvading();
	const float Box = 26.f * UIScale, Gap = 8.f * UIScale;
	const float W = TTLogic::MaxWanted * (Box + Gap) - Gap + 130.f * UIScale;
	const float X = Canvas->ClipX - 32.f * UIScale - W, Y = 28.f * UIScale;
	Panel(X - 16.f * UIScale, Y - 10.f * UIScale, W + 32.f * UIScale, Box + (bEvading ? 34.f : 20.f) * UIScale);
	const bool bBlinkOff = bEvading && FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.0) > 0.6;
	Label(bEvading ? TEXT("EVADING") : TEXT("WANTED"), X, Y + 1.f * UIScale, 20.f, Gold, true);
	for (int32 K = 0; K < TTLogic::MaxWanted; ++K)
	{
		const float BX = X + 130.f * UIScale + K * (Box + Gap);
		if (K < Level && !bBlinkOff)
		{
			DrawRect(Gold, BX, Y, Box, Box);
		}
		DrawOutline(BX, Y, Box, Box, Fade(Pale, 0.7f), 2.f * UIScale);
	}
	if (bEvading)
	{
		Bar(X, Y + Box + 9.f * UIScale, W, 5.f * UIScale, Wanted->GetEvadeFraction(), FLinearColor(0.4f, 0.95f, 0.5f, 0.95f));
	}
	const float Arrest = static_cast<float>(Wanted->GetArrestFraction());
	if (Arrest > 0.f)
	{
		const float BarW = 340.f * UIScale, CX = Canvas->ClipX * 0.5f, BY = Canvas->ClipY * 0.62f;
		Label(TEXT("BEING ARRESTED - RUN!"), CX, BY - 34.f * UIScale, 24.f, FLinearColor(0.65f, 0.8f, 1.f), true, 0.5f);
		Bar(CX - BarW * 0.5f, BY, BarW, 8.f * UIScale, Arrest, FLinearColor(0.35f, 0.55f, 1.f, 0.95f));
	}
}

void ATTHUD::DrawVitals(const ATTGameMode* GM, const ATTPlayerCharacter* Player, float X, float Y, float W)
{
	const float H = 8.f * UIScale;
	const float Health = Player->GetMaxHealth() > 0.f ? Player->GetHealth() / Player->GetMaxHealth() : 0.f;
	Bar(X, Y, W, H, Health, Health < 0.35f ? FLinearColor(0.95f, 0.28f, 0.15f) : Pale);

	const bool bMatch = GM->Story->IsRoyale() && !TTRoyale::bTorchBurns;
	// What heals, and the key for it, to the right of the bars.
	const int32 Kits = GM->Bag.Count(TTBag::Good::Kit), Heals = Kits + GM->Bag.Count(TTBag::Good::Meal);
	if (Heals > 0 && !GM->Story->IsExplorer())
	{
		const float Q = 30.f * UIScale, KX = X + W + (bMatch ? 8.f : 34.f) * UIScale, KY = Y + (bMatch ? 4.f : 12.f) * UIScale - Q * 0.5f;
		DrawIcon(TTStreet::GoodIcon(static_cast<int32>(Kits > 0 ? TTBag::Good::Kit : TTBag::Good::Meal)), KX, KY, Q, Q, FLinearColor::White);
		Label(FString::Printf(TEXT("%d  %s"), Heals, bGamepad ? TEXT("[D-pad up]") : *Keyed(TEXT("[H]"))), KX + Q + 5.f * UIScale, KY + 5.f * UIScale, 17.f, Pale, true);
	}
	// Up in a house: on which floor. It stands above the money, where no subtitle comes.
	const int32 House = GM->Houses && !Player->IsInVehicle() ? GM->Houses->At(Player->GetActorLocation()) : INDEX_NONE, Level = House == INDEX_NONE ? 0 : GM->Houses->LevelAt(House, Player->GetActorLocation());
	if (Level > 0)
	{
		const int32 Floors = GM->Houses->GetHouse(House).Floors;
		Label(Level >= Floors ? FString(TEXT("ROOF")) : FString::Printf(TEXT("FLOOR %d OF %d"), Level + 1, Floors), X, Y - (bMatch ? 30.f : 58.f) * UIScale, 18.f, Pale, true);
	}
	if (Player->IsCrouching())
	{
		const ATTPlayerController* Hands = Cast<ATTPlayerController>(PlayerOwner);
		const FString How = Player->HasLain() || Player->IsLying() || Player->IsInCover() || !Hands ? FString() : TEXT("   ") + (Hands->IsUsingGamepad() ? FString(TEXT("hold [D-pad down]")) : Hands->WithKeys(TEXT("[Z]"))) + TEXT(": lie down");
		Label(Player->IsInCover() ? FString(TEXT("IN COVER")) : Player->IsLying() ? FString(TEXT("LYING DOWN")) : TEXT("CROUCHING") + How, X, Y - ((bMatch ? 30.f : 58.f) + (Level > 0 ? 24.f : 0.f)) * UIScale, 18.f, Player->IsInCover() ? FLinearColor(0.5f, 0.88f, 0.63f) : Pale, true);
	}
	if (bMatch)
	{
		return;
	}
	const ATTFolk* Folk = GM->Folk;
	if (Folk)
	{
		const FString Money = FString::Printf(TEXT("$%d"), Folk->GetMoney());
		const float MY = Y - 32.f * UIScale;
		Label(Money, X, MY, 22.f, FLinearColor(0.5f, 1.f, 0.5f), true);
		FString More = Folk->GetQuick() > 0.f ? FString::Printf(TEXT("FASTER %d s   "), FMath::CeilToInt32(Folk->GetQuick())) : FString();
		More += Folk->GetTough() > 0.f ? FString::Printf(TEXT("PAINKILLERS %d s"), FMath::CeilToInt32(Folk->GetTough())) : FString();
		if (!More.IsEmpty())
		{
			Label(More, X + static_cast<float>(Measure(Money, 22.f, true).X) + 14.f * UIScale, MY + 5.f * UIScale, 16.f, Pale);
		}
	}
	const TTStory::Torch& Torch = GM->Story->GetTorch();
	const float Fuel = static_cast<float>(Torch.Fuel);
	const bool bReady = Fuel >= TTStory::MinFuelToLight;
	const float TY = Y + 16.f * UIScale;
	Bar(X, TY, W, H, Fuel, bReady ? Gold : Dim);
	Label(bGamepad ? TEXT("B") : TEXT("Q"), X + W + 10.f * UIScale, TY - 7.f * UIScale, 17.f, Torch.bLit ? Gold : Dim, true);
}

/** The colours of a plan: blocks by their letters and what is between them; false for houses and streets. */
static bool PlanColor(char Letter, FLinearColor& Out)
{
	static const TPair<char, FColor> Colors[] = {{'P', FColor(57, 96, 47)}, {'L', FColor(57, 96, 47)}, {'W', FColor(36, 69, 42)}, {'S', FColor(160, 140, 102)}, {'Y', FColor(103, 89, 74)}, {'B', FColor(87, 67, 47)},
		{'H', FColor(232, 228, 218)}, {'C', FColor(58, 120, 224)}, {'=', FColor(168, 152, 120)}, {'.', FColor(57, 96, 47)}, {'~', FColor(47, 111, 146)}};
	for (const TPair<char, FColor>& C : Colors)
	{
		if (C.Key == Letter)
		{
			Out = FLinearColor(C.Value);
			return true;
		}
	}
	return false;
}

/** What lies around a map, by TTMap::Outside. */
static FLinearColor OutsideColor(TTMap::Outside Beyond)
{
	static const FColor Colors[] = {FColor(29, 51, 32), FColor(29, 58, 72), FColor(89, 97, 107), FColor(79, 61, 36), FColor(29, 51, 32), FColor(29, 51, 32), FColor(42, 33, 32), FColor(20, 40, 26), FColor(29, 51, 64)};
	return FLinearColor(Colors[static_cast<int32>(Beyond)]);
}

void ATTHUD::DrawMinimap(const ATTGameMode* GM, const APawn* Pawn, float X, float Y, float Size)
{
	DrawRect(FLinearColor(0.02f, 0.03f, 0.04f, 0.72f), X, Y, Size, Size);
	if (!Pawn)
	{
		DrawOutline(X, Y, Size, Size, FLinearColor(1.f, 1.f, 1.f, 0.6f), 2.f);
		return;
	}
	// World cm shown across the map: closer in the maze, where the corridors matter.
	const bool bInMaze = GM->Mission && GM->Mission->IsInMaze(Pawn->GetActorLocation());
	const float Span = bInMaze ? 9000.f : 13000.f;
	const float Scale = Size / Span;
	const FVector P = Pawn->GetActorLocation();
	const float CX = X + Size * 0.5f;
	const float CY = Y + Size * 0.5f;
	// North-up: world +X is screen up, world +Y is screen right.
	auto ToScreen = [&](const FVector& W, float& OutX, float& OutY)
	{
		OutX = CX + static_cast<float>(W.Y - P.Y) * Scale;
		OutY = CY - static_cast<float>(W.X - P.X) * Scale;
	};
	auto Marked = [&](float SX, float SY, float R, const FLinearColor& C, int32 Corners)
	{
		if (SX > X + R && SY > Y + R && SX < X + Size - R && SY < Y + Size - R)
		{
			DrawMark(SX, SY, R, C, Corners);
		}
	};
	auto ClippedRect = [&](float L, float T, float R, float B, const FLinearColor& C)
	{
		L = FMath::Max(L, X);
		T = FMath::Max(T, Y);
		R = FMath::Min(R, X + Size);
		B = FMath::Min(B, Y + Size);
		if (R > L && B > T)
		{
			DrawRect(C, L, T, R - L, B - T);
		}
	};

	// Roads.
	const float Edge = static_cast<float>(TTLogic::HalfExtent + TTLogic::RoadWidth * 0.5);
	const float RoadW = static_cast<float>(TTLogic::RoadWidth) * Scale;
	const FLinearColor RoadColor(0.45f, 0.47f, 0.5f, 0.9f);
	for (int32 K = 0; K < TTLogic::GridLines; ++K)
	{
		const float C = static_cast<float>(-TTLogic::HalfExtent + K * TTLogic::Pitch);
		float SX0, SY0, SX1, SY1;
		// Road along world X at Y = C (vertical on screen).
		ToScreen(FVector(-Edge, C, 0), SX0, SY0);
		ToScreen(FVector(Edge, C, 0), SX1, SY1);
		ClippedRect(SX0 - RoadW * 0.5f, SY1, SX0 + RoadW * 0.5f, SY0, RoadColor);
		// Road along world Y at X = C (horizontal on screen).
		ToScreen(FVector(C, -Edge, 0), SX0, SY0);
		ToScreen(FVector(C, Edge, 0), SX1, SY1);
		ClippedRect(SX0, SY0 - RoadW * 0.5f, SX1, SY0 + RoadW * 0.5f, RoadColor);
	}

	// On the other maps: what is not a street, and the open ground between the houses.
	if (TTMap::Chosen() != 0)
	{
		auto Area = [&](double X0, double Y0, double X1, double Y1, const FLinearColor& C)
		{
			float L, T, R, B;
			ToScreen(FVector(X1, Y0, 0), L, T);
			ToScreen(FVector(X0, Y1, 0), R, B);
			ClippedRect(L, T, R, B, C);
		};
		constexpr double Half = TTMap::Half, Lane = TTMap::Lane, Unit = TTMap::Unit;
		FLinearColor C;
		for (int32 I = 0; I < TTLogic::GridLines; ++I) for (int32 J = 0; J < TTLogic::GridLines; ++J)
		{
			const double NX = I * Unit - Half, NY = J * Unit - Half;
			if (FMath::Abs(NX + Unit * 0.5 - P.X) > Span * 0.5 + Unit || FMath::Abs(NY + Unit * 0.5 - P.Y) > Span * 0.5 + Unit)
			{
				continue;
			}
			static const char Ways[] = {'+', '=', '.', '~'};
			if (const char Letter = TTMap::BlockAt(I, J); Letter != 'H' && Letter != 'C' && Letter != 'B' && PlanColor(Letter, C))
			{
				const double From = Lane + TTLogic::SidewalkWidth, To = Unit - From;
				Area(NX + From, NY + From, NX + To, NY + To, C);
				if (Letter == 'L')
				{
					const double Mid = Unit * 0.5, R = 1000.0;
					PlanColor('~', C);
					Area(NX + Mid - R, NY + Mid - R * 0.6, NX + Mid + R, NY + Mid + R * 0.6, C);
					Area(NX + Mid - R * 0.6, NY + Mid - R, NX + Mid + R * 0.6, NY + Mid + R, C);
				}
			}
			if (PlanColor(Ways[static_cast<int32>(TTMap::FillOf(I, J))], C))
			{
				Area(NX - Lane, NY - Lane, NX + Lane, NY + Lane, C);
			}
			if (I < TTLogic::Blocks && PlanColor(Ways[static_cast<int32>(TTMap::WayAt(I, J, true))], C))
			{
				Area(NX + Lane, NY - Lane, NX + Unit - Lane, NY + Lane, C);
			}
			if (J < TTLogic::Blocks && PlanColor(Ways[static_cast<int32>(TTMap::WayAt(I, J, false))], C))
			{
				Area(NX - Lane, NY + Lane, NX + Lane, NY + Unit - Lane, C);
			}
		}
	}

	// Landmarks.
	if (GM->City)
	{
		float LX, LY;
		const float M = 7.f * UIScale;
		ToScreen(GM->City->GetHospitalLocation(), LX, LY);
		ClippedRect(LX - M, LY - M, LX + M, LY + M, FLinearColor(0.95f, 0.95f, 0.95f, 1.f));
		ClippedRect(LX - M * 0.7f, LY - M * 0.2f, LX + M * 0.7f, LY + M * 0.2f, FLinearColor(0.85f, 0.05f, 0.05f, 1.f));
		ClippedRect(LX - M * 0.2f, LY - M * 0.7f, LX + M * 0.2f, LY + M * 0.7f, FLinearColor(0.85f, 0.05f, 0.05f, 1.f));
		ToScreen(GM->City->GetStationLocation(), LX, LY);
		ClippedRect(LX - M, LY - M, LX + M, LY + M, FLinearColor(0.15f, 0.3f, 0.9f, 1.f));
	}

	// Maze compound, the corridors the player has walked and the entrance. What is still to be found stays dark.
	if (const ATTMazeMission* Mission = GM->Mission)
	{
		float AX, AY, BX, BY;
		const TTMaze::Maze& Maze = Mission->GetMaze();
		ToScreen(FVector(TTMaze::OriginX, Maze.MinY(), 0), AX, AY);
		ToScreen(FVector(TTMaze::OriginX + Maze.SizeX(), Maze.MinY() + Maze.SizeY(), 0), BX, BY);
		ClippedRect(FMath::Min(AX, BX), FMath::Min(AY, BY), FMath::Max(AX, BX), FMath::Max(AY, BY), FLinearColor(0.35f, 0.25f, 0.08f, 0.55f));
		if (bInMaze)
		{
			const FLinearColor Walked(0.62f, 0.6f, 0.54f, 0.85f);
			const float Cell = static_cast<float>(TTMaze::CellSize) * Scale, Half = Cell * 0.34f, Stub = Cell * 0.5f;
			TTMaze::Cell Here;
			Mission->CellAt(P, Here);
			const int32 Reach = FMath::CeilToInt(Size / Cell * 0.5f) + 1;
			for (int32 I = Here.I - Reach; I <= Here.I + Reach; ++I)
			{
				for (int32 J = Here.J - Reach; J <= Here.J + Reach; ++J)
				{
					const TTMaze::Cell C(I, J);
					if (!Mission->WasSeen(C))
					{
						continue;
					}
					float MX, MY;
					ToScreen(Mission->CellWorld(C), MX, MY);
					ClippedRect(MX - Half, MY - Half, MX + Half, MY + Half, Walked);
					// Openings to all sides, also those not taken yet.
					if (Maze.IsOpen(C, 0)) ClippedRect(MX - Half, MY - Stub, MX + Half, MY - Half, Walked);
					if (Maze.IsOpen(C, 1)) ClippedRect(MX + Half, MY - Half, MX + Stub, MY + Half, Walked);
					if (Maze.IsOpen(C, 2)) ClippedRect(MX - Half, MY + Half, MX + Half, MY + Stub, Walked);
					if (Maze.IsOpen(C, 3)) ClippedRect(MX - Stub, MY - Half, MX - Half, MY + Half, Walked);
				}
			}
		}
		if (GM->Story->IsRoyale())
		{
			DrawRingOnMap(GM->Royale, P, X, Y, Size, Scale);
		}
		else
		{
			float EX, EY;
			ToScreen(Mission->GetEntranceLocation(), EX, EY);
			const bool bPulse = Mission->IsCarryingBox() && FMath::Fmod(static_cast<float>(GetWorld()->GetRealTimeSeconds()), 0.6f) < 0.3f;
			const float M = (bPulse ? 9.f : 6.f) * UIScale;
			// Outside the map it sticks to the edge and shows the direction.
			EX = FMath::Clamp(EX, X + M, X + Size - M);
			EY = FMath::Clamp(EY, Y + M, Y + Size - M);
			DrawRect(FLinearColor(1.f, 0.75f, 0.1f, 1.f), EX - M, EY - M, M * 2.f, M * 2.f);
		}
		if (Mission->GetState() == ETTMissionState::Searching)
		{
			// What has to be found: a ring of gold, at the edge when it is farther away than the map shows.
			for (const FVector& Goal : Mission->GetGoals(P))
			{
				float GX, GY;
				ToScreen(Goal, GX, GY);
				const float G = 7.f * UIScale;
				GX = FMath::Clamp(GX, X + G, X + Size - G);
				GY = FMath::Clamp(GY, Y + G, Y + Size - G);
				DrawRect(FLinearColor(0.02f, 0.02f, 0.02f, 1.f), GX - G, GY - G, G * 2.f, G * 2.f);
				DrawRect(Gold, GX - G * 0.75f, GY - G * 0.75f, G * 1.5f, G * 1.5f);
				DrawRect(Pale, GX - G * 0.3f, GY - G * 0.3f, G * 0.6f, G * 0.6f);
			}
		}
		TArray<FVector> Contacts;
		Mission->GetContacts(P, Contacts);
		for (const FVector& C : Contacts)
		{
			float SX, SY;
			ToScreen(C, SX, SY);
			Marked(SX, SY, 5.5f * UIScale, FLinearColor(1.f, 0.18f, 0.08f, 1.f), 4);
		}
	}

	if (GM->Heist && (GM->Heist->IsOffered() || GM->Heist->IsActive()))
	{
		float HX, HY;
		const float H = 7.f * UIScale;
		ToScreen(GM->Heist->GetSpot(), HX, HY);
		HX = FMath::Clamp(HX, X + H, X + Size - H);
		HY = FMath::Clamp(HY, Y + H, Y + Size - H);
		DrawRect(Pale, HX - H, HY - H, H * 2.f, H * 2.f);
		DrawRect(AlarmColor, HX - H * 0.75f, HY - H * 0.75f, H * 1.5f, H * 1.5f);
		for (const TWeakObjectPtr<ATTRobber>& M : GM->Heist->GetMachines())
		{
			if (M.IsValid() && !M->IsDead())
			{
				float SX, SY;
				ToScreen(M->GetActorLocation(), SX, SY);
				Marked(SX, SY, 5.5f * UIScale, FLinearColor(1.f, 0.18f, 0.08f, 1.f), 4);
			}
		}
	}

	if (GM->Errands)
	{
		for (const FTTErrandMark& M : GM->Story->IsTale() ? GM->Tale->GetMarks() : GM->Errands->GetMarks())
		{
			float JX, JY;
			const float J = 6.f * UIScale;
			ToScreen(M.At, JX, JY);
			JX = FMath::Clamp(JX, X + J, X + Size - J);
			JY = FMath::Clamp(JY, Y + J, Y + Size - J);
			DrawMark(JX, JY, J, M.Text == TEXT("MACHINE") ? AlarmColor : HelpColor, 10);
		}
	}

	// Things to put on.
	for (TActorIterator<ATTPickup> It(GetWorld()); It; ++It)
	{
		if (It->GetKind() == ETTPickupKind::Clothes)
		{
			float SX, SY;
			ToScreen(It->GetActorLocation(), SX, SY);
			Marked(SX, SY, 5.f * UIScale, FLinearColor(0.8f, 0.4f, 1.f, 1.f), 3);
		}
	}

	// Police.
	if (GM->Wanted)
	{
		TArray<FVector> Officers, Cars;
		GM->Wanted->GetPoliceLocations(Officers, Cars);
		const bool bRed = FMath::Fmod(static_cast<float>(GetWorld()->GetRealTimeSeconds()), 1.f) < 0.5f;
		const FLinearColor Siren = GM->Wanted->GetWantedLevel() > 0 ? (bRed ? FLinearColor(1.f, 0.15f, 0.15f) : FLinearColor(0.2f, 0.4f, 1.f)) : FLinearColor(0.3f, 0.45f, 0.9f);
		for (const FVector& L : Officers)
		{
			float SX, SY;
			ToScreen(L, SX, SY);
			const float R = 3.f * UIScale;
			ClippedRect(SX - R, SY - R, SX + R, SY + R, Siren);
		}
		for (const FVector& L : Cars)
		{
			float SX, SY;
			ToScreen(L, SX, SY);
			const float R = 5.f * UIScale;
			ClippedRect(SX - R, SY - R, SX + R, SY + R, Siren);
		}
	}

	DrawMapFigure(FVector2D(CX, CY), Pawn);

	DrawOutline(X, Y, Size, Size, FLinearColor(1.f, 1.f, 1.f, 0.6f), 2.f);
	Label(TEXT("N"), CX, Y + 4.f * UIScale, 15.f, Pale, true, 0.5f);
}

void ATTHUD::DrawRingOnMap(const ATTRoyale* Royale, const FVector& P, float X, float Y, float Size, float Scale)
{
	if (!Royale || !Royale->IsOn())
	{
		return;
	}
	const FVector2D Middle(X + Size * 0.5f, Y + Size * 0.5f), Low(X, Y), High(X + Size, Y + Size);
	auto ToMap = [&](const FVector2D& W) { return Middle + FVector2D(W.Y - P.Y, P.X - W.X) * Scale; };
	auto Circle = [&](const TTLogic::Vec2& C, double Radius, const FLinearColor& Color, bool bDashed)
	{
		constexpr int32 Parts = 240;
		for (int32 K = 0; K < Parts; ++K)
		{
			const double A = UE_TWO_PI * K / Parts, B = UE_TWO_PI * (K + 1) / Parts;
			const FVector2D From = ToMap(FVector2D(C.X + FMath::Cos(A) * Radius, C.Y + FMath::Sin(A) * Radius)), To = ToMap(FVector2D(C.X + FMath::Cos(B) * Radius, C.Y + FMath::Sin(B) * Radius));
			const auto Inside = [&](const FVector2D& Q) { return Q.X > Low.X && Q.Y > Low.Y && Q.X < High.X && Q.Y < High.Y; };
			if ((!bDashed || K % 4 < 2) && Inside(From) && Inside(To))
			{
				DrawLine(From.X, From.Y, To.X, To.Y, Color, 3.f * UIScale);
			}
		}
	};
	const TTRoyale::Ring& R = Royale->GetMatch().Circle;
	Circle(R.Middle, R.Radius, R.bCloses ? FLinearColor(1.f, 0.35f, 0.1f) : FLinearColor(0.2f, 0.6f, 1.f), false);
	if (R.NextRadius < R.Radius)
	{
		Circle(R.NextMiddle, R.NextRadius, Pale, true);
	}
	auto Dot = [&](const FVector& W, float Half, const FLinearColor& Color, bool bStick, bool bEnemy = false)
	{
		FVector2D At = ToMap(FVector2D(W.X, W.Y));
		if (bStick)
		{
			At = FVector2D(FMath::Clamp(At.X, Low.X + Half, High.X - Half), FMath::Clamp(At.Y, Low.Y + Half, High.Y - Half));
		}
		if (At.X >= Low.X + Half && At.Y >= Low.Y + Half && At.X <= High.X - Half && At.Y <= High.Y - Half)
		{
			if (bEnemy)
			{
				DrawMark(At.X, At.Y, Half * 1.3f, Color, 4);
			}
			else
			{
				DrawRect(Color, At.X - Half, At.Y - Half, Half * 2.f, Half * 2.f);
			}
		}
	};
	FVector Way;
	if (!Royale->IsOver() && Royale->GetWay(P, Way) > 0.f)
	{
		Dot(Way, 7.f * UIScale, Gold, true);
	}
	TArray<FVector> Others, Hunters;
	Royale->GetContacts(Others, Hunters);
	for (const FVector& W : Others)
	{
		Dot(W, 3.5f * UIScale, FLinearColor(0.55f, 0.2f, 0.16f), false, true);
	}
	for (const FVector& W : Hunters)
	{
		Dot(W, 4.5f * UIScale, FLinearColor(1.f, 0.18f, 0.08f), false, true);
	}
}

void ATTHUD::DrawMark(float X, float Y, float R, const FLinearColor& Color, int32 Corners)
{
	for (const bool bRim : {true, false})
	{
		TArray<FCanvasUVTri> Parts;
		const double Far = R + (bRim ? 1.8f * UIScale : 0.f);
		const FLinearColor C = bRim ? FLinearColor(0.f, 0.f, 0.f, 0.85f * Color.A) : Color;
		const auto At = [&](int32 K) { const double A = UE_TWO_PI * K / Corners; return FVector2D(X + FMath::Sin(A) * Far, Y - FMath::Cos(A) * Far); };
		for (int32 K = 0; K < Corners; ++K)
		{
			FCanvasUVTri& T = Parts.AddDefaulted_GetRef();
			T.V0_Pos = FVector2D(X, Y);
			T.V1_Pos = At(K);
			T.V2_Pos = At(K + 1);
			T.V0_Color = T.V1_Color = T.V2_Color = C;
		}
		FCanvasTriangleItem Item(Parts, GWhiteTexture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
}

void ATTHUD::DrawStar(float X, float Y, float R, bool bHas, float Alpha)
{
	const FLinearColor Rim = Fade(bHas ? Gold : Dim, Alpha);
	for (const double Size : {1.0, 0.72})
	{
		if (Size < 1.0 && bHas)
		{
			break;
		}
		TArray<FCanvasUVTri> Parts;
		const auto At = [&](int32 K) { const double A = UE_PI * K / 5, Far = (K % 2 ? 0.42 : 1.0) * R * Size; return FVector2D(X + FMath::Sin(A) * Far, Y - FMath::Cos(A) * Far); };
		for (int32 K = 0; K < 10; ++K)
		{
			FCanvasUVTri& T = Parts.AddDefaulted_GetRef();
			T.V0_Pos = FVector2D(X, Y);
			T.V1_Pos = At(K);
			T.V2_Pos = At(K + 1);
			T.V0_Color = T.V1_Color = T.V2_Color = Size < 1.0 ? FLinearColor(0.012f, 0.014f, 0.02f, Alpha) : Rim;
		}
		FCanvasTriangleItem Item(Parts, GWhiteTexture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
}

void ATTHUD::DrawStars(const UTTProfile& P, int32 Act, float X, float Y, float R)
{
	for (int32 K = 0; K < TTTale::Scenes; ++K)
	{
		DrawStar(X + R + K * R * 2.5f, Y, R, P.GetTally(TTFeat::Count::Stars) >> (Act * TTTale::Scenes + K) & 1);
	}
}

float ATTHUD::DrawCase(const UTTProfile& P, float X, float Y, float W)
{
	const float S = 19.f * FMath::Min(TextScale, 1.1f), High = S * 1.42f * UIScale, Top = Y, Gap = 50.f * UIScale, Half = W * 0.56f;
	const auto Head = [&](const FString& Words, float Left)
	{
		Label(Words, Left, Y, S, Gold, true);
		Y += High * 1.15f;
	};
	const auto Tell = [&](const TArray<FString>& All, float Left, float Wide)
	{
		for (const FString& One : All)
		{
			DrawRect(Dim, Left, Y + S * 0.62f * UIScale, 5.f * UIScale, 5.f * UIScale);
			for (const FString& R : Wrap(One, S, Wide - 18.f * UIScale, false))
			{
				Label(R, Left + 18.f * UIScale, Y, S, Pale);
				Y += High;
			}
		}
		if (All.IsEmpty())
		{
			Label(TEXT("Nothing yet."), Left, Y, S, Dim);
			Y += High;
		}
		Y += High * 0.55f;
	};
	TArray<FString> Known, Said, Met;
	for (int32 A = 1; A < TTTale::Acts; ++A)
	{
		if (P.TaleSeen >> (A * TTTale::Scenes) & 1)
		{
			for (const TTStory::Line& L : TTTale::RecapFor(A))
			{
				Known.Add(UTF8_TO_TCHAR(L.Text));
			}
		}
	}
	for (int32 K = 0; K < TTTale::Choices; ++K)
	{
		const TTTale::Choice& C = TTTale::ChoiceOf(K);
		if (TTTale::IsPast(P.TaleSeen, P.TaleDone, C.Scene))
		{
			const bool bYes = (static_cast<unsigned>(P.TaleKept) & C.Bit) != 0;
			Said.Add(bYes ? UTF8_TO_TCHAR(C.Yes) : UTF8_TO_TCHAR(C.No));
		}
	}
	for (int32 N = 0; N < TTTale::Last; ++N)
	{
		const TTTalk::Person Who = TTTale::SceneOf(N / TTTale::Scenes, N % TTTale::Scenes).Who;
		if (Who != TTTalk::Person::None && TTTale::IsPast(P.TaleSeen, P.TaleDone, N))
		{
			Met.AddUnique(UTF8_TO_TCHAR(TTTalk::CastOf(Who).With.Who.c_str()));
		}
	}
	Head(TEXT("WHAT YOU KNOW"), X);
	Tell(Known, X, Half);
	Head(TEXT("WHAT YOU SAID"), X);
	Tell(Said, X, Half);
	const float Low = Y, Right = X + Half + Gap, Wide = W - Half - Gap;
	Y = Top;
	Head(FString::Printf(TEXT("WHOM YOU HAVE MET   %d"), Met.Num()), Right);
	Tell(Met, Right, Wide);
	Head(FString::Printf(TEXT("STARS   %d / %d"), TTFeat::Worth(TTFeat::Count::Stars, P.GetTally(TTFeat::Count::Stars)), TTTale::Last), Right);
	for (int32 A = 0; A < TTTale::Acts; ++A)
	{
		const float R = S * 0.5f * UIScale;
		DrawStars(P, A, Right, Y + S * 0.72f * UIScale, R);
		Label(UTF8_TO_TCHAR(TTTale::ActOf(A).Name), Right + R * 15.f, Y, S, Pale);
		Y += High;
	}
	Y += High * 0.55f;
	const int32 Found = TTFeat::Worth(TTFeat::Count::Tapes, P.GetTally(TTFeat::Count::Tapes));
	Head(FString::Printf(TEXT("%s   %d / %d"), *ATTTale::TapesName(P), Found, TTTale::Tapes), Right);
	if (Found == 0)
	{
		for (const FString& R : Wrap(TEXT("Two are hidden in the house of every act. Listen on the stairs, and look on the roof."), S, Wide, false))
		{
			Label(R, Right, Y, S, Dim);
			Y += High;
		}
	}
	return FMath::Max(Low, Y);
}

void ATTHUD::DrawMapFigure(const FVector2D& At, const APawn* Pawn)
{
	auto Fill = [this](const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
	{
		FCanvasTriangleItem Item(A, B, C, GWhiteTexture);
		Item.SetColor(Color);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	};
	auto Forward = [](float YawDegrees)
	{
		const float Yaw = FMath::DegreesToRadians(YawDegrees);
		return FVector2D(FMath::Sin(Yaw), -FMath::Cos(Yaw));
	};
	const double U = UIScale;
	// Where the camera looks: a fan of light.
	const float View = PlayerOwner ? PlayerOwner->GetControlRotation().Yaw : Pawn->GetActorRotation().Yaw;
	for (int32 K = -3; K < 3; ++K)
	{
		Fill(At, At + Forward(View + K * 11.f) * 46.0 * U, At + Forward(View + (K + 1) * 11.f) * 46.0 * U, FLinearColor(1.f, 0.85f, 0.4f, 0.28f));
	}
	// The character from above: shoulders, hair, face to the front and a pointer on the rim.
	const FVector2D Front = Forward(Pawn->GetActorRotation().Yaw), Side(-Front.Y, Front.X);
	auto Round = [&](const FVector2D& Middle, double Along, double Across, const FLinearColor& Color)
	{
		constexpr int32 Parts = 20;
		for (int32 K = 0; K < Parts; ++K)
		{
			const double A = UE_TWO_PI * K / Parts, B = UE_TWO_PI * (K + 1) / Parts;
			Fill(Middle, Middle + (Front * FMath::Cos(A) * Along + Side * FMath::Sin(A) * Across) * U, Middle + (Front * FMath::Cos(B) * Along + Side * FMath::Sin(B) * Across) * U, Color);
		}
	};
	const FLinearColor Rim(0.01f, 0.01f, 0.015f, 1.f);
	Fill(At + Front * 22.0 * U, At + (Front * 9.0 + Side * 9.0) * U, At + (Front * 9.0 - Side * 9.0) * U, Rim);
	Fill(At + Front * 19.0 * U, At + (Front * 9.0 + Side * 6.5) * U, At + (Front * 9.0 - Side * 6.5) * U, Gold);
	Round(At, 9.0, 14.5, Rim);
	Round(At, 7.0, 12.5, FLinearColor(0.95f, 0.3f, 0.07f, 1.f));
	Round(At + Front * 1.0 * U, 7.6, 7.2, Rim);
	Round(At + Front * 2.6 * U, 5.0, 5.2, FLinearColor(0.86f, 0.6f, 0.44f, 1.f));
	Round(At - Front * 0.6 * U, 5.2, 5.9, FLinearColor(0.09f, 0.045f, 0.025f, 1.f));
}

void ATTHUD::DrawVehicleInfo(const APawn* Pawn)
{
	const ATTVehicle* Vehicle = Cast<ATTVehicle>(Pawn);
	if (!Vehicle)
	{
		return;
	}
	const float X = Canvas->ClipX - 92.f * UIScale, Y = Canvas->ClipY - 104.f * UIScale;
	Label(FString::FromInt(FMath::RoundToInt(Vehicle->GetSpeedKmh())), X, Y, 58.f, Pale, true, 1.f);
	Label(TEXT("km/h"), X + 8.f * UIScale, Y + 34.f * UIScale, 20.f, Dim);
	Label(UTF8_TO_TCHAR(Vehicle->GetKind().Name), Canvas->ClipX - 40.f * UIScale, Y - 74.f * UIScale, 15.f, Dim, false, 1.f);
}

void ATTHUD::DrawPrompt(const ATTPlayerCharacter* Player, const APawn* Pawn)
{
	FString Key = bGamepad ? FString(TEXT("[Y]  ")) : Keyed(TEXT("[F]  "));
	if (Player->IsInVehicle())
	{
		Label(Key + TEXT("Get out"), Canvas->ClipX - 40.f * UIScale, Canvas->ClipY - 148.f * UIScale, 18.f, Dim, false, 1.f);
		return;
	}
	const ATTVehicle* Near = Player->GetNearbyVehicle();
	const ATTFolk* Folk = ATTFolk::Get(this);
	FString What = Folk ? Folk->GetPrompt(Near != nullptr) : FString();
	if (What.IsEmpty() && Near)
	{
		const TTCar::Kind& Kind = Near->GetKind();
		What = Near->IsPolice() ? FString(TEXT("Take the police car")) : FString::Printf(TEXT("%s: %s"), Near->HasAIDriver() ? TEXT("Take") : Kind.Driver == TTCar::Seat::Saddle ? TEXT("Get on") : TEXT("Get in"), UTF8_TO_TCHAR(Kind.Name));
	}
	if (What.IsEmpty())
	{
		Key = bGamepad ? FString(TEXT("[A]  ")) : Keyed(TEXT("[Space]  "));
		What = Player->GetLeapHint();
	}
	if (!What.IsEmpty())
	{
		const FString Text = Key + What;
		const float W = static_cast<float>(Measure(Text, 22.f, true).X) + 36.f * UIScale;
		const float Y = Canvas->ClipY * 0.72f;
		Panel(Canvas->ClipX * 0.5f - W * 0.5f, Y - 8.f * UIScale, W, 44.f * UIScale);
		Label(Text, Canvas->ClipX * 0.5f, Y, 22.f, Pale, true, 0.5f);
	}
}

void ATTHUD::DrawScope(const ATTPlayerCharacter* Player)
{
	const float Share = FMath::Clamp((Player->GetScope() - 0.5f) * 2.f, 0.f, 1.f);
	if (Share <= 0.f)
	{
		return;
	}
	const FVector2D Middle(Canvas->ClipX * 0.5, Canvas->ClipY * 0.5);
	const double Edge = Canvas->ClipY * 0.44, Corner = Middle.Size() + 4.0;
	const FLinearColor None(0.f, 0.f, 0.f, 0.f), Black(0.f, 0.f, 0.f, Share);
	constexpr int32 Parts = 72;
	TArray<FCanvasUVTri> Tube;
	auto Ring = [&](double In, double Out, const FLinearColor& A, const FLinearColor& B)
	{
		for (int32 K = 0; K < Parts; ++K)
		{
			const double T0 = UE_TWO_PI * K / Parts, T1 = UE_TWO_PI * (K + 1) / Parts;
			const FVector2D D0(FMath::Cos(T0), FMath::Sin(T0)), D1(FMath::Cos(T1), FMath::Sin(T1));
			auto Add = [&](const FVector2D& P0, const FLinearColor& C0, const FVector2D& P1, const FLinearColor& C1, const FVector2D& P2, const FLinearColor& C2)
			{
				FCanvasUVTri& T = Tube.AddDefaulted_GetRef();
				T.V0_Pos = P0; T.V1_Pos = P1; T.V2_Pos = P2;
				T.V0_Color = C0; T.V1_Color = C1; T.V2_Color = C2;
			};
			Add(Middle + D0 * In, A, Middle + D0 * Out, B, Middle + D1 * Out, B);
			Add(Middle + D0 * In, A, Middle + D1 * Out, B, Middle + D1 * In, A);
		}
	};
	Ring(Edge * 0.90, Edge, None, Black); // the soft edge of the tube
	Ring(Edge, Corner, Black, Black);
	FCanvasTriangleItem Shade(Tube, GWhiteTexture);
	Shade.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Shade);

	// Dark posts from the edge, thin red lines that glow in the middle, so that they are seen in the day and at night.
	const float CX = static_cast<float>(Middle.X), CY = static_cast<float>(Middle.Y), R = static_cast<float>(Edge), Thick = 4.f * UIScale, Thin = FMath::Max(1.f, 1.2f * UIScale), From = R * 0.34f, Gap = R * 0.02f;
	const FLinearColor Post(0.f, 0.f, 0.f, 0.85f * Share), Glow(1.f, 0.10f, 0.06f, 0.9f * Share);
	DrawRect(Post, CX - R, CY - Thick * 0.5f, R - From, Thick);
	DrawRect(Post, CX + From, CY - Thick * 0.5f, R - From, Thick);
	DrawRect(Post, CX - Thick * 0.5f, CY + From, Thick, R - From);
	DrawRect(Glow, CX - From, CY - Thin * 0.5f, From - Gap, Thin);
	DrawRect(Glow, CX + Gap, CY - Thin * 0.5f, From - Gap, Thin);
	DrawRect(Glow, CX - Thin * 0.5f, CY + Gap, Thin, From - Gap);
	DrawRect(Glow, CX - Thin * 0.5f, CY - From, Thin, From - Gap);
	DrawRect(Glow, CX - Thin, CY - Thin, Thin * 2.f, Thin * 2.f);
	for (int32 K = 1; K < 4; ++K)
	{
		const float At = From * K / 4.f, Half = 4.f * UIScale;
		DrawRect(Glow, CX - Half, CY + At, Half * 2.f, Thin);
		DrawRect(Glow, CX - At, CY - Half * 0.6f, Thin, Half * 1.2f);
		DrawRect(Glow, CX + At, CY - Half * 0.6f, Thin, Half * 1.2f);
	}
	const FString Far = Player->GetScopeMetres() > 0 ? FString::Printf(TEXT("%d m"), Player->GetScopeMetres()) : FString(TEXT("- m"));
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.62f * Share), CX + R * 0.40f - 9.f * UIScale, CY + R * 0.36f - 5.f * UIScale, 84.f * UIScale, 54.f * UIScale);
	Label(Far, CX + R * 0.40f, CY + R * 0.36f, 21.f, FLinearColor(1.f, 0.42f, 0.30f, Share), true);
	Label(FString::Printf(TEXT("%.0fx"), TTWeapons::ZoomOf(Player->GetCurrentWeapon())), CX + R * 0.40f, CY + R * 0.36f + 25.f * UIScale, 16.f, FLinearColor(1.f, 0.42f, 0.30f, 0.8f * Share), false);
}

void ATTHUD::DrawCrosshair(const ATTPlayerCharacter* Player)
{
	if (Player->IsInVehicle() || Player->IsDead() || Player->IsUnarmed() || Player->IsScoped())
	{
		return;
	}
	const float CX = Canvas->ClipX * 0.5f, CY = Canvas->ClipY * 0.5f;
	const bool bAim = Player->IsAiming();
	const float Gap = (bAim ? 4.f : 7.f) * UIScale, Len = (bAim ? 9.f : 6.f) * UIScale, T = 2.f * UIScale;
	const FLinearColor C(1.f, 1.f, 1.f, bAim ? 0.95f : 0.5f);
	DrawRect(C, CX - Gap - Len, CY - T * 0.5f, Len, T);
	DrawRect(C, CX + Gap, CY - T * 0.5f, Len, T);
	DrawRect(C, CX - T * 0.5f, CY - Gap - Len, T, Len);
	DrawRect(C, CX - T * 0.5f, CY + Gap, T, Len);
}

void ATTHUD::DrawWeapon(const ATTPlayerCharacter* Player)
{
	if (Player->IsInVehicle() || Player->IsDead() || Player->IsUnarmed())
	{
		return;
	}
	const TTWeapons::Weapon W = Player->GetCurrentWeapon();
	const TTWeapons::Ammo& Ammo = Player->GetAmmo(W);
	const float Right = Canvas->ClipX - 36.f * UIScale;
	const float Y = Canvas->ClipY - 92.f * UIScale;
	const FString Reserve = Ammo.Reserve < 0 ? FString(TEXT("/ unlimited")) : FString::Printf(TEXT("/ %d"), Ammo.Reserve);
	const float RW = static_cast<float>(Measure(Reserve, 20.f, false).X);
	Label(Reserve, Right, Y + 24.f * UIScale, 20.f, Dim, false, 1.f);
	Label(FString::FromInt(Ammo.Mag), Right - RW - 8.f * UIScale, Y, 46.f, Ammo.Mag == 0 ? FLinearColor(1.f, 0.35f, 0.25f) : Pale, true, 1.f);
	Label(UTF8_TO_TCHAR(TTWeapons::Spec(W).Name), Right, Y - 24.f * UIScale, 20.f, Gold, true, 1.f);

	// One icon per slot: gold = in the hand, grey = owned, dark = not found yet.
	const float SlotW = 64.f * UIScale, SlotH = 32.f * UIScale, Gap = 10.f * UIScale;
	for (int32 K = 0; K < TTWeapons::PlayerWeaponCount; ++K)
	{
		const TTWeapons::Weapon Slot = static_cast<TTWeapons::Weapon>(K);
		const float X = Right - (TTWeapons::PlayerWeaponCount - K) * (SlotW + Gap) + Gap;
		const FLinearColor Color = Slot == W ? Gold : Player->OwnsWeapon(Slot) ? FLinearColor(0.55f, 0.55f, 0.6f, 0.85f) : FLinearColor(0.f, 0.f, 0.f, 0.55f);
		// A dark copy below keeps it readable in front of a bright street.
		DrawIcon(TTStreet::WeaponIcon(K), X + 1.5f * UIScale, Y - 62.f * UIScale, SlotW, SlotH, FLinearColor(0.f, 0.f, 0.f, 0.5f));
		if (!DrawIcon(TTStreet::WeaponIcon(K), X, Y - 63.5f * UIScale, SlotW, SlotH, Color))
		{
			DrawRect(Color, X, Y - 38.f * UIScale, SlotW, 5.f * UIScale);
		}
	}
	if (Player->IsReloading())
	{
		const float BarW = 150.f * UIScale, CX = Canvas->ClipX * 0.5f, BY = Canvas->ClipY * 0.5f + 44.f * UIScale;
		Bar(CX - BarW * 0.5f, BY, BarW, 5.f * UIScale, Player->GetReloadFraction(), Gold);
		Label(TEXT("RELOADING"), CX, BY + 9.f * UIScale, 16.f, Pale, false, 0.5f);
	}
}

void ATTHUD::DrawMessage(const ATTGameMode* GM)
{
	const float Alpha = GM->GetMessageAlpha();
	if (Alpha > 0.f)
	{
		const float Size = 40.f * TextScale;
		float Y = Canvas->ClipY * 0.25f;
		const bool bWeapon = GM->GetMessageWeapon() >= 0, bGood = GM->GetMessageGood() >= 0;
		if (bWeapon || bGood || GM->GetMessageThing() >= 0)
		{
			const float H = 84.f * UIScale, W = bWeapon ? H * 2.f : H;
			DrawIcon(bWeapon ? TTStreet::WeaponIcon(GM->GetMessageWeapon()) : bGood ? TTStreet::GoodIcon(GM->GetMessageGood()) : TTStreet::ThingIcon(GM->GetMessageThing()), (Canvas->ClipX - W) * 0.5f, Y - H - 6.f * UIScale, W, H, FLinearColor(1.f, 1.f, 1.f, Alpha));
		}
		for (const FString& Row : Wrap(Keyed(GM->GetMessage()), Size, Canvas->ClipX * 0.86f, true))
		{
			Label(Row, Canvas->ClipX * 0.5f, Y, Size, Fade(GM->GetMessageColor(), Alpha), true, 0.5f);
			Y += Size * 1.2f * UIScale;
		}
	}
}

void ATTHUD::DrawObjective(const ATTGameMode* GM, const APawn* Pawn)
{
	const ATTMazeMission* Mission = GM->Mission;
	if (!Mission)
	{
		return;
	}
	const float T = TextScale;
	const int32 Vault = GM->Story->GetVault();
	const FString Job = UTF8_TO_TCHAR(Mission->GetJob().Name);
	const ATTRoyale* Royale = GM->Royale && GM->Royale->IsOn() ? GM->Royale.Get() : nullptr;
	const ATTTale* Tale = GM->Tale && GM->Tale->IsOn() ? GM->Tale.Get() : nullptr;
	const FString Head = Tale ? Tale->GetTitle() : Royale ? FString::Printf(TEXT("BATTLE ROYALE  -  %s"), UTF8_TO_TCHAR(TTStory::LevelFor(Royale->GetMatch().Level).Name))
		: Vault <= TTStory::Chapters ? FString::Printf(TEXT("VAULT %d OF %d  -  %s"), Vault, TTStory::Chapters, *Job) : FString::Printf(TEXT("VAULT %d  -  %s"), Vault, *Job);
	const FString Told = Tale ? Tale->GetObjective() : FString();
	const FString Text = !Told.IsEmpty() ? Told : Royale ? Royale->GetObjectiveText() : Mission->GetObjectiveText();
	FString Facts;
	if (!Told.IsEmpty())
	{
		Facts = FString::Printf(TEXT("Act %s: %s"), UTF8_TO_TCHAR(TTTale::NumeralOf(Tale->GetAct())), UTF8_TO_TCHAR(TTTale::ActOf(Tale->GetAct()).Name));
	}
	else if (Royale)
	{
		const TTRoyale::Match& M = Royale->GetMatch();
		Facts = FString::Printf(TEXT("%d of %d left   %d %s   %s"), M.Alive, M.Crowd, M.PlayerOut, UTF8_TO_TCHAR(TTRoyale::OutWord(M.Crowd)), *ClockText(static_cast<float>(M.Time)));
	}
	else if (Mission->GetState() == ETTMissionState::Searching || Mission->GetState() == ETTMissionState::Escaping)
	{
		Facts = FString::Printf(TEXT("%s   good time %s"), *ClockText(Mission->GetRunSeconds()), *ClockText(Mission->GetParSeconds()));
		if (Mission->GetRobbersTotal() > 0)
		{
			Facts += FString::Printf(TEXT("   %s %d"), GM->Story->IsZombies() ? TEXT("zombies") : TEXT("machines"), Mission->GetRobbersAlive());
		}
		else if (GM->Story->IsExplorer())
		{
			Facts += TEXT("   explorer mode: no machines");
		}
		const int32 Signal = Pawn ? Mission->GetSignal(Pawn->GetActorLocation()) : -1;
		if (Signal >= 0)
		{
			Facts += FString::Printf(TEXT("   signal %d m"), Signal);
		}
	}
	// What the star of the scene asks for; dim as soon as it cannot be earned any more.
	const FString Star = Tale ? Tale->GetStarText() : FString();
	const float W = FMath::Max(FMath::Max3(Measure(Head, 17.f * T, true).X, Measure(Text, 23.f * T, true).X, Measure(Facts, 18.f * T, false).X), Star.IsEmpty() ? 0.f : Measure(Star, 17.f * T, true).X + 26.f * UIScale * T) + 40.f * UIScale;
	const float X = 32.f * UIScale, Y = 28.f * UIScale, More = Star.IsEmpty() ? 0.f : 26.f, H = ((Facts.IsEmpty() ? 68.f : 94.f) + More) * UIScale * T;
	Panel(X, Y, W, H, 1.f, true);
	ObjectiveEnd = FVector2D(X + W, Y + H);
	if (!Star.IsEmpty())
	{
		const bool bCan = Tale->HasStar();
		DrawStar(X + 28.f * UIScale, Y + H - 21.f * UIScale * T, 8.f * UIScale * T, bCan);
		Label(Star, X + 20.f * UIScale + 26.f * UIScale * T, Y + H - 33.f * UIScale * T, 17.f * T, bCan ? Pale : Dim, true);
	}
	Label(Head, X + 20.f * UIScale, Y + 9.f * UIScale * T, 17.f * T, Gold, true);
	Label(Text, X + 20.f * UIScale, Y + 31.f * UIScale * T, 23.f * T, Pale, true);
	if (!Facts.IsEmpty())
	{
		Label(Facts, X + 20.f * UIScale, Y + 62.f * UIScale * T, 18.f * T, Pale);
	}
}

void ATTHUD::DrawQuestPanel(const FString& Head, const FString& Text, const FLinearColor& Color, int32 Bars)
{
	const float T = TextScale, Left = 20.f * UIScale, BarW = 13.f * UIScale * T, BarGap = 5.f * UIScale * T;
	const float TextW = static_cast<float>(Measure(Text, 21.f * T, true).X), More = Bars < 0 ? 0.f : TTErrand::SignalBars * (BarW + BarGap) + 16.f * UIScale;
	const float W = FMath::Max(static_cast<float>(Measure(Head, 17.f * T, true).X), TextW + More) + 2.f * Left;
	const float X = 32.f * UIScale, Y = 28.f * UIScale + 104.f * UIScale * T, H = 64.f * UIScale * T;
	Panel(X, Y, W, H, 1.f);
	DrawRect(Color, X, Y, 4.f * UIScale, H);
	Label(Head, X + Left, Y + 8.f * UIScale * T, 17.f * T, Color, true);
	Label(Text, X + Left, Y + 29.f * UIScale * T, 21.f * T, Pale, true);
	for (int32 K = 0; Bars >= 0 && K < TTErrand::SignalBars; ++K)
	{
		// Higher from bar to bar, as on a radio.
		const float Tall = (8.f + 3.f * K) * UIScale * T, BX = X + Left + TextW + 16.f * UIScale + K * (BarW + BarGap);
		DrawRect(K < Bars ? Color : Fade(Pale, 0.22f), BX, Y + 55.f * UIScale * T - Tall, BarW, Tall);
	}
}

void ATTHUD::DrawQuestion(const FString& Head, const FString& Text, const FLinearColor& Color, float Share)
{
	const float T = TextScale;
	const FString Keys = bGamepad ? FString(TEXT("[D-pad up]  Yes        [D-pad down]  No")) : Keyed(TEXT("[Y]  Yes        [N]  No"));
	const float W = FMath::Max3(Measure(Head, 17.f * T, true).X, Measure(Text, 27.f * T, true).X, Measure(Keys, 20.f * T, true).X) + 80.f * UIScale;
	const float H = 110.f * UIScale * T, C = Canvas->ClipX * 0.5f, X = C - W * 0.5f, Y = Canvas->ClipY * 0.31f;
	Panel(X, Y, W, H, 1.15f);
	DrawRect(Color, X, Y + H - 4.f * UIScale, W * FMath::Clamp(Share, 0.f, 1.f), 4.f * UIScale);
	Label(Head, C, Y + 10.f * UIScale * T, 17.f * T, Color, true, 0.5f);
	Label(Text, C, Y + 32.f * UIScale * T, 27.f * T, Pale, true, 0.5f);
	Label(Keys, C, Y + 70.f * UIScale * T, 20.f * T, Gold, true, 0.5f);
}

void ATTHUD::DrawQuests(const ATTGameMode* GM, const APawn* Pawn)
{
	const ATTHeistQuest* Heist = GM->Heist;
	const ATTErrands* Errands = GM->Errands;
	if (!Heist || !Errands || !Pawn || GM->IsPlayerRespawning())
	{
		return;
	}
	if (Errands->IsActive())
	{
		int32 Bars = -1;
		const FString Text = Errands->GetStatus(Bars);
		DrawQuestPanel(FString(TEXT("SIDE JOB  -  ")) + UTF8_TO_TCHAR(Errands->GetJob().Name), FString::Printf(TEXT("%s   %s"), *Text, *ClockText(FMath::CeilToFloat(Errands->GetSecondsLeft()))), HelpColor, Bars);
	}
	else if (Heist->IsActive())
	{
		DrawQuestPanel(TEXT("SIDE QUEST  -  ROBBERY"), FString::Printf(TEXT("Stop the robbers: %d left   %s"), Heist->GetMachinesLeft(), *ClockText(Heist->GetSecondsLeft())), AlarmColor);
	}
	if (Heist->IsOffered())
	{
		DrawQuestion(FString::Printf(TEXT("ROBBERY  %d m AWAY"), FMath::RoundToInt32(FVector::Dist2D(Pawn->GetActorLocation(), Heist->GetSpot()) / 100.0)), TEXT("Help the police?"), AlarmColor,
			Heist->GetSecondsLeft() / static_cast<float>(TTQuest::OfferSeconds));
	}
	else if (Errands->IsAsked())
	{
		DrawQuestion(FString::Printf(TEXT("%s   +$%d"), UTF8_TO_TCHAR(Errands->GetJob().Name), Errands->GetJob().Pay), UTF8_TO_TCHAR(Errands->GetJob().Question), HelpColor,
			Errands->GetSecondsLeft() / static_cast<float>(TTErrand::AskSeconds));
	}
}

FString ATTHUD::Keyed(const FString& Text) const
{
	const ATTPlayerController* PC = Cast<ATTPlayerController>(PlayerOwner);
	return PC ? PC->WithKeys(Text) : Text;
}

void ATTHUD::DrawFeat(const ATTGameMode* GM)
{
	ATTStoryDirector::FNotice N;
	if (!GM->Story->GetNotice(N))
	{
		return;
	}
	// Below the stars of the police, at the right edge.
	const float T = TextScale, Edge = 20.f * UIScale, A = N.Share;
	const TArray<FString> Rows = Wrap(N.Text, 18.f * T, 500.f * UIScale * T, false);
	float W = FMath::Max(static_cast<float>(Measure(N.Head, 16.f * T, true).X), static_cast<float>(Measure(N.Title, 26.f * T, true).X));
	for (const FString& Row : Rows)
	{
		W = FMath::Max(W, static_cast<float>(Measure(Row, 18.f * T, false).X));
	}
	W += 2.f * Edge;
	const float X = Canvas->ClipX - 32.f * UIScale - W * FMath::Lerp(0.8f, 1.f, A), Y = 108.f * UIScale, Step = 24.f * UIScale * T, H = 68.f * UIScale * T + Rows.Num() * Step;
	Panel(X, Y, W, H, 1.15f * A);
	DrawRect(Fade(Gold, A), X, Y, 4.f * UIScale, H);
	Label(N.Head, X + Edge, Y + 9.f * UIScale * T, 16.f * T, Fade(Gold, A), true);
	Label(N.Title, X + Edge, Y + 28.f * UIScale * T, 26.f * T, Fade(Pale, A), true);
	for (int32 K = 0; K < Rows.Num(); ++K)
	{
		Label(Rows[K], X + Edge, Y + 62.f * UIScale * T + K * Step, 18.f * T, Fade(Pale, A));
	}
}

float ATTHUD::DrawRecords(const UTTProfile& P, float X, float Y, float W)
{
	const bool bAll = !P.IsExplorer();
	const float Rows = 1.25f + FMath::Max(static_cast<int32>(TTFeat::Lines().size()) + 2, static_cast<int32>(TTFeat::Feats().size()));
	// All of it stays above the two buttons.
	const float High = FMath::Min(18.f * FMath::Min(TextScale, 1.1f) * 1.62f * UIScale, (Canvas->ClipY - Y - 176.f * UIScale) / Rows);
	const float S = FMath::Min(18.f * FMath::Min(TextScale, 1.1f), High / UIScale / 1.32f), Top = Y, Column = W * 0.29f;
	Label(TEXT("WHAT YOU HAVE DONE"), X, Y, S, Gold, true);
	Y += High * 1.25f;
	const auto Line = [&](const FString& Name, const FString& Value)
	{
		Label(Name, X, Y, S, Pale);
		Label(Value, X + Column, Y, S, Pale, true, 1.f);
		Y += High;
	};
	const int32 Shots = P.GetTally(TTFeat::Count::Shots);
	for (const TTFeat::Line& L : TTFeat::Lines())
	{
		if (bAll || !L.bWeapons)
		{
			Line(UTF8_TO_TCHAR(L.Title), UTF8_TO_TCHAR(TTFeat::Value(L.What, P.GetTally(L.What), Shots).c_str()));
		}
	}
	if (P.BestScore > 0)
	{
		Line(TEXT("Best score"), FString::FromInt(P.BestScore));
		Line(TEXT("Best time"), ClockText(P.BestSeconds));
	}
	const float Low = Y, Right = X + W * 0.34f, Names = (W * 0.66f) * 0.29f;
	int32 Done = 0, All = 0;
	for (const TTFeat::Feat& F : TTFeat::Feats())
	{
		All += bAll || !F.bWeapons ? 1 : 0;
		Done += (bAll || !F.bWeapons) && TTFeat::Has(F, P.GetTally(F.What)) ? 1 : 0;
	}
	Y = Top;
	Label(FString::Printf(TEXT("ACHIEVEMENTS   %d / %d"), Done, All), Right, Y, S, Gold, true);
	Y += High * 1.25f;
	for (const TTFeat::Feat& F : TTFeat::Feats())
	{
		if (!bAll && F.bWeapons)
		{
			continue;
		}
		const int32 Saved = P.GetTally(F.What);
		const bool bHas = TTFeat::Has(F, Saved);
		const float Box = S * 0.62f * UIScale, BY = Y + S * 0.36f * UIScale;
		if (bHas)
		{
			DrawRect(Gold, Right, BY, Box, Box);
		}
		DrawOutline(Right, BY, Box, Box, bHas ? Gold : Dim, 1.5f * UIScale);
		Label(UTF8_TO_TCHAR(F.Title), Right + 24.f * UIScale, Y, S, bHas ? Gold : Pale, true);
		Label(UTF8_TO_TCHAR(F.Text), Right + 24.f * UIScale + Names, Y, S, bHas ? Pale : Dim);
		Label(UTF8_TO_TCHAR(TTFeat::Progress(F, Saved).c_str()), X + W, Y, S, bHas ? Gold : Dim, true, 1.f);
		Y += High;
	}
	return FMath::Max(Low, Y);
}

void ATTHUD::DrawLesson(const ATTGameMode* GM)
{
	if (GM->Story->IsLearning())
	{
		const TTLesson::StepText& Step = TTLesson::TextFor(GM->Story->GetStep());
		DrawStep(UTF8_TO_TCHAR(Step.Title), bGamepad ? UTF8_TO_TCHAR(Step.Gamepad) : UTF8_TO_TCHAR(Step.Keyboard), GM->Story->GetPartStep(), TTLesson::SizeOf(GM->Story->GetPart()));
		return;
	}
	if (!GM->Story->IsTeaching() || GM->IsPlayerRespawning())
	{
		return;
	}
	const TTStory::Lesson L = GM->Story->GetLesson();
	const TTStory::LessonText& Words = TTStory::TextFor(L);
	FString How = bGamepad ? UTF8_TO_TCHAR(Words.Gamepad) : UTF8_TO_TCHAR(Words.Keyboard);
	if (GM->Story->IsExplorer() && L == TTStory::Lesson::EnterMaze)
	{
		How = TEXT("Walk in through the gate - the clock starts inside");
	}
	DrawStep(UTF8_TO_TCHAR(Words.Title), How, static_cast<int32>(L), static_cast<int32>(TTStory::Lesson::Done));
}

void ATTHUD::DrawStep(const FString& Title, const FString& Words, int32 Step, int32 Steps)
{
	const FString How = Keyed(Words);
	const float T = TextScale;
	const FString Head = FString::Printf(TEXT("%s   %d / %d"), *Title, Step + 1, Steps);
	const float W = FMath::Max(Measure(Head, 18.f * T, true).X, Measure(How, 22.f * T, false).X) + 44.f * UIScale;
	const float X = Canvas->ClipX * 0.5f - W * 0.5f;
	// Large text and a narrow screen: below the objective, not over it.
	const float Y = X < ObjectiveEnd.X ? FMath::Max(Canvas->ClipY * 0.135f, static_cast<float>(ObjectiveEnd.Y) + 10.f * UIScale) : Canvas->ClipY * 0.135f;
	Panel(X, Y, W, 72.f * UIScale * T, 1.15f);
	DrawRect(Gold, X, Y, W * (static_cast<float>(Step) + 0.5f) / static_cast<float>(Steps), 3.f * UIScale);
	Label(Head, Canvas->ClipX * 0.5f, Y + 11.f * UIScale * T, 18.f * T, Gold, true, 0.5f);
	Label(How, Canvas->ClipX * 0.5f, Y + 36.f * UIScale * T, 22.f * T, Pale, false, 0.5f);
}

void ATTHUD::DrawRadio(const ATTGameMode* GM)
{
	const FTTRadioLine* Line = GM->Story->GetLine() ? GM->Story->GetLine() : GM->Folk && !GM->Talks.IsOn() ? GM->Folk->GetLine() : nullptr;
	if (!Line || GM->Talks.IsOn() || !GM->Story->GetProfile()->bSubtitles)
	{
		return;
	}
	const float T = TextScale;
	const float Width = FMath::Min(Canvas->ClipX * 0.5f, 900.f * UIScale * T);
	const TArray<FString> Rows = Wrap(Line->Text, 23.f * T, Width, false);
	const bool bHero = Line->Speaker == TEXT("HERO");
	const FString Speaker = bHero ? GM->Story->GetProfile()->HeroName.ToUpper() : Line->Speaker == TEXT("ROSA") ? ATTTale::TapeVoice(*GM->Story->GetProfile()) : Line->Speaker;
	float W = static_cast<float>(Measure(Speaker, 18.f * T, true).X);
	for (const FString& R : Rows)
	{
		W = FMath::Max(W, static_cast<float>(Measure(R, 23.f * T, false).X));
	}
	W += 48.f * UIScale;
	const float RowH = 31.f * UIScale * T;
	const float H = 40.f * UIScale * T + RowH * Rows.Num();
	const float X = Canvas->ClipX * 0.5f - W * 0.5f, Y = Canvas->ClipY - 46.f * UIScale - H;
	Panel(X, Y, W, H, 1.1f);
	Label(Speaker, Canvas->ClipX * 0.5f, Y + 8.f * UIScale * T, 18.f * T, bHero ? FLinearColor(1.f, 0.42f, 0.2f) : Line->Speaker == TEXT("ELDER") ? FLinearColor(0.62f, 0.5f, 1.f) : Line->Speaker == TEXT("ROSA") ? FLinearColor(1.f, 0.55f, 0.5f) : Gold, true, 0.5f);
	for (int32 K = 0; K < Rows.Num(); ++K)
	{
		Label(Rows[K], Canvas->ClipX * 0.5f, Y + 32.f * UIScale * T + K * RowH, 23.f * T, Pale, false, 0.5f);
	}
}

void ATTHUD::DrawTalk(const ATTGameMode* GM)
{
	if (!GM->Talks.IsOn())
	{
		return;
	}
	const float T = TextScale, Pad = 26.f * UIScale, RowH = 34.f * UIScale * T, AnswerH = 36.f * UIScale * T;
	const float W = FMath::Min(Canvas->ClipX * 0.62f, 940.f * UIScale * T), X = Canvas->ClipX * 0.5f - W * 0.5f;
	const TArray<FString> Rows = Wrap(UTF8_TO_TCHAR(GM->Talks.GetLine().Text.c_str()), 25.f * T, W - 2.f * Pad, false);
	const TArray<FString> Answers = GM->Talks.GetAnswers();
	const float H = 46.f * UIScale * T + RowH * Rows.Num() + (Answers.IsEmpty() ? 0.f : 12.f * UIScale + AnswerH * Answers.Num()) + 14.f * UIScale;
	const float Y = Canvas->ClipY - 46.f * UIScale - H;
	Panel(X, Y, W, H, 1.2f);
	DrawRect(Gold, X, Y + H - 4.f * UIScale, W, 4.f * UIScale);
	Label(UTF8_TO_TCHAR(GM->Talks.GetTitle().c_str()), X + Pad, Y + 11.f * UIScale * T, 18.f * T, Gold, true);
	float At = Y + 38.f * UIScale * T;
	for (const FString& R : Rows)
	{
		Label(R, X + Pad, At, 25.f * T, Pale);
		At += RowH;
	}
	At += 10.f * UIScale;
	for (int32 K = 0; K < Answers.Num(); ++K, At += AnswerH)
	{
		const bool bMarked = K == GM->Talks.GetMarked();
		if (bMarked)
		{
			DrawRect(Fade(Pale, 0.12f), X + Pad - 10.f * UIScale, At, W - 2.f * Pad + 20.f * UIScale, AnswerH);
			DrawRect(Gold, X + Pad - 10.f * UIScale, At, 4.f * UIScale, AnswerH);
		}
		const float Number = bGamepad ? 0.f : 30.f * UIScale * T;
		if (!bGamepad)
		{
			Label(FString::FromInt(K + 1), X + Pad + 6.f * UIScale, At + 4.f * UIScale * T, 22.f * T, Gold, true);
		}
		Label(Answers[K], X + Pad + 6.f * UIScale + Number, At + 4.f * UIScale * T, 22.f * T, bMarked ? FLinearColor::White : Pale, bMarked);
	}
}

void ATTHUD::DrawScene(const ATTGameMode* GM)
{
	ATTTale::FCard C;
	if (!GM->Tale || !GM->Tale->GetCard(C))
	{
		return;
	}
	const float X = Canvas->ClipX * 0.5f, Y = Canvas->ClipY * 0.40f, T = TextScale;
	if (C.Dark > 0.f)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, C.Dark), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	}
	Label(C.Head, X, Y - 34.f * UIScale * T, 24.f * T, Fade(Gold, C.Share), true, 0.5f);
	Label(C.Title, X, Y, 68.f * T, Fade(Pale, C.Share), true, 0.5f);
	if (!C.Text.IsEmpty())
	{
		Label(C.Text, X, Y + 88.f * UIScale * T, 26.f * T, Fade(Pale, C.Share), false, 0.5f);
	}
}

void ATTHUD::DrawCard(const FTTResult& R)
{
	// The picture looks the same from every size of window.
	TGuardValue<float> Scale(UIScale, Canvas->ClipY / 1080.f);
	const float CX = Canvas->ClipX * 0.5f, H = 420.f * UIScale, Y = Canvas->ClipY - H;
	for (int32 K = 0; K < 12; ++K) // a soft edge above the band
	{
		DrawRect(FLinearColor(0.008f, 0.01f, 0.016f, 0.07f * (K + 1)), 0.f, Y - (12 - K) * 10.f * UIScale, Canvas->ClipX, 10.f * UIScale);
	}
	DrawRect(FLinearColor(0.008f, 0.01f, 0.016f, 0.86f), 0.f, Y, Canvas->ClipX, H);
	const float X = Canvas->ClipX * 0.07f;
	Label(TEXT("TIME TORCH"), X, 48.f * UIScale, 64.f, Gold, true);
	Label(R.Title(), X, Y + 30.f * UIScale, 80.f, Gold, true);
	Label(FString::Printf(TEXT("%s     time %s     %s%d points"), UTF8_TO_TCHAR(TTStory::LevelFor(R.Level).Name), *ClockText(R.Seconds), R.bRoyale ? *FString::Printf(TEXT("%d %s     "), R.Out, UTF8_TO_TCHAR(TTRoyale::OutWord(R.Crowd))) : TEXT(""), R.Score), X, Y + 150.f * UIScale, 44.f, Pale);
	Label(FString::Printf(TEXT("Can you beat that?   %s"), UTF8_TO_TCHAR(TTShare::Page)), X, Y + 280.f * UIScale, 32.f, Pale, true);
	Label(TEXT("RANK"), Canvas->ClipX * 0.93f, Y + 30.f * UIScale, 32.f, Pale, true, 1.f);
	Label(UTF8_TO_TCHAR(TTStory::RankName(R.Rank)), Canvas->ClipX * 0.93f, Y + 50.f * UIScale, 260.f, Gold, true, 1.f);
	DrawRect(Gold, 0.f, Y, CX * 2.f, 5.f * UIScale);
}

void ATTHUD::DrawStamp(const TTPhoto::Moment& M)
{
	TGuardValue<float> Scale(UIScale, FMath::Min(Canvas->ClipX / 1620.f, Canvas->ClipY / 1080.f));
	const float X = 60.f * UIScale, Bottom = Canvas->ClipY;
	// Dark only behind the words, so that it does not lie on the face: a quarter of an ellipse that fades out.
	const FVector2D Corner(0.0, Bottom), Reach(1240.0 * UIScale, 360.0 * UIScale);
	TArray<FCanvasUVTri> Fan;
	for (int32 Ring = 0; Ring < 2; ++Ring)
	{
		for (int32 K = 0; K < 12; ++K)
		{
			auto At = [&](int32 Step, double Part) { const double A = HALF_PI * Step / 12.0; return Corner + FVector2D(FMath::Cos(A) * Reach.X, -FMath::Sin(A) * Reach.Y) * Part; };
			const FLinearColor Deep(0.008f, 0.01f, 0.016f, 0.9f), Half(0.008f, 0.01f, 0.016f, 0.62f), None(0.008f, 0.01f, 0.016f, 0.f);
			auto Add = [&Fan](const FVector2D& A, const FLinearColor& CA, const FVector2D& B, const FLinearColor& CB, const FVector2D& C, const FLinearColor& CC)
			{
				FCanvasUVTri& T = Fan.AddDefaulted_GetRef();
				T.V0_Pos = A; T.V1_Pos = B; T.V2_Pos = C;
				T.V0_Color = CA; T.V1_Color = CB; T.V2_Color = CC;
			};
			if (Ring == 0)
			{
				Add(Corner, Deep, At(K, 0.5), Half, At(K + 1, 0.5), Half);
			}
			else
			{
				Add(At(K, 0.5), Half, At(K, 1.0), None, At(K + 1, 0.5), Half);
				Add(At(K, 1.0), None, At(K + 1, 1.0), None, At(K + 1, 0.5), Half);
			}
		}
	}
	FCanvasTriangleItem Shade(Fan, GWhiteTexture);
	Shade.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Shade);
	DrawRect(Gold, 0.f, Bottom - 6.f * UIScale, Canvas->ClipX, 6.f * UIScale);
	auto Line = [&](const FString& Words, float Y, float Size, const FLinearColor& Color, bool bBold)
	{
		const float Wide = Measure(Words, Size, bBold).X, Most = Canvas->ClipX - 2.f * X;
		Label(Words, X, Y, Wide > Most ? Size * Most / Wide : Size, Color, bBold);
	};
	const FDateTime Now = FDateTime::Now();
	Line(TEXT("TIME TORCH"), 36.f * UIScale, 48.f, Gold, true);
	Line(UTF8_TO_TCHAR(TTPhoto::Title(M).c_str()), Bottom - 206.f * UIScale, 60.f, Gold, true);
	Line(UTF8_TO_TCHAR(TTPhoto::Under(M).c_str()), Bottom - 122.f * UIScale, 32.f, Pale, false);
	Line(FString(UTF8_TO_TCHAR(TTPhoto::Date(Now.GetYear(), Now.GetMonth(), Now.GetDay(), Now.GetHour(), Now.GetMinute()).c_str())) + TEXT("     ") + FString(UTF8_TO_TCHAR(TTShare::Page)).Replace(TEXT("https://"), TEXT("")).LeftChop(1), Bottom - 68.f * UIScale, 26.f, Pale, false);
}

void ATTHUD::DrawShot(float Left)
{
	const float Free = Canvas->ClipX - Left;
	if (!ShotPicture && FPaths::FileExists(ShotFile))
	{
		ShotPicture = FImageUtils::ImportFileAsTexture2D(ShotFile);
	}
	if (!ShotPicture || !ShotPicture->GetResource() || Free < 300.f * UIScale)
	{
		return;
	}
	const float Shape = static_cast<float>(ShotPicture->GetSizeY()) / FMath::Max(1, ShotPicture->GetSizeX());
	const float W = FMath::Min(Free * 0.88f, Canvas->ClipY * 0.7f / Shape), H = W * Shape, X = Left + (Free - W) * 0.5f, Y = (Canvas->ClipY - H) * 0.5f, Rim = 10.f * UIScale;
	DrawRect(FLinearColor(0.9f, 0.88f, 0.83f), X - Rim, Y - Rim, W + 2.f * Rim, H + 2.f * Rim);
	FCanvasTileItem Tile(FVector2D(X, Y), ShotPicture->GetResource(), FVector2D(W, H), FLinearColor::White);
	Tile.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Tile);
}

void ATTHUD::DrawResult(const FTTResult& R, bool bInMenu)
{
	const float W = 640.f * UIScale, H = 290.f * UIScale;
	const float Middle = bInMenu ? (Canvas->ClipX * 1.085f + 700.f * UIScale) * 0.5f : Canvas->ClipX * 0.5f;
	const float X = Middle - W * 0.5f, Y = Canvas->ClipY * 0.2f;
	Panel(X, Y, W, H, 1.25f);
	DrawRect(Gold, X, Y, W, 4.f * UIScale);
	const float L = X + 36.f * UIScale;
	Label(FString::Printf(TEXT("%s  -  %s"), *R.Title(), UTF8_TO_TCHAR(TTStory::LevelFor(R.Level).Name)), L, Y + 26.f * UIScale, 28.f, Gold, true);
	Label(UTF8_TO_TCHAR(TTStory::RankName(R.Rank)), X + W - 40.f * UIScale, Y + 52.f * UIScale, 150.f, R.Rank == TTStory::Rank::S ? Gold : Pale, true, 1.f);
	auto Row = [&](int32 K, const TCHAR* Name, const FString& Value)
	{
		Label(Name, L, Y + (80.f + K * 32.f) * UIScale, 20.f, Dim);
		Label(Value, L + 150.f * UIScale, Y + (80.f + K * 32.f) * UIScale, 20.f, Pale, true);
	};
	Row(0, TEXT("Time"), ClockText(R.Seconds));
	if (R.Money > 0)
	{
		Label(FString::Printf(TEXT("+$%d"), R.Money), L + 290.f * UIScale, Y + 80.f * UIScale, 20.f, FLinearColor(0.5f, 1.f, 0.5f), true);
	}
	if (R.bRoyale)
	{
		Row(1, TEXT("Switched off"), FString::FromInt(R.Out));
		Row(2, TEXT("Rivals"), FString::FromInt(R.Crowd));
	}
	else
	{
		Row(1, TEXT("Good time"), ClockText(R.Par));
	}
	int32 Next = 2;
	if (R.Robbers > 0)
	{
		Row(Next++, R.bZombies ? TEXT("Put to rest") : TEXT("Switched off"), FString::Printf(TEXT("%d of %d"), R.RobbersSent, R.Robbers));
		Row(Next++, TEXT("Rewinds"), FString::FromInt(R.Rewinds));
	}
	if (!R.NewClothes.IsEmpty() && !bInMenu)
	{
		const TArray<FString> Rows = Wrap(TEXT("NEW IN YOUR WARDROBE:  ") + R.NewClothes, 20.f, W - 72.f * UIScale, true);
		Panel(X, Y + H + 8.f * UIScale, W, (26.f + 26.f * Rows.Num()) * UIScale, 1.25f);
		for (int32 K = 0; K < Rows.Num(); ++K)
		{
			Label(Rows[K], L, Y + H + (21.f + 26.f * K) * UIScale, 20.f, Gold, true);
		}
	}
	Label(FString::Printf(TEXT("%d POINTS%s"), R.Score, R.bBestScore ? TEXT("   NEW BEST") : TEXT("")), L, Y + H - 58.f * UIScale, 28.f, R.bBestScore ? Gold : Pale, true);
	if (!bInMenu && ATTGameMode::Get(this)->Story->GetShareable())
	{
		const FString Share = bGamepad ? TEXT("[D-pad right]  Share") : TEXT("[T]  Share");
		Label(Share, X + W - 40.f * UIScale, Y + H - 52.f * UIScale, 21.f, Gold, true, 1.f);
		if (const ATTPlayerController* PC = Cast<ATTPlayerController>(PlayerOwner); PC && PC->Menu.MayTakePhoto())
		{
			Label(bGamepad ? TEXT("[Right stick]  Photo") : TEXT("[V]  Photo"), X + W - 40.f * UIScale, Y + H - 82.f * UIScale, 21.f, Gold, true, 1.f);
		}
	}
}

// ---- menus -------------------------------------------------------------------------------------

bool ATTHUD::DrawIcon(const TTStreet::Cell& Cell, float X, float Y, float W, float H, const FLinearColor& Color)
{
	if (!Icons && !(Icons = TTArt::Picture(TEXT("T_Icons"))))
	{
		return false;
	}
	const FVector2D From(Cell.U, Cell.V), Size(Cell.W, Cell.H);
	FCanvasTileItem Item(FVector2D(X, Y), Icons->GetResource(), FVector2D(W, H), From, From + Size, Color);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
	return true;
}

void ATTHUD::DrawMode(const UTTProfile& Profile, float Left)
{
	const float Room = Canvas->ClipX - Left, W = FMath::Min(Room * 0.88f, 1180.f * UIScale), H = W * 9.f / 16.f, Foot = 72.f * UIScale;
	if (Room < 420.f * UIScale || (!Modes && !(Modes = TTArt::Picture(TEXT("T_Modes")))))
	{
		return;
	}
	const int32 Mode = Profile.bRoyale ? 2 : Profile.bZombies ? 1 : 0, Count = 3;
	const float X = Left + (Room - W) * 0.5f, Y = (Canvas->ClipY - H - Foot) * 0.5f, T = 2.f * UIScale;
	DrawRect(FLinearColor(0.3f, 0.3f, 0.32f, 0.9f), X - T, Y - T, W + 2.f * T, H + Foot + 2.f * T);
	DrawRect(FLinearColor(0.008f, 0.01f, 0.016f, 1.f), X, Y + H, W, Foot);
	// Three pictures of 1024 x 576 below each other, one every 640 lines of 2048.
	FCanvasTileItem Item(FVector2D(X, Y), Modes->GetResource(), FVector2D(W, H), FVector2D(0.0005, (Mode * 640 + 0.5) / 2048.0), FVector2D(0.9995, (Mode * 640 + 575.5) / 2048.0), FLinearColor::White);
	Item.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Item);
	static const TCHAR* Names[] = {TEXT("HEIST"), TEXT("ZOMBIES"), TEXT("BATTLE ROYALE")};
	Label(Names[Mode], X + 22.f * UIScale, Y + H + 12.f * UIScale, 38.f, Gold, true);
	for (int32 K = 0; K < Count; ++K)
	{
		DrawRect(K == Mode ? Gold : FLinearColor(0.3f, 0.3f, 0.32f, 1.f), X + W - 22.f * UIScale - (Count - K) * 42.f * UIScale + 8.f * UIScale, Y + H + 33.f * UIScale, 34.f * UIScale, 6.f * UIScale);
	}
}

void ATTHUD::DrawPlan(int32 Map, float X, float Y, float Size)
{
	const TTMap::Map& M = TTMap::At(Map);
	const float U = Size / 100.f; // a crossing is 2.8 wide, a block 8.35
	auto Box = [&](float BX, float BY, float BW, float BH, const FLinearColor& C) { DrawRect(C, X + BX * U, Y + BY * U, BW * U, BH * U); };
	auto At = [](int32 K) { return 4.f + (K >> 1) * 11.15f + (K & 1 ? 2.8f : 0.f); };
	auto Long = [](int32 K) { return K & 1 ? 8.35f : 2.8f; };
	const FLinearColor Water(FColor(47, 111, 146));
	Box(0.f, 0.f, 100.f, 100.f, OutsideColor(M.View.Beyond));
	Box(4.f, 4.f, 92.f, 92.f, FLinearColor(FColor(75, 77, 82)));
	for (int32 R = 0; R < 17; ++R) for (int32 Q = 0; Q < 17; ++Q)
	{
		const char Letter = M.Plan[R][Q];
		FLinearColor C;
		const bool bKnown = PlanColor(Letter, C);
		if ((R & 1) && (Q & 1))
		{
			const int32 Shade = Letter == '#' ? 46 : 40 + FMath::Clamp(Letter - '1', 0, 5) * 13;
			Box(At(Q), At(R), Long(Q), Long(R), bKnown ? C : FLinearColor(FColor(Shade, Shade + 3, Shade + 9)));
			if (Letter == 'L')
			{
				Box(At(Q) + 2.1f, At(R) + 2.1f, 4.2f, 4.2f, Water);
			}
			else if (Letter == 'H')
			{
				Box(At(Q) + 3.35f, At(R) + 1.6f, 1.7f, 5.2f, FLinearColor(FColor(216, 48, 31)));
				Box(At(Q) + 1.6f, At(R) + 3.35f, 5.2f, 1.7f, FLinearColor(FColor(216, 48, 31)));
			}
		}
		else if (bKnown)
		{
			Box(At(Q) - 0.1f, At(R) - 0.1f, Long(Q) + 0.2f, Long(R) + 0.2f, C);
		}
		else if (Letter == '+' && R > 0 && Q > 0 && R < 16 && Q < 16 && PlanColor(M.Plan[R + 1][Q], C) && PlanColor(M.Plan[R][Q - 1], C) && PlanColor(M.Plan[R][Q + 1], C) && PlanColor(M.Plan[R - 1][Q], C))
		{
			Box(At(Q), At(R), 2.8f, 2.8f, C); // no street leads to this crossing
		}
	}
}

/** What falls from the sky or blows through the streets of a map. */
static FString WeatherOf(const TTMap::Look& View)
{
	static const TCHAR* Names[] = {TEXT("Clear sky"), TEXT("Snow"), TEXT("Rain"), TEXT("Falling blossom"), TEXT("Falling leaves"), TEXT("Dust in the wind"), TEXT("Falling ash")};
	return FString(Names[static_cast<int32>(View.Weather)]) + (View.bNight ? TEXT(", night") : TEXT(""));
}

float ATTHUD::DrawMaps(FTTMenu& Menu, float X, float Y, float W)
{
	const float Gap = 14.f * UIScale, TW = (W + Gap) / FTTMenu::MapsPerRow - Gap, Pad = 7.f * UIScale, Name = 44.f * UIScale;
	for (int32 K = 0; K < Menu.Items.Num() && Menu.Items[K].IsTile(); ++K)
	{
		FTTMenuItem& I = Menu.Items[K];
		const float TX = X + (K % FTTMenu::MapsPerRow) * (TW + Gap), TY = Y + (K / FTTMenu::MapsPerRow) * (TW + Name + Gap);
		DrawTile(I, TX, TY, TW, TW + Name - Pad, K == Menu.Selected);
		DrawPlan(I.Choice, TX + Pad, TY + Pad, TW - 2.f * Pad);
		Label(I.Label, TX + TW * 0.5f, TY + TW - Pad * 0.4f, 16.f, I.bWorn ? Gold : K == Menu.Selected ? Pale : Dim, true, 0.5f);
	}
	return Y + FMath::DivideAndRoundUp<int32>(TTMap::Count, FTTMenu::MapsPerRow) * (TW + Name + Gap);
}

void ATTHUD::DrawTile(FTTMenuItem& I, float X, float Y, float W, float H, bool bSel)
{
	I.Rect = FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H));
	DrawRect(I.bWorn ? FLinearColor(1.f, 0.62f, 0.16f, 0.30f) : FLinearColor(1.f, 1.f, 1.f, I.bOwned ? 0.09f : 0.03f), X, Y, W, H);
	if (I.bWorn)
	{
		DrawRect(Gold, X, Y + H - 4.f * UIScale, W, 4.f * UIScale);
	}
	if (bSel)
	{
		const float T = 2.5f * UIScale;
		DrawRect(Pale, X - T, Y - T, W + 2.f * T, T);
		DrawRect(Pale, X - T, Y + H, W + 2.f * T, T);
		DrawRect(Pale, X - T, Y, T, H);
		DrawRect(Pale, X + W, Y, T, H);
	}
}

float ATTHUD::DrawBag(FTTMenu& Menu, float X, float Y, float W, float Bottom)
{
	static const TCHAR* Heads[] = {TEXT("FOR YOUR HEALTH"), TEXT("FOR THE WAY"), TEXT("WEAPONS")};
	static constexpr float Heights[] = {122.f, 122.f, 104.f}, Head = 27.f, Under = 14.f;
	const float Gap = 8.f * UIScale;
	int32 Count[3] = {};
	float Needed = 0.f;
	for (const FTTMenuItem& I : Menu.Items)
	{
		if (I.IsTile() && Count[I.Slot - FTTMenu::BagRow]++ == 0)
		{
			Needed += Heights[I.Slot - FTTMenu::BagRow] + Head + Under;
		}
	}
	const float Fit = FMath::Clamp((Bottom - Y) / FMath::Max(1.f, Needed * UIScale), 0.55f, 1.f);
	for (int32 R = 0; R < 3; ++R)
	{
		if (Count[R] == 0)
		{
			continue;
		}
		const bool bGuns = R == 2;
		const int32 Columns = bGuns ? TTWeapons::PlayerWeaponCount : TTBag::Healing;
		const float H = Heights[R] * Fit * UIScale, TW = (W + Gap) / Columns - Gap;
		Label(Heads[R], X, Y, 17.f * FMath::Max(Fit, 0.75f), Dim, true);
		Y += FMath::Max(Head * Fit, 17.f) * UIScale;
		float TX = X;
		for (int32 K = 0; K < Menu.Items.Num(); ++K)
		{
			FTTMenuItem& I = Menu.Items[K];
			if (I.Slot != FTTMenu::BagRow + R)
			{
				continue;
			}
			DrawTile(I, TX, Y, TW, H, K == Menu.Selected);
			// Picture, name and number, all in the middle; the number of a good stands in the corner.
			const float Q = H * (bGuns ? 0.36f : 0.60f), IW = bGuns ? Q * 2.f : Q, QY = Y + H * (bGuns ? 0.07f : 0.09f), NameSize = 17.f * FMath::Max(Fit, bGuns ? 0.66f : 0.75f);
			DrawIcon(bGuns ? TTStreet::WeaponIcon(I.Choice) : TTStreet::GoodIcon(I.Choice), TX + (TW - IW) * 0.5f, QY, IW, Q, bGuns && I.bWorn ? Gold : FLinearColor(1.f, 1.f, 1.f, I.bOwned ? 1.f : 0.4f));
			Label(I.Label, TX + TW * 0.5f, QY + Q + H * 0.03f, NameSize, I.bWorn ? Gold : I.bOwned ? Pale : Dim, true, 0.5f);
			if (bGuns)
			{
				Label(I.Price, TX + TW * 0.5f, QY + Q + H * 0.03f + NameSize * 1.25f * UIScale, NameSize * 0.9f, I.bOwned ? Pale : Dim, false, 0.5f);
			}
			else
			{
				Label(I.Price, TX + TW - 9.f * UIScale, Y + 5.f * UIScale, NameSize, I.bOwned ? Gold : Dim, true, 1.f);
			}
			TX += TW + Gap;
		}
		Y += H + Under * Fit * UIScale;
	}
	return Y;
}

float ATTHUD::DrawTiles(FTTMenu& Menu, float X, float Y, float W, float Bottom)
{
	const float Gap = 6.f * UIScale, Head = 104.f * UIScale, Left = X - 18.f * UIScale;
	int32 Most = 1;
	for (const int32 S : TTWardrobe::ThingSlots())
	{
		int32 Count = 0;
		for (const FTTMenuItem& I : Menu.Items) Count += I.Slot == S ? 1 : 0;
		Most = FMath::Max(Most, Count);
	}
	const float H = FMath::Clamp((Bottom - Y) / TTWardrobe::ThingSlots().size() - Gap, 34.f * UIScale, 62.f * UIScale);
	const float TW = (W + 18.f * UIScale - Head) / Most - Gap;
	for (const int32 S : TTWardrobe::ThingSlots())
	{
		Label(UTF8_TO_TCHAR(TTWardrobe::SlotName(S)), X, Y + H * 0.5f - 11.f * UIScale, 18.f, Dim, true);
		float TX = Left + Head;
		for (int32 K = 0; K < Menu.Items.Num(); ++K)
		{
			FTTMenuItem& I = Menu.Items[K];
			if (I.Slot != S)
			{
				continue;
			}
			const bool bSel = K == Menu.Selected;
			const TTWardrobe::Choice& C = TTWardrobe::Choices(S)[I.Choice];
			DrawTile(I, TX, Y, TW, H, bSel);
			const float Q = FMath::Min(H - 4.f * UIScale, 42.f * UIScale), QY = Y + (H - Q) * 0.5f, QX = TX + 2.f * UIScale;
			if (!DrawIcon(TTStreet::ThingIcon(C.A), QX, QY, Q, Q, FLinearColor(1.f, 1.f, 1.f, I.bOwned ? 1.f : 0.4f)))
			{
				DrawRect(FLinearColor(C.R, C.G, C.B, I.bOwned ? 1.f : 0.25f), QX, QY, Q, Q);
			}
			if (!I.bOwned)
			{
				Label(TEXT("?"), QX + Q * 0.5f, QY + Q * 0.5f - 12.f * UIScale, 19.f, Dim, true, 0.5f);
			}
			const float NX = QX + Q + 4.f * UIScale, Size = 15.f;
			const TArray<FString> Name = Wrap(I.Label, Size, TX + TW - NX - 4.f * UIScale, true);
			float NY = Y + (H - Name.Num() * Size * 1.25f * UIScale) * 0.5f;
			for (const FString& Part : Name)
			{
				Label(Part, NX, NY, Size, I.bWorn ? Gold : I.bOwned ? Pale : Dim, true);
				NY += Size * 1.25f * UIScale;
			}
			TX += TW + Gap;
		}
		Y += H + Gap;
	}
	return Y + 8.f * UIScale;
}

void ATTHUD::DrawMenu(const ATTGameMode* GM, FTTMenu& Menu)
{
	const UTTProfile* P = GM->Story->GetProfile();
	const ETTScreen Screen = Menu.GetScreen();
	const bool bTitle = Screen == ETTScreen::Title;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, bTitle ? 0.12f : Screen == ETTScreen::Hero || Screen == ETTScreen::Wardrobe || Screen == ETTScreen::Things || Screen == ETTScreen::Bag || Screen == ETTScreen::Photo || Screen == ETTScreen::Shop ? 0.f : 0.6f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);

	const float X = Canvas->ClipX * 0.085f;
	const bool bWide = Screen == ETTScreen::Ratings || Screen == ETTScreen::Controls || Screen == ETTScreen::Advice || Screen == ETTScreen::Credits || Screen == ETTScreen::People;
	const bool bThings = Screen == ETTScreen::Things, bBag = Screen == ETTScreen::Bag, bMaps = Screen == ETTScreen::Maps;
	const float W = Screen == ETTScreen::Records || Screen == ETTScreen::File ? FMath::Min(1560.f * UIScale, Canvas->ClipX - 2.f * X) : (bWide || bMaps ? 1120.f : bThings || bBag ? 740.f : 700.f) * UIScale;
	if (!FMath::IsNearlyEqual(Menu.PanelShare, (X + W) / Canvas->ClipX, 0.002f))
	{
		Menu.PanelShare = (X + W) / Canvas->ClipX;
		Menu.Frame();
	}
	DrawRect(FLinearColor(0.008f, 0.01f, 0.016f, bTitle ? 0.62f : 0.85f), 0.f, 0.f, X + W, Canvas->ClipY);
	DrawRect(Gold, X + W, 0.f, 3.f * UIScale, Canvas->ClipY);
	if (Menu.Items.IsValidIndex(Menu.Selected) && Menu.Items[Menu.Selected].Label == FTTMenu::ModeLabel())
	{
		DrawMode(*P, X + W);
	}
	else if (const float Room = Canvas->ClipX - X - W; Menu.Items.IsValidIndex(Menu.Selected) && Menu.Items[Menu.Selected].Label == FTTMenu::MapLabel() && Room > 420.f * UIScale)
	{
		const float Size = FMath::Min(Room * 0.7f, 620.f * UIScale);
		DrawPlan(TTMap::Chosen(), X + W + (Room - Size) * 0.5f, (Canvas->ClipY - Size) * 0.5f, Size);
	}

	static const TCHAR* Names[] = {TEXT(""), TEXT("BEFORE YOU START"), TEXT("ABOUT THIS GAME"), TEXT("YOUR CHARACTER"), TEXT("TIME TORCH"), TEXT("PAUSED"), TEXT("SETTINGS"), TEXT("HOW TO PLAY"), TEXT("AGE AND CONTENT"), TEXT("CREDITS"), TEXT("SHARE YOUR RESULT"), TEXT("THE MATCH IS OVER"), TEXT("WARDROBE"), TEXT("CHARACTER"), TEXT("CHARACTER"), TEXT("TAKE A PHOTO"), TEXT("YOUR PHOTO"), TEXT("SHOP"), TEXT("TUTORIAL"), TEXT("MAP"), TEXT("RECORDS"), TEXT("CHANGE THE KEYS"), TEXT("THE SEVENTH FLOOR"), TEXT("THE ACT IS OVER"), TEXT(""), TEXT("CASE FILE"), TEXT("PEOPLE OF THE CITY")};
	FString Heading = Names[static_cast<int32>(Screen)];
	if (Screen == ETTScreen::Scenes)
	{
		Heading = FString::Printf(TEXT("ACT %s: %s"), UTF8_TO_TCHAR(TTTale::NumeralOf(Menu.ActShown)), UTF8_TO_TCHAR(TTTale::ActOf(Menu.ActShown).Name));
	}
	else if (Screen == ETTScreen::Act && GM->Tale)
	{
		Heading = GM->Tale->GetAct() + 1 == TTTale::Acts ? FString(TEXT("THE END")) : FString::Printf(TEXT("ACT %s IS OVER"), UTF8_TO_TCHAR(TTTale::NumeralOf(GM->Tale->GetAct())));
	}
	const TTFolk::Keeper* Seller = Screen == ETTScreen::Shop && GM->Folk ? GM->Folk->GetSellerWords() : nullptr;
	float Y = Canvas->ClipY * (bTitle ? 0.07f : 0.1f);
	const float TW = W - 70.f * UIScale;
	Label(Seller ? FString(UTF8_TO_TCHAR(Seller->Place)) : Heading, X, Y, bTitle ? 84.f : 46.f, bTitle ? Gold : Pale, true);
	Y += (bTitle ? 112.f : 80.f) * UIScale;
	if (Menu.HasTwoHalves())
	{
		Y -= 16.f * UIScale;
		float TX = X;
		for (int32 K = 0; K < 2; ++K)
		{
			const bool bOn = (K == 0) == bBag;
			const FString Name = FString(K == 0 ? FTTMenu::BagLabel() : TEXT("CLOTHES")) + (bGamepad ? FString() : Keyed(K == 0 ? TEXT(" [I]") : TEXT(" [C]")));
			const float NW = static_cast<float>(Measure(Name, 20.f, true).X);
			Label(Name, TX, Y, 20.f, bOn ? Gold : Dim, true);
			if (bOn)
			{
				DrawRect(Gold, TX, Y + 28.f * UIScale, NW, 3.f * UIScale);
			}
			TX += NW + 28.f * UIScale;
		}
		if (bGamepad)
		{
			Label(TEXT("[LB] [RB]"), TX, Y + 2.f * UIScale, 18.f, Dim);
		}
		Y += 44.f * UIScale;
	}

	auto Text = [&](const FString& S, const FLinearColor& C, float Size = 21.f)
	{
		for (const FString& R : Wrap(S, Size * TextScale, TW, false))
		{
			Label(R, X, Y, Size * TextScale, C);
			Y += Size * 1.38f * UIScale * TextScale;
		}
		Y += 12.f * UIScale;
	};
	auto Row = [&](const FString& A, const FString& B, const FString& C, bool bMark = false)
	{
		const float S = 19.f * FMath::Min(TextScale, 1.25f);
		Label(A, X, Y, S, bMark ? Gold : Pale, true);
		Label(B, X + W * 0.33f, Y, S, bMark ? Gold : Pale);
		Label(C, X + W * 0.66f, Y, S, bMark ? Gold : Pale);
		Y += S * 1.62f * UIScale;
	};

	const auto KeyOf = [P](TTKey::Action A) { return FString(UTF8_TO_TCHAR(TTKey::NameOf(P->Keys, A))); };
	const FString Walk = KeyOf(TTKey::Action::Forward) + TEXT(" ") + KeyOf(TTKey::Action::Left) + TEXT(" ") + KeyOf(TTKey::Action::Back) + TEXT(" ") + KeyOf(TTKey::Action::Right);
	static const TCHAR* FlashWarning = TEXT("CAUTION: flashing lights can trigger seizures in people with photosensitive epilepsy. If you or somebody in your family ever had one, ask a doctor before you play. Stop at once if you feel dizzy or see strangely.");
	const TTStory::Region& Region = P->GetRegion();
	switch (Screen)
	{
	case ETTScreen::Title:
	{
		const float Fit = FMath::Min(1.f, 1.1f / TextScale); // the list below needs its room, also with large text
		Text(TEXT("Burn a little time. Bring the coin home."), Pale, 24.f * Fit);
		Text(FString::Printf(TEXT("The torch is carried by %s."), *P->HeroName), Gold, 21.f * Fit);
		if (P->IsExplorer())
		{
			// Whoever misses the other modes finds the reason here, and the way to them.
			Text(FString(TEXT("EXPLORER MODE: no weapons, no guard machines, no chases.")) + (P->GetAudience() == TTStory::Audience::OldEnough || P->bAskAge ? TEXT("")
				: TEXT(" It follows from the year of birth. SETTINGS, DELETE SAVED DATA asks for it again.")), Gold, 19.f * Fit);
		}
		if (P->IsRoyale())
		{
			const int32 Slot = P->RoyaleSlot(P->RoyaleCrowd, P->Level);
			Text(FString::Printf(TEXT("You against %s, without the Time Torch. The last one standing wins."), UTF8_TO_TCHAR(TTRoyale::WhoFor(P->RoyaleCrowd).c_str())) + (P->RoyaleBest.IsValidIndex(Slot) && P->RoyaleBest[Slot] > 0
				? FString::Printf(TEXT(" Best here: place %d, %d points"), P->RoyaleBest[Slot], P->RoyaleScores[Slot]) : FString()), Dim, 19.f * Fit);
		}
		else if (P->VaultsCleared > 0)
		{
			Text(FString::Printf(TEXT("Vaults %d     Best rank on this level %s     Best score %d     Best time %s"), P->VaultsCleared,
				UTF8_TO_TCHAR(TTStory::RankName(static_cast<TTStory::Rank>(P->LevelRanks.IsValidIndex(P->Level) ? P->LevelRanks[P->Level] : 0))), P->BestScore, *ClockText(P->BestSeconds)), Dim, 19.f * Fit);
		}
		break;
	}
	case ETTScreen::Age:
		Text(TEXT("Please enter your year of birth. It decides which version of the game you see."), Pale);
		Text(TEXT("The year is not stored or sent anywhere. The game only remembers the resulting age group on this computer."), Dim, 18.f);
		break;
	case ETTScreen::Share:
		if (const FTTResult* R = GM->Story->GetShareable())
		{
			if (Canvas->ClipX - X - W > 680.f * UIScale) // a small window has no room beside the menu
			{
				DrawResult(*R, true);
			}
			if (TTShare::MayPost(P->GetAudience()))
			{
				Text(UTF8_TO_TCHAR(R->ShareWords().c_str()), Pale, 23.f);
				Text(TEXT("The game posts nothing by itself: it opens the page of the network, and you decide there. Save the picture first to add it to the post."), Dim, 19.f);
			}
			else
			{
				Text(TEXT("Keep a picture of your result."), Pale, 23.f);
			}
		}
		break;
	case ETTScreen::Match:
		if (const FTTResult* R = GM->Story->GetLast())
		{
			Text(R->Place == 1 ? FString(TEXT("The last one standing!")) : FString::Printf(TEXT("Place %d of %d"), R->Place, R->Crowd + 1), Gold, 32.f);
			Text(FString::Printf(TEXT("%s, rank %s, %d points%s"), UTF8_TO_TCHAR(TTStory::LevelFor(R->Level).Name), UTF8_TO_TCHAR(TTStory::RankName(R->Rank)), R->Score, R->bBestScore ? TEXT(" - new best") : TEXT("")), Pale, 23.f);
			Text(FString::Printf(TEXT("%d %s, %s"), R->Out, UTF8_TO_TCHAR(TTRoyale::OutWord(R->Crowd)), *ClockText(R->Seconds)), Dim);
			if (!R->NewClothes.IsEmpty())
			{
				Text(TEXT("New in your wardrobe: ") + R->NewClothes, Gold, 23.f);
			}
		}
		break;
	case ETTScreen::Shop:
		Text(FString::Printf(TEXT("You have $%d."), P->Money), FLinearColor(0.5f, 1.f, 0.5f), 24.f);
		if (Seller)
		{
			Text(GM->Folk->GetSellerName() + TEXT(":  ") + GM->Folk->GetKeeperSays(), Pale, 21.f);
		}
		break;
	case ETTScreen::Maps:
		Text(GM->Story->HasStarted() ? TEXT("Where do you want to go? The game begins there with the title. What you have earned goes with you.") : TEXT("Where do you want to go? The vault stands at the north end of every city."), Pale, 21.f);
		break;
	case ETTScreen::Tale:
		Text(FString(TEXT("A story in five acts, one for each difficulty. ")) + (P->IsExplorer() ? TEXT("In explorer mode nobody shoots: you search and you talk.") : TEXT("What you say to people is remembered.")), Pale, 22.f);
		if (P->TaleDone == TTTale::CheckedDone(~0))
		{
			Text(TEXT("You have seen how it ends. There is another ending."), Gold, 20.f);
		}
		break;
	case ETTScreen::Act:
		if (const ATTTale* Tale = GM->Tale)
		{
			if (const int32 A = Tale->GetAct() + 1; A < TTTale::Acts)
			{
				for (const TTStory::Line& L : TTTale::RecapFor(A))
				{
					Text(UTF8_TO_TCHAR(L.Text), Pale, 20.f);
				}
				Text(FString::Printf(TEXT("ACT %s:  %s"), UTF8_TO_TCHAR(TTTale::NumeralOf(A)), UTF8_TO_TCHAR(TTTale::ActOf(A).Name)), Gold, 27.f);
				Text(UTF8_TO_TCHAR(TTTale::ActOf(A).About), Pale, 22.f);
				Text(UTF8_TO_TCHAR(TTMap::At(TTTale::ActOf(A).Map).Name), Dim, 19.f);
			}
			else
			{
				Text(Tale->GetKept() & TTTalk::Hour ? TEXT("The city clock is one hour late. Nobody will ever know why.") : TEXT("It is eight past seven, and all the clocks are running."), Gold, 25.f);
				Text(FString::Printf(TEXT("%s: 25 scenes in five cities. Thank you for playing."), UTF8_TO_TCHAR(TTTale::CampaignName)), Pale, 22.f);
				Text(TEXT("Other answers lead to another ending."), Dim, 19.f);
			}
			const int32 Was = Tale->GetAct(), Heard = FMath::CountBits64(static_cast<uint64>(P->GetTally(TTFeat::Count::Tapes) >> (Was * TTTale::TapesInAct) & ((1 << TTTale::TapesInAct) - 1)));
			DrawStars(*P, Was, X, Y + 13.f * UIScale * TextScale, 10.f * UIScale * TextScale);
			Label(FString::Printf(TEXT("%s: %d of %d"), *ATTTale::TapesName(*P, true), Heard, TTTale::TapesInAct), X + 160.f * UIScale * TextScale, Y, 19.f * TextScale, Pale);
			Y += 38.f * UIScale * TextScale;
			for (int32 K = 0; K < TTTale::Choices; ++K)
			{
				if (const TTTale::Choice& C = TTTale::ChoiceOf(K); C.Scene / TTTale::Scenes == Was)
				{
					const bool bYes = (Tale->GetKept() & C.Bit) != 0;
					Text(bYes ? UTF8_TO_TCHAR(C.Yes) : UTF8_TO_TCHAR(C.No), Pale, 19.f);
				}
			}
		}
		break;
	case ETTScreen::Tutorial:
		Text(TEXT("One thing at a time, while you play. A step ends when you have really done it."), Pale, 22.f);
		break;
	case ETTScreen::Photo:
		Text(TEXT("The game waits. Choose how the picture looks."), Dim, 19.f);
		break;
	case ETTScreen::Shot:
		DrawShot(X + W);
		Text(P->bTemporary ? FString(TEXT("Saved.")) : FString(TEXT("Saved in your documents, folder Time Torch.")), Pale, 23.f);
		if (TTShare::MayPost(P->GetAudience()))
		{
			Text(UTF8_TO_TCHAR(TTPhoto::Words(GM->Story->GetMoment()).c_str()), Gold, 21.f);
			Text(TEXT("The game posts nothing by itself: it opens the page of the network, and you decide there. The picture can be added from the folder."), Dim, 19.f);
		}
		break;
	case ETTScreen::Things:
		Text(FString::Printf(TEXT("%s has found %d of %d things. Choose one to put it on or take it off."), *P->HeroName, TTWardrobe::CountFound(static_cast<unsigned>(P->FoundItems)), TTWardrobe::ItemCount), Dim, 19.f);
		break;
	case ETTScreen::Bag:
	{
		float GX = X;
		auto Gauge = [&](const FString& Name, float Share, const FLinearColor& Color)
		{
			Label(Name, GX, Y, 19.f, Pale);
			GX += static_cast<float>(Measure(Name, 19.f, false).X) + 10.f * UIScale;
			Bar(GX, Y + 9.f * UIScale, 110.f * UIScale, 8.f * UIScale, Share, Color);
			GX += 138.f * UIScale;
		};
		if (const ATTPlayerCharacter* Player = GM->GetPlayerCharacter())
		{
			Gauge(FString::Printf(TEXT("HEALTH %d"), FMath::CeilToInt32(Player->GetHealth())), Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth()), FLinearColor(0.9f, 0.3f, 0.2f));
		}
		const int32 Most = GM->Bag.GetRoom();
		if (GM->Story->IsRoyale())
		{
			Y += 34.f * UIScale;
			Text(FString::Printf(TEXT("Up to %d kits. This bag is only for the match."), Most), Dim, 19.f);
			break;
		}
		Gauge(TEXT("TORCH"), static_cast<float>(GM->Story->GetTorch().Fuel), Gold);
		Label(FString::Printf(TEXT("$%d"), P->Money), GX, Y, 19.f, FLinearColor(0.5f, 1.f, 0.5f), true);
		Y += 34.f * UIScale;
		Text(FString::Printf(TEXT("Up to %d of each kind%s. Shops sell them, and they lie in the houses."), Most, GM->Bag.HasBackpack() ? TEXT(", with your backpack") : *FString::Printf(TEXT(", %d with a backpack"), TTBag::MostWithBackpack)), Dim, 19.f);
		break;
	}
	case ETTScreen::Wardrobe:
		Text(TEXT("Everything can be tried on. What is locked has to be earned first."), Dim, 19.f);
		break;
	case ETTScreen::Hero:
		Text(TEXT("Who carries the Time Torch?"), Pale, 24.f);
		Text(FString::Printf(TEXT("Type a name of up to %d letters, or choose one with the arrows. A nickname is enough: it stays on this computer."), TTHero::LongestName), Dim, 19.f);
		break;
	case ETTScreen::Advice:
		if (P->GetAudience() == TTStory::Audience::OldEnough)
		{
			Text(TEXT("This game shows fights with guns and blades against human-shaped guard machines, car theft and police chases, a mode with zombies and a battle royale against machines and zombies. There is no blood: who goes down vanishes in sparks. Passers-by and police officers are never killed."), Pale);
			Text(TEXT("No bad language, no gambling, no online chat. The money in the shops is part of the game: nothing can be bought with real money. The Bitcoin in the story is only a prop."), Pale);
			Text(FString::Printf(TEXT("The author recommends the full game from %d years (%s). This is not an official rating."), Region.MinAge, UTF8_TO_TCHAR(Region.Name)), Gold);
			Text(TEXT("You can switch off all fighting at any time: Settings, Explorer mode."), Dim, 19.f);
		}
		else
		{
			Text(TEXT("You will play in EXPLORER MODE: the whole city, the cars and every vault maze - without weapons, guard machines or police chases."), Pale);
			Text(TEXT("Beat the clock: find the coin in the maze and bring it out. Your Time Torch slows the world down when you need it."), Pale);
		}
		Text(FlashWarning, Pale, 19.f);
		Text(TEXT("Settings, Calm effects: no muzzle flashes and no blinking police lights."), Dim, 19.f);
		break;
	case ETTScreen::Keys:
		Text(TEXT("Choose an action, then press its new key. If another action had that key, the two change places. The gamepad stays as it is."), Pale, 20.f);
		break;
	case ETTScreen::Controls:
		Row(TEXT(""), TEXT("KEYBOARD AND MOUSE"), TEXT("GAMEPAD"), true);
		Row(TEXT("Walk, look"), Walk + TEXT(", mouse"), TEXT("Left stick, right stick"));
		Row(TEXT("Run, jump"), KeyOf(TTKey::Action::Run) + TEXT(", ") + KeyOf(TTKey::Action::Jump), TEXT("Click left stick, A"));
		Row(TEXT("Crouch, take cover"), KeyOf(TTKey::Action::Crouch), TEXT("D-pad down"));
		Row(TEXT("Lie down, crawl"), KeyOf(TTKey::Action::Lie), TEXT("hold D-pad down"));
		if (!GM->Story->IsRoyale())
		{
			Row(TEXT("Time Torch"), TEXT("hold ") + KeyOf(TTKey::Action::Torch), TEXT("hold B"), true);
		}
		Row(TEXT("Get in / out, talk, buy"), KeyOf(TTKey::Action::Use), TEXT("Y"));
		Row(TEXT("Drive"), Walk + TEXT(", ") + KeyOf(TTKey::Action::Jump) + TEXT(" handbrake"), TEXT("RT, LT, left stick, A"));
		if (!GM->Story->IsCityEmpty())
		{
			Row(TEXT("Side quest: yes, no"), KeyOf(TTKey::Action::Yes) + TEXT(", ") + KeyOf(TTKey::Action::No), TEXT("D-pad up, down"));
		}
		if (!GM->Story->IsExplorer())
		{
			Row(TEXT("Aim, fire"), TEXT("Right, left mouse button"), TEXT("LT, RT"));
			Row(TEXT("Reload, weapon"), KeyOf(TTKey::Action::Reload) + TEXT(", 1-7 or mouse wheel"), TEXT("X, LB / RB"));
		}
		Row(TEXT("Character: clothes and bags"), KeyOf(TTKey::Action::Things), TEXT("View"));
		Row(TEXT("Your items"), KeyOf(TTKey::Action::Items), TEXT("View, then RB"));
		if (!GM->Story->IsExplorer())
		{
			Row(TEXT("Use a first-aid kit"), KeyOf(TTKey::Action::Heal), TEXT("D-pad up"));
		}
		Row(TEXT("Put down a clothing item"), KeyOf(TTKey::Action::PutDown), TEXT("D-pad left"));
		if (!P->bAskAge)
		{
			Row(TEXT("Take a photo"), KeyOf(TTKey::Action::Photo), TEXT("Click right stick"));
		}
		Row(TEXT("Menu"), TEXT("Esc or P"), TEXT("Start"));
		Y += 14.f * UIScale;
		Text(GM->Story->IsRoyale() ? TEXT("The Time Torch does not burn in this mode: everybody has the same time.") : TEXT("The torch burns for 5 seconds and refills by itself. The vault clock slows down with the world, so a well used torch saves time and gives a better rank."), Pale, 20.f);
		Text(GM->Story->IsRoyale() ? TEXT("Battle royale: one life, no rewind. Outside the ring of light your health runs out. Whoever has red lights or red eyes is after you; the others fight each other.")
			: TEXT("If you go down in a vault, time rewinds to its gate. It is the same maze again, but a rewind costs rank. From the third try on, the damage you do stays."), Dim, 19.f);
		break;
	case ETTScreen::Records:
		Y = DrawRecords(*P, X, Y, W - 40.f * UIScale);
		break;
	case ETTScreen::People:
		Text(TEXT("Everybody lives in the same minute, and each of them knows a small piece of why. Stop next to somebody, talk, and ask who they are."), Dim, 19.f);
		break;
	case ETTScreen::File:
		Y = DrawCase(*P, X, Y, W - 40.f * UIScale);
		break;
	case ETTScreen::Scenes:
	{
		const TTTale::Act& Is = TTTale::ActOf(Menu.ActShown);
		Text(UTF8_TO_TCHAR(Is.About), Pale, 22.f);
		Text(FString::Printf(TEXT("%s.  %s: %d of %d"), UTF8_TO_TCHAR(TTMap::At(Is.Map).Name), *ATTTale::TapesName(*P, true), FMath::CountBits64(static_cast<uint64>(P->GetTally(TTFeat::Count::Tapes) >> (Menu.ActShown * TTTale::TapesInAct) & ((1 << TTTale::TapesInAct) - 1))), TTTale::TapesInAct), Dim, 19.f);
		break;
	}
	case ETTScreen::Ratings:
		Row(TEXT("REGION"), TEXT("RECOMMENDED AGE"), TEXT(""), true);
		for (const TTStory::Region& R : TTStory::Regions())
		{
			Row(UTF8_TO_TCHAR(R.Name), FString::Printf(TEXT("%d+"), R.MinAge), &R == &Region ? TEXT("your region") : TEXT(""), &R == &Region);
		}
		Y += 10.f * UIScale;
		Text(TEXT("These ages are the author's own recommendation for the full game. No rating board has rated it."), Gold, 19.f);
		Text(TEXT("Why: realistic-looking weapons used against human-shaped machines and zombies, a battle royale among machines and zombies, car theft, police chases. No blood, no harm to passers-by, no bad language, no gambling, no purchases with real money, no contact with strangers."), Pale, 19.f);
		Text(GM->Story->IsExplorer() ? TEXT("Now active: explorer mode, without weapons, machines and chases.") : TEXT("Now active: full game."), Dim, 19.f);
		Text(FlashWarning, Dim, 19.f);
		break;
	case ETTScreen::Credits:
		Text(TEXT("Idea, direction and development: lightgo-la, github.com/lightgo-la. Source code: github.com/lightgo-la/Time-Torch"), Gold);
		Text(TEXT("Made for the Ultimate AI Game Hackathon, held online by Starfield Labs (before: lablab.ai) with ElevenLabs as a partner, from 30 November 2026 to 31 January 2027. One developer directed one AI agent."), Gold);
		Text(TEXT("Code, shaders, models, faces, story and tests: written with Claude Code (Claude Opus 5.5 and 5.6, Anthropic). Voices, sound effects and music: ElevenLabs. No image or 3D generator was used."), Pale);
		Text(TEXT("Time Torch uses Unreal\u00AE Engine. Unreal\u00AE is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere."), Pale);
		Text(TEXT("Unreal\u00AE Engine, Copyright 1998 \u2013 2026, Epic Games, Inc. All rights reserved."), Pale);
		Text(TEXT("The body of the characters, its animations and the weapons are content of Epic Games from the templates of Unreal Engine."), Pale);
		Text(TEXT("Libraries and fonts of others: see THIRD_PARTY_NOTICES.txt next to the game. Own code and art: Apache License 2.0."), Pale);
		Text(TEXT("All people, shops and places are invented. The Bitcoin in the story is only a prop."), Dim, 19.f);
		break;
	default:
		break;
	}

	Y += 16.f * UIScale;
	// What stands below the list about the chosen line.
	struct FWords { FString Words; FLinearColor Color; float Size; };
	auto About = [&](const FString& Item)
	{
		TArray<FWords> Out;
		if (bMaps)
		{
			const FTTMenuItem* I = Menu.Items.FindByPredicate([&Item](const FTTMenuItem& T) { return T.IsTile() && T.Label == Item; });
			if (I)
			{
				Out.Add({I->About, Pale, 22.f});
				if (!I->Rule.IsEmpty())
				{
					Out.Add({I->Rule, Gold, 20.f});
				}
				Out.Add({WeatherOf(TTMap::At(I->Choice).View) + (I->bWorn ? TEXT(". You are here.") : TEXT(".")), Dim, 19.f});
			}
		}
		else if (Item == FTTMenu::MapLabel())
		{
			Out.Add({UTF8_TO_TCHAR(TTMap::Now().Note), Pale, 20.f});
			if (const FString Rule = Menu.RuleOf(TTMap::Chosen()); !Rule.IsEmpty())
			{
				Out.Add({Rule, Gold, 20.f});
			}
		}
		else if (Item == FTTMenu::ColorLabel())
		{
			Out.Add({TEXT("Shifts colors which you tell apart badly to others. On the maps, every mark also has a shape of its own."), Pale, 20.f});
		}
		else if (bThings)
		{
			const FTTMenuItem* I = Menu.Items.FindByPredicate([&Item](const FTTMenuItem& T) { return T.IsTile() && T.Label == Item; });
			if (I && I->bOwned)
			{
				const FString Key = bGamepad ? FString(TEXT("X")) : KeyOf(TTKey::Action::PutDown);
				Out.Add({FString::Printf(TEXT("%s: %s.%s"), *I->Label, I->bWorn ? TEXT("you wear it") : TEXT("yours"), GM->Story->HasStarted() ? *FString::Printf(TEXT(" %s puts it on the ground."), *Key) : TEXT("")), Pale, 20.f});
			}
			else if (I)
			{
				Out.Add({(I->bWorn ? TEXT("Only tried on. ") : TEXT("Not found yet. ")) + FString(UTF8_TO_TCHAR(TTWardrobe::HowTo(TTWardrobe::Choices(I->Slot)[I->Choice]).c_str())), Gold, 20.f});
			}
		}
		else if (bBag)
		{
			const FTTMenuItem* I = Menu.Items.FindByPredicate([&Item](const FTTMenuItem& T) { return T.IsTile() && T.Label == Item; });
			if (I)
			{
				const bool bGun = I->Slot == FTTMenu::BagRow + 2;
				const FString How = !I->bOwned || !I->bOfUse || I->bWorn ? FString() : bGun ? FString::Printf(TEXT("%s takes it into your hand."), bGamepad ? TEXT("A") : TEXT("Enter")) : FString(bGamepad ? TEXT(" A uses it, X puts it on the ground.") : TEXT(" Enter uses it, G puts it on the ground."));
				Out.Add({I->About + How, I->bOfUse ? Pale : Gold, 20.f});
			}
		}
		else if (Screen == ETTScreen::People)
		{
			if (const FTTMenuItem* I = Menu.Items.FindByPredicate([&Item](const FTTMenuItem& T) { return T.Label == Item; }); I && !I->About.IsEmpty())
			{
				TArray<FString> Parts;
				I->About.ParseIntoArray(Parts, TEXT("\n"));
				for (int32 K = 0; K < Parts.Num(); ++K)
				{
					Out.Add({Parts[K], !I->bOfUse ? Dim : K == 1 ? Gold : Pale, 20.f});
				}
			}
		}
		else if (Screen == ETTScreen::Shop || Screen == ETTScreen::Tale || Screen == ETTScreen::Scenes || Screen == ETTScreen::File)
		{
			const FTTMenuItem* I = Menu.Items.FindByPredicate([&Item](const FTTMenuItem& T) { return T.Label == Item; });
			FString One, Two;
			if (I && I->About.Split(TEXT("\n"), &One, &Two))
			{
				Out.Add({One, Pale, 20.f});
				Out.Add({Two, I->Star > 0 ? Gold : Dim, 19.f});
			}
			else if (I && !I->About.IsEmpty())
			{
				Out.Add({I->About, I->bOfUse ? Pale : Gold, 20.f});
			}
		}
		else if (Screen == ETTScreen::Tutorial)
		{
			for (int32 K = 0; K < TTLesson::Chapters; ++K)
			{
				const TTLesson::Chapter C = static_cast<TTLesson::Chapter>(K);
				if (Item != UTF8_TO_TCHAR(TTLesson::TextFor(C).Title))
				{
					continue;
				}
				const bool bPrize = K > 0 && !TTLesson::IsFinished(P->Lessons, C);
				Out.Add({UTF8_TO_TCHAR(TTLesson::TextFor(C).About), Pale, 20.f});
				Out.Add({FString::Printf(TEXT("%d steps"), TTLesson::SizeOf(C)) + (bPrize ? FString::Printf(TEXT(", and $%d for the shops"), TTLesson::Prize) : FString()), bPrize ? Gold : Dim, 19.f});
				if (C == TTLesson::Chapter::Weapons && GM->Story->HasStarted())
				{
					Out.Add({TEXT("The vault starts again, at its gate."), Gold, 19.f});
				}
			}
		}
		else if (Screen == ETTScreen::Wardrobe)
		{
			bool bOpen = true;
			const FString How = Menu.HowToEarn(Item, bOpen);
			if (!How.IsEmpty())
			{
				Out.Add({(bOpen ? TEXT("Earned: ") : TEXT("Locked. ")) + How, bOpen ? Pale : Gold, 20.f});
			}
		}
		else if (Screen == ETTScreen::Photo)
		{
			const TCHAR* Words = Item == TEXT("VIEW") ? TEXT("Your own arm, the whole body, or the street and the maze around you.")
				: Item == TEXT("TURN") ? TEXT("Turns you and the camera, to choose what is behind you.")
				: Item == TEXT("STAMP") ? TEXT("The proof: vault, level, date and time below the picture. Your name is not on it.") : nullptr;
			if (Words)
			{
				Out.Add({Words, Pale, 20.f});
			}
		}
		else if (Item == FTTMenu::DifficultyLabel())
		{
			Out.Add({P->IsRoyale() ? FString(UTF8_TO_TCHAR(TTRoyale::AboutLevel(P->Level, P->RoyaleCrowd).c_str())) : FString(UTF8_TO_TCHAR(TTStory::LevelFor(P->Level).Text)), Pale, 20.f});
			if (!bTitle && GM->Story->IsRoyale())
			{
				Out.Add({TEXT("It counts from the next match."), Gold, 19.f});
			}
			else if (!bTitle && GM->Story->HasStarted() && GM->Mission && GM->Mission->GetLevel() != P->Level)
			{
				Out.Add({TEXT("It counts from the next vault. To use it now, choose RESTART THE VAULT in the pause menu."), Gold, 19.f});
			}
		}
		else if (Item == FTTMenu::CrowdLabel())
		{
			static const TCHAR* Crowds[TTRoyale::CrowdCount] = {TEXT("A match of about 4 minutes."), TEXT("A crowded city, a match of about 6 minutes, and half as many points again."),
				TEXT("Somebody at every second corner, a match of about 7 minutes, and twice the points."), TEXT("The whole city is full of them. A match of about 8 minutes, and two and a half times the points."),
				TEXT("Three hundred. A match of about 9 minutes, and three times the points."), TEXT("Five hundred: two at every corner. A match of about 11 minutes, and three and a half times the points."),
				TEXT("A thousand: 500 machines and 500 zombies. A match of about 12 minutes, and four times the points."),
				TEXT("Fifteen hundred: 500 machines, 500 zombies and 500 people. A match of about 12 minutes, and four and a half times the points.")};
			Out.Add({Crowds[TTRoyale::CrowdIndex(P->RoyaleCrowd)], Pale, 20.f});
		}
		else if (Item == FTTMenu::ModeLabel())
		{
			Out.Add({P->bRoyale ? TEXT("You against 50 to 1500 rivals in the whole city, who also fight each other: machines, from a thousand on 500 zombies as well, and in the largest match 500 people. Find weapons, stay inside the closing ring, and be the last one standing.")
				: P->bZombies ? TEXT("The city has fallen asleep on its feet. Weapons, cars, nobody to help.")
				: TEXT("Bring the coin out of the vaults, past armed guard machines, through a living city."), Pale, 20.f});
		}
		return Out;
	};
	int32 Lines = 0;
	for (const FTTMenuItem& I : Menu.Items)
	{
		Lines += I.IsTile() ? 0 : 1;
	}
	if (bThings)
	{
		Y = DrawTiles(Menu, X, Y, W - 30.f * UIScale, Canvas->ClipY - (90.f + 60.f * TextScale + 46.f * Lines) * UIScale);
	}
	else if (bMaps)
	{
		Y = DrawMaps(Menu, X, Y, W - 60.f * UIScale);
	}
	else if (bBag)
	{
		Y = DrawBag(Menu, X, Y, W - 48.f * UIScale, Canvas->ClipY - (100.f + 60.f * TextScale + 46.f * Lines) * UIScale);
	}
	// Long lists move together, so that the last line stays above the keys. The longest text below decides, so that nothing jumps.
	// Where even the lowest rows leave too little room, it is written smaller.
	float Below = 0.f, Small = 1.f;
	const float Most = (Canvas->ClipY - Y) / UIScale - 25.f * Lines - 86.f;
	for (int32 Try = 0; Try < 12; ++Try, Small *= 0.95f)
	{
		Below = 0.f;
		for (const FTTMenuItem& I : Menu.Items)
		{
			float H = 0.f;
			for (const FWords& T : About(I.Label))
			{
				H += Wrap(T.Words, T.Size * Small * TextScale, TW, false).Num() * T.Size * Small * 1.38f * TextScale + 12.f;
			}
			Below = FMath::Max(Below, H);
		}
		if (Below <= Most)
		{
			break;
		}
	}
	const float Room = Canvas->ClipY - (Below > 0.f ? FMath::Max(bThings || bBag || bMaps ? 110.f : 160.f, Below + 76.f) : Screen == ETTScreen::Share || Screen == ETTScreen::Shot ? 110.f : 68.f) * UIScale - Y;
	const float RowH = FMath::Clamp(Room / FMath::Max(1, Lines) - 4.f * UIScale, 21.f * UIScale, 50.f * UIScale * FMath::Min(TextScale, 1.2f));
	for (int32 K = 0; K < Menu.Items.Num(); ++K)
	{
		FTTMenuItem& I = Menu.Items[K];
		if (I.IsTile())
		{
			continue;
		}
		const bool bSel = K == Menu.Selected;
		const float IW = 630.f * UIScale;
		I.Rect = FBox2D(FVector2D(X - 18.f * UIScale, Y), FVector2D(X - 18.f * UIScale + IW, Y + RowH));
		if (bSel)
		{
			DrawRect(FLinearColor(1.f, 0.62f, 0.16f, 0.16f), X - 18.f * UIScale, Y, IW, RowH);
			DrawRect(Gold, X - 18.f * UIScale, Y, 4.f * UIScale, RowH);
		}
		const float S = FMath::Min(24.f * FMath::Min(TextScale, 1.2f), RowH / UIScale / 1.3f);
		const float TY = Y + (RowH - S * 1.25f * UIScale) * 0.5f;
		Label(I.Label, X, TY, S, bSel ? Gold : Pale, true);
		if (I.Star >= 0)
		{
			DrawStar(X + IW - 56.f * UIScale, Y + RowH * 0.5f, S * 0.5f * UIScale, I.Star > 0);
		}
		if (!I.Price.IsEmpty())
		{
			Label(I.Price, X + IW - 40.f * UIScale, TY, S, FLinearColor(0.5f, 1.f, 0.5f), true, 1.f);
		}
		if (!I.Value.IsEmpty())
		{
			Label((bSel && I.bAdjustable ? TEXT("<  ") : TEXT("")) + I.Value + (bSel && I.bAdjustable ? TEXT("  >") : TEXT("")), X + IW - 40.f * UIScale, TY, S, bSel ? Gold : Pale, false, 1.f);
		}
		Y += RowH + 4.f * UIScale;
	}
	if (bBag && !Menu.Note.IsEmpty())
	{
		Y += 10.f * UIScale;
		Text(Menu.Note, Gold, 20.f * Small); // what has just happened, in place of what could be done
	}
	else if (Menu.Items.IsValidIndex(Menu.Selected))
	{
		Y += 10.f * UIScale;
		for (const FWords& T : About(Menu.Items[Menu.Selected].Label))
		{
			Text(T.Words, T.Color, T.Size * Small);
		}
	}
	if (!bBag && !Menu.Note.IsEmpty())
	{
		Label(Menu.Note, X, Y + 10.f * UIScale, 20.f, FLinearColor(1.f, 0.5f, 0.35f));
	}
	const FString Keys = bThings ? (bGamepad ? TEXT("D-pad: choose     A: put on, take off     X: put on the ground     B: back") : *(TEXT("Arrow keys or mouse: choose     Enter: put on, take off     ") + KeyOf(TTKey::Action::PutDown) + TEXT(": put on the ground     Esc: back")))
		: bBag ? (bGamepad ? TEXT("D-pad: choose     A: use     X: put on the ground     B: back") : *(TEXT("Arrow keys or mouse: choose     Enter: use     ") + KeyOf(TTKey::Action::PutDown) + TEXT(": put on the ground     Esc: back")))
		: bGamepad ? TEXT("D-pad: choose and change     A: confirm     B: back")
		: Screen == ETTScreen::Age ? TEXT("Type the year or use the arrow keys     Enter: confirm") : Screen == ETTScreen::Hero ? TEXT("Up, down: choose     Left, right: change     Letters: write the name     Enter: next") : TEXT("Arrow keys or mouse: choose and change     Enter: confirm     Esc: back");
	Label(Keys, X, Canvas->ClipY - 58.f * UIScale, 17.f, Dim);

	if (Menu.bPointerUsed)
	{
		// A small arrow pointer.
		const FVector2D A = Menu.Pointer;
		const float S = 20.f * UIScale;
		FCanvasTriangleItem Back(A - FVector2D(1.5, 3.0), A + FVector2D(-1.5, S + 3.0), A + FVector2D(S * 0.78 + 2.5, S * 0.74 + 1.5), GWhiteTexture);
		Back.SetColor(FLinearColor::Black);
		Canvas->DrawItem(Back);
		FCanvasTriangleItem Front(A, A + FVector2D(0.0, S), A + FVector2D(S * 0.72, S * 0.7), GWhiteTexture);
		Front.SetColor(Gold);
		Canvas->DrawItem(Front);
	}
}
