#include "engine/HumanPlayer.h"
#include <algorithm>
#include <map>
#include <set>

// A human player who leaves all units, the production and the citizens to the computer.
class LazyPlayer
{
public:
	int improvementsBroughtBack; // plots that got an improvement again which had been replaced before
	int improvementsReplaced;
	int forestsRemoved;
	int improvementsBuilt;

	LazyPlayer(const char* era, int seed, int turnsBefore, bool careful)
		: improvementsBroughtBack(0), improvementsReplaced(0), forestsRemoved(0), improvementsBuilt(0), player(startGameFor(era, seed, turnsBefore)), human(seed)
	{
		player.setOption(PLAYEROPTION_SAFE_AUTOMATION, careful);
		player.setOption(PLAYEROPTION_LEAVE_FORESTS, careful);
		int loop;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			city->AI_updateBestBuild(); // The old plans don't know the options.
	}

	void playTurns(int turns)
	{
		for (int i = 0; i < turns && player.isAlive(); i++)
		{
			preventBankruptcy(200);
			automateEverything();
			for (int j = 1; j < 4; j++) // The AI players sometimes spend too much, but that doesn't matter here.
				GET_PLAYER((PlayerTypes)j).setGold(std::max(100, GET_PLAYER((PlayerTypes)j).getGold()));
			std::map<CvPlot*, std::pair<int, int>> before;
			for (int j = 0; j < GC.getMap().numPlots(); j++)
			{
				CvPlot* plot = GC.getMap().plotByIndex(j);
				if (plot->getOwner() == player.getID() && !plot->isCity())
					before[plot] = std::make_pair(plot->getImprovementType(), plot->getFeatureType());
			}
			human.playTurns(1, 0);
			for (const auto& entry : before)
				if (entry.first->getOwner() == player.getID() && !entry.first->isCity())
					compare(*entry.first, (ImprovementTypes)entry.second.first, (FeatureTypes)entry.second.second);
		}
	}

private:
	CvPlayerAI& player;
	HumanPlayer human;
	std::map<CvPlot*, std::set<int>> replaced;

	static CvPlayerAI& startGameFor(const char* era, int seed, int turnsBefore)
	{
		startGame(era, seed, ONE_CONTINENT);
		for (int turn = 0; turn < turnsBefore; turn++)
		{
			GET_PLAYER((PlayerTypes)0).resetInstabilityProgress(); // A civil war can end the game early.
			::playTurns(1);
		}
		GC.getGame().setAIAutoPlay(0);
		CvTeamAI& team = GET_TEAM(GET_PLAYER((PlayerTypes)0).getTeam());
		for (int i = 0; i < MAX_CIV_TEAMS; i++)
			if (i != team.getID() && !team.isAtWar((TeamTypes)i))
				team.AI_setWarPlan((TeamTypes)i, NO_WARPLAN); // The AI might be about to declare war. That is up to the human now.
		return GET_PLAYER((PlayerTypes)0);
	}

	void automateEverything()
	{
		int loop;
		for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
		{
			std::vector<AutomateTypes> possible;
			for (int i = 0; i < NUM_AUTOMATE_TYPES; i++)
				if (unit->canAutomate((AutomateTypes)i))
					possible.push_back((AutomateTypes)i);
			if (!unit->isAutomated() && !possible.empty())
				unit->automate(possible[unit->getID() / 8192 % possible.size()]);
		}
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			if (!city->isProductionAutomated())
				city->setProductionAutomated(true, false);
			if (!city->isCitizensAutomated())
				city->setCitizensAutomated(true);
		}
		if (player.getCurrentResearch() == NO_TECH && player.AI_bestTech(3) != NO_TECH)
			player.pushResearch(player.AI_bestTech(3), true);
		for (int percent = 0; percent <= 100; percent += 10)
		{
			player.setCommercePercent(COMMERCE_RESEARCH, 100 - percent);
			player.setCommercePercent(COMMERCE_GOLD, percent);
			if (player.calculateGoldRate() >= 0)
				break;
		}
	}

	void compare(CvPlot& plot, ImprovementTypes oldImprovement, FeatureTypes oldFeature)
	{
		const ImprovementTypes improvement = plot.getImprovementType();
		// Forests on resources may go, because most improvements for resources need the space.
		if (oldFeature != NO_FEATURE && plot.getFeatureType() == NO_FEATURE && GC.getFeatureInfo(oldFeature).getYieldChange(YIELD_PRODUCTION) > 0
			&& plot.getBonusType(player.getTeam()) == NO_BONUS)
			forestsRemoved++;
		if (improvement == oldImprovement || improvement == NO_IMPROVEMENT)
			return;
		improvementsBuilt++;
		if (oldImprovement == NO_IMPROVEMENT || GC.getImprovementInfo(oldImprovement).getImprovementUpgrade() == improvement || oldImprovement == GC.getDefineINT("RUINS_IMPROVEMENT"))
			return;
		improvementsReplaced++;
		if (replaced[&plot].count(improvement))
			improvementsBroughtBack++;
		replaced[&plot].insert(oldImprovement);
	}
};

