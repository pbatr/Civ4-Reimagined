#include "engine/HumanPlayer.h"
#include "CvMessageData.h"

// Commands that humans give with the shift key wait until the ones before them are done.

static CvUnit* newGroupOf(CvPlayer& player, const char* unit, CvPlot* plot, UnitAITypes role)
{
	CvUnit* result = player.initUnit(type<UnitTypes>(unit), plot->getX(), plot->getY(), role);
	result->getGroup()->setActivityType(ACTIVITY_AWAKE);
	return result;
}

// Land near a city that belongs to its owner
static std::vector<CvPlot*> landNear(const CvCity& city)
{
	std::vector<CvPlot*> result;
	for (int i = 0; i < NUM_CITY_PLOTS; i++)
		if (CvPlot* plot = plotCity(city.getX(), city.getY(), i))
			if (i != CITY_HOME_PLOT && !plot->isWater() && !plot->isPeak() && plot->getOwner() == city.getOwner() && plot->area() == city.area())
				result.push_back(plot);
	return result;
}

TEST(workers_do_queued_work_one_after_the_other)
{
	startGame("ERA_RENAISSANCE", 7);
	playTurns(3);
	HumanPlayer human(7);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CHECK(player.isHuman());
	player.killUnits(); // Nobody else works here.
	CvCity* capital = player.getCapitalCity();
	const std::vector<CvPlot*> land = landNear(*capital);
	CHECK_USUAL(land.size() >= 2);
	if (land.size() < 2)
		return;
	const BuildTypes road = type<BuildTypes>("BUILD_ROAD");
	CvPlot* const targets[] = {land[0], land[1]};
	CvUnit* worker = newGroupOf(player, "UNIT_WORKER", capital->plot(), UNITAI_WORKER);
	CvSelectionGroup* group = worker->getGroup();
	CHECK_EQUAL(worker->plot(), group->lastMissionPlot());
	int length = 0;
	for (CvPlot* target : targets)
	{
		target->setRouteType(NO_ROUTE, true);
		group->pushMission(MISSION_MOVE_TO, target->getX(), target->getY(), 0, true, true);
		CHECK_EQUAL(target, group->lastMissionPlot());
		group->pushMission(MISSION_BUILD, road, -1, 0, true, true);
		CHECK_EQUAL(target, group->lastMissionPlot()); // where the work will be done
		CHECK(group->getLengthMissionQueue() >= length);
		length = group->getLengthMissionQueue();
	}
	CHECK(length >= 3);
	int turnOfFirst = -1, turnOfSecond = -1;
	for (int turn = 0; turn < 30 && turnOfSecond == -1; turn++)
	{
		human.playTurns(1, 0);
		if (turnOfFirst == -1 && targets[0]->isRoute())
			turnOfFirst = turn;
		if (turnOfSecond == -1 && targets[1]->isRoute())
			turnOfSecond = turn;
	}
	CHECK(turnOfFirst != -1);
	CHECK(turnOfSecond > turnOfFirst);
	CHECK_EQUAL(0, group->getLengthMissionQueue());
	CHECK_EQUAL(targets[1], worker->plot());
	checkTotals("after the work");
}

// Those who have already used up their moves stay behind when the others of their group jump.
TEST(exhausted_paratroopers_stay_behind)
{
	startGame("ERA_MODERN", 5);
	playTurns(2);
	HumanPlayer human(5);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CvPlot* start = player.getCapitalCity()->plot();
	std::vector<CvUnit*> units;
	for (int i = 0; i < 5; i++)
	{
		units.push_back(newGroupOf(player, "UNIT_PARATROOPER", start, UNITAI_PARADROP));
		units[i]->setMoves(i < 3 ? 0 : units[i]->maxMoves());
		if (i > 0)
			units[i]->joinGroup(units[0]->getGroup());
	}
	CvSelectionGroup* group = units[0]->getGroup();
	CHECK_EQUAL(5, group->getNumUnits());
	CvPlot* target = NULL;
	for (CvPlot* plot : landNear(*player.getCapitalCity()))
		if (units[0]->canParadropAt(start, plot->getX(), plot->getY()))
			target = plot;
	CHECK_USUAL(target != NULL);
	if (!target)
		return;
	group->pushMission(MISSION_PARADROP, target->getX(), target->getY(), 0, false, true);
	for (int i = 0; i < 5; i++)
	{
		CHECK_EQUAL(i < 3 ? target : start, units[i]->plot());
		CHECK_EQUAL(units[i < 3 ? 0 : 3]->getGroup(), units[i]->getGroup());
	}
	CHECK_EQUAL(3, units[0]->getGroup()->getNumUnits());
	CHECK_EQUAL(2, units[3]->getGroup()->getNumUnits());
	checkTotals("after the jump");
}

