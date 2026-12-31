#include "engine/WholeGame.h"

// Animals, barbarians and their cities appear only where nobody sees them, and not in deserts.

static CvPlayerAI& barbarians() { return GET_PLAYER((PlayerTypes)BARBARIAN_PLAYER); }

struct Access : CvGame
{
	static void animals(CvGame& game) { (game.*&Access::createAnimals)(); }
	static void units(CvGame& game) { (game.*&Access::createBarbarianUnits)(); }
	static void cities(CvGame& game) { (game.*&Access::createBarbarianCities)(); }
};

static void start(const char* era, int seed, MapKind map)
{
	startGame(era, seed, map);
	playTurns(3);
	for (int i = 0; i < 200; i++) // late enough for barbarians
		GC.getGame().incrementElapsedGameTurns();
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 2; j++) // Barbarians wait for two cities per player.
			for (int k = 0; k < GC.getMap().numPlots(); k++)
			{
				CvPlot* plot = GC.getMap().plotByIndex(k);
				if (GET_PLAYER((PlayerTypes)i).getNumCities() < 2 + j && plot->isRevealed((TeamTypes)i, false) && GET_PLAYER((PlayerTypes)i).canFound(plot->getX(), plot->getY()))
					GET_PLAYER((PlayerTypes)i).found(plot->getX(), plot->getY());
			}
	barbarians().killUnits();
}

template<typename Function> static std::map<UnitTypes, int> appearing(Function create, UnitAITypes land)
{
	std::map<UnitTypes, int> result;
	for (int i = 0; i < 60; i++)
	{
		create(GC.getGame());
		int loop;
		for (CvUnit* unit = barbarians().firstUnit(&loop); unit; unit = barbarians().nextUnit(&loop))
		{
			const CvPlot* plot = unit->plot();
			result[unit->getUnitType()]++;
			CHECK(!plot->isVisibleToCivTeam());
			CHECK(!plot->isOwned() || plot->getOwner() == BARBARIAN_PLAYER);
			CHECK(!plot->isImpassable());
			CHECK_EQUAL((int)(plot->isWater() ? DOMAIN_SEA : DOMAIN_LAND), (int)unit->getDomainType());
			CHECK_EQUAL((int)(plot->isWater() ? UNITAI_PIRATE_SEA : land), (int)unit->AI_getUnitAIType());
			if (!plot->isWater() && land != UNITAI_ANIMAL)
				CHECK(plot->getYield(YIELD_FOOD) > 0);
		}
		barbarians().killUnits();
	}
	return result;
}

static int ships(const std::map<UnitTypes, int>& units)
{
	int result = 0;
	for (const auto& entry : units)
		result += GC.getUnitInfo(entry.first).getDomainType() == DOMAIN_SEA ? entry.second : 0;
	return result;
}

static void show(const char* what, const std::map<UnitTypes, int>& units)
{
	if (getenv("SHOW_TURNS"))
	{
		printf("%s:", what);
		for (const auto& entry : units)
			printf(" %d %s,", entry.second, GC.getUnitInfo(entry.first).getType());
		printf("\n");
	}
}

TEST(animals_appear_in_the_wilderness)
{
	start("ERA_ANCIENT", 2, ONE_CONTINENT);
	const auto units = appearing(Access::animals, UNITAI_ANIMAL);
	show("animals", units);
	CHECK_EQUAL(4u, units.size()); // bears in forests, lions in open land, panthers in jungles, wolves in forests and the cold
	for (const auto& entry : units)
		CHECK(GC.getUnitInfo(entry.first).isAnimal());
}

TEST(barbarians_appear_in_the_wilderness)
{
	start("ERA_CLASSICAL", 3, ONE_CONTINENT);
	for (const char* tech : {"TECH_BRONZE_WORKING", "TECH_HUNTING"})
		GET_TEAM((TeamTypes)BARBARIAN_TEAM).setHasTech(type<TechTypes>(tech), true, NO_PLAYER, false, false);
	const auto units = appearing(Access::units, UNITAI_ATTACK);
	show("barbarians", units);
	CHECK(units.size() >= 2);
	for (const auto& entry : units)
		CHECK(!GC.getUnitInfo(entry.first).isAnimal());
}

