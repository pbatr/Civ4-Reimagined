#include "engine/WholeGame.h"

// Many players start another game without closing the program. Nothing of the first game may be left in the second one.
// Otherwise it would go on differently on the computer of somebody who has just started the program.

struct Game
{
	const char* era;
	int seed;
	MapKind map;
	TestEngine::GameRules rules;
	int turns;

	void start() const { startGame(era, seed, map, rules); }

	std::vector<std::string> play(SavedGame& end) const
	{
		std::vector<std::string> history;
		for (int turn = 0; turn < turns; turn++)
		{
			std::string now = "turn " + std::to_string(turn) + ": random " + std::to_string(GC.getGame().getSorenRand().getSeed());
			for (int i = 0; i < 4; i++)
				now += " | " + std::to_string(GET_PLAYER((PlayerTypes)i).getNumCities()) + " " + std::to_string(GET_PLAYER((PlayerTypes)i).getNumUnits()) + " " + std::to_string(GET_PLAYER((PlayerTypes)i).getGold());
			history.push_back(now);
			playTurns(1);
		}
		calculateCityRanks();
		saveGame(end);
		return history;
	}
};

static void playBetween(const Game& game, const Game& other)
{
	SavedGame first, between, second;
	game.start();
	const std::vector<std::string> before = game.play(first);
	other.start();
	other.play(between);
	game.start();
	const std::vector<std::string> after = game.play(second);
	for (size_t i = 0; i < before.size(); i++)
		if (before[i] != after[i])
			return failTest(__FILE__, __LINE__, "The game depends on the one before:\n  " + before[i] + "\n  " + after[i]);
	checkEqual(first, second, "the same game after another one");
}

TEST(a_game_doesnt_depend_on_the_one_before)
{
	const int seed = getenv("SEED") ? atoi(getenv("SEED")) : 0;
	TestEngine::GameRules usual, other = TestEngine::GameRules::random(seed + 1);
	playBetween({"ERA_ANCIENT", seed + 1, ONE_CONTINENT, usual, 60}, {"ERA_MODERN", seed + 2, ISLANDS, other, 15});
	playBetween({"ERA_INDUSTRIAL", seed + 3, ISLANDS, usual, 25}, {"ERA_CLASSICAL", seed + 4, ONE_CONTINENT, other, 40});
}

TEST(a_loaded_game_doesnt_depend_on_the_one_before)
{
	const int seed = getenv("SEED") ? atoi(getenv("SEED")) : 0;
	const Game game = {"ERA_MEDIEVAL", seed + 5, ONE_CONTINENT, TestEngine::GameRules(), 15};
	const Game other = {"ERA_MODERN", seed + 6, ISLANDS, TestEngine::GameRules::random(seed + 2), 10};
	SavedGame middle, first, between, second;
	game.start();
	game.play(middle);
	loadGame(middle);
	game.play(first);
	other.start();
	other.play(between);
	loadGame(middle);
	game.play(second);
	checkEqual(first, second, "a loaded game after another one");
}

// A game in progress can have more or fewer players than the one that is loaded.
TEST(a_game_can_be_loaded_during_one_with_another_number_of_players)
{
	const auto play = [](int players, int seed, SavedGame& start, SavedGame& end)
	{
		startCrowdedGame("ERA_INDUSTRIAL", seed, players);
		playTurns(5);
		saveGame(start);
		loadGame(start);
		playTurns(5);
		calculateCityRanks();
		saveGame(end);
	};
	const auto playOn = [](SavedGame& start, const SavedGame& end, const char* when)
	{
		loadGame(start);
		for (int i = 0; i < MAX_PLAYERS; i++) // The screens ask for names as soon as the game is loaded.
			if (GET_PLAYER((PlayerTypes)i).isEverAlive())
			{
				CHECK(GET_PLAYER((PlayerTypes)i).getName()[0] != 0);
				CHECK(GET_PLAYER((PlayerTypes)i).getCivilizationDescription()[0] != 0);
			}
		SavedGame now;
		playTurns(5);
		calculateCityRanks();
		saveGame(now);
		checkEqual(end, now, when);
	};
	SavedGame few, fewEnd, many, manyEnd;
	play(3, 1, few, fewEnd);
	play(12, 2, many, manyEnd);
	playOn(few, fewEnd, "three players after twelve");
	playOn(many, manyEnd, "twelve players after three");
}
