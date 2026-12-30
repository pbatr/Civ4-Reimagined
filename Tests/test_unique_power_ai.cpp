#include "engine/WholeGame.h"

// Does the AI know what its unique power is good for? Most tests let the AI rate something with and without the power.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM(player(i).getTeam()); }

struct CityAccess : CvCityAI
{
	static void hurry(CvCity* city) { (static_cast<CvCityAI*>(city)->*&CityAccess::AI_doHurry)(false); }
};

struct SpreadAccess : CvCityAI
{
	static UnitTypes bestExecutive(CvCity* city, int chance)
	{
		UnitTypes unit = NO_UNIT;
		int value = -1;
		(static_cast<CvCityAI*>(city)->*&SpreadAccess::AI_bestSpreadUnit)(false, true, chance, &unit, &value);
		return unit;
	}
};

struct UnitAccess : CvUnitAI
{
	static int pillageValue(CvUnit* unit, CvPlot* plot) { return (static_cast<CvUnitAI*>(unit)->*&UnitAccess::AI_pillageValue)(plot, 0); }
	static bool searchGoldMines(CvUnit* unit) { return (static_cast<CvUnitAI*>(unit)->*&UnitAccess::AI_searchGoldMines)(); }
};

static void learn(int i, const char* tech)
{
	team(i).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)i, false, false);
}

// The rating is partly random, so every rating starts with the same random numbers.
static int rateTech(int i, const char* tech)
{
	const std::vector<int> bonuses(GC.getNumBonusClassInfos());
	GC.getGame().getSorenRand().reseed(1);
	return player(i).AI_techValue(type<TechTypes>(tech), 1, false, false, bonuses, bonuses, bonuses);
}

// How the player would rate the tech as another civilization, in percent of the current rating
static int rateTechAs(int i, const char* civilization, const char* tech)
{
	const CivilizationTypes real = player(i).getCivilizationType();
	const int value = rateTech(i, tech);
	GC.getInitCore().setCiv((PlayerTypes)i, type<CivilizationTypes>(civilization));
	const int other = rateTech(i, tech);
	GC.getInitCore().setCiv((PlayerTypes)i, real);
	CHECK(value > 0);
	return 100 * other / std::max(1, value);
}

static void twoPlayers(const char* civilization, const char* era = "ERA_ANCIENT")
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", civilization}, era);
	player(0).initCity(4, 4, true, true);
	player(1).initCity(12, 12, true, true);
	team(0).meet(player(1).getTeam(), false);
}

// Most civilizations get a power when they reach a certain era.
TEST(an_era_with_a_power_is_attractive)
{
	twoPlayers("CIVILIZATION_RUSSIA");
	player(1).setCurrentEra(ERA_CLASSICAL);
	const int other = rateTechAs(1, "CIVILIZATION_ZULU", "TECH_FEUDALISM");
	CHECK(other > 55 && other < 80); // 100 / 150
}

// In simulated games, civilizations that hurried on to the next era ended up with fewer techs.
TEST(the_ai_first_learns_the_other_techs_of_the_era_with_its_power)
{
	twoPlayers("CIVILIZATION_RUSSIA");
	player(1).setCurrentEra(ERA_MEDIEVAL);
	CHECK(rateTechAs(1, "CIVILIZATION_ZULU", "TECH_PRINTING_PRESS") > 120);
	const int medieval = rateTechAs(1, "CIVILIZATION_ZULU", "TECH_FEUDALISM");
	CHECK(medieval > 85 && medieval < 115);
}

TEST(the_ai_wants_the_tech_that_unlocks_its_power)
{
	const char* unlocks[][2] = {{"CIVILIZATION_ARABIA", "TECH_DIVINE_RIGHT"},
		{"CIVILIZATION_OTTOMAN", "TECH_GUNPOWDER"}, {"CIVILIZATION_NETHERLANDS", "TECH_CORPORATION"}};
	for (const auto& unlock : unlocks)
	{
		twoPlayers(unlock[0]);
		CHECK(rateTechAs(1, "CIVILIZATION_ZULU", unlock[1]) < 80);
	}
}

