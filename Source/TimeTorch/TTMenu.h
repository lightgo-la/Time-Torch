#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "TTLessonLogic.h"
#include "TTPhotoLogic.h"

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
	Things,    // the character window: hats, bags and whatever else lies around in the city, to put on, take off and put down
	Bag,       // the other half of the character window: what is carried, to be used or put down, and the weapons
	Photo,     // the player looks into the camera: view, pose, background, stamp
	Shot,      // the photo that has just been taken
	Shop,      // at the counter of a house (TTFolk.h)
	Tutorial,  // the parts of the tutorial (TTLessonLogic.h)
	Maps,      // the cities to choose from (TTMapLogic.h)
	Records,   // what was counted, and the achievements (TTFeatLogic.h)
	Keys,      // another key for each action (TTKeyLogic.h)
	Tale,      // the acts of the story campaign (TTTaleLogic.h)
	Act,       // an act of it is over
	Scenes,    // the scenes of one act, with their stars
	File,      // the case file: what is known, what was said, whom one has met, and the tapes
	People,    // everybody in the city who has told their story (TTScriptLogic.h)
};

/** How the next photo looks. View, pose and stamp stay for the one after it. */
struct FTTPhoto
{
	int32 View = TTPhoto::Selfie;
	int32 Pose = 0;
	/** In steps of a full turn (TTPhoto::Turns). */
	int32 Turn = 0;
	bool bStamp = true;
};

struct FTTMenuItem
{
	FString Label;
	FString Value;
	/** 0 = pressed, -1 / +1 = changed with left / right. */
	TFunction<void(int32)> Act;
	bool bAdjustable = false;
	/** A tile of the character window: the place on the body and the choice for it. */
	int32 Slot = -1;
	int32 Choice = 0;
	bool bOwned = false;
	bool bWorn = false;
	bool IsTile() const { return Slot >= 0; }
	/** In a shop: what it costs (in the bag: how many there are), what it is good for, whether it is of use now, and the clothing item it is. */
	FString Price;
	FString About;
	bool bOfUse = true;
	/** On the maps page: what is different there. */
	FString Rule;
	int32 Thing = -1;
	/** A scene of the campaign: 1 = its star is earned, 0 = not yet, -1 = no scene. */
	int32 Star = -1;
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

	static const TCHAR* DeleteLabel() { return TEXT("DELETE SAVED DATA"); }
	static const TCHAR* SureLabel() { return TEXT("REALLY DELETE RESULTS AND SETTINGS?"); }
	static const TCHAR* FullGameLabel() { return TEXT("SWITCH TO THE FULL GAME"); }
	static const TCHAR* DifficultyLabel() { return TEXT("DIFFICULTY"); }
	static const TCHAR* ModeLabel() { return TEXT("GAME MODE"); }
	static const TCHAR* CrowdLabel() { return TEXT("RIVALS"); }
	static const TCHAR* ThingsLabel() { return TEXT("HATS, BAGS AND MORE"); }
	/** Something for the back is chosen. */
	bool ShowsBack() const;
	static const TCHAR* BagLabel() { return TEXT("ITEMS"); }
	/** The rows of the bag, as Slot of its tiles: for the health, for the way, weapons. */
	static constexpr int32 BagRow = 100;
	/** Clothes and items are two halves of one window. Not from the wardrobe and not before the game. */
	bool HasTwoHalves() const;
	static const TCHAR* MapLabel() { return TEXT("MAP"); }
	/** The rows of the page with the maps, as Slot of its tiles, and so many maps in each. */
	static constexpr int32 MapRow = 200, MapsPerRow = 7;
	static const TCHAR* TutorialLabel() { return TEXT("TUTORIAL"); }
	static const TCHAR* TaleLabel() { return TEXT("STORY CAMPAIGN"); }
	static const TCHAR* RecordsLabel() { return TEXT("RECORDS"); }
	static const TCHAR* PeopleLabel() { return TEXT("PEOPLE OF THE CITY"); }
	static const TCHAR* KeysLabel() { return TEXT("CHANGE THE KEYS"); }
	/** The action that waits for its new key; INDEX_NONE = none. */
	int32 WaitFor = INDEX_NONE;
	static const TCHAR* WardrobeLabel() { return TEXT("WARDROBE"); }
	static const TCHAR* ColorLabel() { return TEXT("COLOR VISION"); }
	/** What is different on a map, for the way that is played now. */
	FString RuleOf(int32 Map) const;
	/** How to earn the choice shown in a line of the wardrobe; empty when it is free. */
	FString HowToEarn(const FString& Label, bool& bOpen) const;
	void Open(ETTScreen New);
	void Close();
	void Back();
	/** Begins a part of the tutorial, in the mode it needs and in the first city. */
	void Learn(TTLesson::Chapter Which);
	/** Begins with a scene (0 to 24) of the campaign, in the city of its act. */
	void PlayTale(int32 Number);
	/** 1.4  THE PORTER'S BOOK */
	static FString SceneName(int32 Number);
	static const TCHAR* FileLabel() { return TEXT("CASE FILE"); }
	static const TCHAR* AgainLabel() { return TEXT("PLAY A SCENE OF THIS ACT AGAIN"); }
	/** The act whose scenes are listed. */
	int32 ActShown = 0;
	/** What the star of a scene asks for. */
	FString StarOf(int32 Number) const;
	bool IsOpen() const { return Screen != ETTScreen::None; }
	ETTScreen GetScreen() const { return Screen; }

