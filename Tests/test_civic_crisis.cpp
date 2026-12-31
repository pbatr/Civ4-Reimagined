// The rules of the civic overhaul: civics change how fast instability grows, historic combinations fit together,
// and Autocracy becomes stronger in later eras. CIVIC_OVERHAUL_PLAN.md explains the design.
#include "Testing.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static const CvCivicInfo& civic(const char* name) { return GC.getCivicInfo(type<CivicTypes>(name)); }

static void adopt(CvPlayer& p, const std::vector<const char*>& names)
{
	for (const char* name : names)
		p.setCivics((CivicOptionTypes)civic(name).getCivicOptionType(), type<CivicTypes>(name));
}

static void newGame()
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	for (int i = 0; i < 2; i++)
		player(i).resetInstabilityProgress();
}

static const std::vector<const char*> PALACE = {"CIVIC_DYNASTICISM", "CIVIC_DIRECT_RULE", "CIVIC_SLAVERY", "CIVIC_REDISTRIBUTION", "CIVIC_PANTHEON", "CIVIC_MILITIA"};
static const std::vector<const char*> LIBERAL = {"CIVIC_REPUBLIC", "CIVIC_REPRESENTATION", "CIVIC_INDIVIDUALISM", "CIVIC_FREE_MARKET", "CIVIC_SECULARISM", "CIVIC_STANDING_ARMY"};

