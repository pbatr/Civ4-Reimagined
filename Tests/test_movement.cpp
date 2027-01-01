#include "engine/WholeGame.h"
#include "KmodPathFinder.h"

// The map shows how many turns a unit needs to a plot.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
// Orders are only carried out in the player's turn.
struct Turn : CvPlayer { static void start(CvPlayer& player) { player.*&Turn::m_bTurnActive = true; } };
static int seedOffset() { return getenv("SEED") ? atoi(getenv("SEED")) : 0; }

// A random world with forests, hills, rivers, roads and railroads. The first civilization is the given one.
static void createWorld(const char* civilization, const char* era, MapKind map, int seed, CvRandom& dice)
{
	const int index = type<CivilizationTypes>(civilization);
	std::vector<int> playable;
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++)
		if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable())
			playable.push_back(i);
	const int position = (int)(std::find(playable.begin(), playable.end(), index) - playable.begin());
	// startGame takes four civilizations in a row. The number of the player is the rest.
	startGame(era, position / 4, map);
	dice.init(seed);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isWater() && !plot->isPeak() && dice.get(3) == 0)
			plot->setRouteType(type<RouteTypes>(dice.get(4) ? "ROUTE_ROAD" : "ROUTE_RAILROAD"), true);
	}
}

static int numberOf(const char* civilization)
{
	for (int i = 0; i < 4; i++)
		if (player(i).getCivilizationType() == type<CivilizationTypes>(civilization))
			return i;
	return getenv("WORLD") ? 0 : -1; // other worlds have other civilizations
}

static void checkMovement(const char* civilization, const char* era, MapKind map, int seed, const std::vector<const char*>& units)
{
	seed += seedOffset();
	CvRandom dice;
	createWorld(civilization, era, map, seed, dice);
	const int owner = numberOf(civilization);
	CHECK(owner >= 0);
	Turn::start(player(owner));
	const TeamTypes team = player(owner).getTeam();
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed(team, true, false, NO_TEAM, false);
	int moves = 0, longer = 0, late = 0;
	for (int attempt = 0; attempt < 600 && moves < 60; attempt++)
	{
		const UnitTypes unitType = type<UnitTypes>(units[dice.get((unsigned short)units.size())]);
		CvPlot* from = GC.getMap().plotByIndex(dice.get((unsigned short)GC.getMap().numPlots()));
		CvPlot* to = GC.getMap().plotByIndex(dice.get((unsigned short)GC.getMap().numPlots()));
		const bool ship = GC.getUnitInfo(unitType).getDomainType() == DOMAIN_SEA;
		if (from == to || from->isWater() != ship || to->isWater() != ship || from->isPeak() || to->isPeak() || from->getNumUnits() || to->getNumUnits() || from->isOwned() || to->isGoody())
			continue;
		CvUnit* unit = player(owner).initUnit(unitType, from->getX(), from->getY());
		// Two different units together move as the slower one on each plot.
		if (!ship && dice.get(3) == 0)
			player(owner).initUnit(type<UnitTypes>(units[dice.get((unsigned short)units.size())]), from->getX(), from->getY())->joinGroup(unit->getGroup());
		CvSelectionGroup* group = unit->getGroup();
		KmodPathFinder shown, exhaustive;
		shown.SetSettings(group, 0);
		exhaustive.SetSettings(group, 0, -1, 0); // without an estimate of the distance that is left
		if (shown.GeneratePath(to))
		{
			moves++;
			CHECK(exhaustive.GeneratePath(to));
			const std::string way = std::string(civilization) + ", " + GC.getUnitInfo(unitType).getType() + " from " + std::to_string(from->getX()) + "/" + std::to_string(from->getY()) + " to " + std::to_string(to->getX()) + "/" + std::to_string(to->getY());
			if (shown.GetEndNode()->m_iKnownCost > exhaustive.GetEndNode()->m_iKnownCost)
				longer++;
			if (shown.GetPathTurns() > exhaustive.GetPathTurns())
				failTest(__FILE__, __LINE__, way + ": " + std::to_string(shown.GetPathTurns()) + " turns, but there is a way of " + std::to_string(exhaustive.GetPathTurns()));
			const int expected = shown.GetPathTurns();
			int turns = 1;
			while (!group->at(to->getX(), to->getY()) && turns <= expected + 1)
			{
				if (group->canAllMove())
				{
					group->setMissionTimer(0); // The animation is over.
					group->clearMissionQueue();
					const CvPlot* before = group->plot();
					group->pushMission(MISSION_MOVE_TO, to->getX(), to->getY());
					if (getenv("SHOW_TURNS") && group->plot() != to && shown.GeneratePath(to))
						printf("%s: turn %d at %d/%d, %d moves left, still %d turns\n", way.c_str(), turns, group->getX(), group->getY(), group->movesLeft(), shown.GetPathTurns());
					if (group->plot() == before)
					{
						failTest(__FILE__, __LINE__, way + ": stays at " + std::to_string(before->getX()) + "/" + std::to_string(before->getY()) + " in turn " + std::to_string(turns) + ", units: " + std::to_string(group->getNumUnits()) + ", next: " + std::to_string(shown.GetPathFirstPlot()->getX()) + "/" + std::to_string(shown.GetPathFirstPlot()->getY()) + ", moves " + std::to_string(group->movesLeft()));
						break;
					}
					continue;
				}
				turns++;
				for (int i = 0; i < group->getNumUnits(); i++)
					group->getUnitAt(i)->setMoves(0);
			}
			if (turns > expected + 1) // The way is planned again after every step, which very rarely costs a turn. It may also be faster.
				failTest(__FILE__, __LINE__, way + ": much more than " + std::to_string(expected) + " turns");
			late += turns > expected;
		}
		for (int i = group->getNumUnits() - 1; i >= 0; i--)
			group->getUnitAt(i)->kill(false);
	}
	CHECK(moves > 20);
	CHECK_USUAL(late <= 1);
	if (longer && getenv("SHOW_TURNS"))
		printf("%s: %d of %d ways aren't the best ones\n", civilization, longer, moves);
}

