#include "Testing.h"
#include "CvSelectionGroupAI.h"

typedef std::vector<std::pair<const char*, int>> Army;

static CvPlayerAI& player(int id) { return GET_PLAYER((PlayerTypes)id); }
static CvPlot* plot(int x, int y) { return GC.getMap().plot(x, y); }

static void startWar(const char* attacker = "CIVILIZATION_FRANCE", const char* defender = "CIVILIZATION_ENGLAND", int seed = 1)
{
	// The first player is human, so the computer players are 1 and 2.
	TestEngine::newGame({"CIVILIZATION_GERMANY", attacker, defender}, "ERA_ANCIENT", 20, seed);
	GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
}

// All units in one group
static CvSelectionGroupAI* place(int owner, int x, int y, const Army& army, UnitAITypes role)
{
	CvUnit* head = NULL;
	for (const auto& kind : army)
		for (int i = 0; i < kind.second; i++)
		{
			CvUnit* unit = player(owner).initUnit(type<UnitTypes>(kind.first), x, y, role);
			if (head)
				unit->joinGroup(head->getGroup());
			else
				head = unit;
		}
	plot(x, y)->changeAdjacentSight((TeamTypes)1, 2, true, NULL, true);
	return (CvSelectionGroupAI*)head->getGroup();
}

// Player 2's city at 10, 10
static CvCity* enemyCity(const Army& defenders, const std::vector<const char*>& buildings = {})
{
	CvCity* city = player(2).initCity(10, 10, true, true);
	city->setPopulation(5);
	for (const char* building : buildings)
		city->setNumRealBuilding(type<BuildingTypes>(building), 1);
	CvSelectionGroupAI* group = place(2, 10, 10, defenders, UNITAI_CITY_DEFENSE);
	for (CLLNode<IDInfo>* node = group->headUnitNode(); node; node = group->nextUnitNode(node))
		::getUnit(node->m_data)->setFortifyTurns(5);
	return city;
}

// Everyone attacks once, in the order that the AI chooses. Returns whether no defender is left.
static bool fight(CvSelectionGroupAI* group, CvPlot* target)
{
	bool busy = false;
	group->groupAttack(target->getX(), target->getY(), MOVE_DIRECT_ATTACK, busy);
	while (group->getNumUnits() > 0 && group->AI_isGroupAttack())
	{
		group->AI_cancelGroupAttack();
		group->groupAttack(target->getX(), target->getY(), MOVE_DIRECT_ATTACK, busy);
	}
	return target->getNumDefenders((PlayerTypes)2) == 0;
}

// Whether the unit's AI ordered its group to go to or attack this plot. Units don't act on orders because it isn't their player's turn.
static bool ordered(CvSelectionGroupAI* group, int x, int y)
{
	((CvUnitAI*)group->getHeadUnit())->AI_update();
	const CLLNode<MissionData>* mission = group->headMissionQueueNode();
	return mission && mission->m_data.eMissionType == MISSION_MOVE_TO && mission->m_data.iData1 == x && mission->m_data.iData2 == y;
}

TEST(siege_units_that_can_not_reach_a_city_still_get_an_order)
{
	startWar();
	player(1).initCity(10, 10, true, true);
	for (int x = 2; x <= 6; x++)
		for (int y = 2; y <= 6; y++)
			if (x == 2 || x == 6 || y == 2 || y == 6)
				plot(x, y)->setPlotType(PLOT_PEAK);
	for (int x = 3; x <= 5; x++)
		for (int y = 3; y <= 5; y++)
			plot(x, y)->setOwner((PlayerTypes)1, false, false);
	CvSelectionGroupAI* group = place(1, 4, 4, {{"UNIT_CANNON", 1}}, UNITAI_COLLATERAL);
	((CvUnitAI*)group->getHeadUnit())->AI_update();
	CHECK(group->headMissionQueueNode() != NULL);
}

TEST(bombarding_a_city_with_two_defensive_buildings)
{
	startWar();
	CvCity* city = enemyCity({{"UNIT_ARCHER", 1}}, {"BUILDING_WALLS", "BUILDING_CASTLE"});
	CvSelectionGroupAI* group = place(1, 11, 10, {{"UNIT_CANNON", 30}}, UNITAI_ATTACK_CITY);
	for (CLLNode<IDInfo>* node = group->headUnitNode(); node; node = group->nextUnitNode(node))
		::getUnit(node->m_data)->bombard();
	CHECK_EQUAL(0, city->getBuildingDefense());
}

