#pragma once

// The story campaign THE SEVENTH FLOOR: five acts, one for each difficulty from Beginner to Master, with five scenes each, so that the
// 25 scenes are the 25 levels. Every act begins in the same room on the seventh floor of a house in another city and ends in a vault.
// Pure C++ rules without engine types; the offline tests compile this file directly and the browser edition has the same in tale.mjs.
//
// The story in short: the night before the game begins, Ember's mother Rosa was about to fall asleep for good at eight past seven.
// Ember and Wick stopped the clock at seven past seven, put the minute into a room that stands in eleven cities at once, and left a
// copy of Ember in the maze to guard it. The machines steal the hours of the city to feed that minute. Then Ember asked Wick to make
// them forget all of it, and Wick keeps his word until Ember finds out. The campaign goes back to that room, one hour at a time.
// After the last vault everybody comes home: to Rosa's table, or to the roof if she was asked to come along.

#include "TTErrandLogic.h"
#include "TTStoryLogic.h"
#include "TTTalkLogic.h"

namespace TTTale
{
	using TTErrand::Place;
	using TTLogic::Vec2;
	using TTTalk::Person;

	constexpr const char* CampaignName = "THE SEVENTH FLOOR";
	constexpr int Acts = 5, Scenes = 5;
	static_assert(Acts * Scenes == TTStory::LevelCount, "every level is a scene");
	constexpr int Seventh = 6, Sixth = 5; // floors are counted from 0

	enum class Goal : unsigned char
	{
		Take,  // Count things at their places
		Beat,  // everybody of the crew
		Hold,  // stay in the house until the time is over; they keep coming
		Leave, // out of the house
		Talk,  // go to somebody
		Vault  // the maze of this act
	};
	enum class Where : unsigned char
	{
		Room,      // the seventh floor
		House,     // on several floors of the same house
		Roof,      // of the same house
		Other,     // a floor of another house
		OtherRoof,
		Town       // each thing in another house
	};

	/**
	 * Seconds: Hold = how long; otherwise 1 = against the clock, 0 = all the time in the world. Crew: a letter for each machine, see TypeOf;
	 * where nobody has to be beaten they come to stop the player.
	 * Plain: the task for explorers, who meet no machines. Who: whom the player talks to, after the rest is done.
	 */
	struct Scene
	{
		const char* Title;
		const char* Task;
		const char* Plain;
		Goal What;
		Where At;
		int Count;
		double Seconds;
		const char* Crew;
		Person Who = Person::None;
	};
	struct Act
	{
		const char* Name;
		const char* About;
		int Map;
		Scene All[Scenes];
	};

