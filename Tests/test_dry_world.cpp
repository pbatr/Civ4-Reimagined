#include "engine/WholeGame.h"

// Some map scripts make maps without any water. The AI often asks for the biggest ocean.

static void playWithoutWater(const char* era, int turns, int seed)
{
	startGame(era, seed);
	CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (!plot->isWater())
			continue;
		plot->setBonusType(NO_BONUS);
		plot->setFeatureType(NO_FEATURE);
		plot->setPlotType(PLOT_LAND, false, false);
		plot->setTerrainType(type<TerrainTypes>(i % 3 ? "TERRAIN_GRASS" : "TERRAIN_PLAINS"), false, false);
	}
	map.recalculateAreas();
	for (int i = 0; i < MAX_TEAMS; i++)
		if (GET_TEAM((TeamTypes)i).isAlive())
			GET_TEAM((TeamTypes)i).AI_updateAreaStragies(false); // The new areas have no plans yet.
	CHECK(map.findBiggestArea(true) == NULL);
	playTurns(turns);
	checkTotals("a game without water");
	int cities = 0;
	for (int i = 0; i < 4; i++)
		cities += GET_PLAYER((PlayerTypes)i).getNumCities();
	CHECK_USUAL(cities > 4);
}

TEST(ancient_game_without_water) { playWithoutWater("ERA_ANCIENT", 60, 1); }
TEST(renaissance_game_without_water) { playWithoutWater("ERA_RENAISSANCE", 25, 2); }
TEST(modern_game_without_water) { playWithoutWater("ERA_MODERN", 15, 3); }
