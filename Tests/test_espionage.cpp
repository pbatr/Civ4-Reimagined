#include "engine/HumanPlayer.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void start(int seed)
{
	const int points = 30000; // a lot, but possible late in a game with much espionage
	startGame("ERA_MODERN", seed);
	playTurns(4);
	for (int i = 0; i < 4; i++)
	{
		player(i).setGold(1000);
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
		for (int j = 0; j < 4; j++)
			if (i != j)
			{
				team(i).changeEspionagePointsAgainstTeam((TeamTypes)j, points);
				team(i).changeEspionagePointsEver(points);
			}
	}
	// Something that the spies of player 0 can change in the capital of player 1
	CvCity* target = player(1).getCapitalCity();
	for (int i = 0; i < 2; i++)
	{
		target->setHasReligion((ReligionTypes)i, true, false);
		player(i).getCapitalCity()->setHasReligion((ReligionTypes)i, true, false);
		const CivicTypes religious = type<CivicTypes>("CIVIC_ORGANIZED_RELIGION");
		if (!player(i).isStateReligion())
			player(i).setCivics((CivicOptionTypes)GC.getCivicInfo(religious).getCivicOptionType(), religious);
		player(i).setLastStateReligion((ReligionTypes)i);
	}
	target->setNumRealBuilding(type<BuildingTypes>("BUILDING_WALLS"), 1);
	target->setNumRealBuilding(type<BuildingTypes>("BUILDING_LIBRARY"), 1);
	target->clearOrderQueue(); // It could produce gold instead.
	target->pushOrder(ORDER_TRAIN, type<UnitTypes>("UNIT_SETTLER"), UNITAI_SETTLE, false, false, false);
	target->setProduction(50);
	CHECK_EQUAL(50, target->getProduction());
	team(1).changeProjectCount(type<ProjectTypes>("PROJECT_SS_CASING"), 2);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (player(0).canResearch((TechTypes)i))
			team(1).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
	target->plot()->changeCulture((PlayerTypes)0, 100, true);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, true);
	checkTotals("before");
}

static CvPlot* improvedPlot(int owner)
{
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getOwner() == owner && plot->getImprovementType() != NO_IMPROVEMENT && !plot->isCity())
			return plot;
	}
	CvPlot* plot = NULL; // In some worlds, nobody has built anything yet.
	for (int i = 1; !plot && i < NUM_CITY_PLOTS; i++)
	{
		plot = GET_PLAYER((PlayerTypes)owner).getCapitalCity()->getCityIndexPlot(i);
		if (plot && (plot->getOwner() != owner || plot->isWater() || plot->isImpassable() || plot->isCity()))
			plot = NULL;
	}
	CHECK(plot != NULL);
	plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_WORKSHOP"));
	return plot;
}

// The DLL checks itself that the explanation adds up to the real cost.
static void explainCost(EspionageMissionTypes mission, CvPlot* plot, int data)
{
	const PlayerTypes active = GC.getGame().getActivePlayer();
	GC.getInitCore().setActivePlayer((PlayerTypes)0);
	CvWStringBuffer buffer;
	GAMETEXT.setEspionageCostHelp(buffer, mission, (PlayerTypes)1, plot, data, NULL);
	GC.getInitCore().setActivePlayer(active);
}

struct Victim // what a mission can change
{
	int gold, spyGold, happiness, health, revolt, culture, production, counter, improvement;
	explicit Victim(const CvPlot* plot)
	{
		const CvCity* city = player(1).getCapitalCity();
		gold = player(1).getGold(), spyGold = player(0).getGold();
		happiness = city->getEspionageHappinessCounter(), health = city->getEspionageHealthCounter(), revolt = city->getOccupationTimer();
		culture = city->plot()->getCulture((PlayerTypes)0), production = city->getProduction();
		counter = team(0).getCounterespionageTurnsLeftAgainstTeam((TeamTypes)1);
		improvement = plot->getImprovementType();
	}
};

