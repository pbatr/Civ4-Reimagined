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
	int ships, escorts, landed, conquered;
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
	CHECK_USUAL(ports > 0);

	if (getenv("SHOW_LOG"))
	{
		int loop;
		for (CvCity* city = player(0).firstCity(&loop); city; city = player(0).nextCity(&loop))
			printf("OURS %S\n", city->getName().GetCString());
		TestEngine::onLog([](const char* line) { printf("%s", line); });
	}
	Invasion result = {0, 0, 0, 0};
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

// Only about half of all invasions get to the other island in time, so there are several attempts.
static void crossTheSea(const char* era, int seed, const char* soldier, const char* ship, int turns)
{
	int ships = 0, landed = 0;
	for (int attempt = 0; attempt < 6 && landed == 0; attempt++)
	{
		const Invasion result = invade(era, seed + attempt, soldier, ship, turns);
		ships += result.ships;
		landed += result.landed;
	}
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
