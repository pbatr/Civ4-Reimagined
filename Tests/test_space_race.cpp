#include "engine/WholeGame.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct Access : CvGame
{
	static void test(CvGame& game) { (game.*static_cast<void (CvGame::*)()>(&Access::testVictory))(); }
};

static VictoryTypes spaceRace() { return type<VictoryTypes>("VICTORY_SPACE_RACE"); }

static void start(int seed)
{
	startGame("ERA_MODERN", seed);
	playTurns(3);
	while (GC.getGame().getElapsedGameTurns() <= 10) // Nobody can win earlier.
		GC.getGame().incrementElapsedGameTurns();
	GC.getInitCore().setVictory(spaceRace(), true);
}

// Builds the parts of the space ship: all of them or as few as possible
static void buildShip(int id, bool complete)
{
	for (int i = 0; i < GC.getNumProjectInfos(); i++)
	{
		const CvProjectInfo& project = GC.getProjectInfo((ProjectTypes)i);
		const int all = project.getVictoryThreshold(spaceRace()), least = project.getVictoryMinThreshold(spaceRace());
		CHECK(least <= all);
		if (all > 0)
			team(id).changeProjectCount((ProjectTypes)i, complete || least == 0 ? all : least);
	}
}

// Tests the victory until the ship arrives or is lost. Returns the number of turns.
static int fly(int id)
{
	int turns = 0;
	while (team(id).getVictoryCountdown(spaceRace()) > 0 && turns < 200)
	{
		Access::test(GC.getGame());
		turns++;
	}
	return turns;
}

TEST(a_complete_space_ship_wins)
{
	start(2);
	CHECK_EQUAL(0, team(1).getLaunchSuccessRate(spaceRace()));
	CHECK(!team(1).canLaunch(spaceRace()));
	player(1).launch(spaceRace());
	CHECK_EQUAL(-1, team(1).getVictoryCountdown(spaceRace()));

	buildShip(1, true);
	CHECK(team(1).canLaunch(spaceRace()));
	CHECK_EQUAL(100, team(1).getLaunchSuccessRate(spaceRace()));
	const int delay = team(1).getVictoryDelay(spaceRace());
	CHECK_EQUAL(GC.getGame().victoryDelay(spaceRace()), delay);
	CHECK(delay > 0);
	player(1).launch(spaceRace());
	CHECK_EQUAL(delay, team(1).getVictoryCountdown(spaceRace()));
	CHECK(!team(1).canLaunch(spaceRace()));
	CHECK(!team(1).hasSpaceshipArrived());
	CHECK_EQUAL(delay, fly(1));
	CHECK(team(1).hasSpaceshipArrived());
	CHECK_EQUAL((int)spaceRace(), (int)GC.getGame().getVictory());
	CHECK_EQUAL(1, (int)GC.getGame().getWinner());
}

TEST(an_incomplete_space_ship_is_slower_and_can_be_lost)
{
	int won = 0, lost = 0;
	for (int seed = 1; seed <= 6; seed++)
	{
		start(seed);
		buildShip(1, false);
		CHECK(team(1).canLaunch(spaceRace()));
		const int chance = team(1).getLaunchSuccessRate(spaceRace());
		CHECK(chance > 0 && chance < 100);
		const int delay = team(1).getVictoryDelay(spaceRace());
		CHECK(delay > GC.getGame().victoryDelay(spaceRace()));
		player(1).launch(spaceRace());
		CHECK_EQUAL(delay, fly(1));
		if (GC.getGame().getVictory() != NO_VICTORY)
		{
			won++;
			continue;
		}
		// Everything has to be built again.
		lost++;
		CHECK_EQUAL(-1, team(1).getVictoryCountdown(spaceRace()));
		for (int i = 0; i < GC.getNumProjectInfos(); i++)
			if (GC.getProjectInfo((ProjectTypes)i).getVictoryThreshold(spaceRace()) > 0)
				CHECK_EQUAL(0, team(1).getProjectCount((ProjectTypes)i));
		CHECK(!team(1).canLaunch(spaceRace()));
		playTurns(2);
		checkTotals("after a lost space ship");
	}
	CHECK(lost > 0);
}

TEST(losing_the_capital_stops_the_space_ship)
{
	start(3);
	buildShip(1, true);
	player(1).launch(spaceRace());
	CvCity* capital = player(1).getCapitalCity();
	team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	player(0).acquireCity(capital, true, false, true);
	CHECK_EQUAL(-1, team(1).getVictoryCountdown(spaceRace()));
	CHECK_EQUAL(NO_VICTORY, (int)GC.getGame().getVictory());
	playTurns(1);
	checkTotals("after losing the capital");
}

// The AI launches its ship by itself when it is complete.
TEST(the_ai_launches_its_space_ship)
{
	start(4);
	buildShip(2, true);
	playTurns(3);
	CHECK(team(2).getVictoryCountdown(spaceRace()) >= 0);
}
