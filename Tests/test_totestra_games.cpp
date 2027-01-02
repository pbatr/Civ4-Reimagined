// Simulated games on Totestra maps have to start like the real game. Otherwise their results say little about it.
#include "engine/WholeGame.h"
#include <cstdio>
#include <fstream>

namespace
{
	const int WIDTH = 64, HEIGHT = 36, PLAYERS = 8;

	struct Files
	{
		const std::string map = "totestra_test_" + std::to_string(::getpid()), resources = map + ".resources";
		~Files() { std::remove(map.c_str()); std::remove(resources.c_str()); }
	};

	int startX(int player) { return 8 + player % 4 * 16; }
	int startY(int player) { return 9 + player / 4 * 18; }

	// Everyone starts in a plain. There are hills exactly 5 plots away, and a peak next to the start.
	void writeMap(const std::string& path, const std::vector<std::string>& resources)
	{
		std::ofstream file(path);
		file << WIDTH << " " << HEIGHT << " 1 0 " << PLAYERS << "\n";
		for (int y = 0; y < HEIGHT; y++)
			for (int x = 0; x < WIDTH; x++)
			{
				const int dx = x % 16 - 8, dy = y % 18 - 9;
				const bool water = y == 0 || y == HEIGHT - 1;
				const PlotTypes kind = water ? PLOT_OCEAN : dx == 5 && abs(dy) < 5 ? PLOT_HILLS : dx == 1 && dy == 0 ? PLOT_PEAK : PLOT_LAND;
				file << kind << (water ? " TERRAIN_COAST" : " TERRAIN_GRASS") << " - 0 " << (resources.empty() ? "-" : resources[y * WIDTH + x]) << " 0 -1 0 -1\n";
			}
		for (int i = 0; i < PLAYERS; i++)
			file << startX(i) << " " << startY(i) << "\n";
	}

	std::vector<std::string> placeResources(const Files& files)
	{
		writeMap(files.map, {});
		placeTotestraResources(3, files.map.c_str(), files.resources.c_str());
		std::ifstream file(files.resources);
		std::vector<std::string> names;
		for (std::string name; file >> name;)
			names.push_back(name);
		return names;
	}

	bool isNear(const CvPlot* start, const char* resource)
	{
		for (int dx = -5; dx <= 5; dx++)
			for (int dy = -5; dy <= 5; dy++)
			{
				const CvPlot* plot = plotXY(start->getX(), start->getY(), dx, dy);
				if (plot && plot->getBonusType() == type<BonusTypes>(resource))
					return true;
			}
		return false;
	}
}

TEST(totestra_games_start_like_the_real_game)
{
	const Files files;
	std::vector<std::string> resources = placeResources(files);
	CHECK_EQUAL(WIDTH * HEIGHT, (int)resources.size());
	CHECK(std::count(resources.begin(), resources.end(), "-") < WIDTH * HEIGHT - 50);
	for (std::string& name : resources) // so that everybody needs some
		if (name == "BONUS_IRON" || name == "BONUS_COPPER" || name == "BONUS_OIL")
			name = "-";
	writeMap(files.map, resources);
	startTotestraGame("ERA_ANCIENT", 3, files.map.c_str());

	int rivers = 0, lakes = 0, peaks = 0, inactiveEvents = 0;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		rivers += plot->isNOfRiver() || plot->isWOfRiver();
		lakes += plot->isWater() && plot->getY() != 0 && plot->getY() != HEIGHT - 1;
	}
	// Totestra leaves these steps out.
	CHECK_EQUAL(0, rivers);
	CHECK_EQUAL(0, lakes);
	for (int i = 0; i < PLAYERS; i++)
	{
		peaks += GC.getMap().plot(startX(i) + 1, startY(i))->isPeak();
		const CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		CHECK_EQUAL(type<HandicapTypes>("HANDICAP_NOBLE"), player.getHandicapType()); // not the costs of a human player
		CHECK(isNear(player.getStartingPlot(), "BONUS_IRON"));
		CHECK(isNear(player.getStartingPlot(), "BONUS_COPPER"));
	}
	CHECK(peaks >= PLAYERS / 2); // The extras can replace some of them.
	CHECK_EQUAL(type<HandicapTypes>("HANDICAP_EMPEROR"), GC.getGame().getHandicapType());
	CHECK_EQUAL(type<GameSpeedTypes>("GAMESPEED_ONLINE"), GC.getGame().getGameSpeedType());
	CHECK(GC.getGame().isOption(GAMEOPTION_NO_TECH_TRADING));
	for (int i = 0; i < GC.getNumEventTriggerInfos(); i++)
		inactiveEvents += !GC.getGame().isEventActive((EventTriggerTypes)i);
	CHECK(inactiveEvents > 0);
	playTurns(5);
}

TEST(totestra_games_need_resources)
{
	const Files files;
	writeMap(files.map, {});
	std::string error;
	try
	{
		startTotestraGame("ERA_ANCIENT", 3, files.map.c_str());
	}
	catch (const std::exception& e)
	{
		error = e.what();
	}
	GC.getGame().setFinalInitialized(true);
	CHECK(error.find("no resources") != std::string::npos);
}
