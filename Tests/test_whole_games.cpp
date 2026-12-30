#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// Gives every player three cities and an army, and puts everyone at war with everyone else until the end.
static void startWar()
{
	const int offsets[][2] = {{0, 0}, {4, 1}, {-1, 4}};
	const UnitAITypes army[] = {UNITAI_CITY_DEFENSE, UNITAI_CITY_DEFENSE, UNITAI_CITY_DEFENSE, UNITAI_ATTACK_CITY, UNITAI_ATTACK_CITY, UNITAI_ATTACK_CITY, UNITAI_ATTACK, UNITAI_ATTACK, UNITAI_COLLATERAL, UNITAI_COUNTER};
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		for (const int* offset : offsets)
		{
			CvPlot* plot = GC.getMap().plot(player.getStartingPlot()->getX() + offset[0], player.getStartingPlot()->getY() + offset[1]);
			plot->setPlotType(PLOT_LAND);
			CvCityAI* city = (CvCityAI*)player.initCity(plot->getX(), plot->getY(), true, true);
			city->setPopulation(5);
			for (int bonus = 0; bonus < GC.getNumBonusInfos(); bonus++)
				city->changeFreeBonus((BonusTypes)bonus, 1);
			for (UnitAITypes role : army)
			{
				const UnitTypes unit = city->AI_bestUnitAI(role);
				if (unit != NO_UNIT)
					player.initUnit(unit, plot->getX(), plot->getY(), role);
			}
		}
	}
	for (int i = 0; i < 4; i++)
		for (int j = i + 1; j < 4; j++)
		{
			GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
			GET_TEAM((TeamTypes)i).declareWar((TeamTypes)j, false, WARPLAN_TOTAL);
			GET_TEAM((TeamTypes)i).setPermanentWarPeace((TeamTypes)j, true);
			GET_TEAM((TeamTypes)j).setPermanentWarPeace((TeamTypes)i, true);
		}
}

// Lets the AI play four civilizations. Together with --sanitize, this finds crashes and memory errors.
static void playGame(const char* startEra, int turns, int seed, MapKind mapKind = ONE_CONTINENT, bool war = false)
{
	if (getenv("SHOW_LOG"))
		TestEngine::onLog([](const char* line) { printf("%s", line); });
	startGame(startEra, seed, mapKind);
	if (war)
		startWar();
	checkTotals("at the start");
	playTurns(turns);
	checkTotals("at the end");
	TestEngine::onLog(NULL);
}

TEST(the_ai_plays_from_the_ancient_era) { playGame("ERA_ANCIENT", 60, 1); }
TEST(the_ai_plays_from_the_classical_era) { playGame("ERA_CLASSICAL", 30, 2); }
TEST(the_ai_plays_from_the_renaissance) { playGame("ERA_RENAISSANCE", 20, 4); }
TEST(the_ai_plays_from_the_modern_era) { playGame("ERA_MODERN", 15, 6); }
TEST(the_ai_fights_a_classical_war) { playGame("ERA_CLASSICAL", 25, 1, ONE_CONTINENT, true); }
TEST(the_ai_fights_an_industrial_war) { playGame("ERA_INDUSTRIAL", 20, 2, ONE_CONTINENT, true); }

// Ships, transports, naval attacks and settlers for other islands
TEST(the_ai_plays_on_islands_from_the_renaissance) { playGame("ERA_RENAISSANCE", 30, 3, ISLANDS); }
TEST(the_ai_plays_on_islands_from_the_modern_era) { playGame("ERA_MODERN", 20, 8, ISLANDS); }

