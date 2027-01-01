#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"
#include "CvMapGenerator.h"
#include "CvSelectionGroupAI.h"

// Rules that AI players hardly ever use, so that whole games don't test them.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct Access : CvUnit
{
	static bool strike(CvUnit& unit, CvPlot& target) { return (unit.*&Access::airStrike)(&target); }
	static void fight(CvUnit& unit, CvUnit& interceptor, CvPlot& plot, CvAirMissionDefinition& battle) { (unit.*&Access::resolveAirCombat)(&interceptor, &plot, battle); }
};

static void startModernWar(int seed)
{
	startGame("ERA_MODERN", seed);
	playTurns(3);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
}

static std::vector<UnitTypes> unitsOf(DomainTypes domain)
{
	std::vector<UnitTypes> result;
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		if (GC.getUnitInfo((UnitTypes)i).getDomainType() == domain)
			result.push_back((UnitTypes)i);
	return result;
}

static void checkNobodyFights()
{
	for (int i = 0; i < 4; i++)
	{
		int loop;
		for (CvUnit* unit = player(i).firstUnit(&loop); unit; unit = player(i).nextUnit(&loop))
			CHECK(!unit->isFighting() && !unit->isDead());
	}
}

// Every aircraft attacks, bombs, scouts and drops soldiers while the enemy intercepts.
static void airMissions(int seed)
{
	startModernWar(seed);
	for (int i = 0; i < 4; i++)
		player(i).changeGold(10000); // for the upkeep of so many units
	int missions = 0, intercepted = 0;
	const std::vector<UnitTypes> aircraft = unitsOf(DOMAIN_AIR), soldiers = unitsOf(DOMAIN_LAND);
	CHECK(!aircraft.empty());
	CvPlot* ours = player(0).getCapitalCity()->plot();
	CvPlot* theirs = player(1).getCapitalCity()->plot();
	for (const UnitTypes type : aircraft)
		for (const UnitTypes enemy : aircraft)
		{
			for (int i = 0; i < 3; i++)
			{
				CvUnit* interceptor = player(1).initUnit(enemy, theirs->getX(), theirs->getY());
				interceptor->finishMoves();
				interceptor->setMoves(0);
				interceptor->getGroup()->setActivityType(ACTIVITY_INTERCEPT);
			}
			const int before = player(0).getNumUnits() + player(1).getNumUnits();
			for (int i = 0; i < 6; i++)
			{
				CvUnit* unit = player(0).initUnit(type, ours->getX(), ours->getY());
				CvPlot* target = i < 3 ? theirs : plotXY(theirs->getX(), theirs->getY(), i - 4, 1);
				unit->setXY(plotXY(theirs->getX(), theirs->getY(), 3, 0)->getX(), theirs->getY());
				const int id = unit->getID();
				const int damage = unit->getDamage();
				missions += i % 3 == 0 ? Access::strike(*unit, *target) : i % 3 == 1 ? unit->airBomb(target->getX(), target->getY()) : unit->recon(target->getX(), target->getY());
				for (int p = 0; p < 2; p++)
				{
					int loop;
					for (CvSelectionGroup* group = player(p).firstSelectionGroup(&loop); group; group = player(p).nextSelectionGroup(&loop))
						group->doDelayedDeath();
				}
				unit = player(0).getUnit(id);
				if (!unit || unit->getDamage() > damage)
					intercepted++;
				else if (unit)
					unit->kill(false);
			}
			CHECK(player(0).getNumUnits() + player(1).getNumUnits() <= before + 6);
			checkNobodyFights();
		}
	CHECK(missions > 20);
	CHECK(intercepted > 5);
	checkTotals("air missions");
	preventBankruptcy(5000); // Somebody has to pay for all the aircraft.
	playTurns(2);
}

TEST(air_missions) { airMissions(4); }

