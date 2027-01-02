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
#include <memory>
#include <set>

namespace TestEngine
{
	// Loads the mod's XML through the DLL's own loader. xmlFolders: later folders win.
	void loadMod(const std::vector<std::string>& xmlFolders);

	// What players choose before a game starts
	struct GameRules
	{
		const char* speed = "GAMESPEED_NORMAL";
		const char* handicap = "HANDICAP_NOBLE"; // AI players always have AI_HANDICAP for their own costs and get their bonuses from the difficulty of the game.
		bool onlyAI = false; // The first player is an AI player too.
		const char* worldSize = "WORLDSIZE_STANDARD";
		std::vector<GameOptionTypes> options;
		int leader = 0; // the first or a later one of the civilization
		int width = 0, height = 0; // 0: as large as the test wants
		bool wrapsX = false, wrapsY = false; // Units that leave the map on one side come back on the other one, like on most maps.
		int playersPerTeam = 1;
		int teamDistance = 1; // 3: the first teams have the numbers 0, 3 and 6. Usually, players and their teams have the same number.
		int playerDistance = 1; // 3: the first players have the numbers 0, 3 and 6, with closed slots in between.

		static GameRules random(int seed);
		std::string describe() const;
	};

	// Starts a single player game on a small grassland map with water along one edge, with one player for each civilization.
	// The first player is human. Discards the previous game.
	// With ALL_RULES=<number>, every test gets the same random rules. Many tests then fail because they expect the normal rules,
	// but explanations and forecasts, for example, always have to be right.
	void newGame(const std::vector<const char*>& civilizations, const char* startEra = "ERA_ANCIENT", int mapSize = 20, int seed = 1,
		const GameRules& rules = GameRules());

	// What the player has selected and which keys the player holds down
	struct UserInterface
	{
		CvUnit* unit = NULL;
		CvCity* city = NULL;
		bool shift = false, ctrl = false, alt = false;
		// The answer for number options of the BUG mod. Yes/no options are off for 0 and on for the others, but with 2, every fifth answer is no.
		int bugOptions = 0;
		int bugQuestions = 0;
		bool cheats = false; // the debug mode, where texts also show what the AI thinks
		PlayerTypes diplomacy = NO_PLAYER; // who the player talks to

		// See HumanPlayer.h. Without it, orders and popups are ignored.
		bool plays = false;
		InterfaceModeTypes mode = INTERFACEMODE_SELECTION;
		std::deque<std::unique_ptr<CvMessageData>> orders;
		std::deque<std::unique_ptr<CvPopupInfo>> popups;
		std::deque<std::unique_ptr<CvDiploParameters>> contacts; // AI players who want to talk
		std::vector<int> buttons; // of the popup that is shown
		std::vector<std::wstring> buttonTexts;
		bool advancedStart = false;
		int markedPlots = 0; // circles and colors on the map
		std::vector<std::wstring> news; // messages at the top of the screen
	};
	UserInterface& userInterface();
	// The Python functions for random events that answer yes. All others answer no. A new game empties the list.
	std::set<std::string>& fulfilledConditions();
	// Stands in for the functions of the map script. Returns true if the script does a step itself, so that the DLL doesn't do it. A new game removes it.
	extern std::function<bool(const std::string& function)> mapScript;
	// Selects a unit and a city of the active player, another one each turn. In a real game, something is always selected.
	void selectSomething();

	// Calls the function with every line that the AI writes to its log. NULL to stop.
	void onLog(std::function<void(const char*)> listener);
	void onText(std::function<void(const std::wstring&)> listener); // for every text that the DLL looks up. NULL: nobody listens

	// Error messages that the DLL wanted to show in a message box.
	const std::vector<std::string>& messages();
	const std::set<std::string>& missingXmlFiles();
	// For texts of the base game, which aren't available here
	void addText(const char* tag, const wchar_t* text);
	// Texts that expect a text but got a number
	const std::set<std::string>& textProblems();
}

// GC.getInfoTypeForString, but fails the test if the type doesn't exist.
int findType(const char* name);
template <class T> T type(const char* name) { return (T)findType(name); }
