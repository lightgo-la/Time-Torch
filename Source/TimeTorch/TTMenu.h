#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class ATTPlayerController;
class ATTStoryDirector;
class UTTProfile;

enum class ETTScreen : uint8
{
	None,
	Age,       // year of birth and country
	Advice,    // what the game contains and which mode is used
	Hero,      // woman or man, and the name
	Title,
	Pause,
	Settings,
	Controls,
	Ratings,   // the ages the author recommends per region
	Credits,   // who made it, notices of others
	Share,     // the last result for social networks
	Match,     // a battle royale is over
	Wardrobe,  // face, clothes and the colour of the weapons
	Things,    // hats, bags and whatever else lies around in the city
};

struct FTTMenuItem
{
	FString Label;
	FString Value;
	/** 0 = pressed, -1 / +1 = changed with left / right. */
	TFunction<void(int32)> Act;
	bool bAdjustable = false;
	/** Written by the HUD, used for the mouse. */
	FBox2D Rect = FBox2D(ForceInit);
};

/**
 * All menus: works with keyboard, mouse and gamepad. The HUD draws what this class holds. The pointer is
 * drawn by the game as well, so that it also works in the browser, where the mouse is captured.
 */
class FTTMenu
{
public:
	void Init(ATTPlayerController* InOwner) { Owner = InOwner; }

	static const TCHAR* DifficultyLabel() { return TEXT("DIFFICULTY"); }
	static const TCHAR* ModeLabel() { return TEXT("GAME MODE"); }
	static const TCHAR* CrowdLabel() { return TEXT("RIVALS"); }
	static const TCHAR* ThingsLabel() { return TEXT("HATS, BAGS AND MORE"); }
	/** The line for what is worn on the back is chosen. */
	bool ShowsBack() const;
	static const TCHAR* WardrobeLabel() { return TEXT("WARDROBE"); }
	/** How to earn the choice shown in a line of the wardrobe; empty when it is free. */
	FString HowToEarn(const FString& Label, bool& bOpen) const;
	void Open(ETTScreen New);
	void Close();
	void Back();
	bool IsOpen() const { return Screen != ETTScreen::None; }
	ETTScreen GetScreen() const { return Screen; }

	void HandleKey(const FKey& Key, EInputEvent Event, float Amount);

	TArray<FTTMenuItem> Items;
	int32 Selected = 0;
	FVector2D Pointer = FVector2D(-1.0, -1.0);
	FVector2D ViewSize = FVector2D(1920.0, 1080.0);
	bool bPointerUsed = false;

	/** Digits of the year typed so far. Cleared as soon as the age group is known. */
	FString Year;
	FString Note;
	/** What was opened, saved or copied last. A throw-away profile (tests) only writes it down here. */
	FString Shared;
	/** Letter keys write Korean. */
	bool bKorean = false;

private:
	void Build();
	void Move(int32 Step);
	void Act(int32 Direction);
	void ConfirmAge();
	void OpenLink(const FString& Address);
	void SavePicture();
	/** A letter key on the page with the name. False = the key does something else. */
	bool TypeName(const FKey& Key);
	void ChangeYear(int32 Step);
	void Sound(const TCHAR* Name) const;
	ATTStoryDirector* Story() const;
	UTTProfile* Profile() const;

	ATTPlayerController* Owner = nullptr;
	ETTScreen Screen = ETTScreen::None;
	TArray<ETTScreen> History;
	bool bStickReady = true;
	/** The next letter starts a new name instead of going on with the old one. */
	bool bNewName = true;
	bool bShift = false;
	/** What was worn before the wardrobe was opened: comes back for everything that is only tried on. */
	TArray<uint8> WornBefore;
	void LeaveWardrobe();
};