TEST(pirates_only_appear_early)
{
	for (const char* era : {"ERA_CLASSICAL", "ERA_RENAISSANCE"})
	{
		start(era, 4, ISLANDS);
		GC.getGame().setHandicapType(type<HandicapTypes>("HANDICAP_DEITY")); // needs the smallest sea for a pirate
		for (const char* tech : {"TECH_SAILING", "TECH_METAL_CASTING", "TECH_BRONZE_WORKING", "TECH_FISHING", "TECH_COMPASS"})
			GET_TEAM((TeamTypes)BARBARIAN_TEAM).setHasTech(type<TechTypes>(tech), true, NO_PLAYER, false, false);
		const auto units = appearing(Access::units, UNITAI_ATTACK);
		show(era, units);
		CHECK((ships(units) > 0) == (std::string(era) == "ERA_CLASSICAL"));
	}
}

TEST(barbarian_cities_keep_their_distance)
{
	start("ERA_CLASSICAL", 5, ONE_CONTINENT);
	for (int i = 0; i < 100; i++)
		Access::cities(GC.getGame());
	int loop, cities = 0;
	for (CvCity* city = barbarians().firstCity(&loop); city; city = barbarians().nextCity(&loop), cities++)
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			const CvPlot* plot = GC.getMap().plotByIndex(i);
			if (plot->isCity() && plot != city->plot())
				CHECK(plotDistance(plot->getX(), plot->getY(), city->getX(), city->getY()) > GC.getDefineINT("MIN_CITY_RANGE"));
		}
	if (getenv("SHOW_TURNS"))
		printf("%d barbarian cities\n", cities);
	CHECK(cities > 0);
	CHECK(cities <= 3 * GC.getMap().getLandPlots() / GC.getHandicapInfo(GC.getGame().getHandicapType()).getUnownedTilesPerBarbarianCity() + 1);
	checkTotals("after barbarian cities");
}

struct WeightsAccess : CvPlayerAI
{
	static int*& weights(CvPlayerAI& player) { return player.*&WeightsAccess::m_aiUnitCombatWeights; }
	static void count(CvPlayerAI& player) { (player.*&WeightsAccess::AI_doEnemyUnitData)(); }
};

// The AI rates the units that it sees by their kind. Animals have none, so they must not count at all.
TEST(ai_does_not_count_animals_as_enemy_units)
{
	startGame("ERA_ANCIENT", 3);
	playTurns(3);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
	CvPlot* capital = player.getCapitalCity()->plot();
	const auto look = [&]
	{
		// The same list with a number in front of it that nobody may change
		std::vector<int> guarded(GC.getNumUnitCombatInfos() + 1, 0);
		int* const original = WeightsAccess::weights(player);
		WeightsAccess::weights(player) = &guarded[1];
		WeightsAccess::count(player);
		WeightsAccess::weights(player) = original;
		return guarded;
	};
	CHECK_EQUAL(0, look()[0]);
	for (const char* animal : {"UNIT_LION", "UNIT_BEAR", "UNIT_PANTHER", "UNIT_WOLF"})
	{
		const UnitTypes unit = type<UnitTypes>(animal);
		CHECK_EQUAL(NO_UNITCOMBAT, GC.getUnitInfo(unit).getUnitCombatType());
		CvPlot* near = NULL;
		for (int i = 0; i < NUM_DIRECTION_TYPES && !near; i++)
		{
			CvPlot* plot = plotDirection(capital->getX(), capital->getY(), (DirectionTypes)i);
			if (plot && !plot->isWater() && !plot->isPeak() && plot->getNumUnits() == 0 && plot->isVisible(player.getTeam(), false))
				near = plot;
		}
		CHECK(near != NULL);
		CvUnit* lion = GET_PLAYER(BARBARIAN_PLAYER).initUnit(unit, near->getX(), near->getY(), UNITAI_ANIMAL);
		CHECK(lion->canFight());
		CHECK_EQUAL(0, look()[0]);
		CHECK_EQUAL(0, player.AI_getUnitClassWeight((UnitClassTypes)GC.getUnitInfo(unit).getUnitClassType()));
		lion->kill(false);
	}
}
