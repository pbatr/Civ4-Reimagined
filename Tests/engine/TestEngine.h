#pragma once
// Stands in for the game's .exe, so that the DLL's code can run in an ordinary program.
#include "TestXml.h"
#include "CvGameAI.h"
#include "CvInitCore.h"
#include "CvDiploParameters.h"
#include "CvMap.h"
#include "CvMessageData.h"
#include "CvPopupInfo.h"
#include "CvPlayerAI.h"
#include "CvTeamAI.h"
#include <deque>
#include <functional>
#include <map>
#include <memory>

namespace TestEngine
{
	// Loads the mod's XML through the DLL's own loader. xmlFolders: later folders win.
	void loadMod(const std::vector<std::string>& xmlFolders);

	// Starts a single player game on a small grassland map with water along one edge, with one player for each civilization.
	// The first player is human. Discards the previous game.
	void newGame(const std::vector<const char*>& civilizations, const char* startEra = "ERA_ANCIENT", int mapSize = 20, int seed = 1);

	// What the player has selected and which keys the player holds down
	struct UserInterface
	{
		CvUnit* unit = NULL;
		CvCity* city = NULL;
		bool shift = false, ctrl = false, alt = false;
		bool bugOptions = false; // all options of the BUG mod are on
		bool cheats = false; // the debug mode, where texts also show what the AI thinks
		PlayerTypes diplomacy = NO_PLAYER; // who the player talks to

		// See HumanPlayer.h. Without it, orders and popups are ignored.
		bool plays = false;
		InterfaceModeTypes mode = INTERFACEMODE_SELECTION;
		std::deque<std::unique_ptr<CvMessageData>> orders;
		std::deque<std::unique_ptr<CvPopupInfo>> popups;
		std::deque<std::unique_ptr<CvDiploParameters>> contacts; // AI players who want to talk
		std::vector<int> buttons; // of the popup that is shown
		bool advancedStart = false;
		int markedPlots = 0; // circles and colors on the map
	};
	UserInterface& userInterface();

	// Error messages that the DLL wanted to show in a message box.
	const std::vector<std::string>& messages();
	const std::set<std::string>& missingXmlFiles();
	// Texts that expect a text but got a number
	const std::set<std::string>& textProblems();

	// Calls the function with every line that the AI writes to its log. NULL to stop.
	void onLog(std::function<void(const char*)> listener);

	// The DLL's FAsserts that failed and how often. Always empty without --asserts.
	const std::map<std::string, int>& failedAsserts();
}

// GC.getInfoTypeForString, but fails the test if the type doesn't exist.
int findType(const char* name);
template <class T> T type(const char* name) { return (T)findType(name); }
