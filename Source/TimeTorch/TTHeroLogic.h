#pragma once
// Who the player is: a woman or a man, and the name. Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web.

#include <string>

#include "TTStoryLogic.h"

namespace TTHero
{
	constexpr const char* DefaultName = "Ember";
	constexpr int LongestName = 12;

	/** For players without a keyboard: the arrows go through these. */
	constexpr const char* Names[] = {"Ember", "Ash", "Robin", "Sol", "Flint", "Nova", "Kai", "Luna"};
	constexpr int NameCount = static_cast<int>(sizeof Names / sizeof *Names);

	// ---- what is said -----------------------------------------------------------------------------

	struct Spoken
	{
		std::string Id;      // the recording
		std::string Speaker; // WICK, ELDER or HERO
		std::string Text;    // the subtitle
	};

	/**
	 * The recordings call the player Ember. For another name there is a take that leaves the name out (N); only the subtitle
	 * says it. The player and the vault guard, who is the player forty years later, also exist as a man (M).
	 */
	inline Spoken Say(const TTStory::Line& L, const std::string& Name, bool bMan)
	{
		Spoken S{L.Id, L.Speaker, L.Text};
		const bool bHero = S.Speaker == "EMBER", bOwnVoice = bHero || S.Speaker == "ELDER";
		const std::string Old = DefaultName;
		const size_t At = S.Text.find(Old);
		const bool bLeftOut = At != std::string::npos && Name != Old;
		if (bLeftOut) S.Text.replace(At, Old.size(), Name);
		if (bHero) S.Speaker = "HERO";
		if ((bMan && bOwnVoice) || bLeftOut) S.Id += std::string("_") + (bMan && bOwnVoice ? "M" : "") + (bLeftOut ? "N" : "");
		return S;
	}

	// ---- the name ---------------------------------------------------------------------------------

	/** No control characters and nothing that turns or hides text. */
	inline bool IsAllowed(char32_t C)
	{
		return C >= 0x20 && !(C >= 0x7F && C <= 0x9F) && !(C >= 0x200B && C <= 0x200F) && !(C >= 0x2028 && C <= 0x202E) && !(C >= 0x2060 && C <= 0x206F)
			&& !(C >= 0xD800 && C <= 0xF8FF) && C != 0xAD && C != 0xFEFF && C < 0xFFF0;
	}

	/** Single spaces, none at the ends, not too long. Nothing left: the default name. */
	inline std::u32string Clean(const std::u32string& Raw)
	{
		std::u32string Out;
		for (const char32_t C : Raw)
		{
			if (!IsAllowed(C) || (C == U' ' && (Out.empty() || Out.back() == U' '))) continue;
			if (static_cast<int>(Out.size()) == LongestName) break;
			Out += C;
		}
		while (!Out.empty() && Out.back() == U' ') Out.pop_back();
		return Out.empty() ? std::u32string(U"Ember") : Out;
	}

	/** Letter keys. The first letter of every word is a capital. */
	inline void TypeLatin(std::u32string& Name, char Key, bool bShift)
	{
		if (static_cast<int>(Name.size()) >= LongestName) return;
		const bool bLetter = Key >= 'a' && Key <= 'z', bStart = Name.empty() || Name.back() == U' ' || Name.back() == U'-';
		Name += static_cast<char32_t>(bLetter && (bShift || bStart) ? Key - 'a' + 'A' : Key);
	}

	// ---- Korean, on the usual keyboard with two sets ------------------------------------------------
	// The last character is always the one that is being written: every key either changes it or starts the next one.

	namespace Korean
	{
		constexpr char32_t First = 0xAC00, Last = 0xD7A3, Consonant = 0x3131, Vowel = 0x314F;
		// Consonants as they stand in Unicode from U+3131 on, by their place at the start and at the end of a syllable; -1 = never there.
		constexpr int Start[30] = {0, 1, -1, 2, -1, -1, 3, 4, 5, -1, -1, -1, -1, -1, -1, -1, 6, 7, 8, -1, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18};
		constexpr int End[30] = {1, 2, 3, 4, 5, 6, 7, -1, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, -1, 18, 19, 20, 21, 22, -1, 23, 24, 25, 26, 27};
		constexpr int Pairs[11][3] = {{0, 20, 2}, {3, 23, 4}, {3, 29, 5}, {8, 0, 9}, {8, 16, 10}, {8, 17, 11}, {8, 20, 12}, {8, 27, 13}, {8, 28, 14}, {8, 29, 15}, {17, 20, 19}};
		constexpr int VowelPairs[7][3] = {{8, 0, 9}, {8, 1, 10}, {8, 20, 11}, {13, 4, 14}, {13, 5, 15}, {13, 20, 16}, {18, 20, 19}};

