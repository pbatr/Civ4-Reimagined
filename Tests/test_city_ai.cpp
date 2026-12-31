#include "Testing.h"
#include "engine/WholeGame.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct CityAccess : CvCityAI
{
	static int countGoodSpecialists(const CvCity* city)
	{
		return (static_cast<const CvCityAI*>(city)->*&CityAccess::AI_countGoodSpecialists)(true);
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

// How often does the AI choose these orders in all cities of a player, in percent?
static int shareOfOrders(CvPlayerAI& p, bool (*isWanted)(const CvCity*), bool coastalOnly = false)
{
	int wanted = 0, all = 0, loop;
	for (int i = 0; i < 50; i++) // the choice is partly random
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
		{
			if (coastalOnly && !city->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
				continue;
			city->clearOrderQueue();
			city->AI_chooseProduction();
			wanted += isWanted(city);
			all++;
		}
	CHECK(all > 0);
	return 100 * wanted / std::max(1, all);
}

// The AI used to leave half of its army budget unused in wars, because good buildings came first.
TEST(an_attacker_builds_an_army_before_buildings)
{
	startGame("ERA_CLASSICAL", 3, ONE_CONTINENT);
	playTurns(100);
	CvPlayerAI& attacker = player(0);
	GET_TEAM(attacker.getTeam()).meet((TeamTypes)1, false);
	GET_TEAM(attacker.getTeam()).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	attacker.changeBaseFreeUnits(100); // enough budget
	GET_TEAM(attacker.getTeam()).AI_updateAreaStragies();
	CHECK_EQUAL(AREAAI_OFFENSIVE, attacker.getCapitalCity()->area()->getAreaAIType(attacker.getTeam()));
	CHECK(attacker.AI_unitCostPerMil() * 4 < attacker.AI_maxUnitCostPerMil(attacker.getCapitalCity()->area(), 10) * 3);
	const int attackers = shareOfOrders(attacker, [](const CvCity* city)
	{
		const UnitAITypes task = city->isProductionUnit() ? city->getProductionUnitAI() : NO_UNITAI;
		return task == UNITAI_ATTACK_CITY || task == UNITAI_ATTACK || task == UNITAI_COUNTER || task == UNITAI_PILLAGE;
	});
	CHECK(attackers >= 33); // was 22
}

// Cities that see an enemy ship build warships, but only until there is one for each port. The AI didn't count ships in ports.
TEST(the_ai_counts_warships_in_ports)
{
	startGame("ERA_RENAISSANCE", 3, ISLANDS);
	playTurns(60);
	CvPlayerAI& p = player(0);
	GET_TEAM(p.getTeam()).meet((TeamTypes)1, false);
	GET_TEAM(p.getTeam()).declareWar((TeamTypes)1, true, WARPLAN_LIMITED);
	int loop;
	for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
		if (city->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
		{
			city->setCulture(p.getID(), 5000, true, true); // it doesn't have to grow its borders
			city->clearOrderQueue();
			for (int i = 0; i < GC.getNumBuildingInfos(); i++) // nothing more urgent to build
				if (city->canConstruct((BuildingTypes)i))
					city->setNumRealBuilding((BuildingTypes)i, 1);
			for (int i = 0; i < 3; i++)
				p.initUnit(type<UnitTypes>("UNIT_FRIGATE"), city->getX(), city->getY(), UNITAI_ATTACK_SEA);
			for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
			{
				CvPlot* plot = plotDirection(city->getX(), city->getY(), (DirectionTypes)i);
				if (plot && plot->isWater() && plot->area() == city->waterArea(true) && plot->getNumUnits() == 0)
				{
					player(1).initUnit(type<UnitTypes>("UNIT_FRIGATE"), plot->getX(), plot->getY(), UNITAI_ATTACK_SEA);
					break;
				}
			}
		}
	const int ships = shareOfOrders(p, [](const CvCity* city) { return city->isProductionUnit() && city->getProductionUnitAI() == UNITAI_ATTACK_SEA; }, true);
	CHECK(ships < 30); // was 100
}
