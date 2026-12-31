#include "engine/HumanPlayer.h"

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
