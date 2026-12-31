#include "engine/WholeGame.h"

// The computer players of short games hardly ever build some units, for example carriers or paratroopers. Here they get
// every unit they could have, for every task that it's meant for. The tests only look for errors, not for good moves.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static CvPlot* placeFor(CvPlayer& owner, DomainTypes domain, CvRandom& dice)
{
	std::vector<CvCity*> cities;
	int loop;
	for (CvCity* city = owner.firstCity(&loop); city; city = owner.nextCity(&loop))
		if (domain != DOMAIN_SEA || city->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			cities.push_back(city);
	return cities.empty() ? NULL : cities[dice.get((unsigned short)cities.size(), "city")]->plot();
}

// Gives every player some units for each task. Returns the number of different combinations of unit and task.
static int giveUnitsForEveryTask(CvRandom& dice)
{
	std::set<std::pair<int, int> > given;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& owner = player(i);
		if (!owner.isAlive() || owner.getNumCities() == 0)
			continue;
		for (int j = 0; j < GC.getNumUnitClassInfos(); j++)
		{
			const UnitTypes unit = (UnitTypes)GC.getCivilizationInfo(owner.getCivilizationType()).getCivilizationUnits(j);
			if (unit == NO_UNIT || GC.getUnitInfo(unit).getProductionCost() < 0 || GC.getUnitInfo(unit).getNukeRange() != -1)
				continue;
			const CvUnitInfo& info = GC.getUnitInfo(unit);
			if (!team(i).isHasTech((TechTypes)info.getPrereqAndTech()) || owner.isUnitClassMaxedOut((UnitClassTypes)j))
				continue;
			for (int task = 0; task < NUM_UNITAI_TYPES; task++)
			{
				if (!info.getUnitAIType(task) || (task != info.getDefaultUnitAIType() && dice.get(2, "task") == 0))
					continue;
				CvPlot* plot = placeFor(owner, (DomainTypes)info.getDomainType(), dice);
				if (!plot || owner.isUnitClassMaxedOut((UnitClassTypes)j))
					continue;
				owner.initUnit(unit, plot->getX(), plot->getY(), (UnitAITypes)task);
				given.insert(std::make_pair(j, task));
			}
		}
	}
	return (int)given.size();
}

static void playWithEveryUnit(const char* era, int turns, int seed, MapKind map, bool war)
{
	startGame(era, seed, map);
	playTurns(4);
	CvRandom dice;
	dice.init(seed);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	if (war)
	{
		team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		team(2).declareWar((TeamTypes)3, false, WARPLAN_TOTAL);
	}
	const int given = giveUnitsForEveryTask(dice);
	if (getenv("SHOW_TURNS"))
		printf("%d units and tasks\n", given);
	CHECK(given > 15);
	checkTotals("with all units");
	for (int turn = 0; turn < turns; turn++)
	{
		preventBankruptcy(20000); // The AI spends nearly everything on upgrades.
		playTurns(1);
		checkTotals("after " + std::to_string(turn + 1) + " turns");
	}
}

TEST(every_unit_of_the_medieval_ai_in_peace) { playWithEveryUnit("ERA_MEDIEVAL", 12, 3, ONE_CONTINENT, false); }
TEST(every_unit_of_the_renaissance_ai_at_war) { playWithEveryUnit("ERA_RENAISSANCE", 12, 4, ISLANDS, true); }
TEST(every_unit_of_the_modern_ai_in_peace) { playWithEveryUnit("ERA_FUTURE", 10, 5, ISLANDS, false); }
TEST(every_unit_of_the_modern_ai_at_war) { playWithEveryUnit("ERA_FUTURE", 10, 6, ISLANDS, true); }
TEST(every_unit_of_the_modern_ai_at_war_on_land) { playWithEveryUnit("ERA_FUTURE", 10, 7, ONE_CONTINENT, true); }