static const std::vector<const char*> LAND_UNITS = {"UNIT_WARRIOR", "UNIT_HORSE_ARCHER", "UNIT_CANNON", "UNIT_EXPLORER", "UNIT_WORKER", "UNIT_CAVALRY", "UNIT_TANK"};
static const std::vector<const char*> SHIPS = {"UNIT_GALLEY", "UNIT_CARAVEL", "UNIT_FRIGATE", "UNIT_DESTROYER"};

TEST(units_arrive_in_the_shown_number_of_turns)
{
	for (const char* era : {"ERA_ANCIENT", "ERA_RENAISSANCE", "ERA_MODERN"})
		checkMovement("CIVILIZATION_FRANCE", era, ONE_CONTINENT, 1, LAND_UNITS);
}

TEST(roman_units_arrive_in_the_shown_number_of_turns)
{
	for (const char* era : {"ERA_ANCIENT", "ERA_CLASSICAL", "ERA_RENAISSANCE"})
		checkMovement("CIVILIZATION_ROME", era, ONE_CONTINENT, 2, LAND_UNITS);
}

TEST(ships_arrive_in_the_shown_number_of_turns)
{
	for (const char* civilization : {"CIVILIZATION_ENGLAND", "CIVILIZATION_PORTUGAL"})
		checkMovement(civilization, "ERA_RENAISSANCE", ISLANDS, 3, SHIPS);
}

// The AI waits for units that are on their way, but not for those that can't come.
TEST(units_without_a_path_are_not_expected)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_MODERN");
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
	player.found(5, 5);
	CvUnit* waiting = player.initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5, 5);
	MissionAITypes mission = MISSIONAI_PICKUP;
	for (const bool ship : {false, true})
	{
		CvUnit* coming = player.initUnit(type<UnitTypes>(ship ? "UNIT_GALLEY" : "UNIT_WARRIOR"), 8, ship ? 0 : 5);
		coming->getGroup()->AI_setMissionAI(mission, waiting->plot(), waiting);
		for (const bool moved : {false, true})
		{
			if (moved)
				coming->finishMoves();
			CHECK_EQUAL(1, player.AI_unitTargetMissionAIs(waiting, mission));
			CHECK_EQUAL(ship ? 0 : 1, player.AI_unitTargetMissionAIs(waiting, &mission, 1, NULL, 10));
			CHECK_EQUAL(0, player.AI_unitTargetMissionAIs(waiting, &mission, 1, NULL, 0));
		}
		coming->kill(false);
	}
}

