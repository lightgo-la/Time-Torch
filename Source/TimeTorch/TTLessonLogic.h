#pragma once
// The other parts of the tutorial: the city, the weapons, the zombies and the battle royale. The first part, a whole vault, is TTStory::Lesson.
// Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web. site/play/lessons.mjs is its port; the words go to site/play/data.mjs.
// The recordings are made by Scripts/voices.py from the same words.

#include "TTStoryLogic.h"

namespace TTLesson
{
	enum class Chapter : uint8_t { Heist, City, Weapons, Zombies, Royale, Count };
	constexpr int Chapters = static_cast<int>(Chapter::Count);

	/** What is played: the numbers of ATTStoryDirector::ChosenMode. */
	enum class Mode : uint8_t { Heist, Explorer, Zombies, Royale };

	enum class Step : uint8_t
	{
		GoInside, Climb, Take, Talk, Shop, Bag, Dress, Photo,
		Aim, Fire, Reload, Change, Beat,
		Light, Away, Noise, Rest,
		Arm, Cover, Ring, Win,
		Count
	};
	constexpr int Steps = static_cast<int>(Step::Count);

	struct ChapterText
	{
		const char* Title;
		const char* About;
	};

	inline const ChapterText& TextFor(Chapter C)
	{
		static const ChapterText T[Chapters] = {
			{"THE FIRST VAULT", "Walk, drive, light the torch, find the coin and bring it out."},
			{"THE CITY", "Houses and stairs, things to find, people, shops, your bag, clothes and photos."},
			{"WEAPONS", "At the gate of the vault. The machines there wait until you are ready."},
			{"ZOMBIES", "What calls them, what slows them down, and how to get away."},
			{"BATTLE ROYALE", "Better weapons, cover, and the ring that closes."}};
		return T[static_cast<int>(C)];
	}

	constexpr Step First(Chapter C)
	{
		return C == Chapter::City ? Step::GoInside : C == Chapter::Weapons ? Step::Aim : C == Chapter::Zombies ? Step::Light : C == Chapter::Royale ? Step::Arm : Step::Count;
	}
	/** The first vault has its own steps. */
	constexpr int SizeOf(Chapter C)
	{
		return C == Chapter::Heist ? static_cast<int>(TTStory::Lesson::Done)
			: (C == Chapter::Royale ? Steps : static_cast<int>(First(static_cast<Chapter>(static_cast<int>(C) + 1)))) - static_cast<int>(First(C));
	}

	struct StepText
	{
		const char* Title;
		const char* Keyboard;
		const char* Gamepad;
		const char* Touch;
		TTStory::Line Spoken;
	};

