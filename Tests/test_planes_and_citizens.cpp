#include "engine/WholeGame.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

// Fills a carrier in the harbour with fighters, and the city with others.
static int unloadFighters(int alreadyInCity)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	player(0).found(5, 1);
	CvCity* city = player(0).getCapitalCity();
	const UnitTypes fighter = type<UnitTypes>("UNIT_FIGHTER");
	const int space = city->getAirUnitCapacity((TeamTypes)0) - alreadyInCity;
	for (int i = 0; i < alreadyInCity; i++)
		player(0).initUnit(fighter, 5, 1)->setTransportUnit(NULL);
	CvUnit* carrier = player(0).initUnit(type<UnitTypes>("UNIT_CARRIER"), 5, 1);
	std::vector<CvUnit*> onBoard;
	for (int i = 0; i < carrier->cargoSpace(); i++)
	{
		CvUnit* unit = player(0).initUnit(fighter, 5, 1);
		unit->setTransportUnit(carrier);
		CHECK(unit->isCargo());
		onBoard.push_back(unit);
	}
	CHECK(!onBoard.empty());
	CHECK_EQUAL(alreadyInCity, at(5, 1)->countNumAirUnits((TeamTypes)0)); // Those on board don't need space in the city.
	int unloaded = 0;
	for (CvUnit* unit : onBoard)
		if (unit->canUnload())
		{
			unit->unload();
			CHECK(!unit->isCargo());
			unloaded++;
		}
	CHECK_EQUAL(std::min(space, (int)onBoard.size()), unloaded);
	return unloaded;
}

TEST(planes_only_leave_a_carrier_when_the_city_has_space)
{
	const int unloaded = unloadFighters(0);
	CHECK(unloaded > 1);
	CHECK_EQUAL(unloaded - 1, unloadFighters(1));
	CHECK_EQUAL(0, unloadFighters(unloaded));
}

TEST(planes_can_not_leave_a_carrier_at_sea)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	CvUnit* carrier = player(0).initUnit(type<UnitTypes>("UNIT_CARRIER"), 5, 0);
	CvUnit* fighter = player(0).initUnit(type<UnitTypes>("UNIT_FIGHTER"), 5, 0);
	fighter->setTransportUnit(carrier);
	CHECK(!fighter->canUnload());
}

static int working(const CvCity* city)
{
	int count = 0;
	for (int i = 0; i < NUM_CITY_PLOTS; i++)
		count += i != CITY_HOME_PLOT && city->isWorkingPlot(i);
	return count;
}

static int specialists(const CvCity* city)
{
	int count = 0;
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
		count += city->getSpecialistCount((SpecialistTypes)i);
	return count;
}

// A player clicks on the plus and minus next to the specialists. Nobody appears out of nowhere, and nobody gets lost.
TEST(citizens_change_their_job_when_the_player_clicks)
{
	for (const bool automated : {false, true})
	{
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_CLASSICAL");
		player(0).found(10, 10);
		CvCity* city = player(0).getCapitalCity();
		city->setPopulation(8);
		city->changeExtraHappiness(20);
		city->setNumRealBuilding(type<BuildingTypes>("BUILDING_LIBRARY"), 1);
		city->AI_assignWorkingPlots();
		city->setCitizensAutomated(automated);
		const SpecialistTypes scientist = type<SpecialistTypes>("SPECIALIST_SCIENTIST"), citizen = (SpecialistTypes)GC.getDefineINT("DEFAULT_SPECIALIST");
		const int places = city->getMaxSpecialistCount(scientist);
		CHECK(places > 0);
		const auto click = [&](SpecialistTypes specialist, int change)
		{
			city->doTask(TASK_CHANGE_SPECIALIST, specialist, change);
			CHECK_EQUAL(city->getPopulation() + city->totalFreeSpecialists(), working(city) + specialists(city));
		};
		while (city->getSpecialistCount(scientist) > 0)
		{
			const int before = city->getSpecialistCount(scientist);
			click(scientist, -1);
			if (city->getSpecialistCount(scientist) == before)
				break;
		}
		const int start = city->getSpecialistCount(scientist);
		for (int i = 0; i < places + 2; i++)
			click(scientist, 1); // The last clicks can come before the interface has hidden the plus.
		CHECK_EQUAL(places, city->getSpecialistCount(scientist)); // There isn't space for more.
		click(scientist, -1);
		CHECK_EQUAL(std::max(start, places - 1), city->getSpecialistCount(scientist));
		if (!automated)
		{
			// Whoever loses the job becomes a citizen. Without that job, they go back to the land.
			const int idle = city->getSpecialistCount(citizen), farmers = working(city);
			CHECK(idle > 0);
			click(citizen, -1);
			CHECK_EQUAL(idle - 1, city->getSpecialistCount(citizen));
			CHECK_EQUAL(farmers + 1, working(city));
		}
	}
}

