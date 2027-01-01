#include "HumanPlayer.h"
#include "Buttons.h"
#include "CvDLLButtonPopup.h"
#include "CvMessageControl.h"
#include "CvPopupReturn.h"
#include "DealOrders.h"

static TestEngine::UserInterface& user() { return TestEngine::userInterface(); }

static std::vector<long long> describeState()
{
	CvGame& game = GC.getGame();
	std::vector<long long> state = {(long long)game.getSorenRand().getSeed(), (long long)game.getMapRand().getSeed(), game.getNumDeals()};
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		if (!player.isEverAlive())
			continue;
		for (int number : {player.getGold(), player.getNumUnits(), player.getNumSelectionGroups(), player.getTotalPopulation(), player.getPower(), (int)player.isEndTurn(), (int)player.isTurnActive(), player.getLengthResearchQueue(), (int)player.getCurrentResearch(), (int)player.getStateReligion(), (int)player.getCommercePercent(COMMERCE_RESEARCH), player.getAnarchyTurns()})
			state.push_back(number);
		int loop;
		for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
			for (int number : {unit->getID(), unit->getX(), unit->getY(), unit->getMoves(), unit->getDamage(), unit->getExperience(), unit->getGroupID(), (int)unit->getGroup()->getActivityType(), unit->getGroup()->getLengthMissionQueue()})
				state.push_back(number);
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			for (int number : {city->getID(), city->getFood(), city->getProduction(), city->getOrderQueueLength(), city->getSpecialistPopulation(), city->getWorkingPopulation(), city->getNumBuildings()})
				state.push_back(number);
	}
	return state;
}

static void execute(GameMessageTypes type, MemoryStream& data)
{
	data.Rewind();
	const std::unique_ptr<CvMessageData> received(type == GAMEMESSAGE_IMPLEMENT_OFFER ? new SignDeal()
		: type == GAMEMESSAGE_KILL_DEAL ? new CancelDeal() : CvMessageData::createMessage(type));
	received->SetFromBuffer(&data);
	received->Execute();
}

std::string replayNetworkEvents(const std::vector<NetworkEvent>& events)
{
	for (size_t i = 0; i < events.size(); i++)
	{
		NetworkEvent event = events[i];
		if (event.order == -1)
			GC.getGame().update();
		else
		{
			execute((GameMessageTypes)event.order, event.data);
			for (int j = 0; j < MAX_CIV_PLAYERS && event.selectedUnit != -1; j++)
				if (GET_PLAYER((PlayerTypes)j).isHuman())
					if (CvUnit* unit = GET_PLAYER((PlayerTypes)j).getUnit(event.selectedUnit))
						unit->getGroup()->doDelayedDeath();
		}
		const std::vector<long long> state = describeState();
		if (state != event.state)
		{
			size_t j = 0;
			while (j < state.size() && j < event.state.size() && state[j] == event.state[j])
				j++;
			return "event " + std::to_string(i) + ", order " + std::to_string(event.order) + ", turn " + std::to_string(GC.getGame().getGameTurn()) + ", difference " + std::to_string(j);
		}
	}
	return "";
}

static const int MANY_UPDATES = 5000; // for one turn, because the player can choose to watch all moves and battles

void chooseOptions(CvPlayer& player, int seed)
{
	CvRandom numbers;
	numbers.init(seed);
	for (int i = 0; i < NUM_PLAYEROPTION_TYPES; i++)
		player.setOption((PlayerOptionTypes)i, numbers.get(2, "option") == 0);
}

HumanPlayer::HumanPlayer(int seed, std::vector<NetworkEvent>* recording) : recording(recording), player(GET_PLAYER(GC.getGame().getActivePlayer()))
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

static CvPlot* freePlotNear(CvCity* city, DomainTypes domain, TeamTypes team, CvRandom& numbers)
{
	std::vector<CvPlot*> plots;
	for (int x = -2; x <= 2; x++)
		for (int y = -2; y <= 2; y++)
			if (CvPlot* plot = plotXY(city->getX(), city->getY(), x, y))
				if (!plot->isCity() && !plot->isPeak() && plot->isWater() == (domain == DOMAIN_SEA) && plot->area()->getNumTiles() > 5)
				{
					bool free = true;
					for (CLLNode<IDInfo>* node = plot->headUnitNode(); node; node = plot->nextUnitNode(node))
						free = free && ::getUnit(node->m_data)->getTeam() == team;
					if (free)
						plots.push_back(plot);
				}
	return plots.empty() ? NULL : plots[numbers.get((unsigned short)plots.size(), "plot")];
}

