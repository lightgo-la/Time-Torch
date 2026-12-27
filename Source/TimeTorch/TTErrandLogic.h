#pragma once

// Rules of the side jobs, without the engine: somebody in the street needs help, and whoever says yes has some time for it.
// A parcel, two pictures, a hidden transmitter, a machine in disguise, clock bombs and a lost song. All of them use the world as it is:
// every floor of the houses, the photo mode, the people, and the Time Torch, because every clock here counts world time.
// Tests/Offline and Tests/Web check them; site/play/errands.mjs is the port. Centimetres and seconds.

#include "TTFolkLogic.h"
#include "TTQuestLogic.h"

#include <cstdint>
#include <vector>

namespace TTErrand
{
	using TTLogic::Vec2;

	enum class Kind : uint8_t { Parcel, Photo, Signal, Disguise, Bombs, Score };
	constexpr int Kinds = 6;

	/** Everything that is said and shown about a job. The recordings are <Voice>Ask, <Voice>Ty and <Voice>No. */
	struct Words
	{
		const char* Voice;
		const char* Name;
		const char* Question;
		TTFolk::Role Giver;
		bool bWoman;
		int Pay;
		const char* Ask;
		const char* Ty;
		const char* No;
	};
	inline const Words& WordsOf(Kind K)
	{
		using R = TTFolk::Role;
		static const Words All[Kinds] = {
			{"E_Parcel", "URGENT DELIVERY", "Carry the parcel up in time?", R::Courier, true, 110,
			 "You look fast. My bike is broken, and this parcel is late. House and floor are on the label. Can you run it up?",
			 "Delivered? You are a lifesaver. Here, the whole fee is yours.", "Too late. They sent it back. Well, we tried."},
			{"E_Photo", "TWO PICTURES", "Take two pictures?", R::Tourist, false, 110,
			 "My camera is full, and my sister will not believe me. Could you take two pictures for me?",
			 "Oh, these are wonderful. She will be so jealous. Thank you!", "My bus is leaving. Never mind, I will describe it to her."},
			{"E_Signal", "HIDDEN TRANSMITTER", "Find the transmitter?", R::Worker, true, 130,
			 "My radio howls like a wolf. Somebody hid a transmitter in one of these houses. Just follow the beeping. Can you find it?",
			 "Silence. Beautiful silence. Here, this is for you.", "It stopped, and now it howls somewhere else. Thanks for trying."},
			{"E_Disguise", "MACHINE IN DISGUISE", "Find the machine?", R::Elder, true, 160,
			 "That was no person, dear. It smiled, but it ticked. A machine, dressed like one of us. Three people saw it. Will you ask them?",
			 "I knew it. My eyes are old, but my ears are not. Thank you, dear.", "It is gone. It will change its clothes now, and we start again."},
			{"E_Bombs", "CLOCK BOMBS", "Stop the clock bombs?", R::Office, false, 170,
			 "Do you hear the ticking? Clock bombs, four of them. When one goes off, the whole street stands still. Can you stop them?",
			 "The ticking is gone. My heart is still going. Thank you!", "Everything stood still for a moment. What day is it?"},
			{"E_Score", "THE LOST SONG", "Find the three pages?", R::Busker, false, 150,
			 "The wind took my song! Three pages, through three open windows. I only remember the guitar part. Will you help me?",
			 "That is it! That is the whole song. Stay and listen, this one is yours.", "Never mind. I will play the part I remember."}};
		return All[static_cast<int>(K)];
	}

	// ---- one after the other ---------------------------------------------------------------------------------------------------

	enum class Phase : uint8_t
	{
		Quiet,  // nobody needs help; the time runs only while the player is free in the city
		Posted, // somebody waits in the street
		Asked,  // the question is on the screen
		Active, // the player said yes
	};
	enum class Event : uint8_t { None, Posted, Moved, Refused, Won, Lost };

