#include "Testing.h"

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
