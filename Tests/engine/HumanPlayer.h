#pragma once
#include "WholeGame.h"
#include "CvDLLWidgetData.h"

// What the other computers of a multiplayer game notice: orders that arrive and the clock.
struct NetworkEvent
{
	int order; // kind of order, or -1 when only the clock goes on
	MemoryStream data;
	int selectedUnit; // of the player who gave the order, or -1
	std::vector<long long> state; // some numbers that have to be the same on every computer afterwards
};

// Does on another computer what the recorded one did. Stops at the first difference and returns what caused it.
std::string replayNetworkEvents(const std::vector<NetworkEvent>& events);

// Sets each personal option at random: stack attack, quick combat, showing the moves of others, automatic promotions...
void chooseOptions(CvPlayer& player, int seed);

// The defender and somebody they are at war with get random units near the defender's cities.
void startInvasion(CvPlayer& defender, int units, int seed);

// Plays like a human player who clicks on random buttons: gives orders to units and cities, and answers popups.
// Orders arrive like in multiplayer: as messages that are sent and read again.
class HumanPlayer
{
public:
	explicit HumanPlayer(int seed, std::vector<NetworkEvent>* recording = NULL);
	~HumanPlayer();

	// buttonsPerTurn: clicks on buttons of the screen (see Buttons.h), in addition to orders for units and cities
	void playTurns(int turns, int clicksPerTurn, int buttonsPerTurn = 0);
	void giveOrders(int clicks, int buttons = 0);
	void passTurn(); // until somebody else sits at the same computer

	void clickForUnit(CvUnit* unit);
	void selectStack(CvUnit* head);
	bool canClick(CvUnit* unit, int action); // Is there a button for the action?
	void click(CvUnit* unit, int action);
	void clickForCity(CvCity* city);
	void clickForPlayer();
	void clickSomeButton();
	bool canClickButton(const CvWidgetDataStruct& button); // for the selected city
	void clickButton(CvWidgetDataStruct button, bool rightClick);
	int answerPopup(int answer = -1); // -1: a random answer. Returns the number of possible answers.
	void executeOrders();

	std::map<std::string, int> done; // what the player did, and how often

private:
	void waitForTurn();
	void endTurn();
	void updateGame();
	int random(int count) { return count > 0 ? (int)numbers.get((unsigned short)count, "human") : 0; }
	CvPlot* randomPlotNear(const CvPlot* plot);
	CvPlot* enemyNear(const CvUnit* unit);

	std::vector<NetworkEvent>* recording;
	CvPlayerAI& player;
	CvRandom numbers;
};