void startInvasion(CvPlayer& defender, int units, int seed)
{
	CvPlayer* enemy = NULL;
	for (int i = 0; i < MAX_CIV_PLAYERS && !enemy; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive() && GET_TEAM(defender.getTeam()).isAtWar(GET_PLAYER((PlayerTypes)i).getTeam()))
			enemy = &GET_PLAYER((PlayerTypes)i);
	if (!enemy)
		return;
	CvRandom numbers;
	numbers.init(seed);
	for (CvPlayer* player : {&defender, enemy})
	{
		std::vector<UnitTypes> types;
		for (int i = 0; i < GC.getNumUnitInfos(); i++)
		{
			const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)i);
			if (info.getCombat() > 0 && !info.isAnimal() && (info.getDomainType() == DOMAIN_LAND || info.getDomainType() == DOMAIN_SEA) && player->canTrain((UnitTypes)i, false, false, true))
				types.push_back((UnitTypes)i);
		}
		for (int i = 0; i < units && !types.empty() && defender.getNumCities() > 0; i++)
		{
			const UnitTypes type = types[numbers.get((unsigned short)types.size(), "type")];
			int loop;
			CvCity* city = defender.firstCity(&loop);
			for (int j = numbers.get((unsigned short)defender.getNumCities(), "city"); j > 0; j--)
				city = defender.nextCity(&loop);
			if (CvPlot* plot = freePlotNear(city, (DomainTypes)GC.getUnitInfo(type).getDomainType(), player->getTeam(), numbers))
			{
				// Half of them come as a stack, and some are about to get a promotion.
				CvUnit* unit = player->initUnit(type, plot->getX(), plot->getY());
				unit->changeExperience(numbers.get(6, "experience"));
				if (numbers.get(2, "stack") == 0)
					player->initUnit(type, plot->getX(), plot->getY())->joinGroup(unit->getGroup());
			}
		}
	}
}

void HumanPlayer::waitForTurn()
{
	TestEngine::selectSomething();
	for (int i = 0; i < MANY_UPDATES && player.isAlive() && !player.isTurnActive() && GC.getGame().getGameState() == GAMESTATE_ON; i++)
		updateGame();
	user().unit = NULL;
	user().city = NULL;
	user().shift = false;
	CHECK(player.isTurnActive() || !player.isAlive() || GC.getGame().getGameState() != GAMESTATE_ON);
}

