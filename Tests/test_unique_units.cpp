#include "Testing.h"

// Unique units keep the promises of their strategy texts.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* plotAt(int x, int y) { return GC.getMap().plot(x, y); }

// Two civilizations at war on flat land that belongs to nobody around (9, 9)
static void start(const char* civilization, const char* era = "ERA_ANCIENT")
{
	TestEngine::newGame({civilization, "CIVILIZATION_JAPAN"}, era);
	player(0).found(3, 3);
	player(1).found(16, 3);
	team(0).meet((TeamTypes)1, false);
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		plot->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
		plot->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, true);
		if (plot->getY() > 7)
			plot->setOwner(NO_PLAYER, false, false);
	}
}

static CvUnit* create(int owner, const char* unit, int x, int y) { return player(owner).initUnit(type<UnitTypes>((std::string("UNIT_") + unit).c_str()), x, y); }

static void learn(const char* name) { team(0).setHasTech(type<TechTypes>((std::string("TECH_") + name).c_str()), true, (PlayerTypes)0, false, false); }

// All bonuses of the defender minus those of the attacker, in percent
static int defence(const CvUnit* defender, const CvUnit* attacker)
{
	CombatDetails details;
	defender->maxCombatStr(defender->plot(), attacker, &details);
	return details.iModifierTotal;
}

static void attack(CvUnit* attacker, int x, int y)
{
	attacker->attack(plotAt(x, y), true);
	for (int i = 0; i < 20 && attacker->isCombat(); i++)
		attacker->updateCombat(true);
}

TEST(gallic_warriors_are_stronger_on_hills_and_against_injured_units)
{
	start("CIVILIZATION_CELT");
	CvUnit *gaul = create(0, "CELTIC_GALLIC_WARRIOR", 9, 9), *swordsman = create(0, "SWORDSMAN", 9, 9), *enemy = create(1, "AXEMAN", 10, 9);
	CHECK_EQUAL(defence(enemy, swordsman), defence(enemy, gaul));
	enemy->setDamage(30, NO_PLAYER);
	CHECK_EQUAL(defence(enemy, swordsman) - 10, defence(enemy, gaul));
	enemy->setDamage(0, NO_PLAYER);
	plotAt(10, 9)->setPlotType(PLOT_HILLS, false, false);
	CHECK_EQUAL(defence(enemy, swordsman) - 25, defence(enemy, gaul));
	// The other way round: the Gaul defends
	CHECK_EQUAL(defence(swordsman, enemy), defence(gaul, enemy));
	enemy->setDamage(30, NO_PLAYER);
	CHECK_EQUAL(defence(swordsman, enemy) + 10, defence(gaul, enemy));
}

TEST(holkans_attack_mounted_units_first)
{
	for (const char* attacker : {"SPEARMAN", "MAYA_HOLKAN"})
	{
		start("CIVILIZATION_MAYA");
		CvUnit *unit = create(0, attacker, 9, 9), *strong = create(1, "PIKEMAN", 10, 9), *horses = create(1, "CHARIOT", 10, 9);
		horses->setDamage(50, NO_PLAYER);
		const CvUnit* defender = plotAt(10, 9)->getBestDefender(NO_PLAYER, (PlayerTypes)0, unit, true);
		CHECK(defender == (std::string(attacker) == "MAYA_HOLKAN" ? horses : strong));
	}
}

TEST(quechuas_are_free_for_old_warriors)
{
	start("CIVILIZATION_INCA");
	const CvUnit* warrior = create(0, "WARRIOR", 3, 3);
	CHECK_EQUAL(0, warrior->upgradePrice(type<UnitTypes>("UNIT_INCAN_QUECHUA")));
	CHECK(warrior->upgradePrice(type<UnitTypes>("UNIT_AXEMAN")) > 0);
}

