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
	CHECK(units.size() >= 2);
	CHECK_USUAL(units.size() == 4); // bears in forests, lions in open land, panthers in jungles, wolves in forests and the cold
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

// Pirates loot fishing boats, sink unarmed boats and blockade cities. Raids on land need a unique power.
TEST(pirates_loot_the_coast)
{
	int boats = 0, land = 0, sunk = 0, blockades = 0;
	for (int seed = 1; seed < 7; seed++)
	{
		startGame("ERA_CLASSICAL", seed, ISLANDS);
		playTurns(3);
		CvCity* city = NULL;
		for (int i = 0; i < GC.getMap().numPlots() && !city; i++)
		{
			const CvPlot* plot = GC.getMap().plotByIndex(i);
			const CvPlayer& owner = GET_PLAYER(plot->isOwned() ? plot->getOwner() : (PlayerTypes)1);
			if (plot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && owner.canFound(plot->getX(), plot->getY()))
			{
				GET_PLAYER(owner.getID()).found(plot->getX(), plot->getY());
				city = plot->getPlotCity();
			}
		}
		if (!city)
			continue;
		CvPlayerAI& victim = GET_PLAYER(city->getOwner());
		for (int i = 0; i < 4; i++)
			GET_PLAYER((PlayerTypes)i).killUnits();
		std::vector<CvPlot*> boatPlots, landPlots;
		CvPlot* start = NULL;
		for (int i = 1; i < NUM_CITY_PLOTS; i++)
		{
			CvPlot* plot = city->getCityIndexPlot(i);
			if (!plot || (plot->isOwned() && plot->getOwner() != city->getOwner()) || plot->isCity())
				continue;
			plot->setOwner(city->getOwner(), false, false);
			if (plot->isWater() && !plot->area()->isLake())
			{
				plot->setBonusType(type<BonusTypes>("BONUS_FISH"));
				plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FISHING_BOATS"));
				boatPlots.push_back(plot);
				start = plot;
			}
			else if (plot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && !plot->isPeak())
			{
				plot->setBonusType(NO_BONUS);
				plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_COTTAGE"));
				landPlots.push_back(plot);
			}
		}
		if (!start)
			continue;
		CvUnit* workboat = victim.initUnit(type<UnitTypes>("UNIT_WORKBOAT"), boatPlots.front()->getX(), boatPlots.front()->getY());
		const IDInfo workboatId = workboat->getIDInfo();
		CvUnit* pirate = barbarians().initUnit(type<UnitTypes>("UNIT_MARAUDER"), start->getX(), start->getY(), UNITAI_PIRATE_SEA);
		if (start == workboat->plot())
			workboat->kill(false);
		const IDInfo pirateId = pirate->getIDInfo();
		for (int turn = 0; turn < 12; turn++)
		{
			preventBankruptcy();
			playTurns(1);
			const CvUnit* ship = ::getUnit(pirateId);
			if (!ship)
				break;
			CHECK(ship->plot()->isWater());
			CHECK(!ship->plot()->isCity());
			blockades += ship->isBlockading();
		}
		for (const CvPlot* plot : boatPlots)
			boats += plot->getImprovementType() == NO_IMPROVEMENT;
		for (const CvPlot* plot : landPlots)
			land += plot->getImprovementType() == NO_IMPROVEMENT;
		sunk += !::getUnit(workboatId);
		if (getenv("SHOW_TURNS"))
			printf("PIRATE map %d: of %zu boats and %zu cottages, looted so far %d and %d; sunk %d, blockade turns %d, alive %d\n", seed, boatPlots.size(), landPlots.size(), boats, land, sunk, blockades, ::getUnit(pirateId) != NULL);
	}
	CHECK_USUAL(boats >= 10);
	CHECK_EQUAL(0, land);
	CHECK_USUAL(sunk > 0);
	CHECK_USUAL(blockades > 5);
}

// Three players have two cities each, and nobody lives on the island of the fourth. Returns that island.
static CvArea* startWithEmptyIsland(int seed)
{
	startGame("ERA_ANCIENT", seed, ISLANDS);
	playTurns(1);
	CvPlayer& missing = GET_PLAYER((PlayerTypes)3);
	CvArea* island = missing.getStartingPlot()->area();
	missing.killCities();
	missing.killUnits();
	missing.verifyAlive();
	CHECK(!missing.isAlive());
	for (int i = 0; i < 3; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		for (int j = 0; j < GC.getMap().numPlots() && player.getNumCities() < 2; j++)
		{
			const CvPlot* plot = GC.getMap().plotByIndex(j);
			if (plot->area() == player.getStartingPlot()->area() && player.canFound(plot->getX(), plot->getY()))
				player.found(plot->getX(), plot->getY());
		}
	}
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		if (GC.getMap().plotByIndex(i)->area() == island)
			GC.getMap().plotByIndex(i)->setOwner(NO_PLAYER, false, false);
	barbarians().killUnits();
	for (int i = 0; i < 200; i++)
		GC.getGame().incrementElapsedGameTurns();
	CHECK_EQUAL(0, island->getNumOwnedTiles());
	return island;
}

