#include "engine/WholeGame.h"
#include "CvDLLWidgetData.h"

// Small rules that no other test would miss if somebody deleted them. Found by switching off one line of the DLL after the other.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

TEST(the_first_state_religion_takes_over_the_classical_temples)
{
	startGame("ERA_CLASSICAL", 5);
	playTurns(3);
	CvPlayerAI& owner = player(0);
	CvCity& city = *owner.getCapitalCity();
	const BuildingTypes classical = (BuildingTypes)GC.getCivilizationInfo(owner.getCivilizationType()).getCivilizationBuildings(type<BuildingClassTypes>("BUILDINGCLASS_CLASSICAL_TEMPLE"));
	const BuildingTypes temples[] = {type<BuildingTypes>("BUILDING_HINDU_TEMPLE"), type<BuildingTypes>("BUILDING_BUDDHIST_TEMPLE")};
	const ReligionTypes religions[] = {type<ReligionTypes>("RELIGION_HINDUISM"), type<ReligionTypes>("RELIGION_BUDDHISM")};
	const auto start = [&](ReligionTypes state)
	{
		owner.setLastStateReligion(state);
		city.setNumRealBuilding(classical, 1);
		for (BuildingTypes temple : temples)
			city.setNumRealBuilding(temple, 0);
	};
	start(NO_RELIGION);
	owner.setLastStateReligion(religions[0]);
	CHECK_EQUAL(0, city.getNumRealBuilding(classical));
	CHECK_EQUAL(1, city.getNumRealBuilding(temples[0]));
	CHECK_EQUAL(0, city.getNumRealBuilding(temples[1]));

	start(religions[0]); // Those who change their religion later keep them.
	owner.setLastStateReligion(religions[1]);
	CHECK_EQUAL(1, city.getNumRealBuilding(classical));
	CHECK_EQUAL(0, city.getNumRealBuilding(temples[1]));

	start(NO_RELIGION); // There's a temple already.
	city.setNumRealBuilding(temples[1], 1);
	owner.setLastStateReligion(religions[1]);
	CHECK_EQUAL(1, city.getNumRealBuilding(classical));
	CHECK_EQUAL(1, city.getNumRealBuilding(temples[1]));
	checkTotals("after new state religions");
}

TEST(the_strongest_land_unit_can_be_trained)
{
	for (const char* era : {"ERA_ANCIENT", "ERA_MEDIEVAL", "ERA_INDUSTRIAL", "ERA_MODERN"})
	{
		startGame(era, 9);
		playTurns(3);
		for (int i = 0; i < 4; i++)
		{
			const CvCity* capital = player(i).getCapitalCity();
			const UnitTypes strongest = player(i).getStrongestPossibleLandUnit();
			CHECK(strongest != NO_UNIT);
			if (strongest == NO_UNIT)
				continue;
			CHECK(capital->canTrain(strongest));
			CHECK(!isNationalUnitClass((UnitClassTypes)GC.getUnitInfo(strongest).getUnitClassType()));
			for (int j = 0; j < GC.getNumUnitInfos(); j++)
			{
				const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)j);
				if (info.getDomainType() == DOMAIN_LAND && info.getCombat() > GC.getUnitInfo(strongest).getCombat() && !isNationalUnitClass((UnitClassTypes)info.getUnitClassType()))
					CHECK(!capital->canTrain((UnitTypes)j));
			}
		}
	}
}

TEST(spies_steal_the_cheapest_technology_unless_they_choose)
{
	startGame("ERA_RENAISSANCE", 3);
	playTurns(3);
	connectEverybody();
	EspionageMissionTypes steal = NO_ESPIONAGEMISSION;
	for (int i = 0; i < GC.getNumEspionageMissionInfos(); i++)
		if (GC.getEspionageMissionInfo((EspionageMissionTypes)i).getBuyTechCostFactor() > 0)
			steal = (EspionageMissionTypes)i;
	CvPlot* plot = player(1).getCapitalCity()->plot();
	for (const char* tech : {"TECH_PRINTING_PRESS", "TECH_BANKING", "TECH_ASTRONOMY"})
	{
		team(1).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)1, false, false);
		team(0).setHasTech(type<TechTypes>(tech), false, (PlayerTypes)0, false, false);
	}
	CvUnit* spy = player(0).initUnit(type<UnitTypes>("UNIT_SPY"), plot->getX(), plot->getY());
	int cheapest = MAX_INT, choices = 0;
	for (int i = 0; i < GC.getNumTechInfos(); i++)
	{
		const int cost = player(0).getEspionageMissionBaseCost(steal, (PlayerTypes)1, plot, i, spy);
		if (cost < 0)
			continue;
		CHECK(team(1).isHasTech((TechTypes)i) && !team(0).isHasTech((TechTypes)i));
		choices++;
		cheapest = std::min(cheapest, cost);
	}
	CHECK(choices > 0);
	CHECK_EQUAL(cheapest, player(0).getEspionageMissionBaseCost(steal, (PlayerTypes)1, plot, -1, spy));
}

