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

// The AI rates buildings in general and for a certain purpose, for example when it needs money or in an advanced start.
TEST(the_ai_rates_buildings_for_every_purpose)
{
	std::set<int> chosen;
	for (const char* era : {"ERA_CLASSICAL", "ERA_RENAISSANCE", "ERA_FUTURE"})
	{
		startGame(era, 21);
		playTurns(4);
		connectEverybody();
		int rated = 0;
		for (int i = 0; i < 4; i++)
		{
			int loop;
			for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
			{
				for (int j = 0; j < GC.getNumBuildingInfos(); j++)
					if (city->canConstruct((BuildingTypes)j))
						for (int purpose = 0; purpose <= 17; purpose++)
						{
							const int value = static_cast<CvCityAI*>(city)->AI_buildingValue((BuildingTypes)j, purpose ? 1 << purpose : 0);
							if (value < 0 || value > 1000000)
								failTest(__FILE__, __LINE__, std::string(GC.getBuildingInfo((BuildingTypes)j).getType()) + " is worth " + std::to_string(value) + " for purpose " + std::to_string(purpose));
							rated++;
						}
				for (int pass = 0; pass < 6; pass++)
				{
					const BuildingTypes building = static_cast<CvCityAI*>(city)->AI_bestAdvancedStartBuilding(pass);
					CHECK(building == NO_BUILDING || city->canConstruct(building));
					chosen.insert(building);
				}
			}
		}
		CHECK_USUAL(rated > 200);
	}
	CHECK(chosen.size() > 1); // not only "no building"
}

// A bankrupt player loses units. New ones would make it worse, so the cities construct buildings.
TEST(the_ai_constructs_buildings_during_a_strike)
{
	startGame("ERA_RENAISSANCE", 22);
	playTurns(4);
	int buildings = 0, others = 0;
	for (int i = 0; i < 4; i++)
	{
		player(i).setGold(0);
		player(i).changeGoldPerTurnByPlayer((PlayerTypes)((i + 1) % 4), -1000);
		player(i).setStrike(true);
		int loop;
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
		{
			if (city->isDisorder())
				continue;
			if (city->plot()->getNumDefenders(city->getOwner()) == 0)
				player(i).initUnit(type<UnitTypes>("UNIT_PIKEMAN"), city->getX(), city->getY(), UNITAI_CITY_DEFENSE);
			city->clearOrderQueue();
			static_cast<CvCityAI*>(city)->AI_chooseProduction();
			(city->isProductionBuilding() ? buildings : others)++;
		}
		player(i).setStrike(false);
		player(i).changeGoldPerTurnByPlayer((PlayerTypes)((i + 1) % 4), 1000);
	}
	CHECK_USUAL(buildings > others);
	checkTotals("after the strike");
}

