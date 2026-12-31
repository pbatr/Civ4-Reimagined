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