// Germany gets the great person of a late tech even if others knew the tech before.
TEST(germany_rates_techs_with_a_great_person_that_others_already_know)
{
	twoPlayers("CIVILIZATION_GERMANY", "ERA_RENAISSANCE");
	for (const char* tech : {"TECH_PHYSICS", "TECH_MUSIC"})
	{
		learn(0, tech);
		const int with = rateTech(1, tech);
		player(1).setIsAlwaysReceiveGreatPeopleLateTechs(false);
		const int without = rateTech(1, tech);
		player(1).setIsAlwaysReceiveGreatPeopleLateTechs(true);
		if (type<TechTypes>(tech) == type<TechTypes>("TECH_PHYSICS"))
			CHECK(with > without);
		else // Music is too early
			CHECK_EQUAL(without, with);
	}
}

TEST(germany_gets_the_great_person_of_a_late_tech_as_the_second_one)
{
	for (const char* civilization : {"CIVILIZATION_GERMANY", "CIVILIZATION_INCA"})
	{
		twoPlayers(civilization, "ERA_RENAISSANCE");
		for (const char* tech : {"TECH_PHYSICS", "TECH_MUSIC"})
		{
			team(0).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)0, true, false);
			const int before = player(1).getNumUnits();
			team(1).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)1, true, false);
			const bool gets = !strcmp(civilization, "CIVILIZATION_GERMANY") && !strcmp(tech, "TECH_PHYSICS");
			CHECK_EQUAL(before + gets, player(1).getNumUnits());
		}
	}
}

// The first civic of the kind that lets a player pay for units or buildings with gold
static CivicTypes hurryCivic(const char* hurry)
{
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		if (GC.getCivicInfo((CivicTypes)i).isHurry(findType(hurry)))
			return (CivicTypes)i;
	throw std::runtime_error(std::string("no civic with ") + hurry);
}

TEST(cheap_mercenaries_and_cheap_buildings_are_rated_separately)
{
	const CivicTypes units = hurryCivic("HURRY_GOLD_UNITS"), buildings = hurryCivic("HURRY_GOLD_BUILDINGS");
	for (int wonderModifier : {0, -33}) // One wonder makes both cheaper.
	{
		const int power = wonderModifier ? -50 : -80; // The values are small numbers, so only big changes show.
		twoPlayers("CIVILIZATION_INCA", "ERA_RENAISSANCE");
		player(1).changeHurryModifier(wonderModifier);
		const int unitsBefore = player(1).AI_civicValue(units), buildingsBefore = player(1).AI_civicValue(buildings);
		player(1).changeBuyBuildingCostModifier(power); // like Germany
		CHECK_EQUAL(unitsBefore, player(1).AI_civicValue(units));
		const int cheapBuildings = player(1).AI_civicValue(buildings);
		CHECK(cheapBuildings > buildingsBefore);
		player(1).changeMercenaryCostModifier(power); // like Carthage
		CHECK(player(1).AI_civicValue(units) > unitsBefore);
		CHECK_EQUAL(cheapBuildings, player(1).AI_civicValue(buildings));
	}
}

TEST(aztecs_like_slavery_more_in_a_war_because_they_capture_slaves)
{
	for (bool war : {false, true})
	{
		twoPlayers("CIVILIZATION_AZTEC");
		if (war)
			team(1).declareWar(player(0).getTeam(), false, WARPLAN_TOTAL);
		const CivicTypes slavery = type<CivicTypes>("CIVIC_SLAVERY");
		const int with = player(1).AI_civicValue(slavery);
		player(1).setIsCaptureSlaves(false);
		const int without = player(1).AI_civicValue(slavery);
		if (war)
			CHECK(with > without);
		else
			CHECK_EQUAL(without, with);
	}
}

