// Time Torch - story, progress and age rules. Engine-independent like TTCoreLogic.h (tested by Tests/Offline).
#pragma once

#include "TTMazeLogic.h"
#include "TTRuleLogic.h"

#include <string>

namespace TTStory
{
	// ------------------------------------------------------------------------------------
	// The Time Torch: hold to burn fuel and slow the world down. Times are real seconds.
	// ------------------------------------------------------------------------------------
	constexpr double WorldSpeedLit = 0.32;      // everything runs at a third of its speed ...
	constexpr double PlayerSpeedLit = 0.80;     // ... the player at four fifths
	constexpr double BurnSeconds = 5.0;         // full tank
	constexpr double RefillSeconds = 14.0;
	constexpr double MinFuelToLight = 0.12;     // prevents flickering on an empty tank
	constexpr double LowFuel = 0.22;            // one hears that the flame goes out soon

	struct Torch
	{
		double Fuel = 1.0;
		bool bLit = false;
		/** The key has to be released after the torch went out by itself. */
		bool bSpent = false;
		/** Set by the level: more than 1 = slower refill. */
		double RefillScale = 1.0;
		/** Less than 1 with a longer wick: the full torch burns longer. */
		double BurnScale = 1.0;

		/** Returns true when the torch was lit or went out in this step. */
		bool Update(double RealSeconds, bool bWanted)
		{
			const bool bWas = bLit;
			if (!bWanted) bSpent = false;
			bLit = bWanted && !bSpent && (bLit ? Fuel > 0.0 : Fuel >= MinFuelToLight);
			Fuel += bLit ? -RealSeconds * BurnScale / BurnSeconds : RealSeconds / (RefillSeconds * RefillScale);
			if (Fuel <= 0.0 && bLit)
			{
				bLit = false;
				bSpent = true;
			}
			Fuel = std::max(0.0, std::min(1.0, Fuel));
			return bLit != bWas;
		}

		void Refill(double Share) { Fuel = std::max(0.0, std::min(1.0, Fuel + Share)); }
	};

	// ------------------------------------------------------------------------------------
	// Vaults get harder: more robbers who react faster and aim better.
	// ------------------------------------------------------------------------------------
	constexpr int Chapters = 5;

	/** The levels the player can choose: five tiers of five steps. They scale what the vault number sets. */
	struct Level
	{
		const char* Name = "";
		const char* Text = "";
		int Robbers = 0;      // crew of the first vault ...
		int MaxRobbers = 0;   // ... and from the ninth on
		int Elites = 0;       // machines of the heaviest type
		int Shooters = 0;     // how many may shoot at the player at the same time
		int Tactics = 0;      // 1 = half of them cut off the way and they share what they see, 2 = shooters also close in
		bool bStaysHome = false; // a machine that was sent home does not come back with a rewind: nobody beats dozens in one go
		int Cells = 0;        // of the maze per side, odd
		double Braid = 0;     // share of walls that are opened again: many loops make it easy to get away
		double Branch = 0;    // share of steps that start a side way: more crossings and dead ends
		double Accuracy = 0;
		double Reaction = 0;  // more = they need longer before the first shot
		double Damage = 0;
		double Par = 0;       // scales the time for a good rank
		double Score = 0;
		double Refill = 0;    // scales the refill time of the torch
		double Regen = 0;     // health comes back up to this share
		double Own = 0;       // health of the player
		// The machines
		double Size = 1;      // of the body, 1 = as tall as a person
		double Health = 0;
		double Speed = 0;
		double Cadence = 0;   // scales the time between two shots
		double Sight = 0;
		double Radio = 0;     // cm, how far a machine calls the others
	};

	/** What the menu says about the health of both sides. */
	inline std::string HealthWords(double Own, double Theirs) { return "You have " + std::to_string((int)Own) + " health; theirs is at " + std::to_string((int)std::lround(Theirs * 100.0)) + "%."; }

	constexpr int StepsPerTier = 5;
	constexpr int TierCount = 5;
	constexpr int LevelCount = TierCount * StepsPerTier;
	constexpr int NormalLevel = StepsPerTier; // NORMAL 1

	/** Saves from the time of the five levels: each became the first step of its tier. */
	inline int FromOldLevel(int Old) { return Old >= 0 && Old < TierCount ? Old * StepsPerTier : NormalLevel; }

