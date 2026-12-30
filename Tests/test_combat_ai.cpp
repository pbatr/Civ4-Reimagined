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
	CvCity* city = plot(10, 10)->getPlotCity() ? plot(10, 10)->getPlotCity() : player(2).initCity(10, 10, true, true);
	city->setPopulation(5);
	for (const char* building : buildings)
		city->setNumRealBuilding(type<BuildingTypes>(building), 1);
	CvSelectionGroupAI* group = place(2, 10, 10, defenders, UNITAI_CITY_DEFENSE);
	for (CLLNode<IDInfo>* node = group->headUnitNode(); node; node = group->nextUnitNode(node))
		::getUnit(node->m_data)->setFortifyTurns(5);
	return city;
}

// Everyone attacks once in the order that the AI chooses, unless it gives up. Returns whether no defender is left.
static bool fight(CvSelectionGroupAI* group, CvPlot* target)
{
	bool busy = false;
	group->groupAttack(target->getX(), target->getY(), MOVE_DIRECT_ATTACK, busy);
	while (group->getNumUnits() > 0 && group->AI_isGroupAttack())
	{
		group->AI_cancelGroupAttack();
		if (group->AI_isAttackHopeless(target) && !getenv("NEVER_STOP"))
			break;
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

// Units that can't move any more are left behind when the others move into a city.
TEST(tired_units_stay_behind_when_their_group_takes_a_city)
{
	startWar();
	player(1).initCity(3, 3, true, true);
	enemyCity({{"UNIT_WARRIOR", 1}});
	player(2).initCity(16, 16, true, true);
	CvSelectionGroupAI* group = place(1, 9, 10, {{"UNIT_KNIGHT", 6}}, UNITAI_ATTACK_CITY);
	// The unit after the one that gives the order must be one of the tired ones.
	for (CLLNode<IDInfo>* node = group->nextUnitNode(group->headUnitNode()); node; node = group->nextUnitNode(node))
		if (group->nextUnitNode(node))
			::getUnit(node->m_data)->finishMoves();
	player(1).setTurnActive(true);
	for (int i = 0; i < 3 && player(2).getNumCities() > 1; i++)
		group->AI_update();
	CHECK_EQUAL(1, (int)plot(10, 10)->getOwner());
	CHECK_EQUAL(4, plot(9, 10)->getNumUnits());
}

TEST(many_weak_units_can_not_take_a_city)
{
	startWar();
	enemyCity({{"UNIT_ARCHER", 2}});
	CHECK(place(1, 11, 10, {{"UNIT_WARRIOR", 8}}, UNITAI_ATTACK_CITY)->AI_compareStacks(plot(10, 10), true) < GC.getBBAI_ATTACK_CITY_STACK_RATIO());
	CHECK(place(1, 9, 10, {{"UNIT_SWORDSMAN", 8}}, UNITAI_ATTACK_CITY)->AI_compareStacks(plot(10, 10), true) > GC.getBBAI_ATTACK_CITY_STACK_RATIO());
}

TEST(hopeless_attacks_are_stopped)
{
	startWar();
	enemyCity({{"UNIT_LONGBOWMAN", 3}});
	CHECK(place(1, 11, 10, {{"UNIT_WARRIOR", 6}}, UNITAI_ATTACK_CITY)->AI_isAttackHopeless(plot(10, 10)));
	CHECK(!place(1, 9, 10, {{"UNIT_MACEMAN", 8}}, UNITAI_ATTACK_CITY)->AI_isAttackHopeless(plot(10, 10)));
}

TEST(archers_in_a_city_attack_enemies_next_to_it)
{
	startWar();
	player(1).initCity(5, 5, true, true);
	place(1, 5, 5, {{"UNIT_LONGBOWMAN", 3}}, UNITAI_CITY_DEFENSE);
	CvSelectionGroupAI* group = place(1, 5, 5, {{"UNIT_CROSSBOWMAN", 1}}, UNITAI_CITY_DEFENSE);
	place(2, 6, 5, {{"UNIT_AXEMAN", 4}}, UNITAI_ATTACK_CITY);
	CHECK(ordered(group, 6, 5));
}

// Player 1 attacks with everyone in reach for as long as that is worth it.
static int attackTogether()
{
	int battles = 0;
	player(1).setTurnActive(true);
	while (battles < 50 && player(1).AI_coordinatedAttack())
		battles++;
	return battles;
}

// A city of player 1 with enemies next to it
static CvPlot* besiegedCity(const Army& enemies)
{
	player(1).initCity(5, 5, true, true);
	place(1, 5, 5, {{"UNIT_LONGBOWMAN", 1}}, UNITAI_CITY_DEFENSE);
	plot(6, 5)->setOwner((PlayerTypes)1, false, false);
	place(2, 6, 5, enemies, UNITAI_ATTACK_CITY);
	return plot(6, 5);
}

TEST(units_attack_a_stack_together_that_none_of_them_would_attack_alone)
{
	startWar();
	CvPlot* stack = besiegedCity({{"UNIT_MACEMAN", 5}});
	CvSelectionGroupAI* others = place(1, 5, 5, {{"UNIT_MACEMAN", 5}}, UNITAI_COUNTER);
	CHECK(!ordered(others, 6, 5));
	place(1, 5, 5, {{"UNIT_CANNON", 3}}, UNITAI_COLLATERAL);
	CHECK(attackTogether() >= 6);
	CHECK(stack->getNumDefenders((PlayerTypes)2) <= 1);
}

TEST(units_do_not_attack_a_stack_that_is_too_strong_for_all_of_them)
{
	startWar();
	besiegedCity({{"UNIT_RIFLEMAN", 6}});
	place(1, 5, 5, {{"UNIT_AXEMAN", 6}}, UNITAI_COUNTER);
	CHECK_EQUAL(0, attackTogether());
}

TEST(someone_stays_in_the_city_when_the_others_attack_together)
{
	startWar();
	CvPlot* stack = besiegedCity({{"UNIT_WARRIOR", 3}});
	place(1, 5, 5, {{"UNIT_KNIGHT", 5}}, UNITAI_COUNTER);
	CHECK_EQUAL(2, attackTogether()); // the last enemy is no stack any more
	CHECK_EQUAL(1, stack->getNumDefenders((PlayerTypes)2));
	CHECK(plot(5, 5)->getNumDefenders((PlayerTypes)1) >= 1);
}

TEST(groups_on_different_sides_take_a_city_together)
{
	startWar();
	player(1).initCity(3, 3, true, true);
	player(2).initCity(16, 16, true, true);
	enemyCity({{"UNIT_LONGBOWMAN", 3}});
	place(1, 9, 10, {{"UNIT_CANNON", 3}}, UNITAI_ATTACK_CITY);
	place(1, 11, 10, {{"UNIT_CUIRASSIER", 4}}, UNITAI_ATTACK);
	attackTogether();
	CHECK_EQUAL(1, (int)plot(10, 10)->getOwner());
}

TEST(small_groups_do_not_start_a_coordinated_attack_on_a_strong_city)
{
	startWar();
	enemyCity({{"UNIT_LONGBOWMAN", 4}}, {"BUILDING_WALLS"});
	place(1, 9, 10, {{"UNIT_MACEMAN", 2}}, UNITAI_ATTACK_CITY);
	place(1, 11, 10, {{"UNIT_MACEMAN", 1}}, UNITAI_ATTACK);
	CHECK_EQUAL(0, attackTogether());
}

// getUpgradeCity finds a better unit type even if there is no gold or the unit can never be upgraded.
TEST(only_units_that_can_be_upgraded_now_count_as_upgradable)
{
	startWar();
	for (const char* tech : {"TECH_GUNPOWDER", "TECH_RIFLING"})
		GET_TEAM((TeamTypes)1).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)1, false, false);
	player(1).initCity(5, 5, true, true);
	for (int x = 4; x <= 6; x++)
		plot(x, 5)->setOwner((PlayerTypes)1, false, false);
	CvUnitAI* unit = (CvUnitAI*)place(1, 5, 5, {{"UNIT_MACEMAN", 1}}, UNITAI_ATTACK_CITY)->getHeadUnit();
	CHECK(unit->getUpgradeCity(false) != NULL);
	player(1).setGold(0);
	CHECK(!unit->AI_canUpgradeNow());
	player(1).setGold(1000);
	CHECK(unit->AI_canUpgradeNow());
	unit->setHasPromotion(type<PromotionTypes>("PROMOTION_MERCENARY"), true);
	CHECK(!unit->AI_canUpgradeNow());
}