	inline const Act& ActOf(int A)
	{
		static const Act All[Acts] = {
			{"SEVEN PAST SEVEN", "You wake up on a seventh floor. The clocks have stopped, and an hour of your life is gone.", 0, {
				{"WAKE UP", "FIND YOUR TORCH ON THIS FLOOR", "", Goal::Take, Where::Room, 1, 0.0, ""},
				{"FOOTSTEPS", "STOP THE MACHINES THAT COME UP", "FIND THE NOTE IN THIS BUILDING", Goal::Beat, Where::House, 1, 0.0, "TT", Person::Rosa1},
				{"SEVEN FLOORS DOWN", "GET OUT OF THE BUILDING", "", Goal::Leave, Where::House, 1, 0.0, "T"},
				{"THE PORTER'S BOOK", "ASK THE NIGHT PORTER WHO CAME AND WENT", "", Goal::Talk, Where::Other, 1, 0.0, "", Person::Sam},
				{"THE FIRST HOUR", "BRING THE COIN OUT OF THE VAULT MAZE", "", Goal::Vault, Where::Town, 1, 0.0, ""}}},
			{"THE SAME ROOM", "The same desk, the same crack in the wall. But outside the window there are canals.", 5, {
				{"AGAIN", "HOLD THE BUILDING", "FIND THE KEY CARD WITH YOUR NAME", Goal::Hold, Where::House, 1, 60.0, "TKT"},
				{"A VOICE ON THE ROOF", "SWITCH OFF THE SENDER ON THE ROOF", "", Goal::Take, Where::Roof, 1, 0.0, "TS"},
				{"ACROSS THE WATER", "CLEAR THE ROOF OF THE OTHER HOUSE", "FIND THE LANTERN ON THE OTHER ROOF", Goal::Beat, Where::OtherRoof, 1, 0.0, "RTN", Person::Ida},
				{"BEFORE THE BELL", "REACH THE BELL RINGER IN TIME", "", Goal::Talk, Where::Other, 1, 1.0, "", Person::Joris},
				{"TWO KEYS", "BRING THE COIN OUT OF THE VAULT MAZE", "", Goal::Vault, Where::Town, 1, 0.0, ""}}},
			{"COLD TRAIL", "Snow on the window sill, and pages on the floor. The handwriting is yours.", 1, {
				{"THREE PAGES", "FIND THE THREE PAGES IN THIS BUILDING", "", Goal::Take, Where::House, 3, 0.0, "TKT"},
				{"SHIELDS ON THE STAIRS", "STOP THE CREW THAT COMES UP", "FIND THE CUP OF TEA ON THE WAY DOWN", Goal::Beat, Where::House, 1, 0.0, "HTMST", Person::Rosa2},
				{"THE HOUSE STOPS", "GET OUT BEFORE THE HOUSE STOPS", "", Goal::Leave, Where::House, 1, 1.0, "KK"},
				{"THE TELESCOPE", "HOLD THE HOUSE WITH THE TELESCOPE", "FIND THE STAR MAP ON THE OTHER ROOF", Goal::Hold, Where::OtherRoof, 1, 75.0, "TKRTS", Person::Lind},
				{"THE CLOSING GATE", "BRING THE COIN OUT OF THE VAULT MAZE", "", Goal::Vault, Where::Town, 1, 0.0, ""}}},
			{"HOUSE OF GLASS", "Night and rain. This time they are in the house before you open your eyes.", 2, {
				{"THEY ARE HERE", "STOP THE MACHINES IN THIS BUILDING", "FIND THE PHOTO IN THIS BUILDING", Goal::Beat, Where::House, 1, 0.0, "KTRKT"},
				{"THREE FUSES", "PULL THE THREE FUSES IN TIME", "", Goal::Take, Where::House, 3, 1.0, "TRK"},
				{"RAIN OF FIRE", "CLEAR THE ROOF OF THE OTHER HOUSE", "FIND THE LIGHT IN THE RAIN", Goal::Beat, Where::OtherRoof, 1, 0.0, "GRTNG", Person::Coat},
				{"THE ARCHITECT", "ASK FOR THE PLANS OF THE SEVENTH FLOOR", "", Goal::Talk, Where::Other, 1, 0.0, "", Person::Vera},
				{"THE BROKEN COIN", "BRING THE COIN OUT OF THE VAULT MAZE", "", Goal::Vault, Where::Town, 1, 0.0, ""}}},
			{"EIGHT PAST SEVEN", "Ash falls past the window. One more minute, and somebody does not want it to begin.", 10, {
				{"THE LAST ROOM", "HOLD THE BUILDING", "FIND THE CLOCK THAT STILL RUNS", Goal::Hold, Where::House, 1, 90.0, "TRKHTS"},
				{"MY OWN GUARDS", "STOP THE GUARDS THAT COME UP", "FIND THE LETTER TO ROSA", Goal::Beat, Where::House, 1, 0.0, "HMRKTB", Person::Rosa3},
				{"THREE HANDS", "BRING BACK THE THREE HANDS OF THE CLOCK", "", Goal::Take, Where::Town, 3, 0.0, "SKRHTS"},
				{"THE LAST ROOF", "CLEAR THE LAST ROOF", "FIND THE LAST LIGHT ON THE LAST ROOF", Goal::Beat, Where::OtherRoof, 1, 0.0, "BNGMR", Person::Elder},
				{"THE LAST HOUR", "BRING THE COIN OUT OF THE VAULT MAZE", "", Goal::Vault, Where::Town, 1, 0.0, "", Person::Rosa4}}}};
		return All[std::max(0, std::min(Acts - 1, A))];
	}
	/** For the title of an act. */
	inline const char* NumeralOf(int A) { static const char* All[Acts] = {"I", "II", "III", "IV", "V"}; return All[std::max(0, std::min(Acts - 1, A))]; }
	inline const Scene& SceneOf(int A, int S) { return ActOf(A).All[std::max(0, std::min(Scenes - 1, S))]; }
	/** Explorers look for something where the others fight. */
	inline Goal GoalFor(const Scene& S, bool bExplorer) { return bExplorer && (S.What == Goal::Beat || S.What == Goal::Hold) ? Goal::Take : S.What; }
	inline const char* TaskFor(const Scene& S, bool bExplorer) { return bExplorer && *S.Plain ? S.Plain : S.Task; }
	/** What has to be found. */
	enum class Thing : unsigned char { Torch, Page, Lantern, Sender, Fuse, Hand, Card, Cup, Photo, Clock };
	constexpr int ThingKinds = 10;
	inline Thing ThingOf(int A, int S, bool bExplorer)
	{
		const Scene& Now = SceneOf(A, S);
		if (GoalFor(Now, bExplorer) != Now.What)
		{
			if (Now.At == Where::OtherRoof && A != 2) return Thing::Lantern;
			return A == 1 ? Thing::Card : A == 2 && S == 1 ? Thing::Cup : A == 3 ? Thing::Photo : A == 4 && S == 0 ? Thing::Clock : Thing::Page;
		}
		switch (A)
		{
		case 0: return Thing::Torch;
		case 1: return Thing::Sender;
		case 3: return Thing::Fuse;
		case 4: return Thing::Hand;
		default: return Thing::Page;
		}
	}
	/** The machines of a scene are as good as this level says; the maze and the health of the player are those of the last one. */
	constexpr int LevelOf(int A, int S) { return A * Scenes + S; }
	constexpr int LevelOfAct(int A) { return LevelOf(A, Scenes - 1); }

	inline TTWeapons::RobberType TypeOf(char Letter)
	{
		using T = TTWeapons::RobberType;
		switch (Letter)
		{
		case 'S': return T::Shotgunner;
		case 'R': return T::Rifleman;
		case 'K': return T::Rusher;
		case 'B': return T::Boss;
		case 'N': return T::Sniper;
		case 'G': return T::Grenadier;
		case 'H': return T::Shield;
		case 'M': return T::Medic;
		default: return T::Thug;
		}
	}
	/** Who was let go in the fourth act opens a door in the last one: two of the machines are not there. */
	inline std::string CrewOf(int A, int S, unsigned Kept)
	{
		std::string Crew = SceneOf(A, S).Crew;
		if (SceneOf(A, S).Who == Person::Elder && Kept & TTTalk::Twelve) Crew.resize(Crew.size() - 2);
		return Crew;
	}

	/** Who waits in this scene. At the end it depends: whoever asked Rosa to come along finds her on the roof. */
	inline Person WhoIn(int A, int S, unsigned Kept)
	{
		const Person Who = SceneOf(A, S).Who;
		return Who == Person::Rosa4 && Kept & TTTalk::Asked ? Person::Rosa5 : Who;
	}
	/** Who else comes to her at the end: the old guard, and the machine in the coat if it was free to go home. */
	inline std::vector<Person> CompanyOf(unsigned Kept)
	{
		std::vector<Person> Out = {Person::Elder};
		if (Kept & TTTalk::Twelve) Out.push_back(Person::Coat);
		return Out;
	}
	/** The crew of the vault in this act. In the last one the old guard is on the side of the player: others stand at the coin. */
	inline std::vector<TTWeapons::RobberType> VaultCrewOf(int A, std::vector<TTWeapons::RobberType> Crew)
	{
		if (A == Acts - 1) std::replace(Crew.begin(), Crew.end(), TTWeapons::RobberType::Boss, TTWeapons::RobberType::Shield);
		return Crew;
	}
	/** And holds the gate open: so much longer. */
	constexpr double GateHeld(int A) { return A == Acts - 1 ? 1.5 : 1.0; }
	/** What is said in every vault, but not in this act, because the player knows better by then. */
	constexpr bool IsUnsaid(TTStory::Moment M, int A)
	{
		using E = TTStory::Moment;
		return A == 3 ? M == E::Enter || M == E::Secured : A == Acts - 1 && (M == E::Guard || M == E::GuardDown);
	}

