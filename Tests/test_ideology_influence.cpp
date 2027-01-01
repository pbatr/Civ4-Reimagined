// The influence of the civics on the ideology: every historic combination has the ideology of its time,
// and an authoritarian civ becomes communist at least as easily as liberal.
#include "Testing.h"

typedef std::vector<const char*> Names;

static CvPlayerAI& modernPlayer()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvPlayerAI& p = GET_PLAYER((PlayerTypes)0);
	for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
		GET_TEAM(p.getTeam()).setHasTech((TechTypes)tech, true, p.getID(), false, false);
	return p;
}

static std::vector<CivicTypes> civicsOf(const CvPlayer& p, const Names& names)
{
	std::vector<CivicTypes> civics;
	for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
		civics.push_back(p.getCivics((CivicOptionTypes)i));
	for (const char* name : names)
	{
		const CivicTypes civic = type<CivicTypes>((std::string("CIVIC_") + name).c_str());
		civics[GC.getCivicInfo(civic).getCivicOptionType()] = civic;
	}
	return civics;
}

struct Way { int changes, choices; };

// The lowest number of civics to change before the player has this ideology, and how many choices there are to do it with that few
static Way wayTo(const CvPlayer& p, const std::vector<CivicTypes>& start, IdeologyTypes ideology)
{
	std::vector<std::vector<CivicTypes> > choices(start.size());
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
	{
		const CvCivicInfo& civic = GC.getCivicInfo((CivicTypes)i);
		if (civic.getAuthoritarian() || civic.getLiberal() || civic.getCommunist())
			choices[civic.getCivicOptionType()].push_back((CivicTypes)i);
	}
	Way way = {MAX_INT, 0};
	std::vector<CivicTypes> civics = start;
	const std::function<void(size_t, int)> choose = [&](size_t option, int changes)
	{
		if (changes > way.changes)
			return;
		if (option == civics.size())
		{
			if (p.computeIdeologyFromCivics(&civics[0]) == ideology)
				way = {changes, changes < way.changes ? 1 : way.choices + 1};
			return;
		}
		choose(option + 1, changes);
		for (const CivicTypes civic : choices[option])
			if (civic != start[option])
			{
				civics[option] = civic;
				choose(option + 1, changes + 1);
			}
		civics[option] = start[option];
	};
	choose(0, 0);
	return way;
}

static const std::vector<Names> AUTHORITARIAN = {
	{"DYNASTICISM", "DIRECT_RULE", "SLAVERY", "REDISTRIBUTION"},
	{"AUTOCRACY", "DIRECT_RULE", "SLAVERY", "RECIPROCITY"},
	{"DYNASTICISM", "BUREAUCRACY", "CASTE_SYSTEM", "REDISTRIBUTION"},
	{"DYNASTICISM", "VASSALAGE", "MANORIALISM", "GUILDS"},
	{"DYNASTICISM", "ABSOLUTISM", "SLAVERY", "MERCANTILISM"},
	{"DYNASTICISM", "ABSOLUTISM", "MANORIALISM", "FREE_MARKET"},
	{"THEOCRACY", "ABSOLUTISM", "MANORIALISM", "GUILDS"},
	{"ONE_PARTY_STATE", "TOTALITARIANISM", "COLLECTIVISM", "MERCANTILISM"},
	{"AUTOCRACY", "TOTALITARIANISM", "COLLECTIVISM", "MERCANTILISM"}};

TEST(historic_civics_have_the_right_ideology)
{
	const CvPlayerAI& p = modernPlayer();
	for (const Names& names : AUTHORITARIAN)
		CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, p.computeIdeologyFromCivics(&civicsOf(p, names)[0]));
	for (const char* labor : {"INDIVIDUALISM", "EGALITARIANISM"})
		CHECK_EQUAL(IDEOLOGY_LIBERALISM, p.computeIdeologyFromCivics(&civicsOf(p, {"REPUBLIC", "REPRESENTATION", labor, "FREE_MARKET"})[0]));
	for (const char* government : {"ONE_PARTY_STATE", "AUTOCRACY"})
		CHECK_EQUAL(IDEOLOGY_COMMUNISM, p.computeIdeologyFromCivics(&civicsOf(p, {government, "TOTALITARIANISM", "COLLECTIVISM", "CENTRAL_PLANNING"})[0]));
}

TEST(authoritarian_civs_become_communist_more_easily_than_liberal)
{
	const CvPlayerAI& p = modernPlayer();
	int easier = 0;
	for (const Names& names : AUTHORITARIAN)
	{
		const std::vector<CivicTypes> start = civicsOf(p, names);
		const Way liberal = wayTo(p, start, IDEOLOGY_LIBERALISM), communist = wayTo(p, start, IDEOLOGY_COMMUNISM);
		if (getenv("SHOW_TURNS"))
			printf("%s, %s, %s, %s: %d changes to Liberalism (%d choices), %d to Communism (%d choices)\n", names[0], names[1], names[2], names[3],
				liberal.changes, liberal.choices, communist.changes, communist.choices);
		CHECK(communist.changes < liberal.changes || (communist.changes == liberal.changes && communist.choices >= liberal.choices));
		easier += communist.changes < liberal.changes || communist.choices > liberal.choices;
	}
	CHECK(2 * easier > (int)AUTHORITARIAN.size());
	const std::vector<CivicTypes> fascist = civicsOf(p, {"ONE_PARTY_STATE", "TOTALITARIANISM", "COLLECTIVISM", "MERCANTILISM"});
	CHECK_EQUAL(1, wayTo(p, fascist, IDEOLOGY_COMMUNISM).changes);
}
