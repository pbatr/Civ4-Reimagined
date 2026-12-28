#include "WholeGame.h"
#include "CvEventReporter.h"
#include "CvMapGenerator.h"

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

void startGame(const char* startEra, int seed)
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

void playTurns(int turns)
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

// The game remembers how often it was loaded, which is the only wanted difference.
struct LoadCounter : CvGame
{
	void forget() { clearReplayMessageMap(); m_iNumSessions = 0; }
};

void saveGame(SavedGame& saved)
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

void loadGame(SavedGame& saved)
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

void checkEqual(const SavedGame& expected, const SavedGame& actual, const std::string& when)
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
