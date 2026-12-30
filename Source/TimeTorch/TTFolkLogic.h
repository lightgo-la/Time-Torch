#pragma once
// People with a task: keepers behind the counters, guests in the houses and characters in the streets. What the shops sell, and money.
// Plain C++ without Unreal headers, also built by Tests/Offline and Tests/Web. site/play/folk.mjs is its port; the tables go to site/play/data.mjs.
// The recordings are made by Scripts/sounds.py from the same words.

#include "TTHouseLogic.h"
#include "TTWardrobeLogic.h"

namespace TTFolk
{
	using TTLogic::Vec2;

	// ---- money: part of the game, never real ---------------------------------------------------------------------------------

	constexpr int StartMoney = 40, MostMoney = 9999;
	constexpr int ForMachine = 5, ForRobbery = 150;
	inline int ForVault(int Level, int Rank) { return 100 + 8 * Level + 15 * Rank; }
	inline int Purse(int Has, int More) { return std::max(0, std::min(MostMoney, Has + More)); }

	// ---- what people wear ----------------------------------------------------------------------------------------------------

	struct Paint { float R = -1.f, G = 0.f, B = 0.f; bool IsSet() const { return R >= 0.f; } };
	struct Worn { const char* Shape = ""; Paint Color; };
	/** Who: 0 anybody, 1 a woman, 2 a man. Cut: 0 sweater, 1 open jacket, 2 short sleeves, 3 suit. Colours that are not set are left to chance. */
	struct Dress
	{
		int Who = 0, Cut = 0;
		Paint Top, Legs, Hair, Cap;
		Worn Things[2];
	};

	// ---- keepers -------------------------------------------------------------------------------------------------------------

	constexpr int Hellos = 3, Thanks = 2;
	struct Keeper
	{
		const char* Voice; // the recordings are <Voice>Hi1 to 3, <Voice>Ty1 and 2, <Voice>No1
		const char* Title;
		const char* Place;
		Dress Look;
		const char* Hi[Hellos];
		const char* Ty[Thanks];
		const char* No;
	};
	inline const Keeper& KeeperOf(TTHouse::Kind K)
	{
		static const Keeper All[TTHouse::Kinds] = {
			{"K_Shop", "CLERK", "CLOTHES SHOP", {1, 0, {.03f, .24f, .24f}, {.03f, .03f, .035f}, {.05f, .025f, .012f}, {}, {{"RoundGlasses", {.6f, .4f, .1f}}, {}}},
			 {"Hi there! Everything on the rack is new.", "Welcome in. That jacket would suit you.", "Looking for something to wear? You're in the right place."},
			 {"Great choice. It looks good on you.", "Thank you, come back soon!"}, "That's a little more than you have, I'm afraid."},
			{"K_Cafe", "BARISTA", "CAFE", {2, 2, {.62f, .60f, .56f}, {.04f, .04f, .05f}, {.10f, .05f, .02f}, {}, {{"Apron", {.03f, .12f, .07f}}, {}}},
			 {"Hey, welcome. The coffee is fresh.", "What can I get you? Something hot, something sweet?", "Take a seat upstairs if you like. It's quieter there."},
			 {"Here you go. Careful, it's hot.", "Enjoy! You'll be running in no time."}, "Ah, that's not quite enough. Next time."},
			{"K_Lobby", "RECEPTION", "LAW OFFICE", {1, 1, {.03f, .04f, .10f}, {.02f, .025f, .05f}, {.33f, .21f, .09f}, {}, {{"Chain", {.85f, .55f, .12f}}, {}}},
			 {"Good day. Do you have an appointment?", "Welcome. Our lawyers are upstairs.", "If the police are after you, we can make a call."},
			 {"Consider it settled.", "A pleasure doing business with you."}, "Our services are not free, I'm afraid."},
			{"K_Store", "STOREKEEPER", "CORNER STORE", {2, 0, {.33f, .05f, .03f}, {.07f, .09f, .15f}, {.22f, .21f, .20f}, {.05f, .05f, .05f}, {{"Apron", {.16f, .09f, .04f}}, {}}},
			 {"Need supplies? I've got supplies.", "Tools, parts, rounds. No questions asked.", "Watch your step. The good stuff is upstairs."},
			 {"Good stuff. Use it well.", "Deal. Stay sharp out there."}, "Come back when you've got the money."},
			{"K_Hospital", "NURSE", "HOSPITAL", {1, 2, {.16f, .42f, .44f}, {.16f, .42f, .44f}, {.012f, .009f, .008f}, {}, {{}, {}}},
			 {"Hello, are you hurt? Let me see.", "You look like you had a rough day.", "The ward is upstairs. Please be quiet there."},
			 {"There, much better. Be careful out there.", "Hold still. All done."}, "I'm sorry, somebody has to pay for the bandages."},
			{"K_Station", "DESK OFFICER", "POLICE STATION", {2, 0, {.018f, .035f, .105f}, {.012f, .016f, .034f}, {.05f, .025f, .012f}, {.02f, .035f, .11f}, {{}, {}}},
			 {"Police station. State your business.", "Paying a fine? Then we can forget about it.", "No running in here, please."},
			 {"Paid in full. Stay out of trouble.", "All right. You're free to go."}, "That does not cover it."}};
		return All[static_cast<int>(K)];
	}

