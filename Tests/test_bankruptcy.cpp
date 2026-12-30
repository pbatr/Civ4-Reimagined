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