// Units of the AI that can't fight only rest where no enemy is near. So the plot where they end their turn must also be a possible destination.
static void checkSafePaths(MapKind map, int seed)
{
	seed += seedOffset();
	CvRandom dice;
	createWorld("CIVILIZATION_ROME", "ERA_RENAISSANCE", map, seed, dice);
	const int owner = numberOf("CIVILIZATION_ROME");
	CHECK(owner >= 0);
	GC.getGame().setAIAutoPlay(10000);
	CHECK(!player(owner).isHuman());
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		plot->setRevealed(player(owner).getTeam(), true, false, NO_TEAM, false);
		if (!plot->isWater() && !plot->isPeak() && !plot->isOwned() && !plot->getNumUnits() && dice.get(40) == 0)
			player(BARBARIAN_PLAYER).initUnit(type<UnitTypes>("UNIT_WARRIOR"), plot->getX(), plot->getY());
	}
	int paths = 0, dangerous = 0, unreachable = 0;
	for (int attempt = 0; attempt < 2000 && paths < 200; attempt++)
	{
		CvPlot* from = GC.getMap().plotByIndex(dice.get((unsigned short)GC.getMap().numPlots()));
		CvPlot* to = GC.getMap().plotByIndex(dice.get((unsigned short)GC.getMap().numPlots()));
		if (from == to || from->isWater() || to->isWater() || from->isPeak() || to->isPeak() || from->getNumUnits() || to->getNumUnits() || from->isOwned())
			continue;
		CvUnit* unit = player(owner).initUnit(type<UnitTypes>("UNIT_WORKER"), from->getX(), from->getY());
		KmodPathFinder way, firstTurn;
		way.SetSettings(unit->getGroup(), MOVE_NO_ENEMY_TERRITORY);
		firstTurn.SetSettings(unit->getGroup(), MOVE_NO_ENEMY_TERRITORY);
		if (way.GeneratePath(to))
		{
			paths++;
			for (const FAStarNode* node = way.GetEndNode()->m_pParent; node && node->m_pParent; node = node->m_pParent)
				if (node->m_iData1 == 0 && player(owner).AI_getAnyPlotDanger(GC.getMap().plot(node->m_iX, node->m_iY)))
				{
					dangerous++;
					break;
				}
			if (!firstTurn.GeneratePath(way.GetPathEndTurnPlot()))
				unreachable++;
		}
		unit->kill(false);
	}
	printf("%d paths, %d rest in danger, %d with an impossible first turn\n", paths, dangerous, unreachable);
	CHECK_USUAL(paths > 50); // Less on maps with many small islands
	CHECK_EQUAL(0, dangerous);
	CHECK_EQUAL(0, unreachable);
}

TEST(units_that_cannot_fight_rest_in_safe_places)
{
	checkSafePaths(ONE_CONTINENT, 1);
	checkSafePaths(ISLANDS, 2);
}

// Next to an enemy, a worker may pass but not stop. The search tries the slow way over the fields first, on which the worker
// would have to stop there. It must still find the road.
TEST(workers_use_roads_past_enemies)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_CLASSICAL", 40);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	GC.getGame().setAIAutoPlay(10000);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	for (int x = 11; x <= 13; x++)
		GC.getMap().plot(x, 10)->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	CvUnit* worker = player(0).initUnit(type<UnitTypes>("UNIT_WORKER"), 10, 10);
	player(1).initUnit(type<UnitTypes>("UNIT_HORSE_ARCHER"), 10, 12);
	CvPlot* target = GC.getMap().plot(13, 10);
	CHECK(player(0).AI_getAnyPlotDanger(GC.getMap().plot(12, 10)));
	CHECK(!player(0).AI_getAnyPlotDanger(target));
	KmodPathFinder path;
	path.SetSettings(worker->getGroup());
	CHECK(path.GeneratePath(target));
	CHECK_EQUAL(1, path.GetPathTurns());
}

