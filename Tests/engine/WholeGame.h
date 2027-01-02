#pragma once
#include "Testing.h"
#include "MemoryStream.h"

enum MapKind { ONE_CONTINENT, ISLANDS };

// Changes the map of a new game to a random one with rivers, forests and resources.
// ISLANDS: every civilization has an island of its own, and there are small free islands.
void createMap(MapKind mapKind);

// Starts a game of four AI civilizations on a random map. The seed decides which ones.
void startGame(const char* startEra, int seed, MapKind mapKind = ONE_CONTINENT, const TestEngine::GameRules& rules = TestEngine::GameRules());
// The same with up to 32 civilizations on a larger map
void startCrowdedGame(const char* startEra, int seed, int players, MapKind mapKind = ONE_CONTINENT, const TestEngine::GameRules& rules = TestEngine::GameRules());
// The same on a map that Tests/mapscripts/make_map.py has made with the game's own Totestra script. At Emperor difficulty and Online speed, without trading technologies.
void startTotestraGame(const char* startEra, int seed, const char* mapFile);
// Makes resources for a map without them, as the DLL does before the map script chooses the starting positions. Writes one name for each plot, or -.
void placeTotestraResources(int seed, const char* mapFile, const char* resultFile);
// Roads everywhere, and everybody knows the whole world and each other. All wars end.
void connectEverybody();
void playTurns(int turns);
void preventBankruptcy(int gold = 500); // Small test empires can't always pay for their cities and units.

// The parts of a saved game, so that a difference in one of them doesn't hide the others.
struct SavedGame
{
	MemoryStream setup, statistics, game, map, teams[MAX_TEAMS], players[MAX_PLAYERS];
};

void saveGame(SavedGame& saved);
void loadGame(SavedGame& saved);
std::vector<std::string> findDifferences(const SavedGame& expected, const SavedGame& actual);
void checkEqual(const SavedGame& expected, const SavedGame& actual, const std::string& when);

// Recounts every player's cities, units, buildings and so on, and fails if the DLL has kept a different total.
void checkTotals(const std::string& when);

// Ranks of cities (for example the third largest city) are only calculated when something asks for them.
void calculateCityRanks();

// Shows every text that explains a number by its parts. The DLL's own checks compare the sum of the parts with the number.
void showExplanations();
