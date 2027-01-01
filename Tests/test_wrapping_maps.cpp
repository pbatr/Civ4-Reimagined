#include "engine/WholeGame.h"

// Most maps have no edge in the west and east: whoever leaves on one side comes back on the other one.
// So it must not matter where on such a map everything is: a world that is moved to the side has to give the same numbers.

static const int SIZE = 28;
static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct PlotData
{
	PlotTypes type;
	TerrainTypes terrain;
	FeatureTypes feature;
	int variety;
	BonusTypes bonus;
	CardinalDirectionTypes south, east; // where the river at this side of the plot flows
};

static TestEngine::GameRules wrapping(bool x, bool y)
{
	TestEngine::GameRules rules;
	rules.wrapsX = x;
	rules.wrapsY = y;
	return rules;
}

static std::vector<PlotData> randomWorld(MapKind kind, int seed, const TestEngine::GameRules& rules)
{
	startGame("ERA_ANCIENT", seed, kind, rules);
	std::vector<PlotData> world;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		world.push_back({plot->getPlotType(), plot->getTerrainType(), plot->getFeatureType(), plot->getFeatureVariety(), plot->getBonusType(),
			plot->getRiverWEDirection(), plot->getRiverNSDirection()});
	}
	return world;
}

struct MovedWorld
{
	int dx, dy;
	bool flippedX, flippedY, turned; // turned: north is east and east is north

	CvPlot* at(int x, int y) const
	{
		if (flippedX) x = SIZE - 1 - x;
		if (flippedY) y = SIZE - 1 - y;
		if (turned) std::swap(x, y);
		return GC.getMap().plot((x + dx + SIZE) % SIZE, (y + dy + SIZE) % SIZE);
	}

	// The neighbor that was in this direction
	CvPlot* next(int x, int y, int east, int north) const { return at((x + east + SIZE) % SIZE, (y + north + SIZE) % SIZE); }

	DirectionTypes direction(DirectionTypes old) const
	{
		int x = GC.getPlotDirectionX()[old], y = GC.getPlotDirectionY()[old];
		if (flippedX) x = -x;
		if (flippedY) y = -y;
		if (turned) std::swap(x, y);
		for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
			if (GC.getPlotDirectionX()[i] == x && GC.getPlotDirectionY()[i] == y)
				return (DirectionTypes)i;
		return NO_DIRECTION;
	}

	// A plot only knows the rivers in its south and east.
	void addRiver(int x, int y, CardinalDirectionTypes side, CardinalDirectionTypes flow) const
	{
		if (flow == NO_CARDINALDIRECTION) return;
		CvPlot* plot = at(x, y);
		CvPlot* other = side == CARDINALDIRECTION_SOUTH ? next(x, y, 0, -1) : next(x, y, 1, 0);
		const CardinalDirectionTypes newFlow = getCardinal(direction(cardinalDirectionToDirection(flow)));
		switch (direction(cardinalDirectionToDirection(side)))
		{
			case DIRECTION_SOUTH: plot->setNOfRiver(true, newFlow); break;
			case DIRECTION_NORTH: other->setNOfRiver(true, newFlow); break;
			case DIRECTION_EAST: plot->setWOfRiver(true, newFlow); break;
			default: other->setWOfRiver(true, newFlow);
		}
	}

	static CardinalDirectionTypes getCardinal(DirectionTypes direction)
	{
		return direction == DIRECTION_NORTH ? CARDINALDIRECTION_NORTH : direction == DIRECTION_EAST ? CARDINALDIRECTION_EAST
			: direction == DIRECTION_SOUTH ? CARDINALDIRECTION_SOUTH : CARDINALDIRECTION_WEST;
	}

