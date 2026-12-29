#pragma once
#include "WholeGame.h"
#include "CvDLLWidgetData.h"

// Plays like a human player who clicks on random buttons: gives orders to units and cities, and answers popups.
// Orders arrive like in multiplayer: as messages that are sent and read again.
class HumanPlayer
{
public:
	explicit HumanPlayer(int seed);
	~HumanPlayer();

	void playTurns(int turns, int clicksPerTurn);

	void clickForUnit(CvUnit* unit);
	bool canClick(CvUnit* unit, int action); // Is there a button for the action?
	void click(CvUnit* unit, int action);
	void clickForCity(CvCity* city);
	void clickForPlayer();
	void clickButton(CvWidgetDataStruct button, bool rightClick);
	int answerPopup(int answer = -1); // -1: a random answer. Returns the number of possible answers.
	void executeOrders();

	std::map<std::string, int> done; // what the player did, and how often

private:
	void waitForTurn();
	void endTurn();
	int random(int count) { return count > 0 ? (int)numbers.get((unsigned short)count, "human") : 0; }
	CvPlot* randomPlotNear(const CvPlot* plot);

	CvPlayerAI& player;
	CvRandom numbers;
};
