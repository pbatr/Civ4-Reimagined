#include "engine/HumanPlayer.h"

// In multiplayer, a turn can end by itself after a while. The more units and cities the largest player has, the more time there is.

struct TimerAccess : CvTurnTimerInfo
{
	static void set(CvTurnTimerInfo& timer, int base, int perCity, int perUnit, int firstTurn)
	{
		timer.*(&TimerAccess::m_iBaseTime) = base;
		timer.*(&TimerAccess::m_iCityBonus) = perCity;
		timer.*(&TimerAccess::m_iUnitBonus) = perUnit;
		timer.*(&TimerAccess::m_iFirstTurnMultiplier) = firstTurn;
	}
};

static int mostOf(int (CvPlayer::*count)() const)
{
	int most = 0;
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive())
			most = std::max(most, (GET_PLAYER((PlayerTypes)i).*count)());
	return most;
}

// Waits without doing anything. Returns how long it takes until the next turn.
static int waitForNextTurn()
{
	CvGame& game = GC.getGame();
	const int turn = game.getGameTurn();
	int updates = 0;
	while (game.getGameTurn() == turn && updates < 2000)
	{
		game.update();
		updates++;
	}
	return updates;
}

TEST(a_turn_ends_by_itself_when_the_time_is_up)
{
	startGame("ERA_CLASSICAL", 44);
	playTurns(3);
	HumanPlayer human(44);
	CvGame& game = GC.getGame();
	CvTurnTimerInfo& timer = GC.getTurnTimerInfo(GC.getInitCore().getTurnTimer());
	CHECK_EQUAL(2000, waitForNextTurn()); // Without a timer the game waits for the player.
	game.setMPOption(MPOPTION_TURN_TIMER, true);
	TimerAccess::set(timer, 40, 7, 3, 2);
	const int length = 40 + 7 * mostOf(&CvPlayer::getNumCities) + 3 * mostOf(&CvPlayer::getNumUnits);
	CHECK_EQUAL(length, game.getMaxTurnLen());
	CHECK(mostOf(&CvPlayer::getNumUnits) > 1);

	game.resetTurnTimer();
	CHECK_EQUAL(length, game.getTurnSlicesRemaining());
	const int waited = waitForNextTurn();
	CHECK(waited >= length);
	CHECK(waited < length + 100);

	// The new turn starts with a full timer. Battles give additional time, but not after the end.
	CHECK_EQUAL((PlayerTypes)0, game.getActivePlayer());
	CHECK(GET_PLAYER((PlayerTypes)0).isTurnActive());
	CHECK(game.getTurnSlicesRemaining() > 40);
	const int remaining = game.getTurnSlicesRemaining();
	game.incrementTurnTimer(9);
	CHECK_EQUAL(remaining + 9, game.getTurnSlicesRemaining());
	game.changeCutoffSlice(-remaining - 10);
	game.incrementTurnTimer(9);
	CHECK_EQUAL(-1, game.getTurnSlicesRemaining());

	game.setMPOption(MPOPTION_TURN_TIMER, false);
	TimerAccess::set(timer, 0, 0, 0, 0);
}

TEST(the_first_turn_takes_longer)
{
	startGame("ERA_ANCIENT", 44);
	CvGame& game = GC.getGame();
	CHECK_EQUAL(0, game.getElapsedGameTurns());
	CvTurnTimerInfo& timer = GC.getTurnTimerInfo(GC.getInitCore().getTurnTimer());
	game.setMPOption(MPOPTION_TURN_TIMER, true);
	TimerAccess::set(timer, 40, 7, 3, 4);
	game.resetTurnTimer();
	CHECK_EQUAL(4 * game.getMaxTurnLen(), game.getTurnSlicesRemaining());
	game.setMPOption(MPOPTION_TURN_TIMER, false);
	TimerAccess::set(timer, 0, 0, 0, 0);
}
