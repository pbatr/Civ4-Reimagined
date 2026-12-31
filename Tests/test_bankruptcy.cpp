#include "engine/WholeGame.h"

struct GoldAccess : CvPlayer
{
	static void payAll(CvPlayer& player) { (player.*&GoldAccess::doGold)(); }
};

// Player 0 has no gold and loses 1000 per turn.
static CvPlayer& bankruptPlayer()
{
	startGame("ERA_RENAISSANCE", 3, ONE_CONTINENT);
	playTurns(5);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CHECK(player.getCapitalCity() != NULL);
	player.setGold(0);
	player.changeGoldPerTurnByPlayer((PlayerTypes)1, -1000);
	CHECK(player.calculateGoldRate() < 0);
	return player;
}

static int countUnits(CvPlayer& player, UnitAITypes kind)
{
	int loop, count = 0;
	for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
		count += unit->AI_getUnitAIType() == kind;
	return count;
}

TEST(players_without_gold_lose_more_and_more_units)
{
	CvPlayer& player = bankruptPlayer();
	CvPlot* capital = player.getCapitalCity()->plot();
	for (int i = 0; i < 20; i++)
		player.initUnit(type<UnitTypes>("UNIT_PIKEMAN"), capital->getX(), capital->getY(), UNITAI_ATTACK);
	CHECK(!player.isStrike());
	GC.getGame().setAIAutoPlay(0);
	CHECK(player.isHuman());
	const int lost[] = {0, 1, 1, 2, 2, 3};
	for (int turn = 0; turn < 6; turn++)
	{
		const int before = player.getNumUnits();
		GoldAccess::payAll(player);
		CHECK_EQUAL(lost[turn], before - player.getNumUnits());
		CHECK(player.isStrike());
		CHECK_EQUAL(0, player.getGold());
	}
	// With gold in the treasury, the strike ends at once.
	player.setGold(5000);
	const int before = player.getNumUnits();
	GoldAccess::payAll(player);
	CHECK(!player.isStrike());
	CHECK_EQUAL(before, player.getNumUnits());
	checkTotals("after the strike");
	GC.getGame().setAIAutoPlay(10000);
	player.changeGoldPerTurnByPlayer((PlayerTypes)1, 1000);
}

TEST(attackers_leave_before_workers_and_city_defenders)
{
	CvPlayer& player = bankruptPlayer();
	player.killUnits();
	CvPlot* capital = player.getCapitalCity()->plot();
	const struct { const char* unit; UnitAITypes kind; } units[] = {
		{"UNIT_SETTLER", UNITAI_SETTLE}, {"UNIT_PIKEMAN", UNITAI_CITY_DEFENSE}, {"UNIT_WORKER", UNITAI_WORKER}, {"UNIT_PIKEMAN", UNITAI_ATTACK}};
	for (const auto& entry : units)
		for (int i = 0; i < 3; i++)
			player.initUnit(type<UnitTypes>(entry.unit), capital->getX(), capital->getY(), entry.kind);
	player.initUnit(type<UnitTypes>("UNIT_ARTIST"), capital->getX(), capital->getY(), UNITAI_ARTIST);
	const UnitAITypes order[] = {UNITAI_ATTACK, UNITAI_WORKER, UNITAI_CITY_DEFENSE};
	for (const UnitAITypes kind : order)
		// The last soldier in a city always stays.
		for (int left = 2; left >= (kind == UNITAI_CITY_DEFENSE); left--)
		{
			player.disbandUnit(true);
			CHECK_EQUAL(left, countUnits(player, kind));
		}
	const int before = player.getNumUnits();
	player.disbandUnit(true);
	CHECK_EQUAL(before, player.getNumUnits());
	CHECK_EQUAL(3, countUnits(player, UNITAI_SETTLE));
	CHECK_EQUAL(1, countUnits(player, UNITAI_ARTIST));
	player.changeGoldPerTurnByPlayer((PlayerTypes)1, 1000);
}

// Units with every role, in the city and outside: one leaves at a time, and some never do.
TEST(units_with_every_role_can_leave_during_a_strike)
{
	CvPlayer& player = bankruptPlayer();
	player.killUnits();
	CvPlot* capital = player.getCapitalCity()->plot();
	CvPlot* outside = NULL;
	for (int i = 0; i < NUM_DIRECTION_TYPES && !outside; i++)
	{
		CvPlot* plot = plotDirection(capital->getX(), capital->getY(), (DirectionTypes)i);
		if (plot && !plot->isWater() && !plot->isPeak() && plot->getNumUnits() == 0)
			outside = plot;
	}
	CHECK(outside != NULL);
	int total = 0;
	for (int role = 0; role < NUM_UNITAI_TYPES; role++)
	{
		if (role == UNITAI_ATTACK_CITY_LEMMING) // never used
			continue;
		player.initUnit(type<UnitTypes>("UNIT_PIKEMAN"), capital->getX(), capital->getY(), (UnitAITypes)role);
		player.initUnit(type<UnitTypes>("UNIT_PIKEMAN"), outside->getX(), outside->getY(), (UnitAITypes)role);
		total += 2;
	}
	player.initUnit(type<UnitTypes>("UNIT_ARTIST"), outside->getX(), outside->getY(), UNITAI_ARTIST);
	total++;
	CHECK_EQUAL(total, player.getNumUnits());
	// Without the last soldier in the city and the Great Artist
	for (int left = total - 1; left >= 2; left--)
	{
		player.disbandUnit(true);
		CHECK_EQUAL(left, player.getNumUnits());
		CHECK_EQUAL(1, countUnits(player, UNITAI_ARTIST) > 0);
		CHECK(capital->plotCount(PUF_isMilitaryHappiness, -1, -1, player.getID()) >= 1);
	}
	player.disbandUnit(true);
	CHECK_EQUAL(2, player.getNumUnits());
	player.changeGoldPerTurnByPlayer((PlayerTypes)1, 1000);
	checkTotals("after the strike");
}

