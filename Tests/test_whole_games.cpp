#include "engine/WholeGame.h"

// Lets the AI play four civilizations. Together with --sanitize, this finds crashes and memory errors.
static void playGame(const char* startEra, int turns, int seed)
{
	startGame(startEra, seed);
	checkTotals("at the start");
	playTurns(turns);
	checkTotals("at the end");
}

TEST(the_ai_plays_from_the_ancient_era) { playGame("ERA_ANCIENT", 60, 1); }
TEST(the_ai_plays_from_the_classical_era) { playGame("ERA_CLASSICAL", 30, 2); }
TEST(the_ai_plays_from_the_renaissance) { playGame("ERA_RENAISSANCE", 20, 4); }
TEST(the_ai_plays_from_the_modern_era) { playGame("ERA_MODERN", 15, 6); }

// Everything that matters must be in the saved game: loading it must not change how the game goes on.
static void playSaveAndLoad(const char* startEra, int turnsBefore, int turnsAfter, int seed)
{
	SavedGame saved, savedAgain, continued, loaded;
	startGame(startEra, seed);
	playTurns(turnsBefore);
	saveGame(saved);
	playTurns(turnsAfter);
	saveGame(continued);

	// Nothing of another game may be left over.
	startGame("ERA_CLASSICAL", seed + 1);
	playTurns(5);
	loadGame(saved);
	saveGame(savedAgain);
	checkEqual(saved, savedAgain, "right after loading");
	playTurns(turnsAfter);
	saveGame(loaded);
	checkEqual(continued, loaded, "some turns after loading");
}

// Fills the memory that the next called functions use for their local variables.
static void leaveInMemory(int value)
{
	volatile char memory[100000];
	for (size_t i = 0; i < sizeof(memory); i++)
		memory[i] = (char)value;
}

// In multiplayer, every computer must come to the same decision and use the same random numbers.
TEST(the_ai_rates_techs_independent_of_leftovers_in_memory)
{
	startGame("ERA_ANCIENT", 11);
	playTurns(42);
	CvRandom& random = GC.getGame().getSorenRand();
	const std::vector<int> noBonuses(GC.getNumBonusClassInfos());
	int rated = 0;
	for (int i = 0; i < 4; i++)
	{
		const CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
		{
			if (!player.canResearch((TechTypes)tech))
				continue;
			int values[2];
			unsigned long seeds[2];
			for (int leftovers = 0; leftovers < 2; leftovers++)
			{
				random.reseed(1);
				leaveInMemory(leftovers);
				values[leftovers] = player.AI_techValue((TechTypes)tech, 1, false, false, noBonuses, noBonuses, noBonuses);
				seeds[leftovers] = random.getSeed();
			}
			CHECK_EQUAL(values[0], values[1]);
			CHECK_EQUAL(seeds[0], seeds[1]);
			rated++;
		}
	}
	CHECK(rated > 0);
}

TEST(a_loaded_game_goes_on_like_before)
{
	playSaveAndLoad("ERA_ANCIENT", 25, 10, 1);
	playSaveAndLoad("ERA_RENAISSANCE", 5, 4, 4);
}

// On demand, for example: SAVE="ERA_MODERN 6 4 9" (era, turns before and after saving, seed)
TEST(save_on_demand)
{
	char era[50];
	int before, after, seed;
	if (getenv("SAVE") && sscanf(getenv("SAVE"), "%49s %d %d %d", era, &before, &after, &seed) == 4)
		playSaveAndLoad(era, before, after, seed);
}

// Longer games on demand: PLAY="ERA_MEDIEVAL 200 7" python3 Tests/run_tests.py --sanitize game_on_demand
TEST(game_on_demand)
{
	char era[50];
	int turns, seed;
	if (getenv("PLAY") && sscanf(getenv("PLAY"), "%49s %d %d", era, &turns, &seed) == 3)
		playGame(era, turns, seed);
}
