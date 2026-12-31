#include "engine/WholeGame.h"

// Cities on another continent than the capital are colonies. They have their own rules for maintenance, religion and trade.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

// The first civilization has a capital at (5, 3) and a second city at (5, 7). Water separates the two halves of the map.
static void startWithTwoContinents(const char* civilization, const char* era)
{
	TestEngine::newGame({civilization, "CIVILIZATION_FRANCE"}, era, 24);
	for (int x = 0; x < GC.getMap().getGridWidth(); x++)
		for (int y = 10; y <= 12; y++)
			GC.getMap().plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	for (int i = 0; i < 2; i++)
		player(i).setCurrentEra(type<EraTypes>(era));
	player(1).found(18, 5);
	player(0).found(5, 4);
}

static CvCity* foundCity(int x, int y)
{
	player(0).found(x, y);
	CvCity* city = GC.getMap().plot(x, y)->getPlotCity();
	city->setPopulation(5);
	return city;
}

static void checkMaintenance(const char* when)
{
	int loop, total = 0;
	for (CvCity* city = player(0).firstCity(&loop); city; city = player(0).nextCity(&loop))
	{
		const int before = city->getMaintenanceTimes100();
		city->updateMaintenance();
		if (before != city->getMaintenanceTimes100())
			failTest(__FILE__, __LINE__, std::string("maintenance ") + when + " is " + std::to_string(before) + ", but should be " + std::to_string(city->getMaintenanceTimes100()));
		total += city->getMaintenanceTimes100();
	}
	CHECK_EQUAL(total / 100, player(0).getTotalMaintenance());
}

TEST(a_new_capital_changes_which_cities_are_colonies)
{
	startWithTwoContinents("CIVILIZATION_CHINA", "ERA_RENAISSANCE");
	CvCity* first = player(0).getCapitalCity();
	CvCity* second = foundCity(5, 8);
	CvCity* overseas = foundCity(5, 17);
	CHECK(first->area() != overseas->area());
	CHECK(!second->isColony());
	CHECK(overseas->isColony());
	checkMaintenance("after founding cities");

	const BuildingTypes palace = type<BuildingTypes>("BUILDING_PALACE");
	first->setNumRealBuilding(palace, 0);
	overseas->setNumRealBuilding(palace, 1);
	CHECK_EQUAL(overseas, player(0).getCapitalCity());
	CHECK(first->isColony() && second->isColony() && !overseas->isColony());
	checkMaintenance("after moving the capital");
}

TEST(losing_the_capital_moves_the_government)
{
	startWithTwoContinents("CIVILIZATION_CHINA", "ERA_RENAISSANCE");
	foundCity(5, 8);
	CvCity* overseas = foundCity(5, 17);
	overseas->setPopulation(15);
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	player(1).acquireCity(player(0).getCapitalCity(), true, false, true);
	CHECK_EQUAL(overseas, player(0).getCapitalCity());
	CHECK(!overseas->isColony());
	checkMaintenance("after losing the capital");
}

static void adoptReligion(ReligionTypes religion)
{
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	player(0).setLastStateReligion(religion);
	CHECK_EQUAL(religion, player(0).getStateReligion());
}

TEST(spanish_colonies_with_the_state_religion)
{
	startWithTwoContinents("CIVILIZATION_SPAIN", "ERA_RENAISSANCE");
	CvCity* overseas = foundCity(5, 17);
	checkMaintenance("in a new colony");
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	player(0).getCapitalCity()->setHasReligion(religion, true, false, false);
	adoptReligion(religion);
	const UnitTypes conquistador = (UnitTypes)GC.getCivilizationInfo(player(0).getCivilizationType()).getCivilizationUnits(type<UnitClassTypes>("UNITCLASS_CUIRASSIER"));
	team(0).setHasTech((TechTypes)GC.getUnitInfo(conquistador).getPrereqAndTech(), true, (PlayerTypes)0, false, false);
	const int before = overseas->calculateDistanceMaintenanceTimes100(), units = player(0).getUnitClassCount(type<UnitClassTypes>("UNITCLASS_CUIRASSIER"));
	for (int i = 0; i < 100 && !overseas->isHasReligion(religion); i++)
		player(0).initUnit(type<UnitTypes>("UNIT_CHRISTIAN_MISSIONARY"), 5, 17)->spread(religion);
	CHECK(overseas->isHasReligion(religion));
	CHECK_EQUAL(before / 2, overseas->calculateDistanceMaintenanceTimes100());
	CHECK_EQUAL(units + 1, player(0).getUnitClassCount(type<UnitClassTypes>("UNITCLASS_CUIRASSIER")));
	checkMaintenance("after spreading the state religion to a colony");
}