TEST(armies_do_not_wait_for_units_that_can_never_be_upgraded)
{
	startWar();
	for (const char* tech : {"TECH_GUNPOWDER", "TECH_RIFLING"})
		GET_TEAM((TeamTypes)1).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)1, false, false);
	player(1).initCity(5, 10, true, true);
	place(1, 5, 10, {{"UNIT_LONGBOWMAN", 3}}, UNITAI_CITY_DEFENSE);
	enemyCity({{"UNIT_WARRIOR", 1}});
	CvSelectionGroupAI* army = place(1, 5, 10, {{"UNIT_MACEMAN", 14}}, UNITAI_ATTACK_CITY);
	for (CLLNode<IDInfo>* node = army->headUnitNode(); node; node = army->nextUnitNode(node))
		::getUnit(node->m_data)->setHasPromotion(type<PromotionTypes>("PROMOTION_MERCENARY"), true);
	player(1).setGold(5000);
	player(1).changeCommerceRate(COMMERCE_GOLD, 5000); // in hundredths
	player(1).AI_updateAvailableIncome();
	CHECK(!player(1).AI_isFinancialTrouble());
	// Some units may stay behind to guard the city. Then the others decide again.
	bool marching = false;
	for (int i = 0; i < 5; i++)
	{
		int loop;
		for (CvSelectionGroup* group = player(1).firstSelectionGroup(&loop); group; group = player(1).nextSelectionGroup(&loop))
			if (group->getNumUnits() >= 10 && !marching)
			{
				((CvUnitAI*)group->getHeadUnit())->AI_update();
				const CLLNode<MissionData>* mission = group->headMissionQueueNode();
				marching = mission && mission->m_data.eMissionType == MISSION_MOVE_TO;
			}
	}
	CHECK(marching);
}

