#include "engine/HumanPlayer.h"

// The buttons that the game marks as a good idea for the selected unit.

static CvPlayerAI& player() { return GET_PLAYER((PlayerTypes)0); }

static void start()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_CHINA"}, "ERA_CLASSICAL");
	player().found(10, 10);
	for (const char* tech : {"TECH_AGRICULTURE", "TECH_MINING", "TECH_THE_WHEEL"})
		GET_TEAM((TeamTypes)0).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)0, false, false);
}

static int action(MissionTypes mission, int data = -1)
{
	for (int i = 0; i < GC.getNumActionInfos(); i++)
		if (GC.getActionInfo(i).getMissionType() == mission && (data == -1 || GC.getActionInfo(i).getMissionData() == data))
			return i;
	CHECK(!"no such action");
	return -1;
}

static CvUnit* unit(const char* name, int x, int y) { return player().initUnit(type<UnitTypes>(name), x, y); }

TEST(wounded_units_should_heal)
{
	start();
	CvUnit* warrior = unit("UNIT_WARRIOR", 10, 11);
	const int heal = action(MISSION_HEAL);
	CHECK(!warrior->isActionRecommended(heal));
	warrior->setDamage(50, NO_PLAYER);
	CHECK(warrior->isActionRecommended(heal));
	player().setOption(PLAYEROPTION_NO_UNIT_RECOMMENDATIONS, true);
	CHECK(!warrior->isActionRecommended(heal));
	player().setOption(PLAYEROPTION_NO_UNIT_RECOMMENDATIONS, false);
	GC.getGame().setActivePlayer((PlayerTypes)1);
	CHECK(!warrior->isActionRecommended(heal)); // of another player
}

TEST(the_first_units_in_a_city_should_fortify)
{
	start();
	player().killUnits();
	const int fortify = action(MISSION_FORTIFY);
	CvUnit* first = unit("UNIT_WARRIOR", 10, 10);
	CHECK(first->isActionRecommended(fortify));
	CHECK(!unit("UNIT_WARRIOR", 14, 14)->isActionRecommended(fortify)); // no city
	unit("UNIT_WARRIOR", 10, 10);
	CHECK(!first->isActionRecommended(fortify)); // two are enough
}

TEST(workers_should_connect_resources)
{
	start();
	CvUnit* worker = unit("UNIT_WORKER", 11, 10);
	CvPlot* plot = worker->plot();
	plot->setBonusType(type<BonusTypes>("BONUS_WHEAT"));
	const int farm = action(MISSION_BUILD, type<BuildTypes>("BUILD_FARM")), road = action(MISSION_BUILD, type<BuildTypes>("BUILD_ROAD"));
	CHECK(worker->isActionRecommended(farm));
	CHECK(worker->isActionRecommended(road));
	plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	CHECK(!worker->isActionRecommended(farm));
	plot->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	CHECK(!worker->isActionRecommended(road));
}

// Work that somebody has begun should be finished.
TEST(workers_should_finish_what_they_began)
{
	start();
	CvUnit* worker = unit("UNIT_WORKER", 11, 11);
	const BuildTypes mine = type<BuildTypes>("BUILD_MINE");
	worker->plot()->setPlotType(PLOT_HILLS);
	worker->plot()->changeBuildProgress(mine, 1, (TeamTypes)0);
	CHECK(worker->isActionRecommended(action(MISSION_BUILD, mine)));
}

// Whatever is recommended must be possible.
TEST(recommended_actions_are_possible)
{
	startGame("ERA_RENAISSANCE", 9);
	playTurns(5);
	HumanPlayer human(9);
	int recommended = 0, loop;
	for (int turn = 0; turn < 5; turn++)
	{
		for (CvUnit* unit = player().firstUnit(&loop); unit; unit = player().nextUnit(&loop))
			for (int i = 0; i < GC.getNumActionInfos(); i++)
				if (GC.getActionInfo(i).getMissionType() == MISSION_BUILD && GC.getActionInfo(i).getMissionData() != NO_BUILD
					&& unit->isActionRecommended(i))
				{
					recommended++;
					if (!human.canClick(unit, i))
						printf("%s can't %s\n", unit->getUnitInfo().getType(), GC.getActionInfo(i).getType());
					CHECK(human.canClick(unit, i));
				}
		human.playTurns(1, 0);
	}
	CHECK_USUAL(recommended > 0);
}
