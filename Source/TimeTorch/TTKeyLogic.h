#pragma once

// Which key of the keyboard does what, and how the player changes it. Pure C++ rules without engine types; the offline tests compile
// this file directly and the browser edition gets the same tables. A pressed key is translated once, where it comes in: into the key
// that belongs to the same action from the start. So nothing else in the game has to know about it.

#include <array>
#include <string>
#include <vector>

namespace TTKey
{
	/** What can have another key. Mouse buttons, the numbers of the weapons, Esc and P stay as they are. */
	enum class Action : int { Forward, Back, Left, Right, Run, Jump, Crouch, Lie, Torch, Use, Reload, Things, Items, Heal, PutDown, Photo, Yes, No, Num };
	constexpr int Actions = (int)Action::Num;

	/** Name: how it is written on the screen and in the saved settings. Engine and Web: how the two editions call it; an empty one is not offered there. */
	struct Key { const char* Name; const char* Engine; const char* Web; };
	inline const std::vector<Key>& Keys()
	{
		static const std::vector<Key> All = {
			{"A", "A", "KeyA"}, {"B", "B", "KeyB"}, {"C", "C", "KeyC"}, {"D", "D", "KeyD"}, {"E", "E", "KeyE"}, {"F", "F", "KeyF"}, {"G", "G", "KeyG"}, {"H", "H", "KeyH"},
			{"I", "I", "KeyI"}, {"J", "J", "KeyJ"}, {"K", "K", "KeyK"}, {"L", "L", "KeyL"}, {"M", "M", "KeyM"}, {"N", "N", "KeyN"}, {"O", "O", "KeyO"}, {"Q", "Q", "KeyQ"},
			{"R", "R", "KeyR"}, {"S", "S", "KeyS"}, {"U", "U", "KeyU"}, {"V", "V", "KeyV"}, {"W", "W", "KeyW"}, {"X", "X", "KeyX"}, {"Y", "Y", "KeyY"}, {"Z", "Z", "KeyZ"},
			{"8", "Eight", "Digit8"}, {"9", "Nine", "Digit9"}, {"0", "Zero", "Digit0"}, {"Space", "SpaceBar", "Space"}, {"Shift", "LeftShift", "ShiftLeft"},
			// With Ctrl a browser closes its page: there it is not offered.
			{"Ctrl", "LeftControl", ""}, {"Tab", "Tab", "Tab"}, {"Up", "Up", "ArrowUp"}, {"Down", "Down", "ArrowDown"}, {"Left", "Left", "ArrowLeft"}, {"Right", "Right", "ArrowRight"},
			{"-", "Hyphen", "Minus"}, {"=", "Equals", "Equal"}, {";", "Semicolon", "Semicolon"}, {"'", "Apostrophe", "Quote"}, {",", "Comma", "Comma"}, {".", "Period", "Period"}, {"/", "Slash", "Slash"}};
		return All;
	}
	inline int Find(const std::string& Name)
	{
		for (size_t K = 0; K < Keys().size(); ++K) if (Name == Keys()[K].Name) return (int)K;
		return -1;
	}

	struct Words { const char* Id; const char* Title; const char* First; bool bWeapons; };
	inline const Words& Of(Action A)
	{
		static const Words All[Actions] = {
			{"forward", "FORWARD", "W", false}, {"back", "BACK", "S", false}, {"left", "LEFT", "A", false}, {"right", "RIGHT", "D", false},
			{"run", "RUN", "Shift", false}, {"jump", "JUMP, HANDBRAKE", "Space", false}, {"crouch", "CROUCH", "X", false}, {"lie", "LIE DOWN, CRAWL", "Z", false}, {"torch", "TIME TORCH", "Q", false},
			{"use", "GET IN / OUT, TALK, BUY", "F", false}, {"reload", "RELOAD", "R", true}, {"things", "CLOTHES AND BAGS", "C", false}, {"items", "YOUR ITEMS", "I", false},
			{"heal", "USE A FIRST-AID KIT", "H", true}, {"putdown", "PUT DOWN A CLOTHING ITEM", "G", false}, {"photo", "TAKE A PHOTO", "V", false},
			{"yes", "SIDE QUEST: YES", "Y", false}, {"no", "SIDE QUEST: NO", "N", false}};
		return All[(int)A];
	}

	/** For each action the place of its key in Keys(). */
	using Set = std::array<int, Actions>;
	inline const Set& First()
	{
		static const Set All = []() { Set Out{}; for (int K = 0; K < Actions; ++K) Out[K] = Find(Of((Action)K).First); return Out; }();
		return All;
	}
	/** From the saved names. What is unknown gets its first key; when two actions share one, everything is as in the beginning. */
	inline Set Checked(const std::vector<std::string>& Names)
	{
		Set Out = First();
		for (int K = 0; K < Actions && K < (int)Names.size(); ++K) if (const int At = Find(Names[K]); At >= 0) Out[K] = At;
		for (int K = 0; K < Actions; ++K) for (int N = K + 1; N < Actions; ++N) if (Out[K] == Out[N]) return First();
		return Out;
	}
	/** The action gets the key. Whoever had it takes the old one, so that everything can still be reached. */
	inline void Assign(Set& S, Action A, int Which)
	{
		if (Which < 0 || Which >= (int)Keys().size()) return;
		for (int& Other : S) if (Other == Which) Other = S[(int)A];
		S[(int)A] = Which;
	}
	/** What a pressed key means: the first key of its action; -1 = nothing any more; itself when no action has to do with it. */
	inline int Means(const Set& S, int Pressed)
	{
		for (int K = 0; K < Actions; ++K) if (S[K] == Pressed) return First()[K];
		for (int K = 0; K < Actions; ++K) if (First()[K] == Pressed) return -1;
		return Pressed;
	}
	inline const char* NameOf(const Set& S, Action A) { return Keys()[S[(int)A]].Name; }
	/** The [keys] in a text as they are now. */
	inline std::string Written(const std::string& Text, const Set& S)
	{
		std::string Out;
		for (size_t At = 0; At < Text.size();)
		{
			const size_t End = Text[At] == '[' ? Text.find(']', At) : std::string::npos;
			int Found = -1;
			if (End != std::string::npos)
			{
				const std::string Name = Text.substr(At + 1, End - At - 1);
				for (int K = 0; K < Actions; ++K) if (Name == Of((Action)K).First) Found = K;
			}
			if (Found < 0) { Out += Text[At++]; continue; }
			Out += '[' + std::string(NameOf(S, (Action)Found)) + ']';
			At = End + 1;
		}
		return Out;
	}
} // namespace TTKey