struct Pilot : CvUnitAI
{
	static int rate(CvUnit* plane, CvPlot* base) { return (static_cast<CvUnitAI*>(plane)->*&Pilot::AI_airOffenseBaseValue)(base); }
};

// A city that lost its airport can have more planes than space. This must not be a problem if it needs no planes for its defense.
TEST(planes_can_stay_in_cities_without_enough_space)
{
	TestEngine::GameRules rules;
	rules.options = {GAMEOPTION_ALWAYS_PEACE};
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MODERN", 20, 1, rules);
	CvPlayer& ai = GET_PLAYER((PlayerTypes)1);
	ai.found(8, 8);
	CvCity* city = ai.getCapitalCity();
	CHECK_EQUAL(0, static_cast<CvCityAI*>(city)->AI_neededAirDefenders());
	for (int i = 0; i < 20; i++) // Planes only stay where there are enough defenders.
		ai.initUnit(type<UnitTypes>("UNIT_INFANTRY"), 8, 8);
	CvUnit* plane = NULL;
	for (int i = 0; i < city->getAirUnitCapacity(city->getTeam()); i++)
		plane = ai.initUnit(type<UnitTypes>("UNIT_BOMBER"), 8, 8);
	CHECK_EQUAL(0, city->plot()->airUnitSpaceAvailable(city->getTeam()));
	const int full = Pilot::rate(plane, city->plot());
	for (int i = 0; i < 3; i++)
		ai.initUnit(type<UnitTypes>("UNIT_BOMBER"), 8, 8);
	CHECK_EQUAL(-3, city->plot()->airUnitSpaceAvailable(city->getTeam()));
	CHECK(Pilot::rate(plane, city->plot()) < full);
}

struct Traveler : CvUnitAI
{
	static bool travel(CvUnit* unit) { return (((CvUnitAI*)unit)->*&Traveler::AI_travelToUpgradeCity)(); }
};

// An airplane of the AI that can be upgraded flies to a city that can build the better one. If no city has space, it must
// do something else. Otherwise it tries the same flight again and again, and does nothing in its turn.
TEST(airplanes_look_for_an_upgrade_where_they_can_land)
{
	for (int full = 0; full <= 2; full++)
	{
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
		const UnitTypes fighter = type<UnitTypes>("UNIT_FIGHTER"), jet = type<UnitTypes>("UNIT_JET_FIGHTER"), carrier = type<UnitTypes>("UNIT_CARRIER");
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			GET_TEAM((TeamTypes)1).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
		player(1).found(5, 1);
		player(1).found(12, 1);
		CvUnit* ship = player(1).initUnit(carrier, 8, 0, UNITAI_CARRIER_SEA);
		CvUnit* cargo[2];
		for (CvUnit*& unit : cargo)
		{
			unit = player(1).initUnit(fighter, 8, 0, UNITAI_CARRIER_AIR);
			unit->setTransportUnit(ship);
		}
		int loop, filled = 0;
		for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop))
		{
			for (const char* bonus : {"BONUS_ALUMINUM", "BONUS_OIL", "BONUS_IRON"})
				city->changeFreeBonus(type<BonusTypes>(bonus), 1);
			CHECK(city->canTrain(jet, false, false, true));
			if (filled++ < full)
				while (city->plot()->airUnitSpaceAvailable((TeamTypes)1) > 0)
					player(1).initUnit(jet, city->getX(), city->getY(), UNITAI_DEFENSE_AIR);
		}
		CHECK_EQUAL(2, filled);
		player(1).setTurnActive(true, false);
		for (CvUnit* unit : cargo)
			unit->setMoves(0);
		const bool flies = Traveler::travel(cargo[0]);
		CHECK_EQUAL(full < 2, flies);
		CHECK_EQUAL(full < 2, cargo[0]->plot()->isCity());
		CHECK_EQUAL(full == 2, cargo[0]->isCargo());
		if (full == 2)
			for (CvUnit* unit : cargo) // The DLL checks that nobody is stuck.
			{
				((CvSelectionGroupAI*)unit->getGroup())->AI_update();
				CHECK(!unit->getGroup()->readyToMove() || unit->hasMoved());
			}
	}
}

