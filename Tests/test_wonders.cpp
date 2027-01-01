#include "Testing.h"

// What single wonders and special buildings promise

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* plotAt(int x, int y) { return GC.getMap().plot(x, y); }
static BuildingTypes building(const char* name) { return type<BuildingTypes>((std::string("BUILDING_") + name).c_str()); }

static CvCity* cityAt(int x, int y)
{
	CvCity* city = plotAt(x, y)->getPlotCity();
	CHECK(city);
	return city;
}

// Two civilizations with two cities each. They know all technologies up to this era.
static void start(const char* era = "ERA_MEDIEVAL")
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_JAPAN"}, era);
	player(0).found(4, 4);
	player(0).found(4, 12);
	player(1).found(15, 4);
	player(1).found(15, 12);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < 2; i++)
	{
		player(i).setCurrentEra(type<EraTypes>(era));
		for (int j = 0; j < GC.getNumTechInfos(); j++)
			if (GC.getTechInfo((TechTypes)j).getEra() <= type<EraTypes>(era))
				team(i).setHasTech((TechTypes)j, true, (PlayerTypes)i, false, false);
	}
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
}

TEST(cities_do_not_resist_the_owner_of_the_statue_of_zeus)
{
	for (const bool zeus : {false, true})
	{
		start("ERA_ANCIENT");
		team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		CvCity* city = cityAt(15, 12);
		city->setPopulation(8);
		plotAt(16, 12)->setCulture((PlayerTypes)1, 500, true, false);
		if (zeus)
			cityAt(4, 4)->setNumRealBuilding(building("STATUE_OF_ZEUS"), 1);
		player(0).acquireCity(city, true, false, true);
		CHECK_EQUAL(zeus, cityAt(15, 12)->getOccupationTimer() == 0);
		CHECK_EQUAL(zeus, plotAt(16, 12)->getCulture((PlayerTypes)1) == 0);
	}
}

TEST(mt_rushmore_halves_war_weariness)
{
	start("ERA_MODERN");
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	team(0).changeWarWeariness((TeamTypes)1, 100000);
	player(0).updateWarWearinessPercentAnger();
	CvCity* city = cityAt(4, 12);
	city->setPopulation(10);
	const int usual = city->getWarWearinessPercentAnger();
	CHECK(usual > 10);
	cityAt(4, 4)->setNumRealBuilding(building("MT_RUSHMORE"), 1);
	CHECK_EQUAL(usual / 2, city->getWarWearinessPercentAnger());
	cityAt(4, 4)->setNumRealBuilding(building("MT_RUSHMORE"), 0);
	CHECK_EQUAL(usual, city->getWarWearinessPercentAnger());
}

TEST(the_gutenberg_press_calms_believers_and_keeps_other_religions_out)
{
	start("ERA_RENAISSANCE");
	const ReligionTypes ours = type<ReligionTypes>("RELIGION_JUDAISM"), theirs = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	GC.getGame().setHolyCity(ours, cityAt(4, 4), false);
	GC.getGame().setHolyCity(theirs, cityAt(15, 4), false);
	player(1).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	player(1).setLastStateReligion(theirs);
	CHECK_EQUAL(theirs, player(1).getStateReligion());
	CvCity* city = cityAt(4, 12);
	city->setHasReligion(theirs, true, false, false);
	CHECK_EQUAL(0, city->getReligionPercentAnger());
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CHECK(city->getReligionPercentAnger() > 0);
	CHECK(!player(0).isNoNonStateReligionSpread());
	cityAt(4, 4)->setNumRealBuilding(building("GUTENBERG_PRESS"), 1);
	CHECK_EQUAL(0, city->getReligionPercentAnger());
	CHECK(player(0).isNoNonStateReligionSpread());
}

TEST(the_great_wall_lowers_the_costs_of_distance_only_on_its_continent)
{
	start();
	// The second city gets an island of its own.
	for (int x = 0; x < GC.getMap().getGridWidth(); x++)
		for (int y : {8, 19})
			plotAt(x, y)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	player(0).found(8, 4);
	CvCity *near = cityAt(8, 4), *island = cityAt(4, 12);
	CHECK(near->area() == cityAt(4, 4)->area() && island->area() != near->area());
	const int costs = near->calculateDistanceMaintenanceTimes100(), ofIsland = island->calculateDistanceMaintenanceTimes100();
	CHECK(costs > 20 && ofIsland > 20);
	cityAt(4, 4)->setNumRealBuilding(building("GREAT_WALL"), 1);
	CHECK(std::abs(costs * 75 / 100 - near->calculateDistanceMaintenanceTimes100()) <= 1);
	CHECK_EQUAL(ofIsland, island->calculateDistanceMaintenanceTimes100());
	CHECK(near->getNumBuilding(building("WALLS")) > 0);
	CHECK_EQUAL(0, island->getNumBuilding(building("WALLS")));
}

