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

static const std::vector<const char*> LIBERAL_CIVICS = {"CIVIC_REPUBLIC", "CIVIC_REPRESENTATION", "CIVIC_INDIVIDUALISM", "CIVIC_FREE_MARKET"};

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
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(0).getIdeology());
	const int loss = GC.getCivicInfo(type<CivicTypes>("CIVIC_DIRECT_RULE")).getAuthoritarian()
		- GC.getCivicInfo(type<CivicTypes>("CIVIC_BUREAUCRACY")).getAuthoritarian();
	CHECK(loss > 0);
	const int extra = loss * GC.getDefineINT("IDEOLOGICAL_INFLUENCE_LOSS_COST_PERCENT");
	CHECK(extra > 0);
	CHECK_EQUAL(percent(percent(baseCost(), 100 + extra), difficulty().getCivicChangeGoldModifier()), cost(player(0), {"CIVIC_BUREAUCRACY"}));
}

TEST(gaining_influence_of_the_own_ideology_costs_nothing_extra)
{
	newGame();
	CHECK(GC.getCivicInfo(type<CivicTypes>("CIVIC_DYNASTICISM")).getAuthoritarian() > GC.getCivicInfo(type<CivicTypes>("CIVIC_AUTOCRACY")).getAuthoritarian());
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

static void foundCity(CvPlayer& p, int x, int y, int population)
{
	p.found(x, y);
	GC.getMap().plot(x, y)->getPlotCity()->setPopulation(population);
	p.resetInstabilityProgress();
}

TEST(a_larger_population_makes_civic_changes_more_expensive)
{
	newGame();
	foundCity(player(0), 5, 5, 14);
	foundCity(player(0), 10, 5, 6);
	CHECK_EQUAL(20, player(0).getTotalPopulation());
	const int perPopulation = GC.getDefineINT("CIVIC_CHANGE_GOLD_COST_PER_POPULATION");
	CHECK(perPopulation > 0);
	CHECK_EQUAL(percent(baseCost() + 20 * perPopulation, difficulty().getCivicChangeGoldModifier()), cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}));
}

TEST(civic_changes_get_more_expensive_from_the_industrial_era_on)
{
	newGame();
	foundCity(player(0), 5, 5, 20);
	const int normal = baseCost() + 20 * GC.getDefineINT("CIVIC_CHANGE_GOLD_COST_PER_POPULATION");
	const int perEra = GC.getDefineINT("CIVIC_CHANGE_GOLD_COST_LATE_ERA_PERCENT");
	CHECK(perEra > 0);
	for (int era = ERA_ANCIENT; era < GC.getNumEraInfos(); era++)
	{
		player(0).setCurrentEra((EraTypes)era);
		const int lateEras = std::max(0, era - type<EraTypes>("ERA_RENAISSANCE"));
		CHECK_EQUAL(percent(percent(normal, 100 + lateEras * perEra), difficulty().getCivicChangeGoldModifier()), cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}));
	}
}

TEST(slower_games_make_civic_changes_more_expensive)
{
	newGame();
	foundCity(player(0), 5, 5, 20);
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_NORMAL"));
	const int normal = cost(player(0), {"CIVIC_ORGANIZED_RELIGION"});
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_MARATHON"));
	const int marathon = cost(player(0), {"CIVIC_ORGANIZED_RELIGION"});
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_QUICK"));
	const int quick = cost(player(0), {"CIVIC_ORGANIZED_RELIGION"});
	CHECK_EQUAL(2 * normal, marathon);
	CHECK(quick < normal);
}

TEST(progressive_leaders_pay_half_for_civic_changes)
{
	newGame();
	foundCity(player(0), 5, 5, 20);
	GC.getInitCore().setLeader(player(0).getID(), type<LeaderHeadTypes>("LEADER_VICTORIA"));
	CHECK(!player(0).hasTrait(type<TraitTypes>("TRAIT_PROGRESSIVE")));
	const int normal = cost(player(0), {"CIVIC_ORGANIZED_RELIGION"});
	GC.getInitCore().setLeader(player(0).getID(), type<LeaderHeadTypes>("LEADER_LINCOLN"));
	CHECK(player(0).hasTrait(type<TraitTypes>("TRAIT_PROGRESSIVE")));
	CHECK_EQUAL(normal / 2, cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}));
}

TEST(holy_romans_pay_double_from_the_medieval_era)
{
	TestEngine::newGame({"CIVILIZATION_HOLY_ROMAN"});
	giveTechs(player(0), {"TECH_POLYTHEISM"});
	foundCity(player(0), 5, 5, 20);
	player(0).setCurrentEra(ERA_CLASSICAL);
	const int before = cost(player(0), {"CIVIC_ORGANIZED_RELIGION"});
	CHECK(before > 0);
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(2 * before, cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}));
}