	constexpr double FirstWait = 12.0;
	constexpr double Gap = 20.0, GapMore = 30.0;
	constexpr double AgainWait = 3.0;     // the player has gone somewhere else, and so does who needs help
	constexpr double AskSeconds = 20.0;   // no answer is a no
	constexpr double AskReach = 600.0;
	constexpr double Nearest = 3000.0, Farthest = 8500.0, Left = 17000.0; // where somebody waits, seen from the player, and when they give up
	constexpr double HandReach = 170.0;   // so near a thing is found and a parcel handed over

	struct Board
	{
		Phase Now = Phase::Quiet;
		Kind Which = Kind::Parcel;
		double Left = FirstWait;
		uint32_t Dice = 1;
		unsigned Had = 0; // a bit for each kind that was there already in this round
		int Done[Kinds] = {};

		void Shuffle(uint32_t Seed) { Dice = TTQuest::NextDice(Seed); }
		int Roll(int Sides) { Dice = TTQuest::NextDice(Dice); return TTQuest::Roll(Dice, Sides); }

		/** Far: from the player to who needs help. */
		Event Update(double Seconds, bool bFree, double Far)
		{
			switch (Now)
			{
			case Phase::Quiet:
				if (bFree) Left -= Seconds;
				if (Left > 0.0 || !bFree) return Event::None;
				Which = Draw();
				Now = Phase::Posted;
				return Event::Posted;
			case Phase::Posted:
				if (Far <= TTErrand::Left) return Event::None;
				Had &= ~(1u << static_cast<int>(Which)); // the same job comes again
				Now = Phase::Quiet;
				Left = AgainWait;
				return Event::Moved;
			case Phase::Asked:
				Left -= Seconds;
				return Left <= 0.0 || !bFree || Far > AskReach ? Answer(false) : Event::None;
			default:
				Left -= Seconds;
				return Left <= 0.0 ? End(Event::Lost) : Event::None;
			}
		}
		/** The player talks to who needs help. */
		bool Ask()
		{
			if (Now != Phase::Posted) return false;
			Now = Phase::Asked;
			Left = AskSeconds;
			return true;
		}
		/** Who says no may still come back: somebody goes on waiting. */
		Event Answer(bool bYes, double Limit = 0.0)
		{
			if (Now != Phase::Asked) return Event::None;
			Now = bYes ? Phase::Active : Phase::Posted;
			Left = Limit;
			return bYes ? Event::None : Event::Refused;
		}
		Event Win()
		{
			if (Now != Phase::Active) return Event::None;
			++Done[static_cast<int>(Which)];
			return End(Event::Won);
		}
		/** Down, arrested, in the vault or in another mode. */
		Event Leave() { return Now == Phase::Quiet ? Event::None : End(Now == Phase::Active ? Event::Lost : Event::Moved); }

	private:
		Event End(Event E)
		{
			Now = Phase::Quiet;
			Left = Gap + GapMore * Roll(1001) / 1000.0;
			return E;
		}
		/** Every kind comes once before one comes again. */
		Kind Draw()
		{
			if (Had == (1u << Kinds) - 1u) Had = 1u << static_cast<int>(Which); // not the same one twice in a row
			int N = 0;
			for (int K = 0; K < Kinds; ++K) N += !(Had >> K & 1u);
			N = Roll(N);
			for (int K = 0; K < Kinds; ++K)
				if (!(Had >> K & 1u) && N-- == 0)
				{
					Had |= 1u << K;
					return static_cast<Kind>(K);
				}
			return Which;
		}
	};

	// ---- places ----------------------------------------------------------------------------------------------------------------

