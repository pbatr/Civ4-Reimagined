#include "engine/HumanPlayer.h"

// In the advanced start, players buy cities, units and so on. Taking something back must return what it has cost.
static int buyAndReturn(CvPlayer& player, AdvancedStartActionTypes action, const CvPlot* plot, int data, const std::string& what)
{
	const int before = player.getAdvancedStartPoints();
	player.doAdvancedStartAction(action, plot->getX(), plot->getY(), data, true);
	const int price = before - player.getAdvancedStartPoints();
	if (price == 0)
		return 0; // not possible here
	CHECK(price > 0);
	checkTotals(what);
	player.doAdvancedStartAction(action, plot->getX(), plot->getY(), data, false);
	if (player.getAdvancedStartPoints() != before)
		failTest(__FILE__, __LINE__, what + " costs " + std::to_string(price) + ", but returns " + std::to_string(price - before + player.getAdvancedStartPoints()));
	checkTotals(what + ", returned");
	return 1;
}

static void checkAdvancedStart(const char* era, int seed, bool roads)
{
	startGame(era, seed);
	GC.getGame().setOption(GAMEOPTION_ADVANCED_START, true);
	playTurns(3);
	HumanPlayer human(seed);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	player.setAdvancedStartPoints(100000);
	const CvCity* capital = player.getCapitalCity();
	int bought[ADVANCEDSTARTACTION_AUTOMATE] = {};
	for (int i = 0; i < 25; i++)
	{
		const CvPlot* plot = plotXY(capital->getX(), capital->getY(), i % 5 - 2, i / 5 - 2);
		if (!plot)
			continue;
		const std::string where = " at " + std::to_string(i);
		for (int j = 0; j < GC.getNumImprovementInfos(); j++)
			if (plot->getImprovementType() == NO_IMPROVEMENT && !plot->isCity())
				bought[ADVANCEDSTARTACTION_IMPROVEMENT] += buyAndReturn(player, ADVANCEDSTARTACTION_IMPROVEMENT, plot, j, GC.getImprovementInfo((ImprovementTypes)j).getType() + where);
		for (int j = 0; j < GC.getNumRouteInfos(); j++)
			if (!plot->isRoute() && !plot->isCity())
				bought[ADVANCEDSTARTACTION_ROUTE] += buyAndReturn(player, ADVANCEDSTARTACTION_ROUTE, plot, j, GC.getRouteInfo((RouteTypes)j).getType() + where);
	}
	CvPlot* home = capital->plot();
	while (CvUnit* unit = home->getUnitByIndex(0))
	{
		CvSelectionGroup* group = unit->getGroup();
		unit->kill(false); // a returned unit could be one that was already there
		group->doDelayedDeath();
	}
	for (int j = 0; j < GC.getNumUnitInfos(); j++)
		bought[ADVANCEDSTARTACTION_UNIT] += buyAndReturn(player, ADVANCEDSTARTACTION_UNIT, home, j, GC.getUnitInfo((UnitTypes)j).getType());
	player.getCapitalCity()->setCulture((PlayerTypes)0, 0, true, true);
	for (int j = 0; j < GC.getNumBuildingInfos(); j++)
		bought[ADVANCEDSTARTACTION_BUILDING] += buyAndReturn(player, ADVANCEDSTARTACTION_BUILDING, home, j, GC.getBuildingInfo((BuildingTypes)j).getType());
	player.getCapitalCity()->setPopulation(std::max(8, home->getPlotCity()->getPopulation())); // Cities can't be made smaller than at the start.
	bought[ADVANCEDSTARTACTION_POP] += buyAndReturn(player, ADVANCEDSTARTACTION_POP, home, -1, "population");
	bought[ADVANCEDSTARTACTION_CULTURE] += buyAndReturn(player, ADVANCEDSTARTACTION_CULTURE, home, -1, "culture");
	for (int j = 0; j < GC.getNumTechInfos(); j++)
		bought[ADVANCEDSTARTACTION_TECH] += buyAndReturn(player, ADVANCEDSTARTACTION_TECH, home, j, GC.getTechInfo((TechTypes)j).getType());
	for (int j = 0; j < GC.getMap().numPlots(); j++)
	{
		bought[ADVANCEDSTARTACTION_CITY] += buyAndReturn(player, ADVANCEDSTARTACTION_CITY, GC.getMap().plotByIndex(j), -1, "city at " + std::to_string(j));
		bought[ADVANCEDSTARTACTION_VISIBILITY] += buyAndReturn(player, ADVANCEDSTARTACTION_VISIBILITY, GC.getMap().plotByIndex(j), -1, "visibility at " + std::to_string(j));
	}
	if (getenv("SHOW_TURNS"))
		for (int j = 0; j < ADVANCEDSTARTACTION_AUTOMATE; j++)
			printf("%d: %d\n", j, bought[j]);
	for (int action : {ADVANCEDSTARTACTION_UNIT, ADVANCEDSTARTACTION_IMPROVEMENT, ADVANCEDSTARTACTION_CITY, ADVANCEDSTARTACTION_BUILDING, ADVANCEDSTARTACTION_POP, ADVANCEDSTARTACTION_CULTURE, ADVANCEDSTARTACTION_TECH, ADVANCEDSTARTACTION_VISIBILITY})
		CHECK_USUAL(bought[action] > 0);
	CHECK_USUAL(roads == (bought[ADVANCEDSTARTACTION_ROUTE] > 0));
	player.doAdvancedStartAction(ADVANCEDSTARTACTION_EXIT, home->getX(), home->getY(), -1, true);
	human.playTurns(2, 5);
}

TEST(advanced_start_in_the_ancient_era) { checkAdvancedStart("ERA_ANCIENT", 3, false); }
TEST(advanced_start_in_the_renaissance) { checkAdvancedStart("ERA_RENAISSANCE", 5, true); }

// The AI spends its points by itself.
static void checkAdvancedStartOfTheAI(const char* era, int seed, int points, MapKind mapKind)
{
	startGame(era, seed, mapKind);
	GC.getGame().setOption(GAMEOPTION_ADVANCED_START, true);
	for (int i = 0; i < 4; i++)
	{
		GET_PLAYER((PlayerTypes)i).killUnits();
		GET_PLAYER((PlayerTypes)i).setAdvancedStartPoints(points);
	}
	int units = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		player.AI_doAdvancedStart(true);
		if (getenv("SHOW_TURNS"))
			printf("player %d: %d cities, %d people, %d units, %d points left\n", i, player.getNumCities(), player.getTotalPopulation(), player.getNumUnits(), player.getAdvancedStartPoints());
		CHECK_USUAL(player.getNumCities() > 0); // Not every starting position has room for a city.
		units += player.getNumUnits();
		CHECK(player.getAdvancedStartPoints() >= 0);
		CHECK_USUAL(player.getAdvancedStartPoints() < points);
		checkTotals("advanced start of player " + std::to_string(i));
	}
	for (int i = 0; i < 4; i++)
		GET_PLAYER((PlayerTypes)i).doAdvancedStartAction(ADVANCEDSTARTACTION_EXIT, -1, -1, -1, true);
	CHECK(units > 0);
	playTurns(5);
	checkTotals("five turns later");
}

TEST(advanced_start_of_the_ai_in_the_ancient_era) { checkAdvancedStartOfTheAI("ERA_ANCIENT", 3, 600, ONE_CONTINENT); }
TEST(advanced_start_of_the_ai_in_the_renaissance) { checkAdvancedStartOfTheAI("ERA_RENAISSANCE", 5, 3000, ISLANDS); }
