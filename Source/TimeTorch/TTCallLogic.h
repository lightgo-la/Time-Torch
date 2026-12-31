// Who calls out in the world, and how often: machines, zombies, the people of a battle royale, police, passers-by and the player.
// Plain C++ without Unreal headers. The table goes to site/play/data.mjs; the recordings <Name>1 to <Name>Count are made by Scripts/sounds.py.
#pragma once

#include "TTFolkLogic.h"
#include <string>
#include <vector>

namespace TTCalls
{
	/** What is said at one moment. Gap: seconds until somebody with the same voice says something of it again. */
	struct Moment { const char* Name; int Count; double Gap; };
	struct Group { std::string Name; int Count; double Gap; };

	// ---- machines: every kind has a voice of its own, in the order of TTWeapons::RobberType ------------------------------------
	constexpr int BotVoices = 5;
	/** The special kinds speak like the one whose weapon they carry or whose work they do. */
	constexpr int SpeaksLike(int Type) { return Type == 5 ? 2 : Type == 6 ? 1 : Type >= 0 && Type < BotVoices ? Type : 0; }
	/** The ones with pistols speak like the player: B_ like Ember, BM_ like a man. */
	inline const char* BotVoice(int Type)
	{
		static const char* All[BotVoices] = {"B_", "BS_", "BR_", "BK_", "BG_"};
		return All[SpeaksLike(Type)];
	}
	inline const std::vector<Moment>& BotMoments()
	{
		static const std::vector<Moment> All = {{"Seen", 4, 6}, {"Lost", 2, 12}, {"Down", 2, 6}, {"Hurt", 3, 7}, {"Fire", 3, 9}, {"Idle", 3, 14}, {"Kin", 2, 12}, {"Wall", 2, 16}};
		return All;
	}
	// ---- zombies: men and women; Say is what they talk in their sleep -----------------------------------------------------------
	inline const char* ZombieVoice(bool bWoman) { return bWoman ? "ZW_" : "Z_"; }
	inline const std::vector<Moment>& ZombieMoments()
	{
		static const std::vector<Moment> All = {{"Moan", 8, 3}, {"Say", 8, 9}, {"Seen", 5, 4}, {"Hurt", 3, 2}, {"Grab", 3, 2}, {"Down", 4, 2}};
		return All;
	}
	// ---- the people among 1500 rivals, in the order of TTRoyale::CharacterFor ----------------------------------------------------
	constexpr int PersonVoices = 12;
	inline std::string PersonVoice(int Who) { return "R" + std::to_string(Who) + "_"; }
	inline const std::vector<Moment>& PersonMoments()
	{
		static const std::vector<Moment> All = {{"Seen", 2, 6}, {"Hurt", 2, 5}, {"Down", 2, 3}, {"Fire", 1, 11}, {"Won", 1, 9}};
		return All;
	}
	// ---- everybody in the streets has a voice: <role><W or M>, and the keepers of the houses. Boom: something burst or a wall fell close by ----
	inline std::string StreetVoice(TTFolk::Role R, bool bWoman) { return std::string(TTFolk::CharacterOf(R).Voice) + (bWoman ? "W" : "M"); }
	inline const std::vector<Moment>& StreetMoments()
	{
		static const std::vector<Moment> All = {{"Fear", 2, 9}, {"Hurt", 2, 4}, {"Down", 1, 4}, {"Boom", 1, 15}, {"Pass", 2, 40}};
		return All;
	}
	/** Wall: a wall of their own house fell. */
	inline const std::vector<Moment>& KeeperMoments()
	{
		static const std::vector<Moment> All = {{"Fear", 2, 9}, {"Hurt", 2, 4}, {"Down", 1, 4}, {"Wall", 1, 25}};
		return All;
	}
	/** P_ and C_: officers, and shouts anybody could utter; the last letter says whether a woman or a man does. */
	inline std::string BySex(const char* Name, bool bWoman) { return std::string(Name) + (bWoman ? "W" : "M"); }
	/** In a fright somebody uses words of their own so often (0 to 1), otherwise one of the shouts for all. */
	constexpr double OwnFear = 0.6;
	/** Seconds: a blast or a falling wall is what people shout about for so long; cm: and so far away. */
	constexpr double BoomFor = 1.2, BoomReach = 3500.0;
	/** Somebody has a word for the player who passes: every so many seconds, from so near (cm). Officers on patrol are heard from farther away. */
	constexpr double PassLeast = 9.0, PassMost = 22.0, PassReach = 330.0, ChatReach = 700.0, PassAgain = 60.0;
	/** The player comments a wall that fell, a throw, a change of the magazine: so often (0 to 1). */
	constexpr double BreakShare = 0.5, ThrowShare = 0.6, ReloadShare = 0.25;
	/** cm: a machine this near a wall of the maze that falls has something to say about it, the player as well. */
	constexpr double WallRange = 1800.0, BreakRange = 1200.0;
	/** So often a bullet that hits metal or thick glass whines away (0 to 1). */
	constexpr double GlanceShare = 0.2;