	/** Places on the pavement, one on each side of every block where there is no tree and no bus stop, with the back to the houses. */
	inline std::vector<TTHouse::Post> PostsAround(const Vec2& From, double Least, double Most)
	{
		std::vector<TTHouse::Post> All;
		for (int I = 0; I < TTLogic::Blocks; ++I)
			for (int J = 0; J < TTLogic::Blocks; ++J)
			{
				const std::vector<Vec2> Loop = TTLogic::BlockLoop(I, J);
				const Vec2 Mid = (Loop[0] + Loop[2]) * 0.5;
				for (int S = 0; S < 4; ++S)
				{
					const Vec2 A = Loop[S], B = Loop[(S + 1) % 4], Walk = A * 0.74 + B * 0.26, Edge = (A + B) * 0.5 - Mid, Out = Edge * (1.0 / Edge.Length());
					const double Far = (Walk - From).Length();
					if (Far >= Least && Far <= Most) All.push_back({Walk - Out * 90.0, Walk + Out * 60.0, std::fabs(Out.X) > std::fabs(Out.Y) ? (Out.X > 0.0 ? 0 : 2) : (Out.Y > 0.0 ? 1 : 3)});
				}
			}
		return All;
	}
	inline int NearestOf(const std::vector<TTHouse::Post>& All, const Vec2& From)
	{
		int Best = -1;
		for (int K = 0; K < static_cast<int>(All.size()); ++K)
			if (Best < 0 || (All[K].At - From).Length() < (All[Best].At - From).Length()) Best = K;
		return Best;
	}

	/** Somewhere a thing lies or somebody waits. House: its number, -1 = in the street. Level: 0 = the ground floor. */
	struct Place
	{
		int House = -1, Level = 0;
		Vec2 At;
	};
	/** On a floor from Lowest to Highest of a house that is neither too near nor too far, and in none of those in Not. House -1 = there is none. */
	inline Place PlaceIn(const std::vector<TTHouse::House>& All, const Vec2& From, double Least, double Most, int Lowest, int Highest, uint32_t Dice, const std::vector<int>& Not = {})
	{
		std::vector<int> Good;
		for (int K = 0; K < static_cast<int>(All.size()); ++K)
		{
			const double Far = (All[K].At - From).Length();
			bool bGood = Far >= Least && Far <= Most && All[K].Floors > Lowest;
			for (const int N : Not) bGood &= N != K;
			if (bGood) Good.push_back(K);
		}
		if (Good.empty()) return {};
		Dice = TTQuest::NextDice(Dice);
		const int First = TTQuest::Roll(Dice, static_cast<int>(Good.size()));
		for (size_t N = 0; N < Good.size(); ++N)
		{
			const int K = Good[(First + N) % Good.size()];
			Dice = TTQuest::NextDice(Dice);
			const int Level = Lowest + TTQuest::Roll(Dice, std::min(Highest, All[K].Floors - 1) - Lowest + 1);
			const std::vector<Vec2> Spots = TTHouse::SpotsOf(All[K], TTHouse::Furniture(All[K], Level), Level);
			if (!Spots.empty()) return {K, Level, Spots[Dice % Spots.size()]};
		}
		return {};
	}

	/** Seconds somebody needs who runs along the streets and up and down the stairs. */
	constexpr double Pace = 560.0, Climb = 5.0;
	inline double Travel(const Place& From, const Place& To)
	{
		const bool bSame = From.House >= 0 && From.House == To.House;
		return (std::fabs(From.At.X - To.At.X) + std::fabs(From.At.Y - To.At.Y)) / Pace + Climb * (bSame ? std::abs(From.Level - To.Level) : From.Level + To.Level);
	}

	// ---- a parcel --------------------------------------------------------------------------------------------------------------

	/** Every one goes higher up than the last. */
	inline Place ParcelFor(const std::vector<TTHouse::House>& All, const Vec2& From, int Done, uint32_t Dice)
	{
		const int High = std::min(12, 3 + 2 * Done);
		const Place P = PlaceIn(All, From, 5000.0, 13000.0, std::min(8, 1 + Done), High, Dice);
		return P.House >= 0 ? P : PlaceIn(All, From, 0.0, 1.0e9, 1, High, Dice);
	}
	inline double ParcelSeconds(const Vec2& From, const Place& To) { return 12.0 + 1.1 * Travel({-1, 0, From}, To); }

	// ---- two pictures ----------------------------------------------------------------------------------------------------------