TEST(paratroopers_can_be_shot_down)
{
	startModernWar(5);
	CvPlot* start = player(0).getCapitalCity()->plot();
	int jumps = 0, hurt = 0;
	for (const UnitTypes type : unitsOf(DOMAIN_LAND))
	{
		if (GC.getUnitInfo(type).getDropRange() == 0)
			continue;
		for (int i = 0; i < 40; i++)
		{
			CvPlot* target = plotXY(start->getX(), start->getY(), i % 7 - 3, i % 5 - 2);
			if (i % 10 == 0)
				for (const UnitTypes enemy : unitsOf(DOMAIN_AIR))
				{
					CvUnit* interceptor = player(1).initUnit(enemy, start->getX(), start->getY() + 3);
					interceptor->setMoves(0);
					interceptor->getGroup()->setActivityType(ACTIVITY_INTERCEPT);
				}
			CvUnit* unit = player(0).initUnit(type, start->getX(), start->getY());
			unit->setMoves(0);
			if (!unit->canParadropAt(start, target->getX(), target->getY()))
			{
				unit->kill(false);
				continue;
			}
			unit->paradrop(target->getX(), target->getY());
			jumps++;
			if (unit->getDamage() > 0)
				hurt++;
			unit->getGroup()->doDelayedDeath();
		}
	}
	CHECK(jumps > 5);
	CHECK(hurt > 0);
	checkNobodyFights();
	checkTotals("paradrops");
}

// A unit that is given away has everything that it had before.
TEST(units_can_be_given_away)
{
	startGame("ERA_INDUSTRIAL", 6);
	playTurns(3);
	team(0).meet((TeamTypes)2, false);
	team(0).setOpenBorders((TeamTypes)2, true);
	team(2).setOpenBorders((TeamTypes)0, true);
	const CvCity* city = player(2).getCapitalCity();
	// Charismatic leaders need less experience for the same level.
	const int experience = 23 * (100 + player(2).getLevelExperienceModifier()) / (100 + player(0).getLevelExperienceModifier());
	int given = 0;
	for (int type = 0; type < GC.getNumUnitInfos(); type++)
	{
		const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)type);
		if (info.getDomainType() != DOMAIN_LAND || isWorldUnitClass((UnitClassTypes)info.getUnitClassType()))
			continue;
		CvUnit* unit = player(0).initUnit((UnitTypes)type, city->getX(), city->getY());
		unit->setLevel(4);
		unit->setExperience(23);
		unit->setDamage(30, NO_PLAYER);
		for (int promotion = 0; promotion < GC.getNumPromotionInfos() && promotion < 12; promotion++)
			unit->setHasPromotion((PromotionTypes)promotion, promotion % 3 == 0);
		const int ours = player(0).getNumUnits(), theirs = player(2).getNumUnits();
		if (!unit->canGift(false))
		{
			unit->kill(false);
			continue;
		}
		unit->gift();
		unit->getGroup()->doDelayedDeath();
		CHECK_EQUAL(ours - 1, player(0).getNumUnits());
		CHECK_EQUAL(theirs + 1, player(2).getNumUnits());
		int loop;
		CvUnit* gift = player(2).firstUnit(&loop);
		for (CvUnit* other = gift; other; other = player(2).nextUnit(&loop))
			if (other->getUnitType() == type && other->getExperience() == experience)
				gift = other;
		CHECK_EQUAL(type, (int)gift->getUnitType());
		CHECK_EQUAL(4, gift->getLevel());
		CHECK_EQUAL(30, gift->getDamage());
		for (int promotion = 0; promotion < GC.getNumPromotionInfos() && promotion < 12; promotion++)
			if (promotion % 3 == 0)
				CHECK(gift->isHasPromotion((PromotionTypes)promotion));
		gift->setExperience(0);
		given++;
	}
	CHECK(given > 20);
	checkTotals("gifts");
	playTurns(2);
}

TEST(an_army_can_be_split)
{
	startGame("ERA_INDUSTRIAL", 7);
	playTurns(2);
	const CvCity* city = player(0).getCapitalCity();
	CvRandom random;
	random.init(7);
	const std::vector<UnitTypes> types = unitsOf(DOMAIN_LAND);
	for (int round = 0; round < 300; round++)
	{
		const int size = 2 + random.get(12);
		CvUnit* head = NULL;
		for (int i = 0; i < size; i++)
		{
			CvUnit* unit = player(0).initUnit(types[random.get((unsigned short)types.size())], city->getX(), city->getY(), i % 2 ? UNITAI_ATTACK : (UnitAITypes)random.get(8));
			unit->joinGroup(head ? head->getGroup() : NULL);
			head = unit->getGroup()->getHeadUnit();
		}
		CvSelectionGroup* army = head->getGroup();
		CHECK_EQUAL(size, army->getNumUnits());
		CvUnit* newHead = NULL;
		if (round % 3)
		{
			CLLNode<IDInfo>* node = army->headUnitNode();
			for (int i = random.get((unsigned short)size); i > 0; i--)
				node = army->nextUnitNode(node);
			newHead = ::getUnit(node->m_data);
		}
		const int part = 1 + random.get((unsigned short)size);
		CvSelectionGroup* rest = NULL;
		CvSelectionGroup* split = army->splitGroup(part, newHead, &rest);
		CHECK_EQUAL(part, split->getNumUnits());
		if (part < size)
		{
			CHECK(rest != NULL);
			CHECK_EQUAL(size - part, rest->getNumUnits());
			if (newHead)
				CHECK(newHead->getGroup() == split);
		}
	}
	checkTotals("split armies");
}

