#include "Testing.h"

// What the unique powers of civilizations do in special moments: a conquest, a victory, a revolution.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

// The two civilizations are at war. Each has a capital, and the second one a further city at (10, 14).
static void startWar(const char* ours, const char* theirs, const char* era)
{
	TestEngine::newGame({ours, theirs, "CIVILIZATION_MAYA"}, era);
	player(0).found(5, 5);
	player(1).found(14, 5);
	player(2).found(17, 17);
	player(1).found(10, 14);
	GC.getMap().plot(10, 14)->getPlotCity()->setPopulation(6); // Very small cities are destroyed when they are conquered.
	for (int i = 0; i < 3; i++)
	{
		CHECK(player(i).getCapitalCity() != NULL);
		player(i).setCurrentEra(type<EraTypes>(era));
		player(i).setGold(0);
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	}
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CHECK(team(0).isAtWar((TeamTypes)1));
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, true);
}

static void learnAncientTechs()
{
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getEra() == ERA_ANCIENT)
			team(0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
}

static CvCity* secondCity() { return GC.getMap().plot(10, 14)->getPlotCity(); }

static int count(int owner, const char* unitClass)
{
	int count = 0, loop;
	for (CvUnit* unit = player(owner).firstUnit(&loop); unit; unit = player(owner).nextUnit(&loop))
		if (!unit->isDelayedDeath() && unit->getUnitClassType() == type<UnitClassTypes>(unitClass))
			count++;
	return count;
}

static void adoptReligion(int owner, ReligionTypes religion)
{
	player(owner).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	player(owner).getCapitalCity()->setHasReligion(religion, true, false, false);
	player(owner).setLastStateReligion(religion);
	CHECK_EQUAL(religion, player(owner).getStateReligion());
}

static CvUnit* create(int owner, const char* unit, int x, int y) { return player(owner).initUnit(type<UnitTypes>(unit), x, y); }

static int enemiesOn(const CvPlot* plot, const CvUnit* unit)
{
	int enemies = 0;
	for (int i = 0; i < plot->getNumUnits(); i++)
		if (plot->getUnitByIndex(i)->getOwner() != unit->getOwner() && !plot->getUnitByIndex(i)->isDead())
			enemies++;
	return enemies;
}

// The unit next to the plot kills the best defender there.
static void defeat(CvUnit* attacker, int x, int y)
{
	CvPlot* plot = GC.getMap().plot(x, y);
	const int defenders = enemiesOn(plot, attacker);
	attacker->attack(plot, true);
	for (int i = 0; i < 20 && attacker->isCombat(); i++)
		attacker->updateCombat(true);
	CHECK(!attacker->isDead());
	CHECK_EQUAL(defenders - 1, enemiesOn(plot, attacker));
}

TEST(mongols_cause_revolts_by_killing_defenders)
{
	for (int population : {14, 15})
	{
		startWar("CIVILIZATION_MONGOL", "CIVILIZATION_FRANCE", "ERA_MEDIEVAL");
		secondCity()->setPopulation(population);
		secondCity()->setOccupationTimer(0);
		create(1, "UNIT_WARRIOR", 10, 14);
		create(1, "UNIT_WARRIOR", 10, 14);
		defeat(create(0, "UNIT_MODERN_ARMOR", 11, 14), 10, 14);
		CHECK_EQUAL(population <= 14 ? 1 : 0, secondCity()->getOccupationTimer());
	}
}

TEST(mongols_get_espionage_points_from_conquests)
{
	startWar("CIVILIZATION_MONGOL", "CIVILIZATION_FRANCE", "ERA_MEDIEVAL");
	secondCity()->setPopulation(8);
	const int before = team(0).getEspionagePointsAgainstTeam((TeamTypes)1), ever = team(0).getEspionagePointsEver();
	player(0).acquireCity(secondCity(), true, false, true);
	CHECK_EQUAL(before + 25 * secondCity()->getPopulation(), team(0).getEspionagePointsAgainstTeam((TeamTypes)1));
	CHECK_EQUAL(ever + 25 * secondCity()->getPopulation(), team(0).getEspionagePointsEver());

	// Not from a trade
	player(1).found(14, 14);
	player(0).acquireCity(GC.getMap().plot(14, 14)->getPlotCity(), false, true, true);
	CHECK_EQUAL(ever + 25 * secondCity()->getPopulation(), team(0).getEspionagePointsEver());
}

static CvPlot* foreignTown(int x, int y)
{
	CvPlot* plot = GC.getMap().plot(x, y);
	plot->setOwner((PlayerTypes)1, false, false);
	plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_TOWN"));
	CHECK_EQUAL(1, (int)plot->getOwner());
	CHECK(!player(1).isNoPillage());
	return plot;
}

