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
static void playGame(const char* startEra, int turns, int seed, bool war = false)
{
	std::vector<const char*> playable, civilizations;
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++)
		if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable())
			playable.push_back(GC.getCivilizationInfo((CivilizationTypes)i).getType());
	for (int i = 0; i < 4; i++)
		civilizations.push_back(playable[(seed * 4 + i) % playable.size()]);

	if (getenv("SHOW_LOG"))
		TestEngine::onLog([](const char* line) { printf("%s", line); });
	TestEngine::newGame(civilizations, startEra, 28, seed);
	createMap();
	CvGame& game = GC.getGame();
	const int starts[][2] = {{6, 6}, {20, 6}, {6, 20}, {20, 20}};
	for (int i = 0; i < 4; i++)
		GET_PLAYER((PlayerTypes)i).setStartingPlot(GC.getMap().plot(starts[i][0], starts[i][1]), true);
	game.setAIAutoPlay(turns);
	game.setInitialItems();
	if (war)
		startWar();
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
	TestEngine::onLog(NULL);
	CHECK_EQUAL(end, game.getGameTurn());
}

TEST(the_ai_plays_from_the_ancient_era) { playGame("ERA_ANCIENT", 60, 1); }
TEST(the_ai_plays_from_the_classical_era) { playGame("ERA_CLASSICAL", 30, 2); }
TEST(the_ai_plays_from_the_renaissance) { playGame("ERA_RENAISSANCE", 20, 4); }
TEST(the_ai_plays_from_the_modern_era) { playGame("ERA_MODERN", 15, 6); }
TEST(the_ai_fights_a_classical_war) { playGame("ERA_CLASSICAL", 25, 1, true); }
TEST(the_ai_fights_an_industrial_war) { playGame("ERA_INDUSTRIAL", 20, 2, true); }

// Longer games on demand: PLAY="ERA_MEDIEVAL 200 7" python3 Tests/run_tests.py --sanitize game_on_demand
// WAR=1 puts everyone at war from the start.
// SHOW_TURNS=1 prints the state of each player every turn, SHOW_LOG=1 what the AI writes to its log and the result of every battle.
TEST(game_on_demand)
{
	char era[50];
	int turns, seed;
	if (getenv("PLAY") && sscanf(getenv("PLAY"), "%49s %d %d", era, &turns, &seed) == 3)
		playGame(era, turns, seed, getenv("WAR") != NULL);
}
