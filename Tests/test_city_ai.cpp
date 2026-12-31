#include "Testing.h"
#include "engine/WholeGame.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct CityAccess : CvCityAI
{
	static int countGoodSpecialists(const CvCity* city)
	{
		return (static_cast<const CvCityAI*>(city)->*&CityAccess::AI_countGoodSpecialists)(true);
	}
	static int plotValue(const CvCity* city, CvPlot* plot, bool withPlans)
	{
		return (static_cast<const CvCityAI*>(city)->*&CityAccess::AI_getPlotMagicValue)(plot, true, withPlans);
	}
	static void plan(CvCity* city, const CvPlot* plot, BuildTypes build)
	{
		(static_cast<CvCityAI*>(city)->*&CityAccess::m_aeBestBuild)[city->getCityPlotIndex(plot)] = build;
	}
};

// Medieval Khmer cities with a temple of the state religion can have any number of priests.
TEST(unlimited_priests_do_not_exceed_the_population)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_KHMER"});
	player(1).setCurrentEra(ERA_MEDIEVAL);
	const SpecialistTypes priest = type<SpecialistTypes>("SPECIALIST_PRIEST");
	CvCity* city = player(1).initCity(10, 10, true, true);
	city->setPopulation(6);
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_HINDUISM");
	city->setHasReligion(religion, true, false, false);
	player(1).changeStateReligionCount(1);
	player(1).setLastStateReligion(religion);
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_HINDU_TEMPLE"), 1);
	city->updateStateReligionTempleCache();
	CHECK_EQUAL(MAX_INT, city->getMaxSpecialistCount(priest));
	player(1).changeSpecialistCommerceChange(priest, COMMERCE_RESEARCH, 5); // makes them worth it
	const int count = CityAccess::countGoodSpecialists(city);
	CHECK(count > 0);
	CHECK(count <= 6);
}

TEST(barbarians_do_not_value_projects)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_EGYPT", "CIVILIZATION_INCA", "CIVILIZATION_ENGLAND"});
	CvPlayerAI& barbarians = GET_PLAYER(BARBARIAN_PLAYER);
	barbarians.initCity(10, 10, true, true);
	for (int i = 0; i < 4; i++)
		GET_TEAM(player(i).getTeam()).setHasTech(type<TechTypes>("TECH_WRITING"), true, (PlayerTypes)i, false, false);
	const TechTypes tech = (TechTypes)GC.getProjectInfo(type<ProjectTypes>("PROJECT_THE_INTERNET")).getTechPrereq();
	GET_TEAM(barbarians.getTeam()).setHasTech(tech, true, BARBARIAN_PLAYER, false, false);
	bool enablesWonder = false;
	CHECK_EQUAL(0, barbarians.AI_techProjectValue(tech, enablesWonder));
}

// Late units are so strong that their rating in a productive city doesn't fit into an int. --sanitize reports that.
TEST(the_ai_can_rate_late_units_in_a_productive_city)
{
	startGame("ERA_FUTURE", 6, ISLANDS);
	playTurns(2);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	for (int i = 0; i < 4; i++)
	{
		CvCity* city = player(i).getCapitalCity();
		player(i).setGold(100000);
		for (int j = 0; j < GC.getNumBuildingInfos(); j++)
			if (GC.getBuildingInfo((BuildingTypes)j).getYieldModifier(YIELD_PRODUCTION) > 0 || GC.getBuildingInfo((BuildingTypes)j).getMilitaryProductionModifier() > 0)
				city->setNumRealBuilding((BuildingTypes)j, 1);
		for (int j = 0; j < 5; j++) // the rating is partly random
			for (int ai = 0; ai < NUM_UNITAI_TYPES; ai++)
				city->AI_bestUnitAI((UnitAITypes)ai);
		CHECK(city->AI_bestUnitAI(UNITAI_ATTACK) != NO_UNIT);
	}
}

static void giveTechs(CvPlayerAI& p, const char* lastEra)
{
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getEra() <= type<EraTypes>(lastEra))
			GET_TEAM(p.getTeam()).setHasTech((TechTypes)i, true, p.getID(), false, false);
}

static CvCity* mercenaryPort()
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL", 40);
	CvCity* city = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && !city; i++)
		if (GC.getMap().plotByIndex(i)->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			city = GET_PLAYER((PlayerTypes)1).initCity(GC.getMap().plotByIndex(i)->getX(), GC.getMap().plotByIndex(i)->getY(), true, true);
	city->setPopulation(6);
	return city;
}