	/** What the walls of the maze are made of: another surface and another line of light on every tier. The pictures are T_Wall0 to T_Wall4. */
	struct Walls { const char* Maze; double Light[3]; double Top[3]; };
	inline const Walls& WallsFor(int L)
	{
		static const Walls All[TierCount] = {
			{"a hedge maze", {1.0, 0.60, 0.16}, {0.10, 0.17, 0.05}},
			{"a brick maze", {1.0, 0.45, 0.07}, {0.24, 0.21, 0.18}},
			{"a mossy stone maze", {0.25, 1.0, 0.55}, {0.13, 0.14, 0.11}},
			{"a steel maze", {1.0, 0.20, 0.05}, {0.05, 0.055, 0.06}},
			{"an obsidian maze", {0.45, 0.35, 1.0}, {0.02, 0.02, 0.028}}};
		return All[std::max(0, std::min(TierCount - 1, L / StepsPerTier))];
	}
	inline const Level& LevelFor(int L)
	{
		// The first step of every tier and the very last level; the steps between them are mixed.
		// They hit like people do (TTMindLogic.h): about 28 of 100 shots on NORMAL, 46 on MASTER. So a hit has to count: from HARD on their weapons are nearly as strong as those of the player.
		struct Row { int At; double V[19]; };
		static const Row Rows[TierCount + 1] = {
			//    crew  max elites accur react damage par  score refill regen  size health speed cadence sight radio  braid  branch  own
			{0,  {  3,   6,  1,    0.60, 1.60, 0.80, 1.50, 0.6,  0.60, 1.00,  0.92, 0.80, 0.85, 1.25,   0.80, 1200, 0.160, 0.00, 200}},
			{5,  {  6,  10,  1,    1.10, 0.90, 1.80, 1.00, 1.0,  1.00, 0.60,  1.00, 1.15, 1.00, 0.97,   1.00, 1800, 0.080, 0.00, 150}},
			{10, { 13,  20,  1,    1.13, 0.80, 2.35, 0.96, 1.9,  1.07, 0.52,  1.14, 1.18, 1.05, 0.96,   1.07, 2300, 0.068, 0.04, 145}},
			{15, { 24,  34,  2,    1.15, 0.75, 2.60, 0.92, 3.2,  1.14, 0.46,  1.28, 1.20, 1.10, 0.95,   1.14, 2800, 0.058, 0.07, 140}},
			{20, { 39,  50,  3,    1.17, 0.70, 2.64, 0.87, 5.0,  1.22, 0.39,  1.42, 1.21, 1.14, 0.94,   1.21, 3300, 0.048, 0.10, 135}},
			{24, { 54,  70,  5,    1.19, 0.66, 2.66, 0.82, 7.0,  1.30, 0.32,  1.55, 1.22, 1.18, 0.93,   1.30, 3800, 0.040, 0.12, 130}}};
		struct Table
		{
			Level All[LevelCount];
			std::vector<std::string> Words;
			Table()
			{
				static const char* Tiers[TierCount] = {"BEGINNER", "NORMAL", "HARD", "VERY HARD", "MASTER"};
				static const char* About[TierCount] = {
					"They play like people on their first day. More time, a faster torch and more recovery.",
					"They play like people who do this now and then: the game as it is meant to be.",
					"They play like good players: they share what they see and cut off your way. More dead ends.",
					"They play like very good players and close in while they shoot. What you switch off stays off.",
					"Giants who play like people at a tournament, hardly any recovery. What you switch off stays off."};
				Words.reserve(2 * LevelCount); // the levels point into it
				for (int L = 0; L < LevelCount; ++L)
				{
					int K = 0;
					while (K < TierCount - 1 && L >= Rows[K + 1].At) ++K;
					const double T = (double)(L - Rows[K].At) / (Rows[K + 1].At - Rows[K].At);
					double V[19];
					for (int C = 0; C < 19; ++C) V[C] = Rows[K].V[C] + (Rows[K + 1].V[C] - Rows[K].V[C]) * T;
					Level& X = All[L];
					X.Robbers = (int)(V[0] + 0.5);
					X.MaxRobbers = (int)(V[1] + 0.5);
					X.Elites = (int)(V[2] + 0.01);
					X.Shooters = L < StepsPerTier ? 2 : 3;
					X.Tactics = std::max(0, std::min(2, L / StepsPerTier - 1));
					X.bStaysHome = L >= 3 * StepsPerTier;
					X.Cells = 13 + 2 * L;
					X.Accuracy = V[3];
					X.Reaction = V[4];
					X.Damage = V[5];
					X.Par = V[6];
					X.Score = V[7];
					X.Refill = V[8];
					X.Regen = V[9];
					X.Size = V[10];
					X.Health = V[11];
					X.Speed = V[12];
					X.Cadence = V[13];
					X.Sight = V[14];
					X.Radio = V[15];
					X.Braid = V[16];
					X.Branch = V[17];
					X.Own = 5.0 * std::floor(V[18] / 5.0 + 0.5);
					const std::string Side = std::to_string(X.Cells);
					const int Percent = (int)std::lround((X.Size - 1.0) * 100.0);
					Words.push_back(std::string(Tiers[L / StepsPerTier]) + " " + std::to_string(L % StepsPerTier + 1));
					X.Name = Words.back().c_str();
					Words.push_back("Level " + std::to_string(L + 1) + " of " + std::to_string(LevelCount) + ": " + WallsFor(L).Maze + " of " + Side + " x " + Side + ", " + std::to_string(X.Robbers) + " to "
						+ std::to_string(X.MaxRobbers) + " machines" + (Percent > 0 ? ", " + std::to_string(Percent) + "% larger than people. " : ". ") + About[L / StepsPerTier] + " " + HealthWords(X.Own, X.Health));
					X.Text = Words.back().c_str();
				}
			}
		};
		static const Table T;
		return T.All[std::max(0, std::min(LevelCount - 1, L))];
	}

