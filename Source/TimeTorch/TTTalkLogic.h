#pragma once

// Conversations: somebody says something, the player picks one of up to four answers, and so on. With the people of the city, who
// know something about the game, and with those of the story campaign (TTTaleLogic.h), who remember what they were told.
// Plain C++ without Unreal headers; the tables go to site/play/data.mjs, site/play/talk.mjs is the port of the rules.
// The recordings are made by Scripts/sounds.py from the same words; what the player says is only to read.

#include "TTFolkLogic.h"
#include "TTScriptLogic.h"

namespace TTTalk
{
	constexpr int Bye = -1, MostAnswers = 5;
	/** Who walks away from somebody ends the conversation: cm. */
	constexpr double Away = 420.0;

	/** Keeps: something that is remembered in the campaign, a bit of Memory. */
	struct Answer
	{
		const char* Text;
		int Next = Bye;
		unsigned Keeps = 0;
	};
	/** Without an answer that is still open these are the last words. */
	struct Said
	{
		std::string Id, Text;
		std::vector<Answer> To;
	};
	struct Talk
	{
		std::string Who;
		std::vector<Said> All;
		/** Somebody tells their own story (TTScript::StoryOf), and with this line it is told. */
		int Story = -1, Ends = -1;
	};

	/** A conversation that goes on. Whatever leads to words that were heard already is not offered again. */
	struct Chat
	{
		Talk With;
		int At = 0;
		unsigned Seen = 0, Kept = 0;
		bool bOver = true;

		void Begin(const Talk& Who)
		{
			With = Who; Seen = Kept = 0;
			Go(0);
		}
		const Said& Line() const { return With.All[At]; }
		/** The answers one can give: numbers in Line().To. */
		std::vector<int> Open() const
		{
			std::vector<int> Out;
			if (!bOver) for (int K = 0; K < static_cast<int>(Line().To.size()); ++K) if (Line().To[K].Next == Bye || !(Seen >> Line().To[K].Next & 1u)) Out.push_back(K);
			return Out;
		}
		/** The answer with this place in Open(). False when there is none. */
		bool Choose(int K)
		{
			const std::vector<int> Now = Open();
			if (K < 0 || K >= static_cast<int>(Now.size())) return false;
			const Answer Is = Line().To[Now[K]];
			Kept |= Is.Keeps;
			if (Is.Next == Bye) bOver = true; else Go(Is.Next);
			return true;
		}
	private:
		void Go(int To) { At = To; Seen |= 1u << To; bOver = false; bOver = Open().empty(); }
	};

	// ------------------------------------------------------------------------------------------------------------------------------
	// Everybody in the city: what is new, the machines, and a floor that has no owner.
	// ------------------------------------------------------------------------------------------------------------------------------

