#pragma once

// Faces, for both editions (no Unreal types): how a face is built, what it shows, and the faces of the machines and of those who sleep.
// One head is pulled into shape (BODY_VS and BODY_FS in site/play/shaders.mjs, M_Face in Scripts/art/materials.py); the hair comes in several cuts.

namespace TTFace
{
	/** From -1 to 1 each; 0 is the plain head. */
	enum Part { EyeSize, EyeGap, EyeSlant, Brows, NoseLong, NoseWide, MouthWide, Lips, Jaw, Chin, Cheeks, Length, Parts };
	enum class Beard { None, Stubble, Moustache, Goatee, Full };
	enum class Mark { None, Freckles, Mole, Scar, Blush };

	/** What a face shows. */
	enum class Mood { Calm, Smile, Laugh, Surprise, Anger, Shout, Fear, Pain, Sad, Tired, Focus, Asleep, Count };
	struct Look
	{
		double BrowUp;   // -1 to 1: down to the eyes, or high up
		double BrowIn;   // 1: the inner ends down (anger), -1: up (fear, grief)
		double Eye;      // how far the eyes are open, 1 as usual, 0 shut
		double Squint;   // the lower lid comes up: a real smile, pain
		double Curve;    // the corners of the mouth, 1 up, -1 down
		double Open;     // the mouth, 0 shut to 1
		double Wide;     // the mouth, 1 as usual
		double Teeth;    // how much of them is seen
	};
	constexpr Look Looks[static_cast<int>(Mood::Count)] = {
		{0, 0, 1, 0, 0.1, 0, 1, 0},
		{0.15, -0.05, 0.9, 0.35, 0.85, 0.06, 1.14, 0.7},
		{0.3, -0.1, 0.6, 0.7, 1, 0.5, 1.2, 1},
		{1, -0.15, 1.35, 0, 0, 0.6, 0.78, 0.2},
		{-0.75, 1, 0.8, 0.3, -0.65, 0.05, 1, 0},
		{-0.6, 1, 0.95, 0.25, -0.35, 0.75, 1.08, 1},
		{0.75, -0.85, 1.35, 0, -0.55, 0.35, 1.1, 0.8},
		{-0.55, -0.5, 0.2, 0.8, -0.75, 0.3, 1.2, 1},
		{0.15, -0.8, 0.75, 0.1, -0.8, 0, 0.9, 0},
		{-0.2, -0.25, 0.5, 0, -0.2, 0.08, 1, 0},
		{-0.4, 0.55, 0.72, 0.25, -0.05, 0, 0.94, 0},
		{0, -0.1, 0, 0, 0, 0.12, 1, 0},
	};
	/** So much of the way to the next look in a second (e to the minus of it is left); a fright is quicker than a smile. */
	constexpr double Turn = 7, Quick = 16;
	constexpr bool IsQuick(Mood M) { return M == Mood::Surprise || M == Mood::Pain || M == Mood::Fear || M == Mood::Shout; }
	constexpr const Look& Of(Mood M) { return Looks[static_cast<int>(M)]; }

	/** The same numbers in both editions: a well mixed one for a seed and a place in the row, 0 to 1. */
	constexpr double Dice(unsigned Seed, unsigned N)
	{
		unsigned X = (Seed + 1) * 0x9E3779B1u ^ (N + 1) * 0x85EBCA77u;
		X ^= X >> 15; X *= 0x2C1B3C6Du; X ^= X >> 12; X *= 0x297A2D39u; X ^= X >> 15;
		return X / 4294967296.0;
	}

