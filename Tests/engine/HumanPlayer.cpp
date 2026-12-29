#include "HumanPlayer.h"
#include "CvDLLButtonPopup.h"
#include "CvMessageControl.h"
#include "CvPopupReturn.h"

static TestEngine::UserInterface& user() { return TestEngine::userInterface(); }

HumanPlayer::HumanPlayer(int seed) : player(GET_PLAYER(GC.getGame().getActivePlayer()))
{
	numbers.init(seed);
	GC.getGame().setAIAutoPlay(0);
	user().plays = true;
	waitForTurn();
}

HumanPlayer::~HumanPlayer()
{
	user() = TestEngine::UserInterface();
	GC.getGame().setAIAutoPlay(10000);
}

void HumanPlayer::waitForTurn()
{
	for (int i = 0; i < 300 && player.isAlive() && !player.isTurnActive() && GC.getGame().getGameState() == GAMESTATE_ON; i++)
		GC.getGame().update();
	CHECK(player.isTurnActive() || !player.isAlive() || GC.getGame().getGameState() != GAMESTATE_ON);
}

void HumanPlayer::executeOrders()
{
	for (int i = 0; i < 1000 && !(user().orders.empty() && user().popups.empty()); i++)
	{
		if (user().orders.empty())
		{
			answerPopup();
			continue;
		}
		const std::unique_ptr<CvMessageData> sent = std::move(user().orders.front());
		user().orders.pop_front();
		MemoryStream stream;
		sent->PutInBuffer(&stream);
		stream.Rewind();
		const std::unique_ptr<CvMessageData> received(CvMessageData::createMessage(sent->getType()));
		received->SetFromBuffer(&stream);
		received->Execute();
		done["order " + std::to_string(sent->getType())]++;
		if (user().unit)
			user().unit->getGroup()->doDelayedDeath();
	}
}

int HumanPlayer::answerPopup(int answer)
{
	const std::unique_ptr<CvPopupInfo> info = std::move(user().popups.front());
	user().popups.pop_front();
	if (info->getButtonPopupType() == BUTTONPOPUP_CONFIRM_MENU || info->getButtonPopupType() == BUTTONPOPUP_MAIN_MENU)
		return 0; // for example to end the game
	int notUsed;
	CvPopup* popup = (CvPopup*)&notUsed; // the DLL only passes it on
	user().buttons.clear();
	if (!CvDLLButtonPopup::getInstance().launchButtonPopup(popup, *info))
		return 0;
	done["popup " + std::to_string(info->getButtonPopupType())]++;
	const int count = std::max(1, (int)user().buttons.size());
	if (answer == -1)
		answer = random(count);
	const int button = user().buttons.empty() ? 0 : user().buttons.at(answer);
	PopupReturn result;
	result.setButtonClicked(button);
	result.setSelectedRadioButton(button);
	for (int i = 0; i < 8; i++)
	{
		result.setEditBoxString(L"typed text", i);
		result.setCheckboxBitfield(0, i);
	}
	CvDLLButtonPopup::getInstance().OnOkClicked(popup, &result, *info);
	return count;
}

CvPlot* HumanPlayer::randomPlotNear(const CvPlot* plot)
{
	return plotXY(plot->getX(), plot->getY(), random(9) - 4, random(9) - 4);
}

bool HumanPlayer::canClick(CvUnit* unit, int action)
{
	user().unit = unit;
	const bool result = GC.getActionInfo(action).isVisible() && GC.getGame().canHandleAction(action);
	user().unit = NULL;
	return result;
}

void HumanPlayer::click(CvUnit* unit, int action)
{
	user().unit = unit;
	user().mode = INTERFACEMODE_SELECTION;
	done[GC.getActionInfo(action).getType()]++;
	GC.getGame().handleAction(action);
	const InterfaceModeTypes mode = user().mode;
	if (mode != INTERFACEMODE_SELECTION && user().unit && GC.getInterfaceModeInfo(mode).getMissionType() != NO_MISSION)
		for (int i = 0; i < 40; i++)
		{
			CvPlot* plot = randomPlotNear(unit->plot());
			if (!plot || !unit->getGroup()->canDoInterfaceModeAt(mode, plot))
				continue;
			done["mode " + std::to_string(mode)]++;
			GC.getGame().selectionListGameNetMessage(GAMEMESSAGE_PUSH_MISSION, GC.getInterfaceModeInfo(mode).getMissionType(), plot->getX(), plot->getY(), 0, false, user().shift);
			break;
		}
	executeOrders();
	user().unit = NULL;
}

void HumanPlayer::clickButton(CvWidgetDataStruct button, bool rightClick)
{
	done["button " + std::to_string(button.m_eWidgetType)]++;
	CvDLLWidgetData& buttons = CvDLLWidgetData::getInstance();
	if (rightClick)
		buttons.executeAltAction(button);
	else
		buttons.executeAction(button);
	executeOrders();
}

