#include "Testing.h"
#include "CvSelectionGroupAI.h"

static CvUnitAI* cityWithDefenders(const char* unit)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvPlayerAI& cityOwner = GET_PLAYER((PlayerTypes)1);
	cityOwner.initCity(10, 10, true, true);
	GET_TEAM((TeamTypes)0).declareWar(cityOwner.getTeam(), false, NO_WARPLAN);
	CvUnit* defender = NULL;
	for (int i = 0; i < 4; i++)
		defender = cityOwner.initUnit(type<UnitTypes>(unit), 10, 10, UNITAI_CITY_DEFENSE);
	return (CvUnitAI*)defender;
}

static void placeEnemyNextToCity(const char* unit, int count)
{
	for (int i = 0; i < count; i++)
		GET_PLAYER((PlayerTypes)0).initUnit(type<UnitTypes>(unit), 11, 10, UNITAI_ATTACK);
}

// AI_update only gives the order: units don't act on it because it isn't their player's turn.
TEST(city_defenders_attack_a_weak_enemy_next_to_the_city)
{
	CvUnitAI* defender = cityWithDefenders("UNIT_SWORDSMAN");
	CHECK_EQUAL(0, defender->collateralDamage());
	placeEnemyNextToCity("UNIT_WARRIOR", 1);
	defender->AI_update();
	CHECK_EQUAL(MISSIONAI_COUNTER_ATTACK, defender->getGroup()->AI_getMissionAIType());
	const CLLNode<MissionData>* mission = defender->getGroup()->headMissionQueueNode();
	CHECK_EQUAL(11, mission->m_data.iData1);
	CHECK_EQUAL(10, mission->m_data.iData2);
}

TEST(city_defenders_stay_inside_when_the_enemy_is_strong)
{
	CvUnitAI* defender = cityWithDefenders("UNIT_WARRIOR");
	placeEnemyNextToCity("UNIT_INFANTRY", 4);
	defender->AI_update();
	CHECK(defender->getGroup()->AI_getMissionAIType() != MISSIONAI_COUNTER_ATTACK);
}

struct Explorer : CvUnitAI
{
	static bool fly(CvUnitAI* unit) { return (unit->*&Explorer::AI_exploreAir2)(); }
};

// Two parts of the map are hidden, equally far away: a single tile, and a square of nine tiles.
TEST(airplanes_explore_where_they_see_the_most)
{
	for (int seed = 1; seed <= 10; seed++)
	{
		TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MODERN", 40, seed);
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
		player.initCity(20, 20, true, true);
		CvUnitAI* airplane = (CvUnitAI*)player.initUnit(type<UnitTypes>("UNIT_FIGHTER"), 20, 20, UNITAI_DEFENSE_AIR);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			const bool hidden = (abs(plot->getX() - 26) <= 1 && abs(plot->getY() - 20) <= 1) || (plot->getX() == 14 && plot->getY() == 20);
			if (!hidden)
				plot->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, true);
			CHECK_EQUAL(plot->isVisible((TeamTypes)0, false), !hidden);
		}
		CHECK(Explorer::fly(airplane));
		const CLLNode<MissionData>* mission = airplane->getGroup()->headMissionQueueNode();
		const int x = mission ? mission->m_data.iData1 : airplane->getReconPlot() ? airplane->getReconPlot()->getX() : -1;
		CHECK_EQUAL(x, 26);
	}
}
