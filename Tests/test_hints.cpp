#include "engine/WholeGame.h"

// The game shows hints while it loads. What they say has to be true.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

static void giveTech(int t, const char* tech) { team(t).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)t, false, false); }

static void setCivic(int p, const char* civic)
{
	const CivicTypes c = type<CivicTypes>(civic);
	player(p).setCivics((CivicOptionTypes)GC.getCivicInfo(c).getCivicOptionType(), c);
}

static CvUnit* unit(int p, const char* name, int x, int y) { return player(p).initUnit(type<UnitTypes>(name), x, y); }

// Two civilizations with a city each
static void start(const char* era = "ERA_ANCIENT", const char* civilization = "CIVILIZATION_FRANCE")
{
	TestEngine::newGame({civilization, "CIVILIZATION_ENGLAND"}, era);
	player(0).found(5, 5);
	player(1).found(14, 5);
	team(0).meet((TeamTypes)1, false);
}

// "If your unique unit requires Horses or Ivory you can be sure to have one near your starting position."
TEST(horses_and_ivory_are_near_civilizations_that_need_them)
{
	const BonusTypes wanted[] = {type<BonusTypes>("BONUS_HORSE"), type<BonusTypes>("BONUS_IVORY")};
	std::vector<const char*> playable;
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++)
		if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable())
			playable.push_back(GC.getCivilizationInfo((CivilizationTypes)i).getType());
	int checked = 0;
	for (size_t i = 0; i < playable.size(); i++)
		for (int place = 0; place < 3; place++)
		{
			TestEngine::newGame({playable[i], "CIVILIZATION_FRANCE"}, "ERA_ANCIENT", 24, (int)i * 3 + place);
			// in the middle, at the coast and in the corner of the map
			const int x = place == 0 ? 8 : place == 1 ? 5 : 0, y = place == 0 ? 8 : place == 1 ? 1 : 23;
			player(0).setStartingPlot(at(x, y), true);
			player(1).setStartingPlot(at(17, 12), true);
			GC.getGame().setInitialItems();
			const CvPlot* plot = player(0).getStartingPlot();
			for (const BonusTypes bonus : wanted)
			{
				bool needed = false;
				for (int j = 0; j < GC.getNumUnitClassInfos(); j++)
				{
					const UnitTypes ours = (UnitTypes)GC.getCivilizationInfo(player(0).getCivilizationType()).getCivilizationUnits(j);
					needed |= ours != NO_UNIT && ours != GC.getUnitClassInfo((UnitClassTypes)j).getDefaultUnitIndex() && GC.getUnitInfo(ours).getPrereqAndBonus() == bonus;
				}
				if (!needed)
					continue;
				checked++;
				bool found = false;
				for (int j = 0; j < NUM_CITY_PLOTS; j++)
				{
					const CvPlot* near = plotCity(plot->getX(), plot->getY(), j);
					found |= near && near->getBonusType() == bonus;
				}
				if (!found)
					failTest(__FILE__, __LINE__, std::string(playable[i]) + " has no " + GC.getBonusInfo(bonus).getType() + " near " + std::to_string(plot->getX()) + "/" + std::to_string(plot->getY()));
			}
		}
	CHECK(checked > 20);
}

// "Sea units can only move two tiles per turn within enemy territory."
TEST(ships_are_slow_in_enemy_territory)
{
	for (const char* civilization : {"CIVILIZATION_FRANCE", "CIVILIZATION_PORTUGAL"})
	{
		start("ERA_MODERN", civilization);
		team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		for (int x = 0; x < 20; x++)
			at(x, 0)->setOwner((PlayerTypes)1, false, false);
		for (const char* name : {"UNIT_GALLEY", "UNIT_FRIGATE", "UNIT_DESTROYER", "UNIT_SUBMARINE"})
		{
			CvUnit* ship = unit(0, name, 1, 0);
			int moved = 0;
			while (ship->canMove() && moved < 15)
			{
				ship->move(at(ship->getX() + 1, 0), false);
				moved++;
			}
			CHECK_EQUAL(2, moved);
			ship->kill(false);
		}
	}
}

// "Only when your rivals are pleased with you will they sign open border agreements."
TEST(only_pleased_rivals_sign_open_borders)
{
	start();
	int signs = 0;
	for (int leader = 0; leader < GC.getNumLeaderHeadInfos(); leader++)
	{
		player(1).setPersonalityType((LeaderHeadTypes)leader);
		for (int extra = -20; extra <= 20; extra++)
		{
			player(1).AI_setAttitudeExtra((PlayerTypes)0, extra);
			const bool pleased = team(1).AI_getAttitude((TeamTypes)0) >= ATTITUDE_PLEASED;
			if (team(1).AI_getWorstEnemy() == 0)
				continue;
			CHECK_EQUAL(pleased, team(1).AI_openBordersTrade((TeamTypes)0) == NO_DENIAL);
			signs += pleased;
		}
	}
	CHECK(signs > 0);
}

