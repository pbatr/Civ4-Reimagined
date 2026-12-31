#include "engine/WholeGame.h"
#include <map>

// What a worker's order says about the yields of a plot has to be what the plot gives afterwards.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static int builds = 0;

static void checkBuild(CvPlot& plot, BuildTypes build, std::map<std::string, int>& wrong)
{
	const ImprovementTypes improvement = plot.getImprovementType();
	const RouteTypes route = plot.getRouteType();
	const FeatureTypes feature = plot.getFeatureType();
	const int variety = plot.getFeatureVariety();
	const BonusTypes resource = plot.getBonusType();
	int promised[NUM_YIELD_TYPES], before[NUM_YIELD_TYPES];
	for (int y = 0; y < NUM_YIELD_TYPES; y++)
	{
		before[y] = plot.getYield((YieldTypes)y);
		CHECK_EQUAL(before[y], plot.calculateYieldWithBuild(NO_BUILD, (YieldTypes)y, plot.getOwner(), false));
		promised[y] = plot.getYieldWithBuild(build, (YieldTypes)y, false);
	}
	plot.changeBuildProgress(build, 1000000, plot.getTeam());
	builds++;
	for (int y = 0; y < NUM_YIELD_TYPES && plot.getBonusType() == resource; y++) // Mali's mines can find gold.
		if (promised[y] != plot.getYield((YieldTypes)y))
			wrong[std::string(GC.getCivilizationInfo(player(plot.getOwner()).getCivilizationType()).getType()) + " " + GC.getBuildInfo(build).getType() + " " + GC.getYieldInfo((YieldTypes)y).getType()
				+ ": before " + std::to_string(before[y]) + ", promised " + std::to_string(promised[y]) + ", got " + std::to_string(plot.getYield((YieldTypes)y))
				+ (improvement == NO_IMPROVEMENT ? "" : std::string(" ") + GC.getImprovementInfo(improvement).getType()) + (feature == NO_FEATURE ? "" : std::string(" ") + GC.getFeatureInfo(feature).getType())
				+ (plot.isRiver() ? " river" : "") + (plot.isHills() ? " hills" : "") + (plot.isLake() ? " lake" : plot.isWater() ? " sea" : "")]++;
	plot.setFeatureType(feature, variety);
	plot.setImprovementType(improvement);
	plot.setRouteType(route, true);
}

static void checkPromises(const char* era, int seed, int turns)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startGame(era, seed);
	playTurns(turns);
	builds = 0;
	std::map<std::string, int> wrong;
	for (int i = 0; i < 4; i++)
	{
		player(i).changeGoldenAgeTurns(-player(i).getGoldenAgeTurns());
		int loop;
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
			for (const char* building : {"BUILDING_LIGHTHOUSE", "BUILDING_LEVEE"}) // more from the sea and from rivers
				city->setNumRealBuilding((BuildingTypes)findType(building), 1);
	}
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getOwner() == NO_PLAYER || plot->getWorkingCity() == NULL || plot->isCity())
			continue;
		for (int build = 0; build < GC.getNumBuildInfos(); build++)
			if (GC.getBuildInfo((BuildTypes)build).getRoute() != NO_ROUTE ? !plot->isWater() && !plot->isImpassable() : player(plot->getOwner()).canBuild(plot, (BuildTypes)build))
				checkBuild(*plot, (BuildTypes)build, wrong);
	}
	for (const auto& entry : wrong)
		failTest(__FILE__, __LINE__, entry.first + " (" + std::to_string(entry.second) + " times)");
	CHECK(builds > 100);
}

TEST(worker_promises_in_an_ancient_game) { checkPromises("ERA_ANCIENT", 2, 40); }
TEST(worker_promises_in_a_medieval_game) { checkPromises("ERA_MEDIEVAL", 5, 5); }
TEST(worker_promises_in_a_modern_game) { checkPromises("ERA_MODERN", 8, 3); }