TEST(historic_combinations_have_their_ideology_and_their_weak_spot)
{
	newGame();
	const struct { std::vector<const char*> civics; IdeologyTypes ideology; int political, economic, health; } combinations[] = {
		{PALACE, IDEOLOGY_AUTHORITARIANISM, 10, 0, -25},
		{{"CIVIC_AUTOCRACY", "CIVIC_DIRECT_RULE", "CIVIC_SLAVERY", "CIVIC_RECIPROCITY", "CIVIC_PANTHEON", "CIVIC_WARRIOR_CODE"}, IDEOLOGY_AUTHORITARIANISM, 45, -25, 0},
		{{"CIVIC_DYNASTICISM", "CIVIC_BUREAUCRACY", "CIVIC_CASTE_SYSTEM", "CIVIC_REDISTRIBUTION", "CIVIC_SCHOLASTICISM", "CIVIC_STANDING_ARMY"}, IDEOLOGY_AUTHORITARIANISM, -30, 0, -25},
		{{"CIVIC_DYNASTICISM", "CIVIC_VASSALAGE", "CIVIC_MANORIALISM", "CIVIC_GUILDS", "CIVIC_ORGANIZED_RELIGION", "CIVIC_LEVY_ARMIES"}, IDEOLOGY_AUTHORITARIANISM, 5, -15, -20},
		{{"CIVIC_DYNASTICISM", "CIVIC_ABSOLUTISM", "CIVIC_SLAVERY", "CIVIC_MERCANTILISM", "CIVIC_FANATICISM", "CIVIC_STANDING_ARMY"}, IDEOLOGY_AUTHORITARIANISM, 40, 0, 0},
		{LIBERAL, IDEOLOGY_LIBERALISM, -40, 40, 0},
		{{"CIVIC_ONE_PARTY_STATE", "CIVIC_TOTALITARIANISM", "CIVIC_COLLECTIVISM", "CIVIC_CENTRAL_PLANNING", "CIVIC_STATE_ATHEISM", "CIVIC_CONSCRIPTION"}, IDEOLOGY_COMMUNISM, -45, -40, 30},
		{{"CIVIC_ONE_PARTY_STATE", "CIVIC_TOTALITARIANISM", "CIVIC_COLLECTIVISM", "CIVIC_MERCANTILISM", "CIVIC_FANATICISM", "CIVIC_CONSCRIPTION"}, IDEOLOGY_AUTHORITARIANISM, -25, -15, 0},
		{{"CIVIC_AUTOCRACY", "CIVIC_TOTALITARIANISM", "CIVIC_COLLECTIVISM", "CIVIC_MERCANTILISM", "CIVIC_FANATICISM", "CIVIC_CONSCRIPTION"}, IDEOLOGY_AUTHORITARIANISM, -5, -15, 0}};
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		GET_TEAM((TeamTypes)0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
	for (const auto& combination : combinations)
	{
		CHECK_EQUAL(6, (int)combination.civics.size());
		adopt(player(0), combination.civics);
		std::vector<CivicTypes> civics;
		for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
			civics.push_back(player(0).getCivics((CivicOptionTypes)i));
		CHECK_EQUAL(combination.ideology, player(0).computeIdeologyFromCivics(&civics[0]));
		CHECK_EQUAL(combination.political, player(0).getInstabilityModifier(CRISIS_POLITICAL));
		CHECK_EQUAL(combination.economic, player(0).getInstabilityModifier(CRISIS_ECONOMIC));
		CHECK_EQUAL(combination.health, player(0).getInstabilityModifier(CRISIS_HEALTH));
	}
}

// Many sources only add one point, so nothing may get lost by rounding.
TEST(civics_change_how_fast_each_kind_of_instability_grows)
{
	newGame();
	adopt(player(0), LIBERAL);
	player(0).resetInstabilityProgress();
	for (int i = 0; i < 10; i++)
	{
		player(0).changePoliticalInstabilityProgress(1, "test");
		player(0).changeEconomicInstabilityProgress(1, "test");
		player(0).changeHealthInstabilityProgress(1, "test");
	}
	CHECK_EQUAL(6, player(0).getPoliticalInstabilityProgress());
	CHECK_EQUAL(14, player(0).getEconomicInstabilityProgress());
	CHECK_EQUAL(10, player(0).getHealthInstabilityProgress());
	CHECK_EQUAL(30, player(0).getInstabilityProgress());

	// Civics don't make it easier or harder to lose instability.
	player(0).changePoliticalInstabilityProgress(-6, "test");
	CHECK_EQUAL(0, player(0).getPoliticalInstabilityProgress());

	// A crisis also clears the fractions.
	player(0).changePoliticalInstabilityProgress(1, "test");
	player(0).resetInstabilityProgress();
	player(0).changePoliticalInstabilityProgress(1, "test");
	CHECK_EQUAL(0, player(0).getPoliticalInstabilityProgress());
}

TEST(civics_cannot_prevent_crises)
{
	newGame();
	adopt(player(0), {"CIVIC_REPUBLIC", "CIVIC_TOTALITARIANISM", "CIVIC_CASTE_SYSTEM", "CIVIC_CENTRAL_PLANNING", "CIVIC_SECULARISM", "CIVIC_CONSCRIPTION"});
	CHECK_EQUAL(-75, player(0).getCivicInstabilitySum(CRISIS_POLITICAL));
	CHECK_EQUAL(-50, player(0).getInstabilityModifier(CRISIS_POLITICAL));
	player(0).resetInstabilityProgress();
	player(0).changePoliticalInstabilityProgress(10, "test");
	CHECK_EQUAL(5, player(0).getPoliticalInstabilityProgress());
}

TEST(autocracy_grows_with_the_eras)
{
	newGame();
	CvPlayerAI& china = player(0);
	CvCity* city = china.initCity(5, 5, true, true);
	for (int i = 0; i < 10; i++)
		china.initUnit(type<UnitTypes>("UNIT_AXEMAN"), 5, 5);
	const int expected[][2] = {{25, 2}, {35, 3}, {45, 4}, {55, 5}, {65, 6}, {75, 7}};
	const int others = china.getMilitaryProductionModifier() - 25;
	for (int era = 0; era < 6; era++)
	{
		for (int i = 0; i < 6; i++) // modern units, because old ones make nobody happy
			china.initUnit(type<UnitTypes>("UNIT_INFANTRY"), 5, 5);
		china.setCurrentEra((EraTypes)era);
		CHECK_EQUAL(others + expected[era][0], china.getMilitaryProductionModifier());
		CHECK_EQUAL(expected[era][1], city->getMilitaryHappiness());
	}
	adopt(china, {"CIVIC_DYNASTICISM"});
	CHECK_EQUAL(others, china.getMilitaryProductionModifier());
	CHECK_EQUAL(0, city->getMilitaryHappiness());
	adopt(china, {"CIVIC_AUTOCRACY"});
	CHECK_EQUAL(7, city->getMilitaryHappiness());

	// The city notices when the troops leave, however many eras have passed.
	china.killUnits();
	CHECK_EQUAL(0, city->getMilitaryHappiness());
}

TEST(only_secular_civs_accept_new_religions_calmly)
{
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	for (const char* name : {"CIVIC_PANTHEON", "CIVIC_ORGANIZED_RELIGION", "CIVIC_SECULARISM"})
	{
		newGame();
		CvCity* city = player(0).initCity(5, 5, true, true);
		adopt(player(0), {"CIVIC_DYNASTICISM", "CIVIC_CASTE_SYSTEM", name});
		adopt(player(0), {"CIVIC_BUREAUCRACY"});
		player(0).resetInstabilityProgress();
		int points = 0;
		for (int i = 0; i < 10; i++)
		{
			city->setHasReligion(religion, true, false, false);
			city->setHasReligion(religion, false, false, false);
		}
		points = player(0).getPoliticalInstabilityProgress();
		CHECK_EQUAL(name == std::string("CIVIC_SECULARISM") ? 0 : 7, points); // -30% from the other civics
	}
}

TEST(the_ai_fears_the_kind_of_crisis_that_comes_next)
{
	newGame();
	CvPlayerAI& france = player(1);
	CvCity* city = france.initCity(5, 5, true, true);
	city->setPopulation(10);
	for (int i = 0; i < NUM_CITY_PLOTS; i++)
		city->changeBaseYieldRate(YIELD_COMMERCE, 5);
	const CivicTypes republic = type<CivicTypes>("CIVIC_REPUBLIC"), cityStates = type<CivicTypes>("CIVIC_CITY_STATES"), freeMarket = type<CivicTypes>("CIVIC_FREE_MARKET"), pantheon = type<CivicTypes>("CIVIC_PANTHEON");
	int calm = france.AI_civicInstabilityValue(republic);
	CHECK(calm > 0);
	CHECK(france.AI_civicInstabilityValue(cityStates) < 0);
	CHECK(france.AI_civicInstabilityValue(freeMarket) < 0);
	CHECK_EQUAL(0, france.AI_civicInstabilityValue(pantheon));
	CHECK_EQUAL(0, france.AI_civicInstabilityValue(france.getCivics(type<CivicOptionTypes>("CIVICOPTION_GOVERNMENT"))));
	france.changePoliticalInstabilityProgress(france.getInstabilityThreshold() / 2, "test");
	CHECK(france.AI_civicInstabilityValue(republic) > calm);
	france.resetInstabilityProgress();
	france.changeEconomicInstabilityProgress(france.getInstabilityThreshold() / 2, "test");
	CHECK(france.AI_civicInstabilityValue(republic) < calm);
}

TEST(players_see_what_civics_do_to_instability)
{
	newGame();
	const auto help = [](const char* name)
	{
		CvWStringBuffer text;
		GAMETEXT.parseCivicInfo(text, type<CivicTypes>(name), false, true, true);
		return std::wstring(text.getCString());
	};
	const auto contains = [&](const char* name, const char* key, int value) { return help(name).find(gDLL->getText(key, value).GetCString()) != std::wstring::npos; };
	CHECK(contains("CIVIC_FREE_MARKET", "TXT_KEY_CIVIC_ECONOMIC_INSTABILITY", 25));
	CHECK(contains("CIVIC_CENTRAL_PLANNING", "TXT_KEY_CIVIC_ECONOMIC_INSTABILITY", -25));
	CHECK(contains("CIVIC_CENTRAL_PLANNING", "TXT_KEY_CIVIC_HEALTH_INSTABILITY", 30));
	CHECK(contains("CIVIC_REPUBLIC", "TXT_KEY_CIVIC_POLITICAL_INSTABILITY", -25));
	CHECK(contains("CIVIC_SECULARISM", "TXT_KEY_CIVIC_NO_RELIGION_INSTABILITY", 0));
	CHECK(!contains("CIVIC_PANTHEON", "TXT_KEY_CIVIC_POLITICAL_INSTABILITY", 0));
	CHECK(contains("CIVIC_AUTOCRACY", "TXT_KEY_CIVIC_MILITARY_PRODUCTION", 25));
}