// A worker of the AI is on its way to build a workshop. When the way gets blocked, it must not build it where it stands.
TEST(workers_dont_build_in_the_wrong_place)
{
	const ImprovementTypes hamlet = type<ImprovementTypes>("IMPROVEMENT_HAMLET"), workshop = type<ImprovementTypes>("IMPROVEMENT_WORKSHOP");
	const BuildTypes build = type<BuildTypes>("BUILD_WORKSHOP");
	for (const bool blocked : {false, true})
	{
		startGame("ERA_RENAISSANCE", 7);
		playTurns(3);
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
		CHECK(!player.isHuman());
		player.killUnits();
		player.setTurnActive(true, false); // Nobody can do anything out of turn.
		CvMap& map = GC.getMap();
		CvCity* capital = player.getCapitalCity();
		// Grassland with hamlets from the capital to the target
		CvPlot *start = map.plot(capital->getX() + 1, capital->getY()), *target = map.plot(capital->getX() + 5, capital->getY());
		std::vector<CvPlot*> others;
		for (int x = 0; x < 7; x++)
			for (int y = -1; y <= 1; y++)
			{
				CvPlot* plot = map.plot(start->getX() + x, start->getY() + y);
				plot->setFeatureType(NO_FEATURE);
				plot->setBonusType(NO_BONUS);
				plot->setPlotType(PLOT_LAND, false, false);
				plot->setTerrainType(type<TerrainTypes>("TERRAIN_GRASS"), false, false);
				plot->setRouteType(NO_ROUTE, false);
				plot->setOwner((PlayerTypes)1, false, false);
				plot->setImprovementType(plot == target ? NO_IMPROVEMENT : hamlet);
				if (plot != target)
					others.push_back(plot);
			}
		map.recalculateAreas();
		CvUnit* worker = newGroupOf(player, "UNIT_WORKER", start, UNITAI_WORKER);
		CHECK(worker->canBuild(start, build) && worker->canBuild(target, build)); // It could replace a hamlet.
		CvSelectionGroup* group = worker->getGroup();
		group->pushMission(MISSION_MOVE_TO, target->getX(), target->getY(), 0, false, false, MISSIONAI_BUILD, target);
		group->pushMission(MISSION_BUILD, build, -1, 0, true, false, MISSIONAI_BUILD, target);
		CHECK_EQUAL(2, group->getLengthMissionQueue()); // It needs several turns.
		CHECK_EQUAL(target, group->AI_getMissionAIPlot());
		if (blocked)
			for (int x = -1; x <= 1; x++)
				for (int y = -1; y <= 1; y++)
					if (x || y)
						map.plot(target->getX() + x, target->getY() + y)->setPlotType(PLOT_PEAK, false, false);
		for (int step = 0; step < 10 && group->getLengthMissionQueue() > 0; step++)
		{
			worker->setMoves(0);
			group->autoMission();
		}
		CHECK_EQUAL(0, group->getLengthMissionQueue());
		for (CvPlot* plot : others)
			if (!plot->isPeak())
				CHECK(plot->getImprovementType() == hamlet && plot->getBuildProgress(build) == 0);
		CHECK_EQUAL(!blocked, worker->plot() == target);
		CHECK_EQUAL(!blocked, target->getImprovementType() == workshop);
	}
}

// With Alt, all units of a kind are upgraded at once. The button shows what that costs.
TEST(upgrading_all_units_of_a_kind_costs_what_the_button_promised)
{
	for (int affordable : {100, 50}) // percent of the price
	{
		startGame("ERA_RENAISSANCE", 7);
		playTurns(3);
		HumanPlayer human(7);
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
		const CvCity* city = player.getCapitalCity();
		const UnitTypes archer = type<UnitTypes>("UNIT_ARCHER");
		player.killUnits();
		std::vector<CvPlot*> land = landNear(*city);
		CHECK(!land.empty());
		CvUnit* first = player.initUnit(archer, city->getX(), city->getY());
		for (int i = 0; i < 4; i++)
			player.initUnit(archer, land[i % land.size()]->getX(), land[i % land.size()]->getY())->setExperience(5 * i);
		player.initUnit(archer, city->getX(), city->getY())->finishMoves(); // too tired
		player.initUnit(type<UnitTypes>("UNIT_WARRIOR"), city->getX(), city->getY());
		UnitTypes better = NO_UNIT;
		for (int i = 0; i < GC.getNumUnitInfos() && better == NO_UNIT; i++)
			if (first->canUpgrade((UnitTypes)i, true))
				better = (UnitTypes)i;
		CHECK(better != NO_UNIT);
		if (better == NO_UNIT)
			return;
		const int price = player.upgradeAllPrice(better, archer), single = first->upgradePrice(better);
		CHECK_EQUAL(5 * single, price);
		player.setGold(price * affordable / 100);
		CvNetDoCommand(player.getID(), first->getID(), COMMAND_UPGRADE, better, -1, true).Execute();
		const int upgraded = 5 * affordable / 100;
		CHECK_EQUAL(price * affordable / 100 - upgraded * single, player.getGold());
		int loop, archers = 0, betterOnes = 0, warriors = 0;
		for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
			if (!unit->isDelayedDeath())
			{
				archers += unit->getUnitType() == archer;
				betterOnes += unit->getUnitType() == better;
				warriors += unit->getUnitType() == type<UnitTypes>("UNIT_WARRIOR");
			}
		CHECK_EQUAL(upgraded, betterOnes);
		CHECK_EQUAL(6 - upgraded, archers);
		CHECK_EQUAL(1, warriors);
	}
}
