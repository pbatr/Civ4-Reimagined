#include "engine/WholeGame.h"

// Every way to win except the space race, which has its own tests: just before the goal nobody wins, at the goal the right team does.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct Access : CvGame
{
	static void test(CvGame& game) { (game.*static_cast<void (CvGame::*)()>(&Access::testVictory))(); }
	static void setVote(CvGame& game, VoteTypes vote, PlayerVoteTypes outcome)
	{
		VoteTriggeredData data;
		data.kVoteOption.eVote = vote;
		(game.*&Access::setVoteOutcome)(data, outcome);
	}
};

static void skipFirstTurns()
{
	while (GC.getGame().getElapsedGameTurns() <= 10) // Nobody can win earlier.
		GC.getGame().incrementElapsedGameTurns();
}

// Only this victory is possible.
static VictoryTypes start(const char* name, int seed = 2, const char* era = "ERA_RENAISSANCE")
{
	startGame(era, seed);
	playTurns(2);
	skipFirstTurns();
	for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		GC.getInitCore().setVictory((VictoryTypes)i, false);
	GC.getInitCore().setVictory(type<VictoryTypes>(name), true);
	return type<VictoryTypes>(name);
}

static void checkNoWinner()
{
	Access::test(GC.getGame());
	CHECK_EQUAL((int)GC.getGame().getVictory(), (int)NO_VICTORY);
	CHECK_EQUAL((int)GC.getGame().getWinner(), (int)NO_TEAM);
}

static void checkWinner(int id, VictoryTypes victory)
{
	Access::test(GC.getGame());
	CHECK_EQUAL((int)GC.getGame().getVictory(), (int)victory);
	CHECK_EQUAL((int)GC.getGame().getWinner(), id);
}

TEST(the_highest_score_wins_at_the_end)
{
	const VictoryTypes victory = start("VICTORY_TIME");
	CvGame& game = GC.getGame();
	player(1).getCapitalCity()->changePopulation(5);
	game.setMaxTurns(game.getElapsedGameTurns() + 1);
	checkNoWinner();
	game.setMaxTurns(game.getElapsedGameTurns());
	checkWinner(1, victory);
	for (int i = 0; i < 4; i++)
		CHECK(i == 1 || game.getTeamScore((TeamTypes)i) < game.getTeamScore((TeamTypes)1));
}

TEST(legendary_cities_win)
{
	const VictoryTypes victory = start("VICTORY_CULTURAL");
	const int needed = GC.getVictoryInfo(victory).getNumCultureCities();
	const int legendary = CvCity::getCultureThreshold((CultureLevelTypes)GC.getVictoryInfo(victory).getCityCulture());
	std::vector<CvCity*> cities;
	int loop;
	for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop))
		cities.push_back(city);
	for (int i = 0; i < GC.getMap().numPlots() && (int)cities.size() < needed; i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isWater() && !plot->isPeak() && !plot->isOwned() && player(1).canFound(plot->getX(), plot->getY()))
			cities.push_back(player(1).initCity(plot->getX(), plot->getY(), false, false));
	}
	CHECK((int)cities.size() >= needed);
	for (int i = 0; i < needed; i++)
	{
		cities[i]->setCulture(PlayerTypes(1), legendary - 1, false, true);
		checkNoWinner();
		cities[i]->setCulture(PlayerTypes(1), legendary, false, true);
		if (i < needed - 1)
			checkNoWinner();
	}
	checkWinner(1, victory);
}

TEST(the_last_one_with_cities_wins)
{
	const VictoryTypes victory = start("VICTORY_CONQUEST");
	for (int i = 0; i < 4; i++)
	{
		if (i == 1)
			continue;
		checkNoWinner();
		if (i == 3) // A vassal may keep its cities.
			team(3).setVassal((TeamTypes)1, true, true);
		else
			player(i).killCities();
	}
	checkWinner(1, victory);
}

TEST(land_and_population_win_together)
{
	const VictoryTypes victory = start("VICTORY_DOMINATION");
	CvGame& game = GC.getGame();
	const int land = game.getAdjustedLandPercent(victory);
	CHECK_EQUAL(land, std::max(65 - 2 * game.countCivTeamsEverAlive(), 25));
	int owned = team(1).getTotalLand();
	for (int i = 0; i < GC.getMap().numPlots() && 100 * owned < land * GC.getMap().getLandPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->isWater() || plot->isOwned())
			continue;
		checkNoWinner();
		plot->setOwner((PlayerTypes)1, false, false);
		CHECK_EQUAL(team(1).getTotalLand(), ++owned);
	}
	CHECK(100 * owned >= land * GC.getMap().getLandPlots());
	// 20 percentage points more people than the second
	CvCity* city = player(1).getCapitalCity();
	while (100 * team(1).getTotalPopulation() < game.getAdjustedPopulationPercent(victory) * game.getTotalPopulation())
	{
		checkNoWinner();
		city->changePopulation(1);
	}
	int second = 0;
	for (int i = 0; i < 4; i++)
		if (i != 1)
			second = std::max(second, team(i).getTotalPopulation());
	CHECK(100 * (team(1).getTotalPopulation() - second) >= 19 * game.getTotalPopulation());
	checkWinner(1, victory);
}

