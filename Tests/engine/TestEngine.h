#pragma once
// Stands in for the game's .exe, so that the DLL's code can run in an ordinary program.
#include "TestXml.h"
#include <functional>
#include <map>
#include "CvGameAI.h"
#include "CvInitCore.h"
#include "CvMap.h"
#include "CvPlayerAI.h"
#include "CvTeamAI.h"

namespace TestEngine
{
	// Loads the mod's XML through the DLL's own loader. xmlFolders: later folders win.
	void loadMod(const std::vector<std::string>& xmlFolders);

	// Starts a single player game on a small grassland map with water along one edge, with one player for each civilization.
	// The first player is human. Discards the previous game.
	void newGame(const std::vector<const char*>& civilizations, const char* startEra = "ERA_ANCIENT", int mapSize = 20, int seed = 1);

	// Error messages that the DLL wanted to show in a message box.
	const std::vector<std::string>& messages();
	const std::set<std::string>& missingXmlFiles();

	// Calls the function with every line that the AI writes to its log. NULL to stop.
	void onLog(std::function<void(const char*)> listener);

	// The DLL's FAsserts that failed and how often. Always empty without --asserts.
	const std::map<std::string, int>& failedAsserts();
}

// GC.getInfoTypeForString, but fails the test if the type doesn't exist.
int findType(const char* name);
template <class T> T type(const char* name) { return (T)findType(name); }