	void HandleKey(const FKey& Key, EInputEvent Event, float Amount);

	FTTPhoto Photo;
	static const TCHAR* PhotoLabel() { return TEXT("TAKE A PHOTO"); }
	/** Not on a computer that many people play on: the photo of one would stay for the next. */
	bool MayTakePhoto() const;

	TArray<FTTMenuItem> Items;
	int32 Selected = 0;
	FVector2D Pointer = FVector2D(-1.0, -1.0);
	FVector2D ViewSize = FVector2D(1920.0, 1080.0);
	bool bPointerUsed = false;
	/** How much of the width the page covers; the HUD writes it down. */
	float PanelShare = 0.45f;
	/** In a game the player turns to the camera while something can be changed. */
	void Frame();

	/** Digits of the year typed so far. Cleared as soon as the age group is known. */
	FString Year;
	FString Note;
	/** What was opened, saved or copied last. A throw-away profile (tests) only writes it down here. */
	FString Shared;
	/** Letter keys write Korean. */
	bool bKorean = false;

private:
	/** One of Rosa's tapes, heard again in the case file. */
	TWeakObjectPtr<class UAudioComponent> TapeVoice;
	void HearTape(int32 Number);
	/** A recording, while the game waits. */
	void Hear(const FString& Recording);
	/** On the page about the people: whom one has just heard, and which part. */
	int32 Heard = INDEX_NONE;
	void HushTape();
	void Build();
	void ShowMode();
	/** The city is built anew, and the game begins with the title. */
	void ChooseMap(int32 Map);
	void Move(int32 Step);
	/** To the next tile in the same row. */
	void MoveAside(int32 Step);
	/** From the clothes to the items and back. */
	void Switch();
	/** Another line or tile is chosen. */
	void Chosen();
	/** Puts the chosen thing on the ground. */
	void LayDown();
	void Act(int32 Direction);
	void ConfirmAge();
	void OpenLink(const FString& Address);
	void SavePicture();
	void TakePhoto();
	/** Where pictures go. */
	FString Folder() const;
	/** Lines to post Words, for who is old enough. */
	void AddPosts(const std::string& Words);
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
	bool bSideReady = true;
	/** The next letter starts a new name instead of going on with the old one. */
	bool bNewName = true;
	bool bShift = false;
	/** DELETE SAVED DATA was chosen once; only the same item again really does it. */
	bool bSure = false;
	void LeaveWardrobe();
	/** In a shop the player wears the clothes that are chosen in the list. */
	void TryOn();
	int32 Tried = -2;
};