// "Regenerate map" in the main menu
TEST(the_map_can_be_regenerated)
{
	startGame("ERA_ANCIENT", 8);
	std::vector<std::vector<int>> before;
	const auto state = []()
	{
		std::vector<std::vector<int>> result;
		for (int i = 0; i < 4; i++)
			result.push_back({player(i).getNumCities(), player(i).getNumUnits(), player(i).getGold(), player(i).getPower(), player(i).getAssets(), player(i).getTotalPopulation(), player(i).getNumMilitaryUnits(), player(i).getNumOutsideUnits(), player(i).isFoundedFirstCity(), team(i).getNumCities()});
		return result;
	};
	before = state();
	for (int i = 0; i < 3; i++)
	{
		GC.getGame().regenerateMap();
		const auto after = state();
		for (int p = 0; p < 4; p++)
			for (size_t value = 0; value < after[p].size(); value++)
				if (before[p][value] != after[p][value] && !(value == 2 && getenv("WORLD"))) // Elsewhere, a settler starts at a village with gold.
					failTest(__FILE__, __LINE__, "player " + std::to_string(p) + ", value " + std::to_string(value) + ": " + std::to_string(before[p][value]) + " became " + std::to_string(after[p][value]));
		checkTotals("new map");
	}
	playTurns(15);
	checkTotals("after 15 turns on the new map");
}

TEST(rivers_can_be_added)
{
	startGame("ERA_ANCIENT", 9);
	int rivers = 0;
	for (int i = 0; i < GC.getMap().numPlots(); i += 7)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->isWater())
			CHECK(!CvMapGenerator::GetInstance().addRiver(plot));
		else if (CvMapGenerator::GetInstance().addRiver(plot))
		{
			CHECK(plot->isRiver());
			rivers++;
		}
	}
	CHECK(rivers > 10);
	checkTotals("rivers");
	playTurns(5);
}

// The settings of a game are copied when it starts.
TEST(settings_can_be_copied)
{
	startGame("ERA_MEDIEVAL", 10);
	CvInitCore& original = GC.getInitCore();
	original.setOption(GAMEOPTION_AGGRESSIVE_AI, true);
	original.setMaxCityElimination(3);
	original.setNumAdvancedStartPoints(700);
	original.setTargetScore(500);
	original.setGameName(L"name");
	for (int i = 0; i < MAX_PLAYERS; i++)
		original.setPlayableCiv((PlayerTypes)i, original.getPlayableCiv((PlayerTypes)i)); // calculated on most maps
	CvInitCore copy;
	copy.init(GAMEMODE_NORMAL);
	copy.resetGame(&original);
	copy.resetPlayers(&original);
	MemoryStream first, second;
	original.write(&first);
	copy.write(&second);
	for (const std::string& difference : first.compare(second))
		failTest(__FILE__, __LINE__, difference);
	copy.resetGame();
	CHECK_EQUAL(0, copy.getMaxCityElimination());
}

// Dates never go back, and every turn has one.
TEST(dates)
{
	startGame("ERA_ANCIENT", 11);
	CvWString text;
	for (int speed = 0; speed < GC.getNumGameSpeedInfos(); speed++)
		for (int calendar = 0; calendar <= CALENDAR_WEEKS; calendar++)
		{
			int last = INT_MIN;
			int turns = 0;
			for (int i = 0; i < GC.getGameSpeedInfo((GameSpeedTypes)speed).getNumTurnIncrements(); i++)
				turns += GC.getGameSpeedInfo((GameSpeedTypes)speed).getGameTurnInfo(i).iNumGameTurnsPerIncrement;
			for (int turn = 0; turn < turns + 100; turn++)
			{
				const int month = getTurnMonthForGame(turn, -4000, (CalendarTypes)calendar, (GameSpeedTypes)speed);
				if (month < last || (month == last && calendar != CALENDAR_WEEKS))
					failTest(__FILE__, __LINE__, "speed " + std::to_string(speed) + ", calendar " + std::to_string(calendar) + ": turn " + std::to_string(turn) + " isn't later than the turn before");
				last = month;
				for (const bool save : {true, false})
				{
					text.clear();
					GAMETEXT.setDateStr(text, turn, save, (CalendarTypes)calendar, -4000, (GameSpeedTypes)speed);
					if (text.empty())
						failTest(__FILE__, __LINE__, "turn " + std::to_string(turn) + " has no date");
				}
			}
		}
}