// Player 0 owns a strip of land from top to bottom between the cities of players 1 and 2.
static void separatedByPlayer0()
{
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_ANCIENT", 20, 1);
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < i; j++)
			GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
	player(1).initCity(4, 10, true, true);
	player(2).initCity(15, 10, true, true);
	for (int y = 0; y < 20; y++)
		for (int x : {0, 10})
			plot(x, y)->setOwner((PlayerTypes)0, false, false);
}

TEST(closed_borders_of_others_keep_armies_from_reaching_an_enemy)
{
	separatedByPlayer0();
	CvTeamAI& team = GET_TEAM((TeamTypes)1);
	CHECK(!team.AI_canReachCities((TeamTypes)2));
	team.setOpenBorders((TeamTypes)0, true);
	CHECK(team.AI_canReachCities((TeamTypes)2));
	team.setOpenBorders((TeamTypes)0, false);
	place(1, 4, 10, {{"UNIT_GALLEY", 1}}, UNITAI_ASSAULT_SEA);
	CHECK(team.AI_canReachCities((TeamTypes)2));
}

TEST(war_plans_against_enemies_out_of_reach_are_given_up)
{
	separatedByPlayer0();
	place(1, 4, 10, {{"UNIT_MACEMAN", 10}}, UNITAI_ATTACK_CITY);
	CvTeamAI& team = GET_TEAM((TeamTypes)1);
	team.AI_setWarPlan((TeamTypes)2, WARPLAN_PREPARING_LIMITED);
	team.AI_setWarPlanStateCounter((TeamTypes)2, 100);
	team.AI_doTurnPost();
	CHECK_EQUAL((int)NO_WARPLAN, (int)team.AI_getWarPlan((TeamTypes)2));
}

// Archers can't kill when they attack either, but they aren't siege for the invasion.
TEST(archers_in_cities_do_not_stop_the_production_of_siege)
{
	startWar();
	place(1, 5, 5, {{"UNIT_MUSKETMAN", 12}}, UNITAI_ATTACK_CITY);
	const int before = player(1).AI_unitValue(type<UnitTypes>("UNIT_CANNON"), UNITAI_ATTACK_CITY, plot(5, 5)->area());
	place(1, 3, 3, {{"UNIT_ARCHER", 8}}, UNITAI_CITY_DEFENSE);
	CHECK_EQUAL(before, player(1).AI_unitValue(type<UnitTypes>("UNIT_CANNON"), UNITAI_ATTACK_CITY, plot(5, 5)->area()));
}

