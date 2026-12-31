#include "Testing.h"
#include "CvSelectionGroupAI.h"

static CvPlayer& player(int id) { return GET_PLAYER((PlayerTypes)id); }

// Kills a unit as if a unit of player 0 had defeated it and moved to its plot.
static void capture(PlayerTypes loser, const char* unit, UnitTypes winner)
{
	CvUnit* defeated = GET_PLAYER(loser).initUnit(type<UnitTypes>(unit), 5, 5);
	defeated->setCapturingPlayer((PlayerTypes)0);
	defeated->setCapturingUnit(winner);
	defeated->kill(false);
	CHECK_EQUAL(0, GET_PLAYER(loser).getNumUnits());
}

static void startWithSlavery(const char* civilization)
{
	TestEngine::newGame({civilization, "CIVILIZATION_ENGLAND"});
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_LABOR"), type<CivicTypes>("CIVIC_SLAVERY"));
}

TEST(aztecs_turn_defeated_soldiers_into_slaves)
{
	startWithSlavery("CIVILIZATION_AZTEC");
	capture((PlayerTypes)1, "UNIT_WARRIOR", type<UnitTypes>("UNIT_WARRIOR"));
	CHECK_EQUAL(1, player(0).getNumUnits());
	CHECK_EQUAL(1, player(0).getNumSlaveUnits());
}

TEST(animals_and_ships_do_not_become_slaves)
{
	startWithSlavery("CIVILIZATION_AZTEC");
	capture(BARBARIAN_PLAYER, "UNIT_WOLF", type<UnitTypes>("UNIT_WARRIOR"));
	capture((PlayerTypes)1, "UNIT_GALLEY", type<UnitTypes>("UNIT_WARRIOR"));
	CHECK_EQUAL(0, player(0).getNumUnits());
}

TEST(some_units_turn_barbarians_into_slaves)
{
	int count = 0;
	for (int unit = 0; unit < GC.getNumUnitInfos(); unit++)
	{
		if (!GC.getUnitInfo((UnitTypes)unit).isCaptureBarbarianSlaves())
			continue;
		count++;
		startWithSlavery("CIVILIZATION_FRANCE");
		capture((PlayerTypes)1, "UNIT_WARRIOR", (UnitTypes)unit);
		CHECK_EQUAL(0, player(0).getNumSlaveUnits());
		capture(BARBARIAN_PLAYER, "UNIT_WARRIOR", (UnitTypes)unit);
		CHECK_EQUAL(1, player(0).getNumSlaveUnits());
	}
	CHECK(count > 0);
}

TEST(other_civs_do_not_get_slaves_from_battles)
{
	startWithSlavery("CIVILIZATION_FRANCE");
	capture((PlayerTypes)1, "UNIT_WARRIOR", type<UnitTypes>("UNIT_WARRIOR"));
	CHECK_EQUAL(0, player(0).getNumUnits());
}

// The AI compares its own army with those of others by this number.
// Siege units destroy the weakest defensive building first. The castle has to fall before the walls.
TEST(bombarding_a_city_with_several_defensive_buildings)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	player(1).found(8, 8);
	CvCity* city = player(1).getCapitalCity();
	CvUnit* cannon = player(0).initUnit(type<UnitTypes>("UNIT_CANNON"), 8, 9);
	const BuildingTypes walls = type<BuildingTypes>("BUILDING_WALLS"), castle = type<BuildingTypes>("BUILDING_CASTLE");
	CHECK(GC.getBuildingInfo(castle).getDefenseModifier() < GC.getBuildingInfo(walls).getDefenseModifier());
	city->setNumRealBuilding(castle, 1);
	city->setNumRealBuilding(walls, 1);
	cannon->bombardCity(city, 100);
	CHECK_EQUAL(0, city->getNumRealBuilding(castle));
	CHECK_EQUAL(1, city->getNumRealBuilding(walls));
	cannon->bombardCity(city, 100);
	CHECK_EQUAL(0, city->getNumRealBuilding(walls));
}