TEST(cristo_redentor_makes_all_civic_changes_free)
{
	for (const char* civilization : {"CIVILIZATION_ENGLAND", "CIVILIZATION_HOLY_ROMAN"})
	{
		TestEngine::newGame({civilization});
		CvPlayer& p = player(0);
		unlockLiberalCivics(p);
		p.setCurrentEra(ERA_RENAISSANCE);
		foundCity(p, 5, 5, 5);
		CvArea* area = GC.getMap().plot(5, 5)->area();
		p.setGold(0);
		std::vector<CivicTypes> civics = civicsWith(p, LIBERAL_CIVICS);
		CHECK(cost(p, LIBERAL_CIVICS) > 0);
		CHECK(!p.canAdoptIdeology(IDEOLOGY_LIBERALISM));

		p.processBuilding(type<BuildingTypes>("BUILDING_CRISTO_REDENTOR"), 1, area);
		CHECK_EQUAL(0, cost(p, LIBERAL_CIVICS));
		CHECK(p.canRevolution(&civics[0]));

		p.processBuilding(type<BuildingTypes>("BUILDING_CRISTO_REDENTOR"), -1, area);
		CHECK(cost(p, LIBERAL_CIVICS) > 0);
		CHECK(!p.canRevolution(&civics[0]));
	}
}

TEST(the_pentagon_only_makes_military_civics_free)
{
	newGame();
	unlockLiberalCivics(player(0));
	foundCity(player(0), 5, 5, 5);
	CHECK(cost(player(0), {"CIVIC_STANDING_ARMY"}) > 0);
	player(0).processBuilding(type<BuildingTypes>("BUILDING_PENTAGON"), 1, GC.getMap().plot(5, 5)->area());
	CHECK_EQUAL(0, cost(player(0), {"CIVIC_STANDING_ARMY"}));
	CHECK(cost(player(0), {"CIVIC_ORGANIZED_RELIGION"}) > 0);
	CHECK(!player(0).canAdoptIdeology(IDEOLOGY_LIBERALISM));
}

// -------- The French unique power --------

static int greatGenerals(const CvPlayer& p) { return p.getUnitClassCount(type<UnitClassTypes>("UNITCLASS_GREAT_GENERAL")); }

static CvPlayer& newFrenchGame()
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"});
	CvPlayer& france = player(0);
	giveTechs(france, {"TECH_POLYTHEISM", "TECH_METAL_CASTING", "TECH_MONARCHY", "TECH_CIVIL_SERVICE"});
	unlockLiberalCivics(france);
	foundCity(france, 5, 5, 5);
	france.setCurrentEra(ERA_RENAISSANCE);
	france.setGold(10000);
	CHECK(france.isFrenchRevolution());
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, france.getIdeology());
	CHECK_EQUAL(0, greatGenerals(france));
	return france;
}

TEST(france_becomes_liberal_without_a_reform_and_gets_a_golden_age)
{
	CvPlayer& france = newFrenchGame();
	std::vector<CivicTypes> civics = civicsWith(france, LIBERAL_CIVICS);
	CHECK(!france.canAdoptIdeology(IDEOLOGY_COMMUNISM));
	CHECK(france.canRevolution(&civics[0]));
	france.revolution(&civics[0], false, false);
	CHECK(france.getGold() < 10000);
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, france.getIdeology());
	CHECK(france.isGoldenAge());
	CHECK_EQUAL(1, greatGenerals(france));
	CHECK(!france.isFrenchRevolution());
}

TEST(france_gets_its_power_when_a_tech_makes_it_liberal)
{
	CvPlayer& france = newFrenchGame();
	france.changeIdeologyInfluence(IDEOLOGY_LIBERALISM, 1000);
	france.updateIdeology();
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, france.getIdeology());
	france.doTurn();
	CHECK(france.isGoldenAge());
	CHECK_EQUAL(1, greatGenerals(france));
	france.doTurn();
	CHECK_EQUAL(1, greatGenerals(france));
}

