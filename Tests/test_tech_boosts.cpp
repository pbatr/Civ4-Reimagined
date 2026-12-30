#include "engine/WholeGame.h"
#include "CvEventReporter.h"
#include "CvStatistics.h"

// Every tech can be boosted by doing something that its text names. Each case checks that a bit less isn't enough.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlayerAI& us() { return player(0); }
static CvCity* capital() { return us().getCapitalCity(); }

static void start(const char* era, int seed)
{
	startGame(era, seed);
	playTurns(2);
	for (int i = 1; i < 4; i++)
		team(0).meet((TeamTypes)i, false);
}

static void forget(const char* tech)
{
	team(0).setHasTech(type<TechTypes>(tech), false, (PlayerTypes)0, false, false);
	team(0).setTechBoosted(type<TechTypes>(tech), (PlayerTypes)0, false);
	team(0).setResearchProgress(type<TechTypes>(tech), 0, (PlayerTypes)0);
}

static bool boosted(const char* tech) { return team(0).isTechBoosted(type<TechTypes>(tech)); }

// Does something the given number of times and checks that only the last time boosts the tech.
static void check(const char* tech, int times, std::function<void()> action)
{
	forget(tech);
	for (int i = 1; i <= times; i++)
	{
		action();
		if (boosted(tech) != (i == times))
			failTest(__FILE__, __LINE__, std::string(tech) + (i == times ? " isn't boosted" : " is boosted too early") + " after " + std::to_string(i) + " of " + std::to_string(times));
	}
	if (times > 0)
		CHECK(team(0).getResearchProgress(type<TechTypes>(tech)) > 0);
}

static CvCity* foundCity(std::function<bool(CvPlot*)> suitable = [](CvPlot*) { return true; })
{
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getNumUnits() > 0 || (plot->isOwned() && plot->getOwner() != 0) || !us().canFound(plot->getX(), plot->getY()) || !suitable(plot))
			continue;
		us().found(plot->getX(), plot->getY());
		return plot->getPlotCity();
	}
	return NULL;
}

TEST(tech_boosts_from_buildings)
{
	start("ERA_INDUSTRIAL", 3);
	std::vector<CvCity*> cities(1, capital());
	while (cities.size() < 6)
	{
		CvCity* city = foundCity();
		CHECK(city != NULL);
		if (!city)
			return;
		cities.push_back(city);
	}
	const struct { const char* tech; const char* building; int count; } cases[] = {
		{"TECH_PRIESTHOOD", "BUILDINGCLASS_OBELISK", 2}, {"TECH_MONOTHEISM", "BUILDINGCLASS_CLASSICAL_TEMPLE", 3},
		{"TECH_LITERATURE", "BUILDINGCLASS_LIBRARY", 3}, {"TECH_CONSTRUCTION", "BUILDINGCLASS_WALLS", 2},
		{"TECH_MACHINERY", "BUILDINGCLASS_FORGE", 1}, {"TECH_CIVIL_SERVICE", "BUILDINGCLASS_COURTHOUSE", 4},
		{"TECH_EDUCATION", "BUILDINGCLASS_ACADEMY", 1}, {"TECH_SCIENTIFIC_METHOD", "BUILDINGCLASS_OXFORD_UNIVERSITY", 1},
		{"TECH_ECONOMICS", "BUILDINGCLASS_BANK", 6}, {"TECH_COMBUSTION", "BUILDINGCLASS_FACTORY", 1},
		{"TECH_ROBOTICS", "BUILDINGCLASS_INDUSTRIAL_PARK", 4}, {"TECH_FUSION", "BUILDINGCLASS_NUCLEAR_PLANT", 4}};
	for (const auto& entry : cases)
	{
		const BuildingTypes building = (BuildingTypes)GC.getCivilizationInfo(us().getCivilizationType()).getCivilizationBuildings(findType(entry.building));
		CHECK(building != NO_BUILDING);
		for (CvCity* city : cities)
			city->setNumRealBuilding(building, 0);
		int next = 0;
		check(entry.tech, entry.count, [&]() { cities[next++]->setNumRealBuilding(building, 1); });
	}

	// In a part of all cities
	const int count = us().getNumCities();
	const struct { const char* tech; const char* building; int count; } shares[] = {
		{"TECH_MASS_MEDIA", "BUILDING_BROADCAST_TOWER", 2 * count / 3}, {"TECH_GENETICS", "BUILDING_HOSPITAL", count}};
	for (const auto& entry : shares)
	{
		int loop;
		std::vector<CvCity*> all;
		for (CvCity* city = us().firstCity(&loop); city; city = us().nextCity(&loop))
		{
			city->setNumRealBuilding(type<BuildingTypes>(entry.building), 0);
			all.push_back(city);
		}
		int next = 0;
		check(entry.tech, entry.count, [&]() { all[next++]->setNumRealBuilding(type<BuildingTypes>(entry.building), 1); });
	}

	std::vector<BuildingTypes> monasteries;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		if (GC.getBuildingInfo((BuildingTypes)i).getSpecialBuildingType() == type<SpecialBuildingTypes>("SPECIALBUILDING_MONASTERY"))
		{
			monasteries.push_back((BuildingTypes)i);
			for (CvCity* city : cities)
				city->setNumRealBuilding((BuildingTypes)i, 0);
		}
	CHECK(monasteries.size() >= 6);
	int next = 0;
	check("TECH_PRINTING_PRESS", 6, [&]() { cities[next / 2]->setNumRealBuilding(monasteries[next], 1); next++; });
	checkTotals("after boosts from buildings");
}