static std::map<const CvPlot*, int> ratings(const CvArea* area)
{
	CvPlayerAI::CvFoundSettings settings(barbarians(), false);
	settings.iMinRivalRange = GC.getDefineINT("MIN_BARBARIAN_CITY_STARTING_DISTANCE");
	std::map<const CvPlot*, int> result;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->area() == area)
			result[plot] = barbarians().AI_foundValue_bulk(plot->getX(), plot->getY(), settings);
	}
	return result;
}

TEST(barbarians_choose_good_places_on_uninhabited_continents)
{
	int founded = 0;
	for (int seed = 1; seed <= 6; seed++)
	{
		const CvArea* island = startWithEmptyIsland(seed);
		const std::map<const CvPlot*, int> rated = ratings(island);
		int best = 0;
		for (const auto& place : rated)
			best = std::max(best, place.second);
		for (int attempt = 0; attempt < 300 && barbarians().getNumCities() == 0; attempt++)
			Access::cities(GC.getGame());
		int loop;
		const CvCity* city = barbarians().firstCity(&loop);
		if (!city || city->area() != island)
			continue;
		founded++;
		CHECK(best > 0 && rated.at(city->plot()) >= best * 9 / 10);
	}
	CHECK_USUAL(founded >= 4);
}

// Barbarians without land to raid send ships. The more people share their land, the less they care about the sea.
TEST(barbarians_on_an_island_build_ships)
{
	for (MapKind map : {ISLANDS, ONE_CONTINENT})
	{
		startGame("ERA_CLASSICAL", 41, map);
		playTurns(2);
		CvPlayer& barbarians = ::barbarians();
		CvPlot* coast = NULL;
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (plot->isCoastalLand(20) && !plot->isPeak() && !plot->isOwned() && !plot->isGoody() && plot->getNumUnits() == 0 && barbarians.canFound(plot->getX(), plot->getY()))
				coast = plot;
		}
		if (!coast)
			continue;
		const int x = coast->getX(), y = coast->getY();
		barbarians.found(x, y);
		CvCityAI* city = (CvCityAI*)coast->getPlotCity();
		city->setCultureTimes100(BARBARIAN_PLAYER, 100000, true, true);
		GET_TEAM(BARBARIAN_TEAM).setHasTech(type<TechTypes>("TECH_SAILING"), true, BARBARIAN_PLAYER, false, false);
		const UnitTypes galley = type<UnitTypes>("UNIT_GALLEY");
		if (!city->canTrain(galley))
			continue;
		for (int i = 0; i < 4; i++)
		{
			barbarians.initUnit(type<UnitTypes>("UNIT_ARCHER"), x, y, UNITAI_CITY_DEFENSE);
			barbarians.initUnit(type<UnitTypes>("UNIT_WARRIOR"), x, y, UNITAI_ATTACK);
			barbarians.initUnit(type<UnitTypes>("UNIT_WORKER"), x, y, UNITAI_WORKER);
		}
		const auto countShips = [&]
		{
			int ships = 0;
			for (int i = 0; i < 300; i++)
			{
				city->clearOrderQueue();
				city->AI_chooseProduction();
				CHECK(city->isProduction());
				ships += city->getProductionUnit() == galley;
			}
			return ships;
		};
		const int ships = countShips();
		if (city->AI_calculateWaterWorldPercent() <= 30)
			CHECK_EQUAL(0, ships);
		else
		{
			CHECK(ships > 20);
			CvPlot* sea = NULL;
			for (int i = 0; i < NUM_DIRECTION_TYPES && !(sea && sea->area() == city->waterArea(true)); i++)
				sea = plotDirection(x, y, (DirectionTypes)i);
			for (int i = 0; i < 5; i++)
				barbarians.initUnit(galley, sea->getX(), sea->getY(), UNITAI_ASSAULT_SEA);
			CHECK_EQUAL(0, countShips());
		}
		CHECK_USUAL((ships > 0) == (map == ISLANDS));
	}
}

