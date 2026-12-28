#include "Testing.h"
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

// Lets the AI play four civilizations. Together with --sanitize, this finds crashes and memory errors.
static void playGame(const char* startEra, int turns, int seed)
{
	std::vector<const char*> playable, civilizations;
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++)
		if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable())
			playable.push_back(GC.getCivilizationInfo((CivilizationTypes)i).getType());
	for (int i = 0; i < 4; i++)
		civilizations.push_back(playable[(seed * 4 + i) % playable.size()]);

	TestEngine::newGame(civilizations, startEra, 28, seed);
	createMap();
	CvGame& game = GC.getGame();
	const int starts[][2] = {{6, 6}, {20, 6}, {6, 20}, {20, 20}};
	for (int i = 0; i < 4; i++)
		GET_PLAYER((PlayerTypes)i).setStartingPlot(GC.getMap().plot(starts[i][0], starts[i][1]), true);
	game.setAIAutoPlay(turns);
	game.setInitialItems();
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

TEST(the_ai_plays_from_the_ancient_era) { playGame("ERA_ANCIENT", 60, 1); }
TEST(the_ai_plays_from_the_classical_era) { playGame("ERA_CLASSICAL", 30, 2); }
TEST(the_ai_plays_from_the_renaissance) { playGame("ERA_RENAISSANCE", 20, 4); }
TEST(the_ai_plays_from_the_modern_era) { playGame("ERA_MODERN", 15, 6); }

// Longer games on demand: PLAY="ERA_MEDIEVAL 200 7" python3 Tests/run_tests.py --sanitize game_on_demand
TEST(game_on_demand)
{
	char era[50];
	int turns, seed;
	if (getenv("PLAY") && sscanf(getenv("PLAY"), "%49s %d %d", era, &turns, &seed) == 3)
		playGame(era, turns, seed);
}
