// Writes what the browser edition takes from the C++ rules:
//   data.mjs     tables and texts (levels, jobs, weapons, machines, radio lines, regions)
//   golden.json  results of the rules for many mazes; rules.test.mjs compares the JavaScript port with them
//   city.json    results of the rules of the city: streets, signals, routes and police; city.test.mjs compares them
//   royale.json  whole matches of the battle royale; royale.test.mjs plays them again
//   maps.mjs     the maps: plans, colours, weather and what stands there
// Usage: dump <data.mjs> <golden.json> <city.json> <royale.json> <maps.mjs>   (Tests\Web\run_dump.bat does it)
#define _CRT_SECURE_NO_WARNINGS
#include "../../Source/TimeTorch/TTCoreLogic.h"
#include "../../Source/TimeTorch/TTCarLogic.h"
#include "../../Source/TimeTorch/TTFaceLogic.h"
#include "../../Source/TimeTorch/TTHeroLogic.h"
#include "../../Source/TimeTorch/TTWardrobeLogic.h"
#include "../../Source/TimeTorch/TTQuestLogic.h"
#include "../../Source/TimeTorch/TTRoyaleLogic.h"
#include "../../Source/TimeTorch/TTCallLogic.h"
#include "../../Source/TimeTorch/TTPhotoLogic.h"
#include "../../Source/TimeTorch/TTShareLogic.h"
#include "../../Source/TimeTorch/TTStoryLogic.h"
#include "../../Source/TimeTorch/TTStreetLogic.h"
#include "../../Source/TimeTorch/TTHouseLogic.h"
#include "../../Source/TimeTorch/TTTrimLogic.h"
#include "../../Source/TimeTorch/TTBlastLogic.h"
#include "../../Source/TimeTorch/TTBreachLogic.h"
#include "../../Source/TimeTorch/TTFolkLogic.h"
#include "../../Source/TimeTorch/TTStepLogic.h"
#include "../../Source/TimeTorch/TTZombieLogic.h"
#include "../../Source/TimeTorch/TTMindLogic.h"
#include "../../Source/TimeTorch/TTCoverLogic.h"
#include "../../Source/TimeTorch/TTKindLogic.h"
#include "../../Source/TimeTorch/TTFeatLogic.h"
#include "../../Source/TimeTorch/TTKeyLogic.h"
#include "../../Source/TimeTorch/TTLessonLogic.h"
#include "../../Source/TimeTorch/TTErrandLogic.h"
#include "../../Source/TimeTorch/TTTaleLogic.h"

#include <atomic>
#include <thread>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

static std::string Q(const char* T)
{
	std::string Out = "\"";
	for (const char* C = T; *C; ++C)
	{
		if (*C == '"' || *C == '\\') Out += '\\';
		Out += *C;
	}
	return Out + "\"";
}

static std::string N(double V)
{
	char B[40];
	// As short as possible, but exactly the same number.
	for (int Digits = 15; Digits <= 17; ++Digits)
	{
		std::snprintf(B, sizeof B, "%.*g", Digits, V);
		if (std::strtod(B, nullptr) == V) break;
	}
	return B;
}

static std::string Colour(const TTFolk::Paint& C) { return C.IsSet() ? "[" + N((double)C.R) + ", " + N((double)C.G) + ", " + N((double)C.B) + "]" : "null"; }
static std::string Clothes(const TTFolk::Dress& D)
{
	std::string Out = "{who: " + std::to_string(D.Who) + ", cut: " + std::to_string(D.Cut) + ", top: " + Colour(D.Top) + ", legs: " + Colour(D.Legs) + ", hair: " + Colour(D.Hair) + ", cap: " + Colour(D.Cap) + ", worn: [";
	bool bFirst = true;
	for (const TTFolk::Worn& W : D.Things) if (*W.Shape) { Out += std::string(bFirst ? "" : ", ") + "[" + Q(W.Shape) + ", " + Colour(W.Color) + "]"; bFirst = false; }
	return Out + "]}";
}
static std::string List(const char* const* T, int Count) { std::string Out = "["; for (int K = 0; K < Count; ++K) Out += (K ? ", " : "") + Q(T[K]); return Out + "]"; }

/** The scripts of everybody who is not part of the campaign (TTScriptLogic.h). */
static void WriteScripts(FILE* F)
{
	using namespace TTScript;
	std::fprintf(F, "// Everybody has a story (TTScriptLogic.h): first the people in the streets, a woman and a man for each role, then the keepers of the houses, then two officers. Lengths in metres\n");
	std::fprintf(F, "export const SCRIPTS = {ask: %s, pays: %d, street: %d, counter: %d, stories: [", Q(WhoAreYou).c_str(), ForListening, Street, Counter);
	for (int K = 0; K < Stories; ++K)
	{
		const Story& S = StoryOf(K);
		std::fprintf(F, "%s\n  {voice: %s, name: %s, where: %s, first: %s, asked: %s,\n    second: %s, again: %s}", K ? "," : "", Q(S.Voice).c_str(), Q(S.Name).c_str(), Q(WhereIs(K)).c_str(), Q(S.First).c_str(), Q(S.Asked).c_str(), Q(S.Second).c_str(), Q(S.Again).c_str());
	}
	std::fprintf(F, "],\n  intro: {after: %g, every: %g, reach: %g, heard: %g, most: %d, all: [", IntroAfter, IntroEvery, IntroReach / 100.0, IntroHeard / 100.0, IntroMost);
	for (int K = 0; K < TTRoyale::Characters; ++K) std::fprintf(F, "%s%s", K ? ", " : "", Q(IntroOf(K)).c_str());
	std::fprintf(F, "]},\n  banter: {reach: %g, ears: %g, wait: [%g, %g], answer: %g, all: [", BanterReach / 100.0, BanterEars / 100.0, BanterLeast, BanterMost, BanterWait);
	for (int K = 0; K < Banters; ++K) { const Banter& B = BanterOf(K); std::fprintf(F, "%s\n    [%s, %s, %s, %s]", K ? "," : "", Q(TTCalls::BotVoice(B.From)).c_str(), Q(TTCalls::BotVoice(B.To)).c_str(), Q(B.Says).c_str(), Q(B.Answer).c_str()); }
	std::fprintf(F, "]}};\n");
}

/** The story campaign and all conversations: TALE, TALE_SAID and TALKS. */
static void WriteTale(FILE* F)
{
	using namespace TTTale;
	static const char* Goals[] = {"take", "beat", "hold", "leave", "talk", "vault"};
	static const char* Places[] = {"room", "house", "roof", "other", "otherRoof", "town"};
	std::vector<TTStory::Line> Said;
	const auto Ids = [&Said](const std::vector<TTStory::Line>& All) {
		std::string Out = "[";
		for (const TTStory::Line& L : All)
		{
			if (std::none_of(Said.begin(), Said.end(), [&L](const TTStory::Line& O) { return std::string(O.Id) == L.Id; })) Said.push_back(L);
			Out += (Out.size() > 1 ? ", " : "") + Q(L.Id);
		}
		return Out + "]";
	};
	std::fprintf(F, "// The story campaign (TTTaleLogic.h). said: what is heard at the beginning, when somebody appears and at the end; keys that end in a number: when the player remembers this (bits of TALKS.kept)\n");
	std::fprintf(F, "export const TALE = {name: %s, seventh: %d, sixth: %d, pause: %g, acts: [", Q(TTTale::CampaignName).c_str(), Seventh, Sixth, Pause);
	for (int A = 0; A < Acts; ++A)
	{
		const Act& This = ActOf(A);
		std::fprintf(F, "%s\n  {name: %s, about: %s, map: %d, prize: %d, scenes: [", A ? "," : "", Q(This.Name).c_str(), Q(This.About).c_str(), This.Map, PrizeOf(A));
		for (int S = 0; S < Scenes; ++S)
		{
			const Scene& N2 = This.All[S];
			std::fprintf(F, "%s\n    {title: %s, task: %s, plain: %s, what: %s, at: %s, count: %d, seconds: %g, crew: %s, who: %d, thing: %d, plainThing: %d, said: {", S ? "," : "", Q(N2.Title).c_str(), Q(N2.Task).c_str(), Q(N2.Plain).c_str(),
				Q(Goals[(int)N2.What]).c_str(), Q(Places[(int)N2.At]).c_str(), N2.Count, N2.Seconds, Q(N2.Crew).c_str(), (int)N2.Who, (int)ThingOf(A, S, false), (int)ThingOf(A, S, true));
			static const char* Moments[] = {"start", "meet", "end", "half"};
			static const char* Extras[] = {"whole", "quick", "quiet", "steady"};
			std::string Out;
			for (int W = 0; W < 4; ++W)
			{
				const std::string Plain = Ids(LinesFor(A, S, (When)W));
				if (Plain != "[]") Out += std::string(Out.empty() ? "" : ", ") + Moments[W] + ": " + Plain;
				for (unsigned Kept = 1; Kept <= TTTalk::Everything; ++Kept) if (const std::string Other = Ids(LinesFor(A, S, (When)W, false, Kept)); Other != Plain) Out += ", " + std::string(Moments[W]) + std::to_string(Kept) + ": " + Other;
				if (const std::string Other = Ids(LinesFor(A, S, (When)W, true)); Other != Plain) Out += ", " + std::string(Moments[W]) + "Plain: " + Other;
			}
			std::fprintf(F, "%s}, extra: %s, plainExtra: %s}", Out.c_str(), Q(Extras[(int)ExtraOf(A, S)]).c_str(), Q(Extras[(int)ExtraOf(A, S, true)]).c_str());
		}
		std::fprintf(F, "], recap: %s}", Ids(RecapFor(A)).c_str());
	}
	std::fprintf(F, "],\n  mostHurt: %.17g, tapeHeard: %g, rewinds: {scene: %d, at: [%g, %g], gives: %g, back: %g, said: %s}, tapes: [", MostHurt, TapeHeard / 100.0, LastRoof, RewindAt(0), RewindAt(1), RewindGives, RewindBack, Ids({RewindLine(0), RewindLine(1)}).c_str());
	for (int N2 = 0; N2 < Tapes; ++N2) { const Tape& T = TapeOf(N2); std::fprintf(F, "%s[%s, %s]", N2 ? ", " : "", Q(T.Title).c_str(), Ids({{T.Id, "ROSA", T.Text}}).c_str()); }
	std::fprintf(F, "],\n  choices: [");
	for (int N2 = 0; N2 < Choices; ++N2) { const Choice& C = ChoiceOf(N2); std::fprintf(F, "%s{scene: %d, bit: %u, yes: %s, no: %s}", N2 ? ", " : "", C.Scene, C.Bit, Q(C.Yes).c_str(), Q(C.No).c_str()); }
	std::fprintf(F, "],\n  truth: %d, voices: [%s, %s], titles: [%s, %s], held: [", TruthTold, Q(TapeVoice(false)).c_str(), Q(TapeVoice(true)).c_str(), Q(TapesTitle(false)).c_str(), Q(TapesTitle(true)).c_str());
	for (int A = 0; A < Acts; ++A) std::fprintf(F, "%s%g", A ? ", " : "", GateHeld(A));
	static const std::pair<TTStory::Moment, const char*> InVault[] = {{TTStory::Moment::Enter, "enter"}, {TTStory::Moment::Secured, "secured"}, {TTStory::Moment::Guard, "guard"}, {TTStory::Moment::GuardDown, "guardDown"}};
	std::fprintf(F, "], unsaid: [");
	for (int A = 0; A < Acts; ++A)
	{
		std::string Out;
		for (const auto& M : InVault) if (IsUnsaid(M.first, A)) Out += (Out.empty() ? "" : ", ") + Q(M.second);
		std::fprintf(F, "%s[%s]", A ? ", " : "", Out.c_str());
	}
	std::fprintf(F, "],\n  end: {turns: %d, clock: [%s, %s, %s]}};\nexport const TALE_SAID = {", TurnsWith, Q(ClockBefore).c_str(), Q(ClockAfter(0)).c_str(), Q(ClockAfter(TTTalk::Hour)).c_str());
	for (size_t K = 0; K < Said.size(); ++K) std::fprintf(F, "%s\n  %s: [%s, %s]", K ? "," : "", Said[K].Id, Q(Said[K].Speaker).c_str(), Q(Said[K].Text).c_str());
	std::fprintf(F, "};\n// Conversations (TTTalkLogic.h). all: [recording, words, answers]; an answer: [words, where it leads (-1 = goodbye), what is remembered]\nexport const TALKS = {away: %g, coat: %d, elder: %d, table: %d, roof: %d, kept: {twelve: %u, forgave: %u, hour: %u, asked: %u, all: %u},\n  questions: [", TTTalk::Away / 100.0, (int)TTTalk::Person::Coat, (int)TTTalk::Person::Elder, (int)TTTalk::Person::Rosa4, (int)TTTalk::Person::Rosa5,
		(unsigned)TTTalk::Twelve, (unsigned)TTTalk::Forgave, (unsigned)TTTalk::Hour, (unsigned)TTTalk::Asked, TTTalk::Everything);
	for (int T = 0; T < TTTalk::Topics; ++T) std::fprintf(F, "%s%s", T ? ", " : "", Q(TTTalk::QuestionOf(T)).c_str());
	std::fprintf(F, "],\n  answers: [");
	for (int R = 0; R < TTFolk::Roles; ++R)
	{
		std::fprintf(F, "%s", R ? ", " : "");
		if (!TTTalk::HasTime((TTFolk::Role)R)) { std::fprintf(F, "null"); continue; }
		std::fprintf(F, "[");
		for (int T = 0; T < TTTalk::Topics; ++T) std::fprintf(F, "%s%s", T ? ",\n    " : "", Q(TTTalk::AnswerOf((TTFolk::Role)R, T)).c_str());
		std::fprintf(F, "]");
	}
	std::fprintf(F, "],\n  cast: [");
	for (int P = 0; P < TTTalk::People; ++P)
	{
		const TTTalk::Cast& C = TTTalk::CastOf((TTTalk::Person)P);
		const TTTalk::Features Has = TTTalk::FaceOf((TTTalk::Person)P);
		std::fprintf(F, "%s\n    {face: [%u, %.3g], prompt: %s, who: %s, gift: %s, look: %s, all: [", P ? "," : "", Has.Seed, Has.Age, Q(C.Prompt).c_str(), Q(C.With.Who.c_str()).c_str(), C.bGift ? "true" : "false", Clothes(C.Look).c_str());
		for (size_t K = 0; K < C.With.All.size(); ++K)
		{
			const TTTalk::Said& L = C.With.All[K];
			std::fprintf(F, "%s\n      [%s, %s, [", K ? "," : "", Q(L.Id.c_str()).c_str(), Q(L.Text.c_str()).c_str());
			for (size_t T = 0; T < L.To.size(); ++T) std::fprintf(F, "%s[%s, %d, %u]", T ? ", " : "", Q(L.To[T].Text).c_str(), L.To[T].Next, L.To[T].Keeps);
			std::fprintf(F, "]]");
		}
		std::fprintf(F, "]}");
	}
	std::fprintf(F, "]};\n");
}

struct Hash
{
	uint32_t H = 2166136261u;
	void Add(uint32_t V)
	{
		for (int K = 0; K < 4; ++K) H = (H ^ ((V >> (8 * K)) & 255u)) * 16777619u;
	}
	void Add(const TTMaze::Cell& C) { Add((uint32_t)C.I); Add((uint32_t)C.J); }
	void Add(const TTLogic::Vec2& P) { for (double V : {P.X, P.Y}) Add((uint32_t)(int32_t)std::floor(V + 0.5)); } // whole centimetres
};