TEST(only_the_aluminum_corporation_helps_with_composites)
{
	startGame("ERA_MODERN", 6);
	playTurns(2);
	CvCity& city = *player(0).getCapitalCity();
	const TechTypes composites = type<TechTypes>("TECH_COMPOSITES");
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
	{
		team(0).setTechBoosted(composites, (PlayerTypes)0, false);
		city.setHasCorporation((CorporationTypes)i, false, false);
		city.setHasCorporation((CorporationTypes)i, true, false);
		CHECK_EQUAL((CorporationTypes)i == type<CorporationTypes>("CORPORATION_11"), team(0).isTechBoosted(composites));
		city.setHasCorporation((CorporationTypes)i, false, false);
	}
}

TEST(global_warming_helps_with_ecology)
{
	startGame("ERA_MODERN", 6);
	playTurns(2);
	CvGame& game = GC.getGame();
	const TechTypes ecology = type<TechTypes>("TECH_ECOLOGY");
	int mild = 0, severe = 0;
	for (int index = 0; index < 1000000; index = index * 3 / 2 + 10)
	{
		team(0).setTechBoosted(ecology, (PlayerTypes)0, false);
		game.setGlobalWarmingIndex(index);
		game.updateGwPercentAnger();
		CHECK_EQUAL(game.calculateGwSeverityRating() >= 30, team(0).isTechBoosted(ecology));
		(team(0).isTechBoosted(ecology) ? severe : mild)++;
	}
	CHECK(mild > 0 && severe > 0);
}

// Every technology boost has exactly one cause here. Similar things don't help.
TEST(similar_things_boost_nothing)
{
	startGame("ERA_ANCIENT", 5);
	playTurns(3);
	CvCity& city = *player(0).getCapitalCity();
	const auto boosts = [&]()
	{
		std::string result;
		for (const char* tech : {"TECH_MATHEMATICS", "TECH_MEDITATION", "TECH_CORPORATION", "TECH_ELECTRICITY", "TECH_SUPERCONDUCTORS", "TECH_THEOLOGY", "TECH_BRONZE_WORKING", "TECH_FISSION"})
			if (team(0).isTechBoosted(type<TechTypes>(tech)))
				result += std::string(tech + 5) + " ";
		return result;
	};
	const auto forget = [&]()
	{
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			team(0).setTechBoosted((TechTypes)i, (PlayerTypes)0, false);
	};
	const struct { const char* person; const char* boost; } people[] = {{"UNIT_ARTIST", ""}, {"UNIT_SCIENTIST", "MATHEMATICS "}, {"UNIT_PROPHET", "MEDITATION "}, {"UNIT_MERCHANT", "CORPORATION "}, {"UNIT_ENGINEER", ""}};
	for (const auto& entry : people)
	{
		forget();
		city.createGreatPeople(type<UnitTypes>(entry.person), false, false);
		CHECK_EQUAL(std::string(entry.boost), boosts());
	}

	const ReligionTypes religion = type<ReligionTypes>("RELIGION_HINDUISM");
	city.setHasReligion(religion, true, false);
	forget();
	city.setHasReligion(religion, false, false);
	CHECK_EQUAL(std::string(), boosts());

	CvPlot& hill = *plotDirection(city.getX(), city.getY(), DIRECTION_NORTH);
	hill.setPlotType(PLOT_HILLS, true, true);
	hill.setFeatureType(NO_FEATURE);
	hill.setOwner((PlayerTypes)0, false, false);
	team(0).setHasTech(type<TechTypes>("TECH_MINING"), true, (PlayerTypes)0, false, false);
	for (const char* bonus : {"", "BONUS_IRON", "BONUS_COPPER"})
	{
		hill.setImprovementType(NO_IMPROVEMENT);
		hill.setBonusType(*bonus ? type<BonusTypes>(bonus) : NO_BONUS);
		forget();
		CvUnit* worker = player(0).initUnit(type<UnitTypes>("UNIT_WORKER"), hill.getX(), hill.getY());
		const BuildTypes mine = type<BuildTypes>("BUILD_MINE");
		for (int i = 0; i < 100 && hill.getImprovementType() == NO_IMPROVEMENT; i++)
		{
			worker->setMoves(0);
			worker->build(mine);
		}
		CHECK(hill.getImprovementType() != NO_IMPROVEMENT);
		CHECK_EQUAL(std::string(bonus) == "BONUS_COPPER" ? std::string("BRONZE_WORKING ") : std::string(), boosts());
		worker->kill(false);
	}

	const TechTypes physics = type<TechTypes>("TECH_PHYSICS");
	for (bool uranium : {false, true})
	{
		hill.setImprovementType(NO_IMPROVEMENT);
		hill.setBonusType(uranium ? type<BonusTypes>("BONUS_URANIUM") : NO_BONUS);
		team(0).setHasTech(physics, false, (PlayerTypes)0, false, false);
		forget();
		team(0).setHasTech(physics, true, (PlayerTypes)0, false, false);
		const bool owned = player(0).countOwnedBonuses(type<BonusTypes>("BONUS_URANIUM")) > 0; // Physics reveals it.
		CHECK_USUAL(owned == uranium);
		CHECK_EQUAL(owned, team(0).isTechBoosted(type<TechTypes>("TECH_FISSION")));
	}
}