	struct Difficulty
	{
		int Robbers = 5;
		double Accuracy = 1.0;  // scales the hit chance
		double Reaction = 1.0;  // scales the time before the first shot
		double Damage = 1.0;
		double Size = 1.0;
		double Health = 1.0;
		double Speed = 1.0;
		double Cadence = 1.0;
		double Sight = 1.0;
		double Radio = 1800.0;
		int Shooters = 3;
		int Tactics = 0;
	};

	/** A new maze for a level. */
	inline TTMaze::Maze MazeFor(uint32_t Seed, int LevelIndex = NormalLevel)
	{
		const Level& L = LevelFor(LevelIndex);
		return TTMaze::Generate(Seed, L.Braid, L.Cells, L.Cells, L.Branch);
	}

	/** Medkits and ammunition: the same share of a large maze as of a small one, a little less for every machine. */
	inline int SuppliesFor(int LevelIndex) { return std::max(4, (LevelFor(LevelIndex).Cells - 9) / 2); }

	inline Difficulty ForVault(int Vault, int LevelIndex = NormalLevel)
	{
		const int N = std::max(1, Vault) - 1;
		Difficulty D;
		D.Accuracy = std::min(1.2, 0.70 + 0.08 * N);
		D.Reaction = std::max(0.6, 1.5 - 0.13 * N);
		D.Damage = std::min(1.15, 0.70 + 0.07 * N);
		const Level& L = LevelFor(LevelIndex);
		// Eight vaults from the first crew to the largest one.
		const int Grown = std::min(N, 8);
		D.Robbers = (L.Robbers * (8 - Grown) + L.MaxRobbers * Grown + 7) / 8;
		D.Accuracy *= L.Accuracy;
		D.Reaction *= L.Reaction;
		D.Damage *= L.Damage;
		D.Size = L.Size;
		D.Health = L.Health;
		D.Speed = L.Speed;
		D.Cadence = L.Cadence;
		D.Sight = L.Sight;
		D.Radio = L.Radio;
		D.Shooters = L.Shooters;
		D.Tactics = L.Tactics;
		// What the map makes of it.
		const TTRule::Rule& R = TTRule::Now();
		D.Accuracy *= R.Accuracy;
		D.Reaction *= R.Reaction;
		D.Damage *= R.Damage;
		D.Health *= R.Health;
		D.Speed *= R.Speed;
		D.Sight *= R.Sight;
		return D;
	}

	/** The guard is always there; the others join in an order that mixes the types. */
	inline std::vector<TTWeapons::RobberType> Crew(int Vault, int LevelIndex = NormalLevel)
	{
		const std::vector<TTWeapons::RobberType> All = TTWeapons::MazeRoster();
		static const int Order[10] = {0, 5, 3, 6, 1, 8, 4, 7, 2, 9};
		std::vector<TTWeapons::RobberType> Out;
		const int Count = ForVault(Vault, LevelIndex).Robbers;
		for (int K = 0; K < Count; ++K) Out.push_back(All[Order[K == 0 ? 0 : 1 + (K - 1) % 9]]);
		// Larger crews have more than one vault guard.
		for (int E = 1; E < LevelFor(LevelIndex).Elites && E * 6 < Count; ++E) Out[E * 6] = TTWeapons::RobberType::Boss;
		// Every fifth one is of a special kind.
		for (int K = 3; K < Count && TTWeapons::SpecialsKnown(Vault, LevelIndex) > 0; K += 5) if (Out[K] != TTWeapons::RobberType::Boss) Out[K] = TTWeapons::Special(K / 5, Vault, LevelIndex);
		return Out;
	}

	// ------------------------------------------------------------------------------------
	// Every vault asks for something else. After the five chapters the jobs take turns.
	// ------------------------------------------------------------------------------------
	struct Job
	{
		const char* Name;
		const char* Brief;   // shown when the player walks in
		int Keys;            // key cards that open the case with the coin
		int Pieces;          // parts of the coin besides the one in the case
		bool bGateCloses;    // the gate shuts some time after the coin was taken
	};

