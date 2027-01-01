#include "engine/WholeGame.h"

// AI teams end wars in which nothing happens, without a deal.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct Access : CvTeamAI
{
	static void thinkAboutWar(CvTeamAI& t) { (t.*&Access::AI_doWar)(); }
};

static void start(int seed)
{
	startGame("ERA_MEDIEVAL", seed);
	playTurns(2);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
		{
			team(i).meet((TeamTypes)j, false);
			if (team(i).isAtWar((TeamTypes)j))
				team(i).makePeace((TeamTypes)j);
		}
}

// The war has been going on for a while. Returns after how many turns of the attacker there is peace, or -1.
static int waitForPeace(int attacker, int enemy, int turnsOfWar, int success)
{
	for (int round = 0; round < 15000; round++) // Some leaders make peace in only one of 960 turns.
	{
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
				if (i != j && team(i).isAtWar((TeamTypes)j))
				{
					team(i).AI_setAtWarCounter((TeamTypes)j, turnsOfWar);
					team(i).AI_setWarSuccess((TeamTypes)j, success);
					player(i).AI_changeContactTimer((PlayerTypes)j, CONTACT_PEACE_TREATY, 10 - player(i).AI_getContactTimer((PlayerTypes)j, CONTACT_PEACE_TREATY)); // no deals
					// Everybody is ready to talk.
					player(i).AI_changeMemoryCount((PlayerTypes)j, MEMORY_DECLARED_WAR, -player(i).AI_getMemoryCount((PlayerTypes)j, MEMORY_DECLARED_WAR));
				}
		Access::thinkAboutWar(team(attacker));
		// Vassals share the wars of their master.
		for (int i = 0; i < 4; i++)
			for (int master = 0; master < 4; master++)
				if (i != master && team(i).isVassal((TeamTypes)master))
					for (int j = 0; j < 4; j++)
						if (j != i && j != master && team(i).isAtWar((TeamTypes)j) != team(master).isAtWar((TeamTypes)j))
						{
							failTest(__FILE__, __LINE__, "the vassal " + std::to_string(i) + " and its master don't share the war with " + std::to_string(j));
							return round;
						}
		if (!team(attacker).isAtWar((TeamTypes)enemy))
			return round;
	}
	return -1;
}

TEST(wars_without_fights_end)
{
	start(3);
	team(1).declareWar((TeamTypes)2, false, WARPLAN_LIMITED);
	CHECK_EQUAL(-1, waitForPeace(1, 2, 5, 0)); // too early
	CHECK(waitForPeace(1, 2, 20, 0) >= 0);
	checkTotals("after the war");
}

TEST(the_ai_does_not_make_peace_with_vassals_alone)
{
	for (int seed = 1; seed <= 8; seed++)
	{
		start(seed);
		const int master = seed % 2 ? 3 : 2, vassal = seed % 2 ? 2 : 3;
		team(master).assignVassal((TeamTypes)vassal, false);
		CHECK(team(vassal).isVassal((TeamTypes)master));
		team(1).declareWar((TeamTypes)master, false, WARPLAN_LIMITED);
		CHECK(team(1).isAtWar((TeamTypes)vassal));
		const int turns = waitForPeace(1, master, 20, 0);
		if (getenv("SHOW_TURNS"))
			printf("seed %d: peace after %d turns, talks with the vassal %d\n", seed, turns, team(1).canContact((TeamTypes)vassal, true));
		CHECK(turns >= 0);
		CHECK(team(1).isAtWar((TeamTypes)master) == team(1).isAtWar((TeamTypes)vassal));
	}
}

TEST(long_wars_without_a_winner_end)
{
	start(5);
	team(1).declareWar((TeamTypes)2, false, WARPLAN_LIMITED);
	const int success = 10 * GC.getDefineINT("WAR_SUCCESS_ATTACKING"); // There are many fights.
	CHECK_EQUAL(-1, waitForPeace(1, 2, 20, success));
	CHECK(waitForPeace(1, 2, 50, success) >= 0);
	checkTotals("after the war");
}

// Somebody who joined the war of others doesn't want to go on alone.
TEST(nobody_goes_on_alone_with_a_joint_war)
{
	start(6);
	team(3).declareWar((TeamTypes)2, false, WARPLAN_LIMITED);
	team(1).declareWar((TeamTypes)2, false, WARPLAN_DOGPILE);
	const int success = 10 * GC.getDefineINT("WAR_SUCCESS_ATTACKING");
	CHECK_EQUAL(-1, waitForPeace(1, 2, 20, success));
	team(3).makePeace((TeamTypes)2);
	CHECK(waitForPeace(1, 2, 20, success) >= 0);
	checkTotals("after the war");
}