	constexpr int Topics = 3;
	inline const char* QuestionOf(int Topic)
	{
		static const char* All[Topics] = {"What is new around here?", "Have you seen the machines?", "Do you know the house with the seventh floor?"};
		return All[Topic];
	}
	/** Joggers and couriers have no time. */
	inline bool HasTime(TTFolk::Role R) { return R != TTFolk::Role::Jogger && R != TTFolk::Role::Courier; }
	inline const char* AnswerOf(TTFolk::Role R, int Topic)
	{
		static const char* All[TTFolk::Roles][Topics] = {
			{"The stores have a new wick for those torches. It burns longer, they say.",
			 "They look up now. If you shoot from a window, do not stay at that window.",
			 "My cousin took a cake up there. It was seven past seven. When she came down again, it still was."},
			{"", "", ""},
			{"There is music at the parks. And some people in the street pay you for a little help.",
			 "One of them carried a big shield! I walked around it. It did not turn very fast.",
			 "It is not in my guide. But I have a picture of that window, from four different cities."},
			{"Walls break now, if you hit them hard enough. I know it, because I am the one who mends them.",
			 "One of them mends the others. If I had to pull one plug, I would pull that one.",
			 "We never got a plan for that floor. The lift does not stop there, and the water bill is zero."},
			{"When it gets loud, dear, get down behind something. That is how I got so old.",
			 "They were polite once, those machines. One of them used to carry my shopping.",
			 "Somebody with a light moved in there. And below lives a nice lady. She makes tea at seven."},
			{"", "", ""},
			{"The police station sells better vests now. Tax deductible, I suppose.",
			 "They steal hours, not money. I have checked it. My whole Tuesday is gone.",
			 "Rented for forty years, and paid in advance. I have never seen a contract like that."},
			{"In other cities they play other songs. Go and listen. The world is bigger than this park.",
			 "They stop when I play the slow one. I swear that they listen.",
			 "At seven past seven somebody up there opens the window and hums along."}};
		return All[static_cast<int>(R)][Topic];
	}
	/** Voice: what the recordings begin with. Answers: to the three questions, or none. Story: what this person has to tell about themselves, or -1. */
	inline Talk Build(const std::string& Who, const std::string& Voice, const std::vector<const char*>& Answers, const std::string& Id, const std::string& Hello, bool bExplorer, int Story)
	{
		Talk Out;
		Out.Who = Who;
		const int Asked = static_cast<int>(Answers.size()), First = Asked + 1;
		const auto Ask = [&](int Not) {
			std::vector<Answer> To;
			for (int T = 0; T < Asked; ++T) if (T != Not && !(bExplorer && T == 1)) To.push_back({QuestionOf(T), T + 1, 0});
			if (Story >= 0) To.push_back({TTScript::WhoAreYou, First, 0});
			To.push_back({"Goodbye.", Bye, 0});
			return To;
		};
		Out.All.push_back({Id, Hello, Ask(-1)});
		for (int T = 0; T < Asked; ++T) Out.All.push_back({Voice + "Ask" + std::to_string(T + 1), Answers[T], Ask(T)});
		if (Story >= 0)
		{
			const TTScript::Story& Is = TTScript::StoryOf(Story);
			std::vector<Answer> Then = Ask(-1);
			Then.insert(Then.begin(), Answer{Is.Asked, First + 1, 0});
			Out.All.push_back({Voice + "Who1", Is.First, Then});
			Out.All.push_back({Voice + "Who2", Is.Second, Ask(-1)});
			Out.Story = Story;
			Out.Ends = First + 1;
		}
		return Out;
	}
	/** Id and Hello: what this person says first, one of the lines they have for everybody. Explorers meet no machines and do not ask for them. */
	inline Talk CityTalk(TTFolk::Role R, bool bWoman, const std::string& Id, const std::string& Hello, bool bExplorer = false, int Story = -1)
	{
		std::vector<const char*> Answers;
		for (int T = 0; T < Topics && HasTime(R); ++T) Answers.push_back(AnswerOf(R, T));
		return Build(TTFolk::CharacterOf(R).Title, std::string(TTFolk::CharacterOf(R).Voice) + (bWoman ? "W" : "M"), Answers, Id, Hello, bExplorer, Story);
	}
	/** Whoever has told who they are has a name from then on: an officer and a keeper only that, everybody else what they do as well. */
	inline std::string NameOf(int Story, const std::string& Title) { return std::string(TTScript::StoryOf(Story).Name) + (Story < TTScript::Street ? ", " + Title : ""); }
	/** Whoever has told their story says this from then on. */
	inline Said AgainOf(int Story) { const TTScript::Story& Is = TTScript::StoryOf(Story); return {std::string(Is.Voice) + "Who3", Is.Again, {}}; }
	/** An officer on patrol. They greet everybody like somebody they know. */
	inline Talk PatrolTalk(bool bWoman)
	{
		const int Story = TTScript::StoryOnPatrol(bWoman);
		return Build("OFFICER", TTScript::StoryOf(Story).Voice, {}, AgainOf(Story).Id, AgainOf(Story).Text, false, Story);
	}