// The player watches a plane's flight for a while. Meanwhile, the battle isn't over. Fighters can intercept the plane on its way.
TEST(the_player_watches_air_strikes_to_the_end)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"}, "ERA_MODERN", 20, 1);
	CvPlayer &human = GET_PLAYER((PlayerTypes)0), &enemy = GET_PLAYER((PlayerTypes)1);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	human.found(5, 5);
	enemy.found(9, 5);
	CvPlot *base = GC.getMap().plot(5, 5), *target = GC.getMap().plot(8, 5), *airport = GC.getMap().plot(9, 5);
	target->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, false);
	CHECK(!human.isOption(PLAYEROPTION_QUICK_ATTACK));
	const int duration = GC.getMissionInfo(MISSION_AIRSTRIKE).getTime();
	CHECK(duration > 1);
	int intercepted = 0, hits = 0;
	for (int i = 0; i < 40; i++)
	{
		CvUnit* plane = human.initUnit(type<UnitTypes>("UNIT_BOMBER"), 5, 5);
		CvUnit* soldier = enemy.initUnit(type<UnitTypes>("UNIT_INFANTRY"), 8, 5);
		CvUnit* fighter = enemy.initUnit(type<UnitTypes>("UNIT_FIGHTER"), 9, 5);
		if (i % 2)
			fighter->getGroup()->setActivityType(ACTIVITY_INTERCEPT);
		const IDInfo ids[] = {plane->getIDInfo(), soldier->getIDInfo(), fighter->getIDInfo()};
		CHECK(plane->canMoveInto(target, true));
		plane->attack(target, false);
		CHECK_EQUAL(duration, plane->getCombatTimer());
		CHECK(plane->isAttacking() || plane->isDelayedDeath());
		const bool met = plane->isFighting();
		if (met)
			CHECK(i % 2 && plane->getCombatUnit() == fighter);
		CHECK_EQUAL(met, soldier->getDamage() == 0);
		intercepted += met;
		hits += !met;
		for (int update = 1; update < duration; update++)
		{
			plane->updateCombat();
			CHECK_EQUAL(duration - update, plane->getCombatTimer());
			CHECK(plane->isAttacking() || plane->isDelayedDeath());
			CHECK_EQUAL(met, plane->isFighting());
		}
		plane->updateCombat();
		plane = ::getUnit(ids[0]);
		if (plane && !plane->isDead())
		{
			CHECK(!plane->isAttacking() && !plane->isFighting());
			CHECK(plane->isMadeAttack());
		}
		for (const IDInfo& id : ids)
			if (CvUnit* unit = ::getUnit(id))
			{
				CHECK(!unit->getCombatUnit());
				unit->kill(false);
			}
		CHECK(!base->isFighting() && !target->isFighting() && !airport->isFighting());
	}
	CHECK(intercepted > 0);
	CHECK(hits > 0);
}