// A ban on nuclear weapons only forbids new research centers. Those who have one can go on.
TEST(a_ban_on_nuclear_weapons_only_stops_new_nuclear_powers)
{
	startGame("ERA_MODERN", 4);
	playTurns(2);
	connectEverybody();
	const BuildingTypes center = type<BuildingTypes>("BUILDING_NUCLEAR_RESEARCH_CENTER");
	CHECK(GC.getBuildingInfo(center).isAllowsNukes());
	std::vector<UnitTypes> weapons;
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		if (GC.getUnitInfo((UnitTypes)i).getNukeRange() != -1 && GC.getUnitInfo((UnitTypes)i).getProductionCost() > 0)
			weapons.push_back((UnitTypes)i);
	CHECK(!weapons.empty());
	const auto prepare = [&](int id)
	{
		CvCity* city = GET_PLAYER((PlayerTypes)id).getCapitalCity();
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			if (!GC.getTechInfo((TechTypes)i).isRepeat())
				GET_TEAM((TeamTypes)id).setHasTech((TechTypes)i, true, (PlayerTypes)id, false, false);
		for (int i = 0; i < GC.getNumBonusInfos(); i++)
			city->changeFreeBonus((BonusTypes)i, 1);
	};
	const auto weaponsOf = [&](int id)
	{
		int result = 0;
		for (const UnitTypes weapon : weapons)
			result += GET_PLAYER((PlayerTypes)id).getCapitalCity()->canTrain(weapon);
		return result;
	};
	prepare(1);
	prepare(2);
	CvCityAI* first = static_cast<CvCityAI*>(GET_PLAYER((PlayerTypes)1).getCapitalCity());
	CvCityAI* second = static_cast<CvCityAI*>(GET_PLAYER((PlayerTypes)2).getCapitalCity());
	first->setNumRealBuilding(center, 0);
	second->setNumRealBuilding(center, 0);
	CHECK(first->canConstruct(center));
	CHECK(second->canConstruct(center));
	CHECK_EQUAL(0, weaponsOf(1));
	CHECK(first->AI_buildingValue(center) > 0);
	const BuildingTypes silo = type<BuildingTypes>("BUILDING_MISSILE_SILO");
	first->setNumRealBuilding(silo, 0);
	CHECK(!first->canConstruct(silo));
	first->setNumRealBuilding(center, 1);
	CHECK(first->canConstruct(silo));
	first->setNumRealBuilding(silo, 1);
	CHECK(GET_PLAYER((PlayerTypes)1).hasNukes() && GET_TEAM((TeamTypes)1).hasNukes());
	CHECK(!GET_PLAYER((PlayerTypes)2).hasNukes() && !GET_TEAM((TeamTypes)2).hasNukes());
	CHECK_EQUAL((int)weapons.size(), weaponsOf(1));
	GC.getGame().changeNoNukesCount(1);
	CHECK(!second->canConstruct(center));
	CHECK_EQUAL((int)weapons.size(), weaponsOf(1));
	CHECK_EQUAL(0, weaponsOf(2));
	CHECK(!second->canConstruct(silo));
	CHECK(GET_PLAYER((PlayerTypes)1).AI_nukeWeight() > 0);
	GC.getGame().changeNoNukesCount(-1);
	CHECK(second->canConstruct(center));
}