	inline const Job& JobFor(int Vault)
	{
		static const Job All[Chapters] = {
			{"THE COIN", "FIND THE BITCOIN BOX", 0, 0, false},
			{"TWO KEYS", "FIND THE TWO KEY CARDS", 2, 0, false},
			{"THE CLOSING GATE", "TAKE THE COIN AND THE GATE STARTS TO CLOSE", 0, 0, true},
			{"THE BROKEN COIN", "FIND THE THREE PIECES OF THE COIN", 0, 2, false},
			{"THE LAST HOUR", "ONE KEY CARD - THEN THE GATE CLOSES", 1, 0, true}};
		static const int Later[4] = {1, 2, 3, 4};
		const int V = std::max(1, Vault);
		return All[V <= Chapters ? V - 1 : Later[(V - Chapters - 1) % 4]];
	}

	/** Cells for key cards or pieces: dead ends (then any cell) as far as possible from the gate, the case and each other. */
	inline std::vector<TTMaze::Cell> PlaceTokens(const TTMaze::Maze& M, int Count)
	{
		std::vector<TTMaze::Cell> Out;
		std::vector<TTMaze::Cell> Spots = TTMaze::DeadEnds(M);
		if ((int)Spots.size() < Count)
		{
			Spots.clear();
			for (int I = 0; I < M.W; ++I)
				for (int J = 0; J < M.H; ++J)
					if (TTMaze::Cell(I, J) != M.Entrance && TTMaze::Cell(I, J) != M.Box) Spots.push_back(TTMaze::Cell(I, J));
		}
		// Farthest-point choice. The way from the gate counts double, so that the detour stays reasonable.
		const std::vector<int> FromGate = TTMaze::Distances(M, M.Entrance);
		const int Most = FromGate[M.Index(M.Box)];
		std::vector<std::vector<int>> Known = {FromGate, TTMaze::Distances(M, M.Box)};
		while ((int)Out.size() < Count && !Spots.empty())
		{
			size_t Best = 0;
			int BestNear = -1;
			for (size_t K = 0; K < Spots.size(); ++K)
			{
				int Near = 1 << 20;
				for (const std::vector<int>& D : Known) Near = std::min(Near, D[M.Index(Spots[K])]);
				if (FromGate[M.Index(Spots[K])] > Most * 3 / 4) Near = 0;
				if (Near > BestNear)
				{
					BestNear = Near;
					Best = K;
				}
			}
			Out.push_back(Spots[Best]);
			Known.push_back(TTMaze::Distances(M, Spots[Best]));
			Spots.erase(Spots.begin() + Best);
		}
		return Out;
	}

	/** Shortest round trip in cells: gate, all stops (Last, if given, after the others), gate. */
	inline int TourSteps(const TTMaze::Maze& M, std::vector<TTMaze::Cell> Stops, const TTMaze::Cell* Last = nullptr)
	{
		auto Less = [](const TTMaze::Cell& A, const TTMaze::Cell& B) { return A.I != B.I ? A.I < B.I : A.J < B.J; };
		std::sort(Stops.begin(), Stops.end(), Less);
		int Best = 1 << 20;
		do
		{
			int Sum = 0;
			TTMaze::Cell At = M.Entrance;
			auto Go = [&](const TTMaze::Cell& To)
			{
				Sum += TTMaze::Distances(M, At)[M.Index(To)];
				At = To;
			};
			for (const TTMaze::Cell& C : Stops) Go(C);
			if (Last) Go(*Last);
			Go(M.Entrance);
			Best = std::min(Best, Sum);
		} while (std::next_permutation(Stops.begin(), Stops.end(), Less));
		return Best;
	}

	/** World seconds until the gate is shut. A jog is enough on the shortest way; every burn of the torch adds time. */
	inline double GateSeconds(int StepsToGate, int LevelIndex = NormalLevel)
	{
		const double Scale = std::max(0.85, std::min(1.5, LevelFor(LevelIndex).Par));
		return 10.0 + StepsToGate * TTMaze::CellSize / 400.0 * 1.2 * Scale;
	}

	/** How far the alarm of the taken coin reaches, in cm. With a closing gate there is no time to hide and recover, so from HARD on
	 *  only the machines around hear it, more of them on every tier. Everywhere else the whole maze does. */
	inline double CoinAlarm(const Job& J, int LevelIndex = NormalLevel)
	{
		const int Tier = LevelIndex / StepsPerTier;
		return J.bGateCloses && Tier >= 2 ? 0.75 * Tier * LevelFor(LevelIndex).Radio : 1e7;
	}

	// ------------------------------------------------------------------------------------
	// Result of a run
	// ------------------------------------------------------------------------------------
	enum class Rank : uint8_t { None, C, B, A, S };

	inline const char* RankName(Rank R)
	{
		static const char* Names[] = {"-", "C", "B", "A", "S"};
		return Names[std::max(0, std::min(4, (int)R))];
	}