	void create(const std::vector<PlotData>& world, const TestEngine::GameRules& rules) const
	{
		TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_INCA", "CIVILIZATION_CHINA"}, "ERA_RENAISSANCE", SIZE, 1, rules);
		GC.getGame().setAIAutoPlay(10000);
		GC.getGame().setFinalInitialized(false);
		for (int i = 0; i < SIZE * SIZE; i++)
			at(i % SIZE, i / SIZE)->setPlotType(world[i].type, false, false);
		for (int i = 0; i < SIZE * SIZE; i++)
			at(i % SIZE, i / SIZE)->setTerrainType(world[i].terrain, false, false);
		GC.getMap().recalculateAreas();
		for (int i = 0; i < SIZE * SIZE; i++)
		{
			addRiver(i % SIZE, i / SIZE, CARDINALDIRECTION_SOUTH, world[i].south);
			addRiver(i % SIZE, i / SIZE, CARDINALDIRECTION_EAST, world[i].east);
		}
		for (int i = 0; i < SIZE * SIZE; i++)
		{
			CvPlot* plot = at(i % SIZE, i / SIZE);
			plot->setFeatureType(world[i].feature, world[i].variety);
			plot->setBonusType(world[i].bonus);
		}
		GC.getGame().setFinalInitialized(true);
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++)
				GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		// Three cities for each player, with their surroundings partly on both sides of the edge when dx is 0
		const int columns[] = {0, 9, 19}, rows[] = {4, 13, 22};
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++)
			{
				CvPlot* plot = at(columns[j], rows[i]);
				plot->setPlotType(PLOT_LAND);
				plot->setFeatureType(NO_FEATURE);
				CvCity* city = player(i).initCity(plot->getX(), plot->getY(), true, true);
				city->setPopulation(4 + j);
				city->setCulture((PlayerTypes)i, 200 * (j + 1), true, true);
				player(i).initUnit(type<UnitTypes>("UNIT_PIKEMAN"), plot->getX(), plot->getY());
			}
		// A road around the world
		for (int x = 0; x < SIZE; x++)
			if (!at(x, 4)->isWater() && !at(x, 4)->isPeak())
				at(x, 4)->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
		for (int i = 0; i < SIZE * SIZE; i++) // Improvements with neighbors matter, too.
		{
			CvPlot* plot = at(i % SIZE, i / SIZE);
			const ImprovementTypes improvement = (ImprovementTypes)(i * 7919 % 1009 % GC.getNumImprovementInfos());
			if (!plot->isCity() && !plot->isWater() && plot->canHaveImprovement(improvement, NO_PLAYER, true))
				plot->setImprovementType(improvement);
			if (!plot->isWater() && !plot->isPeak() && i * 104729 % 1009 % 4 == 0)
				plot->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
		}
		GC.getMap().updateIrrigated();
		for (int i = 0; i < 3; i++)
		{
			GC.getMap().setRevealedPlots((TeamTypes)i, true);
			int loop;
			for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
				for (int turn = 0; turn < 5; turn++)
					city->doPlotCultureTimes100(true, (PlayerTypes)i, 2000, true);
			player(i).updateTradeRoutes();
		}
		GC.getMap().updateWorkingCity();
		int loop;
		for (int i = 0; i < 3; i++)
			for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
				city->AI_assignWorkingPlots();
	}

	typedef std::vector<std::pair<std::string, long long>> Numbers;

	Numbers cityNumbers(CvCity* city) const
	{
		const PlayerTypes owner = city->getOwner();
		Numbers n;
		for (int i = 0; i < NUM_YIELD_TYPES; i++)
			n.push_back({"yield rate " + std::to_string(i), city->getYieldRate((YieldTypes)i)});
		n.push_back({"trade", city->getTradeYield(YIELD_COMMERCE)});
		n.push_back({"maintenance", city->getMaintenanceTimes100()});
		n.push_back({"distance maintenance", city->calculateDistanceMaintenanceTimes100()});
		n.push_back({"colony maintenance", city->calculateColonyMaintenanceTimes100()});
		n.push_back({"health", city->goodHealth() * 100 - city->badHealth()});
		n.push_back({"happiness", city->happyLevel() * 100 - city->unhappyLevel()});
		n.push_back({"coastal", city->isCoastal(10)});
		n.push_back({"connected", city->isConnectedToCapital()});
		n.push_back({"bonuses", city->plotGroup(owner) ? city->plotGroup(owner)->getNumBonuses(type<BonusTypes>("BONUS_IRON")) : -1});
		n.push_back({"culture percent", city->plot()->calculateCulturePercent(owner)});
		for (int i = 0; i < 3; i++)
		{
			n.push_back({"target " + std::to_string(i), i == owner ? 0 : player(i).AI_targetCityValue(city, false)});
			n.push_back({"price " + std::to_string(i), i == owner ? 0 : player(i).AI_cityTradeVal(city)});
			n.push_back({"closeness " + std::to_string(i), i == owner ? 0 : city->AI_playerCloseness((PlayerTypes)i, 12)});
		}
		int loop;
		for (int i = 0; i < 3; i++)
			for (CvCity* other = player(i).firstCity(&loop); other; other = player(i).nextCity(&loop))
				if (other != city)
					n.push_back({"route to " + std::to_string(i) + "/" + std::to_string(other->getID()), city->calculateTradeProfitTimes100(other)});
		return n;
	}

	Numbers plotNumbers(CvPlot* plot) const
	{
		Numbers n;
		n.push_back({"owner", plot->getOwner()});
		n.push_back({"culture", plot->countTotalCulture()});
		n.push_back({"tiles of the area", plot->area()->getNumTiles()});
		n.push_back({"river edges of the area", plot->area()->getNumRiverEdges()});
		for (int i = 0; i < NUM_YIELD_TYPES; i++)
			n.push_back({"yield " + std::to_string(i), plot->calculateYield((YieldTypes)i)});
		n.push_back({"fresh water", plot->isFreshWater()});
		n.push_back({"river", plot->isRiver()});
		n.push_back({"river side", plot->isRiverSide()});
		n.push_back({"river crossings", plot->getRiverCrossingCount()});
		for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
		{
			const DirectionTypes there = direction((DirectionTypes)i);
			n.push_back({"river crossing", plot->isRiverCrossing(there)});
			n.push_back({"river connection", plot->isRiverConnection(there)});
		}
		n.push_back({"coast", plot->isCoastalLand()});
		n.push_back({"lake", plot->isLake()});
		n.push_back({"potential city work", plot->isPotentialCityWork()});
		n.push_back({"irrigation", plot->isIrrigationAvailable(false)});
		n.push_back({"irrigated", plot->isIrrigated()});
		n.push_back({"defense", plot->defenseModifier((TeamTypes)0, false)});
		n.push_back({"working city", plot->getWorkingCity() ? plot->getWorkingCity()->getOwner() * 100 + plot->getWorkingCity()->getID() % 100 : -1});
		for (int i = 0; i < 3; i++)
		{
			const std::string who = " " + std::to_string(i);
			n.push_back({"visible" + who, plot->isVisible((TeamTypes)i, false)});
			n.push_back({"danger" + who, player(i).AI_getPlotDanger(plot, 3)});
			n.push_back({"can found" + who, player(i).canFound(plot->getX(), plot->getY())});
			n.push_back({"found value" + who, player(i).AI_foundValue(plot->getX(), plot->getY())});
			n.push_back({"culture range" + who, plot->isWithinCultureRange((PlayerTypes)i)});
			n.push_back({"rival distance" + who, GC.getMap().calculatePathDistance(player(i).getCapitalCity()->plot(), plot)});
			const CvCity* near = GC.getMap().findCity(plot->getX(), plot->getY(), (PlayerTypes)i, NO_TEAM, false);
			n.push_back({"nearest city" + who, plotDistance(plot->getX(), plot->getY(), near->getX(), near->getY())});
			int loop, turns = -1;
			CvUnit* unit = player(i).firstUnit(&loop);
			if (!unit->generatePath(plot, 0, false, &turns))
				turns = -1;
			n.push_back({"turns" + who, turns});
		}
		return n;
	}
};

