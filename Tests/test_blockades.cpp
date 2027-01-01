#include "Testing.h"
#include "CvSelectionGroupAI.h"

// A city on the coast is blockaded. Do the ships in its port drive the enemy away?

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

// The city of player 1 lies at the water in the south of the map.
static CvCity* startBlockade(const char* ship, const char* blockader, UnitAITypes ai, int ships, CvUnit*& enemy, std::vector<CvUnit*>& port)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE", "CIVILIZATION_ROME"}, "ERA_RENAISSANCE");
	player(1).found(10, 1);
	CvCity* city = player(1).getCapitalCity();
	for (int i = 0; i < 3; i++) // nobody has to leave the port to protect the city
		player(1).initUnit(type<UnitTypes>("UNIT_LONGBOWMAN"), 10, 1, UNITAI_CITY_DEFENSE);
	player(0).found(5, 12);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	enemy = player(0).initUnit(type<UnitTypes>(blockader), 11, 0);
	port.clear();
	for (int i = 0; i < ships; i++)
		port.push_back(player(1).initUnit(type<UnitTypes>(ship), 10, 1, ai));
	enemy->getGroup()->pushMission(MISSION_PLUNDER);
	return city;
}

static bool attacks(const CvUnit* ship, const CvUnit* enemy)
{
	const CvSelectionGroup* group = ship->getGroup();
	return group->getLengthMissionQueue() > 0 && group->getMissionType(0) == MISSION_MOVE_TO && group->getMissionData1(0) == enemy->getX() && group->getMissionData2(0) == enemy->getY();
}

TEST(ships_only_attack_a_blockade_that_they_can_break)
{
	for (const UnitAITypes ai : {UNITAI_ATTACK_SEA, UNITAI_RESERVE_SEA})
		for (const int ships : {1, 2, 4})
			for (const bool strong : {true, false})
			{
				CvUnit* enemy;
				std::vector<CvUnit*> port;
				CvCity* city = startBlockade(strong ? "UNIT_DESTROYER" : "UNIT_GALLEY", strong ? "UNIT_GALLEY" : "UNIT_DESTROYER", ai, ships, enemy, port);
				CHECK(city->isBlockaded());
				const int odds = port[0]->getGroup()->AI_attackOdds(enemy->plot(), true);
				CHECK(strong ? odds > 90 : odds < 10);
				port[0]->AI_update();
				CHECK_EQUAL(strong, attacks(port[0], enemy));
			}
}