// "Technologies that found religions are cheaper if the religion is already founded."
TEST(techs_of_founded_religions_are_cheaper)
{
	for (int i = 0; i < GC.getNumReligionInfos(); i++)
	{
		start();
		GC.getGame().setOption(GAMEOPTION_NO_TECH_TRADING, true); // the default
		const TechTypes tech = (TechTypes)GC.getReligionInfo((ReligionTypes)i).getTechPrereq();
		const int turns = player(0).getResearchTurnsLeft(tech, true), rate = player(0).calculateResearchModifier(tech);
		team(1).setHasTech(tech, true, (PlayerTypes)1, true, false);
		CHECK(GC.getGame().isReligionFounded((ReligionTypes)i));
		CHECK(player(0).calculateResearchModifier(tech) > rate);
		CHECK(player(0).getResearchTurnsLeft(tech, true) < turns);
	}
}

// "State religion can be switched without anarchy, but you need to wait 4 turns (scaled by game speed) before you can switch again!"
TEST(the_state_religion_can_be_changed_every_4_turns)
{
	const struct { const char* speed; int turns; } speeds[] = {{"GAMESPEED_NORMAL", 4}, {"GAMESPEED_MARATHON", 8}, {"GAMESPEED_EPIC", 6}, {"GAMESPEED_QUICK", 3}, {"GAMESPEED_ONLINE", 2}};
	for (const auto& entry : speeds)
	{
		start();
		GC.getInitCore().setGameSpeed(type<GameSpeedTypes>(entry.speed));
		const CivicTypes civic = type<CivicTypes>("CIVIC_ORGANIZED_RELIGION");
		team(0).setHasTech((TechTypes)GC.getCivicInfo(civic).getTechPrereq(), true, (PlayerTypes)0, false, false);
		setCivic(0, "CIVIC_ORGANIZED_RELIGION");
		for (int i = 0; i < 2; i++)
		{
			GC.getGame().setHolyCity((ReligionTypes)i, player(i).getCapitalCity(), false);
			player(0).getCapitalCity()->setHasReligion((ReligionTypes)i, true, false, false);
		}
		CHECK(player(0).canConvert((ReligionTypes)0));
		player(0).convert((ReligionTypes)0);
		CHECK_EQUAL(0, (int)player(0).getStateReligion());
		CHECK(!player(0).isAnarchy());
		int turns = 0;
		while (!player(0).canConvert((ReligionTypes)1) && turns < 100)
		{
			player(0).doTurn();
			turns++;
		}
		CHECK_EQUAL(entry.turns, turns);

		// The same goes for civics.
		player(0).setRevolutionTimer(0);
		std::vector<CivicTypes> civics;
		for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
			civics.push_back(player(0).getCivics((CivicOptionTypes)i));
		const CivicTypes vassalage = type<CivicTypes>("CIVIC_VASSALAGE");
		team(0).setHasTech((TechTypes)GC.getCivicInfo(vassalage).getTechPrereq(), true, (PlayerTypes)0, false, false);
		civics[GC.getCivicInfo(vassalage).getCivicOptionType()] = vassalage;
		player(0).revolution(&civics[0], true);
		CHECK_EQUAL(entry.turns + player(0).getAnarchyTurns(), player(0).getRevolutionTimer());
	}
}

// "You need Sailing to connect river resources without roads."
TEST(rivers_connect_cities_with_sailing)
{
	start();
	player(0).found(9, 5);
	for (int x = 3; x < 12; x++)
		at(x, 5)->setNOfRiver(true, CARDINALDIRECTION_EAST);
	CvCity* capital = player(0).getCapitalCity();
	CvCity* other = at(9, 5)->getPlotCity();
	for (int x = 5; x <= 9; x++)
		at(x, 5)->setOwner((PlayerTypes)0, false, false);
	CHECK(at(6, 5)->isRiver());
	CHECK(!capital->isConnectedTo(other));
	giveTech(0, "TECH_SAILING");
	CHECK(capital->isConnectedTo(other));
}

