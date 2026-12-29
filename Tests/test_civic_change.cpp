// Changing civics costs gold instead of anarchy, and only a reform after a crisis allows a new ideology.
#include "Testing.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static void giveTechs(CvPlayer& p, const std::vector<const char*>& techs)
{
	for (const char* tech : techs)
		GET_TEAM(p.getTeam()).setHasTech(type<TechTypes>(tech), true, p.getID(), false, false);
	p.resetInstabilityProgress();
}

// Player 0 is human, player 1 is an AI. Neither has gold.
static void newGame()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	for (int i = 0; i < 2; i++)
	{
		giveTechs(player(i), {"TECH_POLYTHEISM", "TECH_METAL_CASTING", "TECH_MONARCHY", "TECH_CIVIL_SERVICE"});
		player(i).setGold(0);
	}
}

// The player's civics, with some of them replaced
static std::vector<CivicTypes> civicsWith(const CvPlayer& p, const std::vector<const char*>& changes)
{
	std::vector<CivicTypes> civics;
	for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
		civics.push_back(p.getCivics((CivicOptionTypes)i));
	for (const char* change : changes)
	{
		const CivicTypes civic = type<CivicTypes>(change);
		civics[GC.getCivicInfo(civic).getCivicOptionType()] = civic;
	}
	return civics;
}

static int cost(const CvPlayer& p, const std::vector<const char*>& changes)
{
	return p.getCivicChangeGoldCost(&civicsWith(p, changes)[0]);
}

static int percent(int value, int percent) { return value * percent / 100; }
static int baseCost() { return GC.getDefineINT("BASE_CIVIC_CHANGE_GOLD_COST"); }
static const CvHandicapInfo& difficulty() { return GC.getHandicapInfo(GC.getGame().getHandicapType()); }

static const std::vector<const char*> LIBERAL_CIVICS = {"CIVIC_REPUBLIC", "CIVIC_REPRESENTATION", "CIVIC_CAPITALISM", "CIVIC_FREE_MARKET"};

static void unlockLiberalCivics(CvPlayer& p)
{
	giveTechs(p, {"TECH_DEMOCRACY", "TECH_CONSTITUTION", "TECH_ECONOMICS", "TECH_LIBERALISM"});
}

TEST(every_changed_civic_costs_gold)
{
	newGame();
	const int modifier = difficulty().getCivicChangeGoldModifier();
	CHECK(baseCost() > 0);
	CHECK_EQUAL(0, cost(player(0), {}));
	CHECK_EQUAL(percent(baseCost(), modifier), cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}));
	CHECK_EQUAL(percent(2 * baseCost(), modifier), cost(player(0), {"CIVIC_ORGANIZED_RELIGION", "CIVIC_STANDING_ARMY"}));
	CHECK_EQUAL(0, player(0).getCivicChangeGoldCost(NULL));
}

TEST(losing_influence_of_the_own_ideology_costs_extra)
{
	newGame();
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, player(0).getIdeology());
	const int loss = GC.getCivicInfo(type<CivicTypes>("CIVIC_DIRECT_RULE")).getConservative()
		- GC.getCivicInfo(type<CivicTypes>("CIVIC_BUREAUCRACY")).getConservative();
	CHECK(loss > 0);
	const int extra = loss * GC.getDefineINT("IDEOLOGICAL_INFLUENCE_LOSS_GOLD_COST");
	CHECK_EQUAL(percent(baseCost() + extra, difficulty().getCivicChangeGoldModifier()), cost(player(0), {"CIVIC_BUREAUCRACY"}));
}

TEST(gaining_influence_of_the_own_ideology_costs_nothing_extra)
{
	newGame();
	CHECK(GC.getCivicInfo(type<CivicTypes>("CIVIC_DYNASTICISM")).getConservative() > GC.getCivicInfo(type<CivicTypes>("CIVIC_TYRANNY")).getConservative());
	CHECK_EQUAL(percent(baseCost(), difficulty().getCivicChangeGoldModifier()), cost(player(0), {"CIVIC_DYNASTICISM"}));
}

TEST(difficulty_changes_the_cost_differently_for_humans_and_the_ai)
{
	newGame();
	for (const char* handicap : {"HANDICAP_SETTLER", "HANDICAP_DEITY"})
	{
		GC.getGame().setHandicapType(type<HandicapTypes>(handicap));
		CHECK_EQUAL(percent(baseCost(), difficulty().getCivicChangeGoldModifier()), cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}));
		CHECK_EQUAL(percent(baseCost(), difficulty().getAICivicChangeGoldModifier()), cost(player(1), {"CIVIC_ORGANIZED_RELIGION"}));
	}
	CHECK(cost(player(1), {"CIVIC_ORGANIZED_RELIGION"}) < cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}));
}