TEST(siege_alone_can_not_take_a_city)
{
	startWar();
	enemyCity({{"UNIT_LONGBOWMAN", 3}});
	CHECK(place(1, 11, 10, {{"UNIT_CANNON", 12}}, UNITAI_ATTACK_CITY)->AI_compareStacks(plot(10, 10), true) < 50);
}

TEST(siege_helps_other_units_to_take_a_city)
{
	startWar();
	enemyCity({{"UNIT_MUSKETMAN", 4}});
	const int without = place(1, 11, 10, {{"UNIT_MUSKETMAN", 6}}, UNITAI_ATTACK_CITY)->AI_compareStacks(plot(10, 10), true);
	const int with = place(1, 11, 11, {{"UNIT_MUSKETMAN", 6}, {"UNIT_CANNON", 3}}, UNITAI_ATTACK_CITY)->AI_compareStacks(plot(10, 10), true);
	CHECK(with > without * 11 / 10);
	CHECK(with < without * 3 / 2);
}

TEST(submarines_are_stronger_on_the_ocean)
{
	startWar();
	plot(5, 0)->setTerrainType(type<TerrainTypes>("TERRAIN_OCEAN"));
	CvUnit* submarine = player(1).initUnit(type<UnitTypes>("UNIT_SUBMARINE"), 4, 0);
	CHECK(submarine->currEffectiveStr(plot(5, 0), submarine) > submarine->currEffectiveStr(plot(3, 0), submarine));
}

TEST(arabia_counts_on_its_bonus_against_other_religions)
{
	startWar("CIVILIZATION_ARABIA");
	enemyCity({{"UNIT_ARCHER", 3}});
	player(1).setFaithConquest(true);
	player(1).changeStateReligionCount(1);
	player(2).changeStateReligionCount(1);
	player(1).setLastStateReligion((ReligionTypes)0);
	CvSelectionGroupAI* group = place(1, 11, 10, {{"UNIT_SWORDSMAN", 5}}, UNITAI_ATTACK_CITY);
	const int nobody = group->AI_compareStacks(plot(10, 10), true);
	player(2).setLastStateReligion((ReligionTypes)0);
	CHECK_EQUAL(nobody, group->AI_compareStacks(plot(10, 10), true));
	player(2).setLastStateReligion((ReligionTypes)1);
	CHECK(group->AI_compareStacks(plot(10, 10), true) > nobody);
}

TEST(war_elephants_attack_weak_enemies_in_the_field)
{
	startWar();
	CvSelectionGroupAI* group = place(1, 5, 5, {{"UNIT_WAR_ELEPHANT", 1}}, UNITAI_ATTACK);
	place(2, 6, 5, {{"UNIT_WARRIOR", 1}}, UNITAI_ATTACK);
	CHECK(ordered(group, 6, 5));
}

TEST(stacks_with_siege_attack_weak_enemies_in_the_field)
{
	startWar();
	CvSelectionGroupAI* group = place(1, 5, 5, {{"UNIT_CANNON", 2}, {"UNIT_MUSKETMAN", 4}}, UNITAI_ATTACK_CITY);
	place(2, 6, 5, {{"UNIT_WARRIOR", 1}}, UNITAI_ATTACK);
	CHECK(ordered(group, 6, 5));
}

TEST(lone_siege_does_not_attack_from_an_unprotected_plot)
{
	startWar();
	CvSelectionGroupAI* group = place(1, 5, 5, {{"UNIT_CANNON", 1}}, UNITAI_COLLATERAL);
	place(2, 6, 5, {{"UNIT_MACEMAN", 4}}, UNITAI_ATTACK);
	CHECK(!ordered(group, 6, 5));
}

TEST(protected_siege_attacks_enemies_next_to_it)
{
	startWar();
	place(1, 5, 5, {{"UNIT_MUSKETMAN", 5}}, UNITAI_ATTACK_CITY);
	CvSelectionGroupAI* group = place(1, 5, 5, {{"UNIT_CANNON", 2}}, UNITAI_COLLATERAL);
	plot(5, 5)->setOwner((PlayerTypes)2, false, false);
	place(2, 6, 5, {{"UNIT_MACEMAN", 6}}, UNITAI_ATTACK);
	CHECK(ordered(group, 6, 5));
}

static int living(int owner)
{
	int count = 0, loop;
	for (CvUnit* unit = player(owner).firstUnit(&loop); unit; unit = player(owner).nextUnit(&loop))
		count += !unit->isDead();
	return count;
}

