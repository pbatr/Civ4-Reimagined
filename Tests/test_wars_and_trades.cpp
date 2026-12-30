#include "engine/WholeGame.h"

// Rules that only matter in wars, or when cities change hands

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

// Row 0 is the coast.
static void startWar(const char* era, const char* civilization = "CIVILIZATION_CHINA")
{
	TestEngine::newGame({civilization, "CIVILIZATION_FRANCE", "CIVILIZATION_GERMANY"}, era, 24);
	for (int i = 0; i < 3; i++)
		player(i).setCurrentEra(type<EraTypes>(era));
	player(0).found(5, 4);
	player(1).found(18, 1);
	player(2).found(12, 12);
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
}

TEST(resistance_does_not_get_longer_when_a_city_is_traded)
{
	for (const char* speed : {"GAMESPEED_MARATHON", "GAMESPEED_EPIC", "GAMESPEED_NORMAL", "GAMESPEED_QUICK"})
	{
		startWar("ERA_MEDIEVAL");
		GC.getInitCore().setGameSpeed(type<GameSpeedTypes>(speed));
		CvCity* city = player(1).getCapitalCity();
		city->setPopulation(8);
		player(1).found(18, 6);
		player(0).acquireCity(city, true, false, true);
		city = at(18, 1)->getPlotCity();
		CHECK_EQUAL(PlayerTypes(0), city->getOwner());
		const int turns = city->getOccupationTimer();
		CHECK(turns > 0);
		player(2).acquireCity(city, false, true, true);
		city = at(18, 1)->getPlotCity();
		CHECK_EQUAL(PlayerTypes(2), city->getOwner());
		CHECK_EQUAL(turns, city->getOccupationTimer());
	}
}

TEST(the_printing_press_ends_the_anger_about_wars_against_the_same_faith)
{
	startWar("ERA_RENAISSANCE");
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	const BuildingTypes press = type<BuildingTypes>("BUILDING_GUTENBERG_PRESS");
	CvCity* city = player(0).getCapitalCity();
	city->setPopulation(20);
	city->setHasReligion(religion, true, false, false);
	player(1).getCapitalCity()->setHasReligion(religion, true, false, false);
	player(1).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	player(1).setLastStateReligion(religion);
	CHECK_EQUAL(religion, player(1).getStateReligion());
	CHECK(city->getReligionPercentAnger() > 0);
	int good = 0, bad = 0;
	const int change = city->getAdditionalHappinessByBuilding(press, good, bad);
	const int before = city->happyLevel() - city->unhappyLevel();
	city->setNumRealBuilding(press, 1);
	CHECK_EQUAL(0, city->getReligionPercentAnger());
	CHECK(change > 0);
	CHECK_EQUAL(before + change, city->happyLevel() - city->unhappyLevel());
}

static void checkCarrier(const char* name, int expected)
{
	startWar("ERA_MODERN");
	const UnitTypes carrierType = type<UnitTypes>(name);
	CvUnit* carrier = player(0).initUnit(carrierType, 5, 0);
	CvUnit* fighter = player(0).initUnit(type<UnitTypes>("UNIT_FIGHTER"), 5, 0);
	const int range = fighter->getUnitInfo().getAirRange(), extra = GC.getUnitInfo(carrierType).getAdditionalCargoRange();
	fighter->setTransportUnit(NULL);
	CHECK_EQUAL(range, fighter->airRange());
	fighter->setTransportUnit(carrier);
	CHECK(fighter->isCargo());
	CHECK_EQUAL(expected, extra);
	CHECK_EQUAL(range + extra, fighter->airRange());
	at(5 + range + extra, 1)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	CHECK(fighter->canReconAt(fighter->plot(), 5 + range + extra, 1));
	CHECK(!fighter->canReconAt(fighter->plot(), 5 + range + extra + 1, 1));
}

TEST(only_supercarriers_extend_the_range_of_aircraft)
{
	checkCarrier("UNIT_CARRIER", 0);
	checkCarrier("UNIT_AMERICAN_SUPERCARRIER", 2);
}

