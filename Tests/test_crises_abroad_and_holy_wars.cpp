// A Republic builds up trust, citizens flee from crises to civs with Individualism, and Fanaticism is made for holy wars.
#include "Testing.h"
#include "engine/MemoryStream.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM(player(i).getTeam()); }

static void adopt(int owner, const char* civic)
{
	player(owner).setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>(civic)).getCivicOptionType(), type<CivicTypes>(civic));
}

static CvCity* foundCity(int owner, int x, int y, int population, int happiness)
{
	player(owner).found(x, y);
	CvCity* city = GC.getMap().plot(x, y)->getPlotCity();
	if (city == NULL)
		throw std::runtime_error("no city was founded");
	city->setPopulation(population);
	city->changeExtraHappiness(happiness);
	return city;
}

static void startCrisis(int owner)
{
	player(owner).changePoliticalInstabilityProgress(1000000, "test");
	player(owner).checkInstabilityProgressThreshold();
	CHECK(player(owner).isCrisis());
}

static void waitForTrust(int owner, int percent)
{
	for (int i = 0; i < percent * player(owner).getTurnsPerTrust(); i++)
		player(owner).doTrust();
}

// -------- Republic --------

TEST(trust_in_a_republic_grows_up_to_a_limit)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvCity* city = foundCity(0, 5, 10, 3, 20);
	city->changeBaseYieldRate(YIELD_COMMERCE, 200);
	waitForTrust(0, 5);
	CHECK_EQUAL(0, player(0).getTrustModifier()); // only with the civic

	adopt(0, "CIVIC_REPUBLIC");
	const int modifier = city->getBaseYieldRateModifier(YIELD_COMMERCE), commerce = city->getYieldRate(YIELD_COMMERCE), research = city->getCommerceRateTimes100(COMMERCE_RESEARCH);
	for (int i = 1; i < player(0).getTurnsPerTrust(); i++)
		player(0).doTrust();
	CHECK_EQUAL(0, player(0).getTrustModifier());
	player(0).doTrust();
	CHECK_EQUAL(1, player(0).getTrustModifier());
	waitForTrust(0, 9);
	CHECK_EQUAL(10, player(0).getTrustModifier());
	CHECK_EQUAL(modifier + 10, city->getBaseYieldRateModifier(YIELD_COMMERCE));
	CHECK(city->getYieldRate(YIELD_COMMERCE) >= commerce + 20);
	CHECK(city->getCommerceRateTimes100(COMMERCE_RESEARCH) + city->getCommerceRateTimes100(COMMERCE_GOLD) > research);
	waitForTrust(0, 50);
	CHECK_EQUAL(20, player(0).getTrustModifier());
	CHECK_EQUAL(modifier + 20, city->getBaseYieldRateModifier(YIELD_COMMERCE));

	adopt(0, "CIVIC_DYNASTICISM");
	CHECK_EQUAL(0, player(0).getTrustModifier());
	CHECK_EQUAL(modifier, city->getBaseYieldRateModifier(YIELD_COMMERCE));
	adopt(0, "CIVIC_REPUBLIC");
	player(0).doTrust();
	CHECK_EQUAL(0, player(0).getTrustModifier()); // it doesn't come back
}

TEST(a_crisis_halves_the_trust)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvCity* city = foundCity(0, 5, 10, 3, 20);
	adopt(0, "CIVIC_REPUBLIC");
	const int modifier = city->getBaseYieldRateModifier(YIELD_COMMERCE);
	waitForTrust(0, 50);
	startCrisis(0);
	CHECK_EQUAL(10, player(0).getTrustModifier());
	CHECK_EQUAL(modifier + 10, city->getBaseYieldRateModifier(YIELD_COMMERCE));
	waitForTrust(0, 5);
	CHECK_EQUAL(10, player(0).getTrustModifier()); // it doesn't grow during a crisis
	player(0).setIsCivilWarCrisis(false);
	waitForTrust(0, 5);
	CHECK_EQUAL(15, player(0).getTrustModifier());
}

TEST(saved_games_keep_the_trust_and_the_city_screen_explains_it)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvCity* city = foundCity(0, 5, 10, 3, 20);
	city->changeBaseYieldRate(YIELD_COMMERCE, 100);
	adopt(0, "CIVIC_REPUBLIC");
	waitForTrust(0, 7);
	player(0).doTrust();
	CvWStringBuffer help; // The function checks that its lines add up to the real value.
	GAMETEXT.setYieldHelp(help, *city, YIELD_COMMERCE);
	CHECK(help.getCString() != NULL);

	MemoryStream saved;
	player(0).write(&saved);
	const int modifier = city->getBaseYieldRateModifier(YIELD_COMMERCE);
	waitForTrust(0, 4);
	CHECK_EQUAL(11, player(0).getTrustModifier());
	saved.Rewind();
	player(0).read(&saved);
	CHECK(saved.AtEnd());
	CHECK_EQUAL(7, player(0).getTrustModifier());
	CHECK_EQUAL(modifier, player(0).getCapitalCity()->getBaseYieldRateModifier(YIELD_COMMERCE));
	for (int i = 1; i < player(0).getTurnsPerTrust(); i++)
		player(0).doTrust();
	CHECK_EQUAL(8, player(0).getTrustModifier()); // the started step is saved as well
}

