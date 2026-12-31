#pragma once
// Sharing a result: the text and the addresses. Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web.
// The game never posts by itself: it opens the page of the network with the text filled in, and the player decides there.
// The name of the character is left out on purpose, for it may be a real one.

#include <cmath>
#include <cstdio>
#include <string>

#include "TTStoryLogic.h"

namespace TTShare
{
	constexpr const char* Page = "https://lightgo-la.github.io/Time-Torch/play/";
	// On the page CREDITS.
	constexpr const char* Developer = "https://github.com/lightgo-la";
	constexpr const char* Code = "https://github.com/lightgo-la/Time-Torch";
	constexpr const char* Hackathon = "https://starfieldlabs.ai/ai-hackathons/ultimate-ai-game-hackathon";

	struct Site
	{
		const char* Name;
		const char* Address;
		const char* TextKey; // nullptr: the network takes only the link
		const char* LinkKey;
	};
	constexpr Site Sites[] = {
		{"X", "https://x.com/intent/post", "text", "url"},
		{"THREADS", "https://www.threads.com/intent/post", "text", "url"},
		{"FACEBOOK", "https://www.facebook.com/sharer/sharer.php", nullptr, "u"},
	};

	/** Younger players can keep the picture, but get no links to the networks. */
	constexpr bool MayPost(TTStory::Audience A) { return A == TTStory::Audience::OldEnough; }

	inline std::string Clock(double Seconds)
	{
		const int S = static_cast<int>(std::floor(Seconds));
		char Text[32];
		std::snprintf(Text, sizeof Text, "%d:%02d", S / 60, S % 60);
		return Text;
	}

	inline std::string Text(int Vault, int Level, double Seconds, TTStory::Rank Rank, int Points)
	{
		return "I brought the coin out of vault " + std::to_string(Vault) + " in " + Clock(Seconds) + " on " + TTStory::LevelFor(Level).Name + ": rank "
			+ TTStory::RankName(Rank) + ", " + std::to_string(Points) + " points. Can you beat that? #TimeTorch";
	}

	/** Percent signs for everything that has a meaning in an address. */
	inline std::string Encode(const std::string& Raw)
	{
		std::string Out;
		for (const char Letter : Raw)
		{
			const unsigned char C = static_cast<unsigned char>(Letter);
			if ((C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '-' || C == '_' || C == '.' || C == '~')
			{
				Out += Letter;
				continue;
			}
			char Hex[4];
			std::snprintf(Hex, sizeof Hex, "%%%02X", C);
			Out += Hex;
		}
		return Out;
	}

	inline std::string Link(const Site& S, const std::string& Text)
	{
		return std::string(S.Address) + "?" + (S.TextKey ? std::string(S.TextKey) + "=" + Encode(Text) + "&" : "") + S.LinkKey + "=" + Encode(Page);
	}
}
