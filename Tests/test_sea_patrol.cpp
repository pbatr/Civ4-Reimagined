#include "Testing.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

// Privateers pillage fishing boats while a frigate patrols next to them. Returns how many of them survive.
// The battle ends at once, as it does between two AIs or when the human has turned on quick combat.
static int pillageNextToPatrol(int pillager, int ships, int seed)
{
	TestEngine::newGame({"CIVILIZATION_GREECE", "CIVILIZATION_GERMANY"}, "ERA_RENAISSANCE", 20, seed);
	const int victim = 1 - pillager;
	CHECK(!player(victim).isNoPillage()); // Nobody can pillage protective leaders.
	player(victim).found(5, 1);
	player(0).setOption(PLAYEROPTION_QUICK_ATTACK, true);
	player(0).setOption(PLAYEROPTION_QUICK_DEFENSE, true);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	const ImprovementTypes boats = type<ImprovementTypes>("IMPROVEMENT_FISHING_BOATS");
	at(5, 0)->setImprovementType(boats);
	CHECK_EQUAL(victim, (int)at(5, 0)->getOwnerINLINE());

	CvUnit* patrol = player(victim).initUnit(type<UnitTypes>("UNIT_FRIGATE"), 6, 0);
	patrol->getGroup()->setActivityType(ACTIVITY_PATROL);
	std::vector<int> fleet;
	CvSelectionGroup* group = NULL;
	for (int i = 0; i < ships; i++)
	{
		CvUnit* ship = player(pillager).initUnit(type<UnitTypes>("UNIT_PRIVATEER"), 5, 0);
		ship->setDamage(20); // The frigate only attacks when it is stronger.
		if (group == NULL)
			group = ship->getGroup();
		else
			ship->joinGroup(group);
		fleet.push_back(ship->getID());
	}
	CHECK_EQUAL(ships, group->getNumUnits());
	const int patrolId = patrol->getID();
	player(pillager).setTurnActive(true);
	CHECK(player(pillager).getUnit(fleet[0])->canPillage(at(5, 0)));
	group->pushMission(MISSION_PILLAGE);

	int survivors = 0;
	for (int id : fleet)
	{
		const CvUnit* ship = player(pillager).getUnit(id);
		survivors += ship != NULL && !ship->isDead() && !ship->isDelayedDeath();
	}
	patrol = player(victim).getUnit(patrolId);
	CHECK(survivors < ships || patrol == NULL || patrol->isDead() || patrol->getDamage() > 0); // There was a battle.
	if (ships == 1)
		CHECK_EQUAL(boats, at(5, 0)->getImprovementType()); // Nobody had time to pillage.
	return survivors;
}

TEST(ships_on_patrol_stop_a_pillager)
{
	for (int pillager = 0; pillager < 2; pillager++) // a human and an AI
	{
		int won = 0, lost = 0;
		for (int seed = 1; seed <= 30; seed++)
			(pillageNextToPatrol(pillager, 1, seed) > 0 ? won : lost)++;
		CHECK(won > 0);
		CHECK(lost > 0);
	}
}

TEST(ships_on_patrol_fight_a_pillaging_fleet)
{
	for (int pillager = 0; pillager < 2; pillager++)
	{
		int complete = 0, losses = 0;
		for (int seed = 1; seed <= 30; seed++)
			(pillageNextToPatrol(pillager, 3, seed) == 3 ? complete : losses)++;
		CHECK(complete > 0);
		CHECK(losses > 0);
	}
}