// -------- Individualism --------

struct Emigration
{
	CvCity *unhappy, *happy, *small, *bestHome, *home, *sadHome;
	Emigration()
	{
		TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE", "CIVILIZATION_GERMANY"});
		happy = foundCity(0, 5, 10, 12, 30);
		unhappy = foundCity(0, 10, 10, 12, -5);
		small = foundCity(0, 15, 10, 3, -5);
		home = foundCity(1, 5, 4, 5, 20);
		bestHome = foundCity(1, 10, 4, 5, 40);
		sadHome = foundCity(1, 15, 4, 5, -20);
		foundCity(2, 5, 16, 5, 50);
		for (int i = 0; i < 3; i++)
			adopt(i, "CIVIC_MANORIALISM");
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++)
				if (i != j)
				{
					team(i).meet((TeamTypes)j, false);
					if (team(i).isAtWar((TeamTypes)j))
						team(i).makePeace((TeamTypes)j);
				}
	}
};

TEST(citizens_flee_from_a_crisis_to_the_happiest_cities_with_individualism)
{
	Emigration e;
	adopt(1, "CIVIC_INDIVIDUALISM");
	const int total = player(0).getTotalPopulation() + player(1).getTotalPopulation(); // 27 citizens, so 2 leave
	const int germans = player(2).getTotalPopulation();
	startCrisis(0);
	CHECK_EQUAL(11, e.unhappy->getPopulation());
	CHECK_EQUAL(11, e.happy->getPopulation());
	CHECK_EQUAL(3, e.small->getPopulation());
	CHECK_EQUAL(6, e.bestHome->getPopulation());
	CHECK_EQUAL(6, e.home->getPopulation());
	CHECK_EQUAL(5, e.sadHome->getPopulation());
	CHECK_EQUAL(total, player(0).getTotalPopulation() + player(1).getTotalPopulation());
	CHECK_EQUAL(germans, player(2).getTotalPopulation());
}

TEST(citizens_stay_when_nobody_welcomes_them)
{
	for (int reason = 0; reason < 4; reason++)
	{
		Emigration e;
		if (reason != 0)
			adopt(1, "CIVIC_INDIVIDUALISM");
		if (reason == 1)
			team(0).declareWar(player(1).getTeam(), false, WARPLAN_TOTAL);
		if (reason == 2)
			startCrisis(1);
		if (reason == 3)
			for (CvCity* city : {e.home, e.bestHome})
				city->changeExtraHappiness(-80);
		const int english = player(0).getTotalPopulation(), french = player(1).getTotalPopulation();
		startCrisis(0);
		CHECK_EQUAL(english, player(0).getTotalPopulation());
		CHECK_EQUAL(french, player(1).getTotalPopulation());
	}
}

// -------- Fanaticism --------

static void startHolyWarGame()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	foundCity(0, 5, 10, 5, 20)->setHasReligion((ReligionTypes)0, true, false, false);
	foundCity(1, 5, 4, 5, 20)->setHasReligion((ReligionTypes)1, true, false, false);
	foundCity(1, 12, 4, 5, 20)->setHasReligion((ReligionTypes)1, true, false, false);
	for (int i = 0; i < 2; i++)
	{
		adopt(i, "CIVIC_ORGANIZED_RELIGION");
		player(i).setLastStateReligion((ReligionTypes)i);
		CHECK_EQUAL(i, player(i).getStateReligion());
	}
	team(0).meet(player(1).getTeam(), false);
}

