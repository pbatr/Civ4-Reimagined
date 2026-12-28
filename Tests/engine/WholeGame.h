#pragma once
#include "Testing.h"
#include "MemoryStream.h"

// Starts a game of four AI civilizations on a random map. The seed decides which ones.
void startGame(const char* startEra, int seed);
void playTurns(int turns);

// The parts of a saved game, so that a difference in one of them doesn't hide the others.
struct SavedGame
{
	MemoryStream setup, statistics, game, map, teams[MAX_TEAMS], players[MAX_PLAYERS];
};

void saveGame(SavedGame& saved);
void loadGame(SavedGame& saved);
void checkEqual(const SavedGame& expected, const SavedGame& actual, const std::string& when);