// Workers without other work replaced farms by workshops although the farm was better, and the other way round a few turns later.
// It still happens now and then when the city needs more or less food: 10 times in these games, and 35 times before.
TEST(automated_workers_rarely_undo_their_work)
{
	int built = 0, broughtBack = 0;
	for (int seed : {3, 20, 52, 60, 65})
	{
		LazyPlayer player("ERA_MODERN", seed, 20, false);
		for (int turn = 0; turn < 40; turn++)
		{
			GET_PLAYER((PlayerTypes)0).resetInstabilityProgress(); // A civil war would end the game too early.
			player.playTurns(1);
		}
		built += player.improvementsBuilt;
		broughtBack += player.improvementsBroughtBack;
	}
	if (getenv("SHOW_TURNS"))
		printf("built %d, brought back %d\n", built, broughtBack);
	CHECK(built > 60);
	CHECK_USUAL(broughtBack < 20);
	CHECK(broughtBack * 5 < built);
}

TEST(automated_workers_respect_the_options_of_the_player)
{
	for (const char* era : {"ERA_CLASSICAL", "ERA_RENAISSANCE"})
	{
		LazyPlayer player(era, 7, 5, true);
		player.playTurns(30);
		if (getenv("SHOW_TURNS"))
			printf("%s built %d, replaced %d, removed %d\n", era, player.improvementsBuilt, player.improvementsReplaced, player.forestsRemoved);
		CHECK(player.improvementsBuilt > 0);
		CHECK_EQUAL(0, player.improvementsReplaced);
		CHECK_EQUAL(0, player.forestsRemoved);
	}
}

// Whoever takes over an automated unit decides alone what it does. It has no plans left from its time as an automated unit.
TEST(units_keep_no_plans_after_their_automation)
{
	startGame("ERA_RENAISSANCE", 3, ISLANDS);
	playTurns(3);
	HumanPlayer user(1);
	CvPlayerAI& human = GET_PLAYER((PlayerTypes)0);
	CHECK(human.isHuman());
	CvCity* port = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && !port; i++)
	{
		CvPlot* place = GC.getMap().plotByIndex(i);
		if (place->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && !place->isOwned() && human.canFound(place->getX(), place->getY()))
			port = human.initCity(place->getX(), place->getY(), true, true);
	}
	CHECK(port);
	if (!port)
		return;
	CvPlot* plot = port->plot();
	CvUnit* ship = human.initUnit(type<UnitTypes>("UNIT_GALLEON"), plot->getX(), plot->getY());
	CvUnit* workers[2];
	for (CvUnit*& worker : workers)
	{
		worker = human.initUnit(type<UnitTypes>("UNIT_WORKER"), plot->getX(), plot->getY());
		worker->setTransportUnit(ship);
	}
	workers[1]->joinGroup(workers[0]->getGroup());
	CHECK(workers[0]->isCargo() && workers[1]->isCargo());
	CvSelectionGroup* group = workers[0]->getGroup();
	const auto automate = [&]()
	{
		group->setAutomateType(AUTOMATE_BUILD);
		group->AI_setMissionAI(MISSIONAI_BUILD, plot, NULL);
		CHECK_EQUAL(2, human.AI_plotTargetMissionAIs(plot, MISSIONAI_BUILD));
	};

	automate();
	group->setAutomateType(NO_AUTOMATE);
	CHECK_EQUAL(0, human.AI_plotTargetMissionAIs(plot, MISSIONAI_BUILD));

	// One of them can't move anymore. "Skip" lets both wait aboard the ship.
	automate();
	workers[0]->finishMoves();
	workers[1]->setMoves(0);
	group->pushMission(MISSION_SKIP, -1, -1, 0, false, true);
	CHECK_EQUAL(0, human.AI_plotTargetMissionAIs(plot, MISSIONAI_BUILD));
	for (CvUnit* worker : workers)
		CHECK(worker->getTransportUnit() == ship);

	// The same if the plan comes from an AI that played before the human took over
	group->AI_setMissionAI(MISSIONAI_BUILD, plot, NULL);
	group->pushMission(MISSION_SKIP, -1, -1, 0, false, true);
	for (CvUnit* worker : workers)
		CHECK(worker->getTransportUnit() == ship);
}