TEST(corporations_cost_more_when_the_population_outgrows_the_technologies)
{
	startGame("ERA_INDUSTRIAL", 4);
	playTurns(3);
	const CorporationTypes corporation = type<CorporationTypes>("CORPORATION_1");
	CvCity& city = *player(0).getCapitalCity();
	const int techs = player(0).getTechValue();
	const auto cost = [&](int population)
	{
		city.changePopulation(population - player(0).getTotalPopulation());
		CHECK_EQUAL(population, player(0).getTotalPopulation());
		return city.calculateCorporationMaintenanceTimes100(corporation);
	};
	const int others = player(0).getTotalPopulation() - city.getPopulation();
	const int normal = cost(std::max(others + 1, std::min(techs, others + 5)));
	CHECK(normal > 0);
	if (others < techs)
		CHECK_EQUAL(normal, cost(techs));
	const int doubled = cost(2 * techs);
	CHECK(doubled >= normal * 2 - 3 && doubled <= normal * 2 + 3);
	const int tripled = cost(3 * techs);
	CHECK(tripled >= normal * 3 - 4 && tripled <= normal * 3 + 4);
}

TEST(events_improve_only_the_buildings_that_they_name)
{
	startGame("ERA_MODERN", 4);
	playTurns(3);
	CvCity& city = *player(0).getCapitalCity();
	const auto build = [&](int buildingClass, int count)
	{
		const BuildingTypes building = (BuildingTypes)GC.getCivilizationInfo(city.getCivilizationType()).getCivilizationBuildings(buildingClass);
		if (city.getNumRealBuilding(building) != count)
			city.setNumRealBuilding(building, count);
	};
	int happy = 0, healthy = 0;
	for (int i = 0; i < GC.getNumEventInfos(); i++)
	{
		const CvEventInfo& event = GC.getEventInfo((EventTypes)i);
		std::vector<int> classes;
		for (int j = 0; j < GC.getNumBuildingClassInfos(); j++)
			if (event.getBuildingHappyChange(j) != 0 || event.getBuildingHealthChange(j) != 0)
				classes.push_back(j);
		if (classes.empty())
			continue;
		classes.push_back(type<BuildingClassTypes>("BUILDINGCLASS_GRANARY"));
		EventTriggeredData data;
		data.m_iId = 0;
		data.m_ePlayer = (PlayerTypes)0;
		data.m_iCityId = city.getID();
		for (int j : classes)
		{
			build(j, 1);
			city.setBuildingHappyChange((BuildingClassTypes)j, 1);
			city.setBuildingHealthChange((BuildingClassTypes)j, 2);
			CHECK_EQUAL(1, city.getBuildingHappyChange((BuildingClassTypes)j));
		}
		city.applyEvent((EventTypes)i, data, false);
		for (int j : classes)
		{
			CHECK_EQUAL(1 + event.getBuildingHappyChange(j), city.getBuildingHappyChange((BuildingClassTypes)j));
			CHECK_EQUAL(2 + event.getBuildingHealthChange(j), city.getBuildingHealthChange((BuildingClassTypes)j));
			happy += event.getBuildingHappyChange(j) != 0;
			healthy += event.getBuildingHealthChange(j) != 0;
			city.setBuildingHappyChange((BuildingClassTypes)j, 0);
			city.setBuildingHealthChange((BuildingClassTypes)j, 0);
		}
	}
	CHECK(happy > 3 && healthy > 0);
	checkTotals("after events");
}

