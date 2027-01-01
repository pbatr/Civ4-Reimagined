#include "Testing.h"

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
