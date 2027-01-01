#include "engine/WholeGame.h"

// In the WorldBuilder, land can become sea and the other way round at any time. Everything has to be right afterwards.

static void countPlots(const std::string& when)
{
	CvMap& map = GC.getMap();
	int land = 0, owned = 0;
	std::vector<int> resources(GC.getNumBonusInfos()), onLand(GC.getNumBonusInfos());
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot& plot = *map.plotByIndex(i);
		land += !plot.isWater();
		owned += plot.isOwned();
		if (plot.getBonusType() != NO_BONUS)
		{
			resources[plot.getBonusType()]++;
			onLand[plot.getBonusType()] += !plot.isWater();
		}
		CHECK_EQUAL(plot.isWater(), plot.area()->isWater());
	}
	const bool right = land == map.getLandPlots() && owned == map.getOwnedPlots();
	if (!right)
		failTest(__FILE__, __LINE__, when + ": " + std::to_string(map.getLandPlots()) + " plots of land instead of " + std::to_string(land) + ", " + std::to_string(map.getOwnedPlots()) + " owned plots instead of " + std::to_string(owned));
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
	{
		CHECK_EQUAL(resources[i], map.getNumBonuses((BonusTypes)i));
		CHECK_EQUAL(onLand[i], map.getNumBonusesOnLand((BonusTypes)i));
	}
}

static void changeMap(const char* era, int seed, MapKind kind, int changes)
{
	startGame(era, seed, kind);
	playTurns(4);
	CvMap& map = GC.getMap();
	CvRandom dice;
	dice.init(seed);
	for (int round = 0; round < 6; round++)
	{
		for (int i = 0; i < changes; i++)
		{
			CvPlot* plot = map.plotByIndex(dice.get((unsigned short)map.numPlots()));
			if (plot->isCity())
				continue;
			const PlotTypes kinds[] = {PLOT_OCEAN, PLOT_LAND, PLOT_HILLS, PLOT_PEAK, PLOT_OCEAN, PLOT_LAND};
			plot->setPlotType(kinds[dice.get(6)], true, true);
		}
		for (int i = 0; i < MAX_TEAMS; i++) // The AI has no plans for new continents before its next turn.
			if (GET_TEAM((TeamTypes)i).isAlive())
				GET_TEAM((TeamTypes)i).AI_updateAreaStragies(false);
		checkTotals("after changes of the map, round " + std::to_string(round));
		countPlots("after changes of the map");
		playTurns(2);
		checkTotals("two turns later, round " + std::to_string(round));
		countPlots("two turns later");
	}
}

TEST(land_and_sea_can_change_in_a_renaissance_game) { changeMap("ERA_RENAISSANCE", 3, ONE_CONTINENT, 25); }
TEST(land_and_sea_can_change_in_a_modern_game) { changeMap("ERA_MODERN", 4, ISLANDS, 25); }

TEST(saved_games_know_the_changed_map)
{
	changeMap("ERA_RENAISSANCE", 5, ISLANDS, 40);
	SavedGame middle, first, second;
	saveGame(middle);
	playTurns(4);
	saveGame(first);
	loadGame(middle);
	checkTotals("after loading a changed map");
	playTurns(4);
	saveGame(second);
	checkEqual(first, second, "a loaded game with a changed map");
}