// The path of an automated unit doesn't depend on enemies that the player can't see. If it plans to rest where one of them is, it goes
// there and finds out on the way, like a unit that the player moves.
TEST(automated_units_are_not_stopped_by_enemies_they_cannot_see)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_ANCIENT");
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CvUnit* scout = GET_PLAYER((PlayerTypes)0).initUnit(type<UnitTypes>("UNIT_SCOUT"), 5, 8);
	GET_PLAYER((PlayerTypes)1).initUnit(type<UnitTypes>("UNIT_ARCHER"), 9, 8);
	GC.getMap().setRevealedPlots((TeamTypes)0, true, false);
	CvPlot* hidden = GC.getMap().plot(9, 8);
	CHECK(!hidden->isVisible((TeamTypes)0, false));
	CvSelectionGroup* group = scout->getGroup();
	group->setAutomateType(AUTOMATE_EXPLORE);
	CHECK(group->AI_isControlled());
	CHECK(group->generatePath(group->plot(), GC.getMap().plot(10, 8), MOVE_NO_ENEMY_TERRITORY));
	CHECK(group->generatePath(group->plot(), hidden, MOVE_NO_ENEMY_TERRITORY));

	// Once the scout sees the archer, it can't go there anymore.
	scout->setXY(8, 8);
	scout->getGroup()->setAutomateType(AUTOMATE_EXPLORE);
	CHECK(hidden->isVisible((TeamTypes)0, false));
	CHECK(!scout->getGroup()->generatePath(scout->plot(), hidden, MOVE_NO_ENEMY_TERRITORY));
}

// A missionary and its escort are selected together and told to work automatically. The missionary does, although the soldier leads the group.
TEST(units_work_automatically_even_if_others_lead_their_group)
{
	const char* pairs[][2] = {{"UNIT_JEWISH_MISSIONARY", "UNIT_SWORDSMAN"}, {"UNIT_WORKER", "UNIT_SETTLER"}};
	for (const auto& pair : pairs)
	{
		TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
		CvPlayerAI& human = GET_PLAYER((PlayerTypes)0);
		human.found(5, 8);
		CvUnit* worker = human.initUnit(type<UnitTypes>(pair[0]), 5, 8);
		CvUnit* leader = human.initUnit(type<UnitTypes>(pair[1]), 5, 8);
		leader->joinGroup(worker->getGroup());
		CHECK(worker->getGroup()->getHeadUnit() == leader);
		const AutomateTypes work = worker->canAutomate(AUTOMATE_RELIGION) ? AUTOMATE_RELIGION : AUTOMATE_BUILD;
		CHECK(worker->getGroup()->canDoCommand(COMMAND_AUTOMATE, work, -1)); // the button
		human.setTurnActive(true, false);
		const IDInfo units[] = {leader->getIDInfo(), worker->getIDInfo()};
		for (const IDInfo& unit : units)
			::getUnit(unit)->doCommand(COMMAND_AUTOMATE, work, -1);
		CHECK_EQUAL((int)work, (int)worker->getGroup()->getAutomateType());
		CHECK_EQUAL(1, worker->getGroup()->getNumUnits());
		CHECK(!leader->isAutomated()); // It waits for orders.
		worker->getGroup()->AI_update(); // A check of the DLL fails if it never finds anything to do.
		CHECK(leader->canMove());

		// Such a group can come from an old saved game. It waits for orders too.
		worker = human.initUnit(type<UnitTypes>(pair[0]), 5, 8);
		leader->joinGroup(worker->getGroup());
		CHECK_EQUAL(2, leader->getGroup()->getNumUnits());
		leader->getGroup()->setAutomateType(work);
		CHECK(leader->getGroup()->readyToMove());
		leader->getGroup()->AI_update();
		CHECK(!leader->isAutomated());
		CHECK(leader->canMove());
	}
}

// Two knights explore on their own. After an attack, one of them goes to guard a city nearby, and the other one still explores.
TEST(the_rest_of_an_exploring_group_keeps_its_order)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	CvPlayerAI& human = GET_PLAYER((PlayerTypes)0);
	human.found(5, 8);
	CvPlot* city = GC.getMap().plot(5, 8);
	while (city->getNumUnits() > 0)
		::getUnit(city->headUnitNode()->m_data)->kill(false);
	CHECK(city->getPlotCity()->AI_neededDefenders() > 0);
	human.setTurnActive(true, false);
	CvUnit* knights[2];
	for (CvUnit*& knight : knights)
		knight = human.initUnit(type<UnitTypes>("UNIT_KNIGHT"), 6, 8);
	knights[1]->joinGroup(knights[0]->getGroup());
	for (CvUnit* knight : knights)
		knight->setMadeAttack(true);
	CvSelectionGroup* group = knights[0]->getGroup();
	group->setAutomateType(AUTOMATE_EXPLORE);
	CHECK(group->readyToMove());
	static_cast<CvSelectionGroupAI*>(group)->AI_update();
	int guards = 0, explorers = 0;
	for (CvUnit* knight : knights)
	{
		CHECK_EQUAL(1, knight->getGroup()->getNumUnits());
		if (knight->isAutomated())
			explorers += knight->getGroup()->getAutomateType() == AUTOMATE_EXPLORE;
		else
			guards += knight->plot() == city;
	}
	CHECK_EQUAL(1, guards);
	CHECK_EQUAL(1, explorers);
}
