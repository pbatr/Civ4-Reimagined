#include "Testing.h"

// With this option, a human is at war with everybody they meet. They often meet somebody in the middle of a move, and the war must not disturb that move.
TEST(always_war_begins_after_the_move)
{
	TestEngine::GameRules rules;
	rules.options = {GAMEOPTION_ALWAYS_WAR};
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_GREECE"}, "ERA_MEDIEVAL", 20, 1, rules);
	CvPlayer &human = GET_PLAYER((PlayerTypes)0), &greece = GET_PLAYER((PlayerTypes)1);
	human.found(3, 5);
	greece.found(16, 5);
	CvTeam& team = GET_TEAM((TeamTypes)0);
	CvPlot* target = GC.getMap().plot(10, 10);
	greece.initUnit(type<UnitTypes>("UNIT_ARCHER"), 10, 10);
	CvUnit* explorer = human.initUnit(type<UnitTypes>("UNIT_EXPLORER"), 7, 10);
	CHECK(!team.isHasMet((TeamTypes)1));
	const int outside = human.getNumOutsideUnits(), outsideGreece = greece.getNumOutsideUnits();
	explorer->setXY(10, 10); // Failed checks of the DLL show whether the move was disturbed.
	CHECK(team.isHasMet((TeamTypes)1));
	GC.getGame().update();
	CHECK(team.isAtWar((TeamTypes)1));
	CHECK_EQUAL(outside, human.getNumOutsideUnits());
	CHECK_EQUAL(outsideGreece, greece.getNumOutsideUnits());
	CHECK_EQUAL(1, target->getNumUnits()); // Enemies can't share a plot.
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		CHECK(GC.getMap().plotByIndex(i)->getVisibilityCount((TeamTypes)0) >= 0);
}