static void checkEffect(const CvEspionageMissionInfo& info, const CvPlot* plot, int data, const Victim& before, int buildings, int projects)
{
	const CvCity* city = player(1).getCapitalCity();
	const Victim after(plot);
	if (info.isDestroyImprovement())
		CHECK_EQUAL(GC.getImprovementInfo((ImprovementTypes)before.improvement).getImprovementPillage(), after.improvement);
	if (info.getDestroyBuildingCostFactor() > 0)
		CHECK_EQUAL(buildings - 1, city->getNumRealBuilding((BuildingTypes)data));
	if (info.getDestroyProjectCostFactor() > 0)
		CHECK_EQUAL(projects - 1, team(1).getProjectCount((ProjectTypes)data));
	if (info.getDestroyProductionCostFactor() > 0)
		CHECK(before.production > 0 && after.production == 0);
	if (info.getBuyTechCostFactor() > 0)
		CHECK(team(0).isHasTech((TechTypes)data));
	if (info.getSwitchCivicCostFactor() > 0)
		CHECK(player(1).isCivic((CivicTypes)data) && player(1).getRevolutionTimer() > 0);
	if (info.getSwitchReligionCostFactor() > 0)
		CHECK_EQUAL(data, (int)player(1).getStateReligion());
	if (info.getStealTreasuryTypes() > 0)
		CHECK(after.gold < before.gold && after.spyGold > before.spyGold);
	else
		CHECK(after.gold == before.gold && after.spyGold == before.spyGold);
	if (info.getCityInsertCultureAmountFactor() > 0)
		CHECK(after.culture > before.culture);
	CHECK_EQUAL(before.happiness + info.getCityUnhappinessCounter(), after.happiness);
	CHECK_EQUAL(before.health + info.getCityPoisonWaterCounter(), after.health);
	CHECK_EQUAL(before.revolt + info.getCityRevoltCounter(), after.revolt);
	CHECK_EQUAL(info.getCounterespionageNumTurns() > 0, after.counter > before.counter);
}

// A mission must cost what the player was told, and change nothing else that is counted.
static int doMission(EspionageMissionTypes mission, CvPlot* plot, int data)
{
	CvPlayer& spy = player(0);
	const std::string what = std::string(GC.getEspionageMissionInfo(mission).getType()) + " " + std::to_string(data);
	if (!spy.canDoEspionageMission(mission, (PlayerTypes)1, plot, data, NULL))
		return 0;
	const int cost = spy.getEspionageMissionCost(mission, (PlayerTypes)1, plot, data, NULL);
	const int points = team(0).getEspionagePointsAgainstTeam((TeamTypes)1);
	const int gold = spy.getGold() + player(1).getGold();
	player(0).AI_espionageVal((PlayerTypes)1, mission, plot, data);
	explainCost(mission, plot, data);
	const CvEspionageMissionInfo& info = GC.getEspionageMissionInfo(mission);
	const Victim before(plot);
	const int buildings = info.getDestroyBuildingCostFactor() > 0 ? player(1).getCapitalCity()->getNumRealBuilding((BuildingTypes)data) : 0;
	const int projects = info.getDestroyProjectCostFactor() > 0 ? team(1).getProjectCount((ProjectTypes)data) : 0;
	if (!spy.doEspionageMission(mission, (PlayerTypes)1, plot, data, NULL))
		return 0;
	checkEffect(info, plot, data, before, buildings, projects);
	if (points - cost != team(0).getEspionagePointsAgainstTeam((TeamTypes)1))
		failTest(__FILE__, __LINE__, what + " should cost " + std::to_string(cost) + ", but costs " + std::to_string(points - team(0).getEspionagePointsAgainstTeam((TeamTypes)1)));
	CHECK_EQUAL(gold, spy.getGold() + player(1).getGold());
	checkTotals(what);
	return 1;
}

