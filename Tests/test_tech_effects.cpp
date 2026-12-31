#include "Testing.h"

// Technologies do what their texts promise as soon as they are discovered.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* plotAt(int x, int y) { return GC.getMap().plot(x, y); }
static TechTypes tech(const char* name) { return type<TechTypes>((std::string("TECH_") + name).c_str()); }

static void learn(int learner, const char* name)
{
	CHECK(!team(learner).isHasTech(tech(name)));
	team(learner).setHasTech(tech(name), true, (PlayerTypes)learner, false, false);
}

// Flat land without technologies. Two cities of the first player and one of the second.
static void start()
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_JAPAN"}, "ERA_ANCIENT");
	player(0).found(4, 4);
	player(0).found(4, 12);
	player(1).found(15, 4);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		for (int j = 0; j < 2; j++)
			team(j).setHasTech((TechTypes)i, false, (PlayerTypes)j, false, false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
}

static void flood(int fromX, int toX, int fromY, int toY, const char* terrain)
{
	for (int x = fromX; x <= toX; x++)
		for (int y = fromY; y <= toY; y++)
		{
			plotAt(x, y)->setPlotType(PLOT_OCEAN, false, false);
			plotAt(x, y)->setTerrainType(type<TerrainTypes>(terrain), false, false);
		}
	GC.getMap().recalculateAreas();
}

TEST(sailing_connects_cities_along_the_coast_and_astronomy_across_the_ocean)
{
	for (const bool ocean : {false, true})
	{
		start();
		flood(5, 5, 4, 12, "TERRAIN_COAST");
		if (ocean)
			flood(4, 6, 8, 8, "TERRAIN_OCEAN");
		CvCity *first = plotAt(4, 4)->getPlotCity(), *second = plotAt(4, 12)->getPlotCity();
		CHECK(!first->isConnectedTo(second));
		learn(0, "SAILING");
		CHECK_EQUAL(!ocean, first->isConnectedTo(second));
		learn(0, "ASTRONOMY");
		CHECK(first->isConnectedTo(second));
	}
}

TEST(mathematics_builds_bridges)
{
	start();
	CvPlot *from = plotAt(9, 9), *to = plotAt(10, 9);
	from->setWOfRiver(true, CARDINALDIRECTION_SOUTH);
	CHECK(from->isRiverCrossing(DIRECTION_EAST));
	for (CvPlot* plot : {from, to})
		plot->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	const CvUnit* unit = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 9, 9);
	CHECK_EQUAL(GC.getMOVE_DENOMINATOR(), to->movementCost(unit, from));
	learn(0, "MATHEMATICS");
	CHECK(to->movementCost(unit, from) < GC.getMOVE_DENOMINATOR());
}

TEST(optics_and_satellites_show_more_of_the_map)
{
	start();
	flood(8, 12, 12, 16, "TERRAIN_COAST");
	const CvPlot* water = plotAt(10, 14);
	const int usual = water->seeFromLevel((TeamTypes)0), land = plotAt(8, 8)->seeFromLevel((TeamTypes)0);
	learn(0, "OPTICS");
	CHECK_EQUAL(usual + 1, water->seeFromLevel((TeamTypes)0));
	CHECK_EQUAL(land, plotAt(8, 8)->seeFromLevel((TeamTypes)0));

	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, false, false, NO_TEAM, false);
	CHECK(!team(0).isMapCentering());
	learn(0, "CALENDAR");
	CHECK(team(0).isMapCentering());
	CHECK(!plotAt(18, 18)->isRevealed((TeamTypes)0, false));
	learn(0, "SATELLITES");
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		CHECK(GC.getMap().plotByIndex(i)->isRevealed((TeamTypes)0, false));
}

TEST(workers_get_faster_and_forests_give_more)
{
	start();
	CvUnit* worker = player(0).initUnit(type<UnitTypes>("UNIT_WORKER"), 4, 5);
	const int speed = worker->workRate(true, type<BuildTypes>("BUILD_FARM"));
	learn(0, "STEAM_POWER");
	CHECK_EQUAL(speed * 150 / 100, worker->workRate(true, type<BuildTypes>("BUILD_FARM")));

	CvPlot* forest = plotAt(4, 5);
	forest->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
	const BuildTypes chop = type<BuildTypes>("BUILD_REMOVE_FOREST");
	CvCity* city;
	const int none = forest->getFeatureProduction(chop, (TeamTypes)0, &city);
	CHECK(none > 0);
	learn(0, "MACHINERY");
	const int some = forest->getFeatureProduction(chop, (TeamTypes)0, &city);
	learn(0, "REPLACEABLE_PARTS");
	const int most = forest->getFeatureProduction(chop, (TeamTypes)0, &city);
	CHECK(std::abs(none * 150 / 100 - some) <= 1);
	CHECK(std::abs(none * 300 / 100 - most) <= 2);
}

