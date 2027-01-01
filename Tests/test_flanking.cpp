#include "engine/WholeGame.h"

static CvUnit* create(PlayerTypes owner, const char* unit, const CvPlot* plot)
{
	return GET_PLAYER(owner).initUnit(type<UnitTypes>(unit), plot->getX(), plot->getY());
}

// Two empty neighbors that belong to nobody
static bool findField(CvPlot*& from, CvPlot*& to)
{
	CvMap& map = GC.getMap();
	const auto empty = [](const CvPlot* plot)
	{
		return plot && !plot->isWater() && !plot->isPeak() && !plot->isHills() && plot->getFeatureType() == NO_FEATURE && !plot->isOwned() && plot->getNumUnits() == 0 && !plot->isGoody();
	};
	for (int i = 0; i < map.numPlots(); i++)
	{
		from = map.plotByIndex(i);
		to = plotDirection(from->getX(), from->getY(), DIRECTION_EAST);
		if (empty(from) && empty(to))
			return true;
	}
	return false;
}

// Attacks eight crossbowmen and a pikeman, who are protected by a warrior, and returns how many crossbowmen were hurt or died.
static void attackCrossbowmen(int seed, bool inCity, int earlierDamage, int& hurt, int& dead)
{
	startGame("ERA_MEDIEVAL", seed);
	const PlayerTypes us = (PlayerTypes)1, them = (PlayerTypes)2;
	CvTeam& team = GET_TEAM(GET_PLAYER(us).getTeam());
	team.meet(GET_PLAYER(them).getTeam(), false);
	if (!team.isAtWar(GET_PLAYER(them).getTeam()))
		team.declareWar(GET_PLAYER(them).getTeam(), false, WARPLAN_TOTAL);
	CvPlot *from, *to;
	CHECK(findField(from, to));
	if (inCity)
		CHECK(GET_PLAYER(them).initCity(to->getX(), to->getY(), true, false) != NULL);
	std::vector<int> crossbowmen;
	for (int i = 0; i < 8; i++)
	{
		CvUnit* crossbowman = create(them, "UNIT_CROSSBOWMAN", to);
		crossbowman->setDamage(earlierDamage, NO_PLAYER);
		crossbowmen.push_back(crossbowman->getID());
	}
	const int pikeman = create(them, "UNIT_PIKEMAN", to)->getID();
	const int warrior = create(them, "UNIT_WARRIOR", to)->getID();
	CvUnit* knight = create(us, "UNIT_KNIGHT", from);
	CHECK_EQUAL(6, knight->getUnitInfo().getCollateralDamageMaxUnits());
	knight->setBaseCombatStr(40); // It wins against everybody, and then the cheapest unit defends the others.
	knight->attack(to, true);

	// Other units defend cities, and in other worlds also the field.
	const bool warriorDefended = GET_PLAYER(them).getUnit(warrior) == NULL;
	if (!inCity)
		CHECK_USUAL(warriorDefended);
	if (warriorDefended)
		CHECK_EQUAL(0, GET_PLAYER(them).getUnit(pikeman)->getDamage());
	hurt = dead = 0;
	for (const int id : crossbowmen)
	{
		const CvUnit* unit = GET_PLAYER(them).getUnit(id);
		dead += unit == NULL;
		hurt += unit != NULL && unit->getDamage() > earlierDamage;
	}
	checkTotals("after the attack");
}

TEST(flanking_attacks_hurt_up_to_six_units_in_the_field)
{
	int hurt, dead;
	attackCrossbowmen(1, false, 0, hurt, dead);
	CHECK_USUAL(hurt == 6); // Each of them has a small chance to escape.
	CHECK(hurt >= 3 && hurt <= 6);
	CHECK(dead <= 1);
	attackCrossbowmen(2, false, 90, hurt, dead);
	CHECK_EQUAL(0, hurt);
	CHECK_USUAL(dead == 6);
	CHECK(dead >= 3 && dead <= 7); // with the defender, if it was one of them
	attackCrossbowmen(3, true, 0, hurt, dead);
	CHECK(hurt + dead <= 1); // the defender itself
}

// Siege units can only damage a defender up to a limit. A cannon that has to wait for a battle on its own plot may find a defender
// that others have damaged more than that in the meantime. Its attack doesn't bring any of it back.
TEST(an_attack_never_heals_the_defender)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE");
	CvPlayer &rome = GET_PLAYER((PlayerTypes)0), &france = GET_PLAYER((PlayerTypes)1);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	rome.found(3, 8);
	france.found(15, 8);
	CvPlot* target = GC.getMap().plot(9, 8);
	int alreadyHurt = 0;
	for (int i = 0; i < 60; i++)
	{
		const IDInfo defender = france.initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), 9, 8)->getIDInfo();
		const IDInfo neighbour = france.initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), 9, 9)->getIDInfo();
		const IDInfo companion = rome.initUnit(type<UnitTypes>("UNIT_KNIGHT"), 8, 8)->getIDInfo();
		const IDInfo knight = rome.initUnit(type<UnitTypes>("UNIT_KNIGHT"), 8, 7)->getIDInfo();
		const IDInfo cannon = rome.initUnit(type<UnitTypes>("UNIT_CANNON"), 8, 8)->getIDInfo();
		const auto finishBattle = [](const IDInfo& id)
		{
			for (int update = 0; update < 100 && ::getUnit(id) && ::getUnit(id)->isCombat(); update++)
				::getUnit(id)->updateCombat();
		};
		::getUnit(companion)->attack(GC.getMap().plot(9, 9), false);
		::getUnit(cannon)->attack(target, false);
		CHECK(!::getUnit(cannon)->isFighting()); // It has to wait.
		::getUnit(knight)->attack(target, false);
		finishBattle(knight);
		finishBattle(companion);
		const int damage = ::getUnit(defender) ? ::getUnit(defender)->getDamage() : 0;
		if (damage > ::getUnit(cannon)->combatLimit())
		{
			alreadyHurt++;
			finishBattle(cannon);
			CHECK(::getUnit(defender) != NULL);
			if (::getUnit(defender))
				CHECK_EQUAL(damage, ::getUnit(defender)->getDamage());
		}
		for (const IDInfo& id : {defender, neighbour, companion, knight, cannon})
			if (CvUnit* unit = ::getUnit(id))
				unit->kill(false);
	}
	CHECK(alreadyHurt > 5);
}