TEST(mongols_heal_by_pillaging)
{
	for (const char* civilization : {"CIVILIZATION_MONGOL", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_PERSIA", "ERA_ANCIENT");
		CvPlot* town = foreignTown(11, 14);
		CvUnit* unit = create(0, "UNIT_WARRIOR", 11, 14);
		unit->setDamage(50, NO_PLAYER);
		CHECK(unit->pillage());
		CHECK(town->getImprovementType() != type<ImprovementTypes>("IMPROVEMENT_TOWN"));
		CHECK_EQUAL(player(0).getPillageHeal() > 0 ? 20 : 50, unit->getDamage());

		// Forts have no gold, and the random amount can be 0 elsewhere.
		foreignTown(11, 14)->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FORT"));
		unit = create(0, "UNIT_WARRIOR", 11, 14);
		unit->setDamage(50, NO_PLAYER);
		const int gold = player(0).getGold();
		CHECK(unit->pillage());
		CHECK_EQUAL(gold, player(0).getGold());
		CHECK_EQUAL(player(0).getPillageHeal() > 0 ? 20 : 50, unit->getDamage());
	}
}

TEST(celts_pillage_without_losing_moves_and_loot_more)
{
	int loot[2], i = 0;
	for (const char* civilization : {"CIVILIZATION_CELT", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_PERSIA", "ERA_ANCIENT");
		foreignTown(11, 14);
		CvUnit* warrior = create(0, "UNIT_WARRIOR", 11, 14);
		CHECK(warrior->pillage());
		CHECK_EQUAL(i == 0, warrior->canMove());
		foreignTown(11, 14);
		CvUnit* archer = create(0, "UNIT_ARCHER", 11, 14);
		CHECK(archer->pillage());
		CHECK(!archer->canMove());
		loot[i++] = 100 + player(0).getLootCityModifier();
	}
	CHECK_EQUAL(2 * loot[1], loot[0]);
}

TEST(english_pirates_get_gold_for_every_victory)
{
	for (const char* civilization : {"CIVILIZATION_ENGLAND", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_FRANCE", "ERA_RENAISSANCE");
		const int x = 9, y = 0; // the water is along this edge of the map
		CvUnit* pirate = create(0, "UNIT_PRIVATEER", x, y);
		pirate->setBaseCombatStr(1000);
		create(1, "UNIT_GALLEY", x + 1, y);
		player(0).setGold(0);
		defeat(pirate, x + 1, y);
		const int cost = player(0).getProductionNeeded(type<UnitTypes>("UNIT_GALLEY"));
		CHECK(cost > 0);
		if (player(0).isPirateGold())
			CHECK(player(0).getGold() > 0);
		else
			CHECK_EQUAL(0, player(0).getGold());

		// Also when the pirate is attacked
		pirate->setDamage(0, NO_PLAYER);
		player(0).setGold(0);
		CvUnit* galley = create(1, "UNIT_GALLEY", x + 1, y);
		if (pirate->getX() == galley->getX() && pirate->getY() == galley->getY())
			continue;
		galley->attack(pirate->plot(), true);
		for (int i = 0; i < 20 && galley->isCombat(); i++)
			galley->updateCombat(true);
		CHECK_EQUAL(player(0).isPirateGold(), player(0).getGold() > 0);
	}
}

TEST(rome_gets_units_when_an_enemy_capitulates)
{
	for (const char* civilization : {"CIVILIZATION_ROME", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_FRANCE", "ERA_CLASSICAL");
		const int units = player(0).getNumUnits(), cities = player(1).getNumCities();
		CHECK_EQUAL(2, cities);
		team(1).setVassal((TeamTypes)0, true, true);
		CHECK_EQUAL(units + (player(0).getFreeUnitsOnConquest() > 0 ? 3 * cities : 0), player(0).getNumUnits());
	}
}

TEST(arabia_spreads_its_religion_by_conquest)
{
	startWar("CIVILIZATION_ARABIA", "CIVILIZATION_FRANCE", "ERA_ANCIENT");
	learnAncientTechs();
	const ReligionTypes islam = type<ReligionTypes>("RELIGION_ISLAM");
	team(0).setHasTech(type<TechTypes>("TECH_DIVINE_RIGHT"), true, (PlayerTypes)0, false, false);
	CHECK(!player(0).isHasFaithConquest()); // not without a state religion
	adoptReligion(0, islam);
	CHECK(player(0).isHasFaithConquest());
	player(0).acquireCity(secondCity(), true, false, true);
	CHECK(secondCity()->isHasReligion(islam));
	CHECK(secondCity()->getNumBuilding(type<BuildingTypes>("BUILDING_ISLAMIC_TEMPLE")) > 0);
}

// Without a state religion, there is nothing to spread.
TEST(arabia_conquers_without_a_state_religion)
{
	startWar("CIVILIZATION_ARABIA", "CIVILIZATION_FRANCE", "ERA_ANCIENT");
	team(0).setHasTech(type<TechTypes>("TECH_DIVINE_RIGHT"), true, (PlayerTypes)0, false, false);
	CHECK_EQUAL(NO_RELIGION, player(0).getStateReligion());
	player(0).acquireCity(secondCity(), true, false, true);
	CHECK_EQUAL(0, secondCity()->getReligionCount());
}

TEST(german_generals_start_golden_ages)
{
	startWar("CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "ERA_INDUSTRIAL");
	CvUnit* general = create(0, "UNIT_GREAT_GENERAL", 5, 5);
	const int required = player(0).unitsRequiredForGoldenAge();
	CHECK(general->canGoldenAge(general->plot()));
	CHECK(general->goldenAge());
	CHECK_EQUAL(GC.getGame().goldenAgeLength() * 75 / 100, player(0).getGoldenAgeTurns());
	CHECK_EQUAL(required, player(0).unitsRequiredForGoldenAge());
	CHECK(!create(1, "UNIT_GREAT_GENERAL", 14, 5)->canGoldenAge(GC.getMap().plot(14, 5)));
}

TEST(germany_gets_great_people_for_late_techs_even_as_the_second)
{
	startWar("CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "ERA_MEDIEVAL");
	int checked = 0;
	for (int i = 0; i < GC.getNumTechInfos(); i++)
	{
		const TechTypes tech = (TechTypes)i;
		const CvTechInfo& info = GC.getTechInfo(tech);
		if (info.getFirstFreeUnitClass() == NO_UNITCLASS || info.getEra() < ERA_RENAISSANCE)
			continue;
		const char* unitClass = GC.getUnitClassInfo((UnitClassTypes)info.getFirstFreeUnitClass()).getType();
		const int before[] = {count(0, unitClass), count(1, unitClass), count(2, unitClass)};
		team(2).setHasTech(tech, true, (PlayerTypes)2, true, false);
		team(0).setHasTech(tech, true, (PlayerTypes)0, true, false);
		team(1).setHasTech(tech, true, (PlayerTypes)1, true, false);
		CHECK_EQUAL(before[2] + 1, count(2, unitClass));
		CHECK_EQUAL(before[0] + 1, count(0, unitClass));
		CHECK_EQUAL(before[1], count(1, unitClass));
		checked++;
	}
	CHECK(checked > 0);
}

TEST(persia_uses_the_same_great_people_for_golden_ages)
{
	for (const char* civilization : {"CIVILIZATION_PERSIA", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_FRANCE", "ERA_ANCIENT");
		player(0).changeNumUnitGoldenAges(1); // so that the next one needs two great people
		CHECK_EQUAL(2, player(0).unitsRequiredForGoldenAge());
		CvUnit* artist = create(0, "UNIT_ARTIST", 5, 5);
		create(0, "UNIT_ARTIST", 5, 5);
		create(0, "UNIT_ARTIST", 5, 5);
		const bool persia = player(0).isCanGoldenAgeWithSamePeople();
		CHECK_EQUAL(persia, artist->canGoldenAge(artist->plot()));
		CHECK_EQUAL(persia, artist->goldenAge());
		CHECK_EQUAL(persia ? 1 : 3, count(0, "UNITCLASS_ARTIST"));
		if (!persia)
			continue;
		CHECK_EQUAL(2 * GC.getGame().goldenAgeLength(), player(0).getGoldenAgeTurns());
		CHECK_EQUAL(GC.getUnitInfo(type<UnitTypes>("UNIT_WARRIOR")).getMoves() + 1, create(0, "UNIT_WARRIOR", 5, 5)->baseMoves());
	}
}

TEST(the_french_revolution_brings_a_general_and_a_golden_age_once)
{
	for (bool anarchy : {false, true})
	{
		startWar("CIVILIZATION_FRANCE", "CIVILIZATION_CHINA", "ERA_INDUSTRIAL");
		if (anarchy)
			player(0).changeAnarchyTurns(1);
		const TechTypes tech = (TechTypes)GC.getIdeologyInfo(IDEOLOGY_LIBERALISM).getTechPrereq();
		team(0).setHasTech(tech, true, (PlayerTypes)0, false, false);
		const int before = count(0, "UNITCLASS_GREAT_GENERAL");
		player(0).changeIdeologyInfluence(IDEOLOGY_LIBERALISM, 100);
		player(0).updateIdeology();
		player(0).checkFrenchRevolution();
		CHECK_EQUAL(IDEOLOGY_LIBERALISM, player(0).getIdeology());
		if (anarchy)
		{
			CHECK_EQUAL(before, count(0, "UNITCLASS_GREAT_GENERAL"));
			player(0).changeAnarchyTurns(-1);
			player(0).checkFrenchRevolution(); // at the start of the next turn
		}
		CHECK_EQUAL(before + 1, count(0, "UNITCLASS_GREAT_GENERAL"));
		CHECK_EQUAL(player(0).getGoldenAgeLength() + 1, player(0).getGoldenAgeTurns());
		CHECK(!player(0).isFrenchRevolution());
	}
}

TEST(spreading_the_religion_to_a_spanish_colony_brings_a_conquistador)
{
	startWar("CIVILIZATION_SPAIN", "CIVILIZATION_FRANCE", "ERA_RENAISSANCE");
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	const UnitTypes conquistador = (UnitTypes)GC.getCivilizationInfo(player(0).getCivilizationType()).getCivilizationUnits(type<UnitClassTypes>("UNITCLASS_CUIRASSIER"));
	adoptReligion(0, religion);
	CvCity* colony = player(0).getCapitalCity(); // this map has only one continent
	const int before = count(0, "UNITCLASS_CUIRASSIER");
	CHECK(!colony->isColony());
	player(0).found(5, 10);
	CvCity* city = GC.getMap().plot(5, 10)->getPlotCity();
	team(0).setHasTech((TechTypes)GC.getUnitInfo(conquistador).getPrereqAndTech(), true, (PlayerTypes)0, false, false);
	for (int i = 0; i < 50 && !city->isHasReligion(religion); i++)
		create(0, "UNIT_CHRISTIAN_MISSIONARY", 5, 10)->spread(religion);
	CHECK(city->isHasReligion(religion));
	CHECK_EQUAL(before, count(0, "UNITCLASS_CUIRASSIER")); // on the home continent
}

TEST(egypt_gets_slaves_for_sacrificed_population)
{
	startWar("CIVILIZATION_EGYPT", "CIVILIZATION_FRANCE", "ERA_ANCIENT");
	learnAncientTechs();
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_LABOR"), type<CivicTypes>("CIVIC_SLAVERY"));
	CvCity* city = player(0).getCapitalCity();
	city->setPopulation(12);
	city->pushOrder(ORDER_CONSTRUCT, type<BuildingTypes>("BUILDING_BARRACKS"), -1, false, false, false);
	const HurryTypes hurry = type<HurryTypes>("HURRY_POPULATION_BUILDINGS");
	const int cost = city->hurryPopulation(hurry), points = player(0).getSlavePoints(), threshold = player(0).getNewSlaveThreshold();
	CHECK(cost > 0 && city->canHurry(hurry));
	city->hurry(hurry);
	CHECK_EQUAL(12 - cost, city->getPopulation());
	CHECK_EQUAL(points + 3 * cost, player(0).getSlavePoints() + (count(0, "UNITCLASS_SLAVE") ? threshold : 0));
}

TEST(aztecs_sacrifice_slaves_at_the_altar)
{
	startWar("CIVILIZATION_AZTEC", "CIVILIZATION_FRANCE", "ERA_ANCIENT");
	CvCity* city = player(0).getCapitalCity();
	CvUnit* slave = create(0, "UNIT_AZTEC_CAPTIVE", 5, 5);
	CHECK(!slave->canSacrifice(slave->plot()));
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_AZTEC_SACRIFICIAL_ALTAR"), 1);
	CHECK(slave->canSacrifice(slave->plot()));
	const int culture = city->getCultureTimes100((PlayerTypes)0), expected = 100 * slave->getGreatWorkCulture(slave->plot());
	city->setOccupationTimer(3);
	CHECK(slave->sacrifice());
	CHECK(!city->isOccupation());
	CHECK_EQUAL(culture + expected, city->getCultureTimes100((PlayerTypes)0));
	CHECK_EQUAL(50, player(0).getGold());
	CHECK(city->getHappinessTimer() > 0);
	CHECK_EQUAL(0, count(0, "UNITCLASS_SLAVE"));
}

TEST(japan_catches_up_in_research)
{
	int modifiers[2][2], i = 0;
	for (const char* civilization : {"CIVILIZATION_JAPAN", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_FRANCE", "ERA_INDUSTRIAL");
		const TechTypes tech = type<TechTypes>("TECH_COMPUTERS");
		modifiers[i][0] = player(0).calculateResearchModifier(tech);
		team(1).setHasTech(tech, true, (PlayerTypes)1, false, false);
		modifiers[i++][1] = player(0).calculateResearchModifier(tech);
	}
	CHECK_EQUAL(modifiers[0][0], modifiers[1][0]);
	CHECK_EQUAL(modifiers[0][1], modifiers[1][1] * 140 / 100);
}

// Culture also comes through trade routes: then it spreads from a city of someone else.
TEST(japan_only_resists_the_culture_of_others)
{
	int gained[2][2][2]; // Japan or China, whose city, whose culture
	for (int i = 0; i < 2; i++)
		for (int owner = 0; owner < 2; owner++)
			for (int culture = 0; culture < 2; culture++)
			{
				startWar(i ? "CIVILIZATION_CHINA" : "CIVILIZATION_JAPAN", "CIVILIZATION_FRANCE", "ERA_INDUSTRIAL");
				CvCity* city = player(owner).getCapitalCity();
				CvPlot* plot = GC.getMap().plot(city->getX(), city->getY() + 1);
				plot->setOwner((PlayerTypes)0, false, false);
				const int before = plot->getCulture((PlayerTypes)culture);
				city->doPlotCultureTimes100(false, (PlayerTypes)culture, 100000, false);
				gained[i][owner][culture] = plot->getCulture((PlayerTypes)culture) - before;
				CHECK(gained[i][owner][culture] > 0);
			}
	for (int owner = 0; owner < 2; owner++)
	{
		CHECK_EQUAL(gained[1][owner][0], gained[0][owner][0]);
		CHECK_EQUAL(gained[1][owner][1] * 25 / 100, gained[0][owner][1]);
	}
}

TEST(great_works_in_korea_bring_gold_with_music)
{
	startWar("CIVILIZATION_KOREA", "CIVILIZATION_FRANCE", "ERA_INDUSTRIAL");
	learnAncientTechs(); // One resource supplies more people with every tech.
	player(0).updateBonusRatio(true);
	CvUnit* artist = create(0, "UNIT_ARTIST", 5, 5);
	CHECK_EQUAL(0, artist->getGreatWorkGold(artist->plot()));
	player(0).getCapitalCity()->changeFreeBonus(type<BonusTypes>("BONUS_MUSIC"), 5);
	const int gold = artist->getGreatWorkGold(artist->plot());
	CHECK(gold > 0);
	CHECK(artist->greatWork());
	CHECK_EQUAL(gold, player(0).getGold());
}

TEST(indian_missionaries_do_not_drive_out_religions)
{
	startWar("CIVILIZATION_INDIA", "CIVILIZATION_FRANCE", "ERA_MEDIEVAL");
	CvCity* city = player(0).getCapitalCity();
	int expected = 0;
	for (int i = 0; i < GC.getNumReligionInfos(); i++)
	{
		const ReligionTypes religion = (ReligionTypes)i;
		for (int j = 0; j < 200 && !city->isHasReligion(religion); j++)
			for (int unit = 0; unit < GC.getNumUnitInfos(); unit++)
				if (GC.getUnitInfo((UnitTypes)unit).getReligionSpreads(religion) > 0)
				{
					CvUnit* missionary = player(0).initUnit((UnitTypes)unit, 5, 5);
					missionary->spread(religion);
					if (!missionary->isDelayedDeath())
						missionary->kill(false);
					break;
				}
		CHECK(city->isHasReligion(religion));
		CHECK_EQUAL(++expected, city->getReligionCount());
	}
}

// Pirates of the Vikings pillage land from the sea, without a war.
static CvUnit* startRaid(const char* ours)
{
	TestEngine::newGame({ours, "CIVILIZATION_PERSIA"}, "ERA_ANCIENT");
	player(0).found(5, 10);
	player(1).found(10, 2);
	player(0).setGold(0);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, true);
	return create(0, "UNIT_PIRATE", 10, 0);
}

TEST(vikings_raid_the_coast)
{
	CvUnit* ship = startRaid("CIVILIZATION_VIKING");
	CvPlot* town = foreignTown(11, 1);
	CHECK(town->getOwner() == 1);
	CHECK(!team(0).isAtWar((TeamTypes)1));
	CHECK(!ship->coastalRaid(11, 3)); // too far away
	CHECK(!ship->coastalRaid(9, 1)); // nothing to pillage
	int gold = 0;
	player(0).setTurnActive(true);
	for (int i = 0; i < 10; i++)
	{
		foreignTown(11, 1);
		CHECK(ship->canCoastalRaidAt(ship->plot(), 11, 1));
		ship->getGroup()->pushMission(MISSION_COASTAL_RAID, 11, 1);
		CHECK(town->getImprovementType() == (ImprovementTypes)GC.getImprovementInfo(type<ImprovementTypes>("IMPROVEMENT_TOWN")).getImprovementPillage());
		CHECK(player(0).getGold() >= gold);
		gold = player(0).getGold();
		CHECK_EQUAL(GC.getMOVE_DENOMINATOR(), ship->getMoves());
		CHECK(!ship->coastalRaid(11, 1)); // It counts as an attack.
		ship->getGroup()->setMissionTimer(0); // The animation is over.
		ship->getGroup()->clearMissionQueue();
		ship->setMadeAttack(false);
		ship->setMoves(0);
	}
	CHECK(gold > 0);
	CHECK(!team(0).isAtWar((TeamTypes)1));

	town->setImprovementType(NO_IMPROVEMENT);
	town->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	CHECK(ship->coastalRaid(11, 1));
	CHECK(!town->isRoute());
}

TEST(vikings_do_not_raid_their_own_team)
{
	CvUnit* ship = startRaid("CIVILIZATION_VIKING");
	CvPlot* town = foreignTown(11, 1);
	CHECK(ship->canCoastalRaidAt(ship->plot(), 11, 1));
	town->setOwner((PlayerTypes)0, false, false);
	CHECK(!ship->canCoastalRaidAt(ship->plot(), 11, 1));
	town->setOwner((PlayerTypes)1, false, false);
	team(0).addTeam((TeamTypes)1);
	CHECK(player(0).getTeam() == player(1).getTeam());
	CHECK(!ship->canCoastalRaidAt(ship->plot(), 11, 1));
}

TEST(others_do_not_raid_the_coast)
{
	CvUnit* ship = startRaid("CIVILIZATION_CHINA");
	foreignTown(11, 1);
	CHECK(!ship->canCoastalRaidAt(ship->plot(), 11, 1));
}

TEST(ottomans_draft_conquered_people)
{
	for (const char* civilization : {"CIVILIZATION_OTTOMAN", "CIVILIZATION_CHINA"})
		for (const bool gunpowder : {false, true})
		{
			const bool power = gunpowder && std::string(civilization) == "CIVILIZATION_OTTOMAN";
			startWar(civilization, "CIVILIZATION_FRANCE", "ERA_MEDIEVAL");
			learnAncientTechs();
			if (gunpowder)
				team(0).setHasTech(type<TechTypes>("TECH_GUNPOWDER"), true, (PlayerTypes)0, false, false);
			secondCity()->plot()->setCulture((PlayerTypes)1, 10000, false, false);
			player(0).acquireCity(secondCity(), true, false, true);
			CvCity* city = secondCity();
			CHECK_EQUAL(0, (int)city->getOwner());
			CHECK_EQUAL(power, city->getOccupationTimer() == 0);
			city->setOccupationTimer(0);
			CHECK_EQUAL(0, player(0).getMaxConscript());
			CHECK_EQUAL(power, city->canConscript());
			CHECK(!player(0).getCapitalCity()->canConscript());
			if (!power)
				continue;
			city->setNumRealBuilding(type<BuildingTypes>("BUILDING_BARRACKS"), 1);
			const int population = city->getPopulation(), units = player(0).getNumUnits(), experience = city->getProductionExperience(city->getConscriptUnit());
			CHECK(experience > 0);
			city->conscript();
			CHECK_EQUAL(units + 1, player(0).getNumUnits());
			CHECK(city->getPopulation() < population);
			CHECK_EQUAL(0, city->getConscriptAngerTimer());
			int loop;
			CvUnit* unit = player(0).firstUnit(&loop);
			while (unit && !unit->at(city->getX(), city->getY()))
				unit = player(0).nextUnit(&loop);
			CHECK(unit != NULL);
			CHECK_EQUAL(experience, unit->getExperience());
			CHECK(!city->canConscript()); // only once per turn
		}
}

TEST(malians_find_gold_in_the_desert)
{
	const BonusTypes gold = type<BonusTypes>("BONUS_GOLD");
	const ImprovementTypes mine = type<ImprovementTypes>("IMPROVEMENT_MINE");
	for (const char* civilization : {"CIVILIZATION_MALI", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_FRANCE", "ERA_ANCIENT");
		CvPlot* plots[] = {GC.getMap().plot(5, 7), GC.getMap().plot(6, 7), GC.getMap().plot(3, 5), GC.getMap().plot(5, 3)};
		for (CvPlot* plot : plots)
		{
			plot->setBonusType(NO_BONUS);
			plot->setFeatureType(NO_FEATURE);
			plot->setTerrainType(type<TerrainTypes>("TERRAIN_DESERT"));
			plot->setPlotType(PLOT_HILLS);
			plot->setOwner((PlayerTypes)0, false, false);
		}
		plots[0]->setImprovementType(mine);
		CHECK_EQUAL(NO_BONUS, plots[0]->getBonusType()); // too early
		plots[0]->setImprovementType(NO_IMPROVEMENT);
		player(0).setCurrentEra(ERA_CLASSICAL);
		const BonusTypes found = std::string(civilization) == "CIVILIZATION_MALI" ? gold : NO_BONUS;
		plots[0]->setImprovementType(mine);
		CHECK_EQUAL(found, plots[0]->getBonusType());
		plots[1]->setImprovementType(mine);
		CHECK_EQUAL(NO_BONUS, plots[1]->getBonusType()); // next to the first gold
		plots[2]->setImprovementType(mine);
		CHECK_EQUAL(found, plots[2]->getBonusType());
		plots[3]->setTerrainType(type<TerrainTypes>("TERRAIN_PLAINS"));
		plots[3]->setImprovementType(mine);
		CHECK_EQUAL(NO_BONUS, plots[3]->getBonusType());
	}
}

TEST(portuguese_ships_and_merchants)
{
	int gold[2][3], i = 0;
	for (const char* civilization : {"CIVILIZATION_PORTUGAL", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_FRANCE", "ERA_ANCIENT");
		team(0).makePeace((TeamTypes)1, false);
		CvUnit* galley = create(0, "UNIT_GALLEY", 9, 0);
		CvPlot* water = GC.getMap().plot(10, 0);
		CHECK(water->getTerrainType() == type<TerrainTypes>("TERRAIN_COAST"));
		CHECK_EQUAL(GC.getMOVE_DENOMINATOR() * (i ? 100 : 75) / 100, water->movementCost(galley, galley->plot()));
		player(0).setCurrentEra(ERA_MEDIEVAL);
		CvUnit* merchant = create(0, "UNIT_MERCHANT", 10, 14);
		for (int instances = 0; instances < 3; instances++)
		{
			if (instances)
				GC.getMap().plot(10 + instances, 14)->setBonusType(type<BonusTypes>("BONUS_GEMS"));
			gold[i][instances] = merchant->getTradeGold(secondCity()->plot());
		}
		i++;
	}
	CHECK(gold[1][0] > 0);
	CHECK_EQUAL(gold[1][0], gold[0][0]);
	CHECK_EQUAL(gold[1][0], gold[1][2]);
	const int perResource = gold[0][1] - gold[0][0]; // 50% of the price before the bonus of up to 100% for a large and distant city
	CHECK(perResource >= gold[0][0] / 4 && perResource <= gold[0][0] / 2);
	CHECK(abs(gold[0][2] - gold[0][1] - perResource) <= 1);
}

TEST(carthage_keeps_the_legacy_of_its_first_government)
{
	const CivicOptionTypes government = type<CivicOptionTypes>("CIVICOPTION_GOVERNMENT");
	const SpecialistTypes merchant = type<SpecialistTypes>("SPECIALIST_MERCHANT"), priest = type<SpecialistTypes>("SPECIALIST_PRIEST");
	const char* names[] = {"CIVIC_DYNASTICISM", "CIVIC_CITY_STATES", "CIVIC_AUTOCRACY", "CIVIC_THEOCRACY", "CIVIC_REPUBLIC"};
	for (const char* civilization : {"CIVILIZATION_CARTHAGE", "CIVILIZATION_CHINA"})
		for (int first = 0; first < 5; first++)
		{
			startWar(civilization, "CIVILIZATION_FRANCE", "ERA_CLASSICAL");
			const bool carthage = std::string(civilization) == "CIVILIZATION_CARTHAGE";
			const CivicTypes start = player(0).getCivics(government);
			for (int round = 0; round < 2; round++) // The legacy doesn't add up.
			{
				int before[5], after[5];
				for (int when = 0; when < 2; when++)
				{
					int* values = when ? after : before;
					values[0] = player(0).getCapitalExtraYieldFromCityPercent(YIELD_FOOD);
					values[1] = player(0).specialistCommerce(merchant, COMMERCE_GOLD);
					values[2] = player(0).getMilitaryProductionModifier();
					values[3] = player(0).specialistYield(priest, YIELD_PRODUCTION);
					values[4] = player(0).getImprovementUpgradeRateModifier();
					if (when == 0)
					{
						player(0).setCivics(government, type<CivicTypes>(names[first]));
						player(0).setCivics(government, type<CivicTypes>(names[(first + 1) % 5]));
						player(0).setCivics(government, start);
					}
				}
				const int legacy[] = {40, 1, 25, 1, 50};
				for (int i = 0; i < 5; i++)
					CHECK_EQUAL(before[i] + (carthage && round == 0 && i == first ? legacy[i] : 0), after[i]);
			}
		}
}

// The first government counts from the start of the game. The starting government doesn't count.
TEST(carthage_keeps_the_legacy_of_a_government_from_the_ancient_era)
{
	const CivicOptionTypes government = type<CivicOptionTypes>("CIVICOPTION_GOVERNMENT");
	const CivicTypes dynasticism = type<CivicTypes>("CIVIC_DYNASTICISM"), cityStates = type<CivicTypes>("CIVIC_CITY_STATES");
	for (const bool oldSave : {false, true}) // In older saved games, the legacy only starts in the Classical Era.
	{
		startWar("CIVILIZATION_CARTHAGE", "CIVILIZATION_FRANCE", "ERA_ANCIENT");
		const CivicTypes start = player(0).getCivics(government);
		CHECK_EQUAL(NO_CIVIC, player(0).getLegacyCivic());
		player(0).setIsLegacyCivic(!oldSave);
		const int food = player(0).getCapitalExtraYieldFromCityPercent(YIELD_FOOD);
		player(0).setCivics(government, dynasticism);
		player(0).setCurrentEra(ERA_CLASSICAL);
		CHECK_EQUAL(dynasticism, player(0).getLegacyCivic());
		player(0).setCivics(government, start);
		CHECK_EQUAL(food + 40, player(0).getCapitalExtraYieldFromCityPercent(YIELD_FOOD));
		player(0).setCivics(government, cityStates);
		CHECK_EQUAL(dynasticism, player(0).getLegacyCivic());
	}
	startWar("CIVILIZATION_CARTHAGE", "CIVILIZATION_FRANCE", "ERA_ANCIENT");
	player(0).setCurrentEra(ERA_CLASSICAL);
	CHECK_EQUAL(NO_CIVIC, player(0).getLegacyCivic());
	player(0).setCivics(government, cityStates);
	CHECK_EQUAL(cityStates, player(0).getLegacyCivic());
}

TEST(aztecs_loot_twice_as_much)
{
	int loot[2] = {0, 0}, i = 0;
	for (const char* civilization : {"CIVILIZATION_AZTEC", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_PERSIA", "ERA_ANCIENT");
		for (int turn = 0; turn < 50; turn++)
		{
			foreignTown(11, 14);
			player(0).setGold(0);
			CHECK(create(0, "UNIT_WARRIOR", 11, 14)->pillage());
			loot[i] += player(0).getGold();
		}
		i++;
	}
	CHECK(loot[1] > 0);
	CHECK_EQUAL(2 * loot[1], loot[0]);
}

TEST(english_ships_and_korean_defenders_bring_generals)
{
	std::map<std::string, std::vector<int> > points;
	for (const char* civilization : {"CIVILIZATION_ENGLAND", "CIVILIZATION_KOREA", "CIVILIZATION_CHINA"})
	{
		startWar(civilization, "CIVILIZATION_FRANCE", "ERA_ANCIENT");
		CvUnit* units[] = {create(0, "UNIT_WARRIOR", 5, 5), create(0, "UNIT_GALLEY", 9, 0)};
		for (CvUnit* unit : units)
			for (const bool inBorders : {false, true})
			{
				player(0).setCombatExperience(0);
				unit->changeExperience(5, -1, true, inBorders, true);
				points[civilization].push_back(player(0).getCombatExperience());
			}
	}
	const std::vector<int> &england = points["CIVILIZATION_ENGLAND"], &korea = points["CIVILIZATION_KOREA"], &china = points["CIVILIZATION_CHINA"];
	const int ofEngland[] = {0, 0, 10, 10}, ofKorea[] = {0, 5, 0, 5};
	for (int i = 0; i < 4; i++)
	{
		CHECK_EQUAL(china[i] + ofEngland[i], england[i]);
		CHECK_EQUAL(china[i] + ofKorea[i], korea[i]);
	}
}