// While a civic is replaced, its influence is missing for a moment. The AI also tries out civics this way.
TEST(france_does_not_get_its_power_from_a_momentary_ideology)
{
	CvPlayer& france = newFrenchGame();
	const CvCivicInfo& autocracy = GC.getCivicInfo(type<CivicTypes>("CIVIC_AUTOCRACY"));
	CHECK(france.isCivic(type<CivicTypes>("CIVIC_AUTOCRACY")));
	const int lead = france.getIdeologyInfluence(IDEOLOGY_AUTHORITARIANISM) - france.getIdeologyInfluence(IDEOLOGY_LIBERALISM);
	france.changeIdeologyInfluence(IDEOLOGY_LIBERALISM, lead - 1);
	CHECK(autocracy.getAuthoritarian() - autocracy.getLiberal() > 1); // Without Autocracy, France would be liberal
	std::vector<CivicTypes> civics = civicsWith(france, {"CIVIC_DYNASTICISM"});
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, france.computeIdeologyFromCivics(&civics[0]));
	france.revolution(&civics[0], false, false);
	CHECK(france.isCivic(type<CivicTypes>("CIVIC_DYNASTICISM")));
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, france.getIdeology());
	france.doTurn();
	CHECK(!france.isGoldenAge());
	CHECK_EQUAL(0, greatGenerals(france));
	CHECK(france.isFrenchRevolution());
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
	const int before = player(0).getIdeologyInfluence(IDEOLOGY_AUTHORITARIANISM);
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	player(0).revolution(&civics[0], false, false);
	const int loss = before - player(0).getIdeologyInfluence(IDEOLOGY_AUTHORITARIANISM);
	CHECK(loss > 0);
	CHECK_EQUAL(2 * loss * (100 + player(0).getInstabilityModifier(CRISIS_POLITICAL)) / 100, player(0).getPoliticalInstabilityProgress());
}

TEST(progressive_leaders_can_weaken_their_ideology_without_instability)
{
	newGame();
	GC.getInitCore().setLeader(player(0).getID(), type<LeaderHeadTypes>("LEADER_LINCOLN"));
	CHECK(player(0).hasTrait(type<TraitTypes>("TRAIT_PROGRESSIVE")));
	player(0).setGold(1000);
	const int before = player(0).getIdeologyInfluence(IDEOLOGY_AUTHORITARIANISM);
	std::vector<CivicTypes> civics = civicsWith(player(0), {"CIVIC_BUREAUCRACY"});
	player(0).revolution(&civics[0], false, false);
	CHECK(player(0).getIdeologyInfluence(IDEOLOGY_AUTHORITARIANISM) < before);
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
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
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(0).getIdeology());
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, player(0).computeIdeologyFromCivics(&civics[0]));
	CHECK(!player(0).canRevolution(&civics[0]));

	player(0).changeGoldenAgeTurns(5);
	CHECK(!player(0).canRevolution(&civics[0]));

	player(0).setHasFreeCivicChange(true);
	CHECK(player(0).canRevolution(&civics[0]));
	player(0).revolution(&civics[0], false, false);
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, player(0).getIdeology());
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
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(0).computeIdeologyFromCivics(NULL));
}

TEST(an_ideology_needs_its_tech)
{
	newGame();
	giveTechs(player(0), {"TECH_DEMOCRACY", "TECH_CONSTITUTION", "TECH_ECONOMICS"});
	std::vector<CivicTypes> civics = civicsWith(player(0), LIBERAL_CIVICS);
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(0).computeIdeologyFromCivics(&civics[0]));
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
	CHECK(cost > player(0).getGold());
	CHECK(reason({"CIVIC_BUREAUCRACY"}).find(gDLL->getText("TXT_KEY_MISC_REQUIRED_GOLD", cost).GetCString()) != std::wstring::npos);
	CHECK(reason(LIBERAL_CIVICS).find(gDLL->getText("TXT_KEY_MISC_CIVIC_CHANGE_WOULD_CHANGE_IDEOLOGY").GetCString()) != std::wstring::npos);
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
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(1).getIdeology());
	CHECK(player(0).AI_getDifferentIdeologyAttitude((PlayerTypes)1) < 0);
	makeLiberal(player(1));
	CHECK_EQUAL(0, player(0).AI_getDifferentIdeologyAttitude((PlayerTypes)1));
	CHECK(player(0).AI_getSameIdeologyAttitude((PlayerTypes)1) > 0);
}

static void adopt(CvPlayer& p, const std::vector<const char*>& names)
{
	const std::vector<CivicTypes> civics = civicsWith(p, names);
	for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
		p.setCivics((CivicOptionTypes)i, civics[i]);
}