	inline const StepText& TextFor(Step S)
	{
		static const StepText T[Steps] = {
			{"GO INSIDE", "Walk up to a house - the door opens by itself", "Walk up to a house - the door opens by itself", "Walk up to a house - the door opens by itself",
			 {"Learn1", "WICK", "Have a look at the city. Every door here is open, and nobody minds."}},
			{"GO UP", "Take the stairs to the next floor", "Take the stairs to the next floor", "Take the stairs to the next floor",
			 {"Learn2", "WICK", "The stairs go all the way to the last floor. The higher you climb, the more you find."}},
			{"TAKE SOMETHING", "Walk over a thing that lies on the floor", "Walk over a thing that lies on the floor", "Walk over a thing that lies on the floor",
			 {"Learn3", "WICK", "Take what you need. In a few minutes there is something new."}},
			{"TALK TO SOMEBODY", "Go close to somebody and press [F]", "Go close to somebody and press [Y]", "Go close to somebody and touch TALK",
			 {"Learn4", "WICK", "People like a chat. Say hello to one of them."}},
			{"GO SHOPPING", "Go to the counter of a shop and press [F]", "Go to the counter of a shop and press [Y]", "Go to the counter of a shop and touch SHOP",
			 {"Learn5", "WICK", "The money you find is good in every shop. A coffee makes you faster, for a while."}},
			{"YOUR ITEMS", "Press [I] - what you carry waits in your bag", "Press [View], then [RB] - what you carry waits in your bag", "Open the menu, then ITEMS",
			 {"Learn21", "WICK", "What you do not need yet goes into your bag. Three of each kind, and more with a backpack."}},
			{"YOUR CHARACTER", "Press [C] - hats, bags, shoes and more", "Press [View] - hats, bags, shoes and more", "Open the menu, then HATS, BAGS AND MORE",
			 {"Learn6", "WICK", "Hats, bags, shoes. What you find is yours to wear."}},
			{"TAKE A PHOTO", "Press [V]", "Click the right stick", "Open the menu, then TAKE A PHOTO",
			 {"Learn7", "WICK", "One picture, to remember the day. Smile, if you like."}},

			{"AIM", "Hold the right mouse button", "Hold [LT]", "FIRE aims by itself",
			 {"Learn8", "WICK", "I have put the machines at the gate to sleep for a moment. Take your time, and take aim."}},
			{"FIRE THREE SHOTS", "Left mouse button", "[RT]", "Hold FIRE",
			 {"Learn9", "WICK", "Now fire. Three shots, nice and calm."}},
			{"RELOAD", "Press [R]", "Press [X]", "Hold FIRE until it is empty - it reloads by itself",
			 {"Learn10", "WICK", "Never walk in with half a magazine. Reload."}},
			{"CHANGE YOUR WEAPON", "[1]-[7] or the mouse wheel", "[LB] or [RB]", "Touch WEAPON",
			 {"Learn11", "WICK", "A narrow corridor wants another weapon than a long one. Change it."}},
			{"SWITCH ONE OFF", "They are awake now. Fire, and take cover with [X]", "They are awake now. Fire, and take cover with [D-pad down]", "They are awake now. Fire, and take cover with CROUCH",
			 {"Learn12", "WICK", "They are waking up. Switch one of them off, and do not stand still."}},

			{"LIGHT CALLS THEM", "Hold [Q] - it slows them, and calls who is close", "Hold [B] - it slows them, and calls who is close", "Hold TORCH - it slows them, and calls who is close",
			 {"Learn13", "WICK", "The light slows them down. It also calls everybody who is close."}},
			{"GET AWAY", "Hold [Shift] and run - you are faster than all of them", "Click the left stick and run - you are faster than all of them", "Drag further to run - you are faster than all of them",
			 {"Learn14", "WICK", "They never get tired. But you are faster than all of them."}},
			{"NOISE CALLS THEM", "Fire one shot, then look around", "Fire one shot, then look around", "Fire one shot, then look around",
			 {"Learn15", "WICK", "They hear every shot, far down the street. Fire once, and see who comes."}},
			{"PUT ONE TO REST", "Aim and fire until it lies down", "Aim and fire until it lies down", "Fire until it lies down",
			 {"Learn16", "WICK", "Put one of them to rest. Gently. That is somebody's neighbour."}},

			{"FIND A BETTER WEAPON", "Weapons lie on the pavements - walk over one", "Weapons lie on the pavements - walk over one", "Weapons lie on the pavements - walk over one",
			 {"Learn17", "WICK", "A pistol will not do for long. Look for something better."}},
			{"TAKE COVER", "Go into a house", "Go into a house", "Go into a house",
			 {"Learn18", "WICK", "Every house is a hiding place. Get off the street for a moment."}},
			{"STAY IN THE RING", "Go into the pale circle on the map", "Go into the pale circle on the map", "Go into the pale circle on the map",
			 {"Learn19", "WICK", "The pale circle on your map is where everybody has to be soon. Be there first."}},
			{"SWITCH ONE OFF", "Aim, fire, and crouch behind something with [X]", "Aim, fire, and crouch behind something: [D-pad down]", "Fire, and touch CROUCH behind something",
			 {"Learn20", "WICK", "Now it is your turn. Switch one of them off."}}};
		return T[static_cast<int>(S)];
	}

	// What it takes: metres, seconds and shots.
	constexpr double AimSeconds = 0.5, TorchSeconds = 0.8, RunMeters = 20.0;
	constexpr int Shots = 3;
	/** Seconds a step stays at least, so that it can be read when it is done already; and how far the machines hear that they are awake (metres). */
	constexpr double Least = 1.2, WakeMeters = 30.0;
	/** For the shops, once for every part that was really finished. */
	constexpr int Prize = 50;

