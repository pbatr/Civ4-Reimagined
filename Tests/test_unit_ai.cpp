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

struct Soldier : CvUnitAI
{
	static bool board(CvUnitAI* unit, int maxTransportTurns)
	{
		return (unit->*&Soldier::AI_load)(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, 0, 4, maxTransportTurns);
	}
};

// A galleon in a city, next to the sea in front of an enemy city (it's along the lower edge of the map), or next to a lake
static bool boardsToReachAnEnemy(bool lake)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_INDUSTRIAL", 30);
	if (lake)
	{
		for (int x = 9; x <= 11; x++)
			for (int y = 7; y <= 10; y++)
			{
				GC.getMap().plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
				GC.getMap().plot(x, y)->setTerrainType(type<TerrainTypes>("TERRAIN_COAST"), false, false);
			}
		GC.getMap().recalculateAreas();
	}
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false); // Unknown tiles count as passable.
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	CvPlayerAI& enemy = GET_PLAYER((PlayerTypes)1);
	const int y = lake ? 6 : 1;
	player.initCity(10, y, true, true);
	enemy.initCity(17, 1, true, true);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	player.initUnit(type<UnitTypes>("UNIT_GALLEON"), 10, y, UNITAI_ASSAULT_SEA);
	CvUnitAI* soldier = (CvUnitAI*)player.initUnit(type<UnitTypes>("UNIT_CANNON"), 10, y, UNITAI_ATTACK_CITY);
	Soldier::board(soldier, 4);
	return soldier->isCargo();
}

TEST(soldiers_only_board_ships_that_reach_the_enemy)
{
	CHECK(boardsToReachAnEnemy(false));
	CHECK(!boardsToReachAnEnemy(true));
}

// Enemies block the way to a city. If they are next to the army, it attacks them immediately. Otherwise, it goes there first.
TEST(armies_go_to_enemies_that_block_their_way)
{
	struct General : CvUnitAI
	{
		static bool clearTheWay(CvUnitAI* unit, CvPlot* goal) { return (unit->*&General::AI_solveBlockageProblem)(goal, false); }
	};
	for (int distance : {1, 3})
	{
		TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_ANCIENT");
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			GC.getMap().plotByIndex(i)->changeVisibilityCount((TeamTypes)1, 1, NO_INVISIBLE, false);
		CvUnitAI* soldier = (CvUnitAI*)GET_PLAYER((PlayerTypes)1).initUnit(type<UnitTypes>("UNIT_SWORDSMAN"), 5, 8, UNITAI_ATTACK_CITY);
		GET_PLAYER((PlayerTypes)0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5 + distance, 8);
		CHECK(General::clearTheWay(soldier, GC.getMap().plot(5 + distance, 8)));
		const CLLNode<MissionData>* mission = soldier->getGroup()->headMissionQueueNode();
		CHECK(mission != NULL);
		if (mission)
		{
			CHECK_EQUAL((int)MISSION_MOVE_TO, (int)mission->m_data.eMissionType);
			CHECK_EQUAL(5 + distance, mission->m_data.iData1);
			CHECK_EQUAL(distance == 1, (mission->m_data.iFlags & MOVE_DIRECT_ATTACK) != 0);
		}
	}
}

// Every unit that can attack has a value as a sacrifice, even if it is almost dead. A healthy one is worth more.
TEST(dying_units_can_be_sacrificed)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_ANCIENT");
	CvUnitAI* warrior = (CvUnitAI*)GET_PLAYER((PlayerTypes)1).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5, 8, UNITAI_ATTACK);
	const CvPlot* target = GC.getMap().plot(6, 8);
	const int healthy = warrior->AI_sacrificeValue(target);
	warrior->setDamage(warrior->maxHitPoints() - 1);
	warrior->setHasPromotion(type<PromotionTypes>("PROMOTION_DISORGANIZED"), true);
	CHECK_EQUAL(0, warrior->currEffectiveStr(target, warrior)); // rounded
	CHECK(warrior->AI_sacrificeValue(target) > 0);
	CHECK(warrior->AI_sacrificeValue(target) < healthy);
}