// Everybody starts with the same ideology, so only modern dictatorships form alliances because of it.
TEST(totalitarian_civs_with_the_same_ideology_form_a_bloc)
{
	newGame();
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	const auto attitude = [](int from, int to) { return player(from).AI_getSameIdeologyAttitude((PlayerTypes)to) + player(from).AI_getDifferentIdeologyAttitude((PlayerTypes)to); };
	CHECK_EQUAL(0, attitude(0, 1));
	adopt(player(0), {"CIVIC_TOTALITARIANISM"});
	CHECK_EQUAL(0, attitude(0, 1));
	CHECK_EQUAL(0, attitude(1, 0));
	const int before = player(1).AI_getAttitudeVal((PlayerTypes)0);
	adopt(player(1), {"CIVIC_TOTALITARIANISM"});
	CHECK_EQUAL(3, attitude(0, 1));
	CHECK_EQUAL(3, attitude(1, 0));
	CHECK_EQUAL(before + 3, player(1).AI_getAttitudeVal((PlayerTypes)0));

	// The kind of government doesn't matter, but the ideology does.
	adopt(player(1), {"CIVIC_AUTOCRACY"});
	CHECK_EQUAL(3, attitude(0, 1));
	giveTechs(player(1), {"TECH_UTOPIA"});
	adopt(player(1), {"CIVIC_CENTRAL_PLANNING", "CIVIC_COLLECTIVISM"});
	CHECK_EQUAL(IDEOLOGY_COMMUNISM, player(1).getIdeology());
	CHECK_EQUAL(-4, attitude(0, 1));
}

TEST(the_olympiastadion_needs_totalitarianism)
{
	newGame();
	const BuildingTypes stadium = type<BuildingTypes>("BUILDING_OLYMPIASTADION");
	CHECK(player(0).isWrongCivicBuilding(stadium));
	adopt(player(0), {"CIVIC_TOTALITARIANISM"});
	CHECK(!player(0).isWrongCivicBuilding(stadium));
	CHECK_EQUAL(25, GC.getBuildingInfo(stadium).getIdeologyCombatExperience(IDEOLOGY_AUTHORITARIANISM));
}

TEST(modern_dictatorships_stay_authoritarian_without_a_reform)
{
	newGame();
	giveTechs(player(0), {"TECH_FASCISM", "TECH_LIBERALISM", "TECH_UTOPIA"});
	adopt(player(0), {"CIVIC_DYNASTICISM", "CIVIC_ABSOLUTISM", "CIVIC_SLAVERY", "CIVIC_MERCANTILISM"});
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(0).getIdeology());
	const auto ideology = [](const std::vector<const char*>& names) { return player(0).computeIdeologyFromCivics(&civicsWith(player(0), names)[0]); };
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, ideology({"CIVIC_AUTOCRACY", "CIVIC_TOTALITARIANISM", "CIVIC_COLLECTIVISM"}));
	CHECK_EQUAL(IDEOLOGY_COMMUNISM, ideology({"CIVIC_REPUBLIC", "CIVIC_BUREAUCRACY", "CIVIC_COLLECTIVISM", "CIVIC_CENTRAL_PLANNING"}));
	CHECK_EQUAL(IDEOLOGY_LIBERALISM, ideology(LIBERAL_CIVICS));
}

// -------- The AI --------

// An AI with a city and enough techs for new civics, but without gold
static CvPlayerAI& newAIGame()
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"});
	CvPlayerAI& ai = player(1);
	CHECK(!ai.isHuman());
	giveTechs(ai, {"TECH_POLYTHEISM", "TECH_METAL_CASTING", "TECH_MONARCHY", "TECH_CIVIL_SERVICE"});
	foundCity(ai, 5, 5, 10);
	ai.setGold(0);
	return ai;
}

// Lets the AI look at its civics
static void thinkAboutCivics(CvPlayerAI& ai)
{
	ai.AI_setCivicTimer(0);
	ai.setRevolutionTimer(0);
	ai.AI_doTurnPre();
}

TEST(the_ai_saves_gold_for_better_civics_and_then_adopts_them)
{
	CvPlayerAI& ai = newAIGame();
	const std::vector<CivicTypes> before = civicsWith(ai, {});
	thinkAboutCivics(ai);
	CHECK(before == civicsWith(ai, {}));
	const int savings = ai.AI_getExtraGoldTarget();
	CHECK(savings > 0);
	CHECK(ai.AI_goldTarget() >= savings);

	ai.setGold(savings);
	thinkAboutCivics(ai);
	CHECK(before != civicsWith(ai, {}));
	CHECK(ai.getGold() >= 0);
	CHECK(ai.getGold() < savings);
	CHECK_EQUAL(0, ai.AI_getExtraGoldTarget());
}

