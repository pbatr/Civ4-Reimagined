// With "Require Complete Kills", players without any city stay in the game as long as they have a unit. Nothing may be divided
// by their number of cities or citizens then.
#include "engine/HumanPlayer.h"

static void loseAllCities(PlayerTypes id, const char* unit)
{
	CvPlayerAI& player = GET_PLAYER(id);
	CvPlot* home = player.getCapitalCity()->plot();
	int loop;
	for (CvUnit* settler = player.firstUnit(&loop); settler; settler = player.nextUnit(&loop))
		if (settler->isFound())
			settler->kill(false); // or they would soon have a city again
	player.killCities();
	for (int i = 0; i < 4; i++)
		player.initUnit(type<UnitTypes>(unit), home->getX(), home->getY());
	CHECK_EQUAL(0, player.getNumCities());
	CHECK_EQUAL(0, player.getTotalPopulation());
	CHECK(player.isAlive());
}

static void playWithoutCities(const char* era, int seed, const char* unit, int first, int last, int turns)
{
	TestEngine::GameRules rules;
	rules.options.push_back(GAMEOPTION_COMPLETE_KILLS);
	startGame(era, seed, ONE_CONTINENT, rules);
	playTurns(5);
	connectEverybody();
	for (int i = first; i <= last; i++)
		loseAllCities((PlayerTypes)i, unit);
	checkTotals("after the loss of the cities");
	showExplanations();
	for (int turn = 0; turn < turns; turn++)
	{
		preventBankruptcy();
		playTurns(1);
		if (turn % 5 == 0)
			showExplanations();
	}
	checkTotals("later");
}

TEST(ai_without_cities_in_an_ancient_game) { playWithoutCities("ERA_ANCIENT", 1, "UNIT_WARRIOR", 1, 1, 15); }
TEST(ai_without_cities_in_a_renaissance_game) { playWithoutCities("ERA_RENAISSANCE", 2, "UNIT_MUSKETMAN", 1, 2, 12); }
TEST(ai_without_cities_in_a_modern_game) { playWithoutCities("ERA_MODERN", 3, "UNIT_INFANTRY", 2, 3, 8); }
TEST(human_player_without_cities) { playWithoutCities("ERA_MEDIEVAL", 4, "UNIT_PIKEMAN", 0, 0, 10); }

// Everybody only has units, as at the beginning, but with all technologies of the era.
TEST(nobody_has_a_city) { playWithoutCities("ERA_INDUSTRIAL", 5, "UNIT_RIFLEMAN", 0, 3, 5); }

// The AI also estimates the finances of human players who spend much on culture. Without any commerce, that was a division by zero.
TEST(human_player_without_cities_who_spent_much_on_culture)
{
	TestEngine::GameRules rules;
	rules.options.push_back(GAMEOPTION_COMPLETE_KILLS);
	startGame("ERA_MEDIEVAL", 6, ONE_CONTINENT, rules);
	playTurns(5);
	HumanPlayer human(6);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	player.setCommercePercent(COMMERCE_CULTURE, 60);
	loseAllCities((PlayerTypes)0, "UNIT_PIKEMAN");
	CHECK(player.getCommercePercent(COMMERCE_CULTURE) >= 40);
	CHECK_EQUAL(0, player.calculateTotalYield(YIELD_COMMERCE));
	player.AI_updateCommerceWeights();
	human.playTurns(2, 0);
	CHECK(player.isAlive());
}