	/** What the player did since the current step began. */
	struct Deeds
	{
		double Aimed = 0.0;        // seconds
		double Torch = 0.0;        // seconds
		double Ran = 0.0;          // metres
		int Taken = 0, Talked = 0, Shopped = 0, Packed = 0, Dressed = 0, Photos = 0;
		int Fired = 0, Reloads = 0, Changes = 0, Beaten = 0;
		// How things are right now.
		bool bInside = false;      // in a house
		int Level = 0;             // on which floor
		bool bArmed = false;       // owns something better than the pistol
		bool bInRing = false;      // inside the next circle
	};

	inline bool IsDone(Step S, const Deeds& D)
	{
		switch (S)
		{
		case Step::GoInside: case Step::Cover: return D.bInside;
		case Step::Climb: return D.bInside && D.Level > 0;
		case Step::Take: return D.Taken > 0;
		case Step::Talk: return D.Talked > 0;
		case Step::Shop: return D.Shopped > 0;
		case Step::Bag: return D.Packed > 0;
		case Step::Dress: return D.Dressed > 0;
		case Step::Photo: return D.Photos > 0;
		case Step::Aim: return D.Aimed > AimSeconds || D.Fired > 0;
		case Step::Fire: return D.Fired >= Shots;
		case Step::Reload: return D.Reloads > 0;
		case Step::Change: return D.Changes > 0;
		case Step::Light: return D.Torch > TorchSeconds;
		case Step::Away: return D.Ran > RunMeters;
		case Step::Noise: return D.Fired > 0;
		case Step::Beat: case Step::Rest: case Step::Win: return D.Beaten > 0;
		case Step::Arm: return D.bArmed;
		case Step::Ring: return D.bInRing;
		default: return false;
		}
	}

	/** The machines at the gate do nothing until the player has learned to shoot. */
	constexpr bool IsPractice(Chapter C, Step S) { return C == Chapter::Weapons && S < Step::Beat; }

	// ---- which parts there are, and which begin by themselves -----------------------------------------------------------------

	/** Can this part be played in this mode? */
	constexpr bool Fits(Chapter C, Mode M)
	{
		return C == Chapter::Heist ? M != Mode::Royale : C == Chapter::City ? M == Mode::Heist || M == Mode::Explorer
			: C == Chapter::Weapons ? M == Mode::Heist : C == Chapter::Zombies ? M == Mode::Zombies : C == Chapter::Royale && M == Mode::Royale;
	}
	/** Explorer mode has no weapons, no zombies and no matches. */
	constexpr bool IsOffered(Chapter C, bool bExplorer) { return !bExplorer || C == Chapter::Heist || C == Chapter::City; }
	/** The mode to begin this part with, from the title. */
	constexpr Mode ModeFor(Chapter C, Mode Now) { return Fits(C, Now) ? Now : C == Chapter::Zombies ? Mode::Zombies : C == Chapter::Royale ? Mode::Royale : Mode::Heist; }

	/** What is remembered: a bit for every finished part, and eight places further one for every part that was skipped. */
	constexpr int Skipped = 8, Everything = (1 << Chapters) - 1;
	constexpr bool IsFinished(int Memory, Chapter C) { return (Memory >> static_cast<int>(C) & 1) != 0; }
	constexpr bool IsSettled(int Memory, Chapter C) { return IsFinished(Memory, C) || (Memory >> (static_cast<int>(C) + Skipped) & 1) != 0; }
	constexpr int Finish(int Memory, Chapter C) { return Memory | 1 << static_cast<int>(C); }
	constexpr int Skip(int Memory, Chapter C) { return IsFinished(Memory, C) ? Memory : Memory | 1 << (static_cast<int>(C) + Skipped); }
	/** What a file may hold, whatever stands in it. */
	constexpr int Checked(int Memory) { return Memory & (Everything | Everything << Skipped); }

	/** The part that begins by itself: the first one for this mode that is not settled. The weapons only when they are chosen, because they need the gate. Count = none. */
	inline Chapter Next(int Memory, Mode M)
	{
		for (int K = 0; K < Chapters; ++K)
		{
			const Chapter C = static_cast<Chapter>(K);
			if (C != Chapter::Weapons && Fits(C, M) && !IsSettled(Memory, C))
			{
				return C;
			}
		}
		return Chapter::Count;
	}
}