// The others leave the group while its units are still being asked, one after the other, whether they follow.
TEST(some_units_of_an_army_can_not_follow_into_a_city)
{
	// The first player is human, so the computer players are 1 and 2.
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"});
	GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
	player(1).initCity(3, 3, true, true);
	player(2).initCity(16, 16, true, true);
	player(2).initCity(10, 10, true, true)->setPopulation(5);
	player(2).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 10, 10, UNITAI_CITY_DEFENSE);
	std::vector<CvUnit*> knights;
	for (int i = 0; i < 6; i++)
	{
		knights.push_back(player(1).initUnit(type<UnitTypes>("UNIT_KNIGHT"), 9, 10, UNITAI_ATTACK_CITY));
		if (i > 0)
			knights[i]->joinGroup(knights[0]->getGroup());
	}
	GC.getMap().plot(9, 10)->changeAdjacentSight((TeamTypes)1, 2, true, NULL, true);
	CvSelectionGroupAI* group = (CvSelectionGroupAI*)knights[0]->getGroup();
	// Only the first and the last one can still move.
	for (CLLNode<IDInfo>* node = group->nextUnitNode(group->headUnitNode()); group->nextUnitNode(node); node = group->nextUnitNode(node))
		::getUnit(node->m_data)->finishMoves();
	player(1).setTurnActive(true);
	for (int i = 0; i < 3 && player(2).getNumCities() > 1; i++)
		group->AI_update();
	CHECK_EQUAL(1, (int)GC.getMap().plot(10, 10)->getOwner());
	CHECK_EQUAL(4, GC.getMap().plot(9, 10)->getNumUnits());
}

TEST(traits_change_the_value_of_units_only_a_little)
{
	int withBonus = 0;
	for (int civ = 0; civ < GC.getNumCivilizationInfos(); civ++)
	{
		const CvCivilizationInfo& civilization = GC.getCivilizationInfo((CivilizationTypes)civ);
		if (!civilization.isPlayable())
			continue;
		TestEngine::newGame({civilization.getType()});
		int best = 0;
		for (int i = 0; i < GC.getNumUnitClassInfos(); i++)
		{
			const UnitTypes unit = (UnitTypes)civilization.getCivilizationUnits(i);
			if (unit != NO_UNIT && GC.getUnitInfo(unit).getDomainType() == DOMAIN_LAND && player(0).canTrain(unit))
				best = std::max(best, GC.getGame().AI_combatValue(unit));
		}
		const int value = player(0).getTypicalUnitValue(NO_UNITAI, DOMAIN_LAND);
		CHECK(best > 0);
		CHECK(value >= best);
		CHECK(value <= best * 3 / 2);
		withBonus += value > best;
	}
	CHECK(withBonus > 0);
}

// Players lose all units with their last city, and one of them can still be fighting.
TEST(a_fight_ends_when_one_side_disappears)
{
	for (const bool attackerDies : {false, true})
	{
		TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_FRANCE"});
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		const UnitTypes warrior = type<UnitTypes>("UNIT_WARRIOR");
		CvUnit* attacker = GET_PLAYER((PlayerTypes)0).initUnit(warrior, 5, 5);
		CvUnit* defender = GET_PLAYER((PlayerTypes)1).initUnit(warrior, 6, 5);
		attacker->setAttackPlot(defender->plot(), false);
		attacker->setCombatUnit(defender, true);
		defender->setCombatUnit(attacker, false);
		attacker->setCombatTimer(5);
		CHECK(attacker->isFighting() && defender->isFighting());
		CvUnit* survivor = attackerDies ? defender : attacker;
		(attackerDies ? attacker : defender)->kill(false);
		CHECK(!survivor->isFighting());
		CHECK(survivor->getAttackPlot() == NULL);
		CHECK_EQUAL(0, survivor->getCombatTimer());
		CHECK(!survivor->plot()->isFighting());
	}
}