static void setMercenaries(CvPlayerAI& p, bool on)
{
	const CivicTypes mercenaries = type<CivicTypes>("CIVIC_MERCENARIES");
	const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(mercenaries).getCivicOptionType();
	p.setCivics(option, on ? mercenaries : (CivicTypes)GC.getCivilizationInfo(p.getCivilizationType()).getCivilizationInitialCivics(option));
}

// With the Mercenaries civic, cities can hire units without the resources. They can still build everything else.
TEST(mercenaries_do_not_replace_the_units_a_city_can_build)
{
	CvCity* city = mercenaryPort();
	CvPlayerAI& p = GET_PLAYER((PlayerTypes)1);
	int more = 0;
	for (const char* era : {"ERA_MEDIEVAL", "ERA_RENAISSANCE", "ERA_INDUSTRIAL", "ERA_MODERN"})
	{
		giveTechs(p, era);
		setMercenaries(p, false);
		std::vector<bool> before;
		for (int i = 0; i < GC.getNumUnitInfos(); i++)
			before.push_back(city->canTrain((UnitTypes)i));
		setMercenaries(p, true);
		for (int i = 0; i < GC.getNumUnitInfos(); i++)
		{
			if (before[i] && !city->canTrain((UnitTypes)i))
				failTest(__FILE__, __LINE__, std::string(era) + ": can't build " + GC.getUnitInfo((UnitTypes)i).getType() + " anymore");
			more += !before[i] && city->canTrain((UnitTypes)i);
		}
	}
	CHECK(more > 20);
}

// The AI can't pay for mercenaries here. It should build weaker units then, and not nothing at all.
TEST(the_ai_builds_weaker_units_when_a_resource_is_missing)
{
	CvCity* city = mercenaryPort();
	CvPlayerAI& p = GET_PLAYER((PlayerTypes)1);
	setMercenaries(p, true);
	int withoutResource = 0;
	for (const char* era : {"ERA_MEDIEVAL", "ERA_RENAISSANCE", "ERA_INDUSTRIAL", "ERA_MODERN"})
	{
		giveTechs(p, era);
		p.setGold(0);
		for (int i = 0; i < NUM_UNITAI_TYPES; i++)
		{
			const UnitAITypes task = (UnitAITypes)i;
			bool possible = false;
			for (int j = 0; j < GC.getNumUnitClassInfos(); j++)
			{
				const UnitTypes unit = (UnitTypes)GC.getCivilizationInfo(p.getCivilizationType()).getCivilizationUnits(j);
				if (unit == NO_UNIT || !city->canTrain(unit) || p.AI_unitValue(unit, task, city->area()) <= 0)
					continue;
				possible |= city->getUnitProductionMultiplier(unit) > 0;
				withoutResource += city->getUnitProductionMultiplier(unit) == 0;
			}
			const UnitTypes best = city->AI_bestUnitAI(task);
			if (possible && (best == NO_UNIT || city->getUnitProductionMultiplier(best) == 0))
				failTest(__FILE__, __LINE__, std::string(era) + ": the AI finds no unit for task " + std::to_string(i));
		}
	}
	CHECK(withoutResource > 20);
}

// Before it grows, a city counts the good tiles it could work, including those that workers will improve.
TEST(planned_improvements_count_as_much_as_finished_ones)
{
	for (const char* improvement : {"", "IMPROVEMENT_COTTAGE"})
	{
		TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_EGYPT"});
		CvCity* city = player(0).initCity(10, 10, true, true);
		CvPlot* plot = GC.getMap().plot(11, 10);
		plot->setPlotType(PLOT_LAND);
		plot->setFeatureType(NO_FEATURE);
		plot->setTerrainType(type<TerrainTypes>("TERRAIN_GRASS"));
		plot->setBonusType(type<BonusTypes>("BONUS_WHEAT"));
		plot->setImprovementType(*improvement ? type<ImprovementTypes>(improvement) : NO_IMPROVEMENT);
		CHECK_EQUAL((void*)city, (void*)plot->getWorkingCity());

		const BuildTypes farm = type<BuildTypes>("BUILD_FARM");
		CityAccess::plan(city, plot, farm);
		const int planned = CityAccess::plotValue(city, plot, true);
		plot->changeBuildProgress(farm, 1000000, plot->getTeam());
		CHECK_EQUAL(type<ImprovementTypes>("IMPROVEMENT_FARM"), plot->getImprovementType());
		CHECK_EQUAL(CityAccess::plotValue(city, plot, false), planned);
		CHECK(planned > 50); // what a city counts as a good tile
	}
}