// "Collateral units cannot damage units below 85% hp" (except elephants)
TEST(collateral_damage_ends_at_85_percent)
{
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
	{
		const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)i);
		if (info.getCollateralDamage() > 0 && info.getDomainType() == DOMAIN_LAND && info.getUnitClassType() != type<UnitClassTypes>("UNITCLASS_WAR_ELEPHANT") && info.getCollateralDamageLimit() != 15)
			failTest(__FILE__, __LINE__, std::string(info.getType()) + ": " + std::to_string(100 - info.getCollateralDamageLimit()) + "%");
	}
}

// "Slaves can be acquired by conquering enemy cities or by settling on large oversea continents."
TEST(conquered_cities_give_slaves)
{
	for (const bool slavery : {false, true})
	{
		start();
		setCivic(0, slavery ? "CIVIC_SLAVERY" : "CIVIC_CASTE_SYSTEM");
		player(1).found(14, 12);
		CvCity* city = at(14, 12)->getPlotCity();
		city->setPopulation(8);
		team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		const int before = player(0).getNumSlaveUnits();
		player(0).acquireCity(city, true, false, true);
		CHECK_EQUAL(slavery, player(0).getNumSlaveUnits() > before);
	}
}

// "Slaves don't count towards the worker limit."
TEST(slaves_are_not_workers)
{
	start();
	setCivic(0, "CIVIC_SLAVERY");
	const UnitTypes worker = type<UnitTypes>("UNIT_WORKER");
	for (int i = 0; i < 20; i++)
		player(0).initSlave(player(0).getCapitalCity(), false);
	CHECK_EQUAL(20, player(0).getNumSlaveUnits());
	int workers = 0;
	while (player(0).canTrain(worker) && workers < 50)
	{
		unit(0, "UNIT_WORKER", 5, 5);
		workers++;
	}
	CHECK_EQUAL(GC.getUnitClassInfo(type<UnitClassTypes>("UNITCLASS_WORKER")).getMaxPlayerInstances(), workers);
}

// "Unhappy cities are more likely to revolt."
TEST(unhappy_cities_revolt_more_often)
{
	start();
	CvCity* city = player(1).getCapitalCity();
	city->plot()->setCulture((PlayerTypes)0, 10000, false, false);
	const int happy = city->cultureStrength((PlayerTypes)0);
	city->changeExtraHappiness(-5);
	CHECK(city->cultureStrength((PlayerTypes)0) > happy);
}

// "If your resource ratio for Coal and Oil is low, Railroads take longer to construct and units can traverse less Railroad squares per turn."
TEST(railroads_need_enough_coal)
{
	start("ERA_INDUSTRIAL");
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getEra() <= type<EraTypes>("ERA_INDUSTRIAL"))
			team(0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
	CvCity* city = player(0).getCapitalCity();
	const BuildTypes build = type<BuildTypes>("BUILD_RAILROAD");
	const RouteTypes railroad = type<RouteTypes>("ROUTE_RAILROAD");
	CvPlot* plot = at(6, 6);
	at(6, 5)->setRouteType(railroad, true);
	CvUnit* worker = unit(0, "UNIT_WORKER", 5, 5);
	CvUnit* cavalry = unit(0, "UNIT_CAVALRY", 5, 5);
	city->plot()->setRouteType(railroad, true);
	city->changeFreeBonus(type<BonusTypes>("BONUS_COAL"), 1);
	const auto measure = [&](int population)
	{
		city->setPopulation(population);
		player(0).updateBonusRatio(true);
		const int rate = worker->workRate(true, build);
		plot->setRouteType(railroad, true);
		return std::make_pair(rate, plot->movementCost(cavalry, at(6, 5)));
	};
	const auto small = measure(1), large = measure(200);
	CHECK(large.first < small.first);
	CHECK(large.second > small.second);
}

// "Constructing wooden ships hugely benefits from chopping nearby forests." is in test_production.cpp.
// "If you abolish slavery, all Slaves in your empire will be freed." is in test_rarely_used_rules.cpp.

// "You automatically extract a small fraction of a vassals' research, gold, and espionage."
TEST(vassals_give_a_part_of_their_income)
{
	start();
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
	{
		if (i == COMMERCE_CULTURE)
			continue;
		const CommerceTypes commerce = (CommerceTypes)i;
		player(1).changeCommerceRate(commerce, 100000);
		const int before = player(0).getCommerceRate(commerce);
		team(1).setVassal((TeamTypes)0, true, false);
		const int extra = player(0).getCommerceRate(commerce) - before, expected = player(1).getCommerceRate(commerce) * player(0).getVassalCommerceGain() / 100;
		CHECK(expected > 50);
		CHECK(abs(extra - expected) <= 1);
		team(1).setVassal((TeamTypes)0, false, false);
	}
}

