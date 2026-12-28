#include "Testing.h"

// Global warming can turn land into sea while the game is running.
TEST(terrain_can_change_at_the_edges_of_the_map)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND"});
	CvMap& map = GC.getMap();
	for (int x = 0; x < map.getGridWidth(); x++)
	{
		for (int y : {0, map.getGridHeight() - 1})
		{
			map.plot(x, y)->setPlotType(PLOT_OCEAN);
			CHECK(map.plot(x, y)->isWater());
		}
	}
}

TEST(cities_notice_when_the_terrain_around_them_changes)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND"});
	CvCity* city = GET_PLAYER((PlayerTypes)0).initCity(5, 3, true, true);
	const int land = city->getNumPlotTypesInFatCross(PLOT_LAND);
	CHECK_EQUAL(0, city->getNumPlotTypesInFatCross(PLOT_OCEAN));
	GC.getMap().plot(5, 2)->setPlotType(PLOT_OCEAN);
	CHECK_EQUAL(1, city->getNumPlotTypesInFatCross(PLOT_OCEAN));
	CHECK_EQUAL(land - 1, city->getNumPlotTypesInFatCross(PLOT_LAND));
}

TEST(a_bonus_appears_at_the_edge_of_the_map)
{
	TestEngine::newGame({"CIVILIZATION_FRANCE"}, "ERA_ANCIENT", 20);
	CvCity* city = GET_PLAYER((PlayerTypes)0).initCity(2, 2, true, true);
	const BonusTypes iron = type<BonusTypes>("BONUS_IRON");
	for (int x = 0; x < 20; x++)
	{
		GC.getMap().plot(x, 0)->setBonusType(iron);
		GC.getMap().plot(x, 19)->setBonusType(iron);
	}
	CHECK_EQUAL(3, city->getNumBonusesInFatCross(iron));
}
