// Wars between AI players on different islands: they need ships to reach each other.
#include "Testing.h"
#include "engine/WholeGame.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static int countUnits(int owner, UnitAITypes ai)
{
	int count = 0, loop;
	for (CvUnit* unit = player(owner).firstUnit(&loop); unit; unit = player(owner).nextUnit(&loop))
		count += unit->AI_getUnitAIType() == ai;
	return count;
}

static int countLanded(int owner, int area)
{
	int count = 0, loop;
	for (CvUnit* unit = player(owner).firstUnit(&loop); unit; unit = player(owner).nextUnit(&loop))
		count += unit->canFight() && !unit->isCargo() && unit->getDomainType() == DOMAIN_LAND && unit->getArea() == area;
	return count;
}

struct Invasion
{
	int ships, escorts, landed, conquered, ports;
};

static Invasion invade(const char* era, int seed, const char* soldier, const char* transport, int turns)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startGame(era, seed, ISLANDS);
	playTurns(5);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
	const CvUnitInfo& ship = GC.getUnitInfo((UnitTypes)findType(transport));
	GET_TEAM((TeamTypes)0).setHasTech((TechTypes)ship.getPrereqAndTech(), true, (PlayerTypes)0, false, false);
	for (const char* resource : {"BONUS_OIL", "BONUS_COAL", "BONUS_IRON", "BONUS_COPPER"}) // which the small islands often lack
		player(0).getCapitalCity()->changeFreeBonus((BonusTypes)findType(resource), 1);
	const int enemyArea = player(1).getCapitalCity()->getArea();
	CHECK(player(0).getCapitalCity()->getArea() != enemyArea);
	const CvPlot* home = player(0).getCapitalCity()->plot();
	for (int i = 0; i < 12; i++)
		player(0).initUnit((UnitTypes)findType(soldier), home->getX(), home->getY(), i % 3 ? UNITAI_ATTACK_CITY : UNITAI_COUNTER);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	const int cities = player(1).getNumCities();
	int loop, ports = 0;
	for (CvCity* city = player(0).firstCity(&loop); city; city = player(0).nextCity(&loop))
	{
		ports += city->canTrain((UnitTypes)findType(transport));
		// Cities that have just been founded need too long for a fleet.
		city->setPopulation(12);
		for (const char* building : {"BUILDING_FORGE", "BUILDING_GRANARY", "BUILDING_BARRACKS", "BUILDING_LIBRARY", "BUILDING_MARKET", "BUILDING_AQUEDUCT"})
			city->setNumRealBuilding((BuildingTypes)findType(building), 1);
		city->changeExtraHappiness(20);
		city->changeExtraHealth(20);
		city->changeBaseYieldRate(YIELD_PRODUCTION, 60);
		city->changeBaseYieldRate(YIELD_FOOD, 20);
	}

	if (getenv("SHOW_LOG"))
	{
		int loop;
		for (CvCity* city = player(0).firstCity(&loop); city; city = player(0).nextCity(&loop))
			printf("OURS %S\n", city->getName().GetCString());
		TestEngine::onLog([](const char* line) { printf("%s", line); });
	}
	Invasion result = {0, 0, 0, 0, ports};
	for (int turn = 0; turn < turns && player(1).isAlive() && player(0).isAlive(); turn++)
	{
		preventBankruptcy(1000);
		playTurns(1);
		checkTotals("overseas war, turn " + std::to_string(turn));
		result.ships = std::max(result.ships, countUnits(0, UNITAI_ASSAULT_SEA));
		result.escorts = std::max(result.escorts, countUnits(0, UNITAI_ESCORT_SEA) + countUnits(0, UNITAI_ATTACK_SEA));
		result.landed = std::max(result.landed, countLanded(0, enemyArea));
		if (getenv("SHOW_TURNS"))
			printf("turn %d: %d transports, %d warships, %d settler ships, %d soldiers, %d of them on the other island, %d cities, enemy %d cities, war %d\n", turn, countUnits(0, UNITAI_ASSAULT_SEA), countUnits(0, UNITAI_ESCORT_SEA) + countUnits(0, UNITAI_ATTACK_SEA), countUnits(0, UNITAI_SETTLER_SEA),
				player(0).getNumMilitaryUnits(), countLanded(0, enemyArea), player(0).getNumCities(), player(1).getNumCities(), GET_TEAM((TeamTypes)0).isAtWar((TeamTypes)1));
	}
	TestEngine::onLog(NULL);
	result.conquered = cities - player(1).getNumCities();
	return result;
}

// Only about 60% of all invasions get to the other island in time, so there are several attempts.
static void crossTheSea(const char* era, int seed, const char* soldier, const char* ship, int turns)
{
	int ports = 0, ships = 0, landed = 0;
	for (int attempt = 0; attempt < 12 && landed == 0; attempt++)
	{
		const Invasion result = invade(era, seed + attempt, soldier, ship, turns);
		ports += result.ports;
		ships += result.ships;
		landed += result.landed;
	}
	CHECK_USUAL(ports > 0);
	CHECK_USUAL(ships > 0);
	CHECK_USUAL(landed > 0);
}