	/** Time a good run needs: the shortest round trip at a jog, plus a few seconds per robber and per thing to look for. */
	inline double ParSeconds(int RoundTripSteps, int Robbers, int LevelIndex = NormalLevel, int Tokens = 0)
	{
		return LevelFor(LevelIndex).Par * (12.0 + RoundTripSteps * TTMaze::CellSize / 400.0 * 1.35 + 3.5 * Robbers + 8.0 * Tokens);
	}

	/** Does a machine that goes down now stay away after the next rewind, and keep its damage if it does not? On the upper levels always, below them from the third try on: one unlucky maze must not hold anybody for long. */
	constexpr int RewindsUntilHelp = 2;
	inline bool StaysHome(int LevelIndex, int Rewinds)
	{
		return LevelFor(LevelIndex).bStaysHome || Rewinds >= RewindsUntilHelp;
	}

	inline Rank RankFor(double Seconds, double Par, int Rewinds)
	{
		if (Seconds <= 0.0 || Par <= 0.0) return Rank::None;
		const double R = Seconds / Par + 0.35 * std::max(0, Rewinds);
		// A rewind always costs the S, however fast the run was.
		return R <= 1.0 && Rewinds <= 0 ? Rank::S : R <= 1.6 ? Rank::A : R <= 2.6 ? Rank::B : Rank::C;
	}

	inline int ScoreFor(int Vault, double Seconds, double Par, int RobbersSent, int Rewinds, int LevelIndex = NormalLevel)
	{
		const int Base = 1000 + 250 * (std::max(1, Vault) - 1);
		const int Time = (int)std::max(0.0, (2.0 * Par - Seconds) * 12.0);
		return (int)(LevelFor(LevelIndex).Score * std::max(Base / 2, Base + Time + 60 * RobbersSent - 300 * std::max(0, Rewinds)));
	}

	// ------------------------------------------------------------------------------------
	// Radio lines. Id is also the name of the optional voice file (VO_<Id>).
	// ------------------------------------------------------------------------------------
	struct Line
	{
		const char* Id;
		const char* Speaker;
		const char* Text;
	};

	enum class Moment : uint8_t
	{
		Intro,        // the player takes control
		VaultOpen,    // a new maze is ready (per chapter)
		Enter,        // the player walks in (per chapter)
		Key,          // a key card found, more to come
		Unlocked,     // the last key card found
		Piece,        // a piece of the coin found, more to come
		BoxTaken,     // the coin is complete: get out
		GateCloses,   // the same, but the gate starts to close
		Secured,      // carried out (per chapter)
		Rewind,       // the player went down in the maze
		GateShut,     // too late
		Wanted,
		Arrested,
		Guard,        // the vault guard sees the player (per chapter)
		GuardDown,    // the vault guard is switched off
		Ending,       // after the last chapter
		Heist,        // side quest: machines rob a shop in the city, will the player help?
		HeistWon,
		HeistLost,
		Count
	};

	/** What happens often has other words the next time: Turn counts how often it happened before. */
	constexpr int Turns = 3;