TEST(the_ai_builds_some_siege_but_not_too_much)
{
	startWar();
	CvArea* area = plot(5, 5)->area();
	const UnitTypes cannon = type<UnitTypes>("UNIT_CANNON");
	place(1, 5, 5, {{"UNIT_MUSKETMAN", 15}}, UNITAI_ATTACK_CITY);
	const int musketman = player(1).AI_unitValue(type<UnitTypes>("UNIT_MUSKETMAN"), UNITAI_ATTACK_CITY, area);
	CHECK(player(1).AI_unitValue(cannon, UNITAI_ATTACK_CITY, area) > musketman);
	place(1, 5, 5, {{"UNIT_CANNON", 3}}, UNITAI_ATTACK_CITY);
	CHECK(player(1).AI_unitValue(cannon, UNITAI_ATTACK_CITY, area) < musketman / 2);
}

// Makes the choice of a target public
struct TargetPicker : CvUnitAI { static CvCity* pick(CvUnit* unit) { return (((CvUnitAI*)unit)->*(&TargetPicker::AI_pickTargetCity))(0, MAX_INT, false); } };

TEST(limited_wars_target_cities_that_are_weak_enough)
{
	startWar();
	GET_TEAM((TeamTypes)1).AI_setWarPlan((TeamTypes)2, WARPLAN_LIMITED);
	CvCity* cities[] = {player(2).initCity(5, 10, true, true), player(2).initCity(15, 10, true, true)};
	for (CvCity* city : cities)
	{
		city->setPopulation(5);
		city->plot()->setRevealed((TeamTypes)1, true, false, NO_TEAM, false);
	}
	int strong = 0, weak = 0;
	for (int i = 0; i < 100; i++)
	{
		CvSelectionGroupAI* stack = place(1, 10, 10, {{"UNIT_SWORDSMAN", 5}}, UNITAI_ATTACK_CITY);
		const int strength = stack->AI_sumStrength(cities[0]->plot());
		// One city is a bit too strong for this stack and the other one isn't.
		for (int j = 0; j < 2; j++)
			GET_TEAM((TeamTypes)1).AI_setStrengthMemory(cities[j]->plot(), strength * (j == i % 2 ? 12 : 8) / 10);
		CvCity* target = TargetPicker::pick(stack->getHeadUnit());
		strong += target == cities[i % 2];
		weak += target == cities[1 - i % 2];
		while (stack->getNumUnits() > 1)
			stack->getHeadUnit()->kill(false);
		stack->getHeadUnit()->kill(false);
	}
	CHECK_EQUAL(100, strong + weak);
	CHECK(weak > 2 * strong);
}

