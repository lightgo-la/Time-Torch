// The mode BATTLE ROYALE: the whole match without Unreal, shared with the tests and ported to the browser (site/play/royale.mjs).
// 50 to 1500 rivals in the city, each against all others and against the player. Up to 500 all are machines; a thousand are 500 machines and 500 zombies;
// with 1500 come 500 people, twelve characters with their own clothes and voices. A ring of light closes; who stands last has won.
// The rules move everybody. Whoever is near the player gets a body from the edition, which then reports its place back (Rival::bHeld).
// Only sums, products and square roots, so that both editions play exactly the same match from the same seed.
#pragma once

#include "TTCoreLogic.h"
#include "TTFolkLogic.h"
#include "TTStoryLogic.h"
#include "TTZombieLogic.h"
#include "TTMindLogic.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace TTRoyale
{
	using TTLogic::Vec2;
	using TTWeapons::RobberType;
	using TTWeapons::Weapon;

	constexpr int CrowdCount = 8, Crowds[CrowdCount] = {50, 100, 150, 200, 300, 500, 1000, 1500};
	constexpr int SmallCrowd = Crowds[0], LargestCrowd = Crowds[CrowdCount - 1];
	constexpr int CrowdAt(int Index) { return Crowds[Index]; }
	constexpr int CrowdIndex(int Crowd)
	{
		for (int K = 0; K < CrowdCount; ++K) if (Crowds[K] == Crowd) return K;
		return 0;
	}
	/** What the menu stored; anything unknown is the small one. */
	constexpr int CrowdFor(int Setting) { return Crowds[CrowdIndex(Setting)]; }
	constexpr int NextCrowd(int Crowd, int By) { return CrowdAt((CrowdIndex(Crowd) + (By < 0 ? CrowdCount - 1 : 1)) % CrowdCount); }

	/** The largest crowds are several crowds: machines, as many zombies, which go for everybody but each other, and as many people. */
	constexpr int ZombiesFor(int Crowd) { return Crowd >= 1000 ? 500 : 0; }
	constexpr int PeopleFor(int Crowd) { return Crowd >= 1500 ? 500 : 0; }
	constexpr int MachinesFor(int Crowd) { return Crowd - ZombiesFor(Crowd) - PeopleFor(Crowd); }
	/** "1000 rivals", for the texts: who they are. */
	inline std::string WhoFor(int Crowd)
	{
		const std::string Machines = std::to_string(MachinesFor(Crowd)) + " machines", Zombies = std::to_string(ZombiesFor(Crowd)) + " zombies";
		return PeopleFor(Crowd) ? Machines + ", " + Zombies + " and " + std::to_string(PeopleFor(Crowd)) + " people" : ZombiesFor(Crowd) ? Machines + " and " + Zombies : Machines;
	}

	constexpr int Nobody = -1, Player = -2, TheRing = -3;
	constexpr double Beat = 0.1;       // seconds of one step of the match
	constexpr double BodyRange = 11000.0; // cm: nearer ones get a body
	constexpr double ScopeRange = 19000.0; // and so far those whom the player looks at through a telescope
	/** How many of them at the same time. Among a thousand many more stand in the same street. */
	constexpr int BodiesFor(int Crowd) { return Crowd > 1000 ? 48 : Crowd > 500 ? 40 : 26; }

	// ---- the way: the corners of all pavements, 16 by 16 of them; every step goes along a block or over a street -------------
	constexpr int Corners = 2 * TTLogic::Blocks;
	inline double CornerLine(int K)
	{
		constexpr double Edge = TTLogic::RoadWidth * 0.5 + TTLogic::SidewalkWidth * 0.5;
		return -TTLogic::HalfExtent + (K / 2) * TTLogic::Pitch + (K % 2 ? TTLogic::Pitch - Edge : Edge);
	}
	inline Vec2 Corner(int I, int J) { return Vec2(CornerLine(I), CornerLine(J)); }
	inline int NearestLine(double V)
	{
		int Best = 0;
		for (int K = 1; K < Corners; ++K) if (std::fabs(CornerLine(K) - V) < std::fabs(CornerLine(Best) - V)) Best = K;
		return Best;
	}

	/** Can two people in the streets see each other? The inside of every block counts as a house. */
	inline bool Sees(const Vec2& A, const Vec2& B)
	{
		constexpr double Wall = TTLogic::RoadWidth * 0.5 + TTLogic::SidewalkWidth;
		const Vec2 D = B - A;
		auto BlockAt = [](double V) { return std::max(0, std::min(TTLogic::Blocks - 1, (int)std::floor((V + TTLogic::HalfExtent) / TTLogic::Pitch))); };
		const int I0 = BlockAt(std::min(A.X, B.X)), I1 = BlockAt(std::max(A.X, B.X)), J0 = BlockAt(std::min(A.Y, B.Y)), J1 = BlockAt(std::max(A.Y, B.Y));
		for (int I = I0; I <= I1; ++I)
			for (int J = J0; J <= J1; ++J)
			{
				double From = 0.0, To = 1.0;
				bool bMiss = false;
				for (int Axis = 0; Axis < 2; ++Axis)
				{
					const double P = Axis ? A.Y : A.X, V = Axis ? D.Y : D.X, Low = -TTLogic::HalfExtent + (Axis ? J : I) * TTLogic::Pitch + Wall, High = Low + TTLogic::Pitch - 2.0 * Wall;
					if (std::fabs(V) < 1e-6)
					{
						bMiss |= P <= Low || P >= High;
						continue;
					}
					const double S = (Low - P) / V, E = (High - P) / V;
					From = std::max(From, std::min(S, E));
					To = std::min(To, std::max(S, E));
				}
				if (!bMiss && From < To) return false;
			}
		return true;
	}

	// ---- the ring ------------------------------------------------------------------------------------------------------------
	struct Stage
	{
		double Wait;   // seconds in which it stands still
		double Close;  // seconds in which it closes
		double Radius; // cm, afterwards
		double Hurt;   // health per second outside, before this one is closed
	};
	constexpr double FirstRadius = 36000.0;
	constexpr int Stages = 5;
	inline const Stage& StageFor(int K)
	{
		static const Stage All[Stages] = {{45, 35, 21000, 2}, {35, 30, 12500, 3}, {30, 25, 7000, 5}, {25, 20, 3500, 8}, {20, 20, 1500, 12}};
		return All[std::max(0, std::min(Stages - 1, K))];
	}
	/** A large crowd needs more time. */
	inline double TimeScale(int Crowd)
	{
		constexpr double Longer[CrowdCount] = {1.0, 1.3, 1.5, 1.7, 2.0, 2.3, 2.6, 2.9};
		return Longer[CrowdIndex(Crowd)];
	}
	inline double RingSeconds(int Crowd)
	{
		double Sum = 0.0;
		for (int K = 0; K < Stages; ++K) Sum += StageFor(K).Wait + StageFor(K).Close;
		return Sum * TimeScale(Crowd);
	}
	struct Ring
	{
		Vec2 Middle, NextMiddle;
		double Radius = FirstRadius, NextRadius = FirstRadius;
		double Hurt = 0.0;   // per second outside
		double Left = 0.0;   // seconds until it closes or stops
		int Stage = 0;       // Stages = it does not close any more
		bool bCloses = false;
	};
	/** Final: where the last circle lies. Each circle lies inside the one before. */
	inline Ring RingAt(double Time, int Crowd, const Vec2& Final)
	{
		auto MiddleFor = [&Final](double R) { return Final * (1.0 - R / FirstRadius); };
		Ring Out;
		double Before = FirstRadius, T = std::max(0.0, Time);
		for (int K = 0; K < Stages; ++K)
		{
			const Stage& S = StageFor(K);
			const double Wait = S.Wait * TimeScale(Crowd), Close = S.Close * TimeScale(Crowd);
			if (T < Wait + Close)
			{
				Out.Stage = K;
				Out.bCloses = T >= Wait;
				Out.Left = Out.bCloses ? Wait + Close - T : Wait - T;
				Out.Radius = Out.bCloses ? Before + (S.Radius - Before) * ((T - Wait) / Close) : Before;
				Out.NextRadius = S.Radius;
				Out.Hurt = S.Hurt;
				Out.Middle = MiddleFor(Out.Radius);
				Out.NextMiddle = MiddleFor(S.Radius);
				return Out;
			}
			T -= Wait + Close;
			Before = S.Radius;
		}
		Out.Stage = Stages;
		Out.Radius = Out.NextRadius = Before;
		Out.Hurt = StageFor(Stages - 1).Hurt;
		Out.Middle = Out.NextMiddle = MiddleFor(Before);
		return Out;
	}

	// ---- the 25 levels -------------------------------------------------------------------------------------------------------
	struct Skill
	{
		double Accuracy, Reaction, Damage, Health, Speed, Cadence, Sight, Size;
		int Shooters;        // how many may shoot at the player at the same time
		double PlayerWeight; // distance to the player counts so much more (or less) than to another machine
		double Truce;        // seconds at the start in which nobody shoots
		double Hearing;      // cm, how far a shot of the player is heard
		// How they behave. 0 = they do not do that yet.
		double Stroll, Rest; // cm/s when nothing happens, and the longest stop at a corner in seconds
		bool bEarly;         // leaves for the next circle at once, not only when the ring starts to close
		double Dodge;        // cm/s to the side while it shoots
		double Flee;         // share of its health below which it runs from a fight
		double Follow;       // cm, how far the shots of the others bring it
		double Weakest;      // how much it prefers whoever is hurt
		double Memory, Foresee; // seconds it looks for the player whom it has lost, and seconds it thinks ahead
	};
	/** How they shoot, see and take is what the level says everywhere. New is how much they mind the player, and what they know about such a match. */
	inline Skill SkillFor(int LevelIndex)
	{
		const int L = std::max(0, std::min(TTStory::LevelCount - 1, LevelIndex));
		const TTStory::Difficulty D = TTStory::ForVault(1, L);
		return {D.Accuracy, D.Reaction, D.Damage, D.Health, D.Speed, D.Cadence, D.Sight, D.Size, D.Shooters, 1.5 - 0.045 * L, 14.0 - 0.25 * L, (2000.0 + 75.0 * L) * TTRule::Now().Noise,
			200.0 + 5.0 * L, 4.5 - 0.15 * L, L >= TTStory::StepsPerTier, L >= TTStory::StepsPerTier ? 120.0 + 8.0 * L : 0.0, L >= TTStory::StepsPerTier ? 0.15 + 0.01 * L : 0.0,
			L >= 2 * TTStory::StepsPerTier ? 2500.0 + 120.0 * L : 0.0, L >= 3 * TTStory::StepsPerTier ? 0.02 * L - 0.1 : 0.0,
			0.75 * TTMind::MindFor(L, false).Memory, 2.0 * TTMind::MindFor(L, false).Foresee};
	}

	/** Guards with a crown first, then a mix. The higher the level, the more of them have a rifle. */
	inline RobberType TypeFor(int Number, int Crowd, int LevelIndex)
	{
		if (Number < TTStory::LevelFor(LevelIndex).Elites * Crowd / SmallCrowd) return RobberType::Boss;
		static const RobberType Mix[10] = {RobberType::Thug, RobberType::Shotgunner, RobberType::Thug, RobberType::Rifleman, RobberType::Rusher, RobberType::Thug, RobberType::Shotgunner, RobberType::Thug, RobberType::Rifleman, RobberType::Thug};
		const RobberType T = Mix[Number % 10];
		return T == RobberType::Thug && Number * 7 % 48 < LevelIndex ? RobberType::Rifleman : T;
	}

	/** The giants first, then every fourth one runs. */
	inline RobberType ZombieFor(int Number, int Zombies, int LevelIndex)
	{
		if (Number < TTStory::LevelFor(LevelIndex).Elites * Zombies / 100) return RobberType::Boss;
		return Number % 4 == 3 ? RobberType::Rusher : RobberType::Thug;
	}
	/** Who the people are. Everybody wears a watch that takes them home when they lose: nobody is killed. The recordings are R0_Seen1, R0_Seen2 and so on (Scripts/sounds.py). */
	struct Character
	{
		const char* Title;
		RobberType Type; // with this weapon
		TTFolk::Dress Look;
	};
	constexpr int Characters = 12;
	inline const Character& CharacterFor(int Who)
	{
		static const Character All[Characters] = {
			{"THE ROOKIE", RobberType::Thug, {2, 0, {.10f, .22f, .42f}, {.05f, .07f, .13f}, {.16f, .08f, .03f}, {}, {{"Headphones", {.75f, .12f, .05f}}, {"Backpack", {.12f, .13f, .15f}}}}},
			{"THE SPRINTER", RobberType::Rusher, {1, 2, {.70f, .10f, .30f}, {.02f, .02f, .025f}, {.33f, .21f, .09f}, {}, {{"Shades", {.02f, .02f, .022f}}, {}}}},
			{"THE MECHANIC", RobberType::Shotgunner, {1, 0, {.09f, .14f, .24f}, {.07f, .10f, .17f}, {.16f, .045f, .015f}, {}, {{"HardHat", {.75f, .50f, .03f}}, {"Apron", {.07f, .035f, .018f}}}}},
			{"THE HUNTER", RobberType::Rifleman, {2, 1, {.10f, .13f, .05f}, {.09f, .07f, .04f}, {.22f, .21f, .20f}, {.09f, .11f, .05f}, {{"Scarf", {.16f, .09f, .04f}}, {}}}},
			{"THE TOURIST", RobberType::Thug, {2, 2, {.62f, .36f, .04f}, {.37f, .27f, .15f}, {.11f, .055f, .025f}, {.62f, .60f, .56f}, {{"Shades", {.02f, .02f, .022f}}, {"Backpack", {.40f, .06f, .03f}}}}},
			{"THE PROFESSOR", RobberType::Rifleman, {2, 3, {.18f, .12f, .07f}, {.12f, .09f, .06f}, {.55f, .53f, .50f}, {}, {{"RoundGlasses", {.35f, .28f, .15f}}, {}}}},
			{"THE GRANDMOTHER", RobberType::Shotgunner, {1, 1, {.36f, .16f, .34f}, {.10f, .09f, .11f}, {.55f, .53f, .50f}, {}, {{"RoundGlasses", {.60f, .40f, .10f}}, {"Scarf", {.45f, .03f, .03f}}}}},
			{"THE COURIER", RobberType::Rusher, {1, 0, {.42f, .04f, .03f}, {.03f, .03f, .035f}, {.012f, .009f, .008f}, {.42f, .04f, .03f}, {{"Backpack", {.42f, .04f, .03f}}, {}}}},
			{"THE BANKER", RobberType::Thug, {2, 3, {.03f, .035f, .05f}, {.03f, .035f, .05f}, {.035f, .018f, .010f}, {}, {{"Chain", {.85f, .55f, .12f}}, {}}}},
			{"THE STREAMER", RobberType::Thug, {1, 0, {.16f, .055f, .27f}, {.02f, .02f, .025f}, {.02f, .07f, .22f}, {}, {{"Headphones", {.02f, .45f, .50f}}, {}}}},
			{"THE COOK", RobberType::Rusher, {2, 2, {.62f, .61f, .58f}, {.05f, .05f, .055f}, {.012f, .009f, .008f}, {.62f, .61f, .58f}, {{"Apron", {.62f, .61f, .58f}}, {}}}},
			{"THE NURSE", RobberType::Thug, {1, 2, {.16f, .42f, .44f}, {.16f, .42f, .44f}, {.05f, .025f, .012f}, {}, {{"RoundGlasses", {.10f, .11f, .12f}}, {"Backpack", {.62f, .60f, .56f}}}}}};
		return All[(Who % Characters + Characters) % Characters];
	}
	/** Each with the own weapon; the higher the level, the more of those with pistols have brought a rifle. */
	inline RobberType PersonFor(int Number, int LevelIndex)
	{
		const RobberType T = CharacterFor(Number).Type;
		return T == RobberType::Thug && Number * 7 % 48 < LevelIndex ? RobberType::Rifleman : T;
	}
	constexpr double ZombieStroll = 110.0; // cm/s
	constexpr double ZombieEars = 3500.0;  // cm: any shot brings some of them, on every level

	struct Supply
	{
		Vec2 At;
		bool bHealth;
		Weapon Gun;
		int Amount;
	};
	/** What they do to each other, compared with what they do to the player; blades and hands twice as much. */
	constexpr double Among = 0.85;
	/** Fewer on the harder levels, more for the large crowd. The first two lie near the player. */
	inline int SuppliesFor(int LevelIndex, int Crowd) { return (34 - LevelIndex / 2) * (3 + CrowdIndex(Crowd)) / 3; }

	/** Where the player begins: a corner of a pavement, not at the edge of the city. */
	inline Vec2 StartFor(uint32_t Seed)
	{
		TTMaze::Rng R(Seed * 2654435761u + 7u);
		for (int K = 0; K < 3; ++K) R.Next();
		const int I = 2 + R.Range(Corners - 4), J = 2 + R.Range(Corners - 4);
		return Corner(I, J);
	}
	/** What lies on the pavements, and in this order. */
	inline const Supply& KindFor(int K)
	{
		static const Supply Kinds[15] = {
			{Vec2(), false, Weapon::SMG, 60}, {Vec2(), false, Weapon::Shotgun, 12}, {Vec2(), true, Weapon::Pistol, 50}, {Vec2(), false, Weapon::Rifle, 50}, {Vec2(), true, Weapon::Pistol, 50},
			{Vec2(), false, Weapon::SMG, 60}, {Vec2(), false, Weapon::Grenade, 2}, {Vec2(), true, Weapon::Pistol, 50}, {Vec2(), false, Weapon::Rifle, 50}, {Vec2(), true, Weapon::Pistol, 50},
			{Vec2(), false, Weapon::Bazooka, 1}, {Vec2(), false, Weapon::Shotgun, 12}, {Vec2(), true, Weapon::Pistol, 50}, {Vec2(), false, Weapon::Sniper, 10}, {Vec2(), true, Weapon::Pistol, 50}};
		return Kinds[K % 15];
	}
	/** What a fallen rival leaves behind: ammunition for its weapon (and with it the weapon), or a medkit. Pistols never run out, so those have rounds for the SMG. */
	inline Supply LootOf(RobberType T)
	{
		const Weapon Gun = T == RobberType::Thug ? Weapon::SMG : TTWeapons::Robber(T).Gun;
		const bool bBlade = TTWeapons::Spec(Gun).MagSize == 0;
		return {Vec2(), bBlade, bBlade ? Weapon::Pistol : Gun, bBlade ? 40 : TTWeapons::Spec(Gun).MagSize * (T == RobberType::Boss ? 2 : 1)};
	}
	/** A zombie had something in the pockets, or nothing (Amount 0). */
	inline Supply LootOfZombie(int Number, RobberType T)
	{
		const TTZombie::Loot L = TTZombie::LootOf(Number, T);
		return {Vec2(), L.bHealth, L.Gun, L.Amount};
	}

	// ---- the match -----------------------------------------------------------------------------------------------------------
	struct Rival
	{
		int Number = 0;
		RobberType Type = RobberType::Thug;
		Vec2 At, Goal;         // where it stands and where it walks to
		Vec2 Face = Vec2(1, 0);
		double Speed = 0.0;    // cm/s towards the goal, 0 = stands
		double Health = 0.0, MaxHealth = 0.0;
		int I = 0, J = 0;      // the corner it comes from or goes to
		int BackI = 0, BackJ = 0;
		int Target = Nobody;
		double Wait = 0.0, NextShot = 0.0, HurtAt = -99.0, HeardUntil = -1.0;
		double FleeUntil = -1.0, BraveUntil = -1.0; // runs from Heard; stays in a fight after that
		Vec2 Heard;
		int Rounds = 0;
		int Out = 0;           // how many it has beaten
		bool bDead = false;
		bool bZombie = false;  // bare hands, and no quarrel with the others of its kind
		int Who = Nobody;      // one of the people: which character
		bool bHeld = false;    // has a body: the edition moves it and says if it sees the player
		bool bSeesPlayer = false;
		double Keen = 1.0;      // so much further than usual it sees and shoots at the player: it knows at which window to look
	};

	inline const TTWeapons::RobberSpec& SpecOf(const Rival& R) { return R.bZombie ? TTZombie::Spec(R.Type) : TTWeapons::Robber(R.Type); }
	inline Supply LootOf(const Rival& R) { return R.bZombie ? LootOfZombie(R.Number, R.Type) : LootOf(R.Type); }

	enum class Event : uint8_t
	{
		Shot,      // Who at Whom, bHit
		AtPlayer,  // Who shoots or strikes at the player: the edition decides if it hits
		Down,      // Who was beaten by Whom (a rival, Player or TheRing)
		Closes,    // the ring starts to close
		Ten,       // ten rivals are left
		Last,      // one is left
		Won        // nobody but the player
	};
	struct Happening
	{
		Event What;
		int Who = Nobody, Whom = Nobody;
		bool bHit = false;
	};

	class Match
	{
	public:
		int Crowd = SmallCrowd, Level = TTStory::NormalLevel;
		double Time = 0.0;
		std::vector<Rival> Rivals;
		std::vector<Supply> Supplies;
		std::vector<Happening> Events; // the edition reads and clears them
		Ring Circle;
		Vec2 Final;
		int Alive = 0;
		int Zombies = 0;        // so many of them are zombies
		int PlayerOut = 0;      // beaten by the player
		int Place = 0;          // of the player, 0 = still standing
		// Told by the edition before every step.
		Vec2 PlayerAt;
		bool bPlayerThere = true;
		double PlayerHealth = 1.0; // share

		void Begin(uint32_t Seed, int InCrowd, int InLevel, const Vec2& Start)
		{
			Rng = TTMaze::Rng(Seed * 2654435761u + 7u);
			for (int K = 0; K < 4; ++K) Rng.Next();
			Crowd = CrowdFor(InCrowd);
			Level = std::max(0, std::min(TTStory::LevelCount - 1, InLevel));
			Ability = SkillFor(Level);
			Time = Carry = 0.0;
			Rivals.clear();
			Supplies.clear();
			Events.clear();
			Turns.clear();
			PlayerOut = Place = 0;
			PlayerAt = PlayerWas = Start;
			PlayerGoes = Vec2();
			bPlayerThere = true;
			PlayerHealth = 1.0;
			Beats = 0;
			LastStage = -1;
			const int FinalI = Rng.Range(5), FinalJ = Rng.Range(5);
			Final = Vec2((FinalI - 2) * TTLogic::Pitch, (FinalJ - 2) * TTLogic::Pitch);
			Circle = RingAt(0.0, Crowd, Final);

			// Everybody at another corner, none next to the player. When all are taken, the next round begins.
			std::vector<int> All;
			for (int K = 0; K < Corners * Corners; ++K) if ((Corner(K / Corners, K % Corners) - Start).Length() > 7000.0) All.push_back(K);
			std::vector<int> Free;
			for (int N = 0; N < Crowd; ++N)
			{
				if (Free.empty()) Free = All;
				const int Pick = Rng.Range((int)Free.size()), C = Free[Pick];
				Free[Pick] = Free.back();
				Free.pop_back();
				Rival R;
				R.Number = N;
				R.bZombie = N >= MachinesFor(Crowd);
				if (const int Person = N - MachinesFor(Crowd) - ZombiesFor(Crowd); Person >= 0)
				{
					R.bZombie = false;
					R.Who = Person % Characters;
					R.Type = PersonFor(Person, Level);
				}
				else R.Type = R.bZombie ? ZombieFor(N - MachinesFor(Crowd), ZombiesFor(Crowd), Level) : TypeFor(N, MachinesFor(Crowd), Level);
				R.I = R.BackI = C / Corners;
				R.J = R.BackJ = C % Corners;
				R.At = R.Goal = Spot(R, R.I, R.J);
				R.MaxHealth = R.Health = SpecOf(R).Health * Ability.Health;
				R.Rounds = TTWeapons::Spec(SpecOf(R).Gun).MagSize;
				R.Wait = Rng.Unit() * 4.0;
				Rivals.push_back(R);
			}
			Alive = Crowd;
			Zombies = ZombiesFor(Crowd);

			const int I = NearestLine(Start.X), J = NearestLine(Start.Y);
			for (int K = 0; K < SuppliesFor(Level, Crowd); ++K)
			{
				Supply S = KindFor(K);
				const int A = K == 0 ? Other(I) : K == 1 ? I : Rng.Range(Corners), B = K == 0 ? J : K == 1 ? Other(J) : Rng.Range(Corners);
				S.At = Corner(A, B);
				Supplies.push_back(S);
			}
		}

		void Update(double Seconds)
		{
			for (Carry += Seconds; Carry >= Beat - 1e-9; Carry -= Beat) Step();
		}

		/** A bullet, a blade or a car of the player, or something else. Returns true when it goes down. */
		bool Hurt(int Who, double Damage, int By)
		{
			Rival& R = Rivals[Who];
			if (R.bDead || Damage <= 0.0) return false;
			R.Health -= Damage;
			R.HurtAt = Time;
			if (R.Health > 0.0)
			{
				// Turns on whoever hits it.
				if (By != TheRing && R.FleeUntil < Time && R.Target != By && (R.Target == Nobody || By == Player))
				{
					if (R.Target == Nobody) R.NextShot = std::max(R.NextShot, Time + 0.5 * SpecOf(R).ReactionSeconds * Ability.Reaction);
					R.Target = By;
				}
				return false;
			}
			R.Health = 0.0;
			R.bDead = true;
			R.Speed = 0.0;
			R.Target = Nobody;
			--Alive;
			if (R.bZombie) --Zombies;
			if (By == Player) ++PlayerOut;
			else if (By >= 0) ++Rivals[By].Out;
			Events.push_back({Event::Down, Who, By, false});
			if (Alive == 10) Events.push_back({Event::Ten});
			if (Alive == 1) Events.push_back({Event::Last});
			if (Alive == 0 && Place == 0)
			{
				Place = 1;
				Events.push_back({Event::Won});
			}
			return true;
		}

		/** The player goes down: everybody who still stands is ahead. */
		void PlayerFalls()
		{
			if (Place == 0) Place = Alive + 1;
			bPlayerThere = false;
		}

		/** The player shot: who has nothing better to do comes and looks. */
		void Noise(const Vec2& Where)
		{
			for (Rival& R : Rivals)
				if (!R.bDead && R.Target == Nobody && R.FleeUntil < Time && (R.At - Where).Length() < Ability.Hearing)
				{
					R.Heard = Where;
					R.HeardUntil = Time + 12.0;
				}
		}

		/** Its body cannot get on: back to the pavement. */
		void Stuck(int Who)
		{
			Rival& R = Rivals[Who];
			R.I = NearestLine(R.At.X);
			R.J = NearestLine(R.At.Y);
			R.Goal = Spot(R, R.I, R.J);
			R.HeardUntil = R.FleeUntil = -1.0;
		}

		bool IsOutside(const Vec2& Where) const { return (Where - Circle.Middle).Length() > Circle.Radius; }
		/** Where the player should go: cm to the next circle, 0 = is inside. */
		double WayToRing(const Vec2& Where) const { return std::max(0.0, (Where - Circle.NextMiddle).Length() - Circle.NextRadius); }
		const Skill& GetSkill() const { return Ability; }

		/** How many should still stand: the fights among themselves follow this, so that no match is over at once and none takes forever. */
		double Planned() const
		{
			const double F = std::max(0.0, 1.0 - Time / RingSeconds(Crowd));
			// A thousand thin out faster at first: otherwise far too many would meet in the last small circles.
			return 1.0 + (Crowd - 1.0) * F * (Crowd > 500 ? 0.15 + 0.85 * F : 0.45 + 0.55 * F);
		}

		/** Time for a look into a house: the ring does not call yet. */
		bool HasTime(const Vec2& Where, double Seconds = 0.0) const { return !IsOutside(Where) && (!MustGo(Where) || (!Circle.bCloses && Circle.Left > Seconds)); }

	private:
		TTMaze::Rng Rng = TTMaze::Rng(1);
		Skill Ability = SkillFor(TTStory::NormalLevel);
		double Carry = 0.0;
		Vec2 PlayerWas, PlayerGoes; // cm/s
		int Beats = 0;
		int LastStage = -1;
		struct Turn { int Who; double Until; };
		std::vector<Turn> Turns;

		/** The corner on the other side of the street, or at the end of the block when there is none. */
		static int Other(int K) { return K % 2 ? (K + 1 < Corners ? K + 1 : K - 1) : (K > 0 ? K - 1 : K + 1); }
		/** Not all on the same line. */
		static Vec2 Spot(const Rival& R, int I, int J) { return Corner(I, J) + Vec2((R.Number % 5 - 2) * 45.0, (R.Number / 5 % 5 - 2) * 45.0); }

		void Step()
		{
			Time += Beat;
			++Beats;
			// Which way the player goes. Somebody who comes from the hospital has not walked there.
			const Vec2 Went = PlayerAt - PlayerWas;
			PlayerGoes = Went.Length() > 1500.0 * Beat ? Vec2() : PlayerGoes * 0.7 + Went * (0.3 / Beat);
			PlayerWas = PlayerAt;
			Circle = RingAt(Time, Crowd, Final);
			if (Circle.bCloses && Circle.Stage != LastStage)
			{
				LastStage = Circle.Stage;
				Events.push_back({Event::Closes, Circle.Stage});
			}
			const double Plan = Planned(), Pace = Alive < Plan ? std::max(0.05, 1.0 - 6.0 * (Plan - Alive) / Plan) : std::min(4.0, 1.0 + 6.0 * (Alive - Plan) / Plan);
			for (size_t K = 0; K < Rivals.size(); ++K)
			{
				Rival& R = Rivals[K];
				if (R.bDead) continue;
				if (IsOutside(R.At) && Hurt((int)K, Circle.Hurt * Beat, TheRing)) continue;
				if (Time - R.HurtAt > 8.0) R.Health = std::min(R.MaxHealth, R.Health + 4.0 * Beat);
				if ((Beats + (int)K) % 4 == 0) Look(R);
				if (R.Target != Nobody && !(R.Target >= 0 ? !Rivals[R.Target].bDead : bPlayerThere)) R.Target = Nobody;
				if (R.Target != Nobody) Fight(R, Pace); else Walk(R);
				if (!R.bHeld && R.Speed > 0.0)
				{
					const Vec2 To = R.Goal - R.At;
					const double D = To.Length(), Go = R.Speed * Beat;
					R.At = D <= Go ? R.Goal : R.At + To * (Go / D);
				}
			}
		}

		/** Time to go: beginners wait until the ring is on its way. */
		bool MustGo(const Vec2& Where) const { return (Where - Circle.NextMiddle).Length() > Circle.NextRadius && (Ability.bEarly || Circle.bCloses || IsOutside(Where)); }
		static double RunOf(const Rival& R, const Skill& A) { return std::min(760.0, SpecOf(R).RunSpeed * A.Speed); }
		static double StrollOf(const Rival& R, const Skill& A) { return R.bZombie ? ZombieStroll : A.Stroll; }
		/** The living and the zombies thin out side by side: while there are too many zombies, the others leave each other alone and strike home more often. */
		double Tilt() const
		{
			const double Share = ((double)(Alive - Zombies) * ZombiesFor(Crowd) / (Crowd - ZombiesFor(Crowd)) + 1.0) / (Zombies + 1.0);
			return std::max(0.1, std::min(2.0, Share * Share));
		}
		double HealthOf(int Who) const { return Who == Player ? PlayerHealth : Rivals[Who].Health / Rivals[Who].MaxHealth; }
		const Vec2& PlaceOf(int Who) const { return Who == Player ? PlayerAt : Rivals[Who].At; }

		/** Whom it fights: the nearest one it can see. It keeps its target while nobody is much nearer. */
		void Look(Rival& R)
		{
			if (Time < Ability.Truce || R.FleeUntil > Time) return;
			const double Range = SpecOf(R).SightRange * Ability.Sight;
			const int Before = R.Target;
			double Least = 1e12;
			int Best = Nobody;
			auto Try = [&](int Who, double Weight)
			{
				const Vec2 To = PlaceOf(Who) - R.At;
				// Most of a large crowd are far away: this is the same answer without a square root.
				if (Who != Player && (std::fabs(To.X) > Range || std::fabs(To.Y) > Range)) return;
				const double D = To.Length();
				const double Counts = D * Weight * (Who == Before ? 0.7 : 1.0) * (1.0 - Ability.Weakest * (1.0 - HealthOf(Who)));
				if (D > (Who == Player ? Range * R.Keen : Range) || Counts >= Least) return;
				// Behind its back it notices only who is near.
				if (Who != Before && D > 700.0 && To.Dot(R.Face) < 0.2 * D) return;
				if (Who == Player && R.bHeld ? !R.bSeesPlayer : !Sees(R.At, PlaceOf(Who))) return;
				Least = Counts;
				Best = Who;
			};
			if (bPlayerThere) Try(Player, Ability.PlayerWeight);
			const double Nearer = Zombies > 0 ? std::max(0.3, std::min(1.0, Tilt())) : 1.0;
			for (const Rival& O : Rivals) if (!O.bDead && O.Number != R.Number && !(R.bZombie && O.bZombie)) Try(O.Number, !R.bZombie && O.bZombie ? Nearer : 1.0);
			if (Best == Nobody && Before == Player && bPlayerThere)
			{
				// Lost the player: goes to where they were, or to where they must be soon.
				R.Heard = PlayerAt + PlayerGoes * Ability.Foresee;
				R.HeardUntil = Time + Ability.Memory;
			}
			R.Target = Best;
			if (Best != Nobody && Best != Before) R.NextShot = std::max(R.NextShot, Time + SpecOf(R).ReactionSeconds * Ability.Reaction);
		}

		void Fight(Rival& R, double Pace)
		{
			const TTWeapons::RobberSpec& S = SpecOf(R);
			const TTWeapons::WeaponSpec& W = TTWeapons::Spec(S.Gun);
			const Vec2 To = PlaceOf(R.Target) - R.At;
			const double D = To.Length();
			if (D > 1.0) R.Face = To * (1.0 / D);
			// Badly hurt: away from here, around the next corners. Once, then it stands its ground for a while. Blades do not know fear.
			if (W.MagSize > 0 && D > 500.0 && R.Health < Ability.Flee * R.MaxHealth && R.BraveUntil < Time && !IsOutside(R.At))
			{
				R.Heard = PlaceOf(R.Target);
				R.HeardUntil = -1.0;
				R.FleeUntil = Time + 5.0;
				R.BraveUntil = Time + 20.0;
				R.Target = Nobody;
				R.I = NearestLine(R.At.X);
				R.J = NearestLine(R.At.Y);
				Next(R, true);
				return;
			}
			// Blades and shotguns close in, the others only until they can shoot. Out of the ring everybody runs.
			const double Fires = R.Target == Player ? S.FireRange * R.Keen : S.FireRange;
			const double Wanted = W.MagSize == 0 ? 110.0 : R.Type == RobberType::Shotgunner ? 600.0 : Fires * 0.8;
			R.Speed = 0.0;
			if (IsOutside(R.At))
			{
				R.Goal = Spot(R, R.I, R.J);
				Next(R, true);
			}
			else if (D > Wanted)
			{
				R.Goal = PlaceOf(R.Target);
				R.Speed = S.RunSpeed * Ability.Speed;
				R.I = NearestLine(R.At.X);
				R.J = NearestLine(R.At.Y);
			}
			else if (W.MagSize > 0 && Ability.Dodge > 0.0)
			{
				// From side to side, but not into a house or out of the city.
				const double Side = (Beats / 12 + R.Number) % 2 ? 200.0 : -200.0;
				const Vec2 Step = R.At + Vec2(-R.Face.Y * Side, R.Face.X * Side);
				if (Sees(Step, Step) && std::fabs(Step.X) < TTLogic::HalfExtent && std::fabs(Step.Y) < TTLogic::HalfExtent)
				{
					R.Goal = Step;
					R.Speed = Ability.Dodge;
				}
			}
			if (Time < R.NextShot || Time < Ability.Truce || D > std::max(W.MagSize ? Fires : W.Range, 0.0)) return;
			if (R.Target == Player && W.MagSize > 0 && !MayShoot(R.Number)) return;
			if (W.MagSize > 0 && R.Rounds <= 0)
			{
				R.Rounds = W.MagSize;
				R.NextShot = Time + W.ReloadSeconds * std::max(0.6, Ability.Cadence);
				return;
			}
			if (W.MagSize > 0) --R.Rounds;
			R.NextShot = Time + W.Interval * Ability.Cadence * (W.MagSize ? 2.5 * (0.8 + 0.5 * Rng.Unit()) : 1.0);
			if (R.Target == Player)
			{
				Events.push_back({Event::AtPlayer, R.Number, Player, false});
				return;
			}
			const bool bZombieDown = Rivals[R.Target].bZombie;
			const double Sides = Zombies == 0 ? 1.0 : R.bZombie ? Tilt() : bZombieDown ? 1.0 / Tilt() : std::min(1.0, Tilt());
			const double Chance = std::min(0.95, TTWeapons::HitChance(S, D) * Ability.Accuracy * Pace * Sides);
			double Damage = 0.0;
			for (int P = 0; P < W.Pellets; ++P) if (Rng.Unit() < Chance) Damage += W.Damage * S.DamageScale * Ability.Damage * (W.MagSize > 0 ? Among : 2.0 * Among);
			const int Whom = R.Target;
			Events.push_back({Event::Shot, R.Number, Whom, Damage > 0.0});
			// The better ones know that who fights does not look around: every third of them comes. Zombies come to every noise.
			if (Ability.Follow > 0.0 || (Zombies > 0 && W.MagSize > 0))
				for (Rival& O : Rivals)
					if (!O.bDead && O.Target == Nobody && O.HeardUntil < Time && O.FleeUntil < Time && (O.Number + R.Number) % 3 == 0 && O.Number != Whom && (O.At - R.At).Length() < (O.bZombie ? W.MagSize > 0 ? ZombieEars : 0.0 : Ability.Follow))
					{
						O.Heard = R.At;
						O.HeardUntil = Time + 8.0;
					}
			if (Damage > 0.0) Hurt(Whom, Damage, R.Number);
		}

		/** Only a few shoot at the player at the same time; a turn lasts a moment. */
		bool MayShoot(int Who)
		{
			Turns.erase(std::remove_if(Turns.begin(), Turns.end(), [this](const Turn& T) { return T.Until < Time || Rivals[T.Who].bDead || Rivals[T.Who].Target != Player; }), Turns.end());
			for (const Turn& T : Turns) if (T.Who == Who) return true;
			if ((int)Turns.size() >= Ability.Shooters) return false;
			Turns.push_back({Who, Time + 2.2});
			return true;
		}

		void Walk(Rival& R)
		{
			const bool bHurry = MustGo(R.At) || R.HeardUntil > Time || R.FleeUntil > Time;
			if (R.Wait > 0.0 && !bHurry)
			{
				R.Wait -= Beat;
				R.Speed = 0.0;
				return;
			}
			const Vec2 To = R.Goal - R.At;
			const double D = To.Length();
			if (D < 80.0)
			{
				R.Speed = 0.0;
				if (!bHurry && Rng.Unit() < 0.3) { R.Wait = 0.3 + Rng.Unit() * Ability.Rest; return; }
				Next(R, bHurry);
				return;
			}
			R.Face = To * (1.0 / D);
			R.Speed = bHurry ? RunOf(R, Ability) : StrollOf(R, Ability);
		}

		/** The next corner: into the next circle, away from who hurt it, towards a noise, or anywhere inside but not back. */
		void Next(Rival& R, bool bHurry)
		{
			const bool bOut = MustGo(R.At);
			int I = R.I, J = R.J;
			if (!bOut && R.FleeUntil > Time)
			{
				double Most = -1.0;
				for (int W = 0; W < 4; ++W)
				{
					const int A = R.I + (W == 0) - (W == 1), B = R.J + (W == 2) - (W == 3);
					if (A < 0 || B < 0 || A >= Corners || B >= Corners) continue;
					// Out of sight counts most.
					const Vec2 C = Corner(A, B);
					const double Far = (C - R.Heard).Length() * (Sees(C, R.Heard) ? 1.0 : 2.0);
					if (Far <= Most || (C - Circle.NextMiddle).Length() > Circle.NextRadius) continue;
					Most = Far;
					I = A;
					J = B;
				}
			}
			else if (bOut || R.HeardUntil > Time)
			{
				const Vec2 To = (bOut ? Circle.NextMiddle : R.Heard) - Corner(I, J);
				const bool bAlongX = std::fabs(To.X) > 1000.0 && (std::fabs(To.Y) <= 1000.0 || Rng.Range(2) == 0);
				if (bAlongX) I += To.X > 0 ? 1 : -1;
				else if (std::fabs(To.Y) > 1000.0) J += To.Y > 0 ? 1 : -1;
				else R.HeardUntil = -1.0;
			}
			else
			{
				for (int Try = 0; Try < 6; ++Try)
				{
					const int W = Rng.Range(4), A = R.I + (W == 0) - (W == 1), B = R.J + (W == 2) - (W == 3);
					if (A < 0 || B < 0 || A >= Corners || B >= Corners || (A == R.BackI && B == R.BackJ && Try < 4)) continue;
					if ((Corner(A, B) - Circle.NextMiddle).Length() > Circle.NextRadius * 0.95) continue;
					I = A;
					J = B;
					break;
				}
			}
			I = std::max(0, std::min(Corners - 1, I));
			J = std::max(0, std::min(Corners - 1, J));
			R.BackI = R.I;
			R.BackJ = R.J;
			R.I = I;
			R.J = J;
			R.Goal = Spot(R, I, J);
			R.Speed = bHurry ? RunOf(R, Ability) : StrollOf(R, Ability);
		}
	};

	// ---- the result ----------------------------------------------------------------------------------------------------------
	/** Nobody holds back the clock here: with a slower world for one of them it would be no even match. */
	constexpr bool bTorchBurns = false;
	/** S = the last one standing, A = among the best tenth, B = among the best third. */
	inline TTStory::Rank RankFor(int Place, int Crowd)
	{
		using TTStory::Rank;
		return Place <= 0 ? Rank::None : Place == 1 ? Rank::S : Place * 10 <= Crowd ? Rank::A : Place * 3 <= Crowd ? Rank::B : Rank::C;
	}
	inline int ScoreFor(int Place, int Crowd, int Out, int LevelIndex)
	{
		const int Base = 2000 * (Crowd + 1 - std::max(1, Place)) / Crowd + 100 * Out + (Place == 1 ? 1000 : 0);
		return (int)(TTStory::LevelFor(LevelIndex).Score * (1.0 + 0.5 * CrowdIndex(Crowd)) * Base);
	}
	/** What became of the others: machines are switched off, but not everybody in a large match is a machine. */
	inline const char* OutWord(int Crowd) { return ZombiesFor(Crowd) + PeopleFor(Crowd) > 0 ? "out" : "switched off"; }
	inline std::string ShareText(int Place, int Crowd, int LevelIndex, int Out, const std::string& Clock, int Points)
	{
		const std::string All = std::to_string(Crowd + 1), Rest = std::string(" on ") + TTStory::LevelFor(LevelIndex).Name + ": " + std::to_string(Out) + " " + OutWord(Crowd) + ", " + Clock + ", " + std::to_string(Points) + " points. Can you beat that? #TimeTorch";
		return (Place == 1 ? "I was the last one standing out of " + All : "I took place " + std::to_string(Place) + " out of " + All) + " in the battle royale" + Rest;
	}

	/** For the menu: what a level means here. The mazes and the torch play no part. */
	inline std::string AboutLevel(int LevelIndex, int Crowd)
	{
		static const char* About[TTStory::TierCount] = {
			"They aim badly, stand still to shoot, and leave late for the ring.",
			"They step aside while they shoot, and run when they are badly hurt.",
			"They come to every fight they hear, yours and those of the others.",
			"Quick and tough. They pick whoever is hurt, and that may be you.",
			"Giants that hardly rest, hear everything and prefer you to each other."};
		const int L = std::max(0, std::min(TTStory::LevelCount - 1, LevelIndex));
		return "Level " + std::to_string(L + 1) + " of " + std::to_string(TTStory::LevelCount) + ": you against " + WhoFor(Crowd) + ". " + About[L / TTStory::StepsPerTier] + " " + TTStory::HealthWords(TTStory::LevelFor(L).Own, TTStory::LevelFor(L).Health);
	}

	// ---- what Wick says ------------------------------------------------------------------------------------------------------
	enum class Moment : uint8_t { Open, Ring, Ten, Last, Won, Out, Count };
	/** How many different ones there are. */
	constexpr int TurnsOf(Moment M) { return M == Moment::Open ? 3 : M == Moment::Ring || M == Moment::Out ? 2 : 1; }
	inline std::vector<TTStory::Line> LinesFor(Moment M, int Turn)
	{
		const int T = std::max(0, Turn);
		switch (M)
		{
		case Moment::Open:
			if (T % 3 == 0) return {{"RoyOpen1", "WICK", "It's Wick. Every machine of the Crew is out in the streets tonight, and no two of them are friends. Only one of you gets the hour. Make it you."}};
			if (T % 3 == 1) return {{"RoyOpen2", "WICK", "Same city, same rule. Stay inside the light, stay on your feet, and let them do half of the work."}};
			return {{"RoyOpen3", "WICK", "They have started without you. Look around for a better weapon before one of them finds you."}};
		case Moment::Ring:
			if (T % 2 == 0) return {{"RoyRing1", "WICK", "The ring is closing. Outside of it time runs out, and so do you. Follow the gold marker."}};
			return {{"RoyRing2", "WICK", "The light moves again. Get inside, and keep a wall at your back."}};
		case Moment::Ten: return {{"RoyTen", "WICK", "Ten of them left. The loud ones are gone. These are the careful ones."}};
		case Moment::Last: return {{"RoyLast", "WICK", "One more. Somewhere in this little circle. Breathe, take your time, and finish it."}};
		case Moment::Won:
			return {{"RoyWon1", "WICK", "That's it. Nobody else is standing. The clock says the hour is yours."},
			        {"RoyWon2", "EMBER", "Quiet, all of a sudden. Is it always this quiet when you win, Wick?"}};
		case Moment::Out:
			if (T % 2 == 0) return {{"RoyOut1", "WICK", "You're down. There is no rewind in this one. But there is always another round."}};
			return {{"RoyOut2", "WICK", "So close. Come home. Catch your breath, and go again."}};
		default: return {};
		}
	}
}
