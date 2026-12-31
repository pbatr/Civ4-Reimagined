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