TEST(tech_boosts_from_improvements)
{
	start("ERA_INDUSTRIAL", 4);
	std::vector<CvPlot*> plots;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->isWater() || plot->isCity() || plot->isPeak())
			continue;
		if (plots.size() < 12 && (!plot->isOwned() || plot->getOwner() == 0) && plot->getNumUnits() == 0)
		{
			plot->setOwner((PlayerTypes)0, false, false);
			plots.push_back(plot);
		}
		else if (plot->getOwner() == 0)
			plot->setImprovementType(NO_IMPROVEMENT);
	}
	CHECK_EQUAL((size_t)12, plots.size());
	const struct { const char* tech; const char* improvement; int count; } cases[] = {
		{"TECH_POTTERY", "IMPROVEMENT_FARM", 1}, {"TECH_POTTERY", "IMPROVEMENT_FISHING_BOATS", 1},
		{"TECH_LEATHER_WORKING", "IMPROVEMENT_CAMP", 1}, {"TECH_METAL_CASTING", "IMPROVEMENT_MINE", 6},
		{"TECH_CROP_ROTATION", "IMPROVEMENT_FARM", 10}, {"TECH_ENGINEERING", "IMPROVEMENT_WATERMILL", 2},
		{"TECH_FEUDALISM", "IMPROVEMENT_FORT", 2}, {"TECH_LIBERALISM", "IMPROVEMENT_TOWN", 10},
		{"TECH_REPLACEABLE_PARTS", "IMPROVEMENT_WORKSHOP", 4}};
	for (const auto& entry : cases)
	{
		for (CvPlot* plot : plots)
			plot->setImprovementType(NO_IMPROVEMENT);
		int next = 0;
		check(entry.tech, entry.count, [&]() { plots[next++]->setImprovementType(type<ImprovementTypes>(entry.improvement)); });
	}
	check("TECH_BRONZE_WORKING", 1, [&]() {
		CvPlot* plot = plots[0];
		plot->setImprovementType(NO_IMPROVEMENT);
		plot->setFeatureType(NO_FEATURE);
		plot->setPlotType(PLOT_HILLS, true, true);
		plot->setBonusType(type<BonusTypes>("BONUS_COPPER"));
		CvUnit* worker = us().initUnit(type<UnitTypes>("UNIT_WORKER"), plot->getX(), plot->getY());
		for (int i = 0; i < 100 && plot->getImprovementType() == NO_IMPROVEMENT && worker->canBuild(plot, type<BuildTypes>("BUILD_MINE")); i++)
		{
			worker->setMoves(0);
			worker->build(type<BuildTypes>("BUILD_MINE"));
		}
	});
	for (const char* bonus : {"BONUS_STONE", "BONUS_MARBLE"})
		check("TECH_MASONRY", 1, [&]() {
			CvPlot* plot = plots[2];
			plot->setOwner(NO_PLAYER, false, false);
			plot->setBonusType(type<BonusTypes>(bonus));
			plot->setOwner((PlayerTypes)0, false, false);
		});
	checkTotals("after boosts from improvements");
}