// Protective leaders can't be pillaged, but they may remove their own improvements.
TEST(protective_leaders_can_pillage_their_own_land)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_CHINA"});
	GET_PLAYER((PlayerTypes)0).found(5, 5);
	CHECK(GET_PLAYER((PlayerTypes)0).isNoPillage());
	CvPlot* plot = GC.getMap().plot(6, 5);
	plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	CvUnit* unit = GET_PLAYER((PlayerTypes)0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 6, 5);
	CHECK(unit->canPillage(plot));
	CHECK(unit->pillage());
	CHECK_EQUAL(NO_IMPROVEMENT, plot->getImprovementType());

	CvPlot* foreign = GC.getMap().plot(5, 6);
	foreign->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	GET_TEAM((TeamTypes)1).meet((TeamTypes)0, false);
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)0, false, WARPLAN_TOTAL);
	CvUnit* enemy = GET_PLAYER((PlayerTypes)1).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5, 6);
	CHECK(!enemy->canPillage(foreign));
	CHECK(!enemy->pillage());
}

static int countUnits(int owner, const char* unitClass)
{
	return player(owner).getUnitClassCount(type<UnitClassTypes>(unitClass));
}

TEST(slaves_are_free_when_slavery_ends)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_CHINA"});
	player(0).found(5, 5);
	const CivicTypes slavery = type<CivicTypes>("CIVIC_SLAVERY");
	const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(slavery).getCivicOptionType();
	const CivicTypes before = type<CivicTypes>("CIVIC_CASTE_SYSTEM");
	player(0).setCivics(option, before);
	player(0).setCivics(option, slavery);
	CHECK(player(0).hasSlavery());
	CHECK_EQUAL(GC.getDefineINT("SLAVE_THRESHOLD_START"), player(0).getNewSlaveThreshold());

	// Enough points give one slave, and the next one is more expensive.
	player(0).gainSlavePoints(player(0).getNewSlaveThreshold() + 1, NULL);
	CHECK_EQUAL(1, countUnits(0, "UNITCLASS_SLAVE"));
	CHECK_EQUAL(1, player(0).getNumSlaveUnits());
	CHECK_EQUAL(1, player(0).getSlavePoints());
	CHECK(player(0).getNewSlaveThreshold() > GC.getDefineINT("SLAVE_THRESHOLD_START"));
	player(0).initSlave(player(0).getCapitalCity(), false);
	CHECK_EQUAL(2, player(0).getNumSlaveUnits());

	const TechTypes liberalism = type<TechTypes>("TECH_LIBERALISM");
	const int others = player(0).getNumUnits() - 2;
	team(0).setTechBoosted(liberalism, (PlayerTypes)0, false);
	CHECK(!team(0).isTechBoosted(liberalism));
	player(0).setCivics(option, before);
	CHECK(!player(0).hasSlavery());
	CHECK_EQUAL(0, countUnits(0, "UNITCLASS_SLAVE"));
	CHECK_EQUAL(0, player(0).getNumSlaveUnits());
	CHECK_EQUAL(others, player(0).getNumUnits());
	CHECK(team(0).isTechBoosted(liberalism));
}

TEST(the_communist_manifesto_gives_everybody_a_tech)
{
	startGame("ERA_INDUSTRIAL", 3);
	playTurns(1);
	const ProjectTypes manifesto = type<ProjectTypes>("PROJECT_COMMUNIST_MANIFESTO");
	const TechTypes utopia = (TechTypes)GC.getProjectInfo(manifesto).getEveryoneTechnology();
	CHECK(utopia != NO_TECH);
	for (int i = 0; i < 4; i++)
		CHECK(!team(i).isHasTech(utopia));
	team(0).changeProjectCount(manifesto, 1);
	for (int i = 0; i < 4; i++)
		CHECK(team(i).isHasTech(utopia));
}

TEST(the_terracotta_army_comes_with_a_general)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME"});
	player(0).found(5, 5);
	const int before = countUnits(0, "UNITCLASS_GREAT_GENERAL");
	const int threshold = player(0).greatPeopleThreshold(false);
	player(0).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>("BUILDING_TERRACOTTA_ARMY"), 1);
	CHECK_EQUAL(before + 1, countUnits(0, "UNITCLASS_GREAT_GENERAL"));
	CHECK_EQUAL(threshold, player(0).greatPeopleThreshold(false)); // a gift doesn't make the next one more expensive
}