	/** Explorer mode has no robbers, so two moments get other words. ELDER is the vault guard: Ember, forty years older. */
	inline std::vector<Line> Lines(Moment M, int Vault, bool bExplorer = false, int Turn = 0)
	{
		const int T = std::max(0, Turn) % Turns;
		const int C = std::max(1, std::min(Chapters, Vault)) - 1;
		const bool bEndless = Vault > Chapters;
		switch (M)
		{
		case Moment::Intro:
			return {{"Intro1", "WICK", "Ember, you awake? It's Wick, up in the clock tower. The big clock just lost another hour."},
			        {"Intro2", "WICK", "The Hourglass Crew did it. Thinking machines from some other year. They steal a Bitcoin and lock it in a maze that never stays the same."},
			        {"Intro3", "WICK", "You carry the Time Torch. Burn a little time, bring the coin home, and the clock keeps running."}};
		case Moment::VaultOpen:
		{
			static const Line L[Chapters] = {
				{"Open1", "WICK", "First vault is open, north gate. A small crew. Good day to learn."},
				{"Open2", "WICK", "The machines rebuilt the maze, and the case is locked now. Two key cards, hidden in dead ends."},
				{"Open3", "WICK", "Something in there is giving orders now. Take the coin and the gate closes behind you. Know your way back first."},
				{"Open4", "WICK", "They know your name, Ember. And they broke the coin in three. Bring me every piece."},
				{"Open5", "WICK", "Last hour on the clock. One key card, one coin, and a gate that closes. Whatever they are hiding, it is in this one."}};
			if (bEndless) return {{"OpenEndless", "WICK", "Another vault, another hour. The clock thanks you."}};
			return {L[C]};
		}
		case Moment::Enter:
		{
			static const Line L[Chapters] = {
				{"Enter1", "WICK", "Keep a wall on your left if you get lost. And if they corner you, light the torch."},
				{"Enter2", "WICK", "The ones with blades run, the ones with rifles wait. A red visor means it has seen you."},
				{"Enter3", "EMBER", "It's the same clock ticking in every wall. They built this out of our hours."},
				{"Enter4", "EMBER", "One of those machines spoke with my voice, Wick. Only older."},
				{"Enter5", "EMBER", "I know this maze. I think I drew it."}};
			if (bExplorer && C < 2) return {{"EnterExplorer", "WICK", "The machines are switched off today. Just you, the walls and the clock. The torch slows it down."}};
			if (bEndless) return {{"EnterEndless", "EMBER", "Back inside. Keep the light on."}};
			return {L[C]};
		}
		case Moment::Key: return {{"Key", "WICK", "That's one key card. The signal says there is another one in there."}};
		case Moment::Unlocked: return {{"Unlocked", "WICK", "The lock just clicked. The case is open, go and get the coin."}};
		case Moment::Piece: return {{"Piece", "WICK", "One piece. I can hear the clock tick a little louder. Follow the signal to the next."}};
		case Moment::GateCloses: return {{"GateCloses", "WICK", "That's the coin, and there goes the gate! Run. If it gets tight, burn time: the gate slows down too."}};
		case Moment::GateShut: return {{"GateShut", "WICK", "Shut. The torch pulled you back before it happened. Same maze, so plan the way out first."}};
		case Moment::BoxTaken:
			if (bExplorer) return {{"BoxExplorer", "WICK", "That's the coin! Now the same way back, and quickly."}};
			return {{"Box", "WICK", "That's the coin! They all heard it. Get out the way you came."}};
		case Moment::Secured:
		{
			static const Line L[Chapters] = {
				{"Done1", "WICK", "One hour back on the clock. Listen... you can hear it from here."},
				{"Done2", "WICK", "Two hours. People downtown have stopped being late."},
				{"Done3", "WICK", "Three. Strange thing: the plans of these machines are in your handwriting."},
				{"Done4", "WICK", "Four. Whoever lit the first torch is still in there, Ember."},
				{"Done5", "WICK", "Five hours. The clock is whole."}};
			if (bEndless) return {{"DoneEndless", "WICK", "Safe and sound. Want to beat that time?"}};
			return {L[C]};
		}
		case Moment::Rewind:
		{
			static const Line L[Turns] = {
				{"Rewind", "WICK", "The torch pulled you back to the gate. Same maze. You know the way now."},
				{"Rewind2", "WICK", "Back at the gate, and in one piece. They stand where they stood before. Use that."},
				{"Rewind3", "EMBER", "I remember this corridor. This time I light the torch first."}};
			return {L[T]};
		}
		case Moment::Wanted:
		{
			static const Line L[Turns] = {
				{"Wanted", "WICK", "Police on you. They don't know about the clock. Break line of sight and lie low."},
				{"Wanted2", "WICK", "Sirens again? Turn a few corners and stay out of sight until they give up."},
				{"Wanted3", "EMBER", "They are behind me. Keep the vault warm, Wick, I'm taking the long way."}};
			return {L[T]};
		}
		case Moment::Arrested:
		{
			static const Line L[Turns] = {
				{"Arrested", "WICK", "I talked them into letting you go. Again. The vault is still open."},
				{"Arrested2", "WICK", "The sergeant wears a watch that runs again. That was my best argument. Off you go."},
				{"Arrested3", "WICK", "Out already. They lose the paperwork, I lose the time. Walk, this time."}};
			return {L[T]};
		}
		case Moment::Guard:
		{
			static const Line L[Chapters] = {
				{"Guard1", "ELDER", "Those footsteps. I know those footsteps."},
				{"Guard2", "ELDER", "You hold the torch too tight, little flame. You always did."},
				{"Guard3", "ELDER", "Take the coin, then. You will only spend the hour. I did."},
				{"Guard4", "ELDER", "Hello, Ember. You sound so young on that radio."},
				{"Guard5", "ELDER", "You drew this maze the night the clock first stopped. I have walked it for forty years."}};
			if (bEndless) return {{"GuardEndless", "ELDER", "You again. Good. Show me how fast we were."}};
			return {L[C]};
		}
		case Moment::GuardDown:
		{
			static const Line L[Turns] = {
				{"GuardDown", "ELDER", "Well aimed. My hands used to do that."},
				{"GuardDown2", "ELDER", "Go on. Save the minutes. I ran out of mine."},
				{"GuardDown3", "ELDER", "It does not hurt. It only gets late."}};
			return {L[T]};
		}
		case Moment::Ending:
			return {{"End0", "ELDER", "Look at me, Ember. Forty years of you, copied into a machine. I only wanted back the time you burned."},
			        {"End1", "EMBER", "The last guard opened its visor. It was me, Wick. That voice was mine, all along."},
			        {"End2", "WICK", "Then burn it slower this time. The vaults will keep opening. The light is yours."},
			        {"End3", "ELDER", "I will keep the clock company. Go home, little flame."}};
		case Moment::Heist:
		{
			static const Line L[Turns] = {
				{"Heist1", "WICK", "Robbery in the city, Ember. Hourglass machines, and two officers who cannot hold them. Will you help?"},
				{"Heist2", "WICK", "They are robbing another shop, and the police are pinned down. Your call, Ember."},
				{"Heist3", "WICK", "An alarm in the city again. You can walk on, or you can help."}};
			return {L[T]};
		}
		case Moment::HeistWon:
		{
			static const Line L[Turns] = {
				{"HeistWon1", "WICK", "The street is quiet. The police owe you one. They will never say it."},
				{"HeistWon2", "WICK", "One more shop that opens tomorrow. Well done."},
				{"HeistWon3", "WICK", "Good work, Ember. And the vault is still waiting."}};
			return {L[T]};
		}
		case Moment::HeistLost:
			return {{"HeistLost", "WICK", "They got away. It happens. There is always a next hour."}};
		default: return {};
		}
	}