TEST(civic_changes_cost_the_same_in_a_golden_age)
{
	newGame();
	const int before = cost(player(0), {"CIVIC_BUREAUCRACY", "CIVIC_STANDING_ARMY"});
	player(0).changeGoldenAgeTurns(5);
	CHECK_EQUAL(before, cost(player(0), {"CIVIC_BUREAUCRACY", "CIVIC_STANDING_ARMY"}));
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	CHECK(!player(0).canRevolution(&civics[0]));
}

TEST(a_reform_makes_one_civic_change_free)
{
	newGame();
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY", "CIVIC_STANDING_ARMY"});
	player(0).changeRevolutionTimer(3);
	player(0).setHasFreeCivicChange(true);
	CHECK_EQUAL(0, player(0).getCivicChangeGoldCost(&civics[0]));
	CHECK(player(0).canRevolution(&civics[0]));
	player(0).revolution(&civics[0], false, false);
	CHECK(civics == civicsWith(player(0), {}));
	CHECK(!player(0).isAnarchy());
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
	CHECK(!player(0).hasFreeCivicChange());
	CHECK(cost(player(0), {"CIVIC_DIRECT_RULE"}) > 0);
}

TEST(a_forced_civic_change_does_not_use_up_the_reform)
{
	newGame();
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	player(0).setHasFreeCivicChange(true);
	player(0).revolution(&civics[0], true, false);
	CHECK(player(0).isCivic(type<CivicTypes>("CIVIC_BUREAUCRACY")));
	CHECK(player(0).hasFreeCivicChange());
}

TEST(civics_cannot_be_changed_without_enough_gold)
{
	newGame();
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	const int gold = player(0).getCivicChangeGoldCost(&civics[0]);
	player(0).setGold(gold - 1);
	CHECK(!player(0).canRevolution(&civics[0]));
	player(0).revolution(&civics[0], false, false);
	CHECK(!player(0).isCivic(type<CivicTypes>("CIVIC_BUREAUCRACY")));
	CHECK_EQUAL(gold - 1, player(0).getGold());
	player(0).setGold(gold);
	CHECK(player(0).canRevolution(&civics[0]));
}

TEST(changing_civics_takes_the_gold_and_causes_no_anarchy)
{
	newGame();
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	const int gold = player(0).getCivicChangeGoldCost(&civics[0]);
	player(0).setGold(gold + 7);
	player(0).revolution(&civics[0], false, false);
	CHECK(player(0).isCivic(type<CivicTypes>("CIVIC_BUREAUCRACY")));
	CHECK_EQUAL(7, player(0).getGold());
	CHECK(!player(0).isAnarchy());
	CHECK(player(0).getRevolutionTimer() > 0);
}

// Diplomacy can force a civic change that the player can't pay for.
TEST(forced_civic_changes_never_cause_debt)
{
	newGame();
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	const int gold = player(0).getCivicChangeGoldCost(&civics[0]);
	CHECK(gold > 5);
	player(0).setGold(5);
	player(0).revolution(&civics[0], true, false);
	CHECK(player(0).isCivic(type<CivicTypes>("CIVIC_BUREAUCRACY")));
	CHECK_EQUAL(0, player(0).getGold());

	newGame();
	player(0).setGold(gold + 7);
	civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	player(0).revolution(&civics[0], true, false);
	CHECK_EQUAL(7, player(0).getGold());
}

TEST(losing_ideological_influence_causes_political_instability)
{
	newGame();
	player(0).setGold(1000);
	const int before = player(0).getIdeologyInfluence(IDEOLOGY_CONSERVATISM);
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	player(0).revolution(&civics[0], false, false);
	const int loss = before - player(0).getIdeologyInfluence(IDEOLOGY_CONSERVATISM);
	CHECK(loss > 0);
	CHECK_EQUAL(2 * loss, player(0).getPoliticalInstabilityProgress());
}

TEST(gaining_ideological_influence_causes_no_instability)
{
	newGame();
	player(0).setGold(1000);
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_DYNASTICISM"});
	player(0).revolution(&civics[0], false, false);
	CHECK(player(0).isCivic(type<CivicTypes>("CIVIC_DYNASTICISM")));
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
}

