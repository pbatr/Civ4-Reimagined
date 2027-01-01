#include "engine/HumanPlayer.h"

// Several people play one after the other at the same computer.

static void playHotseat(const char* era, int seed, MapKind map, int turns, int clicks)
{
	startGame(era, seed, map);
	playTurns(3);
	CvGame& game = GC.getGame();
	GC.getInitCore().setType(GAME_HOTSEAT_NEW);
	const PlayerTypes people[] = {(PlayerTypes)0, (PlayerTypes)2};
	GC.getInitCore().setSlotStatus(people[1], SS_TAKEN);
	GET_PLAYER(people[1]).updateHuman();
	HumanPlayer first(seed);
	CHECK(GET_PLAYER(people[0]).isHuman() && GET_PLAYER(people[1]).isHuman());
	CHECK_EQUAL(people[0], game.getActivePlayer());
	first.giveOrders(clicks);
	first.passTurn();
	CHECK_EQUAL(people[1], game.getActivePlayer());
	HumanPlayer second(seed + 1);
	const int start = game.getGameTurn();
	for (int turn = 0; turn < turns && GET_PLAYER(people[0]).isAlive() && GET_PLAYER(people[1]).isAlive() && game.getGameState() == GAMESTATE_ON; turn++)
	{
		CHECK_EQUAL(start + turn, game.getGameTurn());
		CHECK_EQUAL(people[1], game.getActivePlayer());
		second.giveOrders(clicks);
		second.passTurn();
		if (game.getGameState() != GAMESTATE_ON || !GET_PLAYER(people[0]).isAlive())
			break;
		CHECK_EQUAL(start + turn + 1, game.getGameTurn());
		CHECK_EQUAL(people[0], game.getActivePlayer());
		checkTotals("first player, turn " + std::to_string(game.getGameTurn()));
		first.giveOrders(clicks);
		first.passTurn();
		checkTotals("second player, turn " + std::to_string(game.getGameTurn()));
	}
}

TEST(two_people_at_one_computer_in_the_ancient_era) { playHotseat("ERA_ANCIENT", 3, ONE_CONTINENT, 20, 12); }
TEST(two_people_at_one_computer_in_the_modern_era) { playHotseat("ERA_MODERN", 4, ISLANDS, 8, 20); }
