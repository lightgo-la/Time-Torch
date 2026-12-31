#pragma once

#include "CoreMinimal.h"
#include "TTTalkLogic.h"

class ATTGameMode;
class ATTPedestrian;

/**
 * The conversation on the screen: who speaks, what they say, and up to four answers of the player. The rules and all words are in
 * TTTalkLogic.h; site/play/talk.mjs does the same in the browser edition.
 */
class FTTTalks
{
public:
	void Init(ATTGameMode* InOwner) { Owner = InOwner; }

	/** InDone: when it was brought to an end, not when the player walks away. */
	void Begin(ATTPedestrian* InWho, const TTTalk::Talk& What, TFunction<void(unsigned)> InDone = nullptr);
	void Close();
	/** Runs with the time of the player. */
	void Tick(float RealSeconds);

	bool IsOn() const { return bOn; }
	/** It waits for an answer. */
	bool IsAsking() const { return bOn && !Chat.bOver; }
	const TTTalk::Said& GetLine() const { return Chat.Line(); }
	const std::string& GetTitle() const { return Chat.With.Who; }
	TArray<FString> GetAnswers() const;
	/** The answer that is marked. */
	int32 GetMarked() const { return Marked; }
	void Mark(int32 By);
	/** Gives the answer with this number, or the marked one. */
	bool Choose(int32 K = INDEX_NONE);

private:
	void Say();
	void Finish();

	ATTGameMode* Owner = nullptr;
	TTTalk::Chat Chat;
	TWeakObjectPtr<ATTPedestrian> Who;
	TFunction<void(unsigned)> Done;
	bool bOn = false;
	bool bNamed = false; // has said who they are
	int32 Marked = 0;
	float Left = 0.f; // until the last words are out
};
