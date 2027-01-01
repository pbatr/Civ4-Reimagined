#include "engine/WholeGame.h"

// The game looks for good places for all civilizations, and changes the map around them a little.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct Access : CvGame
{
	static void assign(CvGame& game) { (game.*&Access::assignStartingPlots)(); }
	static void swap(CvGame& game) { (game.*&Access::assignStartingPlotLocationsWithBias)(); }
	static void swapForTeams(CvGame& game) { (game.*&Access::normalizeStartingPlotLocations)(); }
	static void addExtras(CvGame& game) { (game.*&Access::normalizeAddExtras)(); }
	static int score(CvGame& game, CvPlot* plot, CivilizationTypes civilization) { return (game.*&Access::calculateStartingPlotBiasScore)(plot, civilization); }
};

static void start(int players, int size, MapKind kind, int seed, const TestEngine::GameRules& rules = TestEngine::GameRules())
{
	std::vector<const char*> playable, civilizations;
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++)
		if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable())
			playable.push_back(GC.getCivilizationInfo((CivilizationTypes)i).getType());
	for (int i = 0; i < players; i++)
		civilizations.push_back(playable[(seed * 7 + i) % playable.size()]);
	TestEngine::newGame(civilizations, "ERA_ANCIENT", size, seed, rules);
	createMap(kind);
}

static void checkPositions(int players, const std::string& when)
{
	std::set<CvPlot*> places;
	for (int i = 0; i < players; i++)
	{
		CvPlot* plot = player(i).getStartingPlot();
		if (!plot)
			printf("%s: player %d has no starting position\n", when.c_str(), i);
		CHECK(plot);
		if (!plot)
			continue;
		CHECK(places.insert(plot).second);
		CHECK(!plot->isWater() && !plot->isPeak());
		for (int j = 0; j < i; j++)
			if (CvPlot* other = player(j).getStartingPlot())
				if (stepDistance(plot->getX(), plot->getY(), other->getX(), other->getY()) <= 2)
					printf("%s: players %d and %d start next to each other\n", when.c_str(), i, j);
	}
}

TEST(everybody_gets_a_place_to_start)
{
	for (int seed = 1; seed <= 6; seed++)
	{
		const int players = 2 + seed * 2;
		TestEngine::GameRules rules;
		rules.wrapsX = seed % 2 == 0;
		start(players, 28 + 4 * seed, seed % 3 ? ONE_CONTINENT : ISLANDS, seed, rules);
		const std::string when = "game " + std::to_string(seed);
		Access::assign(GC.getGame());
		checkPositions(players, when);
		GC.getGame().setInitialItems();
		checkPositions(players, when + " after changing the map");
		for (int i = 0; i < players; i++)
			CHECK(player(i).getNumUnits() > 0);
		GC.getGame().setAIAutoPlay(1000);
		playTurns(3);
		for (int i = 0; i < players; i++)
			CHECK_EQUAL(1, player(i).getNumCities());
	}
}

// Civilizations swap their places when both together like the new ones better.
TEST(civilizations_get_the_landscape_they_like)
{
	int improved = 0;
	for (int seed = 1; seed <= 5; seed++)
	{
		const int players = 10;
		start(players, 48, ONE_CONTINENT, seed);
		CvGame& game = GC.getGame();
		Access::assign(game);
		std::multiset<CvPlot*> before, after;
		int scoreBefore = 0, scoreAfter = 0;
		for (int i = 0; i < players; i++)
		{
			before.insert(player(i).getStartingPlot());
			scoreBefore += Access::score(game, player(i).getStartingPlot(), player(i).getCivilizationType());
		}
		Access::swap(game);
		for (int i = 0; i < players; i++)
		{
			after.insert(player(i).getStartingPlot());
			scoreAfter += Access::score(game, player(i).getStartingPlot(), player(i).getCivilizationType());
		}
		CHECK(before == after); // the same places, in another order
		checkPositions(players, "after swapping");
		CHECK(scoreAfter >= scoreBefore);
		improved += scoreAfter > scoreBefore;
	}
	CHECK(improved > 0);
}

static int distanceInTeams(int players)
{
	int sum = 0;
	for (int i = 0; i < players; i++)
		for (int j = 0; j < i; j++)
			if (player(i).getTeam() == player(j).getTeam())
				sum += GC.getMap().calculatePathDistance(player(i).getStartingPlot(), player(j).getStartingPlot());
	return sum;
}