void HumanPlayer::updateGame()
{
	GC.getGame().update();
	if (recording)
		recording->push_back({-1, MemoryStream(), -1, describeState()});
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
		execute(sent->getType(), stream);
		done["order " + std::to_string(sent->getType())]++;
		const int selected = user().unit ? user().unit->getID() : -1;
		if (user().unit)
			user().unit->getGroup()->doDelayedDeath();
		if (recording)
			recording->push_back({(int)sent->getType(), stream, selected, describeState()});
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
	user().buttonTexts.clear();
	if (!CvDLLButtonPopup::getInstance().launchButtonPopup(popup, *info))
		return 0;
	done["popup " + std::to_string(info->getButtonPopupType())]++;
	const int count = std::max(1, (int)user().buttons.size());
	if (answer == -1)
		answer = random(count);
	if (answer >= count)
		return count; // the answer before took away some of the buttons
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

CvPlot* HumanPlayer::enemyNear(const CvUnit* unit)
{
	std::vector<CvPlot*> plots;
	for (int x = -2; x <= 2; x++)
		for (int y = -2; y <= 2; y++)
			if (CvPlot* plot = plotXY(unit->getX(), unit->getY(), x, y))
				if (plot->isVisible(player.getTeam(), false) && (plot->isVisibleEnemyUnit(player.getID()) || (plot->isCity() && GET_TEAM(player.getTeam()).isAtWar(plot->getTeam()))))
					plots.push_back(plot);
	return plots.empty() ? NULL : plots[random((int)plots.size())];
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

// Selects some of the units on the plot together. They become a group as soon as they get an order.
void HumanPlayer::selectStack(CvUnit* head)
{
	CvMessageControl& control = CvMessageControl::getInstance();
	control.sendJoinGroup(head->getID(), FFreeList::INVALID_INDEX);
	for (CLLNode<IDInfo>* node = head->plot()->headUnitNode(); node; node = head->plot()->nextUnitNode(node))
	{
		const CvUnit* unit = ::getUnit(node->m_data);
		if (unit != head && unit->getOwner() == head->getOwner() && !unit->isCombat() && random(4) != 0)
			control.sendJoinGroup(unit->getID(), head->getID());
	}
	executeOrders();
	done["stack of " + std::to_string(head->getGroup()->getNumUnits())]++;
}

void HumanPlayer::clickForUnit(CvUnit* unit)
{
	if (unit->plot()->getNumUnits() > 1 && !unit->isCombat() && random(3) == 0)
		selectStack(unit);
	CvPlot* enemy = unit->canFight() ? enemyNear(unit) : NULL;
	user().shift = random(8) == 0; // adds the order to the unit's queue
	std::vector<int> actions;
	for (int i = 0; i < GC.getNumActionInfos(); i++)
		if (canClick(unit, i))
		{
			actions.push_back(i);
			if (unit->isActionRecommended(i)) // marks the button
				done["recommended"]++;
		}
	const bool attacks = enemy && random(2) == 0;
	if (!actions.empty() && !attacks && random(4) != 0)
		click(unit, actions[random((int)actions.size())]);
	else if (CvPlot* plot = attacks ? enemy : randomPlotNear(unit->plot()))
	{
		if (attacks)
			done["attack"]++;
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
	default: if (!city->isProductionAutomated()) city->chooseProduction(); break;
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

bool HumanPlayer::canClickButton(const CvWidgetDataStruct& button)
{
	// The shown buttons are for things that the city can do.
	const CvCity* city = user().city;
	switch (button.m_eWidgetType)
	{
	case WIDGET_END_TURN: return false; // see endTurn
	case WIDGET_CONSCRIPT: return city && city->canConscript();
	case WIDGET_HURRY: return city && city->canHurry((HurryTypes)button.m_iData1);
	case WIDGET_LIBERATE_CITY: return city && city->getLiberationPlayer(false) != NO_PLAYER;
	default: return true;
	}
}

void HumanPlayer::clickSomeButton()
{
	static std::map<int, std::vector<CvWidgetDataStruct>> kinds;
	if (kinds.empty())
		for (const CvWidgetDataStruct& button : allButtons())
			kinds[button.m_eWidgetType].push_back(button);
	if (player.getNumCities() == 0)
		return;

	const std::vector<CvWidgetDataStruct>& kind = std::next(kinds.begin(), random((int)kinds.size()))->second;
	const CvWidgetDataStruct button = kind[random((int)kind.size())];
	int loop;
	user().city = player.firstCity(&loop);
	for (int i = random(player.getNumCities()); i > 0; i--)
		user().city = player.nextCity(&loop);
	user().unit = random(2) ? player.firstUnit(&loop) : NULL;
	const int key = random(8);
	user().shift = key == 1;
	user().ctrl = key == 2;
	user().alt = key == 3;
	if (canClickButton(button))
		clickButton(button, random(4) == 0);
	user().shift = user().ctrl = user().alt = false;
	user().city = NULL;
	user().unit = NULL;
}

void HumanPlayer::endTurn()
{
	CvGame& game = GC.getGame();
	const int turn = game.getGameTurn();
	for (int i = 0; i < MANY_UPDATES && game.getGameTurn() == turn && game.getGameState() == GAMESTATE_ON; i++)
	{
		if (player.isAlive() && player.isTurnActive() && !player.isEndTurn())
			CvMessageControl::getInstance().sendTurnComplete();
		executeOrders();
		updateGame();
	}
	executeOrders();
	CHECK(game.getGameTurn() == turn + 1 || game.getGameState() != GAMESTATE_ON); // the player can also lose
}

void HumanPlayer::giveOrders(int clicks, int buttons)
{
	executeOrders();
	for (int i = 0; i < clicks; i++)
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
	for (int i = 0; i < buttons; i++)
		clickSomeButton();
}

void HumanPlayer::playTurns(int turns, int clicksPerTurn, int buttonsPerTurn)
{
	for (int turn = 0; turn < turns && player.isAlive(); turn++)
	{
		giveOrders(clicksPerTurn, buttonsPerTurn);
		endTurn();
		waitForTurn();
		checkTotals("human player, turn " + std::to_string(GC.getGame().getGameTurn()));
	}
}

void HumanPlayer::passTurn()
{
	CvGame& game = GC.getGame();
	const auto waiting = [&]() { return game.getGameState() == GAMESTATE_ON && (game.getActivePlayer() == player.getID() || !GET_PLAYER(game.getActivePlayer()).isTurnActive()); };
	for (int i = 0; i < MANY_UPDATES && waiting(); i++)
	{
		if (player.isAlive() && player.isTurnActive() && !player.isEndTurn())
			CvMessageControl::getInstance().sendTurnComplete();
		executeOrders();
		updateGame();
	}
	CHECK(!waiting());
}