// How much the AI wants to keep a unit: never negative, and some units are never given up.
TEST(ai_knows_which_units_it_can_give_up)
{
	startGame("ERA_MODERN", 4);
	playTurns(3);
	connectEverybody();
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
	CvPlot* capital = player.getCapitalCity()->plot();
	int values = 0;
	for (const bool war : {false, true})
	{
		if (war)
			GET_TEAM(player.getTeam()).AI_setWarPlan((TeamTypes)2, WARPLAN_TOTAL);
		for (int i = 0; i < GC.getNumUnitInfos(); i++)
		{
			const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)i);
			if (info.getDomainType() == DOMAIN_IMMOBILE)
				continue;
			for (int role = 0; role < NUM_UNITAI_TYPES; role++)
			{
				if (role == UNITAI_ATTACK_CITY_LEMMING || !(info.getUnitAIType(role) || info.getDefaultUnitAIType() == role))
					continue;
				CvUnit* unit = player.initUnit((UnitTypes)i, capital->getX(), capital->getY(), (UnitAITypes)role);
				const int value = player.AI_disbandValue(unit, false);
				if (value <= 0)
					failTest(__FILE__, __LINE__, std::string(info.getType()) + " has the value " + std::to_string(value));
				if (info.getProductionCost() < 0 || unit->isGoldenAge())
					CHECK_EQUAL(MAX_INT, value);
				if (!unit->canFight())
					CHECK_EQUAL(MAX_INT, player.AI_disbandValue(unit, true));
				values += value != MAX_INT;
				unit->kill(false);
			}
		}
	}
	CHECK(values > 100);
	checkTotals("after all units came and went");
}

struct MilitaryAccess : CvPlayerAI
{
	static void giveUpUnits(CvPlayerAI& player) { (player.*&MilitaryAccess::AI_doMilitary)(); }
};

// Whoever has too many units can give up guards, but not all guards of a city in the same turn.
TEST(ai_keeps_a_guard_in_every_city_when_it_gives_up_units)
{
	int givenUp = 0;
	for (int seed = 1; seed <= 6; seed++)
	{
		startGame("ERA_RENAISSANCE", seed);
		playTurns(5);
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
		player.killUnits();
		int loop;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			for (int i = 0; i < 2; i++)
			{
				CvUnit* guard = player.initUnit(type<UnitTypes>("UNIT_PIKEMAN"), city->getX(), city->getY(), UNITAI_CITY_DEFENSE);
				guard->getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, city->plot());
			}
			for (int i = 0; i < 20; i++) // They cost gold but are no soldiers.
				player.initUnit(type<UnitTypes>("UNIT_WORKER"), city->getX(), city->getY(), UNITAI_WORKER);
		}
		player.setGold(0);
		player.changeGoldPerTurnByPlayer((PlayerTypes)0, -1000);
		CHECK(player.AI_isFinancialTrouble());
		CHECK(player.AI_unitCostPerMil() > 0);
		const int before = player.getNumUnits();
		MilitaryAccess::giveUpUnits(player);
		givenUp += before - player.getNumUnits();
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			CHECK(city->plot()->plotCount(PUF_isMilitaryHappiness, -1, -1, player.getID()) >= 1);
		player.changeGoldPerTurnByPlayer((PlayerTypes)0, 1000);
	}
	CHECK(givenUp > 0);
}

// As in the real game: only people have to pay the higher prices of a high difficulty, and AI players get a discount.
TEST(a_high_difficulty_helps_ai_players)
{
	TestEngine::GameRules rules;
	rules.handicap = "HANDICAP_EMPEROR";
	startGame("ERA_ANCIENT", 3, ONE_CONTINENT, rules);
	const HandicapTypes emperor = type<HandicapTypes>("HANDICAP_EMPEROR"), noble = type<HandicapTypes>("HANDICAP_NOBLE");
	CHECK_EQUAL(emperor, GC.getGame().getHandicapType());
	CHECK_EQUAL(emperor, GET_PLAYER((PlayerTypes)0).getHandicapType());
	CHECK_EQUAL(noble, GET_PLAYER((PlayerTypes)1).getHandicapType());
	CHECK_EQUAL(GC.getHandicapInfo(noble).getUnitCostPercent() * GC.getHandicapInfo(emperor).getAIUnitCostPercent() / 100, GET_PLAYER((PlayerTypes)1).getUnitCostMultiplier());

	rules.onlyAI = true;
	startGame("ERA_ANCIENT", 3, ONE_CONTINENT, rules);
	CHECK_EQUAL(emperor, GC.getGame().getHandicapType());
	CHECK_EQUAL(noble, GET_PLAYER((PlayerTypes)0).getHandicapType());
}