	// ------------------------------------------------------------------------------------------------------------------------------
	// Where it happens. The same houses every time and in both editions: the plan of a city never changes.
	// ------------------------------------------------------------------------------------------------------------------------------

	/** The house with the room: high enough, with stairs that one can walk, and some way from the vault. -1 = this map has none. */
	inline int HomeIn(const std::vector<TTHouse::House>& All, const Vec2& Gate)
	{
		int Best = -1;
		double Least = 1e12;
		for (int K = 0; K < static_cast<int>(All.size()); ++K)
		{
			const TTHouse::Kind Is = TTHouse::KindOf(All[K]);
			if (All[K].Floors < Seventh + 2 || Is == TTHouse::Kind::Hospital || Is == TTHouse::Kind::Station) continue;
			// A lower one before one that goes up for ever.
			const double Far = std::fabs((All[K].At - Gate).Length() - 17000.0) + 600.0 * (All[K].Floors - Seventh - 2);
			if (Far < Least) { Least = Far; Best = K; }
		}
		return Best;
	}
	inline std::vector<Vec2> SpotsAt(const TTHouse::House& H, int Level) { return TTHouse::SpotsOf(H, TTHouse::Furniture(H, Level), Level); }
	inline Place On(const std::vector<TTHouse::House>& All, int House, int Level, int Which)
	{
		const std::vector<Vec2> Spots = SpotsAt(All[House], Level);
		return {House, Level, Spots.empty() ? All[House].At : Spots[static_cast<size_t>(Which) % Spots.size()]};
	}
	/** Where the player wakes up. */
	inline Place RoomIn(const std::vector<TTHouse::House>& All, int Home) { return On(All, Home, Seventh, 0); }
	/** Another house near the first one, with a floor (or the roof) to go to. Later acts climb higher. */
	inline Place OtherIn(const std::vector<TTHouse::House>& All, int Home, int A, int S, bool bRoof, const std::vector<int>& Not = {})
	{
		const uint32_t Dice = static_cast<uint32_t>(7919 * (A + 1) + 104729 * (S + 1));
		std::vector<int> Without = Not;
		Without.push_back(Home);
		if (!bRoof)
		{
			const Place P = TTErrand::PlaceIn(All, All[Home].At, 5000.0, 13000.0, 1 + A / 2, 3 + A, Dice, Without);
			return P.House >= 0 ? P : TTErrand::PlaceIn(All, All[Home].At, 0.0, 1.0e9, 1, 3 + A, Dice, Without);
		}
		int Best = -1;
		double Least = 1e12;
		for (int K = 0; K < static_cast<int>(All.size()); ++K)
		{
			if (std::find(Without.begin(), Without.end(), K) != Without.end() || All[K].Floors < 3 || SpotsAt(All[K], All[K].Floors).empty()) continue;
			const double Far = std::fabs((All[K].At - All[Home].At).Length() - 9000.0) + 1500.0 * std::abs(All[K].Floors - (4 + A / 2));
			if (Far < Least) { Least = Far; Best = K; }
		}
		return Best < 0 ? Place{} : On(All, Best, All[Best].Floors, 0);
	}

	/** What the player has to go to: the things to take, or where the crew comes to. */
	inline std::vector<Place> PlacesFor(const std::vector<TTHouse::House>& All, int Home, int A, int S, bool bExplorer = false)
	{
		const Scene& Now = SceneOf(A, S);
		std::vector<Place> Out;
		if (Home < 0 || Now.What == Goal::Vault || Now.What == Goal::Leave) return Out;
		const Goal What = GoalFor(Now, bExplorer);
		switch (Now.At)
		{
		case Where::Room: Out.push_back(On(All, Home, Seventh, 1)); break;
		case Where::House:
			// From the top down: one floor apart in the first acts, two in the later ones.
			if (What == Goal::Take) for (int K = 0; K < Now.Count; ++K) Out.push_back(On(All, Home, std::max(1, Seventh - (Now.Count == 1 ? 2 : 0) - K * (A >= 3 ? 2 : 1)), 1 + K));
			else Out.push_back(RoomIn(All, Home));
			break;
		case Where::Roof: Out.push_back(On(All, Home, All[Home].Floors, 0)); break;
		case Where::Other:
		case Where::OtherRoof: Out.push_back(OtherIn(All, Home, A, S, Now.At == Where::OtherRoof)); break;
		case Where::Town:
			{
				std::vector<int> Had;
				for (int K = 0; K < Now.Count; ++K)
				{
					Out.push_back(OtherIn(All, Home, A, S + K, false, Had));
					Had.push_back(Out.back().House);
				}
			}
			break;
		}
		return Out;
	}
	/** Where whoever the scene is about waits. Rosa lives below the room, the others are where the rest of the scene is. */
	inline Place PersonIn(const std::vector<TTHouse::House>& All, int Home, int A, int S, unsigned Kept = 0)
	{
		const Scene& Now = SceneOf(A, S);
		if (Home < 0 || Now.Who == Person::None) return {};
		if (Now.What == Goal::Vault) return On(All, Home, WhoIn(A, S, Kept) == Person::Rosa5 ? All[Home].Floors : Sixth, 1);
		if (Now.At == Where::House) return On(All, Home, Sixth, 1);
		if (Now.At == Where::OtherRoof) { const Place P = OtherIn(All, Home, A, S, true); return On(All, P.House, P.Level, 1); }
		return OtherIn(All, Home, A, S, false);
	}

	/** Where the others stand at the end: a step away from her, wherever the floor is free. */
	inline Place BesideIn(const std::vector<TTHouse::House>& All, int Home, unsigned Kept, int K)
	{
		const Place Her = PersonIn(All, Home, Acts - 1, Scenes - 1, Kept);
		if (Her.House < 0) return {};
		const TTHouse::Room Floor(All[Home], Her.Level);
		static const Vec2 Ways[8] = {{1, 0}, {-.7, .7}, {0, -1}, {.7, .7}, {-1, 0}, {.7, -.7}, {0, 1}, {-.7, -.7}}; // the first ones not side by side
		for (const Vec2& W : Ways)
		{
			const Vec2 P(Her.At.X + W.X * 135.0, Her.At.Y + W.Y * 135.0);
			if (Floor.Free(P) && K-- == 0) return {Home, Her.Level, P};
		}
		return {};
	}