	// ------------------------------------------------------------------------------------
	// Music. The three pieces of the vault have the same tempo and the same length and play at the same time: a change is
	// only a change of volume, always on the beat.
	// ------------------------------------------------------------------------------------
	enum class Track : uint8_t { City, Vault, Chase, Escape, Count };

	struct Music
	{
		static constexpr double Calm = 5.0; // the chase goes on for so many seconds after the last machine gave up
		double Quiet = Calm;
		Track Now = Track::City;

		/** bHunted: machines or the police are after the player. */
		Track Update(double Seconds, bool bInVault, bool bHunted, bool bHasCoin)
		{
			Quiet = bHunted ? 0.0 : std::min(Calm, Quiet + Seconds);
			Now = bInVault && bHasCoin ? Track::Escape : Quiet < Calm ? Track::Chase : bInVault ? Track::Vault : Track::City;
			return Now;
		}
	};

	/** The recordings are not equally loud. */
	constexpr double LoudnessOf(Track T) { return T == Track::City ? 0.8 : T == Track::Vault ? 1.0 : T == Track::Chase ? 1.35 : 1.4; }

	// ------------------------------------------------------------------------------------
	// Tutorial: one step at a time; a step ends when the player has really done it.
	// ------------------------------------------------------------------------------------
	enum class Lesson : uint8_t { Look, Move, Sprint, Torch, EnterCar, Drive, LeaveCar, Aim, EnterMaze, TakeBox, Escape, Done };

	struct LessonText
	{
		const char* Title;
		const char* Keyboard;
		const char* Gamepad;
	};

	inline const LessonText& TextFor(Lesson S)
	{
		static const LessonText T[(int)Lesson::Done + 1] = {
			{"LOOK AROUND", "Move the mouse", "Right stick"},
			{"WALK", "[W] [A] [S] [D]", "Left stick"},
			{"RUN", "Hold [Shift] and walk", "Click the left stick and walk"},
			{"BURN TIME", "Hold [Q] - the Time Torch slows the world", "Hold [B] - the Time Torch slows the world"},
			{"GET IN A CAR", "Go to a parked car and press [F]", "Go to a parked car and press [Y]"},
			{"DRIVE", "[W] gas  [S] brake  [A] [D] steer  [Space] handbrake", "[RT] gas  [LT] brake  left stick steer  [A] handbrake"},
			{"REACH THE VAULT MAZE", "Follow the gold marker north, then get out with [F]", "Follow the gold marker north, then get out with [Y]"},
			{"AIM", "Hold the right mouse button", "Hold [LT]"},
			{"ENTER THE MAZE", "Left click fires, [R] reloads, [1]-[7] change weapon", "[RT] fires, [X] reloads, [LB] [RB] change weapon"},
			{"FIND THE COIN", "Follow the beam of light and walk into the glowing case", "Follow the beam of light and walk into the glowing case"},
			{"BRING IT OUT", "Leave through the gate - the gold square on the map shows the way", "Leave through the gate - the gold square on the map shows the way"},
			{"", "", ""}};
		return T[(int)S];
	}