TEST(a_new_ideology_needs_a_reform)
{
	newGame();
	unlockLiberalCivics(player(0));
	player(0).setGold(10000);
	std::vector<CivicTypes> civics = civicsWith(player(0), LIBERAL_CIVICS);
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, player(0).getIdeology());
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, player(0).computeIdeologyFromCivics(&civics[0]));
	CHECK(!player(0).canRevolution(&civics[0]));

	player(0).changeGoldenAgeTurns(5);
	CHECK(!player(0).canRevolution(&civics[0]));

	player(0).setHasFreeCivicChange(true);
	CHECK(player(0).canRevolution(&civics[0]));
	player(0).revolution(&civics[0], false, false);
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, player(0).getIdeology());
}

TEST(the_ai_leaves_out_civics_that_would_change_its_ideology)
{
	newGame();
	unlockLiberalCivics(player(1));
	const std::vector<CivicTypes> wanted = civicsWith(player(1), LIBERAL_CIVICS);
	std::vector<CivicTypes> civics = wanted;
	player(1).AI_keepIdeology(civics);
	CHECK(civics != wanted);
	CHECK(civics != civicsWith(player(1), {}));
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, player(1).computeIdeologyFromCivics(&civics[0]));

	civics = wanted;
	player(1).setHasFreeCivicChange(true);
	player(1).AI_keepIdeology(civics);
	CHECK(civics == wanted);
}

TEST(the_predicted_ideology_does_not_change_the_player)
{
	newGame();
	unlockLiberalCivics(player(0));
	const std::vector<CivicTypes> before = civicsWith(player(0), {});
	const int influence = player(0).getIdeologyInfluence(IDEOLOGY_LIBERALISM);
	std::vector<CivicTypes> civics = civicsWith(player(0), LIBERAL_CIVICS);
	player(0).computeIdeologyFromCivics(&civics[0]);
	CHECK(before == civicsWith(player(0), {}));
	CHECK_EQUAL(influence, player(0).getIdeologyInfluence(IDEOLOGY_LIBERALISM));
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, player(0).computeIdeologyFromCivics(NULL));
}

TEST(an_ideology_needs_its_tech)
{
	newGame();
	giveTechs(player(0), {"TECH_DEMOCRACY", "TECH_CONSTITUTION", "TECH_ECONOMICS"});
	std::vector<CivicTypes> civics = civicsWith(player(0), LIBERAL_CIVICS);
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, player(0).computeIdeologyFromCivics(&civics[0]));
}

TEST(the_civics_screen_explains_why_a_change_is_not_possible)
{
	newGame();
	unlockLiberalCivics(player(0));
	const PlayerTypes id = player(0).getID();
	const auto reason = [&](const std::vector<const char*>& changes)
	{
		CvWStringBuffer text;
		GAMETEXT.setRevolutionHelp(text, id, &civicsWith(player(0), changes)[0]);
		return std::wstring(text.getCString());
	};
	const int cost = player(0).getCivicChangeGoldCost(&civicsWith(player(0), {"CIVIC_BUREAUCRACY"})[0]);
	const std::wstring requiredGold = gDLL->getText("TXT_KEY_MISC_REQUIRED_GOLD", cost).GetCString();
	const std::wstring otherIdeology = gDLL->getText("TXT_KEY_MISC_CIVIC_CHANGE_WOULD_CHANGE_IDEOLOGY").GetCString();
	CHECK(!requiredGold.empty() && !otherIdeology.empty());
	CHECK(reason({"CIVIC_BUREAUCRACY"}).find(requiredGold) != std::wstring::npos);
	CHECK(reason(LIBERAL_CIVICS).find(otherIdeology) != std::wstring::npos);
	player(0).setGold(10000);
	CHECK(reason({"CIVIC_BUREAUCRACY"}).empty());
}

TEST(ideologies_matter_from_the_first_era)
{
	newGame();
	const auto makeLiberal = [](CvPlayer& p)
	{
		giveTechs(p, {"TECH_LIBERALISM"});
		p.changeIdeologyInfluence(IDEOLOGY_LIBERALISM, 1000);
		p.updateIdeology();
	};
	CHECK(GC.getGame().getStartEra() == ERA_ANCIENT);
	makeLiberal(player(0));
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, player(0).getIdeology());
	CHECK_EQUAL(IDEOLOGY_CONSERVATISM, player(1).getIdeology());
	CHECK(player(0).AI_getDifferentIdeologyAttitude((PlayerTypes)1) < 0);
	makeLiberal(player(1));
	CHECK_EQUAL(0, player(0).AI_getDifferentIdeologyAttitude((PlayerTypes)1));
	CHECK(player(0).AI_getSameIdeologyAttitude((PlayerTypes)1) > 0);
}