// After the preparations, the AI thinks about its limited war once more. If it isn't worth it any more, the plan is dropped.
TEST(limited_wars_that_are_not_worth_it_are_called_off)
{
	int off = 0, on = 0;
	for (int seed = 1; seed <= 6; seed++)
		for (int friends = 0; friends < 2; friends++)
		{
			start(seed);
			if (!friends) // Weak enemies with many cities are worth a war.
				for (int i = 0; i < GC.getMap().numPlots(); i++)
				{
					const CvPlot* plot = GC.getMap().plotByIndex(i);
					for (int j = 0; j < 4; j++)
						if (j != 1 && player(j).getNumCities() < 4 && plot->isRevealed((TeamTypes)j, false) && player(j).canFound(plot->getX(), plot->getY()))
							player(j).found(plot->getX(), plot->getY());
				}
			GC.getMap().setRevealedPlots((TeamTypes)1, true);
			for (int i = 0; i < 8 * !friends; i++)
				player(1).initUnit(type<UnitTypes>("UNIT_KNIGHT"), player(1).getCapitalCity()->getX(), player(1).getCapitalCity()->getY());
			for (int enemy = 0; enemy < 4; enemy++)
			{
				if (enemy == 1 || !team(1).canEventuallyDeclareWar((TeamTypes)enemy))
					continue;
				player(1).AI_changeMemoryCount((PlayerTypes)enemy, friends ? MEMORY_GIVE_HELP : MEMORY_DECLARED_WAR, 10);
				player(1).AI_updateAttitudeCache((PlayerTypes)enemy);
				team(1).AI_setWarPlan((TeamTypes)enemy, WARPLAN_PREPARING_LIMITED);
				team(1).AI_setWarPlanStateCounter((TeamTypes)enemy, 1);
				Access::thinkAboutWar(team(1));
				if (friends) // Against weak enemies, no preparations are needed.
					CHECK_EQUAL((int)WARPLAN_PREPARING_LIMITED, (int)team(1).AI_getWarPlan((TeamTypes)enemy));

				team(1).AI_setWarPlan((TeamTypes)enemy, WARPLAN_PREPARING_LIMITED);
				team(1).AI_setWarPlanStateCounter((TeamTypes)enemy, 30);
				const bool worthIt = team(1).AI_startWarVal((TeamTypes)enemy, WARPLAN_LIMITED) > 0;
				Access::thinkAboutWar(team(1));
				const WarPlanTypes plan = team(1).AI_getWarPlan((TeamTypes)enemy);
				CHECK_EQUAL((int)(worthIt ? WARPLAN_LIMITED : NO_WARPLAN), (int)plan);
				(worthIt ? on : off)++;
				team(1).AI_setWarPlan((TeamTypes)enemy, NO_WARPLAN);
			}
		}
	CHECK_USUAL(on > 0);
	CHECK_USUAL(off > 0);
}

// How often does the AI choose which kind of war? Counts plans against anybody but the victim separately.
struct WarPlans
{
	int against[WARPLAN_DOGPILE + 1], others;
};

static WarPlans planWars(int attacker, int victim, int rounds)
{
	WarPlans plans = {};
	for (int round = 0; round < rounds; round++)
	{
		Access::thinkAboutWar(team(attacker));
		for (int i = 0; i < 4; i++)
		{
			const WarPlanTypes plan = i == attacker ? NO_WARPLAN : team(attacker).AI_getWarPlan((TeamTypes)i);
			if (plan == NO_WARPLAN)
				continue;
			(i == victim ? plans.against[plan] : plans.others)++;
			team(attacker).AI_setWarPlan((TeamTypes)i, NO_WARPLAN);
		}
	}
	return plans;
}

// The AI also joins the wars of others if it's strong enough together with them, but it doesn't attack its friends.
TEST(the_ai_joins_wars_against_weak_enemies)
{
	int joined = 0, prepared = 0;
	for (int seed = 1; seed <= 6; seed++)
		for (int situation = 0; situation < 3; situation++) // the victim: in peace, attacked by somebody, and the same with a friend
		{
			start(seed);
			connectEverybody();
			for (int i = 0; i < 100; i++)
				GC.getGame().incrementElapsedGameTurns(); // The AI doesn't start wars very early.
			for (int i = 0; i < 4 + seed; i++)
				player(1).initUnit(type<UnitTypes>("UNIT_KNIGHT"), player(1).getCapitalCity()->getX(), player(1).getCapitalCity()->getY());
			player(1).changeGold(5000);
			if (situation > 0)
				team(3).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
			for (int i = 0; i < 4; i++)
				if (i != 1)
				{
					player(1).AI_changeMemoryCount((PlayerTypes)i, i == 2 && situation < 2 ? MEMORY_DECLARED_WAR : MEMORY_GIVE_HELP, 15);
					player(1).AI_updateAttitudeCache((PlayerTypes)i);
				}
			team(1).AI_updateAreaStragies(false);
			const WarPlans plans = planWars(1, 2, 3000);
			const int alone = plans.against[WARPLAN_PREPARING_LIMITED] + plans.against[WARPLAN_PREPARING_TOTAL] + plans.against[WARPLAN_LIMITED];
			CHECK_EQUAL(0, plans.others);
			if (situation == 2 || team(1).AI_startWarVal((TeamTypes)2, WARPLAN_LIMITED) <= 0)
				CHECK_EQUAL(0, alone);
			if (situation != 1 || team(1).AI_startWarVal((TeamTypes)2, WARPLAN_DOGPILE) <= 0)
				CHECK_EQUAL(0, plans.against[WARPLAN_DOGPILE]);
			joined += plans.against[WARPLAN_DOGPILE];
			prepared += alone;
		}
	CHECK_USUAL(joined > 0);
	CHECK_USUAL(prepared > 0);
}