TEST(the_pentagon_trains_all_new_units_and_westminster_makes_hurrying_cheaper)
{
	start("ERA_MODERN");
	CvCity* city = cityAt(4, 12);
	const UnitTypes infantry = type<UnitTypes>("UNIT_INFANTRY");
	const int experience = city->getProductionExperience(infantry);
	const int ofOthers = cityAt(15, 4)->getProductionExperience(infantry);
	cityAt(4, 4)->setNumRealBuilding(building("PENTAGON"), 1);
	CHECK_EQUAL(experience + 2, city->getProductionExperience(infantry));
	CHECK_EQUAL(ofOthers, cityAt(15, 4)->getProductionExperience(infantry));

	city->pushOrder(ORDER_CONSTRUCT, building("FACTORY"), -1, false, false, false, true);
	CHECK_EQUAL(building("FACTORY"), city->getProductionBuilding());
	const int cost = city->hurryCost(false);
	CHECK(cost > 50);
	cityAt(4, 4)->setNumRealBuilding(building("WESTMINSTER"), 1);
	CHECK(std::abs(cost * 67 / 100 - city->hurryCost(false)) <= 1);
}

TEST(nobody_is_angry_about_conscription_with_the_olympiastadion)
{
	for (const bool stadium : {false, true})
	{
		start("ERA_MODERN");
		CvCity* city = cityAt(4, 12);
		city->setPopulation(12);
		player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_MILITARY"), type<CivicTypes>("CIVIC_CONSCRIPTION"));
		city->setCulture((PlayerTypes)0, 5000, true, true);
		player(0).setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_TOTALITARIANISM")).getCivicOptionType(), type<CivicTypes>("CIVIC_TOTALITARIANISM"));
		player(0).changeIdeologyInfluence(IDEOLOGY_AUTHORITARIANISM, 1000);
		player(0).updateIdeology();
		CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(0).getIdeology());
		if (stadium)
			cityAt(4, 4)->setNumRealBuilding(building("OLYMPIASTADION"), 1);
		CHECK(city->canConscript());
		city->conscript();
		CHECK(city->getPopulation() < 12);
		CHECK_EQUAL(!stadium, city->getConscriptPercentAnger() > 0);
	}
}

TEST(public_transportation_needs_oil_or_power)
{
	start("ERA_MODERN");
	CvCity* city = cityAt(4, 12);
	const BuildingTypes bus = building("PUBLIC_TRANSPORTATION");
	CHECK(!city->isPower());
	CHECK(!city->hasBonus(type<BonusTypes>("BONUS_OIL")));
	CHECK(!city->canConstruct(bus));
	city->changePowerCount(1, false);
	CHECK(city->canConstruct(bus));
	city->changePowerCount(-1, false);
	CHECK(!city->canConstruct(bus));
	city->changeFreeBonus(type<BonusTypes>("BONUS_OIL"), 1);
	CHECK(city->canConstruct(bus));
}

TEST(epics_need_experienced_units_but_no_scouts)
{
	start("ERA_RENAISSANCE");
	CvCity* city = cityAt(4, 4);
	const BuildingTypes epic = building("HEROIC_EPIC"), trafalgar = building("TRAFALGAR_SQUARE");
	const auto train = [&](const char* unit, int level) { player(0).initUnit(type<UnitTypes>(unit), 4, 4)->setLevel(level); };
	// Great people create the epic, so it has no cost.
	const auto can = [&](BuildingTypes wonder) { return player(0).canConstruct(wonder, false, false, true); };
	CHECK(!can(epic));
	train("UNIT_SCOUT", 6);
	CHECK(!can(epic));
	train("UNIT_AXEMAN", 3);
	CHECK(!can(epic));
	train("UNIT_AXEMAN", 4);
	CHECK(can(epic));
	CHECK(!can(trafalgar));
	train("UNIT_FRIGATE", 2);
	CHECK(!can(trafalgar));
	train("UNIT_FRIGATE", 3);
	CHECK(can(trafalgar));
	CHECK(city->getMilitaryProductionModifier() == 0);
	city->setNumRealBuilding(epic, 1);
	CHECK_EQUAL(100, city->getMilitaryProductionModifier());
}

TEST(broadway_supplies_as_many_musicals_as_the_map_needs)
{
	start("ERA_MODERN");
	const BonusTypes drama = type<BonusTypes>("BONUS_DRAMA");
	CvCity* city = cityAt(4, 4);
	const int before = city->getNumBonuses(drama);
	city->setNumRealBuilding(building("BROADWAY"), 1);
	const int expected = GC.getWorldInfo(GC.getMap().getWorldSize()).getNumFreeBuildingBonuses();
	CHECK(expected > 0);
	CHECK_EQUAL(before + expected, city->getNumBonuses(drama));
	city->setNumRealBuilding(building("BROADWAY"), 0);
	CHECK_EQUAL(before, city->getNumBonuses(drama));
}

TEST(the_odeon_brings_great_people_for_each_wonder)
{
	start();
	CvCity* city = cityAt(4, 4);
	city->setNumRealBuilding(building("PYRAMID"), 1);
	const int before = city->getBaseGreatPeopleRate(), total = city->getGreatPeopleRate();
	city->setNumRealBuilding(building("GREEK_ODEON"), 1);
	const int first = city->getGreatPeopleRate() - total;
	CHECK(first >= 3);
	city->setNumRealBuilding(building("GREAT_LIBRARY"), 1);
	const int ofLibrary = city->getBaseGreatPeopleRate() - before;
	CHECK(ofLibrary > 0);
	CHECK(city->getGreatPeopleRate() - total >= 6 + ofLibrary);
}