	constexpr double PhotoSeconds = 300.0;
	constexpr int HighFloor = 5; // the second picture is taken from here or higher
	/** Something to be seen behind the player. Half: its half width. */
	struct Sight
	{
		const char* Name;
		Vec2 At;
		double Reach, Half;
	};
	/** The tallest tower, the hospital, the police station and the gate of the maze: one of those that are not here already. */
	inline Sight SightFor(const std::vector<TTHouse::House>& All, const Vec2& Gate, const Vec2& From, uint32_t Pick)
	{
		std::vector<Sight> Sights = {{"THE GATE OF THE VAULT MAZE", Gate, 7000.0, 900.0}};
		int Tall = 0;
		for (int K = 0; K < static_cast<int>(All.size()); ++K)
		{
			if (All[K].Floors > All[Tall].Floors) Tall = K;
			const TTHouse::Kind What = TTHouse::KindOf(All[K]);
			const double Half = 0.5 * std::min(All[K].SizeX, All[K].SizeY);
			if (What == TTHouse::Kind::Hospital) Sights.push_back({"THE CITY HOSPITAL", All[K].At, 6000.0, Half});
			if (What == TTHouse::Kind::Station) Sights.push_back({"THE POLICE STATION", All[K].At, 6000.0, Half});
		}
		if (!All.empty()) Sights.push_back({"THE TALLEST TOWER", All[Tall].At, 7000.0, 0.5 * std::min(All[Tall].SizeX, All[Tall].SizeY)});
		std::vector<Sight> Good;
		for (const Sight& S : Sights) if ((S.At - From).Length() > 5000.0) Good.push_back(S);
		return Good.empty() ? Sights[0] : Good[Pick % Good.size()];
	}
	/** Is it in a picture that is taken from in front of the player? Look: where the camera looks, radians. */
	inline bool InPicture(const Vec2& Player, double Look, const Sight& S)
	{
		const Vec2 To = S.At - Player;
		const double Far = To.Length();
		if (Far > S.Reach || Far < S.Half) return false;
		const double Off = std::atan2(To.Y, To.X) - Look;
		return std::fabs(std::atan2(std::sin(Off), std::cos(Off))) < 0.35 + std::asin(std::min(1.0, S.Half / Far));
	}

	// ---- a hidden transmitter --------------------------------------------------------------------------------------------------

	constexpr double SignalSeconds = 210.0, SignalRange = 7500.0;
	inline Place SignalFor(const std::vector<TTHouse::House>& All, const Vec2& From, int Done, uint32_t Dice)
	{
		const Place P = PlaceIn(All, From, 2500.0, 8500.0, 0, std::min(8, 2 + Done), Dice);
		return P.House >= 0 ? P : PlaceIn(All, From, 0.0, 1.0e9, 0, 2, Dice);
	}
	/** How loud it is, 0 to 1. The ceilings swallow more than the streets do. */
	inline double Strength(const Vec2& Off, double Height)
	{
		const double Far = std::sqrt(Off.X * Off.X + Off.Y * Off.Y + 9.0 * Height * Height);
		return std::max(0.0, 1.0 - Far / SignalRange);
	}
	constexpr int SignalBars = 6;
	inline int BarsOf(double Loud) { return std::min(SignalBars, static_cast<int>(std::ceil(Loud * SignalBars))); }
	/** Seconds from one beep to the next: the nearer, the faster. */
	inline double BeepGap(double Loud) { return 1.6 - 1.42 * Loud; }

	// ---- a machine in disguise ---------------------------------------------------------------------------------------------------