TEST(egypt_knows_what_the_way_to_the_next_slave_is_worth)
{
	twoPlayers("CIVILIZATION_EGYPT");
	const CvPlayerAI& egypt = player(1);
	player(1).setCivics(type<CivicOptionTypes>("CIVICOPTION_LABOR"), type<CivicTypes>("CIVIC_SLAVERY")); // sets the threshold
	CHECK(egypt.getNewSlaveThreshold() > 1);
	CvArea* area = GC.getMap().plot(12, 12)->area();
	const int worker = egypt.getProductionNeeded(type<UnitTypes>("UNIT_WORKER"));
	const int threshold = egypt.getNewSlaveThreshold();
	CHECK_EQUAL(0, egypt.AI_slavePointsValue(0, area));
	const int one = egypt.AI_slavePointsValue(1, area), all = egypt.AI_slavePointsValue(threshold, area);
	CHECK(one > 0);
	CHECK(all > one);
	CHECK(all <= worker);
	CHECK_EQUAL(all, egypt.AI_slavePointsValue(threshold * 5, area)); // there is only one slave at a time
	for (int i = 0; i < 20; i++)
		player(1).initUnit(type<UnitTypes>("UNIT_WORKER"), 12, 12, UNITAI_WORKER);
	CHECK(egypt.AI_slavePointsValue(threshold, area) < worker / 2);
}

// Counts in how many cities, from slow to fast builders, it is worth it to sacrifice people for walls.
static int countHurries(bool slavePoints)
{
	int count = 0;
	for (int production = 0; production < 10; production++)
	{
		twoPlayers("CIVILIZATION_EGYPT");
		player(1).setCivics(type<CivicOptionTypes>("CIVICOPTION_LABOR"), type<CivicTypes>("CIVIC_SLAVERY"));
		if (!slavePoints)
			player(1).changeSlavePointsPerPopulationSacrificed(-player(1).getSlavePointsPerPopulationSacrificed());
		learn(1, "TECH_MASONRY");
		CvCity* city = player(1).getCapitalCity();
		city->setPopulation(3);
		city->changeBaseYieldRate(YIELD_FOOD, 12); // Starving cities always sacrifice people.
		city->changeBaseYieldRate(YIELD_PRODUCTION, production);
		city->pushOrder(ORDER_CONSTRUCT, type<BuildingTypes>("BUILDING_WALLS"), -1, false, false, false);
		city->changeProduction(1);
		CityAccess::hurry(city);
		count += city->getPopulation() < 3;
	}
	return count;
}

TEST(egypt_sacrifices_people_more_often_because_of_the_slaves)
{
	const int with = countHurries(true), without = countHurries(false);
	CHECK(without > 0);
	CHECK(with > without);
}

// Land in the south, where player 0 has a city, and sea in the north
static void twoPlayersAtTheCoast(const char* civilization, const char* era = "ERA_ANCIENT")
{
	TestEngine::newGame({"CIVILIZATION_ZULU", civilization}, era);
	CHECK(!player(0).isNoPillage());
	CvMap& map = GC.getMap();
	for (int x = 0; x < map.getGridWidth(); x++)
		for (int y = 8; y < map.getGridHeight(); y++)
			map.plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	for (int x = 0; x < map.getGridWidth(); x++)
		map.plot(x, 8)->setTerrainType(type<TerrainTypes>("TERRAIN_COAST"), false, false);
	map.recalculateAreas();
	player(0).initCity(6, 5, true, true);
	team(1).meet(player(0).getTeam(), false);
}

TEST(viking_pirates_raid_the_coast)
{
	for (const char* civilization : {"CIVILIZATION_VIKING", "CIVILIZATION_INCA"})
	{
		twoPlayersAtTheCoast(civilization);
		CvPlot* farm = GC.getMap().plot(6, 7);
		farm->setOwner((PlayerTypes)0, false, false);
		farm->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
		team(1).declareWar(player(0).getTeam(), false, NO_WARPLAN);
		CvUnit* pirate = player(1).initUnit(type<UnitTypes>("UNIT_PIRATE"), 6, 8, UNITAI_PIRATE_SEA);
		static_cast<CvUnitAI*>(pirate)->AI_update();
		const CLLNode<MissionData>* mission = pirate->getGroup()->headMissionQueueNode();
		const bool raids = mission && mission->m_data.eMissionType == MISSION_COASTAL_RAID;
		CHECK_EQUAL(!strcmp(civilization, "CIVILIZATION_VIKING"), raids);
	}
}