static int checkSame(const MovedWorld::Numbers& expected, const MovedWorld::Numbers& actual, const std::string& where, bool ignoreCitizens = false)
{
	CHECK_EQUAL(expected.size(), actual.size());
	int differences = 0;
	for (size_t i = 0; i < expected.size(); i++)
		if (expected[i] != actual[i] && !(ignoreCitizens && expected[i].first.find("yield rate") == 0))
		{
			differences++;
			static std::map<std::string, int> shown;
			if (shown[expected[i].first]++ < 3)
				printf("%s: %s is %lld, but %lld in the moved world\n", where.c_str(), expected[i].first.c_str(), expected[i].second, actual[i].second);
		}
	return differences;
}

static void compareWorlds(MapKind kind, int seed, bool wrapsX, bool wrapsY, const MovedWorld& other)
{
	if (getenv("SEED"))
		seed += atoi(getenv("SEED"));
	const TestEngine::GameRules rules = wrapping(wrapsX, wrapsY);
	const std::vector<PlotData> world = randomWorld(kind, seed, rules);
	const bool mirrored = other.flippedX || other.flippedY || other.turned; // Citizens then choose another one of equally good plots.
	std::vector<MovedWorld::Numbers> plots, cities;
	int differences = 0;
	for (const MovedWorld& moved : {MovedWorld{0, 0, false, false, false}, other})
	{
		moved.create(world, rules);
		const bool first = plots.empty();
		for (int i = 0; i < SIZE * SIZE; i++)
		{
			const MovedWorld::Numbers numbers = moved.plotNumbers(moved.at(i % SIZE, i / SIZE));
			if (first)
				plots.push_back(numbers);
			else
				differences += checkSame(plots[i], numbers, "plot " + std::to_string(i % SIZE) + "/" + std::to_string(i / SIZE));
		}
		int loop, index = 0;
		for (int i = 0; i < 3; i++)
			for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop), index++)
			{
				const MovedWorld::Numbers numbers = moved.cityNumbers(city);
				if (first)
					cities.push_back(numbers);
				else
					differences += checkSame(cities[index], numbers, "city " + std::to_string(index), mirrored);
			}
		CHECK_EQUAL(9, index);
	}
	CHECK_EQUAL(0, differences);
	if (getenv("SHOW_TURNS"))
		for (size_t n = 0; n < plots[0].size(); n++)
		{
			std::set<long long> values;
			for (const MovedWorld::Numbers& numbers : plots)
				values.insert(numbers[n].second);
			printf("%s: %d values\n", plots[0][n].first.c_str(), (int)values.size());
		}
}