// The AI thanks for soldiers as far as it can use them, and more when it is losing a war.
TEST(gifts_of_useful_soldiers_improve_relations)
{
	startGame("ERA_RENAISSANCE", 5);
	playTurns(3);
	team(0).meet((TeamTypes)2, false);
	team(0).setOpenBorders((TeamTypes)2, true);
	team(2).setOpenBorders((TeamTypes)0, true);
	const CvCity* city = player(2).getCapitalCity();
	const auto thanks = [&](const char* name)
	{
		CvUnit* unit = player(0).initUnit(type<UnitTypes>(name), city->getX(), city->getY());
		CHECK(unit->canGift(false));
		const int before = player(2).AI_getPeacetimeGrantValue((PlayerTypes)0);
		unit->gift();
		unit->getGroup()->doDelayedDeath();
		const int value = player(2).AI_getPeacetimeGrantValue((PlayerTypes)0) - before;
		if (getenv("SHOW_TURNS"))
			printf("%s: cost %d, thanks %d\n", name, GC.getUnitInfo(type<UnitTypes>(name)).getProductionCost(), value);
		return value;
	};
	const auto cost = [](const char* name) { return GC.getUnitInfo(type<UnitTypes>(name)).getProductionCost(); };
	const int musketman = thanks("UNIT_MUSKETMAN");
	const int warrior = thanks("UNIT_WARRIOR");
	CHECK(warrior * cost("UNIT_MUSKETMAN") < musketman * cost("UNIT_WARRIOR") / 2); // Warriors are outdated.
	CHECK_EQUAL(cost("UNIT_WORKER") / 2, thanks("UNIT_WORKER"));

	team(3).meet((TeamTypes)2, false);
	team(3).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
	team(3).AI_changeWarSuccess((TeamTypes)2, 300);
	team(2).AI_updateAreaStragies(false);
	CHECK(team(2).AI_getWarSuccessRating() < 0);
	CHECK(thanks("UNIT_MUSKETMAN") > 2 * musketman);
}

// The winner learns from a fight. Without a winner, it depends on a setting.
TEST(pilots_get_experience_from_interceptions)
{
	startModernWar(3);
	CvPlot* theirs = player(1).getCapitalCity()->plot();
	const UnitTypes fighter = type<UnitTypes>("UNIT_JET_FIGHTER");
	const TechTypes flight = type<TechTypes>("TECH_ADVANCED_FLIGHT");
	int won = 0, lost = 0;
	for (int i = 0; i < 150; i++)
	{
		CvUnit* defender = player(1).initUnit(fighter, theirs->getX(), theirs->getY());
		CvUnit* attacker = player(0).initUnit(fighter, theirs->getX() + 3, theirs->getY());
		attacker->setDamage(i % 3 * 30);
		defender->setDamage(i % 5 * 20);
		attacker->setExperience(0);
		defender->setExperience(0);
		for (int j = 0; j < 2; j++)
			GET_TEAM((TeamTypes)j).setTechBoosted(flight, (PlayerTypes)j, false);
		const int ours = attacker->getDamage(), other = defender->getDamage();
		CvAirMissionDefinition battle;
		Access::fight(*attacker, *defender, *theirs, battle);
		const bool boosted[] = {GET_TEAM((TeamTypes)0).isTechBoosted(flight), GET_TEAM((TeamTypes)1).isTechBoosted(flight)};
		CHECK_EQUAL(defender->isDead(), boosted[0]);
		CHECK_EQUAL(attacker->isDead(), boosted[1]);
		if (defender->isDead())
		{
			CHECK(attacker->getExperience() > 0);
			won++;
		}
		else if (attacker->isDead())
		{
			CHECK(defender->getExperience() > 0);
			lost++;
		}
		else
		{
			const int lesson = GC.getDefineINT("EXPERIENCE_FROM_WITHDRAWL");
			CHECK_EQUAL(attacker->getDamage() > ours ? lesson : 0, defender->getExperience());
			CHECK_EQUAL(attacker->getDamage() == ours && defender->getDamage() > other ? lesson : 0, attacker->getExperience());
		}
		attacker->kill(false);
		defender->kill(false);
	}
	CHECK(won > 5 && lost > 5);
}