	/** What Wick says to a step, for every kind of control and with or without machines. Empty: another radio line covers it. */
	inline const Line& SpokenFor(Lesson S)
	{
		static const Line L[(int)Lesson::Done + 1] = {
			{"Teach1", "WICK", "Take a look around first. The gold marker is where you are going."},
			{"Teach2", "WICK", "Now walk a few steps. Easy does it."},
			{"Teach3", "WICK", "Faster. That hour will not wait for you."},
			{"Teach4", "WICK", "Light the torch for a second. The world slows down, and you hardly do."},
			{"Teach5", "WICK", "It is a long way north. Borrow one of the parked cars."},
			{"Teach6", "WICK", "Nice and steady. And mind the people."},
			{"Teach7", "WICK", "Follow the gold marker to the maze, and leave the car outside."},
			{"Teach8", "WICK", "Those machines at the gate do not talk. Raise your weapon and take aim."},
			{"Teach9", "WICK", "That is the gate. The clock starts when you walk in."},
			{"Teach10", "WICK", "See the beam of light? The coin is right under it."},
			{"", "", ""}, {"", "", ""}};
		return L[(int)S];
	}

	/** Seconds a step has to last before Wick talks about it: what is done at once needs no words. */
	constexpr double SpokenAfter = 0.8;

	/** What the player did since the current step began (distances in cm, times in seconds). */
	struct Deeds
	{
		double Turned = 0.0;
		double Walked = 0.0;
		double Sprinted = 0.0;
		double TorchSeconds = 0.0;
		double Driven = 0.0;
		double Aimed = 0.0;
		bool bInCar = false;
		bool bNearMaze = false;
		bool bInMaze = false;
		bool bHasBox = false;
		bool bSecured = false;
	};

	inline bool IsLessonDone(Lesson S, const Deeds& D)
	{
		switch (S)
		{
		case Lesson::Look: return D.Turned > 40.0;
		case Lesson::Move: return D.Walked > 250.0 || D.bInCar;
		case Lesson::Sprint: return D.Sprinted > 350.0 || D.bInCar;
		case Lesson::Torch: return D.TorchSeconds > 0.8;
		case Lesson::EnterCar: return D.bInCar || D.bNearMaze;
		case Lesson::Drive: return D.Driven > 3000.0 || D.bNearMaze;
		case Lesson::LeaveCar: return D.bNearMaze && !D.bInCar;
		case Lesson::Aim: return D.Aimed > 0.5 || D.bInMaze;
		case Lesson::EnterMaze: return D.bInMaze;
		case Lesson::TakeBox: return D.bHasBox || D.bSecured;
		case Lesson::Escape: return D.bSecured;
		default: return false;
		}
	}

	// ------------------------------------------------------------------------------------
	// Age. The game has no official rating. These are the ages the author recommends, after reading the
	// published criteria (see docs/AGE_RATING.md). The game uses them to decide what it shows and does not
	// name the rating boards: their names and labels are trademarks for real ratings.
	// ------------------------------------------------------------------------------------
	struct Region
	{
		const char* Code;      // ISO 3166-1 alpha-2, "EU" and "*" are groups
		const char* Name;
		int MinAge;
	};

	inline const std::vector<Region>& Regions()
	{
		static const std::vector<Region> R = {
			{"EU", "Europe, UK", 16},
			{"DE", "Germany", 16},
			{"US", "USA, Canada", 17},
			{"BR", "Brazil", 16},
			{"AU", "Australia, New Zealand", 15},
			{"JP", "Japan", 17},
			{"KR", "Korea", 15},
			{"*", "Everywhere else", 16}};
		return R;
	}

	inline const Region& RegionFor(const std::string& Country)
	{
		static const char* Europe[] = {"GB", "IE", "FR", "ES", "PT", "IT", "NL", "BE", "LU", "AT", "CH", "PL", "CZ", "SK", "HU", "SI", "HR", "RO", "BG",
			"GR", "CY", "MT", "EE", "LV", "LT", "FI", "SE", "NO", "DK", "IS", "IL", "UA"};
		std::string Key = Country == "CA" ? "US" : Country == "NZ" ? "AU" : Country;
		for (const char* P : Europe) if (Key == P) Key = "EU";
		for (const Region& R : Regions()) if (Key == R.Code) return R;
		return Regions().back();
	}

	/** Nobody of this age answers the question: the year is a slip of the finger, ask again. */
	constexpr int YoungestAnswer = 3;

	/** Only the year is asked, so the birthday may still be ahead: count the younger possible age. */
	inline int AgeFromYear(int BirthYear, int CurrentYear) { return std::max(0, CurrentYear - BirthYear - 1); }

	enum class Audience : uint8_t { Unknown, Younger, OldEnough };

	inline Audience AudienceFor(int BirthYear, int CurrentYear, const Region& R)
	{
		if (BirthYear < CurrentYear - 120 || BirthYear > CurrentYear - YoungestAnswer) return Audience::Unknown;
		return AgeFromYear(BirthYear, CurrentYear) >= R.MinAge ? Audience::OldEnough : Audience::Younger;
	}

	/** Explorer mode: no weapons, no robbers, no police chase. Younger players always get it. */
	inline bool UseExplorerMode(Audience A, bool bChosen) { return A != Audience::OldEnough || bChosen; }
}