TEST(lab)
{
	if (!getenv("LAB"))
		return;
	struct { const char* name; Army attackers; Army defenders; std::vector<const char*> buildings; } cases[] = {
		{"8 maces v 3 longbows", {{"UNIT_MACEMAN", 8}}, {{"UNIT_LONGBOWMAN", 3}}},
		{"6 maces v 3 longbows", {{"UNIT_MACEMAN", 6}}, {{"UNIT_LONGBOWMAN", 3}}},
		{"6 maces v 3 longbows walls", {{"UNIT_MACEMAN", 6}}, {{"UNIT_LONGBOWMAN", 3}}, {"BUILDING_WALLS"}},
		{"8 maces v 5 longbows", {{"UNIT_MACEMAN", 8}}, {{"UNIT_LONGBOWMAN", 5}}},
		{"10 maces v 5 longbows", {{"UNIT_MACEMAN", 10}}, {{"UNIT_LONGBOWMAN", 5}}},
		{"6 swords v 3 archers", {{"UNIT_SWORDSMAN", 6}}, {{"UNIT_ARCHER", 3}}},
		{"4 swords v 3 archers", {{"UNIT_SWORDSMAN", 4}}, {{"UNIT_ARCHER", 3}}},
		{"6 swords v 3 archers walls", {{"UNIT_SWORDSMAN", 6}}, {{"UNIT_ARCHER", 3}}, {"BUILDING_WALLS"}},
		{"12 cannons v 3 longbows", {{"UNIT_CANNON", 12}}, {{"UNIT_LONGBOWMAN", 3}}},
		{"8 cannons v 5 muskets", {{"UNIT_CANNON", 8}}, {{"UNIT_MUSKETMAN", 5}}},
		{"8 cannons+2 muskets v 3 muskets", {{"UNIT_CANNON", 8}, {"UNIT_MUSKETMAN", 2}}, {{"UNIT_MUSKETMAN", 3}}},
		{"4 cannons+6 muskets v 5 muskets", {{"UNIT_CANNON", 4}, {"UNIT_MUSKETMAN", 6}}, {{"UNIT_MUSKETMAN", 5}}},
		{"5 cannons+5 muskets v 4 muskets", {{"UNIT_CANNON", 5}, {"UNIT_MUSKETMAN", 5}}, {{"UNIT_MUSKETMAN", 4}}},
		{"2 cannons+8 muskets v 5 muskets", {{"UNIT_CANNON", 2}, {"UNIT_MUSKETMAN", 8}}, {{"UNIT_MUSKETMAN", 5}}},
		{"10 muskets v 5 muskets", {{"UNIT_MUSKETMAN", 10}}, {{"UNIT_MUSKETMAN", 5}}},
		{"4 crossbows+6 maces v 5 longbows", {{"UNIT_CROSSBOWMAN", 4}, {"UNIT_MACEMAN", 6}}, {{"UNIT_LONGBOWMAN", 5}}},
		{"8 elephants v 4 longbows", {{"UNIT_WAR_ELEPHANT", 8}}, {{"UNIT_LONGBOWMAN", 4}}},
		{"6 artillery+4 infantry v 5 infantry", {{"UNIT_ARTILLERY", 6}, {"UNIT_INFANTRY", 4}}, {{"UNIT_INFANTRY", 5}}},
		{"3 artillery+7 infantry v 5 infantry", {{"UNIT_ARTILLERY", 3}, {"UNIT_INFANTRY", 7}}, {{"UNIT_INFANTRY", 5}}},
		{"10 infantry v 5 infantry", {{"UNIT_INFANTRY", 10}}, {{"UNIT_INFANTRY", 5}}},
		{"8 tanks v 5 infantry", {{"UNIT_TANK", 8}}, {{"UNIT_INFANTRY", 5}}},
		{"8 knights v 4 longbows", {{"UNIT_KNIGHT", 8}}, {{"UNIT_LONGBOWMAN", 4}}},
	};
	printf("%-38s ratio  captured  lost  killed\n", "");
	for (const auto& c : cases)
	{
		const int trials = 25;
		int ratio = 0, won = 0, lost = 0, killed = 0;
		for (int seed = 1; seed <= trials; seed++)
		{
			startWar("CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND", seed);
			enemyCity(c.defenders, c.buildings);
			CvSelectionGroupAI* group = place(1, 11, 10, c.attackers, UNITAI_ATTACK_CITY);
			const int attackers = group->getNumUnits(), defenders = plot(10, 10)->getNumDefenders((PlayerTypes)2);
			ratio = group->AI_compareStacks(plot(10, 10), true);
			won += fight(group, plot(10, 10));
			lost += attackers - living(1);
			killed += defenders - plot(10, 10)->getNumDefenders((PlayerTypes)2);
		}
		printf("%-38s %5d  %6d%%  %5.1f %5.1f\n", c.name, ratio, 100 * won / trials, (double)lost / trials, (double)killed / trials);
	}
}