static void moveWorld(MapKind kind, int seed, bool wrapsX, bool wrapsY)
{
	compareWorlds(kind, seed, wrapsX, wrapsY, MovedWorld{wrapsX ? 11 : 0, wrapsY ? 17 : 0, false, false, false});
}

TEST(a_world_without_edges_can_be_moved_to_the_side) { moveWorld(ONE_CONTINENT, 3, true, false); }
TEST(a_world_with_islands_can_be_moved_to_the_side) { moveWorld(ISLANDS, 4, true, false); }
TEST(a_world_can_be_moved_in_every_direction) { moveWorld(ONE_CONTINENT, 5, true, true); }

struct Access : CvTeam
{
	static void test(CvTeam& team) { (team.*&Access::testCircumnavigated)(); }
};
static void lookAround(int team) { Access::test(GET_TEAM((TeamTypes)team)); }

// Ships of the team that first sees something in every column of the map move one plot farther. Pirates don't.
TEST(who_circles_the_globe_gets_faster_ships)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_INCA"}, "ERA_ANCIENT", 20, 1, wrapping(true, false));
	CvMap& map = GC.getMap();
	CvGame& game = GC.getGame();
	CHECK(!game.circumnavigationAvailable()); // almost no water
	for (int i = 0; i < map.numPlots(); i++)
		if (map.plotByIndex(i)->getY() < 10)
			map.plotByIndex(i)->setPlotType(PLOT_OCEAN, false, false);
	map.recalculateAreas();
	CHECK(game.circumnavigationAvailable());
	for (int i = 0; i < 2; i++)
		game.incrementElapsedGameTurns();
	CHECK(game.getElapsedGameTurns() > 1);

	CvPlot* sea = map.plot(3, 3);
	CvUnit* ship = player(0).initUnit(type<UnitTypes>("UNIT_CARAVEL"), 3, 3);
	CvUnit* pirate = player(0).initUnit(type<UnitTypes>("UNIT_PRIVATEER"), 3, 3);
	CvUnit* land = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 3, 15);
	CvUnit* foreign = player(1).initUnit(type<UnitTypes>("UNIT_CARAVEL"), 3, 3);
	CHECK(sea->isWater());
	const int shipMoves = ship->baseMoves(), pirateMoves = pirate->baseMoves(), landMoves = land->baseMoves();
	map.setRevealedPlots((TeamTypes)0, false);
	map.setRevealedPlots((TeamTypes)1, false);
	for (int x = 0; x < map.getGridWidth(); x++)
	{
		lookAround(0);
		CHECK(!game.isCircumnavigated());
		map.plot(x, x)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	}
	lookAround(0);
	CHECK(game.isCircumnavigated());
	CHECK_EQUAL(shipMoves + 1, ship->baseMoves());
	CHECK_EQUAL(pirateMoves, pirate->baseMoves());
	CHECK_EQUAL(landMoves, land->baseMoves());
	CHECK_EQUAL(shipMoves, foreign->baseMoves());

	// Only the first one gets it, and only once.
	map.setRevealedPlots((TeamTypes)1, true);
	lookAround(1);
	lookAround(0);
	CHECK_EQUAL(shipMoves, foreign->baseMoves());
	CHECK_EQUAL(shipMoves + 1, ship->baseMoves());
}

