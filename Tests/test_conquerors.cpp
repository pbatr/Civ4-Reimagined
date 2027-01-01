#include "Testing.h"

// What the AI does with the cities that it conquers

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

struct Access : CvGame
{
	static void update(CvGame& game) { (game.*&Access::doUpdateCacheOnTurn)(); }
};

// Player 1 has four cities. Some of them have this percentage of legendary culture, the others nearly none.
static void start(bool culturalVictory, int culturalCities, int percent)
{
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_RENAISSANCE", 24);
	GC.getInitCore().setVictory(type<VictoryTypes>("VICTORY_CULTURAL"), culturalVictory);
	Access::update(GC.getGame());
	CHECK_EQUAL(culturalVictory, GC.getGame().culturalVictoryValid());
	const int culture = GC.getGame().getCultureThreshold((CultureLevelTypes)(GC.getNumCultureLevelInfos() - 1)) / 100 * percent;
	const int places[][2] = {{8, 12}, {4, 12}, {4, 16}, {8, 17}};
	int city = 0;
	for (const auto& place : places)
	{
		player(1).found(place[0], place[1]);
		at(place[0], place[1])->getPlotCity()->setCulture((PlayerTypes)1, city++ < culturalCities ? culture : 1, true, false);
		at(place[0], place[1])->getPlotCity()->setPopulation(3);
	}
	player(2).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), 9, 12); // They have no city yet, and would keep the first one.
	GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
	GET_TEAM((TeamTypes)2).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
}

static bool isRazed(bool culturalVictory, int culturalCities, int percent)
{
	start(culturalVictory, culturalCities, percent);
	player(2).acquireCity(at(8, 12)->getPlotCity(), true, false, true);
	return at(8, 12)->getPlotCity() == NULL;
}

TEST(only_cities_that_the_enemy_needs_for_the_cultural_victory_are_always_razed)
{
	const int needed = GC.getVictoryInfo(type<VictoryTypes>("VICTORY_CULTURAL")).getNumCultureCities();
	CHECK(isRazed(true, needed, 60));
	CHECK(!isRazed(true, needed - 1, 60));
	CHECK(!isRazed(true, needed, 40));
	CHECK(!isRazed(false, needed, 60));
	CHECK(!isRazed(false, needed, 1));
}

static int spoils(bool culturalVictory, int culturalCities, int percent)
{
	start(culturalVictory, culturalCities, percent);
	return GET_TEAM((TeamTypes)2).AI_warSpoilsValue((TeamTypes)1, WARPLAN_TOTAL);
}

TEST(cultural_cities_only_matter_in_wars_if_the_cultural_victory_is_possible)
{
	// 40% and 60% of legendary culture give the same borders, but only the second is more than half.
	for (int cities = 1; cities <= 3; cities++)
	{
		const int usual = spoils(true, cities, 40);
		CHECK(spoils(true, cities, 60) > usual);
		CHECK_EQUAL(usual, spoils(false, cities, 40));
		CHECK_EQUAL(usual, spoils(false, cities, 60));
	}
}

// Nobody wants to be the vassal of a player who then wins by domination. That can't happen if this victory is switched off.
TEST(vassals_only_fear_domination_if_it_is_possible)
{
	for (const bool domination : {true, false})
	{
		TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND", "CIVILIZATION_ROME"}, "ERA_RENAISSANCE", 24);
		GC.getInitCore().setVictory(type<VictoryTypes>("VICTORY_DOMINATION"), domination);
		player(1).found(12, 12);
		player(2).found(16, 12);
		player(3).found(16, 18);
		for (int i = 1; i < 4; i++)
			for (int j = 1; j < i; j++)
				GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
		at(12, 12)->getPlotCity()->setPopulation(20);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (!plot->isWater() && !plot->isOwned())
				plot->setOwner((PlayerTypes)1, false, false);
		}
		for (int i = 0; i < 40; i++)
			player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), 12, 12);
		player(2).AI_setAttitudeExtra((PlayerTypes)1, 50);
		const DenialTypes denial = GET_TEAM((TeamTypes)2).AI_surrenderTrade((TeamTypes)1, 100);
		CHECK_EQUAL(domination ? (int)DENIAL_POWER_YOU : (int)NO_DENIAL, (int)denial);
	}
}

// A weak player who loses a war capitulates, above all if strong neighbours attack as well. Their power was multiplied until the number was too big.
TEST(weak_players_capitulate_to_strong_ones)
{
	for (const int strength : {1000, 30000, 200000})
	{
		TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND", "CIVILIZATION_ROME", "CIVILIZATION_GREECE"}, "ERA_RENAISSANCE", 24);
		GC.getInitCore().setVictory(type<VictoryTypes>("VICTORY_DOMINATION"), false);
		const int places[][2] = {{12, 12}, {16, 12}, {12, 17}, {16, 17}};
		for (int i = 1; i < 5; i++)
			player(i).found(places[i - 1][0], places[i - 1][1]);
		for (int i = 1; i < 5; i++)
		{
			for (int j = 1; j < i; j++)
				GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
			player(i).changePower((i == 2 ? strength / 20 : strength) - player(i).getPower());
		}
		for (int i = 0; i < GC.getMap().numPlots(); i++) // so that they have common borders
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (!plot->isWater() && !plot->isOwned())
				plot->setOwner((PlayerTypes)(i % 5 == 0 ? 1 : i % 5), false, false); // The second player has less than the first.
		}
		player(1).getCapitalCity()->setPopulation(20);
		for (int i = 1; i < 5; i++)
			if (i != 2)
				GET_TEAM((TeamTypes)i).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
		GET_TEAM((TeamTypes)1).AI_changeWarSuccess((TeamTypes)2, 200);
		CHECK_EQUAL((int)NO_DENIAL, (int)GET_TEAM((TeamTypes)2).AI_surrenderTrade((TeamTypes)1, 100));
	}
}