TEST(the_ai_expects_realistic_defenders_in_cities_it_can_not_see)
{
	startWar();
	CvCity* city = player(2).initCity(10, 10, true, true);
	GET_TEAM((TeamTypes)2).setHasTech(type<TechTypes>("TECH_HUNTING"), true, (PlayerTypes)2, false, false);
	const int defenders = ((CvCityAI*)city)->AI_neededDefenders();
	const int expected = player(1).AI_expectedCityDefence(city);
	enemyCity({{"UNIT_ARCHER", defenders}});
	const int real = player(1).AI_localDefenceStrength(city->plot(), (TeamTypes)2, DOMAIN_LAND, 0);
	CHECK(expected > real / 3);
	CHECK(expected < real * 3);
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
		{"6 warriors v 1 archer", {{"UNIT_WARRIOR", 6}}, {{"UNIT_ARCHER", 1}}},
		{"8 warriors v 2 archers", {{"UNIT_WARRIOR", 8}}, {{"UNIT_ARCHER", 2}}},
		{"15 warriors v 3 archers", {{"UNIT_WARRIOR", 15}}, {{"UNIT_ARCHER", 3}}},
		{"9 spears v 3 archers", {{"UNIT_SPEARMAN", 9}}, {{"UNIT_ARCHER", 3}}},
		{"10 swords v 4 longbows", {{"UNIT_SWORDSMAN", 10}}, {{"UNIT_LONGBOWMAN", 4}}},
		{"8 axes v 3 longbows", {{"UNIT_AXEMAN", 8}}, {{"UNIT_LONGBOWMAN", 3}}},
		{"10 maces v 4 muskets", {{"UNIT_MACEMAN", 10}}, {{"UNIT_MUSKETMAN", 4}}},
		{"12 maces v 4 riflemen", {{"UNIT_MACEMAN", 12}}, {{"UNIT_RIFLEMAN", 4}}},
		{"10 muskets v 4 riflemen", {{"UNIT_MUSKETMAN", 10}}, {{"UNIT_RIFLEMAN", 4}}},
		{"10 riflemen v 5 infantry", {{"UNIT_RIFLEMAN", 10}}, {{"UNIT_INFANTRY", 5}}},
		{"4 infantry v 5 longbows", {{"UNIT_INFANTRY", 4}}, {{"UNIT_LONGBOWMAN", 5}}},
		{"3 tanks v 6 muskets", {{"UNIT_TANK", 3}}, {{"UNIT_MUSKETMAN", 6}}},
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

// Lets the computer play for some turns. Returns the turn in which player 1 conquered its first city, or 0.
static int campaign(const Army& army, const Army& defenders, int turns, bool show, const char* era = "ERA_MEDIEVAL", int seed = 1)
{
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, era, 20, seed);
	player(0).initCity(3, 17, true, true);
	place(0, 3, 17, {{"UNIT_INFANTRY", 3}}, UNITAI_CITY_DEFENSE);
	player(1).initCity(4, 9, true, true)->setPopulation(5);
	place(1, 4, 9, defenders, UNITAI_CITY_DEFENSE);
	for (int x : {10, 14})
	{
		player(2).initCity(x, 9, true, true)->setPopulation(5);
		place(2, x, 9, defenders, UNITAI_CITY_DEFENSE);
	}
	CvSelectionGroupAI* stack = place(1, 4, 9, army, UNITAI_ATTACK_CITY);
	const int id = stack->getHeadUnit()->getID();
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
			if (i != j)
				GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
	GET_TEAM((TeamTypes)1).setPermanentWarPeace((TeamTypes)2, true);
	GET_TEAM((TeamTypes)2).setPermanentWarPeace((TeamTypes)1, true);

	CvGame& game = GC.getGame();
	game.setAIAutoPlay(turns + 1);
	const int start = game.getGameTurn();
	int last = start;
	for (int updates = 0; game.getGameTurn() < start + turns && updates < turns * 200; updates++)
	{
		game.update();
		if (game.getGameTurn() == last)
			continue;
		last = game.getGameTurn();
		if (show)
		{
			printf("  turn %2d, %d v %d cities:", last - start, player(1).getNumCities(), player(2).getNumCities());
			int loop;
			for (CvSelectionGroup* group = player(1).firstSelectionGroup(&loop); group; group = player(1).nextSelectionGroup(&loop))
				if (group->getHeadUnit() && group->getHeadUnit()->canFight() && group->getHeadUnitAI() != UNITAI_CITY_DEFENSE)
				{
					CvPlot* target = group->AI_getMissionAIPlot();
					printf(" [%d %s ai%d at %d,%d mission %d%s%s ratio %d]", group->getNumUnits(), group->getHeadUnit()->getUnitInfo().getType() + 5, group->getHeadUnitAI(), group->getX(), group->getY(),
						group->AI_getMissionAIType(), target ? " to " : "", target ? (std::to_string(target->getX()) + "," + std::to_string(target->getY())).c_str() : "", group->AI_compareStacks(plot(10, 9)));
				}
			printf("\n");
		}
		if (player(2).getNumCities() < 2)
			return last - start;
	}
	return 0;
}

// Shows what the army does each turn with DRILL=1
TEST(strong_armies_conquer_the_next_city)
{
	const bool show = getenv("DRILL") != NULL;
	const struct { const char* name; Army army, defenders; const char* era; } drills[] = {
		{"12 maces", {{"UNIT_MACEMAN", 12}}, {{"UNIT_LONGBOWMAN", 2}}, "ERA_MEDIEVAL"},
		{"12 swords", {{"UNIT_SWORDSMAN", 12}}, {{"UNIT_ARCHER", 2}}, "ERA_CLASSICAL"},
		{"4 cannons, 10 muskets", {{"UNIT_CANNON", 4}, {"UNIT_MUSKETMAN", 10}}, {{"UNIT_MUSKETMAN", 2}}, "ERA_RENAISSANCE"},
		{"10 tanks", {{"UNIT_TANK", 10}}, {{"UNIT_INFANTRY", 3}}, "ERA_MODERN"},
	};
	for (const auto& d : drills)
	{
		if (show)
			printf("%s\n", d.name);
		CHECK(campaign(d.army, d.defenders, 15, show, d.era) > 0);
	}
}