TEST(greece_likes_a_government_until_its_great_person_is_born)
{
	twoPlayers("CIVILIZATION_GREECE");
	const CivicTypes civic = type<CivicTypes>("CIVIC_CITY_STATES");
	const int before = player(1).AI_civicValue(civic);
	player(1).changeTurnsToEffectFromStayingAtCivic(civic, -player(1).getRemainingTurnsForCivicEffect(civic));
	CHECK_EQUAL(0, player(1).getRemainingTurnsForCivicEffect(civic));
	CHECK(before > player(1).AI_civicValue(civic));
}

TEST(persia_values_golden_ages_more)
{
	twoPlayers("CIVILIZATION_PERSIA");
	player(1).getCapitalCity()->setPopulation(8);
	const int with = player(1).AI_calculateGoldenAgeValue(false);
	player(1).changeGoldenAgeModifier(-100);
	CHECK(with > player(1).AI_calculateGoldenAgeValue(false));
}

static void setReligion(int i, const char* religion)
{
	player(i).getCapitalCity()->setHasReligion(type<ReligionTypes>(religion), true, false, false);
	if (!player(i).isStateReligion())
		player(i).changeStateReligionCount(1);
	player(i).setLastStateReligion(type<ReligionTypes>(religion));
}

TEST(india_spreads_religions_more)
{
	twoPlayers("CIVILIZATION_INDIA");
	player(1).initCity(16, 12, true, true);
	setReligion(1, "RELIGION_HINDUISM");
	CvArea* area = player(1).getCapitalCity()->area();
	const int with = player(1).AI_missionaryValue(area, type<ReligionTypes>("RELIGION_HINDUISM"));
	player(1).changeGreatPeopleRatePerReligionModifier(-35);
	CHECK(with > player(1).AI_missionaryValue(area, type<ReligionTypes>("RELIGION_HINDUISM")));
}

TEST(wounded_mongols_prefer_to_pillage)
{
	twoPlayers("CIVILIZATION_MONGOL");
	team(1).declareWar(player(0).getTeam(), false, NO_WARPLAN);
	CvPlot* plot = GC.getMap().plot(4, 5);
	plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	CvUnit* unit = player(1).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 4, 5, UNITAI_PILLAGE);
	const int healthy = UnitAccess::pillageValue(unit, plot);
	unit->setDamage(50);
	CHECK(healthy > 0);
	CHECK(UnitAccess::pillageValue(unit, plot) > healthy);
}

// Native America gets a bonus for the first city on each kind of land.
TEST(native_america_looks_for_land_that_still_gives_a_bonus)
{
	twoPlayers("CIVILIZATION_NATIVE_AMERICA");
	CvPlot* plot = GC.getMap().plot(16, 16);
	plot->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
	for (int x = 10; x < 20; x++)
		for (int y = 10; y < 20; y++)
			GC.getMap().plot(x, y)->setRevealed(player(1).getTeam(), true, false, NO_TEAM, false);
	const int before = player(1).AI_foundValue(16, 16);
	CHECK(before > 0);
	player(1).setNativeAmericanBonus(NATIVEBONUS_FOREST, false);
	CHECK(before > player(1).AI_foundValue(16, 16));
}

TEST(the_maya_do_not_need_a_river_to_settle)
{
	twoPlayers("CIVILIZATION_MAYA");
	for (int x = 10; x < 20; x++)
		for (int y = 10; y < 20; y++)
			GC.getMap().plot(x, y)->setRevealed(player(1).getTeam(), true, false, NO_TEAM, false);
	const int with = player(1).AI_foundValue(16, 16);
	player(1).setAlwaysFreshWater(false);
	CHECK(with > player(1).AI_foundValue(16, 16));
}

// Both used to be ignored because of missing brackets.
TEST(slavery_is_worth_more_with_more_slaves)
{
	twoPlayers("CIVILIZATION_INCA", "ERA_CLASSICAL");
	const CivicTypes slavery = type<CivicTypes>("CIVIC_SLAVERY");
	player(1).changeNumSlaveUnits(1);
	const int before = player(1).AI_civicValue(slavery);
	player(1).changeNumSlaveUnits(9);
	CHECK(player(1).AI_civicValue(slavery) > before);
}