TEST(a_vote_wins)
{
	const VictoryTypes victory = start("VICTORY_DIPLOMATIC", 2, "ERA_MODERN");
	int votes = 0;
	for (int i = 0; i < GC.getNumVoteInfos(); i++)
	{
		if (!GC.getVoteInfo((VoteTypes)i).isVictory())
			continue;
		votes++;
		start("VICTORY_DIPLOMATIC", 2, "ERA_MODERN");
		checkNoWinner();
		Access::setVote(GC.getGame(), (VoteTypes)i, (PlayerVoteTypes)2);
		checkWinner(2, victory);
	}
	CHECK_EQUAL(votes, 2); // United Nations and Apostolic Palace
}

TEST(no_victory_after_the_game_is_won)
{
	const VictoryTypes victory = start("VICTORY_CONQUEST");
	GC.getInitCore().setVictory(type<VictoryTypes>("VICTORY_TIME"), true);
	for (int i = 0; i < 4; i++)
		if (i != 1)
			player(i).killCities();
	checkWinner(1, victory);
	GC.getGame().setMaxTurns(1);
	checkWinner(1, victory);
}

// With the same score, nobody has won yet, so the game goes on until somebody is ahead.
TEST(the_game_goes_on_with_the_same_score_at_the_end)
{
	for (const bool allVictories : {false, true})
	{
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME"});
		player(0).found(4, 10);
		player(1).found(14, 10);
		const VictoryTypes victory = type<VictoryTypes>("VICTORY_TIME");
		for (int i = 0; i < GC.getNumVictoryInfos(); i++)
			GC.getInitCore().setVictory((VictoryTypes)i, allVictories || i == victory);
		CvGame& game = GC.getGame();
		skipFirstTurns();
		game.setMaxTurns(game.getElapsedGameTurns());
		checkNoWinner();
		CHECK_EQUAL(game.getTeamScore((TeamTypes)0), game.getTeamScore((TeamTypes)1));
		CHECK_EQUAL((int)GAMESTATE_ON, (int)game.getGameState());
		player(1).getCapitalCity()->changePopulation(3);
		checkWinner(1, victory);
	}
}

// Without the victory by score, the game just ends.
TEST(the_game_ends_after_the_last_turn)
{
	start("VICTORY_CONQUEST");
	CvGame& game = GC.getGame();
	game.setMaxTurns(game.getElapsedGameTurns() + 1);
	checkNoWinner();
	CHECK_EQUAL((int)GAMESTATE_ON, (int)game.getGameState());
	game.setMaxTurns(game.getElapsedGameTurns());
	checkNoWinner();
	CHECK_EQUAL((int)(game.getAIAutoPlay() > 0 ? GAMESTATE_EXTENDED : GAMESTATE_OVER), (int)game.getGameState()); // Without people, it goes on.
}

TEST(the_first_to_reach_the_target_score_wins)
{
	const VictoryTypes victory = start("VICTORY_SCORE");
	CvGame& game = GC.getGame();
	checkNoWinner(); // no target
	player(2).getCapitalCity()->changePopulation(8);
	game.updateScore(true);
	const int score = game.getTeamScore((TeamTypes)2);
	for (int i = 0; i < 4; i++)
		CHECK(i == 2 || game.getTeamScore((TeamTypes)i) < score);
	game.setTargetScore(score + 1);
	checkNoWinner();
	game.setTargetScore(score);
	checkWinner(2, victory);
}

// In the first turns, some may already have a city while others still look for a good place. That isn't a conquest yet.
TEST(nobody_wins_while_others_look_for_a_place)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME"});
	player(0).found(4, 10);
	player(1).initUnit(type<UnitTypes>("UNIT_SETTLER"), 14, 10);
	CvGame& game = GC.getGame();
	while (game.getElapsedGameTurns() < 10)
	{
		game.incrementElapsedGameTurns();
		checkNoWinner();
	}
	skipFirstTurns();
	checkWinner(0, type<VictoryTypes>("VICTORY_CONQUEST"));
}