	// ---- wares ---------------------------------------------------------------------------------------------------------------

	enum class Ware : unsigned char { Clothes, Coffee, Meal, Kit, Rounds, Torch, Police, Treatment, Pills, Vitamins, Upgrade };
	/** Which: the clothing item, the weapon the rounds are for, or the upgrade. Amount: rounds, health or seconds. */
	struct Offer
	{
		Ware What = Ware::Torch;
		int Which = 0, Price = 0, Amount = 0;
		const char* Name = "";
		const char* About = "";
	};
	constexpr double Quick = 1.25; // so much faster somebody runs after a coffee
	constexpr double Tough = 0.5;  // so much of the damage is left with painkillers
	constexpr int PriceOf(int Item) { return 80 + Item * 13 % 6 * 25; }

	// Upgrades stay for good. Two bits for each kind: how many steps the player has bought.
	constexpr int Wick = 0, Vest = 1, UpgradeKinds = 2, UpgradeSteps = 3;
	constexpr double WickSeconds = 0.5; // so much longer the full torch burns with every step
	constexpr double VestHealth = 10.0; // so much more health
	constexpr int StepOf(int Upgrades, int Which) { return Upgrades >> 2 * Which & 3; }
	constexpr int UpgradePrice(int Step) { return 250 * (Step + 1); }
	constexpr int Upgraded(int Upgrades, int Which) { return StepOf(Upgrades, Which) < UpgradeSteps ? Upgrades + (1 << 2 * Which) : Upgrades; }
	/** What a saved number may be. */
	constexpr int CheckedUpgrades(int Upgrades) { return Upgrades < 0 || Upgrades >> 2 * UpgradeKinds ? 0 : Upgrades; }
	/** So much of the torch burns in one second, of 1 without the upgrade. */
	constexpr double BurnScale(int Upgrades, double BurnSeconds) { return BurnSeconds / (BurnSeconds + WickSeconds * StepOf(Upgrades, Wick)); }