TEST(a_corporation_in_few_cities_is_spread_even_when_the_city_has_other_things_to_do)
{
	twoPlayers("CIVILIZATION_AMERICA", "ERA_MODERN");
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		team(1).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
	player(1).initCity(16, 12, true, true);
	const CorporationTypes corporation = type<CorporationTypes>("CORPORATION_1");
	CvCity* city = player(1).getCapitalCity();
	GC.getGame().setHeadquarters(corporation, city, false);
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		city->changeNumBonuses((BonusTypes)i, 1);
	const UnitTypes executive = type<UnitTypes>("UNIT_EXECUTIVE_1");
	GC.getGame().makeSpecialUnitValid((SpecialUnitTypes)GC.getUnitInfo(executive).getSpecialUnitType());
	CHECK(city->canTrain(executive));
	CHECK_EQUAL(executive, SpreadAccess::bestExecutive(city, 0));
}

TEST(aztec_captives_go_to_the_altar)
{
	twoPlayers("CIVILIZATION_AZTEC", "ERA_CLASSICAL");
	GC.getGame().setAIAutoPlay(10000);
	CvCity* capital = player(1).getCapitalCity();
	CvCity* second = player(1).initCity(12, 16, true, true);
	second->setNumRealBuilding(type<BuildingTypes>("BUILDING_AZTEC_SACRIFICIAL_ALTAR"), 1);
	CvUnit* captive = player(1).initUnit(type<UnitTypes>("UNIT_AZTEC_CAPTIVE"), capital->getX(), capital->getY());
	const int id = captive->getID(), culture = second->getCulture((PlayerTypes)1);
	int turns = 0;
	while (player(1).getUnit(id) && turns < 15)
	{
		playTurns(1);
		turns++;
	}
	CHECK(player(1).getUnit(id) == NULL);
	CHECK(second->getCulture((PlayerTypes)1) >= culture + 40);
	CHECK(second->getHappinessTimer() > 0);
}

// Without the altar, nothing can be done with a captive, so nobody walks around with it in vain.
TEST(aztec_captives_wait_for_an_altar)
{
	twoPlayers("CIVILIZATION_AZTEC", "ERA_CLASSICAL");
	GC.getGame().setAIAutoPlay(10000);
	CvCity* capital = player(1).getCapitalCity();
	CvUnit* captive = player(1).initUnit(type<UnitTypes>("UNIT_AZTEC_CAPTIVE"), capital->getX(), capital->getY());
	const int id = captive->getID();
	for (int i = 0; i < 5; i++)
		playTurns(1);
	CHECK(player(1).getUnit(id) != NULL);
	CHECK(player(1).getUnit(id)->plot() == capital->plot());
}

static CvPlot* desertHill(int x, int y)
{
	CvPlot* plot = GC.getMap().plot(x, y);
	plot->setFeatureType(NO_FEATURE);
	plot->setBonusType(NO_BONUS);
	plot->setPlotType(PLOT_HILLS, true, true);
	plot->setTerrainType(type<TerrainTypes>("TERRAIN_DESERT"), true, true);
	plot->setOwner((PlayerTypes)1, false, true);
	return plot;
}

// Workers used to choose the nearest desert hill, even if they couldn't get there. They got stuck in an endless loop
// then, turn after turn, and never worked again. And all of them walked to the same hill.
TEST(malian_workers_only_search_for_gold_where_they_can_go)
{
	twoPlayers("CIVILIZATION_MALI");
	player(1).setCurrentEra(ERA_CLASSICAL);
	learn(1, "TECH_MINING");
	CHECK(player(1).isDesertGold());
	desertHill(14, 12);
	for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
		plotDirection(14, 12, (DirectionTypes)i)->setPlotType(PLOT_PEAK, true, true);
	const auto worker = [] { return player(1).initUnit(type<UnitTypes>("UNIT_WORKER"), 12, 12); };
	CHECK(!UnitAccess::searchGoldMines(worker()));

	CvPlot* reachable = desertHill(12, 15);
	CvUnit* first = worker();
	CHECK(UnitAccess::searchGoldMines(first));
	CHECK(first->getGroup()->AI_getMissionAIPlot() == reachable);
	CHECK(!UnitAccess::searchGoldMines(worker()));
}