	/** The time for a scene that has a clock: what somebody needs who runs, and less to spare in every act. */
	inline double SecondsFor(int A, int S, const Place& From, const std::vector<Place>& To, bool bExplorer = false)
	{
		const Scene& Now = SceneOf(A, S);
		if (Now.Seconds <= 0.0 || GoalFor(Now, bExplorer) != Now.What) return 0.0;
		if (Now.What == Goal::Hold) return Now.Seconds;
		double Way = Now.What == Goal::Leave ? TTErrand::Travel(From, {-1, 0, From.At}) + 8.0 : 0.0;
		Place At = From;
		for (const Place& P : To) { Way += TTErrand::Travel(At, P); At = P; }
		return 25.0 + (1.9 - 0.12 * A) * Way;
	}

	// ------------------------------------------------------------------------------------------------------------------------------
	// How a scene goes.
	// ------------------------------------------------------------------------------------------------------------------------------

	/** So many machines at once, and seconds from one to the next. */
	constexpr int Together(int A) { return 2 + (A + 1) / 2; }
	constexpr double SendGap(int A) { return 7.0 - 0.8 * A; }
	/** From one scene to the next. */
	constexpr double Pause = 4.0;

	/** Meet: the rest is done, now somebody wants to talk. Half: half of it is done, somebody has something to say about it. */
	enum class Event : unsigned char { None, Send, Meet, Done, Failed, Half };
	struct Run
	{
		int A = 0, S = 0;
		bool bExplorer = false;
		std::string Crew;
		int Got = 0, Sent = 0;
		double Left = 0.0, Next = 0.0;
		// For the star: seconds until the task was done, the share of the health that was lost, shots, and how often time went back.
		double Took = 0.0, Hurt = 0.0, All = 0.0;
		int Shots = 0, Falls = 0;
		bool bHalf = false;
		bool bMeets = false; // now it is about the person
		bool bHeard = false; // the conversation has begun: no clock any more
		bool bOver = true;

		const Scene& Now() const { return SceneOf(A, S); }
		Goal What() const { return bMeets ? Goal::Talk : GoalFor(Now(), bExplorer); }
		int CrewSize() const { return static_cast<int>(Crew.size()); }
		/** Who comes next. A house that has to be held gets them again and again. */
		TTWeapons::RobberType NextType() const { return Crew.empty() ? TTWeapons::RobberType::Thug : TypeOf(Crew[static_cast<size_t>(Sent) % Crew.size()]); }
		void Begin(int InA, int InS, bool bPlain, double Seconds, unsigned Kept)
		{
			A = InA; S = InS; bExplorer = bPlain; Crew = bPlain ? std::string() : CrewOf(A, S, Kept); Got = Sent = Shots = 0; Left = All = Seconds; Next = 1.5; bHeard = bOver = bHalf = false;
			Took = Hurt = 0.0;
			bMeets = Now().What == Goal::Talk;
		}
		/** The task is done: now it is about the person, if somebody waits. The vault says this from outside. */
		Event Reach()
		{
			if (Now().Who == Person::None) return End(Event::Done);
			bMeets = true;
			Left = 0.0;
			return Event::Meet;
		}
		/** The conversation has begun, or is finished. */
		void Hear() { bHeard = true; }
		Event Heard() { return bMeets && !bOver ? End(Event::Done) : Event::None; }
		/** One step. Alive: the machines that stand; bInside: the player is in the house of the scene. */
		Event Update(double Dt, int Alive, bool bInside)
		{
			if (bOver) return Event::None;
			const Goal G = What();
			Next -= Dt;
			Took += bMeets && Now().What != Goal::Talk ? 0.0 : Dt;
			if (G == Goal::Hold) { if (bInside) Left -= Dt; }
			else if (!bHeard && Left > 0.0 && (Left -= Dt) <= 0.0) return End(Event::Failed);
			if ((G == Goal::Take && Got >= Now().Count) || (G == Goal::Leave && !bInside) || (G == Goal::Hold && Left <= 0.0)
				|| (G == Goal::Beat && Sent >= CrewSize() && Alive <= 0))
			{
				return Reach();
			}
			if (!bHalf && (G == Goal::Take && Now().Count > 1 ? Got * 2 >= Now().Count : G == Goal::Beat ? Sent * 2 > CrewSize() : G == Goal::Hold ? Left < All * 0.5 : !(bMeets && Now().What != Goal::Talk) && Took > 14.0))
			{
				bHalf = true;
				return Event::Half;
			}
			const bool bMore = G == Goal::Hold ? bInside && Left > 6.0 : (G == Goal::Beat || (bInside && (G == Goal::Take || G == Goal::Leave))) && Sent < CrewSize();
			if (bMore && Alive < Together(A) && Next <= 0.0) { ++Sent; Next = SendGap(A); return Event::Send; }
			return Event::None;
		}
		Event End(Event E) { bOver = true; return E; }
	};

	// ------------------------------------------------------------------------------------------------------------------------------
	// How far the player is. For the saved game: the scene that comes next, 0 to 24, and a bit for every act that is done.
	// ------------------------------------------------------------------------------------------------------------------------------

	constexpr int Last = Acts * Scenes;
	constexpr int CheckedScene(int N) { return N >= 0 && N < Last ? N : 0; }
	constexpr int CheckedDone(int Bits) { return Bits & ((1 << Acts) - 1); }
	// ------------------------------------------------------------------------------------------------------------------------------
	// Stars: one more thing in every scene, for those who want it.
	// ------------------------------------------------------------------------------------------------------------------------------