TEST(crop_rotation_carries_water_and_biology_needs_none)
{
	start();
	const ImprovementTypes farm = type<ImprovementTypes>("IMPROVEMENT_FARM");
	CvPlot *river = plotAt(4, 6), *next = plotAt(5, 6), *far = plotAt(5, 13);
	for (CvPlot* plot : {river, next, far})
		plot->setOwner((PlayerTypes)0, false, false);
	river->setWOfRiver(false, NO_CARDINALDIRECTION);
	plotAt(3, 6)->setWOfRiver(true, CARDINALDIRECTION_SOUTH); // on the western side
	CHECK(river->isFreshWater());
	CHECK(!next->isFreshWater());
	CHECK(river->canHaveImprovement(farm, (PlayerTypes)0));
	river->setImprovementType(farm);
	CHECK(!next->canHaveImprovement(farm, (PlayerTypes)0));
	learn(0, "CROP_ROTATION");
	CHECK(next->canHaveImprovement(farm, (PlayerTypes)0));
	CHECK(!far->canHaveImprovement(farm, (PlayerTypes)0));
	learn(1, "BIOLOGY"); // the wrong player
	CHECK(!far->canHaveImprovement(farm, (PlayerTypes)0));
	learn(0, "BIOLOGY");
	CHECK(far->canHaveImprovement(farm, (PlayerTypes)0));
}

TEST(cities_get_what_technologies_promise)
{
	start();
	CvCity* city = plotAt(4, 4)->getPlotCity();
	const int routes = city->getTradeRoutes(), happiness = city->happyLevel(), health = city->goodHealth();
	learn(0, "CURRENCY");
	CHECK_EQUAL(routes + 1, city->getTradeRoutes());
	learn(0, "CORPORATION");
	CHECK_EQUAL(routes + 2, city->getTradeRoutes());
	const int withRoutes = city->happyLevel();
	CHECK_EQUAL(happiness, withRoutes);
	learn(0, "MASS_MEDIA");
	CHECK_EQUAL(happiness + 1, city->happyLevel());
	CHECK_EQUAL(health, city->goodHealth());

	// The culture slider
	CHECK(!player(0).isCommerceFlexible(COMMERCE_CULTURE));
	learn(0, "DRAMA");
	CHECK(player(0).isCommerceFlexible(COMMERCE_CULTURE));

	// Citizens on the water
	flood(5, 8, 2, 5, "TERRAIN_COAST");
	flood(3, 3, 5, 5, "TERRAIN_COAST");
	CvPlot *coast = plotAt(5, 4), *lake = plotAt(3, 5);
	CHECK(lake->isLake() && !coast->isLake());
	coast->setOwner((PlayerTypes)0, false, false);
	lake->setOwner((PlayerTypes)0, false, false);
	CHECK(!city->canWork(coast));
	learn(0, "FISHING");
	CHECK(city->canWork(coast));
	const int commerce = coast->calculateYield(YIELD_COMMERCE), ofLake = lake->calculateYield(YIELD_COMMERCE);
	learn(0, "SAILING");
	CHECK_EQUAL(commerce + 1, coast->calculateYield(YIELD_COMMERCE));
	CHECK_EQUAL(ofLake, lake->calculateYield(YIELD_COMMERCE));
}

TEST(one_side_needs_the_technology_for_a_treaty)
{
	const struct { const char* name; TradeableItems item; } treaties[] = {{"WRITING", TRADE_OPEN_BORDERS}, {"PRINTING_PRESS", TRADE_MAPS}, {"DEMOCRACY", TRADE_DEFENSIVE_PACT}};
	for (const auto &treaty : treaties)
		for (int learner = 0; learner < 2; learner++)
		{
			start();
			TradeData item;
			setTradeItem(&item, treaty.item, 0);
			CHECK(!player(0).canTradeItem((PlayerTypes)1, item, false));
			CHECK(!player(1).canTradeItem((PlayerTypes)0, item, false));
			learn(learner, treaty.name);
			CHECK(player(0).canTradeItem((PlayerTypes)1, item, false));
			CHECK(player(1).canTradeItem((PlayerTypes)0, item, false));
		}
}