TEST(the_ai_crosses_the_sea_in_the_renaissance)
{
	crossTheSea("ERA_RENAISSANCE", 8, "UNIT_MACEMAN", "UNIT_GALLEON", 50);
}

TEST(the_ai_crosses_the_sea_in_the_modern_era)
{
	crossTheSea("ERA_MODERN", 11, "UNIT_INFANTRY", "UNIT_TRANSPORT", 40);
}

struct Admiral : CvUnitAI
{
	static bool land(CvUnit* ship) { return (static_cast<CvUnitAI*>(ship)->*&Admiral::AI_assaultSeaTransport)(false, false); }
};

// Soldiers fight badly from aboard, so a strong city isn't attacked directly from the ships. Only the ratio of both armies matters, even if they are huge.
TEST(fleets_dont_land_in_strong_cities)
{
	for (const int defenders : {3, 20})
		for (int strength = 1; strength <= 64; strength *= 2)
		{
			TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE", "CIVILIZATION_ROME"}, "ERA_MODERN");
			for (int x : {9, 11}) // no room for soldiers next to the city
				GC.getMap().plot(x, 1)->setPlotType(PLOT_PEAK);
			player(1).found(4, 12);
			player(2).found(10, 1);
			CvPlot* city = GC.getMap().plot(10, 1);
			for (int i = 0; i < GC.getMap().numPlots(); i++)
				GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)1, true, false, NO_TEAM, false);
			city->changeVisibilityCount((TeamTypes)1, 1, NO_INVISIBLE, false);
			GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
			std::vector<CvUnit*> soldiers;
			for (int i = 0; i < defenders; i++)
				soldiers.push_back(player(2).initUnit(type<UnitTypes>("UNIT_INFANTRY"), 10, 1));
			CvUnit* flagship = NULL;
			for (int i = 0; i < 10; i++)
			{
				CvUnit* ship = player(1).initUnit(type<UnitTypes>("UNIT_TRANSPORT"), 12, 0, UNITAI_ASSAULT_SEA);
				flagship = flagship ? flagship : ship;
				ship->joinGroup(flagship->getGroup());
				for (int j = 0; j < 5; j++)
				{
					soldiers.push_back(player(1).initUnit(type<UnitTypes>("UNIT_INFANTRY"), 12, 0, UNITAI_ATTACK_CITY));
					soldiers.back()->setTransportUnit(ship);
					soldiers.back()->setMoves(0); // They went aboard a turn ago.
				}
			}
			for (CvUnit* soldier : soldiers)
				soldier->changeExtraCombatPercent(100 * (strength - 1));
			player(1).setTurnActive(true, false);
			CHECK_EQUAL(defenders == 3, Admiral::land(flagship)); // There is no other place to land.
			CHECK_EQUAL(defenders == 3, flagship->getGroup()->AI_getMissionAIPlot() == city);
		}
}

// The strength of a dying scout is rounded down to 0. This made the AI divide by zero if the soldiers aboard had no moves left.
TEST(tired_fleets_dont_attack_dying_scouts)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE", "CIVILIZATION_ROME"}, "ERA_MODERN");
	player(1).found(4, 12);
	player(2).found(10, 2);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)1, true, false, NO_TEAM, false);
		GC.getMap().plotByIndex(i)->changeVisibilityCount((TeamTypes)1, 1, NO_INVISIBLE, false);
	}
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
	CvUnit* ship = player(1).initUnit(type<UnitTypes>("UNIT_TRANSPORT"), 12, 0, UNITAI_ASSAULT_SEA);
	for (int i = 0; i < 2; i++) // The AI ignores guarded places if it has too few soldiers.
	{
		CvUnit* soldier = player(1).initUnit(type<UnitTypes>("UNIT_INFANTRY"), 12, 0, UNITAI_ATTACK_CITY);
		soldier->setTransportUnit(ship);
		soldier->finishMoves();
	}
	int dying = 0;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getOwnerINLINE() != 2 || !plot->isCoastalLand() || plot->isCity()) continue;
		CvUnit* scout = player(2).initUnit(type<UnitTypes>("UNIT_SCOUT"), plot->getX(), plot->getY());
		scout->setDamage(scout->maxHitPoints() - 1, NO_PLAYER, false);
		dying += plot->getNumVisiblePotentialEnemyDefenders(ship) == 1 && player(1).AI_localDefenceStrength(plot, NO_TEAM) == 0;
	}
	CHECK(dying > 0);
	player(1).setTurnActive(true, false);
	CHECK(!Admiral::land(ship));
}