/** The maps for the browser edition. Lengths in metres; the numbers of the parts: shape, place, size, turn in degrees, colour, light, solid. */
static bool WriteMaps(const char* To)
{
	FILE* F = std::fopen(To, "wb");
	if (!F) return false;
	const auto C = [](const TTMap::Rgb& V) { return "[" + N(V.R) + ", " + N(V.G) + ", " + N(V.B) + "]"; };
	const auto M = [](double V) { char B[32]; std::snprintf(B, sizeof B, "%.3f", V / 100.0); std::string T = B; while (T.back() == '0') T.pop_back(); if (T.back() == '.') T.pop_back(); return T == "-0" ? std::string("0") : T; };
	std::fprintf(F, "// Generated by Tests/Web/dump.cpp from TTMapLogic.h. Do not edit.\n");
	std::fprintf(F, "// trees: 0 broad, 1 pine, 2 palm, 3 cactus, 4 bare, 5 rock; air: 0 clear, 1 snow, 2 rain, 3 petals, 4 leaves, 5 dust, 6 ash; beyond: 0 villages, 1 sea, 2 peaks, 3 desert, 4 towers, 5 hills, 6 volcano, 7 forest, 8 bay, 9 moon, 10 mars\n");
	std::fprintf(F, "// parts: [shape (0 box, 1 round, 2 cone, 3 pyramid, 4 container, 5 dome), x, y, z, size x, y, z, turn, colour, light, solid], from the middle of the city\nexport const MAPS = [\n");
	for (int K = 0; K < TTMap::Count; ++K)
	{
		TTMap::Use(K);
		const TTMap::Map& A = TTMap::Now();
		const TTMap::Look& V = A.View;
		std::fprintf(F, "  {name: %s, note: %s,\n", Q(A.Name).c_str(), Q(A.Note).c_str());
		if (K)
		{
			const TTMap::Heard& H = TTMap::HeardOn(K);
			std::fprintf(F, "    say: [");
			for (const TTMap::Said* L : {&H.Arrival, &H.Later}) std::fprintf(F, "%s[%s, %s, %s]", L == &H.Later ? ", " : "", Q(L->Speaker).c_str(), Q(L->Text).c_str(), Q(L->Id).c_str());
			std::fprintf(F, "], people: [%s, %s],\n", Q(H.Woman).c_str(), Q(H.Man).c_str());
		}
		std::fprintf(F, "    plan: [");
		for (int R = 0; R < 17; ++R) std::fprintf(F, "%s%s", R ? ", " : "", Q(A.Plan[R]).c_str());
		std::fprintf(F, "],\n    low: %s, high: %s, walls: [", Q(V.Low).c_str(), Q(V.High).c_str());
		for (int W = 0; W < 5; ++W) std::fprintf(F, "%s%s", W ? ", " : "", C(V.Walls[W]).c_str());
		std::fprintf(F, "], lit: [%s, %s],\n    ground: [%s, %s, %s], leaf: %s, trees: %d, pavement: %s, path: %s, snow: %s, wet: %s,\n", N(V.LitFrom).c_str(), N(V.LitTo).c_str(), C(V.Ground).c_str(), C(V.Ground2).c_str(), C(V.Dry).c_str(),
			C(V.Leaf).c_str(), (int)V.Kind, C(V.Pavement).c_str(), C(V.Path).c_str(), N(V.Snow).c_str(), N(V.Wet).c_str());
		std::fprintf(F, "    sun: %s, power: %s, height: %s, turn: %s, sky: %s, horizon: %s, zenith: %s, haze: %s, night: %s, air: %d, thick: %s, beyond: %d,\n    parts: [", C(V.Sun).c_str(), N(V.SunPower).c_str(), N(V.SunHeight).c_str(),
			N(V.SunTurn).c_str(), N(V.SkyPower).c_str(), C(V.Horizon).c_str(), C(V.Zenith).c_str(), N(V.Haze).c_str(), V.bNight ? "true" : "false", (int)V.Weather, N(V.Thick).c_str(), (int)V.Beyond);
		bool bFirst = true;
		for (const TTMap::Part& P : TTMap::Parts())
		{
			std::fprintf(F, "%s[%d, %s, %s, %s, %s, %s, %s, %s, %s, %s, %d]", bFirst ? "" : ", ", (int)P.Kind, M(P.X).c_str(), M(P.Y).c_str(), M(P.Z).c_str(), M(P.SX).c_str(), M(P.SY).c_str(), M(P.SZ).c_str(), N(P.Turn).c_str(), C(P.Color).c_str(),
				N(P.Glow).c_str(), P.bSolid ? 1 : 0);
			bFirst = false;
		}
		std::fprintf(F, "]},\n");
	}
	TTMap::Use(0);
	std::fprintf(F, "];\n// Seconds until Wick says the second line, and between two sounds from far away\nexport const MAP_LATER = %s, MAP_FAR = [%s, %s];\n", N(TTMap::LaterSeconds).c_str(), N(TTMap::FarLeast).c_str(), N(TTMap::FarMost).c_str());
	std::fclose(F);
	return true;
}

/** Streets, signals, ways, the ground and the houses of one map in a number. */
static uint32_t MapNumber(int K)
{
	using namespace TTLogic;
	TTMap::Use(K);
	::Hash All;
	for (int I = 0; I < GridLines; ++I)
		for (int J = 0; J < GridLines; ++J)
		{
			const Node N(I, J);
			All.Add((uint32_t)TTMap::Arms(I, J));
			const Node Near = NearestNode(NodePos(N) + Vec2(700.0, -400.0));
			All.Add((uint32_t)(Near.I * GridLines + Near.J));
			for (int D = 0; D < 4; ++D)
			{
				All.Add((uint32_t)HasStreet(N, D));
				if (HasStreet(N, D)) for (int X : ValidExits(Step(N, D), D)) All.Add((uint32_t)X);
				for (int T = 0; T < 8; ++T) All.Add((uint32_t)SignalFor(N, D, T * 3.1));
			}
			const Node To = NearestNode(NodePos(Node((I * 5 + J) % GridLines, (J * 7 + 3) % GridLines)));
			for (const Vec2& W : RouteWaypoints(NearestNode(NodePos(N)), To)) All.Add(W);
		}
	for (int X = -260; X <= 260; X += 3) for (int Y = -260; Y <= 260; Y += 3) All.Add((uint32_t)IsOnRoad(Vec2(X * 100.0, Y * 100.0)));
	for (int I = 0; I < Blocks; ++I)
		for (int J = 0; J < Blocks; ++J)
		{
			All.Add((uint32_t)TTMap::IsPark(I, J));
			All.Add((uint32_t)TTMap::IsOpenGround(I, J));
			for (int L = 0; L < 4; ++L)
			{
				const uint32_t Pick = TTLogic::Hash(I * 2 + L / 2, J * 2 + L % 2, 1337);
				for (const double Share : {0.1, 0.6, 0.95})
				{
					const int Floors = TTMap::FloorsFor(TTMap::BlockAt(I, J), Pick, Share);
					All.Add((uint32_t)Floors);
					if (K) All.Add((uint32_t)TTMap::StyleFor(Floors, Pick));
				}
			}
			if (TTMap::BlockAt(I, J) == 'B') { const TTHouse::House H = TTHouse::HallOf(I, J); All.Add(H.At); All.Add((uint32_t)(H.SignX + 1)); All.Add((uint32_t)(H.SignY + 1)); All.Add((uint32_t)H.Floors); }
		}
	TTMap::Use(0);
	return All.H;
}

