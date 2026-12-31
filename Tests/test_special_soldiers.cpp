#include "Testing.h"
#include "engine/WholeGame.h"
#include "CvSelectionGroupAI.h"

// Paratroopers, looters and spies of the AI in situations that they are meant for

static CvPlayerAI& player(int id) { return GET_PLAYER((PlayerTypes)id); }
static CvPlot* plot(int x, int y) { return GC.getMap().plot(x, y); }

// Player 1 owns a city at 4, 10 and player 2 one at 12, 10, which is at war with them. The first player is human.
static void startWar(const char* era, const char* enemy = "CIVILIZATION_ENGLAND")
{
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", enemy}, era, 20);
	player(0).found(8, 2);
	player(1).found(4, 10);
	player(2).found(12, 10);
	for (int i = 0; i < 3; i++)
	{
		player(i).setCurrentEra(type<EraTypes>(era));
		player(i).getCapitalCity()->setPopulation(6);
	}
	GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		for (int team = 1; team < 3; team++)
		{
			GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)team, true, false, NO_TEAM, false);
			GC.getMap().plotByIndex(i)->changeVisibilityCount((TeamTypes)team, 1, NO_INVISIBLE, false);
		}
	for (int i = 1; i < 3; i++)
	{
		GET_TEAM((TeamTypes)i).AI_updateAreaStragies();
		player(i).AI_updateAttitudeCache();
	}
}

static CvUnit* build(int owner, const char* kind, int x, int y, UnitAITypes task)
{
	return player(owner).initUnit(type<UnitTypes>(kind), x, y, task);
}

// The first order that the AI gives to the unit, as "kind of mission: x, y"
static std::string firstOrder(CvUnit* unit)
{
	unit->AI_update();
	const CLLNode<MissionData>* mission = unit->getGroup()->headMissionQueueNode();
	if (!mission)
		return "nothing";
	const MissionData& data = mission->m_data;
	return std::string(GC.getMissionInfo(data.eMissionType).getType()) + ": " + std::to_string(data.iData1) + ", " + std::to_string(data.iData2);
}

TEST(paratroopers_jump_next_to_a_weak_city)
{
	startWar("ERA_MODERN");
	for (int i = 0; i < 6; i++)
		build(1, "UNIT_INFANTRY", 4, 10, UNITAI_CITY_DEFENSE);
	build(2, "UNIT_WARRIOR", 12, 10, UNITAI_CITY_DEFENSE);
	CvUnit* unit = build(1, "UNIT_PARATROOPER", 4, 10, UNITAI_PARADROP);
	const std::string order = firstOrder(unit);
	const CLLNode<MissionData>* mission = unit->getGroup()->headMissionQueueNode();
	CHECK_EQUAL(std::string("MISSION_PARADROP"), order.substr(0, order.find(':')));
	CHECK(mission && plotDistance(mission->m_data.iData1, mission->m_data.iData2, 12, 10) == 1);
}

// Nobody can loot the land of protective leaders. The unit still blocks it.
TEST(looters_destroy_improvements_of_enemies_that_are_not_protective)
{
	for (const bool isProtective : {false, true})
		for (const bool alreadyThere : {false, true})
		{
			startWar("ERA_MEDIEVAL", isProtective ? "CIVILIZATION_ENGLAND" : "CIVILIZATION_ROME");
			CHECK_EQUAL((int)isProtective, (int)player(2).hasTrait(type<TraitTypes>("TRAIT_PROTECTIVE")));
			for (int i = 0; i < 6; i++)
				build(1, "UNIT_PIKEMAN", 4, 10, UNITAI_CITY_DEFENSE);
			for (int i = 0; i < 3; i++)
				build(2, "UNIT_PIKEMAN", 12, 10, UNITAI_CITY_DEFENSE);
			plot(11, 10)->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_TOWN"));
			CHECK_EQUAL(2, (int)plot(11, 10)->getOwner());
			CvUnit* unit = build(1, "UNIT_KNIGHT", alreadyThere ? 11 : 10, 10, UNITAI_PILLAGE);
			CHECK_EQUAL((int)!isProtective, (int)unit->canPillage(plot(11, 10)));
			const char* expected = !alreadyThere ? "MISSION_MOVE_TO: 11, 10" : isProtective ? "MISSION_SKIP: -1, -1" : "MISSION_PILLAGE: -1, -1";
			CHECK_EQUAL(std::string(expected), firstOrder(unit));
		}
}

TEST(spies_start_a_revolt_when_the_army_waits_outside)
{
	startWar("ERA_RENAISSANCE");
	for (int i = 0; i < 2; i++)
		build(2, "UNIT_PIKEMAN", 12, 10, UNITAI_CITY_DEFENSE);
	player(2).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>("BUILDING_WALLS"), 1);
	player(2).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>("BUILDING_CASTLE"), 1);
	for (int i = 0; i < 12; i++)
		build(1, "UNIT_MACEMAN", 11, 10, UNITAI_ATTACK_CITY);
	GET_TEAM((TeamTypes)1).changeEspionagePointsAgainstTeam((TeamTypes)2, 100000);
	CvUnit* spy = build(1, "UNIT_SPY", 12, 10, UNITAI_SPY);
	spy->setFortifyTurns(5);
	firstOrder(spy);
	const CLLNode<MissionData>* mission = spy->getGroup()->headMissionQueueNode();
	CHECK(mission && mission->m_data.eMissionType == MISSION_ESPIONAGE);
	if (mission && mission->m_data.eMissionType == MISSION_ESPIONAGE)
		CHECK(GC.getEspionageMissionInfo((EspionageMissionTypes)mission->m_data.iData1).getCityRevoltCounter() > 0);
}