TEST(tech_boosts_from_units)
{
	start("ERA_MODERN", 5);
	const int x = capital()->getX(), y = capital()->getY();
	const struct { const char* tech; const char* unit; int count; } cases[] = {
		{"TECH_HORSEBACK_RIDING", "UNITCLASS_CHARIOT", 1}, {"TECH_COMPASS", "UNITCLASS_GALLEY", 2}, {"TECH_GUNPOWDER", "UNITCLASS_CROSSBOWMAN", 6},
		{"TECH_STEEL", "UNITCLASS_IRONCLAD", 3}, {"TECH_ARTILLERY", "UNITCLASS_MACHINE_GUN", 3}, {"TECH_FLIGHT", "UNITCLASS_AIRSHIP", 3},
		{"TECH_PLASTICS", "UNITCLASS_TANK", 5}, {"TECH_RADIO", "UNITCLASS_CRUISER", 5}};
	for (const auto& entry : cases)
	{
		const UnitClassTypes unitClass = type<UnitClassTypes>(entry.unit);
		int loop;
		for (CvUnit* unit = us().firstUnit(&loop); unit; unit = us().nextUnit(&loop))
			if (unit->getUnitClassType() == unitClass)
				unit->kill(false);
		const UnitTypes unit = (UnitTypes)GC.getCivilizationInfo(us().getCivilizationType()).getCivilizationUnits(unitClass);
		check(entry.tech, entry.count, [&]() { us().initUnit(unit, x, y); });
	}
	check("TECH_SATELLITES", 5, [&]() {
		CvUnit* missile = us().initUnit(type<UnitTypes>("UNIT_GUIDED_MISSILE"), x, y);
		CvEventReporter::getInstance().unitBuilt(capital(), missile);
	});

	us().setCurrentEra(type<EraTypes>("ERA_MODERN")); // which begins with the first modern tech
	const struct { const char* tech; const char* unit; int count; } people[] = {
		{"TECH_MATHEMATICS", "UNIT_SCIENTIST", 1}, {"TECH_MEDITATION", "UNIT_PROPHET", 1}, {"TECH_CORPORATION", "UNIT_MERCHANT", 1},
		{"TECH_ELECTRICITY", "UNIT_ENGINEER", 1}, {"TECH_SUPERCONDUCTORS", "UNIT_SCIENTIST", 1}};
	for (const auto& entry : people)
		check(entry.tech, entry.count, [&]() { capital()->createGreatPeople(type<UnitTypes>(entry.unit), false, false); });
	const struct { const char* tech; const char* unit; } pairs[] = {{"TECH_COMPUTERS", "UNIT_GREAT_SPY"}, {"TECH_MILITARY_TRADITION", "UNIT_GREAT_GENERAL"}};
	for (const auto& entry : pairs)
		check(entry.tech, 2 - us().getPlayerRecord()->getNumUnitsBuilt(type<UnitTypes>(entry.unit)), [&]() { capital()->createGreatPeople(type<UnitTypes>(entry.unit), false, false); });

	check("TECH_STEAM_POWER", 1, [&]() { us().initUnit(type<UnitTypes>("UNIT_ENGINEER"), x, y)->join(type<SpecialistTypes>("SPECIALIST_GREAT_ENGINEER")); });
	check("TECH_OPTICS", 1, [&]() { us().initUnit(type<UnitTypes>("UNIT_DESTROYER"), x, y)->setHasPromotion(type<PromotionTypes>("PROMOTION_NAVIGATION1"), true); });
	check("TECH_STEALTH", 1, [&]() { us().initUnit(type<UnitTypes>("UNIT_FIGHTER"), x, y)->setHasPromotion(type<PromotionTypes>("PROMOTION_ACE"), true); });
	checkTotals("after boosts from units");
}