// Two bombers start from the same city, and fighters from another city intercept both of them at the same time.
TEST(the_player_watches_two_dogfights_at_once)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"}, "ERA_MODERN", 20, 1);
	CvPlayer &human = GET_PLAYER((PlayerTypes)0), &enemy = GET_PLAYER((PlayerTypes)1);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	human.found(5, 5);
	enemy.found(9, 5);
	CvPlot* targets[] = {GC.getMap().plot(8, 5), GC.getMap().plot(8, 6)};
	for (CvPlot* target : targets)
		target->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, false);
	int both = 0;
	for (int i = 0; i < 40; i++)
	{
		std::vector<IDInfo> planes, others;
		for (CvPlot* target : targets)
		{
			planes.push_back(human.initUnit(type<UnitTypes>("UNIT_BOMBER"), 5, 5)->getIDInfo());
			others.push_back(enemy.initUnit(type<UnitTypes>("UNIT_INFANTRY"), target->getX(), target->getY())->getIDInfo());
			CvUnit* fighter = enemy.initUnit(type<UnitTypes>("UNIT_FIGHTER"), 9, 5);
			fighter->getGroup()->setActivityType(ACTIVITY_INTERCEPT);
			others.push_back(fighter->getIDInfo());
		}
		for (int j = 0; j < 2; j++)
			::getUnit(planes[j])->attack(targets[j], false);
		const CvUnit *first = ::getUnit(planes[0]), *second = ::getUnit(planes[1]);
		if (first->isFighting() && second->isFighting())
		{
			both++;
			CHECK(first->getCombatUnit() != second->getCombatUnit());
		}
		for (int update = 0; update < 100; update++)
			for (const IDInfo& plane : planes)
				if (CvUnit* unit = ::getUnit(plane))
					if (unit->isAttacking() || unit->isFighting())
						unit->updateCombat();
		planes.insert(planes.end(), others.begin(), others.end());
		for (const IDInfo& id : planes)
			if (CvUnit* unit = ::getUnit(id))
			{
				CHECK(!unit->isAttacking() && !unit->isFighting());
				unit->kill(false);
			}
		CHECK(!GC.getMap().plot(5, 5)->isFighting() && !GC.getMap().plot(9, 5)->isFighting());
	}
	CHECK(both > 0);
}

struct FighterPilot : CvUnitAI
{
	static void defend(CvUnit* plane) { (static_cast<CvUnitAI*>(plane)->*&FighterPilot::AI_airDefensiveCity)(); }
};

// Planes stay away from a city that will fall. Only the ratio of both armies matters, even if they consist of hundreds of modern units.
TEST(planes_avoid_cities_that_will_fall)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE", "CIVILIZATION_ROME"}, "ERA_MODERN", 20, 1);
	CvPlayerAI& ai = player(1);
	ai.setCurrentEra(type<EraTypes>("ERA_MODERN")); // Nobody has technologies here, but later eras need more defenders.
	ai.found(5, 5);
	ai.found(5, 14);
	player(2).found(14, 14);
	for (int y : {5, 14}) // Large cities need more fighters.
		GC.getMap().plot(5, y)->getPlotCity()->setPopulation(y == 14 ? 40 : 5);
	CvPlot *safe = GC.getMap().plot(5, 5), *besieged = GC.getMap().plot(5, 14), *camp = GC.getMap().plot(6, 14);
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
	std::vector<CvUnit*> soldiers;
	for (int i = 0; i < 10; i++)
	{
		ai.initUnit(type<UnitTypes>("UNIT_INFANTRY"), 5, 5);
		soldiers.push_back(ai.initUnit(type<UnitTypes>("UNIT_INFANTRY"), 5, 14));
	}
	for (int i = 0; i < 6; i++)
		ai.initUnit(type<UnitTypes>("UNIT_FIGHTER"), 5, 5, UNITAI_DEFENSE_AIR);
	besieged->getPlotCity()->changeAirUnitCapacity(20);
	camp->changeVisibilityCount((TeamTypes)1, 1, NO_INVISIBLE, false);
	ai.setTurnActive(true, false);
	CvUnit* bomber = ai.initUnit(type<UnitTypes>("UNIT_BOMBER"), 5, 5);
	int peaceful = 0;
	for (bool attacked : {false, true})
	{
		if (attacked)
			for (int i = 0; i < 12; i++)
				soldiers.push_back(player(2).initUnit(type<UnitTypes>("UNIT_MODERN_ARMOR"), 6, 14));
		for (CvPlot* plot : {safe, besieged})
			((CvCityAI*)plot->getPlotCity())->AI_updateNeededFloatingDefenders(); // normally once per turn
		for (int strength = 1; strength <= 256; strength *= 2)
		{
			for (CvUnit* unit : soldiers)
				unit->changeExtraCombatPercent(100 * (strength - 1) - unit->getExtraCombatPercent());
			const int rating = Pilot::rate(bomber, besieged);
			CvUnit* fighter = ai.initUnit(type<UnitTypes>("UNIT_FIGHTER"), 5, 5, UNITAI_DEFENSE_AIR);
			fighter->setMoves(0);
			FighterPilot::defend(fighter);
			CHECK_EQUAL(!attacked, fighter->plot() == besieged);
			if (attacked)
				CHECK(rating > 0 && rating < peaceful / 3);
			else
				peaceful = rating;
			fighter->kill(false);
		}
	}
}