TEST(nobody_is_tired_of_a_holy_war)
{
	startHolyWarGame();
	if (!team(0).isAtWar(player(1).getTeam()))
		team(0).declareWar(player(1).getTeam(), false, WARPLAN_TOTAL);
	team(0).setWarWeariness(player(1).getTeam(), 50000);
	player(0).updateWarWearinessPercentAnger();
	const int weariness = player(0).getWarWearinessPercentAnger();
	CHECK(weariness > 0);
	CHECK_EQUAL(weariness, player(0).getHolyWarWearinessPercentAnger((ReligionTypes)0)); // what Fanaticism would take away

	adopt(0, "CIVIC_FANATICISM");
	CHECK(player(0).isHolyWarAgainst(player(1).getTeam()));
	CHECK(!player(1).isHolyWarAgainst(player(0).getTeam()));
	CHECK_EQUAL(0, player(0).getWarWearinessPercentAnger());
	CHECK_EQUAL(weariness, player(0).getHolyWarWearinessPercentAnger((ReligionTypes)0));

	for (const ReligionTypes religion : {(ReligionTypes)0, NO_RELIGION}) // the same religion, and no state religion
	{
		player(1).setLastStateReligion(religion);
		player(0).updateWarWearinessPercentAnger();
		CHECK_EQUAL(weariness, player(0).getWarWearinessPercentAnger());
	}
	player(1).setLastStateReligion((ReligionTypes)1);
	player(0).setLastStateReligion(NO_RELIGION); // Fanaticism without a state religion does nothing
	player(0).updateWarWearinessPercentAnger();
	CHECK_EQUAL(weariness, player(0).getWarWearinessPercentAnger());
}

TEST(conquered_cities_convert_in_a_holy_war)
{
	for (const char* civic : {"CIVIC_ORGANIZED_RELIGION", "CIVIC_FANATICISM"})
	{
		startHolyWarGame();
		adopt(0, civic);
		CvPlot* plot = GC.getMap().plot(12, 4);
		player(0).acquireCity(plot->getPlotCity(), true, false, true);
		CHECK_EQUAL(std::string(civic) == "CIVIC_FANATICISM", plot->getPlotCity()->isHasReligion((ReligionTypes)0));
		CHECK(plot->getPlotCity()->isHasReligion((ReligionTypes)1));
	}
}

TEST(peace_with_unbelievers_is_short)
{
	startHolyWarGame();
	const int normal = GC.getGame().getPeaceDealLength();
	CHECK_EQUAL(normal, team(0).getPeaceTreatyLength(player(1).getTeam()));
	adopt(1, "CIVIC_FANATICISM"); // one of both sides is enough
	CHECK_EQUAL(normal / 2, team(0).getPeaceTreatyLength(player(1).getTeam()));
	CHECK_EQUAL(normal / 2, team(1).getPeaceTreatyLength(player(0).getTeam()));

	if (team(0).isAtWar(player(1).getTeam()))
		team(0).makePeace(player(1).getTeam());
	if (!team(0).isForcePeace(player(1).getTeam()))
		team(0).signPeaceTreaty(player(1).getTeam());
	CHECK(team(0).isForcePeace(player(1).getTeam()));
	const int start = GC.getGame().getGameTurn();
	GC.getGame().setGameTurn(start + normal / 2 - 1);
	GC.getGame().verifyDeals();
	CHECK(!team(1).canDeclareWar(player(0).getTeam()));
	GC.getGame().setGameTurn(start + normal / 2);
	GC.getGame().verifyDeals();
	CHECK(team(1).canDeclareWar(player(0).getTeam()));
	CHECK(!team(0).isForcePeace(player(1).getTeam()));
}

// -------- The AI --------

TEST(the_ai_values_the_new_rules)
{
	startHolyWarGame();
	if (!team(0).isAtWar(player(1).getTeam()))
		team(0).declareWar(player(1).getTeam(), false, WARPLAN_TOTAL);
	const CivicTypes fanaticism = type<CivicTypes>("CIVIC_FANATICISM");
	player(0).getCapitalCity()->changeExtraHappiness(-20);
	const int calm = player(0).AI_civicValue(fanaticism);
	team(0).setWarWeariness(player(1).getTeam(), 100000);
	player(0).updateWarWearinessPercentAnger();
	CHECK(player(0).AI_civicValue(fanaticism) > calm);

	player(0).getCapitalCity()->changeExtraHappiness(40);
	player(0).getCapitalCity()->changeBaseYieldRate(YIELD_COMMERCE, 300);
	const CivicTypes republic = type<CivicTypes>("CIVIC_REPUBLIC");
	adopt(0, "CIVIC_REPUBLIC");
	const int young = player(0).AI_civicValue(republic);
	waitForTrust(0, 15);
	CHECK(player(0).AI_civicValue(republic) > young); // it would lose the trust

	team(0).makePeace(player(1).getTeam());
	const CivicTypes individualism = type<CivicTypes>("CIVIC_INDIVIDUALISM");
	const int lonely = player(0).AI_civicValue(individualism);
	GC.getMap().plot(5, 4)->getPlotCity()->setPopulation(200);
	CHECK(player(0).AI_civicValue(individualism) > lonely);
}