TEST(espionage_missions)
{
	start(6);
	HumanPlayer human(1);
	CvPlot* city = player(1).getCapitalCity()->plot();
	CvPlot* field = improvedPlot(1);
	CHECK(field != NULL);
	for (int i = 0; i < GC.getNumCivicInfos(); i++) // Spies can only spread civics of their own country.
		if (GC.getCivicInfo((CivicTypes)i).getCivicOptionType() != type<CivicOptionTypes>("CIVICOPTION_RELIGION") && player(1).canDoCivics((CivicTypes)i) && !player(1).isCivic((CivicTypes)i))
			player(0).setCivics((CivicOptionTypes)GC.getCivicInfo((CivicTypes)i).getCivicOptionType(), (CivicTypes)i);
	int number = 0;
	std::set<std::string> done;
	for (int i = 0; i < GC.getNumEspionageMissionInfos(); i++)
	{
		const CvEspionageMissionInfo& info = GC.getEspionageMissionInfo((EspionageMissionTypes)i);
		if (info.isPassive())
			continue;
		team(0).setEspionagePointsAgainstTeam((TeamTypes)1, 10000);
		int choices = 1;
		if (info.getDestroyBuildingCostFactor() > 0) choices = GC.getNumBuildingInfos();
		if (info.getDestroyProjectCostFactor() > 0) choices = GC.getNumProjectInfos();
		if (info.getBuyTechCostFactor() > 0) choices = GC.getNumTechInfos();
		if (info.getSwitchCivicCostFactor() > 0) choices = GC.getNumCivicInfos();
		if (info.getSwitchReligionCostFactor() > 0)
		{
			choices = GC.getNumReligionInfos();
			// Both AIs may have chosen civics without a state religion
			const CivicTypes civic = type<CivicTypes>("CIVIC_ORGANIZED_RELIGION");
			for (int j = 0; j < 2; j++)
				player(j).setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
		}
		for (int data = info.isTwoPhases() ? 0 : -1, end = data + choices; data < end; data++)
			if (doMission((EspionageMissionTypes)i, info.isDestroyImprovement() ? field : city, data))
			{
				number++;
				done.insert(info.getType());
			}
	}
	CHECK(number > 15);
	for (const char* mission : {"IMPROVEMENT", "BUILDING", "PROJECT", "PRODUCTION"})
		CHECK(done.count(std::string("ESPIONAGEMISSION_DESTROY_") + mission));
	for (const char* mission : {"STEAL_TREASURY", "CITY_INSERT_CULTURE", "CITY_POISON_WATER", "CITY_UNHAPPINESS", "CITY_REVOLT", "BUY_TECH", "SWITCH_CIVIC", "SWITCH_RELIGION", "COUNTERESPIONAGE"})
		if (!done.count(std::string("ESPIONAGEMISSION_") + mission))
			failTest(__FILE__, __LINE__, std::string(mission) + " was never possible");
	human.playTurns(3, 0);
}

static CvUnit* createSpy(int owner, int where)
{
	const CvCity* city = player(where).getCapitalCity();
	CvUnit* spy = player(owner).initUnit(type<UnitTypes>("UNIT_SPY"), city->getX(), city->getY(), UNITAI_SPY);
	spy->setFortifyTurns(GC.getDefineINT("MAX_FORTIFY_TURNS"));
	return spy;
}

// A human player clicks on the button for spy missions and on a random mission.
TEST(spies_of_a_human_player)
{
	start(9);
	HumanPlayer human(3);
	int button = -1;
	for (int i = 0; i < GC.getNumActionInfos(); i++)
		if (GC.getActionInfo(i).getMissionType() == MISSION_ESPIONAGE)
			button = i;
	for (int i = 0; i < 60; i++)
	{
		CvUnit* spy = createSpy(0, 1 + i % 3);
		CHECK(human.canClick(spy, button));
		human.click(spy, button);
		checkTotals("spy " + std::to_string(i));
	}
	CHECK(human.done["popup " + std::to_string(BUTTONPOPUP_DOESPIONAGE)] > 10);
	CHECK(human.done["popup " + std::to_string(BUTTONPOPUP_DOESPIONAGE_TARGET)] > 5);
	human.playTurns(3, 0);
}

TEST(spies_of_the_ai)
{
	start(11);
	for (int turn = 0; turn < 8; turn++)
	{
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
				if (i != j)
					createSpy(i, j);
		playTurns(1);
		checkTotals("spies, turn " + std::to_string(turn));
	}
}

// Everything that makes missions cheaper or more expensive at the same time
TEST(espionage_costs_with_all_modifiers)
{
	start(12);
	CvCity* city = player(1).getCapitalCity();
	const CorporationTypes corporation = type<CorporationTypes>("CORPORATION_1");
	GC.getGame().setHeadquarters(corporation, player(0).getCapitalCity(), false);
	city->setHasCorporation(corporation, true, false, false);
	player(0).setLastStateReligion((ReligionTypes)0);
	for (int holy = 0; holy < 2; holy++)
	{
		if (holy)
			GC.getGame().setHolyCity((ReligionTypes)0, player(0).getCapitalCity(), false);
		for (int counter = 0; counter < 2; counter++)
		{
			if (counter)
				team(1).changeCounterespionageModAgainstTeam((TeamTypes)0, 100);
			for (int i = 0; i < GC.getNumEspionageMissionInfos(); i++)
				if (!GC.getEspionageMissionInfo((EspionageMissionTypes)i).isTwoPhases())
					explainCost((EspionageMissionTypes)i, city->plot(), -1);
		}
	}
	CHECK(player(0).hasHeadquarters(corporation));
}