	constexpr double DisguiseSeconds = 240.0, WrongSeconds = 30.0; // so much time a wrong word costs
	constexpr double UnmaskSeconds = 75.0;                         // and so much is left at least for the fight
	constexpr int Suspects = 6, Witnesses = 3, Crowd = Suspects + Witnesses;
	constexpr int Tops = 4, Hats = 3, Extras = 2;
	struct Look
	{
		int Top = 0, Hat = 0, Extra = 0;
		bool operator==(const Look& O) const { return Top == O.Top && Hat == O.Hat && Extra == O.Extra; }
	};
	/** What the three people say. The recordings are E_Top1 to 4, E_Hat1 to 3 and E_Extra1 and 2; Short: for the list on the screen. */
	struct Clue { const char* Text; const char* Short; TTFolk::Paint Color; const char* Shape; };
	inline const Clue& TopClue(int K)
	{
		static const Clue All[Tops] = {{"It wore red. A bright red top.", "RED TOP", {.62f, .02f, .02f}, ""}, {"Blue. The top was blue, I am sure.", "BLUE TOP", {.02f, .10f, .62f}, ""},
			{"Yellow, like a taxi.", "YELLOW TOP", {.80f, .50f, .01f}, ""}, {"Green. Green like a park bench.", "GREEN TOP", {.02f, .34f, .06f}, ""}};
		return All[K];
	}
	inline const Clue& HatClue(int K)
	{
		static const Clue All[Hats] = {{"It had headphones on, but no music came out.", "HEADPHONES", {.62f, .60f, .56f}, "Headphones"},
			{"It wore a woolly hat. In this weather!", "WOOLLY HAT", {.45f, .10f, .30f}, "Beanie"}, {"Sunglasses. You could not see the eyes.", "SUNGLASSES", {.02f, .02f, .022f}, "Shades"}};
		return All[K];
	}
	inline const Clue& ExtraClue(int K)
	{
		static const Clue All[Extras] = {{"There was a backpack, and it was humming.", "BACKPACK", {.25f, .14f, .05f}, "Backpack"}, {"It had a scarf around the neck, very neat.", "SCARF", {.60f, .55f, .45f}, "Scarf"}};
		return All[K];
	}
	/** Clue 0: the top, 1: the hat, 2: the third thing. */
	inline const Clue& ClueOf(const Look& L, int Which) { return Which == 0 ? TopClue(L.Top) : Which == 1 ? HatClue(L.Hat) : ExtraClue(L.Extra); }
	struct Party
	{
		Look Looks[Suspects];
		int Machine = 0;           // the only one all three clues are true for
		int Places[Crowd] = {};    // where who stands: suspects first, then the witnesses
		int Clues[Witnesses] = {}; // who of them knows what
		bool bWomen[Crowd] = {};
	};
	/** Two clues always leave two of them, so that all three people have to be asked, or somebody takes a chance. */
	inline Party PartyFor(uint32_t Dice)
	{
		Party P;
		const auto Next = [&Dice](int Sides) { Dice = TTQuest::NextDice(Dice); return TTQuest::Roll(Dice, Sides); };
		const Look T = {Next(Tops), Next(Hats), Next(Extras)};
		const int Top = (T.Top + 1 + Next(Tops - 1)) % Tops, Hat = (T.Hat + 1 + Next(Hats - 1)) % Hats, Extra = 1 - T.Extra;
		const Look All[Suspects] = {T, {T.Top, T.Hat, Extra}, {T.Top, Hat, T.Extra}, {Top, T.Hat, T.Extra}, {Top, Hat, T.Extra}, {Top, Hat, Extra}};
		int Order[Suspects] = {0, 1, 2, 3, 4, 5};
		for (int K = Suspects - 1; K > 0; --K) std::swap(Order[K], Order[Next(K + 1)]);
		for (int K = 0; K < Suspects; ++K)
		{
			P.Looks[K] = All[Order[K]];
			if (Order[K] == 0) P.Machine = K;
		}
		// Along the pavement round a block: every third one has seen something.
		for (int K = 0; K < Suspects; ++K) P.Places[K] = K + (K + 2) / 2;
		for (int K = 0; K < Witnesses; ++K) P.Places[Suspects + K] = 3 * K;
		const int First = Next(Witnesses);
		for (int K = 0; K < Witnesses; ++K) P.Clues[K] = (First + K) % Witnesses;
		for (bool& bWoman : P.bWomen) bWoman = Next(2) == 1;
		return P;
	}
	/** The places of the nine people round a block, facing the street. */
	inline std::vector<TTHouse::Post> PartyPlaces(int BI, int BJ)
	{
		const std::vector<Vec2> Loop = TTLogic::BlockLoop(BI, BJ);
		const Vec2 Mid = (Loop[0] + Loop[2]) * 0.5;
		std::vector<TTHouse::Post> All;
		static const double Along[Crowd] = {0.26, 0.58, 1.26, 1.58, 2.08, 2.42, 2.88, 3.26, 3.58}; // side and share of it: between the trees, bus stops and lamps
		for (const double T : Along)
		{
			const int S = static_cast<int>(T);
			const Vec2 A = Loop[S], B = Loop[(S + 1) % 4], Walk = A * (1.0 - (T - S)) + B * (T - S), Edge = (A + B) * 0.5 - Mid, Out = Edge * (1.0 / Edge.Length());
			All.push_back({Walk - Out * 90.0, Walk + Out * 60.0, std::fabs(Out.X) > std::fabs(Out.Y) ? (Out.X > 0.0 ? 0 : 2) : (Out.Y > 0.0 ? 1 : 3)});
		}
		return All;
	}
	/** What a person says who is taken for a machine (E_WrongW, E_WrongM), and the machine when it is found (B_Found). */
	inline const char* WrongText(bool bWoman) { return bWoman ? "Me? A machine? I have a dentist!" : "Excuse me? I am as human as you are."; }
	constexpr const char* FoundText = "Disguise rejected. Engage.";
	constexpr const char* HandedText = "Finally, my parcel! And you are not even out of breath."; // E_Handed: who gets the parcel