// Everything that matters must be in the saved game: loading it must not change how the game goes on.
static void playSaveAndLoad(const char* startEra, int turnsBefore, int turnsAfter, int seed, MapKind mapKind = ONE_CONTINENT,
	TestEngine::GameRules rules = TestEngine::GameRules())
{
	// This option is there to make a loaded game go on differently.
	rules.options.erase(std::remove(rules.options.begin(), rules.options.end(), GAMEOPTION_NEW_RANDOM_SEED), rules.options.end());
	SavedGame saved, savedAgain, continued, loaded;
	startGame(startEra, seed, mapKind, rules);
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

TEST(a_loaded_game_with_other_rules_goes_on_like_before)
{
	playSaveAndLoad("ERA_CLASSICAL", 10, 5, 5, ONE_CONTINENT, TestEngine::GameRules::random(5));
	playSaveAndLoad("ERA_INDUSTRIAL", 4, 3, 7, ISLANDS, TestEngine::GameRules::random(7));
}

// Otherwise, a multiplayer game goes out of sync when only one of the players has played another game before.
TEST(a_new_game_does_not_depend_on_the_game_before)
{
	SavedGame saved[2];
	for (SavedGame& game : saved)
	{
		startGame("ERA_RENAISSANCE", 4);
		playTurns(4);
		saveGame(game);
		startGame("ERA_MODERN", 6, ISLANDS);
		playTurns(6);
	}
	checkEqual(saved[0], saved[1], "after another game");
}

// The bonus against wooden ships was missing after loading.
TEST(units_keep_the_effects_of_their_promotions_after_loading)
{
	startGame("ERA_RENAISSANCE", 4);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	int loop;
	CvUnit* unit = player.firstUnit(&loop);
	int againstWoodenShips = 0;
	for (int i = 0; i < GC.getNumPromotionInfos(); i++)
	{
		unit->setHasPromotion((PromotionTypes)i, true);
		againstWoodenShips += GC.getPromotionInfo((PromotionTypes)i).getCombatPercentAgainstWoodenShips();
	}
	CHECK(againstWoodenShips > 0);
	CvWStringBuffer before, after;
	GAMETEXT.setUnitHelp(before, unit);
	const int id = unit->getID();

	SavedGame saved;
	saveGame(saved);
	loadGame(saved);
	unit = player.getUnit(id);
	CHECK_EQUAL(againstWoodenShips, unit->getExtraCombatPercentAgainstWoodenShips());
	GAMETEXT.setUnitHelp(after, unit);
	CHECK(std::wstring(before.getCString()) == after.getCString());
}

// Random game options, speed, difficulty, world size and leaders
static void playWithRandomRules(const char* startEra, int turns, int seed, MapKind mapKind = ONE_CONTINENT)
{
	const TestEngine::GameRules rules = TestEngine::GameRules::random(seed);
	if (getenv("SHOW_TURNS"))
		printf("%s\n", rules.describe().c_str());
	startGame(startEra, seed, mapKind, rules);
	checkTotals("at the start");
	playTurns(turns);
	checkTotals("at the end");
	showExplanations();
}

// The human was human again until the next turn. With "always war", the AI then declared war on everybody.
TEST(the_ai_still_plays_for_the_human_after_loading)
{
	startGame("ERA_ANCIENT", 1);
	CHECK(!GET_PLAYER((PlayerTypes)0).isHuman());
	SavedGame saved, played;
	saveGame(saved);
	loadGame(saved);
	CHECK(!GET_PLAYER((PlayerTypes)0).isHuman());
	GC.getGame().setAIAutoPlay(0);
	saveGame(played);
	loadGame(played);
	CHECK(GET_PLAYER((PlayerTypes)0).isHuman());
}

TEST(the_ai_plays_with_other_rules)
{
	playWithRandomRules("ERA_CLASSICAL", 25, 1);
	playWithRandomRules("ERA_INDUSTRIAL", 10, 2, ISLANDS);
}

TEST(loading_a_game_with_teams_changes_nothing)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	rules.wrapsX = true;
	playSaveAndLoad("ERA_RENAISSANCE", 6, 5, 9, ONE_CONTINENT, rules);
}

// On demand, for example: SAVE="ERA_MODERN 6 4 9 1" (era, turns before and after saving, seed, islands); RANDOM_RULES=1
TEST(save_on_demand)
{
	char era[50];
	int before, after, seed, islands;
	if (getenv("SAVE") && sscanf(getenv("SAVE"), "%49s %d %d %d %d", era, &before, &after, &seed, &islands) == 5)
		playSaveAndLoad(era, before, after, seed, islands ? ISLANDS : ONE_CONTINENT,
			getenv("RANDOM_RULES") ? TestEngine::GameRules::random(seed) : TestEngine::GameRules());
}

// Longer games on demand: PLAY="ERA_MEDIEVAL 200 7 0" (era, turns, seed, islands) python3 Tests/run_tests.py --sanitize game_on_demand
// WAR=1 puts everyone at war from the start.
// SHOW_TURNS=1 prints the state of each player every turn, SHOW_LOG=1 what the AI writes to its log and the result of every battle.
TEST(game_on_demand)
{
	char era[50];
	int turns, seed, islands;
	if (getenv("PLAY") && sscanf(getenv("PLAY"), "%49s %d %d %d", era, &turns, &seed, &islands) == 4)
		playGame(era, turns, seed, islands ? ISLANDS : ONE_CONTINENT, getenv("WAR") != NULL);
}

// RULES="ERA_MEDIEVAL 60 7 0" (like PLAY): with random rules
TEST(random_rules_on_demand)
{
	char era[50];
	int turns, seed, islands;
	if (getenv("RULES") && sscanf(getenv("RULES"), "%49s %d %d %d", era, &turns, &seed, &islands) == 4)
		playWithRandomRules(era, turns, seed, islands ? ISLANDS : ONE_CONTINENT);
}