	/** Cuts for a woman: bun, bob, long, ponytail, curls, very short; for a man: short, crop, quiff, curls, bald, long. */
	constexpr int Cuts = 6;
	constexpr int Bald = 4;
	struct Face
	{
		double Shape[Parts];
		int Cut, Beard, Mark, Iris;
		double Age;           // 0 young, 1 old: lines, bags below the eyes, grey hair
		Mood Rests;           // what it shows when nothing happens
	};
	/** Age below 0: any. */
	constexpr Face Make(unsigned Seed, bool bWoman, double Age = -1)
	{
		Face F{};
		for (int I = 0; I < Parts; ++I)
		{
			F.Shape[I] = Dice(Seed, I * 2) + Dice(Seed, I * 2 + 1) - 1;
		}
		const double Years = Dice(Seed, 30);
		F.Age = Age < 0 ? Years * Years : Age;
		F.Shape[Jaw] += bWoman ? -0.2 : 0.15;
		F.Shape[Brows] += bWoman ? -0.45 : 0.2;
		F.Shape[Lips] += bWoman ? 0.25 : -0.1;
		for (double& V : F.Shape) { V = V < -1 ? -1 : V > 1 ? 1 : V; }
		F.Cut = static_cast<int>(Dice(Seed, 31) * Cuts);
		if (!bWoman && F.Cut == Bald && F.Age < 0.25) { F.Cut = 1; }  // the young ones still have some
		const double B = Dice(Seed, 32), M = Dice(Seed, 33);
		F.Beard = bWoman ? 0 : B < 0.38 ? 0 : B < 0.62 ? 1 : B < 0.72 ? 2 : B < 0.84 ? 3 : 4;
		F.Mark = M < 0.62 ? 0 : M < 0.76 ? 1 : M < 0.86 ? 2 : M < 0.92 ? 3 : 4;
		F.Iris = static_cast<int>(Dice(Seed, 34) * 6);
		const double T = Dice(Seed, 35);
		F.Rests = T < 0.42 ? Mood::Calm : T < 0.70 ? Mood::Smile : T < 0.82 ? Mood::Tired : T < 0.90 ? Mood::Sad : Mood::Focus;
		return F;
	}
	constexpr double Irises[6][3] = {{0.13, 0.07, 0.035}, {0.07, 0.04, 0.02}, {0.10, 0.19, 0.30}, {0.09, 0.17, 0.08}, {0.20, 0.24, 0.27}, {0.24, 0.13, 0.04}};
	/** Grey from here on, white at 1. */
	constexpr double Greys = 0.55;

	/** People in the streets and rivals. Down: lies there. Hurt, Fright: seconds since then (large: long ago). Hunts: officers and rivals after somebody. */
	constexpr Mood OfPerson(bool bDown, double Hurt, bool bFlees, double Fright, bool bHunts, bool bShoots, bool bTalks, Mood Rests)
	{
		if (bDown) { return Mood::Asleep; }
		if (Hurt < 0.7) { return Mood::Pain; }
		if (bFlees) { return Fright < 0.6 ? Mood::Surprise : Mood::Fear; }
		if (bShoots) { return Mood::Shout; }
		if (bHunts) { return Mood::Anger; }
		return bTalks && Rests != Mood::Sad && Rests != Mood::Tired ? Mood::Smile : Rests;
	}
	/** The player. Health: the part that is left. */
	constexpr Mood OfPlayer(bool bDown, double Hurt, double Health, bool bFalls, bool bAims, bool bSprints, bool bTalks, bool bWon)
	{
		if (bDown) { return Mood::Asleep; }
		if (Hurt < 0.6) { return Mood::Pain; }
		if (bWon) { return Mood::Laugh; }
		if (bFalls) { return Mood::Surprise; }
		if (bAims) { return Mood::Focus; }
		if (Health < 0.35) { return Mood::Tired; }
		return bTalks ? Mood::Smile : bSprints ? Mood::Focus : Mood::Calm;
	}