	// ---- clock bombs -----------------------------------------------------------------------------------------------------------

	constexpr int Bombs = 4;
	constexpr double StillSeconds = 1.5; // so long somebody has to stand beside one, in their own time: here the torch helps the most
	/** In the street, upstairs, in the street and upstairs again. */
	inline std::vector<Place> BombsFor(const std::vector<TTHouse::House>& All, const Vec2& From, int Done, uint32_t Dice)
	{
		std::vector<Place> Out;
		Vec2 Here = From;
		for (int K = 0; K < Bombs; ++K)
		{
			Dice = TTQuest::NextDice(Dice);
			Place P;
			if (K % 2 == 0)
			{
				const std::vector<TTHouse::Post> Posts = PostsAround(Here, 3000.0, 7000.0);
				if (!Posts.empty()) P.At = Posts[TTQuest::Roll(Dice, static_cast<int>(Posts.size()))].Front;
				else P.At = Here;
			}
			else P = PlaceIn(All, Here, 1000.0, 6500.0, 1, std::min(6, 2 + Done), Dice);
			if (K % 2 && P.House < 0) P.At = Here;
			Out.push_back(P);
			Here = P.At;
		}
		return Out;
	}
	/** Less spare time for every next one. */
	inline double BombSeconds(const Place& From, const Place& To, int Number) { return 10.0 - Number + (1.4 - 0.05 * Number) * Travel(From, To) + StillSeconds; }

	// ---- the lost song -----------------------------------------------------------------------------------------------------------

	constexpr int Pages = 3;
	constexpr double ScoreSeconds = 300.0;
	/** Three pages in three houses round the musician. With every one an instrument joins the guitar. */
	inline std::vector<Place> PagesFor(const std::vector<TTHouse::House>& All, const Vec2& From, uint32_t Dice)
	{
		std::vector<Place> Out;
		std::vector<int> Not;
		for (int K = 0; K < Pages; ++K)
		{
			Dice = TTQuest::NextDice(Dice);
			const Place P = PlaceIn(All, From, 0.0, 11000.0, 1, 2 + K, Dice, Not);
			if (P.House < 0) break;
			Not.push_back(P.House);
			Out.push_back(P);
		}
		return Out;
	}
}