TEST(everybody_remembers_who_attacked_a_friend)
{
	int betrayals = 0, others = 0;
	for (int seed = 1; seed <= 6; seed++)
	{
		startGame("ERA_MEDIEVAL", seed);
		playTurns(3);
		connectEverybody();
		team(0).setVassal((TeamTypes)1, false, false);
		const bool friends = seed % 2 == 0;
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
				if (i != j)
					player(i).AI_setAttitudeExtra((PlayerTypes)j, i == 0 && j == 1 && !friends ? -20 : 20);
		const bool close = team(0).AI_getAttitude((TeamTypes)1) >= ATTITUDE_FRIENDLY;
		CHECK_EQUAL(friends, close);
		int before[4];
		for (int i = 0; i < 4; i++)
			before[i] = player(i).AI_getMemoryCount((PlayerTypes)0, MEMORY_BACKSTABBED_ALLY);
		const bool witness = !team(2).isAtWar((TeamTypes)1) && team(2).AI_getAttitude((TeamTypes)1) >= ATTITUDE_ANNOYED;
		team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
		CHECK_EQUAL(before[2] + (close && witness ? 10 : 0), player(2).AI_getMemoryCount((PlayerTypes)0, MEMORY_BACKSTABBED_ALLY));
		CHECK_EQUAL(before[1], player(1).AI_getMemoryCount((PlayerTypes)0, MEMORY_BACKSTABBED_ALLY));
		(close && witness ? betrayals : others)++;
	}
	CHECK(betrayals > 0 && others > 0);
}

TEST(slaves_leave_with_slavery)
{
	startGame("ERA_MEDIEVAL", 7);
	playTurns(3);
	CvPlayerAI& owner = player(0);
	const TechTypes liberalism = type<TechTypes>("TECH_LIBERALISM");
	const UnitClassTypes slave = type<UnitClassTypes>("UNITCLASS_SLAVE");
	if (!owner.hasSlavery())
		owner.changeEnableSlavesCount(1);
	owner.initSlave(owner.getCapitalCity(), false);
	owner.initSlave(owner.getCapitalCity(), false);
	CHECK(owner.getNumSlaveUnits() >= 2);
	CHECK_EQUAL(owner.getNumSlaveUnits(), owner.getUnitClassCount(slave));
	const int others = owner.getNumUnits() - owner.getNumSlaveUnits();
	team(0).setTechBoosted(liberalism, (PlayerTypes)0, false);
	owner.changeEnableSlavesCount(1); // A second reason to have slaves
	owner.changeEnableSlavesCount(-1);
	CHECK(owner.getNumSlaveUnits() >= 2);
	CHECK(!team(0).isTechBoosted(liberalism));
	owner.changeEnableSlavesCount(-1);
	CHECK(!owner.hasSlavery());
	CHECK_EQUAL(0, owner.getNumSlaveUnits());
	CHECK_EQUAL(0, owner.getUnitClassCount(slave));
	CHECK_EQUAL(others, owner.getNumUnits());
	CHECK(team(0).isTechBoosted(liberalism));

	team(0).setTechBoosted(liberalism, (PlayerTypes)0, false); // Without slaves, nobody becomes free.
	owner.changeEnableSlavesCount(1);
	CHECK_EQUAL(GC.getDefineINT("SLAVE_THRESHOLD_START"), owner.getNewSlaveThreshold());
	owner.changeEnableSlavesCount(-1);
	CHECK(!team(0).isTechBoosted(liberalism));
}