	/** The faces the player can choose from (TTWardrobe::Face), a man and a woman each: the first is Ember without anything special. */
	struct Own { unsigned Seed; int Cut, Beard, Mark, Iris; };
	constexpr int OwnCount = 8;
	constexpr Own Owns[OwnCount][2] = {
		{{0, 0, 0, 0, 3}, {0, 0, 0, 0, 3}},
		{{11, 2, 1, 0, 1}, {12, 1, 0, 1, 2}},
		{{23, 3, 0, 1, 2}, {24, 2, 0, 0, 0}},
		{{35, 1, 4, 0, 0}, {36, 3, 0, 4, 3}},
		{{47, 5, 3, 0, 4}, {48, 4, 0, 0, 1}},
		{{59, 4, 2, 2, 1}, {60, 5, 0, 2, 5}},
		{{71, 2, 0, 3, 5}, {72, 2, 0, 3, 4}},
		{{83, 1, 1, 2, 2}, {84, 1, 0, 0, 1}},
	};
	constexpr Face OwnFace(int Choice, bool bWoman)
	{
		const int C = Choice >= 0 && Choice < OwnCount ? Choice : 0;
		const Own& O = Owns[C][bWoman ? 1 : 0];
		Face F = Make(O.Seed, bWoman, 0.12);
		if (C == 0) { for (double& V : F.Shape) { V = 0; } }
		F.Cut = O.Cut; F.Beard = O.Beard; F.Mark = O.Mark; F.Iris = O.Iris; F.Rests = Mood::Calm;
		return F;
	}

	/** Machines show the same moods with lights. Seen: seconds since it noticed somebody. Won: the player is down. */
	constexpr Mood OfMachine(bool bOff, double Hurt, bool bHunts, double Seen, bool bWon)
	{
		return bOff ? Mood::Asleep : Hurt < 0.45 ? Mood::Pain : bWon ? Mood::Laugh : bHunts ? (Seen < 0.7 ? Mood::Surprise : Mood::Anger) : Mood::Calm;
	}
	/** What is in front of a machine: a slot with two bars, two lamps over a grille, one big lens, a bent slot, a screen with a whole face. */
	enum class Screen { Slot, Lamps, Lens, Vee, Panel, Count };
	/** For the kinds in the order of TTMaze::RobberType; one half of them has the first, the other half the second. */
	constexpr Screen Screens[9][2] = {
		{Screen::Slot, Screen::Lamps}, {Screen::Lamps, Screen::Panel}, {Screen::Lens, Screen::Slot}, {Screen::Vee, Screen::Vee}, {Screen::Panel, Screen::Panel},
		{Screen::Lens, Screen::Lens}, {Screen::Lamps, Screen::Slot}, {Screen::Vee, Screen::Panel}, {Screen::Panel, Screen::Lamps},
	};
	constexpr Screen ScreenOf(int Type, unsigned Seed) { return Screens[Type < 0 || Type > 8 ? 0 : Type][Dice(Seed, 40) < 0.5 ? 0 : 1]; }

	/** Those who sleep: hollow cheeks, cracks in the skin, how far the jaw hangs, whether one eye has gone out, dark veins, and a seam across the face. */
	struct Sleeper { double Hollow, Cracks, Hangs, OneEye, Veins, Seam; };
	constexpr Sleeper Sleepers[8] = {
		{0.5, 0.3, 0.25, 0, 0.3, 0},        // three kinds of those who walk
		{0.8, 0.5, 0.15, 1, 0.5, 0},
		{0.2, 0.2, 0.45, 0, 0.2, 1},
		{1, 0.2, 0.2, 0, 0.6, 0},           // runs
		{0.4, 0.9, 0.5, 0, 0.6, 0.8},       // the giant
		{1, 0.1, 0.9, 0, 0.7, 0},           // screams
		{0.3, 0.4, 0.6, 0, 1, 0},           // spits
		{0, 1, 0.35, 1, 0.9, 0.4},          // bursts
	};
	/** Type: in the order of TTMaze::RobberType, as TTZombie uses it. */
	constexpr const Sleeper& SleeperOf(int Type, unsigned Seed) { return Sleepers[Type >= 3 && Type < 8 ? Type : static_cast<int>(Dice(Seed, 41) * 3)]; }
	constexpr Mood OfSleeper(bool bOff, double Hurt, bool bHunts, bool bStrikes) { return bOff ? Mood::Asleep : Hurt < 0.35 ? Mood::Pain : bStrikes ? Mood::Shout : bHunts ? Mood::Anger : Mood::Tired; }
}