// The AI keeps the map of the last search while it looks for the best target. A path must not depend on what was searched before.
// Without an estimate of the remaining distance, the search can't miss the best path.
static int checkSearches(MapKind map, int seed, const std::vector<const char*>& units)
{
	seed += seedOffset();
	CvRandom dice;
	createWorld("CIVILIZATION_ROME", "ERA_RENAISSANCE", map, seed, dice);
	const int owner = numberOf("CIVILIZATION_ROME");
	GC.getGame().setAIAutoPlay(10000);
	const auto randomPlot = [&]() { return GC.getMap().plotByIndex(dice.get((unsigned short)GC.getMap().numPlots())); };
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		plot->setRevealed(player(owner).getTeam(), true, false, NO_TEAM, false);
		if (!plot->isWater() && !plot->isPeak() && !plot->isOwned() && !plot->getNumUnits() && dice.get(40) == 0)
			player(BARBARIAN_PLAYER).initUnit(type<UnitTypes>("UNIT_WARRIOR"), plot->getX(), plot->getY());
	}
	const int flags[] = {0, MOVE_NO_ENEMY_TERRITORY, MOVE_SAFE_TERRITORY, MOVE_AVOID_ENEMY_WEIGHT_3, MOVE_IGNORE_DANGER, MOVE_THROUGH_ENEMY};
	int paths = 0, reusedDiffers = 0, freshDiffers = 0;
	for (int attempt = 0; attempt < 60; attempt++)
	{
		const UnitTypes unitType = type<UnitTypes>(units[dice.get((unsigned short)units.size())]);
		const bool ship = GC.getUnitInfo(unitType).getDomainType() == DOMAIN_SEA;
		CvPlot* from = randomPlot();
		if (from->isWater() != ship || from->isPeak() || from->getNumUnits() || from->isOwned() || from->isGoody())
			continue;
		CvUnit* unit = player(owner).initUnit(unitType, from->getX(), from->getY());
		if (dice.get(3) == 0)
			unit->changeMoves(dice.get((unsigned short)unit->maxMoves()));
		const int flag = flags[dice.get(6)];
		KmodPathFinder reused;
		reused.SetSettings(unit->getGroup(), flag);
		for (int i = 0; i < 25; i++)
		{
			CvPlot* to = randomPlot();
			if (to == from || to->isWater() != ship || to->isPeak())
				continue;
			KmodPathFinder fresh, exact;
			fresh.SetSettings(unit->getGroup(), flag);
			exact.SetSettings(unit->getGroup(), flag, -1, 0);
			const auto turns = [&](KmodPathFinder& path) { return path.GeneratePath(to) ? path.GetPathTurns() : -1; };
			const int best = turns(exact);
			paths += best >= 0;
			reusedDiffers += turns(reused) != best;
			freshDiffers += turns(fresh) != best;
		}
		unit->kill(false);
	}
	if (getenv("SHOW_TURNS"))
		printf("%d paths, %d reused and %d fresh searches with another result\n", paths, reusedDiffers, freshDiffers);
	CHECK_EQUAL(0, reusedDiffers);
	CHECK_EQUAL(0, freshDiffers);
	return paths;
}

TEST(paths_do_not_depend_on_earlier_searches)
{
	int paths = 0;
	for (int seed = 1; seed <= 4; seed++)
	{
		const MapKind map = seed % 2 ? ONE_CONTINENT : ISLANDS;
		paths += checkSearches(map, seed, {"UNIT_WORKER"});
		paths += checkSearches(map, seed, {"UNIT_WARRIOR", "UNIT_HORSE_ARCHER", "UNIT_SCOUT"});
		paths += checkSearches(ISLANDS, seed, {"UNIT_GALLEY", "UNIT_CARAVEL", "UNIT_FRIGATE"});
	}
	CHECK(paths > 1000);
}
