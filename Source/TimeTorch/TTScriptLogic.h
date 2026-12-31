#pragma once

// The scripts of everybody who is not part of the campaign: a name and a story in two parts for each of the people in the streets,
// behind the counters and on patrol, the first words of the people of a battle royale, and what machines say to each other.
// They all live in the same minute, seven past seven, and each of them knows a small piece of why.
// Plain C++ without Unreal headers; the tables go to site/play/data.mjs. The recordings are made by Scripts/sounds.py from the same words.

#include "TTFolkLogic.h"

namespace TTScript
{
	/** First: <Voice>Who1. Asked: what the player wants to know then. Second: <Voice>Who2. Again: <Voice>Who3, for somebody who has heard it all. */
	struct Story
	{
		const char* Voice;
		const char* Name;
		const char* First;
		const char* Asked;
		const char* Second;
		const char* Again;
	};
	constexpr int Street = 15, Counter = 6, Patrol = 2, Stories = Street + Counter + Patrol;
	constexpr const char* WhoAreYou = "Who are you?";
	/** Dollars for the first time one has listened to somebody to the end. */
	constexpr int ForListening = 10;

	inline const Story& StoryOf(int N)
	{
		static const Story All[Stories] = {
			{"N_CitizenW", "NADIA", "Nadia. I sell umbrellas, in a city where it never rains.", "Why umbrellas, then?",
			 "My grandmother ordered them. Nine hundred. One day the clocks move on, she said, and then the weather does, too.", "Still no rain. But I looked up today."},
			{"N_CitizenM", "BEN", "Ben. I walk my dog. He is not here, I know. We take turns.", "Where is the dog now?",
			 "With the machine from the corner. It throws the ball for nine hours a day. Nobody was ever so good to him.", "The dog says hello. In his way."},
			{"N_JoggerW", "KIM", "Kim! Thirty seconds, or my pulse drops. I run from seven to eight. But it never gets eight!", "How far have you run?",
			 "Once around the world, says my watch. I could stop. But what if eight comes, and I am not there?", "You again! Keep up, keep up!"},
			{"N_JoggerM", "TOM", "Tom. My heart stood still once, when I was forty. Now I run away from it.", "Is it working?",
			 "It is slower than me. And when your light goes by, it does not move at all.", "Still faster than my heart!"},
			{"N_TouristW", "HANNA", "Hanna, from Oslo. I came for a weekend. That was, let me see, eleven weekends ago.", "Why don't you go home?",
			 "My flight leaves at eight past seven. The board says: on time. It has said so the whole time.", "My flight is still on time. Isn't that nice?"},
			{"N_TouristM", "LUIS", "Luis. I collect clocks. I take a picture of every one that stands still.", "How many have you got?",
			 "All of them. And they all show the same time. Do you know what that is? The longest minute in the world.", "Clock number two hundred. Guess what it says."},
			{"N_WorkerW", "PETRA", "Petra. I paint this city. When I am done at one end, I begin again at the other.", "Does anybody notice?",
			 "One old lady, on a sixth floor. She waves every time. So I always paint her window last, and slowly.", "Mind the paint. It is always wet somewhere."},
			{"N_WorkerM", "OMAR", "Omar. I fill holes. In walls, mostly. There is always work.", "Did you ever find something in a wall?",
			 "A letter. Back at eight, it says. No name. I put it back in, and I left the plaster a little soft.", "Ah, there you are. Mind the plaster."},
			{"N_ElderW", "EDITH", "Edith, dear. I was a dancer. You cannot see it now, but the floor remembers.", "Would you dance again?",
			 "Every evening, with the machine from the corner. It counts so beautifully. One, two, three. One, two, three.", "There you are, dear. I kept a dance for you."},
			{"N_ElderM", "WALTER", "Walter. I taught in this street for forty years. Half of the police were bad at sums.", "And the other half?",
			 "They became lawyers. But all of them still say good morning to me. That is a good mark.", "Good morning. Sit up straight."},
			{"N_CourierW", "ZOE", "Zoe. I have one parcel that I cannot deliver. Seventh floor. There is no name on the bell.", "What is in it?",
			 "It ticks, and it is warm. It is for whoever comes after me, says the label. I think I will keep it a little longer.", "Nobody home on the seventh floor. As always."},
			{"N_CourierM", "JONAS", "Jonas. Fourteen parcels an hour. My last break was a sandwich, in two thousand nine.", "Take a break now.",
			 "Now? Right now? Huh. The air smells of bread here. I never noticed. Right. Nine more stops!", "I smelled the bread again! Got to go!"},
			{"N_OfficeW", "CLAIRE", "Claire. I insure things that cannot happen. Stolen hours, for example. That was a mistake.", "Did you have to pay?",
			 "Nine million claims, and each of them says the same. I looked at the clock, and somebody I love was gone.", "No, that is not covered. But I understand."},
			{"N_OfficeM", "VICTOR", "Victor. I keep the second key of the bank. In nineteen years nobody has asked me for it.", "May I have it?",
			 "See, that is how it is done! But no. It is the key of the coffee kitchen. They only told me last week.", "The kitchen is open, if you need it."},
			{"N_BuskerM", "FOUR SONGS", "They call me Four Songs. I know five. But the fifth one makes people cry.", "Play me the fifth one.",
			 "It is about a light that burns for one minute. Somebody with a torch paid me for it once. With a third of a coin.", "Four songs. The fifth is still yours."},

			{"K_Shop", "MIRA", "Mira. I sew the hats myself. Each of them is for somebody who has not come in yet.", "How do you know the size?",
			 "I dream it. Last night it was a helmet, for the moon. So somebody has a long way to go.", "Back again? I dreamed of your size."},
			{"K_Cafe", "LEO", "Leo. The cup at the window is for a man called Wick. He ordered it forty years ago.", "Is it still warm?",
			 "That is the strange thing. It is always warm. So I never wash it, and I never charge him.", "The usual? The cup at the window is still warm."},
			{"K_Lobby", "DOCTOR SAND", "Doctor Sand. I defend machines, too. I only followed the order, they say. So do all my clients.", "Do you ever win?",
			 "Once. One of them had carried an old lady's shopping. Who gave you that order, asked the judge. Nobody, it said. Case closed.", "If it ticks, it has rights. Remember that."},
			{"K_Store", "GUS", "Gus. I sold the first torch in this city. To a boy with oil on his hands and no money.", "Was that Wick?",
			 "I pay in hours, he said. I laughed. And you know what? I am ninety-one, and my knees are fine.", "Hours or dollars. I take both."},
			{"K_Hospital", "NURSE AMAL", "Amal. Nobody has died here since seven past seven. And nobody was born.", "Is that good or bad?",
			 "Room four has been waiting for her baby for forty years. It kicks, she says. So whatever you do with that clock, hurry.", "Room four has asked about you."},
			{"K_Station", "SERGEANT HALE", "Sergeant Hale. Thirty years at this desk. People bring what they have found. Keys. Hats. Afternoons.", "Somebody found an afternoon?",
			 "A Tuesday. Nobody ever asked for it. Now and then I open the drawer, and it smells of summer.", "Nothing new in the drawer."},

			{"P_W", "UNIT SEVEN", "They call me Seven. I was on guard at the clock tower, on the evening when it stopped.", "What did you see?",
			 "Two people and a light. I should have stopped them. But one of them was crying, so I looked at my watch. It still shows that time.", "Evening. I have seen nothing. As always."},
			{"P_M", "OFFICER DUNN", "Officer Dunn. I have written eleven tickets about you. I keep them at home, in an album.", "In an album?",
			 "My daughter wants to know how every chase ends. They got away, I tell her. And then she sleeps so well.", "Drive carefully. The album is almost full."}};
		return All[N < 0 ? 0 : N >= Stories ? Stories - 1 : N];
	}
	/** The story of somebody in the street; -1 for a role that is only played by men. */
	inline int StoryFor(TTFolk::Role R, bool bWoman)
	{
		return R == TTFolk::Role::Busker ? bWoman ? -1 : Street - 1 : static_cast<int>(R) * 2 + (bWoman ? 0 : 1);
	}
	inline int StoryAt(TTHouse::Kind K) { return Street + static_cast<int>(K); }
	inline int StoryOnPatrol(bool bWoman) { return Street + Counter + (bWoman ? 0 : 1); }
	/** Where one meets those whose story is still missing. */
	inline const char* WhereIs(int N)
	{
		return N >= Street + Counter ? "On patrol, as long as nobody is after you" : N >= Street ? TTFolk::KeeperOf(static_cast<TTHouse::Kind>(N - Street)).Place
			: TTFolk::CharacterOf(static_cast<TTFolk::Role>(N / 2)).Title;
	}