TEST(large_nuclear_arsenals_deter)
{
	startGame("ERA_MODERN", 3);
	playTurns(2);
	connectEverybody();
	CvCity* capital = player(0).getCapitalCity();
	const BuildingTypes center = type<BuildingTypes>("BUILDING_NUCLEAR_RESEARCH_CENTER"); // Only its owner counts as a nuclear power.
	const int cities = team(1).getNumCities(), missiles = team(0).getNumNukeUnits();
	CHECK_EQUAL(0, missiles);
	for (int i = 0; i <= cities / 2 + 1; i++)
	{
		capital->setNumRealBuilding(center, 0);
		CHECK_EQUAL(team(0).getPower(true), team(0).getDefensivePower((TeamTypes)1, false));
		capital->setNumRealBuilding(center, 1);
		const int units = team(0).getPower(true), alone = team(0).getPower(false);
		CHECK_EQUAL(units, team(0).getDefensivePower((TeamTypes)1, true));
		CHECK_EQUAL(units, team(0).getDefensivePower());
		CHECK_EQUAL(units + (i > cities / 2 ? 5 * alone : 0), team(0).getDefensivePower((TeamTypes)1, false));
		player(0).initUnit(type<UnitTypes>("UNIT_ICBM"), capital->getX(), capital->getY());
	}
}

TEST(the_help_for_resources_shows_the_communist_manifesto)
{
	startGame("ERA_INDUSTRIAL", 3);
	playTurns(1);
	gDLL->addText("TXT_KEY_MISC_BONUS_RATIO_IDEOLOGY_MODIFIER", L"[ideology %d1]", L"", L"");
	CvPlayerAI& owner = player(0);
	TestEngine::userInterface().city = owner.getCapitalCity();
	const auto help = []
	{
		CvWStringBuffer text;
		CvWidgetDataStruct data = { -1, -1, false, WIDGET_HELP_BONUS_RATIO };
		CvDLLWidgetData::getInstance().parseHelp(text, data);
		return std::wstring(text.getCString());
	};
	owner.changeBonusValueModifier(-owner.getBonusValueModifier());
	CHECK(help().find(L"[ideology") == std::wstring::npos);
	team(0).setHasTech((TechTypes)GC.getIdeologyInfo(IDEOLOGY_COMMUNISM).getTechPrereq(), true, (PlayerTypes)0, false, false);
	owner.changeIdeologyInfluence(IDEOLOGY_COMMUNISM, 1000);
	owner.updateIdeology();
	CHECK_EQUAL(IDEOLOGY_COMMUNISM, owner.getIdeology());
	team(0).changeProjectCount(type<ProjectTypes>("PROJECT_COMMUNIST_MANIFESTO"), 1);
	const int bonus = 10 * GC.getGame().getIdeologyCount(IDEOLOGY_COMMUNISM);
	CHECK(bonus > 0);
	CHECK_EQUAL(bonus, owner.calculateBonusRatioModifier());
	const std::wstring line = L"[ideology " + std::to_wstring(bonus) + L"]";
	CHECK(help().find(line) != std::wstring::npos);
	owner.changeBonusValueModifier(25);
	CHECK(help().find(line) != std::wstring::npos);
}

TEST(colonies_want_to_be_independent_in_modern_times)
{
	startGame("ERA_RENAISSANCE", 4, ISLANDS);
	playTurns(2);
	CvPlayerAI& owner = player(0);
	CvCity* colony = NULL;
	for (int i = 1; i < 4 && !colony; i++)
	{
		const CvPlot* plot = player(i).getCapitalCity()->plot();
		player(i).getCapitalCity()->setPopulation(8);
		owner.acquireCity(player(i).getCapitalCity(), true, false, true);
		if (plot->getPlotCity() && plot->getPlotCity()->isColony())
			colony = plot->getPlotCity();
	}
	CHECK(colony != NULL);
	if (!colony)
		return;
	colony->plot()->setCulture((PlayerTypes)0, 1000000, true, true); // People who feel foreign are angry anyway.
	CHECK_EQUAL(0, colony->getCulturePercentAnger());
	const auto learnEra = [&](const char* era)
	{
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
			if (GC.getTechInfo((TechTypes)tech).getEra() == type<EraTypes>(era) && !GC.getTechInfo((TechTypes)tech).isRepeat())
				team(0).setHasTech((TechTypes)tech, true, (PlayerTypes)0, false, false);
		return colony->getColonyPercentAnger();
	};
	CHECK_EQUAL(0, colony->getColonyPercentAnger());
	const int industrial = learnEra("ERA_INDUSTRIAL"), before = colony->unhappyLevel(), modern = learnEra("ERA_MODERN");
	CHECK(industrial > 0);
	CHECK(modern > industrial);
	CHECK(colony->unhappyLevel() > before);
	CHECK_EQUAL(0, owner.getCapitalCity()->getColonyPercentAnger());
	GC.getInitCore().setOption(GAMEOPTION_NO_COLONY_ANGER, true);
	CHECK_EQUAL(0, colony->getColonyPercentAnger());
}