	enum class Extra : unsigned char
	{
		Whole,  // hardly hurt
		Quick,
		Quiet,  // without a shot
		Steady  // without going down
	};
	/** Explorers do not fight: they are quick. In a vault Quick is the time for the rank S. */
	inline Extra ExtraOf(int A, int S, bool bExplorer = false)
	{
		using E = Extra;
		constexpr E All[Acts][Scenes] = {
			{E::Quick, E::Whole, E::Quiet, E::Quick, E::Steady},
			{E::Whole, E::Quiet, E::Whole, E::Quick, E::Quick},
			{E::Quick, E::Whole, E::Quiet, E::Whole, E::Steady},
			{E::Quick, E::Whole, E::Whole, E::Quiet, E::Quick},
			{E::Whole, E::Quick, E::Whole, E::Steady, E::Steady}};
		const E Is = All[A][S];
		return bExplorer && Is != E::Steady ? E::Quick : Is;
	}
	constexpr double MostHurt = 1.0 / 3.0;
	/** The time for Quick: for the way, or for the crew. */
	inline double ParFor(int A, int S, const Place& From, const std::vector<Place>& To, bool bExplorer = false)
	{
		const Scene& Now = SceneOf(A, S);
		const Goal What = GoalFor(Now, bExplorer);
		if (What == Goal::Beat) return 20.0 + 11.0 * static_cast<double>(std::string(Now.Crew).size());
		if (What == Goal::Hold) return Now.Seconds + 1.0;
		double Way = What == Goal::Leave ? TTErrand::Travel(From, {-1, 0, From.At}) + 8.0 : 0.0;
		Place At = From;
		for (const Place& P : To) { Way += TTErrand::Travel(At, P); At = P; }
		return std::max(30.0, std::floor(18.0 + 1.35 * Way));
	}
	inline bool Earned(Extra Is, const Run& R, double Par)
	{
		return Is == Extra::Whole ? R.Hurt < MostHurt : Is == Extra::Quick ? R.Took <= Par : Is == Extra::Quiet ? R.Shots == 0 : R.Falls == 0;
	}
	inline std::string TextOf(Extra Is, double Par)
	{
		return Is == Extra::Whole ? "LOSE LESS THAN A THIRD OF YOUR HEALTH" : Is == Extra::Quick ? "WITHIN " + std::to_string(static_cast<int>(Par)) + " SECONDS"
			: Is == Extra::Quiet ? "WITHOUT FIRING A SHOT" : "WITHOUT GOING DOWN";
	}

	// ------------------------------------------------------------------------------------------------------------------------------
	// Rosa's tapes: two in every act, somewhere in the house with the room. She has recorded them for Ember, in the years before.
	// ------------------------------------------------------------------------------------------------------------------------------

	constexpr int Tapes = 10, TapesInAct = 2;
	struct Tape { const char* Title; const char* Id; const char* Text; };
	inline const Tape& TapeOf(int N)
	{
		static const Tape All[Tapes] = {
			{"THE CLOCK THAT WAS NOT BROKEN", "TaleTape1", "Tape one. You keep asking how I met your father. He came to repair my clock. He came back every week. The clock was never broken."},
			{"WHERE THE MINUTES LIVE", "TaleTape2", "Tape two. You are six, and you have taken the kitchen clock apart. You wanted to see where the minutes live."},
			{"A GOOD DAY", "TaleTape3", "Tape three. Today you asked if we could keep a day, because it was a good one. I said no. You looked at me as if somebody should repair that."},
			{"OIL ON YOUR NOSE", "TaleTape4", "Tape four. A clockmaker called Wick has given you work. You came home with oil on your nose. I have never seen you so happy."},
			{"THE DOCTOR", "TaleTape5", "Tape five. The doctor says that I will sleep more and more. Do not tell my child that I know. I have bought good tea for the evenings."},
			{"ONLY THE VIEW", "TaleTape6", "Tape six. You carried me up to the seventh floor, to see the city. Only the view, you said. You are a bad liar, child. You have that from me."},
			{"THE DRAWINGS", "TaleTape7", "Tape seven. I have seen your drawings. A room without time. It is a beautiful room. But who is going to water the flowers in it?"},
			{"IN CASE I FORGET", "TaleTape8", "Tape eight. If you hear this, I have forgotten it. So I say it now, while I know it: you never did anything wrong. You were only late for bed."},
			{"EIGHT PAST SEVEN", "TaleTape9", "Tape nine. One day it has to get eight past seven. When you are ready, and not before. I can wait. I am very good at waiting."},
			{"THE SECOND SHELF", "TaleTape10", "Tape ten, the last one. The tea is on the second shelf. The song goes up at the end, not down. And tie your laces."}};
		return All[std::max(0, std::min(Tapes - 1, N))];
	}
	/** Before the truth is told (the scene TruthTold) nobody knows whose voice it is. */
	constexpr int TruthTold = 18;
	constexpr const char* TapeVoice(bool bKnown) { return bKnown ? "ROSA" : "A WOMAN ON A TAPE"; }
	constexpr const char* TapesTitle(bool bKnown) { return bKnown ? "ROSA'S TAPES" : "THE TAPES"; }
	/** On one of the floors between, and on the roof or where Rosa is not at home. Never where something else of this act is. */
	inline Place TapeIn(const std::vector<TTHouse::House>& All, int Home, int A, int K)
	{
		if (Home < 0) return {};
		const int Level = K == 0 ? 1 + (A * 2 + 1) % 4 : A % 2 ? Sixth : All[Home].Floors;
		std::vector<Vec2> Not;
		const auto Avoid = [&](const Place& P) { if (P.House == Home && P.Level == Level) Not.push_back(P.At); };
		for (int S = 0; S < Scenes; ++S)
		{
			for (const bool bPlain : {false, true}) for (const Place& P : PlacesFor(All, Home, A, S, bPlain)) Avoid(P);
			for (const unsigned Kept : {0u, TTTalk::Everything}) Avoid(PersonIn(All, Home, A, S, Kept));
		}
		for (int Which = 3; Which < 12; ++Which)
		{
			const Place P = On(All, Home, Level, Which);
			if (std::none_of(Not.begin(), Not.end(), [&P](const Vec2& Q) { return (Q - P.At).Length() < 150.0; })) return P;
		}
		return On(All, Home, Level, 3);
	}
	/** From here on somebody hears that there is something (cm). */
	constexpr double TapeHeard = 1100.0;

