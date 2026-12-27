// Who calls out in the world, and how often: machines, zombies, the people of a battle royale, police, passers-by and the player.
// Plain C++ without Unreal headers. The table goes to site/play/data.mjs; the recordings <Name>1 to <Name>Count are made by Scripts/sounds.py.
#pragma once

#include <string>
#include <vector>

namespace TTCalls
{
	/** What is said at one moment. Gap: seconds until somebody with the same voice says something of it again. */
	struct Moment { const char* Name; int Count; double Gap; };
	struct Group { std::string Name; int Count; double Gap; };

	// ---- machines: every kind has a voice of its own, in the order of TTWeapons::RobberType ------------------------------------
	constexpr int BotVoices = 5;
	/** The ones with pistols speak like the player: B_ like Ember, BM_ like a man. */
	inline const char* BotVoice(int Type)
	{
		static const char* All[BotVoices] = {"B_", "BS_", "BR_", "BK_", "BG_"};
		return All[Type >= 0 && Type < BotVoices ? Type : 0];
	}
	inline const std::vector<Moment>& BotMoments()
	{
		static const std::vector<Moment> All = {{"Seen", 4, 6}, {"Lost", 2, 12}, {"Down", 2, 6}, {"Hurt", 3, 7}, {"Fire", 3, 9}, {"Idle", 3, 14}, {"Kin", 2, 12}};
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
			Add("P_", {{"Halt", 10, 9}, {"Lost", 4, 12}, {"Got", 3, 0}, {"Fire", 3, 10}});
			Add("C_", {{"Fear", 16, 7}});
			// The player: hit, down, and out of breath after a long run. H_ is Ember, HM_ the man.
			for (const char* Voice : {"H_", "HM_"}) Add(Voice, {{"Hurt", 4, 2}, {"Down", 2, 0}, {"Breath", 2, 9}});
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
