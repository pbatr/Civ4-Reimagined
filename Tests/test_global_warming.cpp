#include "engine/WholeGame.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct Access : CvGame
{
	static void warm() { (GC.getGame().*&Access::doGlobalWarming)(); }
};

// Global warming changes the terrain, and may only destroy improvements that aren't possible anymore.
static void checkImprovements(const char* civilization, const char* improvementName, PlotTypes plotType)
{
	TestEngine::newGame({civilization, "CIVILIZATION_ROME"});
	player(0).setCurrentEra(type<EraTypes>("ERA_MODERN"));
	player(0).found(4, 5);
	const ImprovementTypes improvement = type<ImprovementTypes>(improvementName);
	std::vector<CvPlot*> plots;
	std::vector<TerrainTypes> terrain;
	CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (plot->isWater() || plot->isCity())
			continue;
		plot->setPlotType(plotType, true, true);
		plot->setOwner((PlayerTypes)0, false, true);
		if (!plot->canHaveImprovement(improvement, (PlayerTypes)0, true))
			continue;
		plot->setImprovementType(improvement);
		plots.push_back(plot);
		terrain.push_back(plot->getTerrainType());
	}
	CHECK(plots.size() > 5);

	GC.getGame().setGlobalWarmingIndex(1000000);
	int changed = 0;
	for (int i = 0; i < 50; i++)
		Access::warm();
	for (size_t i = 0; i < plots.size(); i++)
	{
		if (plots[i]->getTerrainType() != terrain[i])
			changed++;
		if (plots[i]->getImprovementType() == NO_IMPROVEMENT)
			CHECK(!plots[i]->canHaveImprovement(improvement, (PlayerTypes)0));
	}
	CHECK(changed > 0);
}

TEST(global_warming_leaves_the_terraces_of_the_inca) { checkImprovements("CIVILIZATION_INCA", "IMPROVEMENT_TERRACE", PLOT_HILLS); }
TEST(global_warming_leaves_the_windmills_of_the_netherlands) { checkImprovements("CIVILIZATION_NETHERLANDS", "IMPROVEMENT_WINDMILL", PLOT_LAND); }
TEST(global_warming_leaves_mines) { checkImprovements("CIVILIZATION_CHINA", "IMPROVEMENT_MINE", PLOT_HILLS); }