// A ship of the barbarians next to a weaker ship attacks it, and plunders the fishing boats of a city otherwise.
TEST(barbarian_ships_attack_and_plunder)
{
	for (bool enemyShip : {true, false})
	{
		startGame("ERA_CLASSICAL", 43, ISLANDS);
		playTurns(2);
		CvPlayer &owner = GET_PLAYER((PlayerTypes)1), &barbarians = ::barbarians();
		CvPlot *start = NULL, *target = NULL;
		for (int i = 0; i < GC.getMap().numPlots() && !target; i++)
		{
			CvPlot* coast = GC.getMap().plotByIndex(i);
			if (!coast->isCoastalLand(20) || coast->getNumUnits() > 0 || !owner.canFound(coast->getX(), coast->getY()))
				continue;
			for (int j = 0; j < NUM_CARDINALDIRECTION_TYPES && !target; j++)
			{
				CvPlot* boats = plotCardinalDirection(coast->getX(), coast->getY(), (CardinalDirectionTypes)j);
				CvPlot* next = boats ? plotCardinalDirection(boats->getX(), boats->getY(), (CardinalDirectionTypes)j) : NULL;
				if (next && boats->isWater() && !boats->isLake() && !boats->isImpassable() && boats->getNumUnits() == 0 && next->isWater() && !next->isImpassable() && next->isAdjacentToLand() && next->getNumUnits() == 0)
				{
					start = next;
					target = boats;
					owner.found(coast->getX(), coast->getY());
				}
			}
		}
		CHECK(target);
		CHECK_EQUAL(owner.getID(), target->getOwner());
		CHECK(target->getWorkingCity());
		const ImprovementTypes boats = type<ImprovementTypes>("IMPROVEMENT_FISHING_BOATS");
		target->setImprovementType(boats);
		owner.changeWinsVsBarbs(10); // The first victories against barbarians are almost certain.
		IDInfo ship;
		if (enemyShip)
		{
			CvUnit* galley = owner.initUnit(type<UnitTypes>("UNIT_GALLEY"), target->getX(), target->getY());
			galley->setDamage(80);
			galley->setImmobileTimer(5);
			ship = galley->getIDInfo();
		}
		barbarians.initUnit(type<UnitTypes>("UNIT_TRIREME"), start->getX(), start->getY(), UNITAI_ATTACK_SEA);
		for (int turn = 0; turn < (enemyShip ? 2 : 6) && target->getImprovementType() == boats; turn++)
			playTurns(1);
		if (enemyShip)
			CHECK_USUAL(!::getUnit(ship));
		else
			CHECK_USUAL(target->getImprovementType() != boats);
	}
}

// Depending on the difficulty, the first victories against barbarians are almost certain, even for a much weaker unit.
TEST(the_first_victories_against_barbarians_are_easy)
{
	TestEngine::GameRules rules;
	rules.handicap = "HANDICAP_SETTLER";
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"}, "ERA_ANCIENT", 20, 1, rules);
	CvPlayer &player = GET_PLAYER((PlayerTypes)0), &barbarians = ::barbarians();
	const int easy = GC.getHandicapInfo(player.getHandicapType()).getFreeWinsVsBarbs();
	CHECK_EQUAL(5, easy);
	for (bool attack : {true, false})
	{
		int victories[2] = {0, 0};
		for (int i = 0; i < 60; i++)
		{
			const bool free = i % 2 == 0;
			player.changeWinsVsBarbs((free ? 0 : easy) - player.getWinsVsBarbs());
			CvUnit* own = player.initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5, 5);
			CvUnit* barbarian = barbarians.initUnit(type<UnitTypes>("UNIT_AXEMAN"), 6, 5);
			const IDInfo ownId = own->getIDInfo(), barbarianId = barbarian->getIDInfo();
			own->setMoves(0);
			barbarian->setMoves(0);
			if (attack)
				own->attack(barbarian->plot(), true);
			else
				barbarian->attack(own->plot(), true);
			own = ::getUnit(ownId);
			barbarian = ::getUnit(barbarianId);
			const bool won = own && !own->isDead();
			CHECK(won != (barbarian && !barbarian->isDead()));
			victories[free] += won;
			CHECK_EQUAL((free ? 0 : easy) + won, player.getWinsVsBarbs());
			if (own)
				own->kill(false);
			if (barbarian)
				barbarian->kill(false);
		}
		CHECK_EQUAL(30, victories[true]);
		CHECK(victories[false] < 10);
	}
}