// "The East India Company and Royal African Company require coastal cities and can spread only while you maintain Slavery."
// "The profit you gain from [them] will increase with every Slave in your empire."
TEST(slave_companies)
{
	int companies = 0;
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
	{
		const CorporationTypes company = (CorporationTypes)i;
		if (!GC.getCorporationInfo(company).isSlaves())
			continue;
		companies++;
		// The rules for spreading without executives are in CvCity::doCorporation.
		start("ERA_RENAISSANCE");
		CHECK(GC.getCorporationInfo(company).isCoastal());
		UnitTypes executive = NO_UNIT;
		for (int j = 0; j < GC.getNumUnitInfos(); j++)
			if (GC.getUnitInfo((UnitTypes)j).getCorporationSpreads(company) > 0)
				executive = (UnitTypes)j;
		CHECK(executive != NO_UNIT);
		player(0).setGold(10000);
		GC.getGame().setHeadquarters(company, player(0).getCapitalCity(), false);
		player(0).found(10, 1);
		player(0).found(10, 9);
		for (const int y : {1, 9})
		{
			CvCity* city = at(10, y)->getPlotCity();
			for (int j = 0; j < GC.getNumBonusInfos(); j++)
				city->changeFreeBonus((BonusTypes)j, 1);
			CvUnit* unit = player(0).initUnit(executive, 10, y);
			CHECK_EQUAL(y == 1, unit->canSpreadCorporation(city->plot(), company));
			CHECK(unit->canSpreadCorporation(city->plot(), company, true)); // The button explains it.
		}
	}
	CHECK_EQUAL(2, companies);
}

// The Civilopedia: "The Conscription civic allows you to "draft" two units each turn."
TEST(conscription_allows_two_drafts)
{
	start("ERA_MODERN");
	const int before = player(0).getMaxConscript();
	setCivic(0, "CIVIC_CONSCRIPTION");
	CHECK_EQUAL(2, player(0).getMaxConscript() - before);
}

// "Production penalties for resource shortages are halved compared to health and happiness penalties."
TEST(shortages_slow_production_half_as_much)
{
	start("ERA_CLASSICAL", "CIVILIZATION_CHINA");
	CvCity* city = player(0).getCapitalCity();
	const BonusTypes horse = type<BonusTypes>("BONUS_HORSE");
	const UnitTypes chariot = type<UnitTypes>("UNIT_CHARIOT");
	CHECK_EQUAL(0, city->getUnitProductionMultiplier(chariot));
	city->changeFreeBonus(horse, 1);
	int shortages = 0;
	for (int population = 5; population <= 60; population += 5)
	{
		city->setPopulation(population);
		player(0).updateBonusRatio(true);
		const int value = city->getBonusValueTimes100(1);
		shortages += value < 100;
		CHECK_EQUAL((value + 100) / 2, city->getUnitProductionMultiplier(chariot));
	}
	CHECK(shortages > 0);
}

// "Cities with enough culture cannot be razed."
TEST(cities_with_our_culture_cannot_be_razed)
{
	start();
	player(1).found(14, 12);
	CvCity* city = at(14, 12)->getPlotCity();
	city->setPopulation(4);
	player(0).acquireCity(city, true, false, true);
	city = at(14, 12)->getPlotCity();
	CHECK(city != NULL && city->getOwner() == player(0).getID());
	city->setPopulation(3);
	city->setCulture((PlayerTypes)1, 1000, false, false);
	city->setCulture((PlayerTypes)0, 100, false, false);
	CHECK(player(0).canRaze(city));
	city->setPopulation(5); // too big
	CHECK(!player(0).canRaze(city));
	city->setPopulation(3);
	city->setCulture((PlayerTypes)0, 1000, false, false);
	CHECK(!player(0).canRaze(city));
}

struct Fighter : CvUnit
{
	static void strike(CvUnit* unit, CvPlot* plot) { (unit->*&Fighter::airStrike)(plot); }
};

// "Fighters and Jet Fighters can destroy units!"
TEST(fighters_destroy_units)
{
	for (const char* name : {"UNIT_FIGHTER", "UNIT_JET_FIGHTER"})
	{
		start("ERA_MODERN");
		team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		CvUnit* target = unit(1, "UNIT_FRIGATE", 8, 0);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			GC.getMap().plotByIndex(i)->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, true);
		int strikes = 0;
		while (!target->isDead() && strikes < 20)
		{
			CvUnit* fighter = unit(0, name, 5, 5);
			CHECK(fighter->canMoveInto(at(8, 0), true));
			Fighter::strike(fighter, at(8, 0));
			strikes++;
		}
		CHECK(target->isDead());
	}
}