int main(int Argc, char** Argv)
{
	using namespace TTStory;
	if (Argc == 3 && !std::strcmp(Argv[1], "maps")) return WriteMaps(Argv[2]) ? 0 : 1; // only the maps: quick
	if (Argc < 6) return 2;
	FILE* F = std::fopen(Argv[1], "wb");
	if (!F) return 1;
	std::fprintf(F, "// Generated by Tests/Web/dump.cpp from the C++ rules. Do not edit.\n");
	std::fprintf(F, "export const LEVELS = [\n");
	for (int L = 0; L < LevelCount; ++L)
	{
		const Level& X = LevelFor(L);
		std::fprintf(F, "  {name: %s, text: %s, robbers: %d, maxRobbers: %d, elites: %d, shooters: %d, tactics: %d, staysHome: %s, cells: %d",
			Q(X.Name).c_str(), Q(X.Text).c_str(), X.Robbers, X.MaxRobbers, X.Elites, X.Shooters, X.Tactics, X.bStaysHome ? "true" : "false", X.Cells);
		const struct { const char* Key; double V; } Values[] = {{"braid", X.Braid}, {"branch", X.Branch}, {"accuracy", X.Accuracy}, {"reaction", X.Reaction}, {"damage", X.Damage},
			{"par", X.Par}, {"score", X.Score}, {"refill", X.Refill}, {"regen", X.Regen}, {"own", X.Own}, {"size", X.Size}, {"health", X.Health}, {"speed", X.Speed}, {"cadence", X.Cadence}, {"sight", X.Sight}, {"radio", X.Radio}};
		for (const auto& V : Values) std::fprintf(F, ", %s: %s", V.Key, N(V.V).c_str());
		std::fprintf(F, "},\n");
	}
	std::fprintf(F, "];\n// The walls of the maze on every tier: the line of light and the top. The surfaces are wall/0.jpg to wall/4.jpg.\nexport const WALLS = [\n");
	for (int L = 0; L < LevelCount; L += StepsPerTier)
	{
		const Walls& W = WallsFor(L);
		std::fprintf(F, "  {maze: %s, light: [%s, %s, %s], top: [%s, %s, %s]},\n", Q(W.Maze).c_str(), N(W.Light[0]).c_str(), N(W.Light[1]).c_str(), N(W.Light[2]).c_str(), N(W.Top[0]).c_str(), N(W.Top[1]).c_str(), N(W.Top[2]).c_str());
	}
	std::fprintf(F, "];\nexport const JOBS = [\n");
	for (int V = 1; V <= Chapters; ++V)
	{
		const Job& J = JobFor(V);
		std::fprintf(F, "  {name: %s, brief: %s, keys: %d, pieces: %d, gateCloses: %s},\n", Q(J.Name).c_str(), Q(J.Brief).c_str(), J.Keys, J.Pieces, J.bGateCloses ? "true" : "false");
	}
	std::fprintf(F, "];\n// 0 pistol, 1 SMG, 2 shotgun, 3 rifle, 4 grenades, 5 bazooka, 6 sniper rifle, 7 knife. rounds: what is found for it. Distances in metres.\nexport const WEAPONS = [\n");
	for (int W = 0; W < (int)TTWeapons::Weapon::Count; ++W)
	{
		const TTWeapons::WeaponSpec& S = TTWeapons::Spec((TTWeapons::Weapon)W);
		std::fprintf(F, "  {name: %s, damage: %s, interval: %s, pellets: %d, spread: %s, range: %s, mag: %d, reload: %s, automatic: %s, reserve: %d, rounds: %s},\n", Q(S.Name).c_str(), N(S.Damage).c_str(),
			N(S.Interval).c_str(), S.Pellets, N(S.SpreadDeg).c_str(), N(S.Range / 100).c_str(), S.MagSize, N(S.ReloadSeconds).c_str(), S.bAutomatic ? "true" : "false", S.StartReserve, Q(TTWeapons::RoundsOf((TTWeapons::Weapon)W)).c_str());
	}
	std::fprintf(F, "];\n// By the number of the weapon: so much closer its telescope brings everything, and so far a shot of the player is heard.\nexport const ZOOM = [");
	for (int W = 0; W < (int)TTWeapons::Weapon::Count; ++W) std::fprintf(F, "%s%s", W ? ", " : "", N(TTWeapons::ZoomOf((TTWeapons::Weapon)W)).c_str());
	std::fprintf(F, "], HEARD = [");
	for (int W = 0; W < (int)TTWeapons::Weapon::Count; ++W) std::fprintf(F, "%s%s", W ? ", " : "", N(TTWeapons::HeardOf((TTWeapons::Weapon)W) / 100).c_str());
	std::fprintf(F, "];\n// The player has the first ones; the last is a blade.\nexport const GUNS = %d, BLADE = %d;\n// How grenades and rockets fly and burst (TTBlastLogic.h), by the number of the weapon. lift in degrees, edge: share of the damage at the end of the radius.\nexport const BLAST = {own: %s, noise: %s, shake: %s, kinds: {", TTWeapons::PlayerWeaponCount, (int)TTWeapons::Weapon::Knife,
		N(TTBlast::Own).c_str(), N(TTBlast::Noise / 100).c_str(), N(TTBlast::Shake / 100).c_str());
	for (const TTWeapons::Weapon W : {TTWeapons::Weapon::Grenade, TTWeapons::Weapon::Bazooka})
	{
		const TTBlast::Kind& K = TTBlast::Of(W);
		std::fprintf(F, "%s\n  %d: {speed: %s, lift: %s, gravity: %s, bounce: %s, slide: %s, fuse: %s, radius: %s, core: %s, edge: %s, body: %s, onTouch: %s}", W == TTWeapons::Weapon::Grenade ? "" : ",", (int)W, N(K.Speed / 100).c_str(), N(K.Lift).c_str(),
			N(K.Gravity / 100).c_str(), N(K.Bounce).c_str(), N(K.Slide).c_str(), N(K.Fuse).c_str(), N(K.Radius / 100).c_str(), N(K.Core / 100).c_str(), N(K.Edge).c_str(), N(K.Body / 100).c_str(), K.bOnTouch ? "true" : "false");
	}
	const auto InBrackets = [](int Count, auto Get) { std::string Out = "["; for (int K = 0; K < Count; ++K) Out += (K ? ", " : "") + N(Get(K)); return Out + "]"; };
	using TTWeapons::Weapon;
	std::fprintf(F, "}};\n// Walls that break (TTBreachLogic.h). share: what a weapon does to a wall for each point of damage; pierce: what is left of its bullet behind a wall as soft as leaves; reach: of a blast.\n"
		"export const BREACH = {share: %s, pierce: %s, reach: %s, maze: %s, outer: %s, mazeSoft: %s, house: %s, houseSoft: %s, others: %s, pane: %s};\n",
		InBrackets((int)Weapon::Count, [](int W) { return TTBreach::WallShare((Weapon)W); }).c_str(), InBrackets((int)Weapon::Count, [](int W) { return TTBreach::Pierce((Weapon)W); }).c_str(),
		InBrackets((int)Weapon::Count, [](int W) { return TTBreach::BlastReach((Weapon)W) / 100; }).c_str(), InBrackets(5, [](int T) { return TTBreach::MazeHealth(T, false); }).c_str(),
		N(TTBreach::MazeHealth(0, true) / TTBreach::MazeHealth(0, false)).c_str(), InBrackets(5, [](int T) { return TTBreach::MazeSoft(T); }).c_str(), InBrackets(4, [](int T) { return TTBreach::HouseHealth(T); }).c_str(),
		InBrackets(4, [](int T) { return TTBreach::HouseSoft(T); }).c_str(), N(TTBreach::Others).c_str(), N(TTBreach::Pane).c_str());
	std::fprintf(F, "// What lies in the dead ends of a maze, in this order.\nexport const MAZE_SUPPLIES = [");
	for (int K = 0; K < TTWeapons::MazeSupplies; ++K)
	{
		const TTWeapons::Supply& S = TTWeapons::InMaze(K);
		std::fprintf(F, "%s{kind: %s, weapon: %d, amount: %d}", K ? ", " : "", S.bHealth ? "\"health\"" : "\"ammo\"", (int)S.Gun, S.Amount);
	}
	std::fprintf(F, "];\n// 0 thug, 1 shotgunner, 2 rifleman, 3 rusher, 4 vault guard, 5 sniper, 6 grenadier, 7 shield, 8 medic. Metres and metres per second.\nexport const ROBBERS = [\n");
	for (int R = 0; R < (int)TTWeapons::RobberType::Count; ++R)
	{
		const TTWeapons::RobberSpec& S = TTWeapons::Robber((TTWeapons::RobberType)R);
		std::fprintf(F, "  {name: %s, gun: %d, health: %s, speed: %s, sight: %s, range: %s, accuracy: %s, reaction: %s, damage: %s},\n", Q(S.Name).c_str(), (int)S.Gun, N(S.Health).c_str(),
			N(S.RunSpeed / 100).c_str(), N(S.SightRange / 100).c_str(), N(S.FireRange / 100).c_str(), N(S.Accuracy).c_str(), N(S.ReactionSeconds).c_str(), N(S.DamageScale).c_str());
	}
	std::fprintf(F, "];\nexport const REGIONS = [\n");
	for (const Region& R : Regions()) std::fprintf(F, "  {code: %s, name: %s, age: %d},\n", Q(R.Code).c_str(), Q(R.Name).c_str(), R.MinAge);
	std::fprintf(F, "];\n// Countries that belong to a region with another name.\nexport const COUNTRIES = {");
	for (char A = 'A'; A <= 'Z'; ++A)
		for (char B = 'A'; B <= 'Z'; ++B)
		{
			const std::string Code = {A, B}, In = RegionFor(Code).Code;
			if (In != "*" && In != Code) std::fprintf(F, "%s: %s, ", Code.c_str(), Q(In.c_str()).c_str());
		}
	std::fprintf(F, "};\n// [moment][explorer ? 1 : 0][vault 1 to 6, the last one stands for all later ones]: speaker, text, recording in voice/\nexport const LINES = {\n");
	static const char* Moments[] = {"intro", "vaultOpen", "enter", "key", "unlocked", "piece", "boxTaken", "gateCloses", "secured", "rewind", "gateShut", "wanted", "arrested", "guard", "guardDown", "ending", "heist", "heistWon", "heistLost"};
	static_assert(sizeof Moments / sizeof *Moments == (size_t)Moment::Count);
	for (int M = 0; M < (int)Moment::Count; ++M)
	{
		std::fprintf(F, "  %s: [", Moments[M]);
		for (int E = 0; E < 2; ++E)
		{
			std::fprintf(F, "%s[", E ? ", " : "");
			for (int V = 1; V <= Chapters + 1; ++V)
			{
				std::fprintf(F, "%s[", V > 1 ? ", " : "");
				bool bFirst = true;
				for (const Line& X : Lines((Moment)M, V, E == 1))
				{
					std::fprintf(F, "%s[%s, %s, %s]", bFirst ? "" : ", ", Q(X.Speaker).c_str(), Q(X.Text).c_str(), Q(X.Id).c_str());
					bFirst = false;
				}
				std::fprintf(F, "]");
			}
			std::fprintf(F, "]");
		}
		std::fprintf(F, "],\n");
	}
	std::fprintf(F, "};\n// What happens often: the words for the second and the third time\nexport const MORE_LINES = {\n");
	for (int M = 0; M < (int)Moment::Count; ++M)
	{
		if (std::string(Lines((Moment)M, 1).front().Id) == Lines((Moment)M, 1, false, 1).front().Id) continue;
		std::fprintf(F, "  %s: [", Moments[M]);
		for (int T = 1; T < Turns; ++T)
		{
			const Line X = Lines((Moment)M, 1, false, T).front();
			std::fprintf(F, "%s[[%s, %s, %s]]", T > 1 ? ", " : "", Q(X.Speaker).c_str(), Q(X.Text).c_str(), Q(X.Id).c_str());
		}
		std::fprintf(F, "],\n");
	}
	std::fprintf(F, "};\n// People on foot in the city: passers-by, officers on patrol\nexport const CROWD = {people: %d, patrol: %d};\n", TTLogic::People, TTLogic::Patrol);
	std::fprintf(F, "// Keepers of the shops and characters in the streets (TTFolkLogic.h). who: 1 a woman, 2 a man; cut: 0 sweater, 1 open jacket, 2 short sleeves, 3 suit; null = left to chance\nexport const FOLK = {start: %d, most: %d, machine: %d, robbery: %d, quick: %g, tough: %g, reach: %g, counter: %g,\n  keepers: [\n",
		TTFolk::StartMoney, TTFolk::MostMoney, TTFolk::ForMachine, TTFolk::ForRobbery, TTFolk::Quick, TTFolk::Tough, TTFolk::TalkReach / 100.0, TTFolk::CounterReach / 100.0);
	for (int K = 0; K < TTHouse::Kinds; ++K)
	{
		const TTFolk::Keeper& P = TTFolk::KeeperOf(static_cast<TTHouse::Kind>(K));
		std::fprintf(F, "    {voice: %s, title: %s, place: %s, music: %s, air: %s, look: %s,\n      hi: %s, ty: %s, no: %s},\n", Q(P.Voice).c_str(), Q(P.Title).c_str(), Q(P.Place).c_str(), Q(TTFolk::MusicOf(static_cast<TTHouse::Kind>(K))).c_str(), Q(TTFolk::AirOf(static_cast<TTHouse::Kind>(K))).c_str(),
			Clothes(P.Look).c_str(), List(P.Hi, TTFolk::Hellos).c_str(), List(P.Ty, TTFolk::Thanks).c_str(), Q(P.No).c_str());
	}
	std::fprintf(F, "  ],\n  roles: [\n");
	for (int K = 0; K < TTFolk::Roles; ++K)
	{
		const TTFolk::Character& P = TTFolk::CharacterOf(static_cast<TTFolk::Role>(K));
		std::fprintf(F, "    {voice: %s, title: %s, pace: %g, look: %s,\n      woman: %s, man: %s},\n", Q(P.Voice).c_str(), Q(P.Title).c_str(), P.Pace / 100.0, Clothes(P.Look).c_str(), List(P.Woman, TTFolk::Lines).c_str(), List(P.Man, TTFolk::Lines).c_str());
	}
	std::fprintf(F, "  ]};\n");
	std::fprintf(F, "// What the player can carry (TTBagLogic.h): so many of each kind, more with the backpack; the first ones help against harm\nexport const BAG = {most: %d, more: %d, backpack: %d, healing: %d, goods: [\n", TTBag::Most, TTBag::MostWithBackpack, TTBag::Backpack, TTBag::Healing);
	for (int K = 0; K < TTBag::Goods; ++K)
	{
		const TTBag::Spec& G = TTBag::SpecOf(static_cast<TTBag::Good>(K));
		std::fprintf(F, "  {name: %s, about: %s, amount: %d, shape: %s},\n", Q(G.Name).c_str(), Q(G.About).c_str(), G.Amount, Q(G.Shape).c_str());
	}
	std::fprintf(F, "]};\n");
	std::fprintf(F, "// Kinds of vehicles (TTCarLogic.h), in metres. tyre: 0 car, 1 truck, 2 motorcycle, 3 scooter, 4 rover. motor: 0 car, 1 motorcycle, 2 truck, 3 electric. seat: 0 behind dark glass, 1 on a saddle, 2 open\nexport const CARS = [\n");
	for (int I = 0; I < TTCar::Count; ++I)
	{
		const TTCar::Kind& K = TTCar::Kinds[I];
		std::fprintf(F, "  {name: %s, shape: %s, long: %g, wide: %g, high: %g, front: %g, rear: %g, rear2: %g, track: %g, radius: %g, tyre: %d, push: %g, drag: %.8g, brake: %g, steer: %g, weight: %g, tough: %g, cover: %g, cruise: %g, earth: %d, space: %d, camera: %g, eye: %g, motor: %d, pitch: %g, trailer: %d, seat: %d, inertia: %.8g",
			Q(K.Name).c_str(), Q(K.Mesh + 3).c_str(), K.Long / 100, K.Wide / 100, K.High / 100, K.Front / 100, K.Rear / 100, K.Rear2 / 100, K.Track / 100, K.Radius / 100, (int)K.Wheels, K.Push, TTCar::Drag(K), K.Brake, K.Steer, K.Weight, K.Tough, K.Cover, K.Cruise, K.Earth, K.Space,
			K.Camera / 100, K.Eye / 100, (int)K.Sound, K.Pitch, K.Trailer, (int)K.Driver, TTCar::Inertia(K));
		if (K.Driver != TTCar::Seat::Hidden) std::fprintf(F, ",\n    ride: {hip: [%g, %g, %g], back: %g, hand: [%g, %g, %g], foot: [%g, %g, %g]}", K.HipX / 100, K.HipY / 100, K.HipZ / 100, K.Back, K.HandX / 100, K.HandY / 100, K.HandZ / 100, K.FootX / 100, K.FootY / 100, K.FootZ / 100);
		std::fprintf(F, "},\n");
	}
	std::fprintf(F, "];\nexport const TRAILERS = [");
	for (int I = 0; I < TTCar::Loads; ++I)
	{
		const TTCar::Load& L = TTCar::Trailers[I];
		std::fprintf(F, "%s\n  {shape: %s, hitch: %g, high: %g, nose: %g, tail: %g, wide: %g, low: %g, roof: %g, skirt: %g, axles: [%g, %g]}", I ? "," : "", Q(L.Mesh + 3).c_str(), L.Hitch / 100, L.High / 100, L.Nose / 100, L.Tail / 100, L.Wide / 100, L.Low / 100, L.Roof / 100, L.Skirt / 100, L.Axle1 / 100, L.Axle2 / 100);
	}
	std::fprintf(F, "];\nexport const LONG = {most: %d, fold: %g}; // so many with a trailer at once, and how far a trailer can stand across\n// What stands at the kerb near the start: [for an even, for an odd random number], on Earth and in space\nexport const KERB = [", TTCar::MaxLong, TTCar::MaxFold);
	for (int W = 0; W < 2; ++W)
	{
		std::fprintf(F, "%s[", W ? ", " : "");
		for (int R = 0; R < 2; ++R) std::fprintf(F, "%s[%d, %d, %d, %d]", R ? ", " : "", TTCar::Parked(W == 1, 0, R), TTCar::Parked(W == 1, 1, R), TTCar::Parked(W == 1, 2, R), TTCar::Parked(W == 1, 3, R));
		std::fprintf(F, "]");
	}
	std::fprintf(F, "];\n");
	std::fprintf(F, "// Faces (TTFaceLogic.h). looks: for each mood how high the brows are, how far their inner ends come down, how open the eyes are, the lower lid, the corners of the mouth, how open and how wide it is, the teeth\nexport const FACES = {turn: %g, quick: %g, greys: %g, looks: [", TTFace::Turn, TTFace::Quick, TTFace::Greys);
	for (int K = 0; K < static_cast<int>(TTFace::Mood::Count); ++K)
	{
		const TTFace::Look& L = TTFace::Looks[K];
		std::fprintf(F, "%s\n  [%g, %g, %g, %g, %g, %g, %g, %g]", K ? "," : "", L.BrowUp, L.BrowIn, L.Eye, L.Squint, L.Curve, L.Open, L.Wide, L.Teeth);
	}
	std::fprintf(F, "],\n  hasty: [");
	for (int K = 0; K < static_cast<int>(TTFace::Mood::Count); ++K) std::fprintf(F, "%s%d", K ? ", " : "", TTFace::IsQuick(static_cast<TTFace::Mood>(K)) ? 1 : 0);
	std::fprintf(F, "], irises: [");
	for (int K = 0; K < 6; ++K) std::fprintf(F, "%s[%g, %g, %g]", K ? ", " : "", TTFace::Irises[K][0], TTFace::Irises[K][1], TTFace::Irises[K][2]);
	std::fprintf(F, "],\n  owns: ["); // for the player, a man and a woman each: seed, cut, beard, mark, iris
	for (int K = 0; K < TTFace::OwnCount; ++K) for (int W = 0; W < 2; ++W) { const TTFace::Own& O = TTFace::Owns[K][W]; std::fprintf(F, "%s[%u, %d, %d, %d, %d]%s", W ? ", " : K ? ", [" : "[", O.Seed, O.Cut, O.Beard, O.Mark, O.Iris, W ? "]" : ""); }
	std::fprintf(F, "],\n  screens: [");
	for (int K = 0; K < 9; ++K) std::fprintf(F, "%s[%d, %d]", K ? ", " : "", (int)TTFace::Screens[K][0], (int)TTFace::Screens[K][1]);
	std::fprintf(F, "],\n  sleepers: ["); // hollow cheeks, cracks, how far the jaw hangs, one eye out, veins, a seam
	for (int K = 0; K < 8; ++K) { const TTFace::Sleeper& Z = TTFace::Sleepers[K]; std::fprintf(F, "%s[%g, %g, %g, %g, %g, %g]", K ? ", " : "", Z.Hollow, Z.Cracks, Z.Hangs, Z.OneEye, Z.Veins, Z.Seam); }
	std::fprintf(F, "],\n  // some faces as the rules make them, for the test: [seed, woman, age or -1, shape, cut, beard, mark, iris, age, mood at rest, screen of a machine of type seed %% 9, sleeper of type seed %% 8]\n  proof: [");
	for (int K = 0; K < 24; ++K)
	{
		const unsigned Seed = K < 12 ? K : K * 77777777u;
		const double Age = K % 5 == 4 ? 0.9 : -1;
		const TTFace::Face A = TTFace::Make(Seed, K % 2 == 1, Age);
		std::fprintf(F, "%s\n    [%u, %d, %g, [", K ? "," : "", Seed, K % 2, Age);
		for (int P = 0; P < TTFace::Parts; ++P) std::fprintf(F, "%s%.9g", P ? ", " : "", A.Shape[P]);
		std::fprintf(F, "], %d, %d, %d, %d, %.9g, %d, %d, %d]", A.Cut, A.Beard, A.Mark, A.Iris, A.Age, (int)A.Rests, (int)TTFace::ScreenOf(Seed % 9, Seed), (int)(&TTFace::SleeperOf(Seed % 8, Seed) - TTFace::Sleepers));
	}
	std::fprintf(F, "]};\n");
	std::fprintf(F, "// The player (TTHeroLogic.h): the first name is the one that was recorded\nexport const HERO = {longest: %d, names: [", TTHero::LongestName);
	for (int K = 0; K < TTHero::NameCount; ++K) std::fprintf(F, "%s%s", K ? ", " : "", Q(TTHero::Names[K]).c_str());
	std::fprintf(F, "]};\n");
	std::fprintf(F, "// The wardrobe (TTWardrobeLogic.h): name, linear colour, what it takes (0 nothing, 1 vaults, 2 rank, 3 place) with two numbers, how much it glows, how to earn it\nexport const WARDROBE = [\n");
	for (int S = 0; S < TTWardrobe::SlotCount; ++S)
	{
		std::fprintf(F, "  {name: %s, choices: [", Q(TTWardrobe::SlotName(S)).c_str());
		bool bFirst = true;
		for (const TTWardrobe::Choice& C : TTWardrobe::Choices(S))
		{
			if (!bFirst) std::fprintf(F, ", ");
			bFirst = false;
			std::fprintf(F, "{name: %s, color: [%s, %s, %s], need: [%d, %d, %d], glow: %s, how: %s, shape: %s}", Q(C.Name).c_str(), N(C.R).c_str(), N(C.G).c_str(), N(C.B).c_str(),
				(int)C.What, C.A, C.Least, N(C.Glow).c_str(), Q(TTWardrobe::HowTo(C).c_str()).c_str(), Q(C.Shape).c_str());
		}
		std::fprintf(F, "]},\n");
	}
	std::fprintf(F, "];\n// Clothing items that lie around: how many there are, how many lie in the streets, one machine in so many carries one\nexport const ITEMS = {count: %d, city: %d, machine: %d};\n", TTWardrobe::ItemCount, TTWardrobe::InCity, TTWardrobe::MachineChance);
	std::fprintf(F, "// How the outfits are cut: suit, open jacket, short sleeves, piping (1 bands, 2 edges)\nexport const CUTS = [");
	for (int K = 0; K < TTWardrobe::CountOf(TTWardrobe::Outfit); ++K) std::fprintf(F, "%s[%d, %d, %d, %d]", K ? ", " : "", TTWardrobe::IsSuit(K), TTWardrobe::IsOpenJacket(K), TTWardrobe::HasShortSleeves(K), TTWardrobe::PipingOf(K));
	std::fprintf(F, "];\n");
	std::fprintf(F, "// What Wick says to the steps of the tutorial (TTStory::SpokenFor), and after how many seconds\nexport const TEACH = [");
	for (int K = 0; K < (int)Lesson::Done; ++K) { const Line& L = SpokenFor((Lesson)K); std::fprintf(F, "%s[%s, %s, %s]", K ? ", " : "", Q(L.Speaker).c_str(), Q(L.Text).c_str(), Q(L.Id).c_str()); }
	std::fprintf(F, "], TEACH_AFTER = %s;\n", N(SpokenAfter).c_str());
	// The other parts of the tutorial
	std::fprintf(F, "// What can have another key (TTKeyLogic.h). key: the first one; keys: name and code of those that can be chosen in a browser.\nexport const KEYS = {\n  actions: [");
	for (int K = 0; K < TTKey::Actions; ++K)
	{
		const TTKey::Words& W = TTKey::Of((TTKey::Action)K);
		std::fprintf(F, "%s{id: %s, title: %s, key: %s, weapons: %s}", K ? ",\n    " : "", Q(W.Id).c_str(), Q(W.Title).c_str(), Q(W.First).c_str(), W.bWeapons ? "true" : "false");
	}
	std::fprintf(F, "],\n  keys: [");
	bool bFirstKey = true;
	for (const TTKey::Key& Key : TTKey::Keys()) if (*Key.Web) { std::fprintf(F, "%s[%s, %s]", bFirstKey ? "" : ", ", Q(Key.Name).c_str(), Q(Key.Web).c_str()); bFirstKey = false; }
	std::fprintf(F, "]};\n");
	WriteTale(F);
	WriteScripts(F);
	std::fprintf(F, "// The rule of each map (TTRuleLogic.h). text: for those who fight; plain: for explorers. Numbers scale what the level says.\nexport const MAP_RULES = [");
	for (int K = 0; K < TTMap::Count; ++K)
	{
		const TTRule::Rule& R = TTRule::At(K);
		std::fprintf(F, "%s\n  {name: %s, text: %s,\n    plain: %s, sight: %g, noise: %g, accuracy: %g, reaction: %g, damage: %g, health: %g, speed: %g, pace: %g, burn: %g, refill: %g, price: %g, gravity: %g}", K ? "," : "",
			Q(R.Name).c_str(), Q(R.Text).c_str(), Q(R.Plain).c_str(), R.Sight, R.Noise, R.Accuracy, R.Reaction, R.Damage, R.Health, R.Speed, R.Pace, R.Burn, R.Refill, R.Price, R.Gravity);
	}
	std::fprintf(F, "];\n");
	static const char* Counted[] = {"machines", "guards", "zombies", "specials", "rivals", "vaults", "unhurt", "masters", "maps", "crowns", "matches", "errands", "robberies", "photos", "leaps", "walls", "far", "shots", "hits", "downs", "seconds", "acts", "stars", "tapes", "stories"};
	static_assert(sizeof(Counted) / sizeof(*Counted) == TTFeat::Counts, "A name for everything that is counted");
	std::fprintf(F, "// What is counted and the achievements (TTFeatLogic.h). what: the place in counts, weapons: not without them, far: a long shot in metres.\nexport const FEATS = {far: %s, counts: [", N(TTFeat::FarShot / 100.0).c_str());
	for (int K = 0; K < TTFeat::Counts; ++K) std::fprintf(F, "%s%s", K ? ", " : "", Q(Counted[K]).c_str());
	std::fprintf(F, "], bits: [");
	for (int K = 0, N2 = 0; K < TTFeat::Counts; ++K) if (TTFeat::IsBits((TTFeat::Count)K)) std::fprintf(F, "%s%d", N2++ ? ", " : "", K);
	std::fprintf(F, "],\n  feats: [");
	for (size_t K = 0; K < TTFeat::Feats().size(); ++K)
	{
		const TTFeat::Feat& E = TTFeat::Feats()[K];
		std::fprintf(F, "%s{title: %s, text: %s, what: %d, need: %d, weapons: %s}", K ? ",\n    " : "", Q(E.Title).c_str(), Q(E.Text).c_str(), (int)E.What, E.Need, E.bWeapons ? "true" : "false");
	}
	std::fprintf(F, "],\n  lines: [");
	for (size_t K = 0; K < TTFeat::Lines().size(); ++K)
	{
		const TTFeat::Line& L = TTFeat::Lines()[K];
		std::fprintf(F, "%s{title: %s, what: %d, weapons: %s}", K ? ", " : "", Q(L.Title).c_str(), (int)L.What, L.bWeapons ? "true" : "false");
	}
	std::fprintf(F, "]};\n");
	std::fprintf(F, "// The other parts of the tutorial (TTLessonLogic.h): seconds, metres and shots. first: the step a part begins with, keys, pad and touch: how it is done.\nexport const LEARN = {aim: %s, torch: %s, run: %s, least: %s, wake: %s, shots: %d, prize: %d, beat: %d,\n  parts: [",
		N(TTLesson::AimSeconds).c_str(), N(TTLesson::TorchSeconds).c_str(), N(TTLesson::RunMeters).c_str(), N(TTLesson::Least).c_str(), N(TTLesson::WakeMeters).c_str(), TTLesson::Shots, TTLesson::Prize, (int)TTLesson::Step::Beat);
	for (int K = 0; K < TTLesson::Chapters; ++K)
	{
		const TTLesson::Chapter C = (TTLesson::Chapter)K;
		std::fprintf(F, "%s{title: %s, about: %s, first: %d, size: %d, modes: [", K ? ",\n    " : "", Q(TTLesson::TextFor(C).Title).c_str(), Q(TTLesson::TextFor(C).About).c_str(), C == TTLesson::Chapter::Heist ? 0 : (int)TTLesson::First(C), TTLesson::SizeOf(C));
		bool bFirstMode = true;
		for (int M = 0; M < 4; ++M) if (TTLesson::Fits(C, (TTLesson::Mode)M)) { std::fprintf(F, "%s%d", bFirstMode ? "" : ", ", M); bFirstMode = false; }
		std::fprintf(F, "]}");
	}
	std::fprintf(F, "],\n  steps: [");
	for (int K = 0; K < TTLesson::Steps; ++K)
	{
		const TTLesson::StepText& T = TTLesson::TextFor((TTLesson::Step)K);
		std::fprintf(F, "%s{title: %s, keys: %s, pad: %s, touch: %s, say: [%s, %s, %s]}", K ? ",\n    " : "", Q(T.Title).c_str(), Q(T.Keyboard).c_str(), Q(T.Gamepad).c_str(), Q(T.Touch).c_str(), Q(T.Spoken.Speaker).c_str(), Q(T.Spoken.Text).c_str(), Q(T.Spoken.Id).c_str());
	}
	std::fprintf(F, "]};\n");
	// How clever they are
	std::fprintf(F, "// How clever machines and zombies are on every level (TTMindLogic.h): seconds, shares and m/s. MIND: the numbers that are the same on all of them, in metres.\nexport const MINDS = [");
	for (const bool bZombie : {false, true})
	{
		std::fprintf(F, "%s[", bZombie ? ", " : "");
		for (int L = 0; L < TTStory::LevelCount; ++L)
		{
			const TTMind::Mind M = TTMind::MindFor(L, bZombie);
			std::fprintf(F, "%s\n  {memory: %s, search: %d, foresee: %s, cover: %s, weave: %s, flank: %s, team: %d, homes: %s, floors: %d, rage: %s, windows: %s, trace: %s, astray: %s, reach: %s, storm: %s, many: %d, pin: %s}", L ? "," : "", N(M.Memory).c_str(), M.Search, N(M.Foresee).c_str(), N(M.Cover).c_str(),
				N(M.Weave / 100).c_str(), N(M.Flank).c_str(), M.Team, N(M.Homes).c_str(), M.Floors, N(M.Rage).c_str(), M.bWindows ? "true" : "false",
				N(M.Trace).c_str(), N(M.Astray).c_str(), N(M.Reach).c_str(), N(M.Storm).c_str(), M.Many, N(M.Pin).c_str());
		}
		std::fprintf(F, "]");
	}
	std::fprintf(F, "];\n/** Crouching and lying down: heights and distances in metres, shares, seconds. */\nexport const COVER = {marks: [%s, %s], lowMarks: [%s, %s], body: %s, lowBody: %s, sinks: %s, speed: %s, steady: %s, seen: %s, near: %s, low: %s, high: %s, seconds: %s, barrier: [%s, %s, %s], every: %d, barrierNear: %s,\n  flat: {marks: [%s, %s], body: %s, sinks: %s, speed: %s, steady: %s, seen: %s, low: %s, seconds: %s, hold: %s, long: %s, pull: %s}};\n",
		N(TTCover::Marks[0] / 100).c_str(), N(TTCover::Marks[1] / 100).c_str(), N(TTCover::LowMarks[0] / 100).c_str(), N(TTCover::LowMarks[1] / 100).c_str(), N(TTCover::Body / 100).c_str(), N(TTCover::LowBody / 100).c_str(),
		N(TTCover::Sinks / 100).c_str(), N(TTCover::Speed).c_str(), N(TTCover::Steady).c_str(), N(TTCover::Seen).c_str(), N(TTCover::Near / 100).c_str(), N(TTCover::Low / 100).c_str(), N(TTCover::High / 100).c_str(), N(TTCover::Seconds).c_str(),
		N(TTCover::BarrierLong / 100).c_str(), N(TTCover::BarrierDeep / 100).c_str(), N(TTCover::BarrierHigh / 100).c_str(), TTCover::BarrierEvery, N(TTCover::BarrierNear / 100).c_str(),
		N(TTCover::FlatMarks[0] / 100).c_str(), N(TTCover::FlatMarks[1] / 100).c_str(), N(TTCover::FlatBody / 100).c_str(), N(TTCover::FlatSinks / 100).c_str(), N(TTCover::FlatSpeed).c_str(), N(TTCover::FlatSteady).c_str(), N(TTCover::FlatSeen).c_str(),
		N(TTCover::FlatLow / 100).c_str(), N(TTCover::FlatSeconds).c_str(), N(TTCover::FlatHold).c_str(), N(TTCover::FlatLong / 100).c_str(), N(TTCover::FlatPull / 100).c_str());
	std::fprintf(F, "/** The special kinds (TTKindLogic.h): metres, seconds; beam and every go by level. */\nexport const KIND = {beam: [");
	for (int L = 0; L < LevelCount; ++L) std::fprintf(F, "%s%s", L ? ", " : "", N(TTKind::BeamSeconds(L)).c_str());
	std::fprintf(F, "], still: %s, throwEvery: [", N(TTKind::BeamStill).c_str());
	for (int L = 0; L < LevelCount; ++L) std::fprintf(F, "%s%s", L ? ", " : "", N(TTKind::ThrowEvery(L)).c_str());
	std::fprintf(F, "], throwBow: %s, throwNear: %s, throwFar: %s, raise: %s, remembers: %s, foe: %s, shieldHalf: %s, shieldHealth: %s, shieldTurn: %s, healNear: %s, healStands: %s, healRate: %s, healBelow: %s,\n", N(TTKind::ThrowBow).c_str(), N(TTKind::ThrowNear / 100).c_str(), N(TTKind::ThrowFar / 100).c_str(),
		N(TTKind::ThrowRaise).c_str(), N(TTKind::ThrowRemembers).c_str(), N(TTKind::Foe).c_str(), N(TTKind::ShieldHalf).c_str(), N(TTKind::ShieldHealth).c_str(), N(TTKind::ShieldTurn).c_str(), N(TTKind::HealNear / 100).c_str(), N(TTKind::HealStands / 100).c_str(),
		N(TTKind::HealRate).c_str(), N(TTKind::HealBelow).c_str());
	std::fprintf(F, "  screamer: %d, spitter: %d, bloater: %d, screamEvery: %s, screamSeconds: %s, screamHeard: %s, spitEvery: %s, spitNear: %s, spitFar: %s, spitSpeed: %s, spitWide: %s, spitDamage: %s, spitGravity: %s, burst: %s, burstPlayer: %s, burstOthers: %s};\n", (int)TTKind::Screamer,
		(int)TTKind::Spitter, (int)TTKind::Bloater, N(TTKind::ScreamEvery).c_str(), N(TTKind::ScreamSeconds).c_str(), N(TTKind::ScreamHeard / 100).c_str(), N(TTKind::SpitEvery).c_str(), N(TTKind::SpitNear / 100).c_str(), N(TTKind::SpitFar / 100).c_str(),
		N(TTKind::SpitSpeed / 100).c_str(), N(TTKind::SpitWide / 100).c_str(), N(TTKind::SpitDamage).c_str(), N(TTKind::SpitGravity / 100).c_str(), N(TTKind::BurstRadius / 100).c_str(), N(TTKind::BurstPlayer).c_str(), N(TTKind::BurstOthers).c_str());
	std::fprintf(F, "export const MIND = {gather: %s, gatherNear: %s, gatherFar: %s, gatherHere: %s, gatherComing: %s, coverSeconds: %s, coverAgain: %s, jumps: %d, zombieJumps: %d, fall: %s, houseNear: %s, visitEvery: %s, visits: %d, insideEvery: %d, duckAgain: %s, stormFar: %s, doorNear: %s, doorHere: %s};\n", N(TTMind::GatherSeconds).c_str(), N(TTMind::GatherNear / 100).c_str(), N(TTMind::GatherFar / 100).c_str(), N(TTMind::GatherHere / 100).c_str(), N(TTMind::GatherComing / 100).c_str(), N(TTMind::CoverSeconds).c_str(), N(TTMind::CoverAgain).c_str(),
		TTMind::JumpsFrom, TTMind::ZombieJumpsFrom, N(TTMind::FallScale).c_str(), N(TTMind::HouseNear / 100).c_str(), N(TTMind::VisitEvery).c_str(), TTMind::VisitsAtOnce, TTMind::InsideEvery,
		N(TTMind::DuckAgain).c_str(), N(TTMind::StormFar / 100).c_str(), N(TTMind::DoorNear / 100).c_str(), N(TTMind::DoorHere / 100).c_str());
	// How they play
	std::fprintf(F, "// How they see, aim and strike on every level: like people (TTMindLogic.h). Seconds, degrees, metres and shares; machines and people first, then zombies.\nexport const HANDS = [");
	for (const bool bZombie : {false, true})
	{
		std::fprintf(F, "%s[", bZombie ? ", " : "");
		for (int L = 0; L < TTStory::LevelCount; ++L)
		{
			const TTMind::Hand H = TTMind::HandFor(L, bZombie);
			auto R = [](double V) { return N(std::round(V * 1e4) / 1e4); };
			std::fprintf(F, "%s\n  {again: %s, turn: %s, first: %s, settle: %s, delay: %s, lead: %s, read: %s, kick: %s, burst: %d, guess: %s, raise: %s, early: %s, blow: %s, swerve: %s}", L ? "," : "", R(H.Again).c_str(), R(H.Turn).c_str(), R(H.First).c_str(), R(H.Settle).c_str(),
				R(H.Delay).c_str(), R(H.Lead).c_str(), R(H.Read).c_str(), R(H.Kick).c_str(), H.Burst, R(H.Guess / 100).c_str(), R(H.Raise).c_str(), R(H.Early).c_str(), R(H.Blow).c_str(), R(H.Swerve).c_str());
		}
		std::fprintf(F, "]");
	}
	std::fprintf(F, "];\nexport const HAND = {pace: %s, calm: %s, upright: %s, runs: %s, blink: %s, facing: %s, blade: %s, step: [%s, %s], lunge: %s};\n", N(TTMind::Pace).c_str(), N(TTMind::Calm).c_str(), N(TTMind::Upright).c_str(), N(TTMind::RunsAt / 100).c_str(), N(TTMind::Blink).c_str(), N(TTMind::Facing).c_str(),
		N(TTMind::FacingBlade).c_str(), N(TTMind::StepLeast).c_str(), N(TTMind::StepMost).c_str(), N(TTMind::Lunge / 100).c_str());
	// The mode ZOMBIES
	std::fprintf(F, "// The mode ZOMBIES (TTZombieLogic.h): metres and seconds. kinds has the same places as ROBBERS, loot goes by number, the last one is the giant's.\nexport const ZOMBIES = {light: %s, street: %d, near: %s, far: %s, leaves: %s, giveUp: %s, most: %d, silent: [",
		N(TTZombie::LightCalls / 100).c_str(), TTZombie::InTheStreets, N(TTZombie::StreetNear / 100).c_str(), N(TTZombie::StreetFar / 100).c_str(), N(TTZombie::StreetLeaves / 100).c_str(), N(TTZombie::GiveUpSeconds).c_str(), TTZombie::MostInMaze);
	bool bFirstOne = true;
	for (int K = 0; K < (int)Lesson::Done; ++K) if (!TTZombie::IsSpoken((Lesson)K)) { std::fprintf(F, "%s%d", bFirstOne ? "" : ", ", K); bFirstOne = false; }
	std::fprintf(F, "],\n  kinds: [");
	for (int R = 0; R < (int)TTWeapons::RobberType::Count; ++R)
	{
		const TTWeapons::RobberSpec& S = TTZombie::Spec((TTWeapons::RobberType)R);
		std::fprintf(F, "%s{name: %s, gun: %d, health: %s, speed: %s, sight: %s, range: %s, accuracy: %s, reaction: %s, damage: %s}", R ? ",\n    " : "", Q(S.Name).c_str(), (int)S.Gun, N(S.Health).c_str(),
			N(S.RunSpeed / 100).c_str(), N(S.SightRange / 100).c_str(), N(S.FireRange / 100).c_str(), N(S.Accuracy).c_str(), N(S.ReactionSeconds).c_str(), N(S.DamageScale).c_str());
	}
	std::fprintf(F, "],\n  loot: [");
	for (int K = 0; K < 9; ++K) // the last one is that of a giant
	{
		const TTZombie::Loot L = TTZombie::LootOf(K, K == 8 ? TTWeapons::RobberType::Boss : TTWeapons::RobberType::Thug);
		std::fprintf(F, "%s{kind: %s, weapon: %d, amount: %d}", K ? ", " : "", L.bHealth ? "\"health\"" : "\"ammo\"", (int)L.Gun, L.Amount);
	}
	std::fprintf(F, "]};\n// Its own words: [moment][vault 1 to 17], after that the last twelve again\nexport const ZOMBIE_LINES = {\n");
	for (int M = 0; M < (int)Moment::Count; ++M)
	{
		if (!TTZombie::HasLines((Moment)M)) continue;
		std::fprintf(F, "  %s: [", Moments[M]);
		for (int V = 1; V <= 17; ++V)
		{
			std::fprintf(F, "%s[", V > 1 ? ", " : "");
			bool bFirst = true;
			for (const Line& X : TTZombie::OwnLines((Moment)M, V))
			{
				std::fprintf(F, "%s[%s, %s, %s]", bFirst ? "" : ", ", Q(X.Speaker).c_str(), Q(X.Text).c_str(), Q(X.Id).c_str());
				bFirst = false;
			}
			std::fprintf(F, "]");
		}
		std::fprintf(F, "],\n");
	}
	std::fprintf(F, "};\n");
	// Who calls out in the world
	std::fprintf(F, "// Calls in the world (TTCallLogic.h). group: [recordings, seconds until the next one, who may speak at the same time]\nexport const CALLS = {");
	for (const TTCalls::Group& G : TTCalls::All()) std::fprintf(F, "%s%s: [%d, %g, %d]", &G == &TTCalls::All()[0] ? "" : ", ", G.Name.c_str(), G.Count, G.Gap, TTCalls::ChannelOf(G.Name));
	std::fprintf(F, "};\nexport const VOICES = {bots: [");
	for (int T = 0; T < (int)TTWeapons::RobberType::Count; ++T) std::fprintf(F, "%s%s", T ? ", " : "", Q(TTCalls::BotVoice(T)).c_str());
	std::fprintf(F, "], fire: %g, hurt: %g, say: %g, kin: %g, idle: [%g, %g], moan: [%g, %g], kinRange: %g, ears: %g};\n", TTCalls::FireShare, TTCalls::HurtShare, TTCalls::SayShare, TTCalls::KinShare, TTCalls::IdleLeast, TTCalls::IdleMost, TTCalls::MoanLeast, TTCalls::MoanMost, TTCalls::KinRange / 100.0, TTCalls::Ears / 100.0);
	// The people in the streets
	std::fprintf(F, "// Seconds, metres and shares: who shouts what in the streets (TTCallLogic.h).\nexport const SHOUTS = {own: %s, boomFor: %s, boomReach: %s, pass: [%s, %s], passReach: %s, chatReach: %s, again: %s, broke: %s, thrown: %s, reload: %s, wallRange: %s, breakRange: %s, glance: %s};\n",
		N(TTCalls::OwnFear).c_str(), N(TTCalls::BoomFor).c_str(), N(TTCalls::BoomReach / 100.0).c_str(), N(TTCalls::PassLeast).c_str(), N(TTCalls::PassMost).c_str(), N(TTCalls::PassReach / 100.0).c_str(), N(TTCalls::ChatReach / 100.0).c_str(), N(TTCalls::PassAgain).c_str(),
		N(TTCalls::BreakShare).c_str(), N(TTCalls::ThrowShare).c_str(), N(TTCalls::ReloadShare).c_str(), N(TTCalls::WallRange / 100.0).c_str(), N(TTCalls::BreakRange / 100.0).c_str(), N(TTCalls::GlanceShare).c_str());
	// The ground
	std::fprintf(F, "// What the player walks on, by the name of its step (TTStepLogic.h): in the five mazes, in the six kinds of houses, on the streets and on the lawns of every map.\nexport const STEPS = {maze: [");
	for (int T = 0; T < TTStory::TierCount; ++T) std::fprintf(F, "%s%s", T ? ", " : "", Q(TTSteps::InMaze(T)).c_str());
	std::fprintf(F, "], house: [");
	for (int K = 0; K < TTHouse::Kinds; ++K) std::fprintf(F, "%s%s", K ? ", " : "", Q(TTSteps::InHouse(static_cast<TTHouse::Kind>(K))).c_str());
	for (const bool bGrass : {false, true})
	{
		std::fprintf(F, "], %s: [", bGrass ? "lawn" : "street");
		for (int K = 0; K < TTMap::Count; ++K) std::fprintf(F, "%s%s", K ? ", " : "", Q(TTSteps::Outside(TTMap::At(K), bGrass)).c_str());
	}
	std::fprintf(F, "], soft: [");
	bool bSoft = false;
	for (const char* Step : {"S_Grass", "S_Snow", "S_Sand", "S_Step", "S_Steel", "S_Tile", "S_Wood", "S_Rubble", "S_Wet"}) if (!TTSteps::IsHard(Step)) { std::fprintf(F, "%s%s", bSoft ? ", " : "", Q(Step).c_str()); bSoft = true; }
	std::fprintf(F, "], rubble: %s,\n", N(TTSteps::RubbleReach / 100.0).c_str());
	std::fprintf(F, "  tread: {");
	for (int K = 0; K < 3; ++K)
	{
		const TTSteps::Tread T = TTSteps::TreadOf(K == 0, K == 1);
		std::fprintf(F, "%s%s: {step: %s, stride: %s, loud: %s}", K ? ", " : "", K == 0 ? "machine" : K == 1 ? "zombie" : "person", T.Step ? Q(T.Step).c_str() : "null", N(T.Stride / 100.0).c_str(), N(T.Loud).c_str());
	}
	std::fprintf(F, "}, ears: %s, earsUp: %s, throughFloor: %s, gap: %s, rush: %s};\n", N(TTSteps::Ears / 100.0).c_str(), N(TTSteps::EarsUp / 100.0).c_str(), N(TTSteps::ThroughFloor).c_str(), N(TTSteps::Gap).c_str(), N(TTSteps::Rush / 100.0).c_str());
	// The mode BATTLE ROYALE
	auto Each = [](auto Of) { std::string Out; for (int Crowd : TTRoyale::Crowds) Out += (Out.empty() ? "" : ", ") + Of(Crowd); return Out; };
	std::fprintf(F, "// The mode BATTLE ROYALE (TTRoyaleLogic.h): centimetres and seconds. kinds has the same places as ROBBERS, dead are the zombies, characters the people of the largest crowd, supplies come in this order, loot goes by kind.\nexport const ROYALE = {among: %s, crowds: [%s], longer: [%s], corners: %d, beat: %s, first: %s, body: %s, scope: %s, bodies: [%s], zombies: [%s], people: [%s], stroll: %s, ears: %s, blade: %s,\n  stages: [",
		N(TTRoyale::Among).c_str(), Each([](int Crowd) { return std::to_string(Crowd); }).c_str(), Each([](int Crowd) { return N(TTRoyale::TimeScale(Crowd)); }).c_str(), TTRoyale::Corners, N(TTRoyale::Beat).c_str(), N(TTRoyale::FirstRadius).c_str(), N(TTRoyale::BodyRange).c_str(), N(TTRoyale::ScopeRange).c_str(), Each([](int Crowd) { return std::to_string(TTRoyale::BodiesFor(Crowd)); }).c_str(), Each([](int Crowd) { return std::to_string(TTRoyale::ZombiesFor(Crowd)); }).c_str(), Each([](int Crowd) { return std::to_string(TTRoyale::PeopleFor(Crowd)); }).c_str(), N(TTRoyale::ZombieStroll).c_str(), N(TTRoyale::ZombieEars).c_str(),
		N(TTWeapons::Spec(TTWeapons::Weapon::Knife).Range).c_str());
	for (int K = 0; K < TTRoyale::Stages; ++K)
	{
		const TTRoyale::Stage& S = TTRoyale::StageFor(K);
		std::fprintf(F, "%s{wait: %s, close: %s, radius: %s, hurt: %s}", K ? ", " : "", N(S.Wait).c_str(), N(S.Close).c_str(), N(S.Radius).c_str(), N(S.Hurt).c_str());
	}
	for (const bool bZombie : {false, true}) for (int R = 0; R < (int)TTWeapons::RobberType::Count; ++R)
	{
		TTRoyale::Rival One;
		One.bZombie = bZombie;
		One.Type = (TTWeapons::RobberType)R;
		const TTWeapons::RobberSpec& S = TTRoyale::SpecOf(One);
		if (R == 0) std::fprintf(F, bZombie ? "],\n  dead: [" : "],\n  kinds: [");
		std::fprintf(F, "%s{gun: %d, health: %s, run: %s, sight: %s, range: %s, accuracy: %s, reaction: %s, damage: %s}", R ? ",\n    " : "", (int)S.Gun, N(S.Health).c_str(),
			N(S.RunSpeed).c_str(), N(S.SightRange).c_str(), N(S.FireRange).c_str(), N(S.Accuracy).c_str(), N(S.ReactionSeconds).c_str(), N(S.DamageScale).c_str());
	}
	const auto Item = [&F](const TTRoyale::Supply& S, bool bFirst) { std::fprintf(F, "%s{kind: %s, weapon: %d, amount: %d}", bFirst ? "" : ", ", S.bHealth ? "\"health\"" : "\"ammo\"", (int)S.Gun, S.Amount); };
	std::fprintf(F, "],\n  supplies: [");
	for (int K = 0; K < 15; ++K) Item(TTRoyale::KindFor(K), K == 0);
	std::fprintf(F, "],\n  loot: [");
	for (int R = 0; R < (int)TTWeapons::RobberType::Count; ++R) Item(TTRoyale::LootOf((TTWeapons::RobberType)R), R == 0);
	std::fprintf(F, "],\n  characters: [");
	for (int W = 0; W < TTRoyale::Characters; ++W)
	{
		const TTRoyale::Character& C = TTRoyale::CharacterFor(W);
		std::fprintf(F, "%s{title: %s, type: %d, look: %s}", W ? ",\n    " : "", Q(C.Title).c_str(), (int)C.Type, Clothes(C.Look).c_str());
	}
	std::fprintf(F, "],\n  torch: %s, about: [", TTRoyale::bTorchBurns ? "true" : "false");
	for (int L = 0; L < LevelCount; L += StepsPerTier)
	{
		const std::string All = TTRoyale::AboutLevel(L, TTRoyale::SmallCrowd), Words = " " + HealthWords(LevelFor(L).Own, LevelFor(L).Health);
		std::fprintf(F, "%s\"%s\"", L ? ", " : "", All.substr(All.find(". ") + 2, All.size() - Words.size() - All.find(". ") - 2).c_str());
	}
	std::fprintf(F, "]};\n// What Wick says there: [moment][turn]\nexport const ROYALE_LINES = {\n");
	const char* RoyaleMoments[(int)TTRoyale::Moment::Count] = {"open", "ring", "ten", "last", "won", "out"};
	for (int M = 0; M < (int)TTRoyale::Moment::Count; ++M)
	{
		std::fprintf(F, "  %s: [", RoyaleMoments[M]);
		for (int T = 0; T < TTRoyale::TurnsOf((TTRoyale::Moment)M); ++T)
		{
			std::fprintf(F, "%s[", T ? ", " : "");
			bool bFirst = true;
			for (const Line& X : TTRoyale::LinesFor((TTRoyale::Moment)M, T))
			{
				std::fprintf(F, "%s[%s, %s, %s]", bFirst ? "" : ", ", Q(X.Speaker).c_str(), Q(X.Text).c_str(), Q(X.Id).c_str());
				bFirst = false;
			}
			std::fprintf(F, "]");
		}
		std::fprintf(F, "],\n");
	}
	std::fprintf(F, "};\n");
	std::fprintf(F, "// Sharing a result (TTShareLogic.h)\nexport const SHARE = {page: %s, sites: [", Q(TTShare::Page).c_str());
	for (const TTShare::Site& S : TTShare::Sites) std::fprintf(F, "%s{name: %s, address: %s, text: %s, link: %s}", &S == TTShare::Sites ? "" : ", ", Q(S.Name).c_str(), Q(S.Address).c_str(), Q(S.TextKey ? S.TextKey : "").c_str(), Q(S.LinkKey).c_str());
	std::fprintf(F, "]};\n");
	auto Hand = [&](const char* Name, const TTPhoto::Arm& A)
	{
		std::fprintf(F, "%s: ", Name);
		if (!TTPhoto::IsUsed(A)) { std::fprintf(F, "null"); return; }
		std::fprintf(F, "[%s, %s, %s, %s, %s, %s, %s]", N(A.Ahead).c_str(), N(A.Out).c_str(), N(A.Up).c_str(), N(A.ElbowAhead).c_str(), N(A.ElbowOut).c_str(), N(A.ElbowUp).c_str(), N(A.Twist).c_str());
	};
	std::fprintf(F, "// Photos (TTPhotoLogic.h). A hand: ahead, outwards, up from its shoulder, the same for the elbow, metres; the turn of the lower arm, degrees\nexport const PHOTO = {turns: %d, views: [", TTPhoto::Turns);
	for (int K = 0; K < TTPhoto::ViewCount; ++K) std::fprintf(F, "%s%s", K ? ", " : "", Q(TTPhoto::ViewNames[K]).c_str());
	std::fprintf(F, "], ");
	Hand("camera", TTPhoto::HoldsCamera);
	std::fprintf(F, ", ");
	Hand("lift", TTPhoto::LiftsTorch);
	std::fprintf(F, ", poses: [\n");
	for (int K = 0; K < TTPhoto::PoseCount; ++K)
	{
		const TTPhoto::Pose& P = TTPhoto::Poses[K];
		std::fprintf(F, "  {name: %s, ", Q(P.Name).c_str());
		Hand("left", P.Left);
		std::fprintf(F, ", ");
		Hand("right", P.Right);
		std::fprintf(F, ", tilt: %s, turn: %s, torch: %d, weapon: %d}%s\n", N(P.Tilt).c_str(), N(P.Turn).c_str(), P.bTorch, P.bWeapon, K + 1 < TTPhoto::PoseCount ? "," : "");
	}
	std::fprintf(F, "]};\n");
	std::fprintf(F, "// The side quest (TTQuestLogic.h): seconds and metres\nexport const HEIST = {first: %s, firstMore: %s, gap: %s, gapMore: %s, soon: %s, soonMore: %s, chance: %d, offer: %s, limit: %s, near: %s, far: %s, fight: %s, excuse: %s, accuracy: %s, weight: %s, officers: %d};\n", N(TTQuest::FirstWait).c_str(), N(TTQuest::FirstMore).c_str(), N(TTQuest::Gap).c_str(), N(TTQuest::GapMore).c_str(), N(TTQuest::SoonWait).c_str(), N(TTQuest::SoonMore).c_str(), TTQuest::SoonChance,
		N(TTQuest::OfferSeconds).c_str(), N(TTQuest::LimitSeconds).c_str(), N(TTQuest::Nearest / 100).c_str(), N(TTQuest::Farthest / 100).c_str(), N(TTQuest::FightRange / 100).c_str(), N(TTQuest::ExcuseRange / 100).c_str(), N(TTQuest::OfficerAccuracy).c_str(), N(TTQuest::PlayerWeight).c_str(), TTQuest::Officers);
	std::fprintf(F, "// The side jobs (TTErrandLogic.h): seconds, metres and shares\nexport const ERRAND = {ask: %s, askReach: %s, hand: %s, high: %d, photo: %s, signal: %s, bars: %d, disguise: %s, penalty: %s, unmask: %s, still: %s, score: %s,\n  jobs: [\n",
		N(TTErrand::AskSeconds).c_str(), N(TTErrand::AskReach / 100).c_str(), N(TTErrand::HandReach / 100).c_str(), TTErrand::HighFloor, N(TTErrand::PhotoSeconds).c_str(), N(TTErrand::SignalSeconds).c_str(), TTErrand::SignalBars,
		N(TTErrand::DisguiseSeconds).c_str(), N(TTErrand::WrongSeconds).c_str(), N(TTErrand::UnmaskSeconds).c_str(), N(TTErrand::StillSeconds).c_str(), N(TTErrand::ScoreSeconds).c_str());
	for (int K = 0; K < TTErrand::Kinds; ++K)
	{
		const TTErrand::Words& W = TTErrand::WordsOf((TTErrand::Kind)K);
		std::fprintf(F, "    {voice: %s, name: %s, question: %s, role: %d, woman: %s, pay: %d,\n      ask: %s,\n      ty: %s, no: %s},\n", Q(W.Voice).c_str(), Q(W.Name).c_str(), Q(W.Question).c_str(), (int)W.Giver, W.bWoman ? "true" : "false", W.Pay,
			Q(W.Ask).c_str(), Q(W.Ty).c_str(), Q(W.No).c_str());
	}
	std::fprintf(F, "  ],\n  clues: [");
	const auto Clue = [&](const TTErrand::Clue& C, bool bFirst) { std::fprintf(F, "%s{text: %s, short: %s, color: %s, shape: %s}", bFirst ? "" : ", ", Q(C.Text).c_str(), Q(C.Short).c_str(), Colour(C.Color).c_str(), Q(C.Shape).c_str()); };
	std::fprintf(F, "[");
	for (int K = 0; K < TTErrand::Tops; ++K) Clue(TTErrand::TopClue(K), !K);
	std::fprintf(F, "],\n    [");
	for (int K = 0; K < TTErrand::Hats; ++K) Clue(TTErrand::HatClue(K), !K);
	std::fprintf(F, "],\n    [");
	for (int K = 0; K < TTErrand::Extras; ++K) Clue(TTErrand::ExtraClue(K), !K);
	std::fprintf(F, "]],\n  wrong: [%s, %s], found: %s, handed: %s};\n", Q(TTErrand::WrongText(false)).c_str(), Q(TTErrand::WrongText(true)).c_str(), Q(TTErrand::FoundText).c_str(), Q(TTErrand::HandedText).c_str());
	std::fclose(F);

	if (!WriteMaps(Argv[5])) return 1;
	std::string MapNumbers;
	for (int K = 0; K < TTMap::Count; ++K) MapNumbers += (K ? ", " : "") + std::to_string(MapNumber(K));

	F = std::fopen(Argv[2], "wb");
	if (!F) return 1;
	std::fprintf(F, "[\n");
	for (int L = 0; L < LevelCount; ++L)
		for (int K = 0; K < 4; ++K)
		{
			const uint32_t Seed = 12345u * (uint32_t)(K + 1) + 2654435761u * (uint32_t)L;
			const int Vault = 1 + (L * 4 + K) % 11;
			const TTMaze::Maze M = MazeFor(Seed, L);
			const Job& J = JobFor(Vault);
			const std::vector<TTWeapons::RobberType> Types = Crew(Vault, L);
			const std::vector<TTMaze::Cell> Spots = TTMaze::PlaceRobbers(M, (int)Types.size(), Seed), Supplies = TTMaze::PlaceSupplies(M, SuppliesFor(L)), Tokens = PlaceTokens(M, J.Keys + J.Pieces);
			Hash Walls, Crews, Things, Hordes;
			for (TTWeapons::RobberType T : TTZombie::Horde(Vault, L)) Hordes.Add((uint32_t)T);
			for (const TTStory::Line& X : TTZombie::LinesFor(true, TTStory::Moment::VaultOpen, Vault + K * 7, false, 0)) for (const char* C = X.Id; *C; ++C) Hordes.Add((uint32_t)(unsigned char)*C);
			for (uint8_t O : M.Open) Walls.Add(O);
			for (const TTMaze::Cell& C : Spots) Crews.Add(C);
			for (TTWeapons::RobberType T : Types) Crews.Add((uint32_t)T);
			for (const TTMaze::Cell& C : Supplies) Things.Add(C);
			for (const TTMaze::Cell& C : Tokens) Things.Add(C);
			std::vector<TTMaze::Cell> Stops = Tokens;
			if (J.Pieces > 0) Stops.push_back(M.Box);
			const int Steps = TourSteps(M, Stops, &M.Box);
			const double Par = ParSeconds(Steps, (int)Spots.size(), L, J.Keys + J.Pieces);
			const Difficulty D = ForVault(Vault, L);
			const double Seconds = Par * (0.5 + 0.4 * K);
			const TTMind::Hand H = TTMind::HandFor(L, K % 2 == 1);
			const TTLogic::Vec2 Moves(120.0 * K, 300.0 - 90.0 * K), Read = TTMind::ReadOn(H, TTLogic::Vec2(50.0 * K, -80.0), Moves, 0.1 + 0.2 * K), Off = TTMind::Beside(H, Read, Moves);
			const TTWeapons::WeaponSpec& W = TTWeapons::Spec((TTWeapons::Weapon)(K % 4));
			const int Burst = TTMind::BurstFor(H, W, 0.25 * K);
			std::fprintf(F, "%s{\"seed\": %u, \"level\": %d, \"vault\": %d, \"walls\": %u, \"box\": [%d, %d], \"crew\": %u, \"horde\": %u, \"things\": %u, \"steps\": %d, \"par\": %s, \"gate\": %s, \"alarm\": %s, "
				"\"accuracy\": %s, \"reaction\": %s, \"damage\": %s, \"rank\": %d, \"score\": %d, \"hit\": %s, \"hand\": [%s, %s, %s, %d, %s, %s]}", L + K ? ",\n" : "", Seed, L, Vault, Walls.H, M.Box.I, M.Box.J, Crews.H, Hordes.H, Things.H, Steps,
				N(Par).c_str(), N(GateSeconds(Steps / 2, L)).c_str(), N(CoinAlarm(J, L)).c_str(), N(D.Accuracy).c_str(), N(D.Reaction).c_str(), N(D.Damage).c_str(), (int)RankFor(Seconds, Par, K % 3), ScoreFor(Vault, Seconds, Par, K, K % 3, L),
				N(TTWeapons::HitChance((TTWeapons::RobberType)(K % 4), 300.0 * (K + 1))).c_str(),
				N(TTMind::WanderFor(H, 0.3 + 0.1 * K, 0.4 * K, K, 90.0 * K)).c_str(), N(Read.X / 100).c_str(), N(Off.Y / 100).c_str(), Burst, N(TTMind::NextRound(W, D.Cadence, Burst, 0, 0.8 + 0.1 * K)).c_str(), N(TTMind::NextRound(W, D.Cadence, Burst, 1, 1.0)).c_str());
		}
	std::fprintf(F, "\n]\n");
	std::fclose(F);

	namespace City = TTLogic;
	Hash Lanes, Ways, Signals, Blocks, Roads, Numbers, Crimes;
	for (int I = 0; I < City::GridLines; ++I)
		for (int J = 0; J < City::GridLines; ++J)
		{
			const City::Node N(I, J);
			Lanes.Add(City::NodePos(N));
			for (int D = 0; D < 4; ++D)
			{
				const City::Node B = City::Step(N, D);
				if (!City::IsValid(B)) continue;
				Lanes.Add(City::LanePoint(N, B, 0.3, City::ParkOffset));
				Lanes.Add(City::EntryPoint(N, B));
				Lanes.Add(City::ExitPoint(N, D));
				for (int X : City::ValidExits(B, D)) Lanes.Add((uint32_t)X);
				for (int T = 0; T < 40; ++T) Signals.Add((uint32_t)City::SignalFor(N, D, T * 0.7));
			}
			for (const City::Vec2& W : City::RouteWaypoints(N, City::Node((I * 5 + J) % City::GridLines, (J * 7 + 3) % City::GridLines))) Ways.Add(W);
		}
	for (int I = 0; I < City::Blocks; ++I)
		for (int J = 0; J < City::Blocks; ++J)
		{
			for (const City::Vec2& P : City::BlockLoop(I, J)) Blocks.Add(P);
			Numbers.Add(City::Hash(I, J, 77));
			Numbers.Add(City::Hash(I * 2 + 1, J * 2, 1337));
		}
	for (int X = -260; X <= 260; X += 7)
		for (int Y = -260; Y <= 260; Y += 3) Roads.Add(City::IsOnRoad(City::Vec2(X * 100.0, Y * 100.0)) ? 1u : 0u);
	for (int Level = 0; Level <= City::MaxWanted; ++Level)
	{
		for (int C = 0; C < 7; ++C)
			for (int W = 0; W < 2; ++W) Crimes.Add((uint32_t)City::ApplyCrime(Level, (City::Crime)C, W == 1));
		Crimes.Add((uint32_t)City::EvadeSeconds(Level));
		Crimes.Add((uint32_t)City::QuotaFor(Level).Officers);
		Crimes.Add((uint32_t)City::QuotaFor(Level).Cars);
	}
	Hash Spread, Heists, Heroes, Shares, Photos;
	for (int K = 0; K < 128; ++K)
		for (int L = 0; L < 25; L += 6)
		{
			TTPhoto::Moment M;
			M.Vault = K + 1; M.Level = L; M.Rank = K % 5; M.Points = K * 777; M.Alive = K; M.Crowd = 500;
			M.bInMaze = K & 1; M.bCoin = K & 2; M.bZombies = K & 4; M.bExplorer = K & 8; M.bSecured = K & 16; M.bRoyale = K & 32; M.bWon = K & 64;
			for (const char C : TTPhoto::Title(M) + "|" + TTPhoto::Under(M) + "|" + TTPhoto::Words(M) + "|" + TTPhoto::Date(2026, K % 12 + 1, K % 28 + 1, K % 24, K % 60)) Photos.Add((uint32_t)(unsigned char)C);
		}
	for (int P = 0; P < TTPhoto::PoseCount; ++P)
		for (int V = 0; V < TTPhoto::ViewCount; ++V)
			for (int K = 0; K < 4; ++K)
				for (int Step = -1; Step < 2; ++Step) Photos.Add((uint32_t)TTPhoto::NextPose(P, Step, V, K & 1, K & 2));
	for (int L = 0; L < 25; ++L)
		for (const TTShare::Site& S : TTShare::Sites)
			for (const char C : TTShare::Link(S, TTShare::Text(L + 1, L, 37.6 * L, (TTStory::Rank)(L % 5), L * 777))) Shares.Add((uint32_t)(unsigned char)C);
	for (int M = 0; M < (int)TTStory::Moment::Count; ++M)
		for (int V = 1; V <= TTStory::Chapters + 1; ++V)
			for (int T = 0; T < TTStory::Turns; ++T)
				for (const TTStory::Line& L : TTStory::Lines((TTStory::Moment)M, V, false, T))
					for (int K = 0; K < 4; ++K)
					{
						const TTHero::Spoken S = TTHero::Say(L, K & 1 ? "Zoe" : "Ember", K > 1);
						for (const char C : S.Id + "|" + S.Speaker + "|" + S.Text) Heroes.Add((uint32_t)(unsigned char)C);
					}
	std::vector<int> Counts(City::Blocks * City::Blocks, 0);
	for (uint32_t K = 0; K < 150; ++K)
	{
		const int Area = City::EmptiestArea(Counts, K * 7919u);
		++Counts[Area];
		if (K % 5 == 0) Counts[K % 64] += 2;
		Spread.Add((uint32_t)Area);
		Spread.Add((uint32_t)(City::CrowdedArea(Counts, 3) + 1));
	}
	for (int I = 0; I < City::Blocks; ++I)
		for (int J = 0; J < City::Blocks; ++J) Spread.Add((uint32_t)City::QuarterOf(I, J));
	for (int V = 0; V < 9; ++V)
		for (uint32_t K = 0; K < 40; ++K)
			for (TTWeapons::RobberType T : TTQuest::CrewFor(V, K * 2654435761u)) Heists.Add((uint32_t)T);
	for (uint32_t K = 0; K < 60; ++K)
	{
		TTQuest::Heist H;
		H.Shuffle(K * 2654435761u);
		Heists.Add((uint32_t)(H.Left * 1000.0 + 0.5));
		H.VaultSecured();
		Heists.Add((uint32_t)(H.Left * 1000.0 + 0.5));
		Heists.Add((uint32_t)H.bBetween);
		H.Update(100.0, true, 0);
		H.Answer(false);
		Heists.Add((uint32_t)(H.Left * 1000.0 + 0.5));
	}
	for (int X = -240; X <= 240; X += 31)
		for (int Y = -240; Y <= 240; Y += 37)
		{
			TTQuest::Spot S;
			if (!TTQuest::FindSpot(City::Vec2(X * 100.0, Y * 100.0), (uint32_t)(X * 13 + Y * 7 + 9000), S)) continue;
			Heists.Add(S.At);
			Heists.Add(S.Along * 100.0);
		}
	Hash Hangs;
	for (int I = 0; I < 16; ++I)
		for (int J = 0; J < 16; ++J)
		{
			const uint32_t House = City::Hash(I, J, 1337);
			for (int Side = 0; Side < 2; ++Side)
				for (int Bay = 0; Bay < 4; ++Bay)
					for (int At : {TTStreet::ShopAt(House, Side, Bay), TTStreet::PosterAt(House, Side, Bay), TTStreet::StopPoster(House, Side)}) Hangs.Add((uint32_t)At);
			for (int Floors : {3, 9, 10}) Hangs.Add((uint32_t)TTStreet::BoardAt(House, Floors));
			Hangs.Add((uint32_t)TTStreet::BoardSide(House));
		}
	Hash Houses, Trims;
	for (int I = 0; I < 16; ++I)
		for (int J = 0; J < 16; ++J)
		{
			TTHouse::House H;
			H.At = City::Vec2(I * 1900.0 - 9000.0, J * 1900.0);
			H.SizeX = 1560.0 + I * 16.0;
			H.SizeY = 1800.0 - J * 16.0;
			H.SignX = I % 2 ? 1 : -1;
			H.SignY = J % 2 ? 1 : -1;
			H.Pick = City::Hash(I, J, 1337);
			H.Floors = 2 + (I * J) % 30;
			H.bHospital = I == 3 && J == 5;
			H.bStation = I == 5 && J == 3;
			H.Style = (I + J) % 4;
			H.bBase = (I * 5 + J * 3) % 7 < 2;
			for (int Level : {0, 1, TTHouse::LowFloors(H.Floors), H.Floors - 1}) for (int Side = 0; Side < 2; ++Side) for (int K = 0; K < 40; ++K)
				Houses.Add((uint32_t)(TTHouse::PaneAt(H, Level, Side, (K - 20) * 47.0, K * 97 % 340) + 1));
			for (const TTTrim::Ornament& O : TTTrim::TrimsOf(H))
			{
				for (int V : {(int)O.What, O.Side, O.Sign > 0 ? 1 : 0, O.Level, O.Paint, TTTrim::Falls(O, O.Level, O.Along - 60.0, O.Along + 60.0, 113.0, 227.0) ? 1 : 0}) Trims.Add((uint32_t)V);
				Trims.Add(City::Vec2(O.Along, O.Up));
				Trims.Add(City::Vec2(O.Wide, O.High));
			}
			for (const bool bMars : {false, true}) { const TTTrim::Paint P = TTTrim::HullOf(H, bMars); Trims.Add(City::Vec2(P.R * 1000.0, P.G * 1000.0)); Trims.Add(City::Vec2(P.B * 1000.0, TTTrim::AccentOf(H))); }
			for (int Level = 0; Level < std::min(9, H.Floors); ++Level)
				for (const TTTrim::Accent& A : TTTrim::AccentsOf(H, Level, TTHouse::Furniture(H, Level)))
				{
					Trims.Add((uint32_t)A.What);
					Trims.Add((uint32_t)A.Turn);
					Trims.Add(A.At);
					Trims.Add(City::Vec2(A.Wide * 100.0, A.Deep * 100.0));
					Trims.Add(City::Vec2(A.Up, A.High * 100.0));
				}
			TTHouse::Room R(H);
			for (const TTHouse::Piece& P : R.Inside) { Houses.Add((uint32_t)P.What); Houses.Add((uint32_t)P.Turn); Houses.Add(P.At); }
			for (const TTHouse::Box& B : TTHouse::Walls(H, 18.0, TTHouse::Wall, TTHouse::Ceiling)) { Houses.Add(City::Vec2(B.X0, B.Y0)); Houses.Add(City::Vec2(B.X1, B.Y1)); Houses.Add((uint32_t)B.Z1); }
			for (int S = 0; S < (int)R.Lie.size(); ++S)
			{
				Houses.Add(R.Lie[S]);
				for (int Round = 0; Round < 2; ++Round)
					for (int Way = 0; Way < 3; ++Way)
					{
						const TTHouse::Loot L = TTHouse::LootAt(H, S, Round, Way > 0, Way > 1, Round * 25);
						Houses.Add((uint32_t)L.What);
						Houses.Add((uint32_t)L.Amount);
						Houses.Add(L.What == TTHouse::Find::Rounds ? (uint32_t)L.Gun : 0u);
						Houses.Add((uint32_t)L.Which);
					}
				// The first steps from the street and back.
				const City::Vec2 From = H.At + City::Vec2(H.SignX * (H.SizeX * 0.5 + 300.0), (S - 1) * H.SizeY * 0.6);
				Houses.Add(R.Next(From, R.Lie[S]));
				Houses.Add(R.Next(R.Lie[S], From));
				Houses.Add(R.Next(R.Open[S % R.Open.size()].Inside(), R.Lie[S]));
			}
			// Every floor above: stairs, furniture, places and what lies there, floors and ceilings, the front.
			TTHouse::Home Home(H);
			const auto Boxes = [&](const std::vector<TTHouse::Box>& All)
			{
				for (const TTHouse::Box& B : All) { Houses.Add(City::Vec2(B.X0, B.Y0)); Houses.Add(City::Vec2(B.X1, B.Y1)); Houses.Add((uint32_t)B.Z0); Houses.Add((uint32_t)B.Z1); }
			};
			for (int Level = 1; Level <= H.Floors; ++Level)
			{
				const std::vector<TTHouse::Piece> Inside = TTHouse::Furniture(H, Level);
				for (const TTHouse::Piece& P : Inside) { Houses.Add((uint32_t)P.What); Houses.Add((uint32_t)P.Turn); Houses.Add(P.At); }
				Houses.Add((uint32_t)TTHouse::LookOf(H, Level));
				Boxes(TTHouse::StairsOf(H, Level - 1).Rails());
				Boxes(TTHouse::Slabs(H, Level, 18.0));
				const std::vector<City::Vec2> Lie = TTHouse::SpotsOf(H, Inside, Level);
				for (int S = 0; S < (int)Lie.size(); ++S)
				{
					Houses.Add(Lie[S]);
					const TTHouse::Loot L = TTHouse::LootAt(H, TTHouse::FirstSpot(Level) + S, I, J % 4 > 0, J % 4 > 2, J * 5);
					Houses.Add((uint32_t)L.What);
					Houses.Add((uint32_t)L.Amount);
					Houses.Add((uint32_t)L.Which);
				}
			}
			const int Low = TTHouse::LowFloors(H.Floors);
			Boxes(TTHouse::Slabs(H, Low, 18.0, true));
			Boxes(TTHouse::Hut(H));
			Boxes(TTHouse::Rim(TTHouse::PartOf(H, H.Floors)));
			Boxes(TTHouse::Shell(H, 18.0));
			if (Low < H.Floors) Boxes(TTHouse::Shell(H, 18.0, true));
			// Through the windows, out of them and down.
			for (int A = 0; A < 96; ++A)
			{
				const int Level = A < 16 ? 0 : A * 7 % (H.Floors + 1), Side = A % 2, Sign = A / 2 % 2 ? 1 : -1;
				const TTHouse::House Part = TTHouse::PartOf(H, Level);
				const double Far = (Side ? Part.SizeY : Part.SizeX) * 0.5 + (A < 16 || Level == Low ? 90.0 - A * 37 % 220 : -40.0 - A * 23 % 130), Along = ((A * 13 % 41) / 41.0 - 0.5) * (Side ? Part.SizeX : Part.SizeY);
				const City::Vec2 P = H.At + (Side ? City::Vec2(Along, Sign * Far) : City::Vec2(Sign * Far, Along)), D(std::cos(A * 0.4), std::sin(A * 0.4));
				const City::Vec2 To = City::Vec2(Side ? D.X * 0.3 : Sign, Side ? Sign : D.Y * 0.3).Normal() * (Far > (Side ? Part.SizeY : Part.SizeX) * 0.5 ? -1.0 : 1.0);
				const TTHouse::Leap L = Home.LeapAt(P, Level * 340.0 + A % 3 * 20.0, To);
				Houses.Add((uint32_t)(L.bGo ? 1 + L.Pane + 100 * L.Side + 1000 * (L.Sign > 0) + 10000 * L.bOut : 0));
				if (L.bGo) { Houses.Add(L.At(A / 96.0)); Houses.Add((uint32_t)std::floor(L.Up(A / 96.0) + 0.5)); }
				City::Vec2 Eye;
				double Up = 0.0;
				const bool bLeans = Home.LeanAt(P, Level * 340.0, To, Eye, Up);
				Houses.Add(bLeans ? 1u : 0u);
				if (bLeans) { Houses.Add(Eye); Houses.Add((uint32_t)std::floor(Up + 0.5)); }
				Houses.Add((uint32_t)std::floor(TTHouse::FallShare(A * 25.0) * 1000.0 + 0.5));
			}
			// Windows to jump through, the shorter way through one, and what a monster does in the house.
			for (int Level = 0; Level < std::min(H.Floors, 7); ++Level) for (const TTHouse::Home::Window& W : Home.WindowsOn(Level))
			{
				Houses.Add((uint32_t)(W.Pane + 100 * W.Side + 1000 * (W.Sign > 0) + 10000 * W.bOut + 20000 * W.bIn));
				Houses.Add(W.In);
				Houses.Add(W.Out);
			}
			for (int A = 0; A < 24; ++A)
			{
				const City::Vec2 In = H.At + City::Vec2((A % 5 - 2) * H.SizeX * 0.18, (A % 7 - 3) * H.SizeY * 0.12), Out = H.At + City::Vec2(std::cos(A * 0.7) * 2600.0, std::sin(A * 0.7) * 2600.0);
				const TTHouse::Home::Window* W = A % 2 ? Home.Shortcut(In, A % 4 * 340.0, Out, 0.0, 2) : Home.Shortcut(Out, 0.0, In, A % 4 * 340.0, 2);
				Houses.Add(W ? (uint32_t)(1 + W->Pane + 100 * W->Side + 1000 * (W->Sign > 0)) : 0u);
			}
			for (uint32_t Seed = 0; Seed < 4; ++Seed) for (const TTMind::Stop& S : TTMind::RoundsIn(Home, Seed * 77u + I, (int)Seed * J % (H.Floors + 1), 1 + (int)Seed, H.Floors - (int)Seed % 2))
			{
				Houses.Add((uint32_t)S.Level);
				Houses.Add(S.At);
				Houses.Add((uint32_t)(S.Pane + 1));
			}
			const TTHouse::Post Post = TTHouse::KeeperAt(H);
			Houses.Add(Post.At);
			Houses.Add(Post.Front);
			// The ways between the first two floors, and between any two.
			for (int A = 0; A < 32; ++A)
			{
				auto Place = [&](int K) { return H.At + City::Vec2((K % 5 - 2) * H.SizeX * 0.23, (K / 5 - 2) * H.SizeY * 0.23); };
				const City::Vec2 From = Place(A % 25), To = Place((A * 7 + I) % 25);
				const int Here = A < 25 ? A % 2 : (A * 5 + J) % (H.Floors + 1), There = A < 25 ? (A / 2) % 2 : (A * 11 + I) % (H.Floors + 1);
				const double Z = Here * 340.0, ToZ = There * 340.0 + (A % 3 == 2 ? 150.0 : 0.0);
				Houses.Add(Home.Next(From, Z, To, ToZ));
				Houses.Add((uint32_t)std::floor(Home.Floor(From, Z) + 0.5));
			}
		}
	// The ways between four houses that stand close together.
	for (int I = 0; I < 12; ++I)
	{
		std::vector<TTHouse::House> Four(4);
		for (int K = 0; K < 4; ++K)
		{
			Four[K].At = City::Vec2((K % 2) * (1900.0 + I * 7.0) - 3000.0, (K / 2) * (1890.0 - I * 5.0) + 1000.0);
			Four[K].SizeX = 1700.0 - (K * 37 + I * 11) % 90;
			Four[K].SizeY = 1720.0 - (K * 53 + I * 17) % 110;
			Four[K].SignX = K % 2 ? 1 : -1;
			Four[K].SignY = K / 2 ? 1 : -1;
			Four[K].Pick = City::Hash(I, K, 1337);
			Four[K].Floors = 4;
		}
		const TTHouse::Yard Yard(Four);
		TTHouse::Room Room(Four[I % 4]);
		for (int A = 0; A < 24; ++A)
			for (int B = 0; B < 24; ++B)
			{
				const City::Vec2 From(-4150.0 + A * 180.0, -100.0 + (A * 7 % 24) * 173.0), To(-4150.0 + (B * 5 % 24) * 180.0, -100.0 + B * 173.0);
				const TTHouse::Yard::Path Path = Yard.Way(From, To);
				Houses.Add(Path.Next);
				Houses.Add((uint32_t)std::floor(std::min(Path.Far, 1e6) + 0.5));
				Houses.Add(Room.Next(From, Room.Lie[B % Room.Lie.size()], &Yard));
			}
	}
	// Shops, roles and places of the people with a task.
	Hash Folk;
	const auto Words = [&Folk](const char* T) { for (; *T; ++T) Folk.Add((uint32_t)(unsigned char)*T); Folk.Add(0u); };
	for (int K = 0; K < TTHouse::Kinds; ++K)
		for (int Shop = 0; Shop < 202; Shop += 3)
			for (int Way = 0; Way < 6; ++Way)
				for (const TTFolk::Offer& O : TTFolk::OffersOf((TTHouse::Kind)K, Shop, Way % 2 > 0, Way, (unsigned)(Way * 40503 + Shop * 7919) & ((1u << TTWardrobe::ItemCount) - 1u)))
				{
					for (int V : {(int)O.What, O.Which, O.Price, O.Amount}) Folk.Add((uint32_t)V);
					Words(O.Name);
					Words(O.About);
				}
	for (int W = 0; W <= (int)TTFolk::Ware::Upgrade; ++W)
		for (int V = 0; V < 8; ++V) Words(TTFolk::Useless((TTFolk::Ware)W, V & 1 ? 1.0 : 0.4, V & 2 ? 1.0 : 0.4, V & 4 ? 2 : 0));
	for (int V = -25; V < 60; ++V) Folk.Add((uint32_t)TTFolk::RoleOf(V));
	for (int K = 0; K < TTHouse::Kinds; ++K)
	{
		for (int Level = 0; Level < 12; ++Level) Folk.Add((uint32_t)TTFolk::Guests((TTHouse::Kind)K, Level));
		for (int V = -4; V < 9; ++V) Folk.Add((uint32_t)TTFolk::GuestOf((TTHouse::Kind)K, V));
	}
	for (int I = 0; I < TTLogic::Blocks; ++I)
		for (int J = 0; J < TTLogic::Blocks; ++J)
		{
			const TTHouse::Post At = TTFolk::BuskerAt(I, J);
			Folk.Add(At.At);
			Folk.Add(At.Front);
			Folk.Add((uint32_t)At.Turn);
		}
	for (int Level = 0; Level < LevelCount; ++Level) for (int Rank = 0; Rank < 5; ++Rank) Folk.Add((uint32_t)TTFolk::ForVault(Level, Rank));
	for (int V : {-60, -10, 5, 9990}) Folk.Add((uint32_t)TTFolk::Purse(40, V));
	for (int Upgrades = 0; Upgrades < 16; ++Upgrades)
		for (int K = 0; K < TTHouse::Kinds; ++K)
			for (const TTFolk::Offer& O : TTFolk::OffersOf((TTHouse::Kind)K, 4, K % 2 > 0, 0, 0u, Upgrades)) { Folk.Add((uint32_t)O.Price); Folk.Add((uint32_t)O.Amount); }
	for (int V = -2; V < 20; ++V) Folk.Add((uint32_t)TTFolk::CheckedUpgrades(V));
	for (int V = 0; V < 16; ++V) { Folk.Add((uint32_t)TTFolk::Upgraded(V, 0)); Folk.Add((uint32_t)TTFolk::Upgraded(V, 1)); Folk.Add((uint32_t)std::floor(TTFolk::BurnScale(V, TTStory::BurnSeconds) * 1e6)); }
	// The bag: how much there is, what happens to something new, what heals.
	Hash Bag;
	for (int W = 0; W <= (int)TTFolk::Ware::Upgrade; ++W) Bag.Add((uint32_t)(TTFolk::GoodOf((TTFolk::Ware)W) + 1));
	for (int V : {-1, 0, 5, 0x555555, 0x555556, 0x600000, 0x1000000, 0x123450}) Bag.Add((uint32_t)TTBag::Checked(V));
	for (int K = 0; K < TTBag::Goods; ++K)
	{
		const TTBag::Good G = (TTBag::Good)K;
		int All = 0x012012;
		for (int V = 0; V < 4; ++V)
		{
			Bag.Add((uint32_t)TTBag::IsOffered(G, V & 1, (V & 2) > 0));
			Bag.Add((uint32_t)TTBag::RoomFor(V & 1, (V & 2) > 0));
			Bag.Add((uint32_t)TTBag::Fits(All, G, 3));
			All = TTBag::With(All, G);
			Bag.Add((uint32_t)All);
		}
		for (int V = 0; V < 6; ++V) { All = TTBag::Without(All, G); Bag.Add((uint32_t)All); Bag.Add((uint32_t)TTBag::CountOf(All, G)); }
		for (double Missing : {0.0, 10.0, 24.9, 25.0, 70.0})
			for (double Torch : {0.2, 0.5, 0.8, 1.0})
				for (int V = 0; V < 4; ++V) Bag.Add((uint32_t)TTBag::WhatWith(G, Missing, 50.0, Torch, V & 1, (V & 2) > 0));
		for (int V = 0; V < 4; ++V) for (const char* T = TTBag::Useless(G, V & 1 ? 1.0 : 0.4, V & 2 ? 1.0 : 0.4); *T; ++T) Bag.Add((uint32_t)(unsigned char)*T);
	}
	for (int All : {0, 1, 0x10, 0x11, 0x32}) for (double Missing : {0.0, 5.0, 40.0, 41.0, 90.0}) Bag.Add((uint32_t)(TTBag::ToHeal(All, Missing) + 1));
	// The side jobs: who waits where, where things lie, what the three people know, and the order of the jobs.
	Hash Errands;
	const auto Real = [&Errands](double V) { Errands.Add((uint32_t)(int64_t)std::floor(V * 1000.0 + 0.5 + 1e-6)); };
	const auto At = [&Errands](const TTErrand::Place& P) { Errands.Add((uint32_t)P.House); Errands.Add((uint32_t)P.Level); Errands.Add(P.At); };
	std::vector<TTHouse::House> Town;
	for (int I = 0; I < 14; ++I)
		for (int J = 0; J < 14; ++J)
		{
			TTHouse::House H;
			H.At = City::Vec2(I * 3000.0 - 19500.0, J * 3000.0 - 19500.0);
			H.SizeX = 1560.0 + I * 16.0;
			H.SizeY = 1800.0 - J * 16.0;
			H.SignX = I % 2 ? 1 : -1;
			H.SignY = J % 2 ? 1 : -1;
			H.Pick = City::Hash(I, J, 1337);
			H.Floors = 1 + (I * J) % 30;
			H.bHospital = I == 3 && J == 5;
			H.bStation = I == 5 && J == 3;
			Town.push_back(H);
		}
	for (int K = 0; K < 60; ++K)
	{
		const City::Vec2 From((K * 7919 % 40000) - 20000.0, (K * 104729 % 40000) - 20000.0);
		const uint32_t Dice = 77u + (uint32_t)K * 40503u;
		const std::vector<TTHouse::Post> Posts = TTErrand::PostsAround(From, TTErrand::Nearest, TTErrand::Farthest);
		Errands.Add((uint32_t)Posts.size());
		for (const TTHouse::Post& P : Posts) { Errands.Add(P.At); Errands.Add(P.Front); Errands.Add((uint32_t)P.Turn); }
		Errands.Add((uint32_t)TTErrand::NearestOf(Posts, From));
		const TTErrand::Place Parcel = TTErrand::ParcelFor(Town, From, K % 6, Dice);
		At(Parcel);
		Real(TTErrand::ParcelSeconds(From, Parcel));
		At(TTErrand::SignalFor(Town, From, K % 6, Dice));
		for (const TTErrand::Place& P : TTErrand::PagesFor(Town, From, Dice)) At(P);
		TTErrand::Place Before;
		Before.At = From;
		int N = 0;
		for (const TTErrand::Place& P : TTErrand::BombsFor(Town, From, K % 6, Dice)) { At(P); Real(TTErrand::BombSeconds(Before, P, N++)); Before = P; }
		const TTErrand::Sight S = TTErrand::SightFor(Town, City::Vec2(26300.0, 0.0), From, Dice);
		for (const char* T = S.Name; *T; ++T) Errands.Add((uint32_t)(unsigned char)*T);
		Errands.Add(S.At);
		for (int Turn = 0; Turn < 12; ++Turn) Errands.Add((uint32_t)TTErrand::InPicture(S.At + City::Vec2(K * 130.0 - 3000.0, 2500.0), Turn * 0.52, S));
		const double Loud = TTErrand::Strength(City::Vec2(K * 150.0, 300.0), K % 4 * 340.0);
		Real(Loud);
		Real(TTErrand::BeepGap(Loud));
		Errands.Add((uint32_t)TTErrand::BarsOf(Loud));
		const TTErrand::Party P = TTErrand::PartyFor(Dice);
		for (const TTErrand::Look& L : P.Looks) for (int V : {L.Top, L.Hat, L.Extra}) Errands.Add((uint32_t)V);
		Errands.Add((uint32_t)P.Machine);
		for (int V : P.Places) Errands.Add((uint32_t)V);
		for (int V : P.Clues) Errands.Add((uint32_t)V);
		for (bool V : P.bWomen) Errands.Add((uint32_t)V);
	}
	for (int I = 0; I < TTLogic::Blocks; ++I) for (const TTHouse::Post& P : TTErrand::PartyPlaces(I, (I * 3) % TTLogic::Blocks)) { Errands.Add(P.At); Errands.Add(P.Front); Errands.Add((uint32_t)P.Turn); }
	TTErrand::Board Board;
	Board.Shuffle(2026u);
	for (int K = 0; K < 4000; ++K)
	{
		Errands.Add((uint32_t)Board.Update(0.5, K % 7 != 0, (K * 37 % 200) * 100.0));
		if (K % 11 == 0) Board.Ask();
		if (K % 11 == 1) Board.Answer(K % 3 != 0, 20.0);
		if (K % 13 == 5) Errands.Add((uint32_t)Board.Win());
		if (K % 97 == 0) Errands.Add((uint32_t)Board.Leave());
		Errands.Add((uint32_t)Board.Now);
		Errands.Add((uint32_t)Board.Which);
	}
	// The campaign: where every scene is, how much time there is, and how it goes.
	Hash Tale;
	for (int Turn = 0; Turn < 6; ++Turn)
	{
		std::vector<TTHouse::House> Some(Town.begin() + Turn * 9, Town.end());
		const City::Vec2 Gate(26300.0 - Turn * 900.0, Turn * 700.0);
		const int Home = TTTale::HomeIn(Some, Gate);
		const auto Put = [&Tale](const TTErrand::Place& P) { Tale.Add((uint32_t)P.House); Tale.Add((uint32_t)P.Level); Tale.Add(P.At); };
		Tale.Add((uint32_t)Home);
		if (Home < 0) continue;
		Put(TTTale::RoomIn(Some, Home));
		for (int Scene = 0; Scene < TTTale::Last; ++Scene) for (int Plain = 0; Plain < 2; ++Plain)
		{
			const int A = Scene / TTTale::Scenes, S = Scene % TTTale::Scenes;
			const std::vector<TTErrand::Place> To = TTTale::PlacesFor(Some, Home, A, S, Plain != 0);
			for (const TTErrand::Place& P : To) Put(P);
			Put(TTTale::PersonIn(Some, Home, A, S));
			const double Seconds = TTTale::SecondsFor(A, S, TTTale::RoomIn(Some, Home), To, Plain != 0);
			Tale.Add((uint32_t)(int64_t)std::floor(Seconds * 1000.0 + 0.5 + 1e-6));
			Tale.Add((uint32_t)(int64_t)std::floor(TTTale::ParFor(A, S, TTTale::RoomIn(Some, Home), To, Plain != 0) + 0.5));
			if (S < TTTale::TapesInAct) Put(TTTale::TapeIn(Some, Home, A, S));
			TTTale::Run Run;
			Run.Begin(A, S, Plain != 0, Seconds, (unsigned)Turn);
			int Alive = 0;
			for (int K = 0; K < 1200 && !Run.bOver; ++K)
			{
				if (K % 9 == 8 && Alive > 0) --Alive;
				if (K % 40 == 39) ++Run.Got;
				if (Run.What() == TTTale::Goal::Talk && K % 60 == 50) { Run.Hear(); Tale.Add((uint32_t)Run.Heard()); }
				const TTTale::Event E = Run.Update(0.25, Alive, K % 100 < 90 && !(Turn > 2 && K > 200));
				if (E == TTTale::Event::Send) { ++Alive; Tale.Add((uint32_t)Run.NextType()); }
				Tale.Add((uint32_t)E);
			}
			Tale.Add((uint32_t)Run.Sent);
			Tale.Add((uint32_t)(int64_t)std::floor(Run.Took * 4.0 + 0.5));
		}
		for (const unsigned Kept : {0u, TTTalk::Everything})
		{
			Put(TTTale::PersonIn(Some, Home, TTTale::Acts - 1, TTTale::Scenes - 1, Kept));
			for (int K = 0; K < 3; ++K) Put(TTTale::BesideIn(Some, Home, Kept, K));
		}
	}
	Hash Breaches;
	for (int K = 0; K < 3000; ++K)
	{
		const double Wide = 900.0 + K * 37 % 2500, Along = (K * 71 % 997 / 997.0 - 0.5) * Wide, Up = K * 53 % 345;
		const TTBreach::Panel P = TTBreach::HousePanelAt(Wide, Along, Up), M = TTBreach::MazePanelAt((K * 71 % 997 / 997.0 - 0.5) * 420.0, K * 53 % 430);
		std::vector<TTBreach::Rect> Holes;
		for (const TTBreach::Panel& Q : {P, M}) { Breaches.Add((uint32_t)Q.Column); Breaches.Add((uint32_t)Q.Row); }
		if (P.IsValid()) Holes.push_back(TTBreach::HouseRect(Wide, P));
		if (M.IsValid()) Holes.push_back(TTBreach::MazeRect(M));
		for (const TTBreach::Rect& Q : TTBreach::Rest({-Wide * 0.5, Wide * 0.5, 0.0, 340.0}, Holes)) { Breaches.Add(City::Vec2(Q.A0, Q.A1)); Breaches.Add(City::Vec2(Q.Z0, Q.Z1)); }
		for (const Weapon W : {Weapon::Grenade, Weapon::Bazooka}) Breaches.Add((uint32_t)(int32_t)std::floor(TTBreach::BlastOnWall(W, K * 0.11) * 100.0 + 0.5));
		Breaches.Add((uint32_t)TTBreach::Stage(K / 2000.0 - 0.1));
	}
	F = std::fopen(Argv[3], "wb");
	if (!F) return 1;
	std::fprintf(F, "{\"lanes\": %u, \"ways\": %u, \"signals\": %u, \"blocks\": %u, \"roads\": %u, \"numbers\": %u, \"crimes\": %u, \"spread\": %u, \"heists\": %u, \"heroes\": %u, \"shares\": %u, \"photos\": %u, \"hangs\": %u, \"houses\": %u, \"trims\": %u, \"folk\": %u, \"errands\": %u, \"bag\": %u, \"tale\": %u, \"breaches\": %u, \"maps\": [%s]}\n", Lanes.H, Ways.H, Signals.H, Blocks.H, Roads.H, Numbers.H, Crimes.H, Spread.H, Heists.H, Heroes.H, Shares.H, Photos.H, Hangs.H, Houses.H, Trims.H, Folk.H, Errands.H, Bag.H, Tale.H, Breaches.H, MapNumbers.c_str());
	std::fclose(F);
	// Whole matches: the player stands at the start or runs into the ring, and hits whoever is nearest now and then.
	F = std::fopen(Argv[4], "wb");
	if (!F) return 1;
	std::fprintf(F, "[\n");
	// Matches do not need each other: several at the same time, written in the old order.
	std::vector<std::pair<int, int>> Games;
	for (int L = 0; L < LevelCount; L += 4) for (int Crowd : TTRoyale::Crowds) Games.push_back({L, Crowd});
	std::vector<std::string> Texts(Games.size());
	const auto Play = [&Games, &Texts](size_t Number)
		{
			const int L = Games[Number].first, Crowd = Games[Number].second;
			std::string& Out = Texts[Number];
			const auto Put = [&Out](const char* Format, auto... Values) { char Buffer[512]; std::snprintf(Buffer, sizeof Buffer, Format, Values...); Out += Buffer; };
			const uint32_t Seed = 1000u + (uint32_t)(L * 77 + Crowd);
			const TTLogic::Vec2 Start = TTRoyale::StartFor(Seed);
			TTRoyale::Match M;
			M.Begin(Seed, Crowd, L, Start);
			Hash Things;
			for (const TTRoyale::Supply& S : M.Supplies) { Things.Add(S.At); Things.Add((uint32_t)S.Amount); }
			Put("{\"seed\": %u, \"crowd\": %d, \"level\": %d, \"start\": [%s, %s], \"supplies\": %u, \"steps\": [", Seed, Crowd, L, N(Start.X).c_str(), N(Start.Y).c_str(), Things.H);
			int Shots = 0, Aimed = 0;
			for (int K = 1; K <= 4000 && M.Alive > 0; ++K)
			{
				M.Update(TTRoyale::Beat);
				for (const TTRoyale::Happening& E : M.Events) { Shots += E.What == TTRoyale::Event::Shot; Aimed += E.What == TTRoyale::Event::AtPlayer; }
				M.Events.clear();
				if (L % 8 == 0 && M.WayToRing(M.PlayerAt) > 0.0) M.PlayerAt = M.PlayerAt + (M.Circle.NextMiddle - M.PlayerAt).Normal() * 50.0;
				M.PlayerHealth = 1.0 - (K % 100) * 0.01;
				if (K % 5 == 0)
				{
					int Best = -1;
					double Least = 3000.0;
					for (const TTRoyale::Rival& R : M.Rivals) if (!R.bDead && (R.At - M.PlayerAt).Length() < Least) { Least = (R.At - M.PlayerAt).Length(); Best = R.Number; }
					if (Best >= 0) { M.Hurt(Best, 26.0, TTRoyale::Player); M.Noise(M.PlayerAt); }
				}
				if (K % 400 == 0)
				{
					Hash All;
					for (const TTRoyale::Rival& R : M.Rivals) { All.Add(R.At); All.Add((uint32_t)R.Target); All.Add((uint32_t)R.Out); }
					Put("%s[%d, %d, %d, %d, %u]", K > 400 ? ", " : "", M.Alive, M.PlayerOut, Shots, Aimed, All.H);
				}
			}
			Put("], \"rank\": %d, \"score\": %d}", (int)TTRoyale::RankFor(1 + L * 3, Crowd), TTRoyale::ScoreFor(1 + L * 3, Crowd, L, L));
		};
	std::atomic<size_t> Next{Games.size()}; // the longest first: the largest crowds stand at the end
	std::vector<std::thread> Hands;
	for (unsigned K = 0; K < std::max(1u, std::min(6u, std::thread::hardware_concurrency() / 2)); ++K) Hands.emplace_back([&]() { for (size_t Number; (Number = Next--) > 0 && Number <= Games.size();) Play(Number - 1); });
	for (std::thread& One : Hands) One.join();
	for (size_t K = 0; K < Texts.size(); ++K) std::fprintf(F, "%s%s", K ? ",\n" : "", Texts[K].c_str());
	std::fprintf(F, "\n]\n");
	std::fclose(F);
	return 0;
}