TEST(tech_boosts_from_cities)
{
	start("ERA_INDUSTRIAL", 6);
	CvCity* city = capital();
	const struct { const char* tech; int population; } sizes[] = {{"TECH_MONARCHY", 6}, {"TECH_CODE_OF_LAWS", 15}, {"TECH_MEDICINE", 20}};
	for (const auto& entry : sizes)
	{
		city->setPopulation(1);
		const int others = entry.population == 15 ? us().getTotalPopulation() - 1 : 0;
		if (entry.population - 1 - others < 1)
			continue;
		check(entry.tech, 2, [&]() { city->setPopulation(std::max(city->getPopulation() + 1, entry.population - 1 - others)); });
	}
	const struct { const char* tech; const char* level; } levels[] = {{"TECH_AESTHETICS", "CULTURELEVEL_REFINED"}, {"TECH_ABSOLUTISM", "CULTURELEVEL_INFLUENTIAL"}};
	for (const auto& entry : levels)
	{
		city->setCulture((PlayerTypes)0, 0, true, true);
		int needed = GC.getGame().getCultureThreshold(type<CultureLevelTypes>(entry.level));
		CHECK(needed > 2);
		check(entry.tech, 2, [&]() { city->setCulture((PlayerTypes)0, city->getCulture((PlayerTypes)0) == 0 ? needed - 1 : needed, true, true); });
	}
	check("TECH_PHILOSOPHY", 1, [&]() { city->setNumRealBuilding(type<BuildingTypes>("BUILDING_PYRAMID"), 1); });
	check("TECH_BANKING", 2, [&]() { us().setGold(us().getGold() == 499 ? 500 : 499); });
	check("TECH_CALENDAR", 1, [&]() { foundCity([](CvPlot* plot) {
		CvPlot* neighbour = plotDirection(plot->getX(), plot->getY(), DIRECTION_NORTH);
		if (!neighbour || neighbour->isWater() || neighbour->isOwned() || neighbour->getNumUnits() > 0)
			return false;
		neighbour->setPlotType(PLOT_PEAK, true, true);
		return true;
	}); });
	forget("TECH_SAILING");
	if (foundCity([](CvPlot* plot) { return plot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()); }))
		CHECK(boosted("TECH_SAILING"));
	CHECK(GC.getNumReligionInfos() > 0);
	int religion = 0;
	while (religion < GC.getNumReligionInfos() - 1 && city->isHasReligion((ReligionTypes)religion))
		religion++;
	check("TECH_THEOLOGY", 1, [&]() { city->setHasReligion((ReligionTypes)religion, false, false); city->setHasReligion((ReligionTypes)religion, true, false); });
	check("TECH_COMPOSITES", 1, [&]() { city->setHasCorporation(type<CorporationTypes>("CORPORATION_11"), true, false); });
	check("TECH_UTOPIA", 1, [&]() {
		int farms = 0;
		for (int i = 1; i < NUM_CITY_PLOTS; i++)
		{
			CvPlot* plot = city->getCityIndexPlot(i);
			if (plot && !plot->isWater() && !plot->isCity() && !plot->isPeak() && farms < 6)
			{
				plot->setOwner((PlayerTypes)0, false, false);
				plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
				farms++;
			}
		}
		CHECK_EQUAL(6, farms);
		const BuildingTypes factory = (BuildingTypes)GC.getCivilizationInfo(us().getCivilizationType()).getCivilizationBuildings(findType("BUILDINGCLASS_FACTORY"));
		city->setNumRealBuilding(factory, 0);
		city->setNumRealBuilding(factory, 1);
	});
	checkTotals("after boosts from cities");
}

TEST(tech_boosts_from_politics)
{
	start("ERA_INDUSTRIAL", 7);
	const CivicOptionTypes religion = (CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_SECULARISM")).getCivicOptionType();
	const CivicOptionTypes economy = (CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_INDUSTRIALISM")).getCivicOptionType();
	const CivicTypes initial = (CivicTypes)GC.getCivilizationInfo(us().getCivilizationType()).getCivilizationInitialCivics(religion);
	us().setCivics(religion, initial);
	check("TECH_CONSTITUTION", 1, [&]() { us().setCivics(religion, type<CivicTypes>("CIVIC_SECULARISM")); });
	us().setCivics(economy, (CivicTypes)GC.getCivilizationInfo(us().getCivilizationType()).getCivilizationInitialCivics(economy));
	check("TECH_INDUSTRIALISM", 1, [&]() { us().setCivics(economy, type<CivicTypes>("CIVIC_INDUSTRIALISM")); });
	us().setCivics(religion, initial);
	us().setLastStateReligion(NO_RELIGION);
	check("TECH_MUSIC", 1, [&]() { us().setLastStateReligion((ReligionTypes)0); });
	player(1).setLastStateReligion((ReligionTypes)1);
	if (us().getStateReligion() == NO_RELIGION) us().changeStateReligionCount(1);
	if (player(1).getStateReligion() == NO_RELIGION) player(1).changeStateReligionCount(1);
	check("TECH_DIVINE_RIGHT", 1, [&]() { team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL); });
	check("TECH_NATIONALISM", 1, [&]() { team(2).setVassal((TeamTypes)0, true, false); });
	check("TECH_DEMOCRACY", 2, [&]() {
		us().changeGoldenAgeTurns(-us().getGoldenAgeTurns());
		us().changeGoldenAgeTurns(5);
	});
	checkTotals("after boosts from politics");
}