TEST(only_india_has_as_many_elephants_as_it_wants)
{
	const UnitClassTypes elephants = type<UnitClassTypes>("UNITCLASS_WAR_ELEPHANT");
	for (const char* civilization : {"CIVILIZATION_CHINA", "CIVILIZATION_INDIA"})
	{
		start(civilization, "ERA_CLASSICAL");
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			if (GC.getTechInfo((TechTypes)i).getEra() <= ERA_CLASSICAL)
				team(0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
		const UnitTypes unit = (UnitTypes)GC.getCivilizationInfo(player(0).getCivilizationType()).getCivilizationUnits(elephants);
		const int limit = GC.getUnitClassInfo(elephants).getMaxPlayerInstances();
		CHECK(limit > 0);
		for (int i = 0; i < limit; i++)
		{
			CHECK(player(0).canTrain(unit));
			player(0).initUnit(unit, 3, 3);
		}
		CHECK_EQUAL(std::string(civilization) == "CIVILIZATION_INDIA", player(0).canTrain(unit));
	}
}

TEST(war_chariots_attack_twice_in_one_turn)
{
	for (const char* name : {"CHARIOT", "EGYPT_WARCHARIOT"})
	{
		start("CIVILIZATION_EGYPT");
		CvUnit* unit = create(0, name, 9, 9);
		create(1, "WORKER", 9, 10);
		CvUnit* enemy = create(1, "WARRIOR", 10, 9);
		unit->setMadeAttack(true);
		CHECK_EQUAL(std::string(name) != "CHARIOT", unit->canMoveInto(enemy->plot(), true));
	}
}

// How many units on the plot get hurt by an attack on it, besides the defender
static int hurtNeighbours(const char* civilization, const char* attacker, const char* victims, int& worst)
{
	start(civilization);
	std::vector<IDInfo> units;
	for (int i = 0; i < 9; i++)
		units.push_back(create(1, victims, 10, 9)->getIDInfo());
	CvUnit* unit = create(0, attacker, 9, 9);
	unit->setBaseCombatStr(200);
	// Archers never kill, so the defender is hurt too, but not as a neighbour.
	const IDInfo defender = plotAt(10, 9)->getBestDefender(NO_PLAYER, (PlayerTypes)0, unit, true)->getIDInfo();
	attack(unit, 10, 9);
	int hurt = 0;
	worst = 0;
	for (const IDInfo& id : units)
		if (const CvUnit* other = ::getUnit(id))
			if (!(id == defender) && !other->isDead() && other->getDamage() > 0)
			{
				hurt++;
				worst = std::max(worst, other->getDamage());
			}
	return hurt;
}

TEST(immortals_and_cho_ko_nus_hurt_several_units)
{
	int worst;
	CHECK_EQUAL(0, hurtNeighbours("CIVILIZATION_PERSIA", "CHARIOT", "AXEMAN", worst));
	CHECK_EQUAL(3, hurtNeighbours("CIVILIZATION_PERSIA", "PERSIA_IMMORTAL", "AXEMAN", worst));
	CHECK(worst <= 15);
	CHECK_EQUAL(4, hurtNeighbours("CIVILIZATION_CHINA", "CHINA_CHOKONU", "AXEMAN", worst));
	// Praetorians don't mind the arrows, but everything else.
	CHECK_EQUAL(0, hurtNeighbours("CIVILIZATION_CHINA", "CHINA_CHOKONU", "ROME_PRAETORIAN", worst));
	CHECK_EQUAL(2, hurtNeighbours("CIVILIZATION_CHINA", "WAR_ELEPHANT", "ROME_PRAETORIAN", worst));
}

TEST(praetorians_build_roads_but_no_mines)
{
	start("CIVILIZATION_ROME");
	learn("THE_WHEEL");
	learn("MINING");
	plotAt(4, 3)->setPlotType(PLOT_HILLS, false, false);
	const CvUnit *praetorian = create(0, "ROME_PRAETORIAN", 4, 3), *swordsman = create(0, "SWORDSMAN", 4, 3), *worker = create(0, "WORKER", 4, 3);
	const BuildTypes road = type<BuildTypes>("BUILD_ROAD");
	CHECK(praetorian->canBuild(plotAt(4, 3), road));
	CHECK(!swordsman->canBuild(plotAt(4, 3), road));
	CHECK(worker->canBuild(plotAt(4, 3), type<BuildTypes>("BUILD_MINE")));
	CHECK(!praetorian->canBuild(plotAt(4, 3), type<BuildTypes>("BUILD_MINE")));
	CHECK_EQUAL(worker->workRate(true, road), praetorian->workRate(true, road));
}

TEST(conquistadors_capture_slaves_only_from_barbarians)
{
	for (const bool slavery : {false, true})
		for (const char* name : {"CUIRASSIER", "SPANISH_CONQUISTADOR"})
			for (const int owner : {(int)BARBARIAN_PLAYER, 1})
			{
				start("CIVILIZATION_SPAIN");
				const CivicTypes civic = type<CivicTypes>(slavery ? "CIVIC_SLAVERY" : "CIVIC_CASTE_SYSTEM");
				player(0).setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
				CHECK_EQUAL(slavery, player(0).hasSlavery());
				CvUnit* enemy = create(owner, "WARRIOR", 10, 9);
				const int id = enemy->getID();
				CvUnit* unit = create(0, name, 9, 9);
				unit->setBaseCombatStr(200);
				const int before = player(0).getNumSlaveUnits();
				attack(unit, 10, 9);
				CHECK(!unit->isDead());
				if ((enemy = player(owner).getUnit(id)) != NULL)
					CHECK(enemy->doDelayedDeath());
				const bool expected = slavery && std::string(name) != "CUIRASSIER" && owner == BARBARIAN_PLAYER;
				CHECK_EQUAL(expected ? 1 : 0, player(0).getNumSlaveUnits() - before);
			}
}

TEST(east_indiamen_and_carracks_cost_no_upkeep)
{
	start("CIVILIZATION_PORTUGAL");
	for (int i = 0; i < 30; i++)
		create(0, "AXEMAN", 3, 3);
	const int costs = player(0).calculateUnitCost();
	CHECK(costs > 0);
	for (int i = 0; i < 10; i++)
	{
		create(0, "PORTUGAL_CARRACK", 3, 3);
		create(0, "NETHERLANDS_OOSTINDIEVAARDER", 3, 3);
	}
	CHECK_EQUAL(costs, player(0).calculateUnitCost());
	for (int i = 0; i < 10; i++)
		create(0, "GALLEON", 3, 3);
	CHECK(player(0).calculateUnitCost() > costs);
}

TEST(redcoats_samurai_and_others_beat_the_right_enemies)
{
	// The Axeman already has 25% against archers.
	const struct { const char *usual, *unique, *enemy; int bonus; } duels[] = {
		{"AXEMAN", "SUMERIAN_VULTURE", "ARCHER", 45 - 25}, {"MACEMAN", "JAPAN_SAMURAI", "PIKEMAN", 10}, {"SPEARMAN", "GREEK_PHALANX", "AXEMAN", 30},
		{"PIKEMAN", "HOLY_ROMAN_LANDSKNECHT", "MACEMAN", 25}, {"KNIGHT", "ARABIA_CAMELARCHER", "KNIGHT", 10}, {"RIFLEMAN", "ENGLISH_REDCOAT", "MUSKETMAN", 15}};
	for (const auto &duel : duels)
	{
		start("CIVILIZATION_CHINA");
		const CvUnit *enemy = create(1, duel.enemy, 10, 9), *usual = create(0, duel.usual, 9, 9), *unique = create(0, duel.unique, 9, 9);
		const int gain = defence(enemy, usual) - defence(enemy, unique);
		if (gain != duel.bonus)
			failTest(__FILE__, __LINE__, std::string(duel.unique) + " against " + duel.enemy + ": " + std::to_string(gain) + "% instead of " + std::to_string(duel.bonus) + "%");
	}
}