	/** So often one that could say something does (0 to 1): shooting and being hit happen all the time. */
	constexpr double FireShare = 0.2, HurtShare = 0.6, SayShare = 0.35, KinShare = 0.6;
	/** A machine on patrol talks to itself after so many seconds, a zombie moans. */
	constexpr double IdleLeast = 9.0, IdleMost = 24.0, MoanLeast = 5.0, MoanMost = 14.0;
	/** cm: another machine this near says something when one falls, and nobody is heard from farther away than Ears. */
	constexpr double KinRange = 2500.0, Ears = 3000.0;

	/** Everything that can be said. */
	inline const std::vector<Group>& All()
	{
		static const std::vector<Group> Table = []
		{
			std::vector<Group> Out;
			const auto Add = [&Out](const std::string& Voice, const std::vector<Moment>& Moments) { for (const Moment& M : Moments) Out.push_back({Voice + M.Name, M.Count, M.Gap}); };
			for (int T = 0; T < BotVoices; ++T) Add(BotVoice(T), BotMoments());
			Add("BM_", BotMoments());
			Add(ZombieVoice(false), ZombieMoments());
			Add(ZombieVoice(true), ZombieMoments());
			for (int W = 0; W < PersonVoices; ++W) Add(PersonVoice(W), PersonMoments());
			for (int R = 0; R < TTFolk::Roles; ++R) for (const bool bWoman : {true, false})
			{
				if (!bWoman || TTFolk::CharacterOf(static_cast<TTFolk::Role>(R)).Woman[0][0]) Add(StreetVoice(static_cast<TTFolk::Role>(R), bWoman), StreetMoments());
			}
			for (int K = 0; K < TTHouse::Kinds; ++K) Add(TTFolk::KeeperOf(static_cast<TTHouse::Kind>(K)).Voice, KeeperMoments());
			Add("P_", {{"HaltW", 4, 9}, {"HaltM", 6, 9}, {"LostW", 2, 12}, {"LostM", 2, 12}, {"GotW", 2, 0}, {"GotM", 2, 0}, {"FireW", 2, 10}, {"FireM", 2, 10}, {"HurtW", 2, 5}, {"HurtM", 2, 5},
				{"DownW", 1, 5}, {"DownM", 1, 5}, {"BoomW", 1, 15}, {"BoomM", 1, 15}, {"ChatW", 3, 30}, {"ChatM", 3, 30}});
			Add("C_", {{"FearW", 7, 7}, {"FearM", 9, 7}});
			// The player: hit, down, out of breath after a long run; a grenade flies, a wall fell, the weapon is loaded. H_ is Ember, HM_ the man.
			for (const char* Voice : {"H_", "HM_"}) Add(Voice, {{"Hurt", 4, 2}, {"Down", 2, 0}, {"Breath", 2, 9}, {"Throw", 3, 6}, {"Break", 3, 14}, {"Reload", 2, 25}});
			return Out;
		}();
		return Table;
	}
	inline const Group* Find(const std::string& Name)
	{
		for (const Group& G : All()) if (G.Name == Name) return &G;
		return nullptr;
	}
	/** Who may speak at the same time: 0 machines, people and police, 1 zombies, 2 the player. */
	inline int ChannelOf(const std::string& Name) { return Name[0] == 'Z' ? 1 : Name[0] == 'H' ? 2 : 0; }
}