	/** What is on the counter. Shop: the number of the house. bArmed: not in explorer mode. Found: a bit for each clothing item the player has. */
	inline std::vector<Offer> OffersOf(TTHouse::Kind K, int Shop, bool bArmed, int Wanted, unsigned Found, int Upgrades = 0)
	{
		std::vector<Offer> All;
		const auto Clothes = [&](int Most, int From, bool bLost) {
			for (int N = 0; N < TTWardrobe::ItemCount && Most > 0; ++N)
			{
				const int Item = (Shop * 5 + From + N * 7) % TTWardrobe::ItemCount;
				if (Found >> Item & 1u) continue;
				All.push_back({Ware::Clothes, Item, bLost ? 35 : PriceOf(Item), 0, "", bLost ? "Lost and found. Nobody has asked for it." : "You put it on at once, and it is yours for good."});
				--Most;
			}
		};
		const Offer Oil{Ware::Torch, 0, 25, 0, "TORCH OIL", "The Time Torch is full again."};
		const auto Better = [&](int Which, const char* Name, const char* About) {
			if (const int Step = StepOf(Upgrades, Which); Step < UpgradeSteps) All.push_back({Ware::Upgrade, Which, UpgradePrice(Step), Step + 1, Name, About});
		};
		const int Stars = std::max(1, Wanted);
		switch (K)
		{
		case TTHouse::Kind::Shop:
			Clothes(3, 0, false);
			break;
		case TTHouse::Kind::Cafe:
			All.push_back({Ware::Coffee, 0, 15, 90, "COFFEE", "You run a quarter faster for 90 seconds."});
			if (bArmed) All.push_back({Ware::Meal, 0, 20, 40, "SANDWICH", "+40 health."});
			break;
		case TTHouse::Kind::Lobby:
			if (bArmed) All.push_back({Ware::Police, 0, 70 * Stars, 0, "LAWYER", "One call, and the police stop looking for you."});
			break;
		case TTHouse::Kind::Store:
			if (bArmed)
			{
				All.push_back({Ware::Kit, 0, 25, 50, "FIRST-AID KIT", "+50 health."});
				// Every store has rockets and grenades, and one half of the other rounds or the other half.
				if (Shop % 2) All.push_back({Ware::Rounds, 1, 45, 60, "SMG ROUNDS", "60 rounds. The first box comes with the weapon."});
				else All.push_back({Ware::Rounds, 2, 45, 16, "SHOTGUN SHELLS", "16 shells. The first box comes with the weapon."});
				if (Shop % 2) All.push_back({Ware::Rounds, 3, 60, 50, "RIFLE ROUNDS", "50 rounds. The first box comes with the weapon."});
				else All.push_back({Ware::Rounds, 6, 80, 10, "SNIPER ROUNDS", "10 rounds. The first box comes with the rifle and its telescope."});
				All.push_back({Ware::Rounds, 5, 90, 1, "ROCKET", "For the bazooka, which comes with the first one."});
				All.push_back({Ware::Rounds, 4, 60, 2, "GRENADES", "Two of them, to throw. They burst after two seconds."});
			}
			Better(Wick, "LONGER WICK", "The Time Torch burns half a second longer, for good. There are three steps.");
			break;
		case TTHouse::Kind::Hospital:
			if (bArmed)
			{
				All.push_back({Ware::Treatment, 0, 40, 0, "TREATMENT", "Full health."});
				All.push_back({Ware::Pills, 0, 30, 90, "PAINKILLERS", "Half of the damage for 90 seconds."});
			}
			All.push_back({Ware::Vitamins, 0, 25, 180, "VITAMINS", "You run a quarter faster for three minutes."});
			return All;
		default:
			if (bArmed)
			{
				All.push_back({Ware::Police, 0, 45 * Stars, 0, "PAY THE FINE", "The police stop looking for you."});
				Better(Vest, "BETTER VEST", "10 more health, for good. There are three steps. Not in a battle royale.");
			}
			Clothes(1, 3, true);
			return All;
		}
		All.push_back(Oil);
		return All;
	}
	/** What can be carried away in the bag instead of being used at the counter; -1 = nothing of the kind. */
	constexpr int GoodOf(Ware W)
	{
		switch (W)
		{
		case Ware::Kit: return static_cast<int>(TTBag::Good::Kit);
		case Ware::Meal: return static_cast<int>(TTBag::Good::Meal);
		case Ware::Pills: return static_cast<int>(TTBag::Good::Pills);
		case Ware::Coffee: return static_cast<int>(TTBag::Good::Coffee);
		case Ware::Vitamins: return static_cast<int>(TTBag::Good::Vitamins);
		case Ware::Torch: return static_cast<int>(TTBag::Good::Oil);
		default: return -1;
		}
	}
	/** Why somebody would pay for nothing; empty = it is of use. Health and Torch: shares from 0 to 1. */
	inline const char* Useless(Ware What, double Health, double Torch, int Wanted)
	{
		switch (What)
		{
		case Ware::Meal: case Ware::Kit: case Ware::Treatment: return Health >= 0.995 ? "You are not hurt." : "";
		case Ware::Torch: return Torch >= 0.995 ? "Your torch is full." : "";
		case Ware::Police: return Wanted <= 0 ? "The police are not looking for you." : "";
		default: return "";
		}
	}

