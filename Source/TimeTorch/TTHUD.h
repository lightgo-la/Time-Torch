#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/HUD.h"
#include "TTHUD.generated.h"

class ATTGameMode;
class ATTPlayerCharacter;
class ATTRoyale;
class FTTMenu;
struct FTTMenuItem;
class UFont;
class UTTProfile;
struct FTTResult;
class UTexture2D;
namespace TTPhoto { struct Moment; }
namespace TTStreet { struct Cell; }

/** Canvas HUD and menus. Sizes are given for a 1080 pixel high view and scale with it. */
UCLASS()
class TIMETORCH_API ATTHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATTHUD();
	virtual void DrawHUD() override;
	/** Draws the result alone for some frames and saves that as a picture. */
	void SaveCard(const FString& File) { CardFile = File; CardFrames = 0; bPhoto = false; }
	/** The same with what the camera sees, and with the stamp that tells where and when. */
	void SavePhoto(const FString& File, bool bStamp) { SaveCard(File); bPhoto = true; bStamped = bStamp; }

private:
	// In the game
	void DrawMarker(const ATTGameMode* GM, const APawn* Pawn);
	void DrawWanted(const ATTGameMode* GM);
	void DrawVitals(const ATTGameMode* GM, const ATTPlayerCharacter* Player, float X, float Y, float W);
	void DrawMinimap(const ATTGameMode* GM, const APawn* Pawn, float X, float Y, float Size);
	/** The character on the map: seen from above, with the direction of the body and of the camera. */
	void DrawRingOnMap(const ATTRoyale* Royale, const FVector& P, float X, float Y, float Size, float Scale);
	/** A mark on the map with its own shape, so that nobody needs the color to know it. Corners: 3 = something to put on, 4 = an enemy, 10 = somebody needs help. */
	void DrawMark(float X, float Y, float R, const FLinearColor& Color, int32 Corners);
	void DrawMapFigure(const FVector2D& At, const APawn* Pawn);
	void DrawVehicleInfo(const APawn* Pawn);
	void DrawPrompt(const ATTPlayerCharacter* Player, const APawn* Pawn);
	void DrawCrosshair(const ATTPlayerCharacter* Player);
	/** What one sees through the telescope of a rifle; everything else is drawn over it. */
	void DrawScope(const ATTPlayerCharacter* Player);
	void DrawMessage(const ATTGameMode* GM);
	void DrawObjective(const ATTGameMode* GM, const APawn* Pawn);
	/** Side quest: the question, or what is left to do. */
	/** The robbery and the side jobs: the question on the screen, and the panel of the one that runs. */
	void DrawQuests(const ATTGameMode* GM, const APawn* Pawn);
	/** Somebody who talks to the player, and the answers. */
	void DrawTalk(const ATTGameMode* GM);
	/** The title of a scene of the campaign. */
	void DrawScene(const ATTGameMode* GM);
	void DrawQuestPanel(const FString& Head, const FString& Text, const FLinearColor& Color, int32 Bars = -1);
	/** Share: of the time to answer that is left. */
	void DrawQuestion(const FString& Head, const FString& Text, const FLinearColor& Color, float Share);
	/** Diamond with a text at a place in the world, at the edge of the screen when it is not in view. */
	void DrawPointer(const APawn* Pawn, const FVector& Where, const FString& Text, const FLinearColor& Color);
	void DrawWeapon(const ATTPlayerCharacter* Player);
	/** An achievement that has just been reached. */
	void DrawFeat(const class ATTGameMode* GM);
	/** What was counted and the achievements. Returns where it ends. */
	float DrawRecords(const class UTTProfile& P, float X, float Y, float W);
	/** The case file of the campaign: what is known, what was said, whom one has met, stars and tapes. */
	float DrawCase(const class UTTProfile& P, float X, float Y, float W);
	/** A star with five points around the middle (X, Y); an empty one is only a rim. */
	void DrawStar(float X, float Y, float R, bool bHas, float Alpha = 1.f);
	/** The stars of an act and the tapes found in it. */
	void DrawStars(const class UTTProfile& P, int32 Act, float X, float Y, float R);
	/** The [keys] in a text as the player has set them. */
	FString Keyed(const FString& Text) const;
	void DrawLesson(const ATTGameMode* GM);
	void DrawStep(const FString& Title, const FString& How, int32 Step, int32 Steps);
	void DrawRadio(const ATTGameMode* GM);
	/** bInMenu: beside the menu instead of in the middle of the game. */
	void DrawResult(const FTTResult& R, bool bInMenu = false);
	/** The picture to share: the game, the result and where to find it, without menus and maps. */
	void DrawCard(const FTTResult& R);
	FString CardFile;
	int32 CardFrames = 0;
	bool bPhoto = false;
	bool bStamped = false;
	void DrawStamp(const TTPhoto::Moment& M);
	/** The light of the camera. */
	double FlashAt = -10.0;
	/** The photo that has just been saved, for its page. */
	FString ShotFile;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> ShotPicture;
	void DrawShot(float Left);

	void DrawMenu(const ATTGameMode* GM, FTTMenu& Menu);
	/** The things of the character window, a row for each place on the body. Returns where the rows end. */
	/** A part of T_Icons (see TTStreetLogic.h), multiplied with a colour. False when the art has not been generated. */
	bool DrawIcon(const TTStreet::Cell& Cell, float X, float Y, float W, float H, const FLinearColor& Color);
	/** The chosen game mode as a picture beside the menu, whose right edge is Left. */
	void DrawMode(const UTTProfile& Profile, float Left);
	/** A map from above, drawn from its plan; north is up. */
	void DrawPlan(int32 Map, float X, float Y, float Size);
	/** The page with all maps. Returns the height where the list goes on. */
	float DrawMaps(FTTMenu& Menu, float X, float Y, float W);
	float DrawTiles(FTTMenu& Menu, float X, float Y, float W, float Bottom);
	/** The items: larger tiles, with how many there are. */
	float DrawBag(FTTMenu& Menu, float X, float Y, float W, float Bottom);
	/** The ground of a tile; it is remembered for the mouse. */
	void DrawTile(FTTMenuItem& I, float X, float Y, float W, float H, bool bSel);

	// Drawing
	FSlateFontInfo FontFor(float Size, bool bBold) const;
	FVector2D Measure(const FString& Text, float Size, bool bBold) const;
	/** Lower right corner of the panel with the objective. */
	FVector2D ObjectiveEnd = FVector2D::ZeroVector;
	TArray<FString> Wrap(const FString& Text, float Size, float Width, bool bBold) const;
	/** Align: 0 = X is the left edge, 0.5 = the centre, 1 = the right edge. */
	void Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, bool bBold = false, float Align = 0.f);
	void Panel(float X, float Y, float W, float H, float Alpha = 1.f, bool bAccent = false);
	void Bar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color);
	void DrawOutline(float X, float Y, float W, float H, const FLinearColor& Color, float T);

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Icons;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Modes;

	UPROPERTY(Transient)
	TObjectPtr<UFont> Roboto;

	float UIScale = 1.f;
	float TextScale = 1.f;
	bool bGamepad = false;
};