TEST(the_ai_picks_the_most_valuable_civics_that_it_can_afford)
{
	CvPlayerAI& ai = newAIGame();
	const std::vector<CivicTypes> wanted = civicsWith(ai, {"CIVIC_ORGANIZED_RELIGION", "CIVIC_STANDING_ARMY"});
	std::vector<int> gain(wanted.size(), 0);
	gain[GC.getCivicInfo(type<CivicTypes>("CIVIC_ORGANIZED_RELIGION")).getCivicOptionType()] = 50;
	gain[GC.getCivicInfo(type<CivicTypes>("CIVIC_STANDING_ARMY")).getCivicOptionType()] = 30;
	const int one = cost(ai, {"CIVIC_ORGANIZED_RELIGION"});

	std::vector<CivicTypes> civics = wanted;
	const int both = ai.AI_selectCivicChanges(civics, gain, 2 * one);
	CHECK(civics == wanted);
	civics = wanted;
	const int best = ai.AI_selectCivicChanges(civics, gain, 2 * one - 1);
	CHECK(civics == civicsWith(ai, {"CIVIC_ORGANIZED_RELIGION"}));
	CHECK(0 < best && best < both);
	civics = wanted;
	CHECK_EQUAL(0, ai.AI_selectCivicChanges(civics, gain, one - 1));
	CHECK(civics == civicsWith(ai, {}));
}

TEST(the_ai_leaves_out_civics_that_are_not_worth_their_price)
{
	CvPlayerAI& ai = newAIGame();
	std::vector<CivicTypes> civics = civicsWith(ai, {"CIVIC_ORGANIZED_RELIGION", "CIVIC_STANDING_ARMY"});
	std::vector<int> gain(civics.size(), 0);
	gain[GC.getCivicInfo(type<CivicTypes>("CIVIC_ORGANIZED_RELIGION")).getCivicOptionType()] = 50;
	CHECK(ai.AI_selectCivicChanges(civics, gain, 100000) > 0);
	CHECK(civics == civicsWith(ai, {"CIVIC_ORGANIZED_RELIGION"}));
}

TEST(the_ai_keeps_its_ideology_until_a_reform)
{
	CvPlayerAI& ai = newAIGame();
	unlockLiberalCivics(ai);
	const std::vector<CivicTypes> wanted = civicsWith(ai, LIBERAL_CIVICS);
	CHECK(!ai.canAdoptIdeology(IDEOLOGY_LIBERALISM));
	std::vector<int> gain(wanted.size(), 50);
	std::vector<CivicTypes> civics = wanted;
	const int withoutReform = ai.AI_selectCivicChanges(civics, gain, 100000);
	CHECK(withoutReform > 0); // Some of the civics are still possible
	CHECK(civics != wanted);
	CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, ai.computeIdeologyFromCivics(&civics[0]));

	ai.changeGoldenAgeTurns(5);
	civics = wanted;
	CHECK_EQUAL(withoutReform, ai.AI_selectCivicChanges(civics, gain, 100000));
	CHECK(civics != wanted);

	ai.setHasFreeCivicChange(true);
	civics = wanted;
	CHECK(ai.AI_selectCivicChanges(civics, gain, 0) > withoutReform);
	CHECK(civics == wanted);
}

TEST(the_ai_values_a_reform_only_when_civic_changes_cost_gold)
{
	CvPlayerAI& ai = newAIGame();
	CHECK(ai.AI_freeCivicChangeValue() > 0);
	ai.processBuilding(type<BuildingTypes>("BUILDING_CRISTO_REDENTOR"), 1, GC.getMap().plot(5, 5)->area());
	CHECK_EQUAL(0, ai.AI_freeCivicChangeValue());
}

TEST(the_ai_uses_a_reform_without_any_gold)
{
	CvPlayerAI& ai = newAIGame();
	const std::vector<CivicTypes> before = civicsWith(ai, {});
	ai.setHasFreeCivicChange(true);
	thinkAboutCivics(ai);
	CHECK(before != civicsWith(ai, {}));
	CHECK(!ai.hasFreeCivicChange());
	CHECK_EQUAL(0, ai.getGold());
}

TEST(the_ai_values_free_civic_changes_only_once)
{
	CvPlayerAI& ai = newAIGame();
	const CivicOptionTypes military = (CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_STANDING_ARMY")).getCivicOptionType();
	const CivicOptionTypes religion = (CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_ORGANIZED_RELIGION")).getCivicOptionType();
	const int value = ai.AI_freeCivicOptionValue(military);
	CHECK(value > 0);
	ai.processBuilding(type<BuildingTypes>("BUILDING_PENTAGON"), 1, GC.getMap().plot(5, 5)->area());
	CHECK_EQUAL(0, ai.AI_freeCivicOptionValue(military));
	CHECK_EQUAL(value, ai.AI_freeCivicOptionValue(religion));
}