struct ExplorerAccess : CvUnitAI
{
	static bool explore(CvUnitAI& unit, int range) { return (unit.*&ExplorerAccess::AI_exploreRange)(range); }
};

// Half of the ships look for the way around the world in the east, the others in the west. On maps without any edge, it's the same with north and south.
// The farther they get in this direction and the more they see there, the better.
TEST(exploring_ships_sail_into_unknown_waters)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_INCA"}, "ERA_ANCIENT", 40, 1, wrapping(true, true));
	CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots(); i++)
		map.plotByIndex(i)->setPlotType(PLOT_OCEAN, false, false);
	map.recalculateAreas();
	for (int i = 0; i < 2; i++)
		GC.getGame().incrementElapsedGameTurns();
	CHECK(GC.getGame().circumnavigationAvailable());
	std::set<std::pair<int, int>> directions;
	int unknown = 0;
	for (int i = 0; i < 80; i++)
	{
		CvUnitAI* ship = static_cast<CvUnitAI*>(player(1).initUnit(type<UnitTypes>("UNIT_GALLEON"), i % map.getGridWidth(), 7 * i % map.getGridHeight(), UNITAI_EXPLORE_SEA));
		CHECK_EQUAL(0, player(1).AI_unitImpassableCount(ship->getUnitType()));
		const int east = ship->AI_getBirthmark() % 2 == 0 ? 1 : -1, north = (ship->AI_getBirthmark() >> 1) % 2 == 0 ? 1 : -1;
		const CvPlot* start = ship->plot();
		map.setRevealedPlots((TeamTypes)1, true);
		for (int dx = 3; dx <= 8; dx++) // unknown waters in all four directions
			for (int dy = 3; dy <= 8; dy++)
				for (int corner = 0; corner < 4; corner++)
					plotXY(start->getX(), start->getY(), corner % 2 ? dx : -dx, corner / 2 ? dy : -dy)->setRevealed((TeamTypes)1, false, false, NO_TEAM, false);
		CHECK(ExplorerAccess::explore(*ship, 1));
		const CvPlot* target = ship->getGroup()->AI_getMissionAIPlot();
		CHECK(target != NULL);
		const int dx = dxWrap(target->getX() - start->getX()) * east, dy = dyWrap(target->getY() - start->getY()) * north;
		CHECK(dx > 0 && dy > 0);
		directions.insert({east, north});
		if (east > 0 && north > 0)
		{
			CHECK(dx >= 3 && dy >= 3);
			unknown++;
		}
		if (i % 4 == 3) // The direction depends on how many ships are already exploring.
			player(1).killUnits();
	}
	CHECK_EQUAL(4, (int)directions.size());
	CHECK_EQUAL(20, unknown);
}

TEST(a_map_with_edges_has_no_globe_to_circle)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND"});
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		if (GC.getMap().plotByIndex(i)->getY() < 10)
			GC.getMap().plotByIndex(i)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	CHECK(!GC.getGame().circumnavigationAvailable());
}

TEST(the_ai_plays_on_maps_without_edges)
{
	for (int islands = 0; islands < 2; islands++)
	{
		startGame(islands ? "ERA_RENAISSANCE" : "ERA_CLASSICAL", 5 + islands, islands ? ISLANDS : ONE_CONTINENT, wrapping(true, islands == 0));
		playTurns(20);
		checkTotals("at the end");
		showExplanations();
	}
}

// It doesn't matter either where the north is.
TEST(a_mirrored_world_is_as_good_as_the_original)
{
	compareWorlds(ONE_CONTINENT, 6, true, false, MovedWorld{0, 0, true, false, false});
	compareWorlds(ISLANDS, 7, true, false, MovedWorld{0, 0, false, true, false});
}

TEST(a_turned_world_is_as_good_as_the_original)
{
	compareWorlds(ONE_CONTINENT, 8, true, true, MovedWorld{0, 0, false, false, true});
	compareWorlds(ISLANDS, 9, true, true, MovedWorld{5, 3, true, false, true});
}