	// ---- characters in the streets ---------------------------------------------------------------------------------------------

	enum class Role : unsigned char { Citizen, Jogger, Tourist, Worker, Elder, Courier, Office, Busker };
	constexpr int Roles = 8, Lines = 3;
	struct Character
	{
		const char* Voice; // the recordings are <Voice>W1 to 3 for a woman and <Voice>M1 to 3 for a man
		const char* Title;
		double Pace;       // cm per second
		Dress Look;
		const char* Woman[Lines];
		const char* Man[Lines];
	};
	inline const Character& CharacterOf(Role R)
	{
		static const Character All[Roles] = {
			{"N_Citizen", "PASSER-BY", 160.0, {},
			 {"Hello! Lovely day, right?", "What is that light you carry?", "All the houses are open today. Even upstairs."},
			 {"Hey, how are you doing?", "They say machines guard that maze over there.", "Nice outfit. Where did you get it?"}},
			{"N_Jogger", "JOGGER", 380.0, {0, 2, {.65f, .20f, .02f}, {.02f, .02f, .025f}, {}, {}, {{"Headphones", {.62f, .60f, .56f}}, {}}},
			 {"Can't stop, best time today!", "One more lap around the block!", "Come on, run with me!"},
			 {"Hey! Keep moving!", "Five blocks down, five to go!", "Coffee makes you faster. Trust me."}},
			{"N_Tourist", "TOURIST", 110.0, {0, 2, {.55f, .36f, .04f}, {.37f, .27f, .15f}, {}, {.62f, .60f, .56f}, {{"Shades", {.02f, .02f, .022f}}, {"Backpack", {.40f, .06f, .03f}}}},
			 {"Oh wow, look at these towers!", "Excuse me, where is the old clock?", "Smile! This one is for my album."},
			 {"I think I am holding the map upside down.", "Is that maze on the tour?", "Best holiday in years."}},
			{"N_Worker", "WORKER", 140.0, {0, 0, {.10f, .12f, .15f}, {.05f, .07f, .12f}, {}, {}, {{"HardHat", {.75f, .50f, .03f}}, {"LifeJacket", {.80f, .24f, .01f}}}},
			 {"Careful, wet paint.", "We are fixing this street until Friday.", "The hardware store has everything. Really everything."},
			 {"Mind your step, please.", "Ten more windows, then lunch.", "Somebody shoots holes into walls, and I fill them."}},
			{"N_Elder", "NEIGHBOUR", 90.0, {0, 1, {.18f, .13f, .09f}, {.12f, .11f, .10f}, {.50f, .49f, .47f}, {}, {{"RoundGlasses", {.35f, .28f, .15f}}, {"Scarf", {.20f, .05f, .08f}}}},
			 {"Oh, hello, dear. Take your time.", "In my day the clocks went slower.", "You remind me of somebody I used to know."},
			 {"No hurry. Time is all we have.", "Old Wick? He used to repair my watch.", "These knees do not like stairs."}},
			{"N_Courier", "COURIER", 290.0, {0, 0, {.42f, .04f, .03f}, {.03f, .03f, .035f}, {}, {.42f, .04f, .03f}, {{"Backpack", {.42f, .04f, .03f}}, {}}},
			 {"Sorry, late delivery!", "Second floor again. Always the second floor.", "If you find a parcel, it is mine!"},
			 {"Coming through!", "Three stops in four minutes. Easy.", "No time to talk!"}},
			{"N_Office", "OFFICE WORKER", 190.0, {0, 3, {.05f, .055f, .07f}, {.05f, .055f, .07f}, {}, {}, {{}, {}}},
			 {"I have a meeting in five minutes.", "Good lawyers are worth every dollar.", "No, sell it. Sell it now."},
			 {"Time is money, my friend.", "The bank says the vault is safe. We shall see.", "One coin? Worth how much?"}},
			{"N_Busker", "STREET MUSICIAN", 0.0, {2, 1, {.10f, .05f, .03f}, {.03f, .045f, .09f}, {.10f, .05f, .02f}, {}, {{"TopHat", {.03f, .03f, .035f}}, {"Guitar", {.42f, .20f, .06f}}}},
			 {"", "", ""},
			 {"Any requests? I know four songs.", "Thanks for listening. Stay as long as you like.", "Much obliged! This one is for you."}}};
		return All[static_cast<int>(R)];
	}
	/** The role of a passer-by, for a number that goes up with every new one. */
	inline Role RoleOf(int Number)
	{
		constexpr Role Turn[20] = {Role::Citizen, Role::Office, Role::Jogger, Role::Citizen, Role::Tourist, Role::Courier, Role::Citizen, Role::Elder, Role::Office, Role::Citizen,
			Role::Worker, Role::Tourist, Role::Citizen, Role::Jogger, Role::Office, Role::Citizen, Role::Courier, Role::Elder, Role::Citizen, Role::Tourist};
		return Turn[((Number % 20) + 20) % 20];
	}
	constexpr double TalkReach = 220.0; // so near somebody has to be
	constexpr double CounterReach = 190.0;