// Gilgamesh dislikes religion. That's no reason to build no libraries and barracks either.
TEST(leaders_only_avoid_the_buildings_that_they_dislike)
{
	startGame("ERA_RENAISSANCE", 7);
	playTurns(3);
	CvPlayerAI& ai = GET_PLAYER((PlayerTypes)1);
	CvCityAI& city = static_cast<CvCityAI&>(*ai.getCapitalCity());
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		if (GC.getBuildingInfo((BuildingTypes)i).getProductionCost() > 0)
			city.setNumRealBuilding((BuildingTypes)i, 0);
	const auto value = [&](int building)
	{
		city.AI_ClearConstructionValueCache();
		return city.AI_buildingValue((BuildingTypes)building);
	};
	const auto likes = [](int leader, int flavor) { return GC.getLeaderHeadInfo((LeaderHeadTypes)leader).getFlavorValue(flavor); };
	int compared = 0, disliked = 0;
	for (int leader = 0; leader < GC.getNumLeaderHeadInfos(); leader++)
	{
		bool dislikes = false;
		for (int i = 0; i < GC.getNumFlavorTypes(); i++)
			dislikes |= likes(leader, i) < 0;
		if (!dislikes)
			continue;
		for (int building = 0; building < GC.getNumBuildingInfos(); building++)
		{
			const CvBuildingInfo& info = GC.getBuildingInfo((BuildingTypes)building);
			if (info.getProductionCost() <= 0 || !city.canConstruct((BuildingTypes)building))
				continue;
			bool isDisliked = false;
			for (int i = 0; i < GC.getNumFlavorTypes(); i++)
				isDisliked |= likes(leader, i) < 0 && info.getFlavorValue(i) > 0;
			ai.setPersonalityType(type<LeaderHeadTypes>("LEADER_BARBARIAN"));
			const int before = value(building);
			ai.setPersonalityType((LeaderHeadTypes)leader);
			const int now = value(building);
			if (before <= 10)
				continue;
			if (isDisliked)
			{
				CHECK(now < before);
				CHECK(now > 0); // The Ziggurat of Sumeria is religious, too.
				disliked++;
			}
			else if (now < before / 2)
				failTest(__FILE__, __LINE__, std::string(GC.getLeaderHeadInfo((LeaderHeadTypes)leader).getType()) + " rates " + info.getType() + " with " + std::to_string(now) + " instead of " + std::to_string(before));
			compared++;
		}
	}
	CHECK(compared > 10);
	CHECK_USUAL(disliked > 0);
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

// Broadway gives as many copies of its resource as the size of the map says (-1 in the XML). The AI has to count those, too.
TEST(the_ai_counts_all_copies_of_a_free_resource)
{
	startGame("ERA_MODERN", 4);
	playTurns(2);
	const CvPlayerAI& ai = player(1);
	CvCityAI* city = static_cast<CvCityAI*>(ai.getCapitalCity());
	const auto value = [&](BuildingTypes building) {
		city->AI_ClearConstructionValueCache();
		return city->AI_buildingValue(building);
	};
	int compared = 0;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
	{
		const BuildingTypes building = (BuildingTypes)i;
		CvBuildingInfo& info = GC.getBuildingInfo(building);
		if (info.getFreeBonus() == NO_BONUS || info.getNumFreeBonuses() != -1)
			continue;
		struct Access : CvBuildingInfo
		{
			static int& number(CvBuildingInfo& i) { return i.*&Access::m_iNumFreeBonuses; }
		};
		const int copies = GC.getGame().getNumFreeBonuses(building);
		CHECK(copies > 0);
		const int bySize = value(building);
		Access::number(info) = copies;
		const int byNumber = value(building);
		Access::number(info) = copies + 20;
		CHECK(value(building) > byNumber); // The number of copies matters.
		Access::number(info) = -1;
		CHECK_EQUAL(byNumber, bySize);
		compared++;
	}
	CHECK_EQUAL(3, compared);
}

// Workers are wanted for resources without an improvement, and not for those that are connected already.
TEST(connected_resources_dont_need_more_workers)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_EGYPT"}, "ERA_INDUSTRIAL");
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		GET_TEAM(player(1).getTeam()).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
	CvCityAI* city = static_cast<CvCityAI*>(player(1).initCity(10, 10, true, true));
	CHECK_EQUAL(0, city->AI_countNumImprovableBonuses(true, NO_TECH));
	const struct { int x, y; const char* bonus; const char* improvement; } resources[] = {
		{9, 10, "BONUS_IRON", "IMPROVEMENT_MINE"}, {11, 10, "BONUS_CORN", "IMPROVEMENT_FARM"}, {10, 11, "BONUS_COW", "IMPROVEMENT_PASTURE"}};
	for (const auto& r : resources)
		GC.getMap().plot(r.x, r.y)->setBonusType(type<BonusTypes>(r.bonus));
	int left = 3;
	CHECK_EQUAL(left, city->AI_countNumImprovableBonuses(true, NO_TECH));
	for (const auto& r : resources)
	{
		CvPlot* plot = GC.getMap().plot(r.x, r.y);
		plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_COTTAGE")); // doesn't connect it
		CHECK_EQUAL(left, city->AI_countNumImprovableBonuses(true, NO_TECH));
		plot->setImprovementType(type<ImprovementTypes>(r.improvement));
		CHECK(plot->canBuild(type<BuildTypes>("BUILD_FORT"), (PlayerTypes)1));
		CHECK_EQUAL(--left, city->AI_countNumImprovableBonuses(true, NO_TECH));
	}
	GC.getMap().plot(9, 10)->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FORT")); // connects everything
	CHECK_EQUAL(0, city->AI_countNumImprovableBonuses(true, NO_TECH));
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