// The Khmer can have any number of priests in cities with a temple of their state religion.
TEST(khmer_priests_follow_the_state_religion)
{
	startWithTwoContinents("CIVILIZATION_KHMER", "ERA_MEDIEVAL");
	const ReligionTypes hinduism = type<ReligionTypes>("RELIGION_HINDUISM"), buddhism = type<ReligionTypes>("RELIGION_BUDDHISM");
	const SpecialistTypes priest = type<SpecialistTypes>("SPECIALIST_PRIEST");
	CvCity* city = player(0).getCapitalCity();
	city->setPopulation(10);
	for (ReligionTypes religion : {hinduism, buddhism})
		city->setHasReligion(religion, true, false, false);
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_HINDU_TEMPLE"), 1);
	CHECK(!city->isSpecialistValid(priest, 10));
	adoptReligion(hinduism);
	CHECK(city->isSpecialistValid(priest, 10));
	adoptReligion(buddhism);
	CHECK(!city->isSpecialistValid(priest, 10));
	adoptReligion(hinduism);
	CHECK(city->isSpecialistValid(priest, 10));
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_SECULARISM"));
	CHECK(!city->isSpecialistValid(priest, 10));
}

TEST(carthage_keeps_the_effect_of_its_first_government)
{
	startWithTwoContinents("CIVILIZATION_CARTHAGE", "ERA_CLASSICAL");
	const CivicOptionTypes government = type<CivicOptionTypes>("CIVICOPTION_GOVERNMENT");
	const CivicTypes autocracy = type<CivicTypes>("CIVIC_AUTOCRACY"), dynasticism = type<CivicTypes>("CIVIC_DYNASTICISM"), cityStates = type<CivicTypes>("CIVIC_CITY_STATES");
	const auto bonus = [&](CivicTypes civic) { return player(0).getMilitaryProductionModifier() - GC.getCivicInfo(civic).getMilitaryProductionModifier(); };
	const int before = bonus(player(0).getCivics(government));
	player(0).setCivics(government, autocracy);
	CHECK_EQUAL(autocracy, player(0).getLegacyCivic());
	CHECK_EQUAL(before, bonus(autocracy));
	for (CivicTypes civic : {dynasticism, cityStates})
	{
		player(0).setCivics(government, civic);
		CHECK_EQUAL(before + 25, bonus(civic));
	}
	player(0).setCivics(government, autocracy);
	CHECK_EQUAL(before, bonus(autocracy));
	CHECK_EQUAL(autocracy, player(0).getLegacyCivic());
}

TEST(colonies_become_more_expensive_when_other_civilizations_enter_a_new_era)
{
	startWithTwoContinents("CIVILIZATION_CHINA", "ERA_CLASSICAL");
	foundCity(5, 17);
	const int before = player(0).getTotalMaintenance();
	player(1).setCurrentEra(type<EraTypes>("ERA_RENAISSANCE"));
	checkMaintenance("after the other civilization has entered a new era");
	CHECK(player(0).getTotalMaintenance() > before);
	player(1).getCapitalCity()->kill(true);
	player(1).setAlive(false);
	checkMaintenance("after the other civilization has died");
	CHECK(player(0).getTotalMaintenance() < before + 1);
}

struct SplitAccess : CvPlayerAI
{
	static void split(CvPlayerAI& player) { (player.*&SplitAccess::AI_doSplit)(); }
};

static bool isReleased(bool rich)
{
	startWithTwoContinents("CIVILIZATION_CHINA", "ERA_INDUSTRIAL");
	player(0).getCapitalCity()->setPopulation(12);
	CvUnit* guard = NULL;
	for (int x : {5, 10})
	{
		CvCity* city = foundCity(x, 17);
		city->setPopulation(rich ? 12 : 1);
		if (rich)
			city->changeBaseYieldRate(YIELD_PRODUCTION, 60);
		else
			city->changeMaintenanceModifier(400);
		city->updateMaintenance();
		guard = player(0).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), x, 17);
	}
	const int guardID = guard->getID();
	const int before = GC.getGame().countCivPlayersAlive();
	SplitAccess::split(player(1)); // It has no colonies.
	CHECK_EQUAL(before, GC.getGame().countCivPlayersAlive());
	SplitAccess::split(player(0));
	const bool released = GC.getGame().countCivPlayersAlive() > before;
	const CvPlot* plot = GC.getMap().plot(5, 17);
	CHECK_EQUAL(released, plot->getOwner() != player(0).getID());
	if (released)
	{
		CHECK_EQUAL(player(0).getID(), GET_PLAYER(plot->getOwner()).getParent());
		CHECK(GET_TEAM(plot->getTeam()).isVassal(player(0).getTeam()));
		// The guards are handed over to the new country.
		const CvUnit* left = player(0).getUnit(guardID);
		CHECK(left == NULL || left->isDelayedDeath());
		const CvPlayer& heir = GET_PLAYER(plot->getOwner());
		CHECK_EQUAL(2, heir.getUnitClassCount((UnitClassTypes)GC.getUnitInfo(type<UnitTypes>("UNIT_MUSKETMAN")).getUnitClassType()));
		CHECK(plot->getNumDefenders(plot->getOwner()) > 0);
	}
	CHECK_EQUAL(released ? 1 : 3, player(0).getNumCities());
	checkMaintenance("after a decision about colonies");
	return released;
}

TEST(only_colonies_that_cost_more_than_they_give_are_released)
{
	CHECK(isReleased(false));
	CHECK(!isReleased(true));
}