	// ---- the people of a battle royale -----------------------------------------------------------------------------------------

	/** What each of the twelve calls out at the beginning, in the order of TTRoyale::CharacterFor: R<number>_Intro. */
	inline const char* IntroOf(int Who)
	{
		static const char* All[12] = {
			"Is this thing loaded? Okay. Okay. Hi, everybody!", "Catch me, and you can have my shoes!", "So many machines to fix. And I brought the big wrench.", "Quiet now. The wind tells me everything.",
			"Meet the locals, said the brochure!", "One of us survives. I did the sums twice.", "Careful, dears. I have raised five boys.", "Special delivery for everybody!",
			"I buy your place in the final. Name your price.", "We are live! Hello to all twelve of you!", "Today on the menu: you, well done.", "This will sting a little."};
		return All[(Who % 12 + 12) % 12];
	}
	/** Seconds after the start, seconds between two of them, how many, and how near (cm). Nobody begins nearer than 70 m: a voice comes from their side, but from IntroHeard cm. */
	constexpr double IntroAfter = 3.0, IntroEvery = 5.0, IntroReach = 12000.0, IntroHeard = 900.0;
	constexpr int IntroMost = 3;

	// ---- machines among themselves ---------------------------------------------------------------------------------------------

	/** One says, another one answers. From, To: voices as in TTCalls::BotVoice. The recordings are <voice>TalkA<number> and <voice>TalkB<number>. */
	struct Banter { int From, To; const char* Says; const char* Answer; };
	constexpr int Banters = 8;
	inline const Banter& BanterOf(int N)
	{
		static const Banter All[Banters] = {
			{1, 2, "Do you dream?", "I count the minute. It is always the same one."},
			{3, 2, "What is in the box?", "An order. We do not open orders."},
			{1, 3, "Somebody repaired my arm with a sticker. It is a flower.", "Keep it. It looks fast."},
			{3, 2, "I have run around this block nine million times.", "I know. I counted."},
			{1, 2, "The old lady upstairs said thank you.", "What is the answer to thank you?"},
			{2, 1, "When the clock moves on, what are we for?", "Carrying the shopping, I hope."},
			{0, 1, "The one with the torch talks like me. Or do I talk like them?", "Do not think about it. Guard the door."},
			{2, 0, "What comes after seven past seven?", "Nobody has ever come back to tell us."}};
		return All[(N % Banters + Banters) % Banters];
	}
	/** Two machines that have nobody to fight talk when they are this near to each other (cm), and somebody who is this near hears it. */
	constexpr double BanterReach = 900.0, BanterEars = 2600.0;
	/** Seconds between two talks, and until the answer. */
	constexpr double BanterLeast = 14.0, BanterMost = 30.0, BanterWait = 0.5;
}