static int plunder(const char* unit)
{
	startWar("ERA_MEDIEVAL");
	CvCity* city = player(1).getCapitalCity();
	city->setPopulation(20);
	city->changeExtraTradeRoutes(5);
	city->plot()->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	CvUnit* ship = player(0).initUnit(type<UnitTypes>(unit), 15, 0);
	const int before = player(0).getGold();
	CHECK(ship->canPlunderCity(city));
	ship->collectBlockadeGold();
	const int gold = player(0).getGold() - before;
	CHECK(gold > 0);
	CHECK(city->isPlundered());
	ship->collectBlockadeGold(); // Only once in a turn
	CHECK_EQUAL(before + gold, player(0).getGold());
	city->doTurn();
	CHECK(!city->isPlundered());
	return gold;
}

TEST(longships_plunder_twice_as_much)
{
	const int galley = plunder("UNIT_GALLEY"), longship = plunder("UNIT_VIKING_LONGSHIP");
	CHECK(abs(longship - 2 * galley) <= 2);
}

struct CityAccess : CvCity
{
	static void destroy(CvCity& city, ReligionTypes old, ReligionTypes next) { (city.*&CityAccess::destroyReligiousBuildings)(old, next); }
	static void spread(CvCity& city) { (city.*&CityAccess::doReligion)(); }
};

TEST(a_religion_that_is_driven_out_loses_its_buildings)
{
	startWar("ERA_MEDIEVAL");
	CvCity* city = player(0).getCapitalCity();
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_CHRISTIANITY"), other = type<ReligionTypes>("RELIGION_ISLAM");
	std::vector<BuildingTypes> buildings;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		if (GC.getBuildingInfo((BuildingTypes)i).getReligionType() == religion || GC.getBuildingInfo((BuildingTypes)i).getReligionType() == other)
		{
			buildings.push_back((BuildingTypes)i);
			city->setNumRealBuilding((BuildingTypes)i, 1);
		}
	CityAccess::destroy(*city, religion, other);
	int destroyed = 0;
	for (const BuildingTypes building : buildings)
	{
		const std::string name = GC.getBuildingInfo(building).getType();
		const bool exists = city->getNumRealBuilding(building) > 0;
		const bool shouldExist = GC.getBuildingInfo(building).getReligionType() == other || (name.find("TEMPLE") == std::string::npos && name.find("MONASTERY") == std::string::npos);
		if (exists != shouldExist)
			failTest(__FILE__, __LINE__, name + (exists ? " still exists" : " was destroyed"));
		destroyed += !exists;
	}
	CHECK(destroyed >= 2);
}

// A strong religion from the neighbor city can replace a weak one, but never the religion of a holy city.
TEST(weak_religions_die_out)
{
	const ReligionTypes weak = type<ReligionTypes>("RELIGION_CHRISTIANITY"), strong = type<ReligionTypes>("RELIGION_ISLAM");
	for (int holy = 0; holy < 2; holy++)
	{
		startWar("ERA_MEDIEVAL");
		CvCity* city = player(0).getCapitalCity();
		CvCity* neighbor = player(0).initCity(city->getX() + 4, city->getY(), true, true);
		CvCity* far = player(1).getCapitalCity();
		city->setPopulation(12);
		neighbor->setPopulation(12);
		for (int i = 0; i < GC.getNumReligionInfos(); i++)
			for (CvCity* each : {city, neighbor, far})
				each->setHasReligion((ReligionTypes)i, false, false, false);
		GC.getGame().setHolyCity(strong, neighbor, false);
		GC.getGame().setHolyCity(weak, holy ? city : far, false);
		city->setHasReligion(weak, true, false, false);
		const BuildingTypes temple = type<BuildingTypes>("BUILDING_CHRISTIAN_TEMPLE");
		city->setNumRealBuilding(temple, 1);
		for (int i = 0; i < GC.getNumBuildingInfos(); i++)
			if (GC.getBuildingInfo((BuildingTypes)i).getReligionType() == strong)
				neighbor->setNumRealBuilding((BuildingTypes)i, 1);
		for (int x = city->getX(); x <= neighbor->getX(); x++)
			GC.getMap().plot(x, city->getY())->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
		CHECK(neighbor->isConnectedTo(city));
		player(0).setLastStateReligion(strong);
		for (int turn = 0; turn < 3000 && !city->isHasReligion(strong); turn++)
			CityAccess::spread(*city);
		CHECK(city->isHasReligion(strong));
		CHECK_EQUAL(holy == 1, city->isHasReligion(weak));
		CHECK_EQUAL(holy, city->getNumRealBuilding(temple));
	}
}
