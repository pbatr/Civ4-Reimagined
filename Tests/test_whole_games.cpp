#include "Testing.h"
#include "CvEventReporter.h"
#include "CvMapGenerator.h"
#include "engine/MemoryStream.h"

static void createMap()
{
	CvMap& map = GC.getMap();
	CvRandom& random = GC.getGame().getMapRand();
	GC.getGame().setFinalInitialized(false);
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (plot->isWater())
			continue;
		const int kind = random.get(20, "plot type");
		plot->setPlotType(kind == 0 ? PLOT_PEAK : kind < 5 ? PLOT_HILLS : PLOT_LAND, false, false);
		const char* terrains[] = {"TERRAIN_GRASS", "TERRAIN_GRASS", "TERRAIN_PLAINS", "TERRAIN_PLAINS", "TERRAIN_DESERT", "TERRAIN_TUNDRA"};
		plot->setTerrainType(type<TerrainTypes>(terrains[random.get(6, "terrain")]), false, false);
	}
	map.recalculateAreas();
	CvMapGenerator& generator = CvMapGenerator::GetInstance();
	generator.addRivers();
	generator.addLakes();
	generator.addFeatures();
	generator.addBonuses();
	generator.addGoodies();
	GC.getGame().setFinalInitialized(true);
}

static void startGame(const char* startEra, int seed)
{
	std::vector<const char*> playable, civilizations;
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++)
		if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable())
			playable.push_back(GC.getCivilizationInfo((CivilizationTypes)i).getType());
	for (int i = 0; i < 4; i++)
		civilizations.push_back(playable[(seed * 4 + i) % playable.size()]);

	TestEngine::newGame(civilizations, startEra, 28, seed);
	createMap();
	const int starts[][2] = {{6, 6}, {20, 6}, {6, 20}, {20, 20}};
	for (int i = 0; i < 4; i++)
		GET_PLAYER((PlayerTypes)i).setStartingPlot(GC.getMap().plot(starts[i][0], starts[i][1]), true);
	GC.getGame().setAIAutoPlay(10000);
	GC.getGame().setInitialItems();
}

static void playTurns(int turns)
{
	CvGame& game = GC.getGame();
	const int end = game.getGameTurn() + turns;
	for (int updates = 0; game.getGameTurn() < end && updates < turns * 200 && game.getGameState() == GAMESTATE_ON; updates++)
	{
		const int before = game.getGameTurn();
		game.update();
		if (game.getGameTurn() != before && getenv("SHOW_TURNS"))
		{
			printf("turn %d:", game.getGameTurn());
			for (int i = 0; i < MAX_CIV_PLAYERS; i++)
			{
				CvPlayer& p = GET_PLAYER((PlayerTypes)i);
				int techs = 0;
				for (int t = 0; t < GC.getNumTechInfos(); t++) techs += GET_TEAM(p.getTeam()).isHasTech((TechTypes)t);
				if (p.isEverAlive()) printf(" [%.6s c%d u%d t%d g%d w%d]", GC.getCivilizationInfo(p.getCivilizationType()).getType() + 13, p.getNumCities(), p.getNumUnits(), techs, p.getGold(), GET_TEAM(p.getTeam()).getAtWarCount(true));
			}
			printf("\n");
		}
	}
	CHECK_EQUAL(end, game.getGameTurn());
}

// Lets the AI play four civilizations. Together with --sanitize, this finds crashes and memory errors.
static void playGame(const char* startEra, int turns, int seed)
{
	startGame(startEra, seed);
	playTurns(turns);
}

TEST(the_ai_plays_from_the_ancient_era) { playGame("ERA_ANCIENT", 60, 1); }
TEST(the_ai_plays_from_the_classical_era) { playGame("ERA_CLASSICAL", 30, 2); }
TEST(the_ai_plays_from_the_renaissance) { playGame("ERA_RENAISSANCE", 20, 4); }
TEST(the_ai_plays_from_the_modern_era) { playGame("ERA_MODERN", 15, 6); }

// The parts of a saved game, so that a difference in one of them doesn't hide the others.
struct SavedGame
{
	MemoryStream setup, statistics, game, map, teams[MAX_TEAMS], players[MAX_PLAYERS];
};

// The game remembers how often it was loaded, which is the only wanted difference.
struct LoadCounter : CvGame
{
	void forget() { clearReplayMessageMap(); m_iNumSessions = 0; }
};

static void saveGame(SavedGame& saved)
{
	static_cast<LoadCounter&>(static_cast<CvGame&>(GC.getGame())).forget();
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GC.getInitCore().getSlotClaim((PlayerTypes)i) == SLOTCLAIM_ASSIGNED)
			GC.getInitCore().setSlotClaim((PlayerTypes)i, SLOTCLAIM_RESERVED);
	GC.getInitCore().write(&saved.setup);
	CvEventReporter::getInstance().writeStatistics(&saved.statistics);
	GC.getGame().write(&saved.game);
	GC.getMap().write(&saved.map);
	for (int i = 0; i < MAX_TEAMS; i++)
		GET_TEAM((TeamTypes)i).write(&saved.teams[i]);
	for (int i = 0; i < MAX_PLAYERS; i++)
		GET_PLAYER((PlayerTypes)i).write(&saved.players[i]);
}

template <class T> static void load(T& object, MemoryStream& stream)
{
	stream.Rewind();
	object.read(&stream);
	CHECK(stream.AtEnd());
}

static void loadGame(SavedGame& saved)
{
	load(GC.getInitCore(), saved.setup);
	saved.statistics.Rewind();
	CvEventReporter::getInstance().readStatistics(&saved.statistics);
	load(GC.getGame(), saved.game);
	load(GC.getMap(), saved.map);
	for (int i = 0; i < MAX_TEAMS; i++)
		load(GET_TEAM((TeamTypes)i), saved.teams[i]);
	for (int i = 0; i < MAX_PLAYERS; i++)
		load(GET_PLAYER((PlayerTypes)i), saved.players[i]);
}

static void checkEqual(const MemoryStream& expected, const MemoryStream& actual, const std::string& what)
{
	for (const std::string& difference : expected.compare(actual))
		failTest(__FILE__, __LINE__, what + ": " + difference);
}

static void checkEqual(const SavedGame& expected, const SavedGame& actual, const std::string& when)
{
	checkEqual(expected.setup, actual.setup, when + ", setup");
	checkEqual(expected.statistics, actual.statistics, when + ", statistics");
	checkEqual(expected.game, actual.game, when + ", game");
	checkEqual(expected.map, actual.map, when + ", map");
	for (int i = 0; i < MAX_TEAMS; i++)
		checkEqual(expected.teams[i], actual.teams[i], when + ", team " + std::to_string(i));
	for (int i = 0; i < MAX_PLAYERS; i++)
		checkEqual(expected.players[i], actual.players[i], when + ", player " + std::to_string(i));
}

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