	/** What the player said, for the case file. Scene: where it was decided. */
	struct Choice { int Scene; unsigned Bit; const char* Yes; const char* No; };
	constexpr int Choices = 4;
	inline const Choice& ChoiceOf(int N)
	{
		static const Choice All[Choices] = {
			{11, TTTalk::Asked, "You asked Rosa to come with you.", "You promised Rosa to come back."},
			{17, TTTalk::Twelve, "You let the machine in the coat go home.", "You switched off the machine in the coat."},
			{18, TTTalk::Forgave, "You forgave Wick.", "You told Wick that he should have said it."},
			{23, TTTalk::Hour, "You kept one more hour for the three of you.", "You let the clock run at once."}};
		return All[std::max(0, std::min(Choices - 1, N))];
	}
	constexpr int CheckedSeen(int Bits) { return Bits & ((1 << Last) - 1); }
	/** The scenes that somebody has seen who has come as far as this: a bit for each. */
	inline int SeenBy(int Number, int Done)
	{
		int Bits = 0;
		for (int N = 0; N < Last; ++N) if ((Done >> (N / Scenes) & 1) || (N <= Number && N / Scenes == Number / Scenes)) Bits |= 1 << N;
		return Number || Done ? Bits : 0;
	}
	constexpr bool Sees(int Seen, int Number) { return (Seen >> Number & 1) != 0; }
	/** Over and done with: the next one has begun, or the act is finished. */
	constexpr bool IsPast(int Seen, int Done, int Number) { return (Done >> (Number / Scenes) & 1) != 0 || (Number % Scenes < Scenes - 1 && Sees(Seen, Number + 1)); }

	// ------------------------------------------------------------------------------------------------------------------------------
	// The guard of the last roof knows the torch as well: twice time goes back for it, but not all the way.
	// ------------------------------------------------------------------------------------------------------------------------------

	constexpr int LastRoof = 23; // the scene
	constexpr int Rewinds = 2;
	constexpr double RewindGives = 0.15, RewindBack = 3.0; // of its health; seconds
	constexpr double RewindAt(int Had) { return Had == 0 ? 0.62 : 0.3; }
	constexpr bool Rewinds_(int Had, double Health) { return Had < Rewinds && Health > 0.0 && Health < RewindAt(Had); }

	// ------------------------------------------------------------------------------------------------------------------------------
	// The very end: the picture is black, somebody tells how it was, and the clock goes on with the second line.
	// ------------------------------------------------------------------------------------------------------------------------------

	constexpr int TurnsWith = 1;
	constexpr const char* ClockBefore = "7:07";
	constexpr const char* ClockAfter(unsigned Kept) { return Kept & TTTalk::Hour ? "8:08" : "7:08"; }

	/** Dollars for an act. */
	constexpr int PrizeOf(int A) { return 200 + 100 * A; }

	// ------------------------------------------------------------------------------------------------------------------------------
	// What is said over the radio. The vault scenes add to what is said in every vault.
	// ------------------------------------------------------------------------------------------------------------------------------