// A city whose production or building was destroyed thinks again if it belongs to the AI, whoever sent the spy.
TEST(cities_of_the_ai_react_to_sabotage)
{
	for (int humanSpy = 0; humanSpy < 2; humanSpy++)
	{
		start(13);
		HumanPlayer human(1);
		const int owner = humanSpy ? 1 : 0, spy = 1 - owner;
		CvCity* city = player(owner).getCapitalCity();
		city->setNumRealBuilding(type<BuildingTypes>("BUILDING_WALLS"), 1);
		CHECK(player(0).isHuman() && !player(1).isHuman());
		for (const char* name : {"ESPIONAGEMISSION_DESTROY_PRODUCTION", "ESPIONAGEMISSION_DESTROY_BUILDING"})
		{
			city->setProduction(50);
			city->AI_setChooseProductionDirty(false);
			const EspionageMissionTypes mission = type<EspionageMissionTypes>(name);
			const bool done = player(spy).doEspionageMission(mission, (PlayerTypes)owner, city->plot(), GC.getEspionageMissionInfo(mission).isTwoPhases() ? findType("BUILDING_WALLS") : -1, NULL);
			CHECK(done);
			CHECK_EQUAL((int)!city->isHuman(), (int)city->AI_isChooseProductionDirty());
		}
	}
}

// How much a destroyed mine hurts depends on the size of its owner's empire, not on the spy's.
TEST(a_large_empire_does_not_overrate_the_mines_of_others)
{
	start(6);
	CvPlot* field = improvedPlot(1);
	field->setBonusType(type<BonusTypes>("BONUS_IRON"));
	team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	const EspionageMissionTypes mission = type<EspionageMissionTypes>("ESPIONAGEMISSION_DESTROY_IMPROVEMENT");
	const int before = player(0).AI_espionageVal((PlayerTypes)1, mission, field, -1);
	CHECK(before > 0);
	const int cities = player(0).getNumCities();
	for (int i = 0; i < GC.getMap().numPlots() && player(0).getNumCities() < cities + 3; i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isOwned() && player(0).canFound(plot->getX(), plot->getY()))
			player(0).initCity(plot->getX(), plot->getY(), true, true);
	}
	CHECK_EQUAL(player(0).getNumCities(), cities + 3);
	CHECK_EQUAL(player(0).AI_espionageVal((PlayerTypes)1, mission, field, -1), before);
}

// Who spends more on espionage than the other side pays less for missions, down to half. Who spends less pays up to twice as much.
// Because of wrong brackets, almost everyone always paid the normal price.
TEST(espionage_costs_depend_on_the_spending_of_both_sides)
{
	startGame("ERA_MEDIEVAL", 2);
	playTurns(4);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < 2; i++)
		player(i).getCapitalCity()->setPopulation(5);
	const auto cost = [] { return player(0).getEspionageMissionCostModifier(NO_ESPIONAGEMISSION, (PlayerTypes)1); };
	team(0).setEspionagePointsEver(0);
	team(1).setEspionagePointsEver(0);
	const int normal = cost(); // depends on religion and trade, too
	const auto factor = [&](int ours, int theirs)
	{
		team(0).setEspionagePointsEver(ours);
		team(1).setEspionagePointsEver(theirs);
		const int modifier = getEspionageModifier((TeamTypes)0, (TeamTypes)1);
		CHECK_EQUAL(normal * modifier / 100, cost());
		return modifier;
	};
	CHECK_EQUAL(100, factor(0, 0));
	const int equal = factor(10000, 10000);
	CHECK(equal >= 95 && equal <= 105); // One side can have a few more inhabitants.
	CHECK_EQUAL(50, factor(10000, 0));
	CHECK_EQUAL(200, factor(0, 10000));
	int before = 200;
	for (int ours : {2000, 5000, 10000, 20000, 40000})
	{
		const int now = factor(ours, 10000);
		CHECK(now < before);
		CHECK(now >= 50);
		before = now;
	}
}