	// ------------------------------------------------------------------------------------------------------------------------------
	// The people of the campaign THE SEVENTH FLOOR.
	// ------------------------------------------------------------------------------------------------------------------------------

	/** What the player said and did, for later. */
	enum Memory : unsigned
	{
		Twelve = 1,  // the machine in the coat may go
		Forgave = 2, // Wick, who kept the secret
		Hour = 4,    // one more hour for the three of them, instead of letting the clock run at once
		Asked = 8    // Rosa to come along
	};
	constexpr unsigned Everything = 15;
	constexpr unsigned CheckedKept(int Bits) { return static_cast<unsigned>(Bits) & Everything; }

	/** Rosa4 and Rosa5 are the end of the story: at her table, or on the roof if the player has asked her to come along. */
	enum class Person : int { None = -1, Rosa1, Sam, Ida, Joris, Rosa2, Lind, Coat, Vera, Rosa3, Elder, Rosa4, Rosa5 };
	constexpr int People = 12;
	/** Their faces, always the same: the number and the age (TTFaceLogic.h). The Elder has the one of the player, many years later. */
	struct Features { unsigned Seed; double Age; };
	constexpr Features FaceOf(Person P)
	{
		constexpr Features All[People] = {{301, 0.9}, {302, 0.5}, {303, 0.35}, {304, 0.85}, {301, 0.9}, {306, 0.3}, {307, 0.6}, {308, 0.55}, {301, 0.9}, {0, 0.92}, {301, 0.9}, {301, 0.9}};
		return All[static_cast<int>(P)];
	}
	struct Cast
	{
		const char* Prompt;
		TTFolk::Dress Look;
		bool bGift; // hands over something for the way
		Talk With;
	};
	inline const Cast& CastOf(Person P)
	{
		using TTFolk::Dress;
		static const Dress Rosa{1, 1, {.34f, .06f, .10f}, {.12f, .11f, .10f}, {.58f, .57f, .55f}, {}, {{"RoundGlasses", {.35f, .28f, .15f}}, {"Scarf", {.55f, .30f, .08f}}}};
		// The end, the same words in both places; only what she says first is different.
		const auto Home = [](const char* Id, const char* First) -> Talk {
			return {"ROSA", {
				{Id, First,
				 {{"Are you afraid, Mama?", 1}, {"It is my fault that it took so long.", 2}}},
				{"T_Rosa4b", "Of eight past seven? No. Only that you would stay up here with me for ever, and never be late for anything.",
				 {{"It is my fault that it took so long.", 2}, {"I am here now.", 3}}},
				{"T_Rosa4c", "You stopped a whole city because you did not want to say good night. That is not a fault, child. It is only very loud.",
				 {{"Are you afraid, Mama?", 1}, {"I am here now.", 3}}},
				{"T_Rosa4d", "I know. Give me your hand. And you, the iron one, give me yours. So. Now tell me what time it is.",
				 {{"It is seven past seven, Mama.", 4}}},
				{"T_Rosa4e", "Then let it get later. Good night, child. You may leave the light on.", {}}}};
		};
		static const Cast All[People] = {
			{"Talk to the neighbour", Rosa, true, {"ROSA, SIXTH FLOOR", {
				{"T_Rosa1a", "Oh! So it is you. I heard steps above me all night. Up and down, up and down. Tea?",
				 {{"All night? When did I come?", 1}, {"Who lives on the seventh floor?", 2}, {"No tea, thank you. I have to go.", 3}}},
				{"T_Rosa1b", "Just before seven. You carried a light, child, and you were crying. I did not want to ask.",
				 {{"Who lives on the seventh floor?", 2}, {"Thank you. I have to go.", 3}}},
				{"T_Rosa1c", "Nobody. It has been empty for as long as I can remember. That is not very long, I am afraid.",
				 {{"When did I come?", 1}, {"Thank you. I have to go.", 3}}},
				{"T_Rosa1d", "Then take this with you. And tie your laces, or you will fall down seven floors.",
				 {{"What is your name?", 4}, {"Goodbye.", Bye}}},
				{"T_Rosa1e", "Rosa. I would ask for yours, but I have a feeling that I know it.", {}}}}},
			{"Ask the night porter", {2, 1, {.05f, .07f, .16f}, {.04f, .045f, .08f}, {.07f, .06f, .05f}, {.05f, .07f, .16f}, {{"Chain", {.85f, .55f, .12f}}, {}}}, false, {"SAM, NIGHT PORTER", {
				{"T_Sam1", "The house with the seventh floor? I only do the nights. And this night has not ended yet.",
				 {{"Did you see me go in?", 1}, {"May I see your book?", 2}}},
				{"T_Sam2", "At seven. You said good evening, and you paid me to forget it. I forgot to forget it.",
				 {{"Was anybody with me?", 3}, {"May I see your book?", 2}}},
				{"T_Sam3", "Seven past seven, one name: yours. And you locked the door from the inside. Here, keep the page.",
				 {{"Was anybody with me?", 3}, {"Thank you, Sam.", Bye}}},
				{"T_Sam4", "An old man with oil on his fingers. He carried a clock up. He did not want to be in the book.",
				 {{"What does the book say about me?", 2}}}}}},
			{"Look behind the flower pots", {1, 2, {.10f, .22f, .07f}, {.14f, .10f, .06f}, {.30f, .10f, .03f}, {}, {{"Apron", {.16f, .09f, .04f}}, {"Beanie", {.62f, .60f, .56f}}}}, false, {"IDA, ROOF GARDENER", {
				{"T_Ida1", "Are they gone? I have been lying behind my tomatoes since seven past seven.",
				 {{"What did they want up here?", 1}, {"Who sent them?", 2}}},
				{"T_Ida2", "They watched that window over there, on the seventh floor. Not like guards. Like birds at a nest.",
				 {{"Who sent them?", 2}, {"Stay down, Ida. And thank you.", Bye}}},
				{"T_Ida3", "Somebody old, with hands of metal. They closed that door as if a child was asleep behind it.",
				 {{"Did they say anything?", 3}, {"Stay down, Ida. And thank you.", Bye}}},
				{"T_Ida4", "Only this: one more minute. The rest was wind.", {}}}}},
			{"Ask the bell ringer", {2, 0, {.20f, .15f, .10f}, {.08f, .07f, .06f}, {.55f, .54f, .52f}, {}, {{"Scarf", {.10f, .16f, .28f}}, {"Beanie", {.10f, .09f, .08f}}}}, false, {"JORIS, BELL RINGER", {
				{"T_Joris1", "You are late. No, wait. Nobody is late any more. My bell has not moved since seven past seven.",
				 {{"Who rents the seventh floor?", 1}, {"Why does it stand still?", 2}}},
				{"T_Joris2", "You do! You came last night at seven and paid for forty years, in cash. Have you forgotten that?",
				 {{"Yes. All of it. Why would I do that?", 3}}},
				{"T_Joris3", "Somebody takes the hours out of the city and pours them into one room. And that room has a leak.",
				 {{"Who rents that room?", 1}}},
				{"T_Joris4", "To keep something. Or to forget something. People do not pay so much for anything else. Which one is it?",
				 {{"To keep something.", 4}, {"To forget something.", 5}}},
				{"T_Joris5", "Then hold it tight, and look at it now and then. Most people only hold it tight.", {}},
				{"T_Joris6", "That has worked, it seems. Are you happier now? No. I thought so.", {}}}}},
			{"Talk to Rosa", Rosa, true, {"ROSA, SIXTH FLOOR", {
				{"T_Rosa2a", "There you are again. Yesterday I had canals, and before that a park. My view changes more often than my curtains.",
				 {{"You remember the other cities?", 1}, {"What is that song you hum?", 2}}},
				{"T_Rosa2b", "I remember the tea. It is always hot, child. I have not finished one cup since seven.",
				 {{"What is that song you hum?", 2}, {"Does anybody visit you?", 3}}},
				{"T_Rosa2c", "I sang it for somebody who was afraid of the dark. The light had to stay on. One more minute, they said.",
				 {{"You remember the other cities?", 1}, {"Does anybody visit you?", 3}}},
				{"T_Rosa2d", "An old one, all made of iron. Holds my hand and says nothing. I think that they are very tired.",
				 {{"I will come back, Rosa.", Bye}, {"Come with me, Rosa.", 4, Asked}}},
				{"T_Rosa2e", "I tried the door once. It is seven past seven out there, too. You go, child. I keep the kettle warm.", {}}}}},
			{"Talk to the astronomer", {1, 3, {.09f, .10f, .13f}, {.05f, .055f, .07f}, {.42f, .33f, .20f}, {}, {{"Goggles", {.30f, .20f, .08f}}, {"Scarf", {.12f, .20f, .34f}}}}, false, {"DR. LIND, ASTRONOMER", {
				{"T_Lind1", "You fight like somebody who has done all this before. Come, look through here. What do you see?",
				 {{"A window. A seventh floor.", 1}, {"Where do their orders come from?", 2}}},
				{"T_Lind2", "It is in every city that I look at. One room that stands in eleven places at once.",
				 {{"Where do the orders come from?", 2}, {"What is it for?", 3}}},
				{"T_Lind3", "From that room. And it is no order, really. It is one sentence: keep the minute. Keep the minute.",
				 {{"What does the room look like?", 1}, {"Which minute?", 3}}},
				{"T_Lind4", "The clock in there stands one minute before something. I would ask what happens at eight past seven.",
				 {{"Nobody remembers that.", Bye}, {"I think that I know somebody to ask.", Bye}}}}}},
			{"Talk to the one in the coat", {2, 1, {.16f, .12f, .08f}, {.05f, .05f, .055f}, {.03f, .03f, .035f}, {.10f, .08f, .06f}, {{"Goggles", {.55f, .10f, .05f}}, {"Gloves", {.30f, .31f, .33f}}}}, false, {"UNIT 12, IN A COAT", {
				{"T_Coat1", "Please do not be afraid. I was cold. Machines are not cold. Explain that to me.",
				 {{"You have my voice.", 1}, {"Why did you leave the others?", 2}}},
				{"T_Coat2", "You built us. You gave us what you had: a voice, and one order. Keep the minute.",
				 {{"Why did you leave the others?", 2}, {"Whose minute?", 3}}},
				{"T_Coat3", "I have kept the same minute nine million times. It is a kind one. There is tea in it.",
				 {{"You have my voice.", 1}, {"Whose minute?", 3}}},
				{"T_Coat4", "Hers. The sixth floor. At eight past seven she falls asleep and does not wake up. So it never gets eight past seven.",
				 {{"Go home, Twelve. You are free.", 4, Twelve}, {"I have to switch you off.", 5}}},
				{"T_Coat5", "Home. I will look that word up. When you climb the last roof, I will leave a door open.", {}},
				{"T_Coat6", "That is all right. I would only have liked to see the end of the minute. Good night.", {}}}}},
			{"Ask the architect", {1, 3, {.45f, .43f, .40f}, {.05f, .055f, .07f}, {.02f, .015f, .012f}, {}, {{"RoundGlasses", {.03f, .03f, .035f}}, {"Chain", {.62f, .60f, .56f}}}}, false, {"VERA, ARCHITECT", {
				{"T_Vera1", "The plans? But you signed them. You stood right there and said that the price does not matter.",
				 {{"What did I order?", 1}, {"Who was with me?", 2}}},
				{"T_Vera2", "A room that nobody finds, in eleven cities. And below it a flat where it is always seven past seven.",
				 {{"Who was with me?", 2}, {"What was the price?", 3}}},
				{"T_Vera3", "The man from the clock tower. He cried. He said, the whole city will be late. And you said, then let it be late.",
				 {{"What did I order?", 1}, {"What was the price?", 3}}},
				{"T_Vera4", "Every hour that your friend has lost. The machines fetch them for that room. They are no thieves. They are your staff.",
				 {{"And who lives on the sixth floor?", 4}}},
				{"T_Vera5", "Your mother. You asked him to make you forget it, because you could not have left her otherwise.",
				 {{"Wick only did what I asked. I forgive him.", 5, Forgave}, {"He should have told me.", 5}}},
				{"T_Vera6", "The door opens from the inside, with five hours in your hand. Take the plans. And finish that cup of tea with her.", {}}}}},
			{"Sit down with Rosa", Rosa, true, {"ROSA, SIXTH FLOOR", {
				{"T_Rosa3a", "There you are, my child. You see, I know who you are now. It came back with the hours.",
				 {{"Mama.", 1}, {"Did you know it all the time?", 2}}},
				{"T_Rosa3b", "Don't cry. You did that all night long. Sit down. The tea is still hot.",
				 {{"I can keep it like this. For ever.", 3}, {"What do you want, Mama?", 4}}},
				{"T_Rosa3c", "My heart did. The head came later. You still tie your laces with my knot.",
				 {{"I can keep it like this. For ever.", 3}, {"What do you want, Mama?", 4}}},
				{"T_Rosa3d", "For ever is a long time for one cup of tea, child. I have been tired since seven.",
				 {{"What do you want, Mama?", 4}, {"I don't know how to let go.", 5}}},
				{"T_Rosa3e", "I want to finish my tea. And then I want you to go out there and be late for something.",
				 {{"I don't know how to let go.", 5}, {"I will, Mama.", Bye}}},
				{"T_Rosa3f", "You do not let go. You take it with you, and it gets lighter on the way. I know that. I had a mother, too.", {}}}}},
			{"Talk to the old guard", {0, 1, {.05f, .05f, .06f}, {.03f, .03f, .035f}, {.60f, .60f, .60f}, {}, {{"Goggles", {.40f, .28f, .85f}}, {"Gloves", {.40f, .41f, .43f}}}}, false, {"THE OLD GUARD", {
				{"T_Elder1", "Forty years in that maze, little flame. For one minute with her. Was it worth it? Yes. Every time.",
				 {{"She is tired. She told me.", 1}, {"You must be tired, too.", 2}}},
				{"T_Elder2", "I know. She tells me every time, and I pretend not to hear it.",
				 {{"And you? Are you not tired?", 2}, {"Then hear it now.", 3}}},
				{"T_Elder3", "My hands are iron, and they still shake when she pours the tea. Does that answer it?",
				 {{"She wants to finish that cup.", 1}, {"It does. Let us end this.", 3}}},
				{"T_Elder4", "So. You bring the hours, and I hold the door. What shall we do with them?",
				 {{"Let the clock run. We go down to her together.", 4}, {"One more hour, for the three of us. Then let it run.", 5, Hour}}},
				{"T_Elder5", "Together. I never thought of that. I always went down there alone.", {}},
				{"T_Elder6", "An hour. A whole one. The city will be late, and nobody will ever know why.", {}}}}},
			{"Go to Rosa", Rosa, false, Home("T_Rosa4a", "There you are. And you have brought somebody. Come in, all of you. The tea is still hot. This time I will finish it.")},
			{"Go to Rosa", Rosa, false, Home("T_Rosa5a", "You asked me to come with you. So I put on my shoes and came up here. Only the view, I told myself. I am a bad liar, too.")}};
		return All[static_cast<int>(P)];
	}
} // namespace TTTalk