	// ---- guests ----------------------------------------------------------------------------------------------------------------

	/** So many are on a floor. Higher up there is nobody on every fourth one. */
	inline int Guests(TTHouse::Kind K, int Level)
	{
		if (Level > 1) { const int At = (Level + static_cast<int>(K)) % 4; return At == 0 ? 0 : At == 1 ? 2 : 1; }
		constexpr int Down[TTHouse::Kinds] = {2, 3, 1, 1, 2, 1}, Up[TTHouse::Kinds] = {1, 2, 2, 1, 1, 1};
		return (Level ? Up : Down)[static_cast<int>(K)];
	}
	inline Role GuestOf(TTHouse::Kind K, int Number)
	{
		constexpr Role Who[TTHouse::Kinds][3] = {
			{Role::Citizen, Role::Tourist, Role::Citizen}, {Role::Office, Role::Citizen, Role::Tourist}, {Role::Office, Role::Citizen, Role::Office},
			{Role::Worker, Role::Citizen, Role::Worker}, {Role::Elder, Role::Citizen, Role::Elder}, {Role::Tourist, Role::Citizen, Role::Office}};
		return Who[static_cast<int>(K)][((Number % 3) + 3) % 3];
	}
	/** Where a street musician stands: on the pavement in front of a park, with the back to the trees. */
	inline TTHouse::Post BuskerAt(int BI, int BJ)
	{
		const std::vector<Vec2> Loop = TTLogic::BlockLoop(BI, BJ);
		const int Side = (BI * 3 + BJ) % 4;
		const Vec2 A = Loop[Side], B = Loop[(Side + 1) % 4], Mid = (Loop[0] + Loop[2]) * 0.5, Walk = A * 0.42 + B * 0.58, Edge = (A + B) * 0.5 - Mid;
		const double Long = Edge.Length();
		const Vec2 Out = Edge * (1.0 / Long);
		return {Walk - Out * 60.0, Walk + Out * 60.0, std::fabs(Out.X) > std::fabs(Out.Y) ? (Out.X > 0.0 ? 0 : 2) : (Out.Y > 0.0 ? 1 : 3)};
	}
	/** The air of the rooms: voices of guests, machines of a ward, a radio far away. */
	inline const char* AirOf(TTHouse::Kind K)
	{
		constexpr const char* All[TTHouse::Kinds] = {"", "A_Cafe", "A_Office", "", "A_Hospital", "A_Station"};
		return All[static_cast<int>(K)];
	}
	inline const char* MusicOf(TTHouse::Kind K)
	{
		constexpr const char* All[TTHouse::Kinds] = {"M_Shop", "M_Cafe", "M_Lobby", "M_Store", "M_Hospital", "M_Station"};
		return All[static_cast<int>(K)];
	}
}