void HumanPlayer::clickForUnit(CvUnit* unit)
{
	user().shift = random(8) == 0; // adds the order to the unit's queue
	std::vector<int> actions;
	for (int i = 0; i < GC.getNumActionInfos(); i++)
		if (canClick(unit, i))
			actions.push_back(i);
	if (!actions.empty() && random(4) != 0)
		click(unit, actions[random((int)actions.size())]);
	else if (CvPlot* plot = randomPlotNear(unit->plot()))
	{
		user().unit = unit;
		GC.getGame().selectionListMove(plot, false, user().shift, false);
		executeOrders();
		user().unit = NULL;
	}
	user().shift = false;
}

void HumanPlayer::clickForCity(CvCity* city)
{
	CvMessageControl& control = CvMessageControl::getInstance();
	const int id = city->getID();
	const auto task = [&](TaskTypes type, int data1 = -1, int data2 = -1, bool option = false)
	{
		done["task " + std::to_string(type)]++;
		control.sendDoTask(id, type, data1, data2, option, false, false, false);
	};
	switch (random(12))
	{
	case 0: task(TASK_SET_AUTOMATED_CITIZENS, -1, -1, random(2) == 0); break;
	case 1: task(TASK_SET_AUTOMATED_PRODUCTION, -1, -1, random(2) == 0); break;
	case 2: task(TASK_SET_EMPHASIZE, random(GC.getNumEmphasizeInfos()), -1, random(2) == 0); break;
	case 3: task(TASK_CHANGE_SPECIALIST, random(GC.getNumSpecialistInfos()), random(2) ? 1 : -1); break;
	case 4: task(TASK_CHANGE_WORKING_PLOT, random(NUM_CITY_PLOTS)); break;
	case 5:
		for (int i = 0; i < GC.getNumHurryInfos(); i++)
			if (city->canHurry((HurryTypes)i))
				task(TASK_HURRY, i);
		break;
	case 6: if (city->canConscript()) task(TASK_CONSCRIPT); break;
	case 7: task(random(2) ? TASK_CLEAR_ORDERS : TASK_CLEAR_RALLY_PLOT); break;
	case 8:
		if (const CvPlot* plot = randomPlotNear(city->plot()))
			task(TASK_RALLY_PLOT, plot->getX(), plot->getY());
		break;
	case 9: control.sendPopOrder(id, random(city->getOrderQueueLength())); break;
	case 10: if (city->getLiberationPlayer(false) != NO_PLAYER) task(TASK_LIBERATE, 0); break;
	default: city->chooseProduction(); break;
	}
	executeOrders();
}

void HumanPlayer::clickForPlayer()
{
	CvMessageControl& control = CvMessageControl::getInstance();
	const ButtonPopupTypes popups[] = {BUTTONPOPUP_CHOOSETECH, BUTTONPOPUP_CHANGECIVIC, BUTTONPOPUP_CHANGERELIGION, BUTTONPOPUP_FREE_COLONY};
	switch (random(4))
	{
	case 0: control.sendPercentChange((CommerceTypes)random(NUM_COMMERCE_TYPES), 10 * (random(21) - 10)); break;
	case 1: control.sendEspionageSpendingWeightChange((TeamTypes)random(4), random(3) - 1); break;
	default: user().popups.emplace_back(new CvPopupInfo(popups[random(4)])); break;
	}
	executeOrders();
}

void HumanPlayer::endTurn()
{
	CvGame& game = GC.getGame();
	const int turn = game.getGameTurn();
	for (int i = 0; i < 300 && game.getGameTurn() == turn && game.getGameState() == GAMESTATE_ON; i++)
	{
		if (player.isAlive() && player.isTurnActive() && !player.isEndTurn())
			CvMessageControl::getInstance().sendTurnComplete();
		executeOrders();
		game.update();
	}
	executeOrders();
	CHECK(game.getGameTurn() == turn + 1 || game.getGameState() != GAMESTATE_ON); // the player can also lose
}

void HumanPlayer::playTurns(int turns, int clicksPerTurn)
{
	for (int turn = 0; turn < turns && player.isAlive(); turn++)
	{
		executeOrders();
		for (int i = 0; i < clicksPerTurn; i++)
		{
			int loop;
			const int what = random(10);
			if (what == 0)
				clickForPlayer();
			else if (what < 4 && player.getNumCities() > 0)
			{
				CvCity* city = player.firstCity(&loop);
				for (int j = random(player.getNumCities()); j > 0; j--)
					city = player.nextCity(&loop);
				clickForCity(city);
			}
			else if (player.getNumUnits() > 0)
			{
				CvUnit* unit = player.firstUnit(&loop);
				for (int j = random(player.getNumUnits()); j > 0; j--)
					unit = player.nextUnit(&loop);
				clickForUnit(unit);
			}
		}
		endTurn();
		waitForTurn();
		checkTotals("human player, turn " + std::to_string(GC.getGame().getGameTurn()));
	}
}
