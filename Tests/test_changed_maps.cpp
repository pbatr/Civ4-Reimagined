#include "engine/WholeGame.h"

// In the WorldBuilder, land can become sea and the other way round at any time. Everything has to be right afterwards.

static void countPlots(const std::string& when)
{
	CvMap& map = GC.getMap();
	int land = 0, owned = 0;
	std::vector<int> resources(GC.getNumBonusInfos()), onLand(GC.getNumBonusInfos());
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot& plot = *map.plotByIndex(i);
		land += !plot.isWater();
		owned += plot.isOwned();
		if (plot.getBonusType() != NO_BONUS)
		{
			resources[plot.getBonusType()]++;
			onLand[plot.getBonusType()] += !plot.isWater();
		}
		CHECK_EQUAL(plot.isWater(), plot.area()->isWater());
	}
	const bool right = land == map.getLandPlots() && owned == map.getOwnedPlots();
	if (!right)
		failTest(__FILE__, __LINE__, when + ": " + std::to_string(map.getLandPlots()) + " plots of land instead of " + std::to_string(land) + ", " + std::to_string(map.getOwnedPlots()) + " owned plots instead of " + std::to_string(owned));
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
	{
		CHECK_EQUAL(resources[i], map.getNumBonuses((BonusTypes)i));
		CHECK_EQUAL(onLand[i], map.getNumBonusesOnLand((BonusTypes)i));
	}
}

static void changeMap(const char* era, int seed, MapKind kind, int changes)
{
	startGame(era, seed, kind);
	playTurns(4);
	CvMap& map = GC.getMap();
	CvRandom dice;
	dice.init(seed);
	for (int round = 0; round < 6; round++)
	{
		for (int i = 0; i < changes; i++)
		{
			CvPlot* plot = map.plotByIndex(dice.get((unsigned short)map.numPlots()));
			if (plot->isCity())
				continue;
			const PlotTypes kinds[] = {PLOT_OCEAN, PLOT_LAND, PLOT_HILLS, PLOT_PEAK, PLOT_OCEAN, PLOT_LAND};
			plot->setPlotType(kinds[dice.get(6)], true, true);
		}
		for (int i = 0; i < MAX_TEAMS; i++) // The AI has no plans for new continents before its next turn.
			if (GET_TEAM((TeamTypes)i).isAlive())
				GET_TEAM((TeamTypes)i).AI_updateAreaStragies(false);
		checkTotals("after changes of the map, round " + std::to_string(round));
		countPlots("after changes of the map");
		playTurns(2);
		checkTotals("two turns later, round " + std::to_string(round));
		countPlots("two turns later");
	}
}

TEST(land_and_sea_can_change_in_a_renaissance_game) { changeMap("ERA_RENAISSANCE", 3, ONE_CONTINENT, 25); }
TEST(land_and_sea_can_change_in_a_modern_game) { changeMap("ERA_MODERN", 4, ISLANDS, 25); }

TEST(saved_games_know_the_changed_map)
{
	changeMap("ERA_RENAISSANCE", 5, ISLANDS, 40);
	SavedGame middle, first, second;
	saveGame(middle);
	playTurns(4);
	saveGame(first);
	loadGame(middle);
	checkTotals("after loading a changed map");
	playTurns(4);
	saveGame(second);
	checkEqual(first, second, "a loaded game with a changed map");
}

// The Statue of Liberty increases the trade of its continent. While the map numbers its continents anew, the cities have none for a moment.
TEST(land_can_change_with_the_statue_of_liberty)
{
	startGame("ERA_MODERN", 11);
	playTurns(4);
	CvMap& map = GC.getMap();
	std::vector<CvCity*> separated;
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		player.changeIdeologyInfluence(IDEOLOGY_LIBERALISM, 1000); // the statue needs it
		player.updateIdeology();
		CvCity* capital = player.getCapitalCity();
		capital->setNumRealBuilding(type<BuildingTypes>("BUILDING_STATUE_OF_LIBERTY"), 1);
		int loop;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			if (city != capital && city->area() == capital->area() && city->getTradeCity(0))
			{
				city->changeTradeRouteModifier(10000); // so that a few percent of it are not rounded to nothing
				separated.push_back(city);
				break;
			}
	}
	CHECK_USUAL(separated.size() >= 2);

	for (CvCity* city : separated)
		CHECK(city->getTradeYield(YIELD_FOOD) > 0);

	// The other city gets an island of its own.
	for (CvCity* city : separated)
		for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
			if (CvPlot* plot = plotDirection(city->getX(), city->getY(), (DirectionTypes)i))
				plot->setPlotType(PLOT_OCEAN, false, false);
	map.recalculateAreas();
	for (CvCity* city : separated)
	{
		CHECK_EQUAL(1, city->area()->getNumTiles());
		const int trade[] = {city->getTradeYield(YIELD_FOOD), city->getTradeYield(YIELD_COMMERCE)};
		GET_PLAYER(city->getOwner()).updateTradeRoutes();
		CHECK_EQUAL(city->getTradeYield(YIELD_FOOD), trade[0]);
		CHECK_EQUAL(city->getTradeYield(YIELD_COMMERCE), trade[1]);
		CHECK_EQUAL(0, city->getTradeYield(YIELD_FOOD));
	}
}

// The Great Dam gives clean power to its continent, also after the map has numbered its continents anew.
TEST(land_can_change_with_the_great_dam)
{
	startGame("ERA_MODERN", 7);
	playTurns(4);
	CvMap& map = GC.getMap();
	CvPlayer& player = GET_PLAYER((PlayerTypes)1);
	CHECK_USUAL(player.getNumCities() > 2);
	int loop;
	for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		city->changePowerCount(1, true);
	for (CvCity* owner = player.firstCity(&loop); owner; owner = player.nextCity(&loop))
	{
		CHECK(owner->getPowerBadHealth() < 0);
		owner->setNumRealBuilding(type<BuildingTypes>("BUILDING_GREAT_DAM"), 1);
		map.recalculateAreas();
		int second;
		for (CvCity* city = player.firstCity(&second); city; city = player.nextCity(&second))
			CHECK_EQUAL(0, city->getPowerBadHealth());
		owner->setNumRealBuilding(type<BuildingTypes>("BUILDING_GREAT_DAM"), 0);
	}
}

// Wonders also help the other members of the team. They don't lose that when the map numbers its continents anew.
TEST(partners_keep_the_wonders_when_land_changes)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	startGame("ERA_CLASSICAL", 8, ONE_CONTINENT, rules);
	playTurns(4);
	const BuildingTypes wall = type<BuildingTypes>("BUILDING_GREAT_WALL");
	CvCity* city = GET_PLAYER((PlayerTypes)0).getCapitalCity();
	CvPlayer* partner = NULL;
	for (int i = 1; i < MAX_CIV_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive() && GET_PLAYER((PlayerTypes)i).getTeam() == city->getTeam())
			partner = &GET_PLAYER((PlayerTypes)i);
	CHECK(partner != NULL);
	city->setNumRealBuilding(wall, 1);
	checkTotals("with the wall");
	const int modifier = city->area()->getDistanceMaintenanceModifier(partner->getID());
	CHECK(modifier < 0);
	GC.getMap().recalculateAreas();
	CHECK_EQUAL(modifier, city->area()->getDistanceMaintenanceModifier(partner->getID()));
	checkTotals("after the continents were numbered anew");
	city->setNumRealBuilding(wall, 0);
	checkTotals("without the wall");
	CHECK(!city->area()->isBorderObstacle(city->getTeam()));
	CHECK_EQUAL(0, city->area()->getDistanceMaintenanceModifier(partner->getID()));
}
