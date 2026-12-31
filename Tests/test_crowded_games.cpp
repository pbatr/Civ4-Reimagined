#include "engine/WholeGame.h"

// Most tests play with four civilizations. The game allows 32, and new ones appear when colonies become independent.

static void playCrowdedGame(const char* era, int players, int turns, int seed)
{
	startCrowdedGame(era, seed, players, seed % 2 ? ISLANDS : ONE_CONTINENT);
	CHECK_EQUAL(players, GC.getGame().countCivPlayersAlive());
	for (int turn = 0; turn < turns; turn += 10)
	{
		playTurns(10);
		checkTotals("turn " + std::to_string(turn + 10));
	}
	SavedGame before, after;
	saveGame(before);
	loadGame(before);
	saveGame(after);
	checkEqual(before, after, "loading");
}

TEST(all_places_are_taken)
{
	playCrowdedGame("ERA_RENAISSANCE", MAX_CIV_PLAYERS, 10, 1);
	for (int i = 0; i < MAX_CIV_PLAYERS; i++) // no place for the government of a colony
		CHECK(!GET_PLAYER((PlayerTypes)i).canSplitEmpire());
}

// CROWDED="ERA players turns seed" plays any game.
TEST(crowded_on_demand)
{
	if (!getenv("CROWDED"))
		return;
	char era[40];
	int players, turns, seed;
	CHECK(sscanf(getenv("CROWDED"), "%39s %d %d %d", era, &players, &turns, &seed) == 4);
	playCrowdedGame(era, players, turns, seed);
}