// When a city is founded in a late era, many citizens start to work at once. Food must not seem bad because there is so little of it at first.
TEST(food_is_good_for_starving_cities)
{
	TestEngine::GameRules rules;
	rules.speed = "GAMESPEED_ONLINE";
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE"}, "ERA_FUTURE", 24, 1, rules);
	GET_PLAYER((PlayerTypes)1).found(8, 8);
	CvCity* city = GC.getMap().plot(8, 8)->getPlotCity();
	city->setPopulation(40);
	city->changeExtraHealth(60);
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
	{
		city->setWorkingPlot(i, false);
		city->getCityIndexPlot(i)->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_TOWN"));
	}
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
		city->setSpecialistCount((SpecialistTypes)i, 0);
	city->changeExtraHappiness(city->unhappyLevel() - city->happyLevel()); // just enough, so that it doesn't want to grow
	CHECK(2 * city->growthThreshold() < city->foodConsumption() - city->getYieldRate(YIELD_FOOD));
	city->AI_assignWorkingPlots(); // A check of the DLL fails if food is worth less than nothing.
}

// The player watches a battle. When it is over, the winner advances, and tired units of the same group stay behind in a group of their own.
TEST(tired_units_stay_behind_after_a_battle)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"}, "ERA_MODERN", 20, 1);
	CvPlayer &human = GET_PLAYER((PlayerTypes)0), &enemy = GET_PLAYER((PlayerTypes)1);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	human.found(5, 5);
	enemy.found(12, 5);
	CvPlot *start = GC.getMap().plot(7, 5), *target = GC.getMap().plot(8, 5);
	CvUnit* tank = human.initUnit(type<UnitTypes>("UNIT_TANK"), 7, 5);
	CvUnit* tired[2];
	for (CvUnit*& unit : tired)
	{
		unit = human.initUnit(type<UnitTypes>("UNIT_INFANTRY"), 7, 5);
		unit->joinGroup(tank->getGroup());
		unit->finishMoves();
	}
	enemy.initUnit(type<UnitTypes>("UNIT_WARRIOR"), 8, 5);
	CvSelectionGroup* group = tank->getGroup();
	CHECK_EQUAL(3, group->getNumUnits());
	CHECK(group->getHeadUnit() == tank);
	tank->attack(target, false);
	CHECK(tank->isCombat());
	for (int update = 0; update < 100 && tank->isCombat(); update++)
		group->updateTimers();
	CHECK(!tank->isCombat());
	CHECK(tank->plot() == target);
	CHECK_EQUAL(1, tank->getGroup()->getNumUnits());
	for (CvUnit* unit : tired)
		CHECK(unit->plot() == start);
	CHECK(tired[0]->getGroup() == tired[1]->getGroup());
	CHECK_EQUAL(2, tired[0]->getGroup()->getNumUnits());
}

static std::string jobs(const CvCity& city)
{
	std::string result;
	for (int i = 0; i < NUM_CITY_PLOTS; i++)
		result += city.isWorkingPlot(i) ? 'X' : '.';
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
		result += " " + std::to_string(city.getSpecialistCount((SpecialistTypes)i));
	return result;
}

// As long as nothing changes, a city finds a good distribution and keeps it. Going around in circles over several steps is rare.
TEST(citizens_do_not_swap_their_jobs_back_and_forth)
{
	int cities = 0, restless = 0;
	for (const char* era : {"ERA_ANCIENT", "ERA_CLASSICAL", "ERA_MEDIEVAL", "ERA_RENAISSANCE", "ERA_INDUSTRIAL", "ERA_MODERN"})
	{
		startGame(era, 99);
		playTurns(std::string(era) == "ERA_ANCIENT" ? 100 : 40);
		for (int i = 0; i < 4; i++)
		{
			int loop;
			for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
			{
				for (int pass = 0; pass < 3; pass++)
					city->AI_assignWorkingPlots();
				const std::string before = jobs(*city);
				city->AI_assignWorkingPlots();
				restless += before != jobs(*city);
				cities++;
			}
		}
	}
	if (getenv("SHOW_TURNS"))
		printf("%d of %d cities don't come to rest\n", restless, cities);
	CHECK_USUAL(cities > 50);
	CHECK(restless * 20 <= cities);
}