	enum class When : int { Start, Meet, End, Half };
	/** What happened before, for the beginning of an act. */
	inline std::vector<TTStory::Line> RecapFor(int A)
	{
		switch (A)
		{
		case 1: return {{"Tale20", "WICK", "You woke up on a seventh floor, without an hour of your life. The porter's book says that you went in alone and locked the door."}};
		case 2: return {{"Tale30", "WICK", "Every city has the same room, and a voice like yours keeps it shut. The bell ringer says that you pay the rent. For forty years."}};
		case 3: return {{"Tale40", "WICK", "You wrote that letter yourself: I have locked you in again. The stolen hours go up to the seventh floor. And below it, somebody hums."}};
		case 4: return {{"Tale50", "WICK", "Rosa is your mother. You stopped the clock at seven past seven, so that she would not fall asleep. Then you asked me to make you forget."}};
		default: return {};
		}
	}
	/** Somewhere in the middle of a scene. Those that talk about machines are not for explorers. */
	inline std::vector<TTStory::Line> HalfFor(int A, int S, bool bExplorer = false)
	{
		if (bExplorer && (GoalFor(SceneOf(A, S), true) != SceneOf(A, S).What || (A == 0 && S == 2))) return {};
		switch (LevelOf(A, S))
		{
		case 0: return {{"Tale11m", "WICK", "Try the desks first. You have always left your things on desks."}};
		case 1: return {{"Tale12m", "WICK", "There is another one behind it. They always come in pairs. I never found out why."}};
		case 2: return {{"Tale13m", "WICK", "One of them is still on the stairs. You don't have to win against everything, you know. Go around it."}};
		case 3: return {{"Tale14m", "WICK", "If he asks for your name, give him the real one. He has it in his book already."}};
		case 5: return {{"Tale21m", "WICK", "Half of it is done. Did you notice? They are trying not to hit the furniture."}};
		case 6: return {{"Tale22m", "WICK", "I can hear it now. It sounds like... no. Go on up. You should hear that yourself."}};
		case 7: return {{"Tale23m", "WICK", "Long barrels, bad manners. When you see a red beam, be somewhere else."}};
		case 8: return {{"Tale24m", "WICK", "He can't ring his bell any more. But he still climbs up there every evening, just in case."}};
		case 10: return {{"Tale31m", "WICK", "That makes two. Maybe you should sit down before you read the last one."}};
		case 11: return {{"Tale32m", "WICK", "The one with the tool box! As long as it stands, the others get up again."}};
		case 12: return {{"Tale33m", "WICK", "The clocks above you have stopped. One floor after the other. Don't look back!"}};
		case 13: return {{"Tale34m", "WICK", "Keep your head down. With that telescope they can count the buttons on your jacket."}};
		case 15: return {{"Tale41m", "ELDER", "You wake up earlier every time, little flame. Soon you will not sleep at all. And then what?"}};
		case 16: return {{"Tale42m", "WICK", "One more fuse. Do you smell that? Burnt time. It smells like toast."}};
		case 17: return {{"Tale43m", "WICK", "If one of those lands next to you, run first and think later. I had it the other way round, once."}};
		case 18: return {{"Tale44m", "WICK", "She draws houses that nobody can find. She is very proud of that."}};
		case 20: return {{"Tale51m", "ELDER", "Every one of them is made of her minutes. You are breaking them like cups."}};
		case 21: return {{"Tale52m", "ELDER", "The one that mends the others was my idea. You would have thought of it too. In thirty years."}};
		case 22: return {{"Tale53m", "WICK", "Two hands. The last one is the second hand. That one was always in a hurry."}};
		case 23: return {{"Tale54m", "ELDER", "You still drop your shoulder before you turn. I never got rid of that, either."}};
		default: return {};
		}
	}
	/** When the guard of the last roof goes back in time. */
	inline TTStory::Line RewindLine(int Had) { return Had == 0 ? TTStory::Line{"Tale54r", "ELDER", "No. That did not happen. Once more."} : TTStory::Line{"Tale54s", "ELDER", "Again! I have all the time in the world. It is the only thing I have."}; }
	/** Explorers look for something where the others fight: what it is, and why. */
	inline std::vector<TTStory::Line> LookFor(int A, int S)
	{
		switch (LevelOf(A, S))
		{
		case 1: return {{"TaleLook2", "WICK", "Somebody walked up and down in this house all night. They have left a note, two floors below you. Go and find it."}};
		case 5: return {{"Tale21a", "EMBER", "The same room. The same desk, the same crack in the wall. But there are canals outside."},
			{"TaleLook6", "WICK", "There is a key card with your name on it, somewhere below you. Since when do you have a key to this house?"}};
		case 7: return {{"TaleLook8", "WICK", "There is a lantern on a roof across the water, and it blinks. I think that somebody up there can't get down."}};
		case 11: return {{"TaleLook12", "WICK", "Somebody has put a cup of tea down for you, two floors below. It is still hot. How do I know? It is always hot."}};
		case 13: return {{"TaleLook14", "WICK", "There is an old telescope on a roof nearby, and its star map is gone. Find the map, and we may look through it."}};
		case 15: return {{"TaleLook16", "WICK", "Somebody was in this house before you opened your eyes. They took nothing. They left a photo."}};
		case 17: return {{"TaleLook18", "WICK", "Do you see that light on the roof over there? In all that rain, and it does not go out. Somebody keeps it burning."}};
		case 20: return {{"Tale51a", "ELDER", "Stay in the room. Out there it gets eight past seven, and you know what that means."},
			{"Tale51b", "EMBER", "I know. This time I want to be there."},
			{"TaleLook21", "WICK", "One clock in this house is still running. I can hear it from down here. It ticks like a heart. Find it."}};
		case 21: return {{"TaleLook22", "WICK", "There is a letter to Rosa in this house. You wrote it that night, and you never gave it to her. Maybe now is the time."}};
		case 23: return {{"Tale54a", "ELDER", "Then come up, and tell me to my face that it is over."},
			{"TaleLook24", "WICK", "There is one light left, on the last roof. Somebody old is sitting next to it, and waits for you."}};
		default: return {};
		}
	}
	inline std::vector<TTStory::Line> LinesFor(int A, int S, When At, bool bExplorer = false, unsigned Kept = 0)
	{
		if (At == When::Half) return HalfFor(A, S, bExplorer);
		const Scene& Now = SceneOf(A, S);
		if (bExplorer && GoalFor(Now, true) != Now.What)
		{
			// Nobody shoots there, so nobody talks about it.
			if (At == When::Start) return LookFor(A, S);
			if (At == When::Meet && Now.At == Where::OtherRoof && (A == 2 || A == 3)) return {{"TaleMeet", "WICK", "Do you hear that? Somebody is up there with you. Go and talk to them."}};
			if (At == When::End && Now.Who == Person::None && A != 3) return {{"TaleFound", "EMBER", "Found it. Somebody wanted me to find it."}};
		}
		switch (LevelOf(A, S) * 3 + static_cast<int>(At))
		{
		case 0: return {{"Tale11a", "EMBER", "Where am I? A seventh floor. And the clock on the wall says seven past seven."},
			{"Tale11b", "WICK", "There you are! You were gone for a whole hour, and I can't find that hour anywhere. Look around. The torch must be close."}};
		case 2: return {{"Tale11c", "EMBER", "Still warm. So I lit it myself."}};
		case 3: return {{"Tale12a", "WICK", "Something is coming up the stairs, and it does not breathe. Get behind a desk and let them come to you."}};
		case 4: return {{"Tale12b", "WICK", "Quiet again. That knocking comes from below you. Somebody lives on the sixth floor. Be nice."}};
		case 6: return {{"Tale13a", "WICK", "Now get out of there. Take the stairs. Or a window, if you are in a hurry. I would take the stairs."}};
		case 8: return {{"Tale13b", "EMBER", "Fresh air. I don't remember going in, Wick."}};
		case 9: return {{"Tale14a", "WICK", "The night porter writes down everybody who comes and goes. He lives a few streets away. Ask him."}};
		case 11: return {{"Tale14b", "EMBER", "I locked that door myself, Wick. From the inside."}};
		case 12: return {{"Tale15a", "WICK", "Your lost hour lies in the vault at the north gate. Let's take it back."}};
		case 14: return {{"Tale15b", "ELDER", "One hour back. You have no idea what you are waking up, little flame."}};

		case 15: return {{"Tale21a", "EMBER", "The same room. The same desk, the same crack in the wall. But there are canals outside."},
			{"Tale21b", "WICK", "I don't like it either. They know that you are awake. Hold that house until I find you a way out."}};
		case 17: return {{"Tale21c", "WICK", "They are pulling back. Somebody has called them off. Now why would anybody do that?"}};
		case 18: return {{"Tale22a", "WICK", "There is a sender on the roof above you. It talks to every machine in the city. Switch it off."}};
		case 20: return {{"Tale22b", "EMBER", "It was my own voice, over and over. Do not let them out, it said. Them. Who else is in here?"}};
		case 21: return {{"Tale23a", "WICK", "Sharpshooters, on a roof across the water. And somebody up there who can't get down. Go in from below."}};
		case 22: return {{"Tale23b", "WICK", "All clear. Now look behind the flower pots."}};
		case 24: return {{"Tale24a", "WICK", "The bell ringer knows who rents those rooms, and he is about to leave. Run!"}};
		case 26: return {{"Tale24b", "EMBER", "I paid for it, Wick. Forty years. Did you know that?"},
			{"Tale24c", "WICK", "I... let's talk about the vault, shall we?"}};
		case 27: return {{"Tale25a", "WICK", "Two key cards and one coin. North gate. I'll keep the light on for you."}};
		case 29: return {{"Tale25b", "ELDER", "Two hours. You were always quick. It never helped us."}};

		case 30: return {{"Tale31a", "EMBER", "Snow this time. And somebody has torn up a letter and left it all over the house. That is my handwriting."}};
		case 32: return {{"Tale31b", "EMBER", "It says: I have locked you in again. Forgive me. Do not ask Wick. He gave me his word."},
			{"Tale31c", "WICK", "Ember, I can explain that. But not on the radio. They listen."}};
		case 33: return {{"Tale32a", "WICK", "Shields on the stairs, and one of them mends the others. Get the mender first."}};
		case 34: return {{"Tale32b", "EMBER", "Somebody is humming, one floor down. I know that song."}};
		case 36: return {{"Tale33a", "WICK", "The whole house is about to stop, with everything in it. Be outside before that happens. Go, go!"}};
		case 38: return {{"Tale33b", "EMBER", "The windows went dark, one after the other. Only the sixth floor still has a light."}};
		case 39: return {{"Tale34a", "WICK", "There is an old telescope on a roof nearby. Hold that house, and we will see where they get their orders."}};
		case 40: return {{"Tale34b", "WICK", "They are gone. Now go up and talk to the one who owns the telescope."}};
		case 42: return {{"Tale35a", "WICK", "The gate will close behind you in this one. Know your way back before you take the coin."}};
		case 44: return {{"Tale35b", "ELDER", "Three. Stop here, I beg you. Every hour that you bring home comes out of her cup."}};

		case 45: return {{"Tale41a", "WICK", "Don't move. They are in the house already, and they were waiting for you to wake up."}};
		case 47: return {{"Tale41b", "EMBER", "I am getting better at mornings."}};
		case 48: return {{"Tale42a", "WICK", "Somebody has put three fuses into this house, and they burn time. Pull all of them, from the top down."}};
		case 50: return {{"Tale42b", "EMBER", "Three fuses, all tied with the same knot. Somebody used to tie my laces like that."}};
		case 51: return {{"Tale43a", "WICK", "They have grenades on that roof, and the vault road runs right below. You know what to do."}};
		case 52: return {{"Tale43b", "WICK", "One of them never fired. It is wearing a coat, Ember. Why is it wearing a coat?"}};
		case 53: return {{"Tale43c", "EMBER", "Wick. Who lives on the sixth floor?"},
			{"Tale43d", "WICK", "I gave you my word that I would never tell you. Go and see the architect. She never promised anything."}};
		case 54: return {{"Tale44a", "WICK", "She still has her office. Ask for the plans of the seventh floor. And Ember? I'm sorry."}};
		case 56:
			{
				// The first words after the truth, and who "them" was (2.2).
				std::vector<TTStory::Line> Out;
				if (Kept & TTTalk::Forgave) Out.push_back({"Tale44b", "WICK", "Thank you. You don't know how loud a clock tower gets when nobody forgives you."});
				else Out.push_back({"Tale44c", "WICK", "You are right. I counted the hours that it cost, and I kept quiet. That one is on me."});
				Out.push_back({"Tale44d", "EMBER", "Do not let them out. That was her, and me. I locked the two of us in, Wick, and I called it saving her."});
				return Out;
			}
		case 57: return {{"Tale45c", "WICK", "Nobody down here has been born since seven past seven, and nobody could say goodbye. The whole city waits for that cup of tea."},
			{"Tale45a", "WICK", "Four hours, and then one more. This one is broken into three pieces. Bring me all of them."}};
		case 59: return {{"Tale45b", "ELDER", "Now you know it. I never kept you in, little flame. I kept eight past seven out."}};

		case 60: return {{"Tale51a", "ELDER", "Stay in the room. Out there it gets eight past seven, and you know what that means."},
			{"Tale51b", "EMBER", "I know. This time I want to be there."}};
		case 62: return {{"Tale51c", "WICK", "They are gone, and you are still standing. And the clock in that room has moved. By one second."}};
		case 63: return {{"Tale52a", "ELDER", "I am sending my own guards. They know how you fight. I taught them."}};
		case 64: return {{"Tale52b", "EMBER", "There is a light on the sixth floor. I'm going down, Wick."}};
		case 65: return {{"Tale52c", "WICK", "Take all the time you need. For once I mean that."}};
		case 66: return {{"Tale53a", "WICK", "The clock in that room has no hands. That is why it never gets later. They are hidden in the city, all three."}};
		case 68: return {{"Tale53b", "WICK", "Hour, minute, second. Do you hear that? It is ticking."}};
		case 69: return Kept & TTTalk::Twelve ? std::vector<TTStory::Line>{{"Tale54a", "ELDER", "Then come up, and tell me to my face that it is over."},
				{"Tale54b", "WICK", "The roof door is open, and two of the guards are missing. Somebody in a coat sends you greetings."}}
			: std::vector<TTStory::Line>{{"Tale54a", "ELDER", "Then come up, and tell me to my face that it is over."}};
		case 70: return {{"Tale54c", "EMBER", "No more guards. Only you and me now."}};
		case 71: return {{"Tale54d", "EMBER", "We are coming home, Wick. Both of us."}};
		case 72: return {{"Tale55a", "WICK", "One vault, one hour, one gate that closes. After that it is eight past seven."},
			{"Tale55k", "ELDER", "I know that gate. I have closed it on you for forty years. Today I will hold it open. Run, little flame."}};
		case 73: return {{"Tale55l", "WICK", "It is seven past seven up there, one last time. Go to her. I will keep off the radio for once."}};
		case 74:
			{
				// How it ends. The choice on the last roof, and what the player said about Wick.
				std::vector<TTStory::Line> Out;
				if (Kept & TTTalk::Hour)
				{
					Out.push_back({"Tale55b", "EMBER", "We had an hour, the whole of it. She showed me how to make the tea. Then she finished her cup, and fell asleep."});
					Out.push_back({"Tale55c", "ELDER", "Eight past eight. Eight past eight! I never got this far."});
					Out.push_back({"Tale55d", "WICK", "The city clock is one hour late, and I am not going to repair it. Let them wonder."});
				}
				else
				{
					Out.push_back({"Tale55e", "EMBER", "She finished her tea. She held one of my hands, and one of iron. And then it got eight past seven."});
					Out.push_back({"Tale55f", "ELDER", "Look at that. A new minute. I had forgotten how they look."});
					Out.push_back({"Tale55g", "WICK", "All the clocks are running. Every single one."});
				}
				if (Kept & TTTalk::Forgave) Out.push_back({"Tale55h", "WICK", "Come up to the tower, both of you. I have put the kettle on."});
				else Out.push_back({"Tale55i", "WICK", "Come up to the tower. I will tell you all of it, from the start. It is time."});
				Out.push_back({"Tale55j", "EMBER", "I will be late. I promised it to her."});
				return Out;
			}
		default: return {};
		}
	}
} // namespace TTTale