// The AI multiplies this advantage by up to a few hundred. It has to fit into an int even for the biggest army in front of an empty city.
TEST(the_advantage_over_an_empty_city_is_not_too_big)
{
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_MODERN", 24);
	player(1).found(12, 12);
	player(1).killUnits();
	GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
	GET_TEAM((TeamTypes)2).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CvUnit* first = player(2).initUnit(type<UnitTypes>("UNIT_MODERN_ARMOR"), 13, 12);
	for (int i = 1; i < 80; i++)
		player(2).initUnit(type<UnitTypes>("UNIT_MODERN_ARMOR"), 13, 12)->joinGroup(first->getGroup());
	CHECK_EQUAL(80, first->getGroup()->getNumUnits());
	const int advantage = first->getGroup()->AI_compareStacks(at(12, 12), false);
	CHECK(advantage >= 1000);
	CHECK(advantage <= MAX_INT / 1000);
}

// How often an AI razes a small and distant city that it has just conquered, in percent
static int razed(void (*prepare)(CvCity&))
{
	const int games = 100;
	int count = 0;
	for (int i = 0; i < games; i++)
	{
		TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_RENAISSANCE", 24);
		player(1).found(4, 4);
		player(2).found(14, 5);
		player(2).found(17, 12);
		GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
		GET_TEAM((TeamTypes)2).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		for (int j = 0; j < 5; j++)
			player(2).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), 14, 5);
		player(2).setGold(1000);
		at(4, 4)->getPlotCity()->setPopulation(3); // The smallest cities are always destroyed.
		prepare(*at(4, 4)->getPlotCity());
		GC.getGame().getSorenRand().reseed(i * 1000);
		player(2).acquireCity(at(4, 4)->getPlotCity(), true, false, true);
		count += at(4, 4)->getPlotCity() == NULL;
	}
	return count * 100 / games;
}

TEST(valuable_cities_are_rarely_razed)
{
	static const ReligionTypes religion = type<ReligionTypes>("RELIGION_ISLAM");
	static const auto follow = []
	{
		player(2).changeStateReligionCount(1);
		player(2).setLastStateReligion(religion);
		CHECK_EQUAL((int)religion, (int)player(2).getStateReligion());
	};
	const int usual = razed([](CvCity&) {});
	const int believers = razed([](CvCity& city) { city.setHasReligion(religion, true, false, false); follow(); });
	const int shrine = razed([](CvCity& city)
	{
		city.setHasReligion(religion, true, false, false);
		follow();
		CvCity* capital = player(2).getCapitalCity();
		GC.getGame().setHolyCity(religion, capital, false);
		capital->setNumRealBuilding(type<BuildingTypes>("BUILDING_ISLAMIC_SHRINE"), 1);
		CHECK(GET_TEAM((TeamTypes)2).hasShrine(religion));
	});
	const int holy = razed([](CvCity& city) { city.setHasReligion(religion, true, false, false); follow(); GC.getGame().setHolyCity(religion, &city, false); });
	const int wonder = razed([](CvCity& city) { city.setNumRealBuilding(type<BuildingTypes>("BUILDING_STONEHENGE"), 1); });
	const int weak = razed([](CvCity&) { for (int i = 0; i < 40; i++) player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), 8, 8); });
	CHECK(usual > 60 && usual < 95);
	CHECK(believers < usual);
	CHECK(shrine < believers - 20);
	CHECK_EQUAL(0, holy);
	CHECK(wonder < usual - 5);
	CHECK(weak > usual); // They would lose it again.
}

// How close a team is to a city depends on the members who are still alive.
TEST(the_dead_are_not_close_to_anybody)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND", "CIVILIZATION_ROME"}, "ERA_RENAISSANCE", 24, 1, rules);
	const TeamTypes team = player(2).getTeam();
	int fallen = -1;
	for (int i = 0; i < 4; i++)
		if (i != 2 && player(i).getTeam() == team)
			fallen = i;
	CHECK(fallen != -1);
	const int other = fallen == 1 ? 3 : 1;
	player(2).found(14, 8);
	player(other).found(9, 8);
	GET_TEAM(team).meet(player(other).getTeam(), false);
	CvCityAI* city = static_cast<CvCityAI*>(at(9, 8)->getPlotCity());
	const int closeness = city->AI_highestTeamCloseness(team);
	CHECK(closeness > 0);
	player(fallen).setAlive(false);
	CHECK_EQUAL(closeness, city->AI_highestTeamCloseness(team)); // A check of the DLL fails if this asks about somebody who is dead.
}