		inline int Join(const int (*List)[3], int Count, int A, int B)
		{
			for (int K = 0; K < Count; ++K) if (List[K][0] == A && List[K][1] == B) return List[K][2];
			return -1;
		}
		/** The first half of a pair, or -1; B gets the second half. */
		inline int Split(const int (*List)[3], int Count, int Pair, int& B)
		{
			for (int K = 0; K < Count; ++K) if (List[K][2] == Pair) { B = List[K][1]; return List[K][0]; }
			return -1;
		}
		inline int Find(const int* Table, int Place)
		{
			for (int K = 0; K < 30; ++K) if (Table[K] == Place) return K;
			return -1;
		}
		inline char32_t Syllable(int S, int V, int E) { return First + static_cast<char32_t>((S * 21 + V) * 28 + E); }

		/** Consonants 0-29, vowels 100-120 for a key a-z. */
		inline int KeyFor(char Key, bool bShift)
		{
			//                          a    b    c   d   e  f  g   h    i    j    k    l    m    n    o    p    q   r  s  t   u    v   w   x   y    z
			constexpr int Plain[26] = {16, 117, 25, 22, 6, 8, 29, 108, 102, 104, 100, 120, 118, 113, 101, 105, 17, 0, 3, 20, 106, 28, 23, 27, 112, 26};
			if (Key < 'a' || Key > 'z') return -1;
			if (bShift)
			{
				switch (Key)
				{
				case 'q': return 18; case 'w': return 24; case 'e': return 7; case 'r': return 1; case 't': return 21;
				case 'o': return 103; case 'p': return 107; default: break;
				}
			}
			return Plain[Key - 'a'];
		}
	}

	inline void TypeKorean(std::u32string& Name, char Key, bool bShift)
	{
		using namespace Korean;
		const int K = KeyFor(Key, bShift);
		if (K < 0)
		{
			TypeLatin(Name, Key, bShift);
			return;
		}
		const char32_t Old = Name.empty() ? 0 : Name.back();
		const bool bFull = static_cast<int>(Name.size()) >= LongestName;
		if (K < 100) // a consonant: closes the syllable or starts the next one
		{
			if (Old >= First && Old <= Last)
			{
				const int E = static_cast<int>(Old - First) % 28, Joined = E ? Join(Pairs, 11, Find(End, E), K) : K;
				if (Joined >= 0 && Korean::End[Joined] > 0)
				{
					Name.back() = Old - static_cast<char32_t>(E) + static_cast<char32_t>(Korean::End[Joined]);
					return;
				}
			}
			if (!bFull) Name += Consonant + static_cast<char32_t>(K);
			return;
		}
		const int V = K - 100;
		if (Old >= First && Old <= Last)
		{
			const int Place = static_cast<int>(Old - First), E = Place % 28, Was = Place / 28 % 21;
			if (E == 0)
			{
				const int Joined = Join(VowelPairs, 7, Was, V);
				if (Joined >= 0) { Name.back() = Syllable(Place / 588, Joined, 0); return; }
			}
			else if (!bFull) // the last consonant moves on to the new syllable
			{
				const int Closing = Find(End, E);
				int Moves = Closing;
				const int Stays = Split(Pairs, 11, Closing, Moves);
				Name.back() = Old - static_cast<char32_t>(E) + static_cast<char32_t>(Stays >= 0 ? Korean::End[Stays] : 0);
				Name += Syllable(Start[Moves], V, 0);
				return;
			}
		}
		else if (Old >= Consonant && Old < Vowel && Start[Old - Consonant] >= 0)
		{
			Name.back() = Syllable(Start[Old - Consonant], V, 0);
			return;
		}
		else if (Old >= Vowel && Old < Vowel + 21)
		{
			const int Joined = Join(VowelPairs, 7, static_cast<int>(Old - Vowel), V);
			if (Joined >= 0) { Name.back() = Vowel + static_cast<char32_t>(Joined); return; }
		}
		if (!bFull) Name += Vowel + static_cast<char32_t>(V);
	}

	/** Takes back one key: also inside a Korean syllable. */
	inline void Erase(std::u32string& Name)
	{
		using namespace Korean;
		if (Name.empty()) return;
		char32_t& Old = Name.back();
		int Rest = 0;
		if (Old >= First && Old <= Last)
		{
			const int Place = static_cast<int>(Old - First), E = Place % 28, V = Place / 28 % 21, S = Place / 588;
			if (E)
			{
				const int Half = Split(Pairs, 11, Find(End, E), Rest);
				Old = Syllable(S, V, Half >= 0 ? End[Half] : 0);
			}
			else
			{
				const int Half = Split(VowelPairs, 7, V, Rest);
				Old = Half >= 0 ? Syllable(S, Half, 0) : Consonant + static_cast<char32_t>(Find(Start, S));
			}
			return;
		}
		if (Old >= Vowel && Old < Vowel + 21)
		{
			const int Half = Split(VowelPairs, 7, static_cast<int>(Old - Vowel), Rest);
			if (Half >= 0) { Old = Vowel + static_cast<char32_t>(Half); return; }
		}
		Name.pop_back();
	}
}
