#pragma once
// Photos of the player: where the camera stands, what the arms do, and the words on the picture.
// Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web (site/play/photo.mjs follows it).
// The name of the character is not on the picture, for it may be a real one (TTShareLogic.h).

#include <cstdio>
#include <string>

#include "TTStoryLogic.h"

namespace TTPhoto
{
	/** At the end of the player's own arm, before the whole body, or further away with the place around. */
	enum View { Selfie, Body, Place, ViewCount };
	constexpr const char* ViewNames[ViewCount] = {"SELFIE", "WHOLE BODY", "WITH THE PLACE"};
	/** The player turns with the camera, to choose what is behind. */
	constexpr int Turns = 24;

	/** Where a hand goes from its shoulder, and where the elbow points: ahead, outwards, up, in metres. Twist turns the lower arm, in degrees. */
	struct Arm
	{
		double Ahead, Out, Up;
		double ElbowAhead, ElbowOut, ElbowUp;
		double Twist;
	};
	constexpr Arm Hangs = {0, 0, 0, 0, 0, 0, 0};
	constexpr bool IsUsed(const Arm& A) { return A.Ahead != 0 || A.Out != 0 || A.Up != 0; }
	/** Reaches past the edge of the picture, where the camera is held. */
	constexpr Arm HoldsCamera = {0.49, 0.16, 0.10, 0, 0.6, -1, 0};
	/** Beside the head, where the torch hides nothing. A selfie has no room there. */
	constexpr Arm LiftsTorch = {0.14, 0.20, 0.12, 0, 1, -0.7, 0};

	struct Pose
	{
		const char* Name;
		Arm Left, Right;
		/** The head leans to its right side, in degrees. */
		double Tilt;
		/** The body turns to its right, away from the camera, and the head looks back into it, in degrees. */
		double Turn;
		bool bTorch;
		bool bWeapon;
	};
	constexpr Pose Poses[] = {
		{"WAVE", Hangs, {0.14, 0.17, 0.34, 0, 1, -0.7, 90}, 6, 0, false, false},
		{"HURRAY", {0.06, 0.18, 0.48, 0, 1, -0.3, 90}, {0.06, 0.18, 0.48, 0, 1, -0.3, 90}, 0, 0, false, false},
		{"HANDS ON HIPS", {0.05, 0.0, -0.40, -0.35, 1, 0.1, 0}, {0.05, 0.0, -0.40, -0.35, 1, 0.1, 0}, -4, 0, false, false},
		{"SALUTE", Hangs, {0.12, 0.05, 0.27, 0, 1, -0.25, 0}, 0, 0, false, false},
		{"THE TORCH", {0.16, -0.01, 0.17, -0.1, 0.8, -0.8, 0}, Hangs, 4, 0, true, false},
		{"ARMED", Hangs, Hangs, 0, 32, false, true},
		{"RELAXED", Hangs, Hangs, 0, 0, false, false},
	};
	constexpr int PoseCount = static_cast<int>(sizeof Poses / sizeof Poses[0]);

	/** What the arm does in this view. In a selfie one hand holds the camera: the left one, unless it holds the torch. */
	constexpr const Arm& ArmFor(int P, int V, bool bLeft)
	{
		return V == Selfie && bLeft != Poses[P].bTorch ? HoldsCamera : V != Selfie && bLeft && Poses[P].bTorch ? LiftsTorch : bLeft ? Poses[P].Left : Poses[P].Right;
	}

	/** No torch in the battle royale, no weapon in explorer mode, and both hands at the weapon leave none for the camera. */
	constexpr bool IsAllowed(int P, int V, bool bExplorer, bool bRoyale)
	{
		return !(Poses[P].bTorch && bRoyale) && !(Poses[P].bWeapon && (bExplorer || V == Selfie));
	}
	/** The next one that is allowed; Step 0 keeps the pose if it can. */
	constexpr int NextPose(int P, int Step, int V, bool bExplorer, bool bRoyale)
	{
		const int By = Step < 0 ? PoseCount - 1 : 1;
		P = Step ? (P + By) % PoseCount : P;
		while (!IsAllowed(P, V, bExplorer, bRoyale))
		{
			P = (P + By) % PoseCount;
		}
		return P;
	}

	/** What happens while the picture is taken. */
	struct Moment
	{
		int Vault = 1;
		int Level = 0;
		bool bInMaze = false;
		bool bCoin = false;
		bool bZombies = false;
		bool bExplorer = false;
		/** The vault has just been secured. */
		bool bSecured = false;
		int Rank = 0;
		int Points = 0;
		bool bRoyale = false;
		int Alive = 0;
		int Crowd = 0;
		bool bWon = false;
	};

	inline std::string Title(const Moment& M)
	{
		if (M.bRoyale)
		{
			return M.bWon ? "THE LAST ONE STANDING" : "STILL STANDING: " + std::to_string(M.Alive) + " RIVALS LEFT";
		}
		const std::string Vault = "VAULT " + std::to_string(M.Vault);
		return M.bSecured ? Vault + " SECURED: RANK " + TTStory::RankName(static_cast<TTStory::Rank>(M.Rank)) : Vault + (M.bCoin ? ": THE COIN IS MINE" : M.bInMaze ? ": IN THE MAZE" : ": ON THE WAY");
	}

	inline std::string Under(const Moment& M)
	{
		return std::string(TTStory::LevelFor(M.Level).Name) + (M.bRoyale ? ", battle royale with " + std::to_string(M.Crowd) + " rivals" : M.bZombies ? ", zombies" : M.bExplorer ? ", explorer mode" : "")
			+ (M.bSecured && !M.bRoyale ? ", " + std::to_string(M.Points) + " points" : "");
	}

	/** For a post. */
	inline std::string Words(const Moment& M)
	{
		const std::string Level = TTStory::LevelFor(M.Level).Name, Vault = "vault " + std::to_string(M.Vault);
		std::string Text;
		if (M.bRoyale)
		{
			Text = M.bWon ? "The last one standing of " + std::to_string(M.Crowd + 1) + " on " + Level + "." : "Still standing on " + Level + ": " + std::to_string(M.Alive) + " of " + std::to_string(M.Crowd) + " rivals are left.";
		}
		else if (M.bSecured)
		{
			Text = "I brought the coin out of " + Vault + " on " + Level + ": rank " + TTStory::RankName(static_cast<TTStory::Rank>(M.Rank)) + ". Here is the proof.";
		}
		else
		{
			Text = M.bCoin ? "I have the coin of " + Vault + " on " + Level + ". Now I only have to get out." : M.bInMaze ? "Greetings from the maze of " + Vault + " on " + Level + "." : "Greetings from the city, on the way to " + Vault + ".";
		}
		return Text + " #TimeTorch";
	}

	inline std::string Date(int Year, int Month, int Day, int Hour, int Minute)
	{
		static const char* Months[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
		char Text[48];
		std::snprintf(Text, sizeof Text, "%d %s %d, %02d:%02d", Day, Months[Month < 1 || Month > 12 ? 0 : Month - 1], Year, Hour, Minute);
		return Text;
	}
}