TEST(members_of_a_team_start_near_each_other)
{
	for (int seed = 1; seed <= 3; seed++)
	{
		const int players = 8;
		TestEngine::GameRules rules;
		rules.playersPerTeam = 2;
		start(players, 44, ONE_CONTINENT, seed, rules);
		CvGame& game = GC.getGame();
		CHECK(game.isTeamGame());
		CHECK_EQUAL(player(0).getTeam(), player(1).getTeam());
		Access::assign(game);
		checkPositions(players, "teams");
		const int before = distanceInTeams(players);
		Access::swapForTeams(game);
		checkPositions(players, "teams after swapping");
		CHECK(distanceInTeams(players) <= before);
	}
}

TEST(the_ai_plays_in_teams)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	startGame("ERA_MEDIEVAL", 4, ONE_CONTINENT, rules);
	CHECK(GC.getGame().isTeamGame());
	checkTotals("at the start");
	playTurns(25);
	checkTotals("at the end");
	showExplanations();
}

// In multiplayer games, first the humans and then the computers get their places.
TEST(everybody_gets_a_place_in_a_multiplayer_game)
{
	for (int seed = 1; seed <= 4; seed++)
	{
		const int players = 8;
		start(players, 44, seed % 2 ? ONE_CONTINENT : ISLANDS, seed);
		for (const int human : {3, 7}) // in addition to the first player
			GC.getInitCore().setSlotStatus((PlayerTypes)human, SS_TAKEN);
		GC.getInitCore().setType(GAME_MP_NEW);
		CHECK(GC.getGame().isGameMultiPlayer());
		CHECK(player(7).isHuman() && !player(1).isHuman());
		Access::assign(GC.getGame());
		checkPositions(players, "multiplayer game " + std::to_string(seed));
		GC.getInitCore().setType(GAME_SP_NEW);
	}
}

// Whoever starts on a small island gets more of the additional resources on land, where there are only a few places for them.
TEST(small_islands_get_resources_on_land)
{
	int water = 0, land = 0;
	for (int seed = 1; seed <= 30; seed++)
	{
		TestEngine::newGame({"CIVILIZATION_FRANCE", "CIVILIZATION_BABYLON", "CIVILIZATION_MALI", "CIVILIZATION_ENGLAND"}, "ERA_ANCIENT", 28, seed);
		CvMap& map = GC.getMap();
		for (int i = 0; i < map.numPlots(); i++)
		{
			CvPlot* plot = map.plotByIndex(i);
			const int dx = plot->getX() % 14 - 7, dy = plot->getY() % 14 - 7, distance = std::abs(dx) + std::abs(dy);
			const bool island = distance <= 1 || (distance == 2 && dx >= 0);
			plot->setPlotType(island ? PLOT_LAND : PLOT_OCEAN, false, false);
			plot->setTerrainType(type<TerrainTypes>(island ? "TERRAIN_GRASS" : distance <= 3 ? "TERRAIN_COAST" : "TERRAIN_OCEAN"), false, false);
		}
		map.recalculateAreas();
		for (int i = 0; i < 4; i++)
			player(i).setStartingPlot(map.plot(i % 2 * 14 + 7, i / 2 * 14 + 7), true);
		// The first player has a lot of food, so the others need help.
		int fields = 0;
		for (int i = 1; i < NUM_CITY_PLOTS && fields < 6; i++)
			if (CvPlot* plot = plotCity(7, 7, i))
				if (!plot->isWater())
					plot->setBonusType(type<BonusTypes>(fields++ % 2 ? "BONUS_WHEAT" : "BONUS_CORN"));
		CHECK_EQUAL(6, fields);
		Access::addExtras(GC.getGame());
		for (int i = 1; i < 4; i++)
			for (int j = 1; j < NUM_CITY_PLOTS; j++)
				if (const CvPlot* plot = plotCity(player(i).getStartingPlot()->getX(), player(i).getStartingPlot()->getY(), j))
					if (plot->getBonusType() != NO_BONUS)
						(plot->isWater() ? water : land)++;
	}
	CHECK(water > 50);
	CHECK(land > water * 3 / 2);
}
