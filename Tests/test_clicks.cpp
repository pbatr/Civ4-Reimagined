#include "engine/Buttons.h"
#include "engine/HumanPlayer.h"
#include "CvPopupReturn.h"

// What happens when the player clicks on buttons and answers popups

static void startAsHuman(const char* era, int turns, int seed)
{
	startGame(era, seed);
	playTurns(turns);
	for (int i = 1; i < 4; i++)
		GET_TEAM((TeamTypes)0).meet((TeamTypes)i, false);
}

// Clicks on every button of the screen, once with a selected city and once with a selected unit.
static void clickEveryButton(const char* era, int turns, int seed)
{
	startAsHuman(era, turns, seed);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	HumanPlayer human(seed);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	for (bool rightClick : {false, true})
	{
		for (const CvWidgetDataStruct& button : allButtons())
		{
			if (player.getNumCities() == 0)
				continue;
			int loop;
			user.city = player.firstCity(&loop);
			user.shift = button.m_iData1 % 4 == 1;
			user.ctrl = button.m_iData1 % 4 == 2;
			user.alt = button.m_iData1 % 4 == 3;
			user.unit = button.m_bOption ? player.firstUnit(&loop) : NULL;
			if (!human.canClickButton(button))
				continue;
			human.clickButton(button, rightClick);
		}
	}
	user.shift = user.ctrl = user.alt = false;
	checkTotals("after every button");
	human.playTurns(2, 0);
}

TEST(every_button_of_the_screen_in_the_renaissance) { clickEveryButton("ERA_RENAISSANCE", 5, 4); }
TEST(every_button_of_the_screen_in_the_modern_era) { clickEveryButton("ERA_MODERN", 5, 6); }

TEST(the_menu_button_only_opens_the_menu)
{
	startAsHuman("ERA_RENAISSANCE", 2, 4);
	HumanPlayer human(1);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	user.city = GET_PLAYER((PlayerTypes)0).getCapitalCity();
	CvWidgetDataStruct button = { -1, -1, false, WIDGET_MENU_ICON };
	CvDLLWidgetData::getInstance().executeAction(button);
	CHECK_EQUAL((size_t)1, user.popups.size());
	CHECK_EQUAL((size_t)0, user.orders.size()); // It also drafted a unit in the selected city.
	CvWStringBuffer text;
	CvDLLWidgetData::getInstance().parseHelp(text, button);
	CHECK(std::wstring(text.getCString()) == L"TXT_KEY_MAIN_MENU");
}

struct Religions : CvGame
{
	static void forget(CvGame& game, ReligionTypes religion) { (game.*&Religions::m_paiReligionGameTurnFounded)[religion] = -1; }
};

// Every answer to every popup that needs no special situation
TEST(every_answer_to_every_popup)
{
	startAsHuman("ERA_MODERN", 5, 6);
	CvGame& game = GC.getGame();
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	HumanPlayer human(1);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	GET_TEAM((TeamTypes)0).assignVassal((TeamTypes)1, false);
	std::vector<int> types;
	for (int type = 0; type < NUM_BUTTONPOPUP_TYPES; type++)
		if (type != BUTTONPOPUP_RAZECITY && type != BUTTONPOPUP_DISBANDCITY)
			types.push_back(type);
	types.push_back(BUTTONPOPUP_RAZECITY); // last, because the player loses cities
	types.push_back(BUTTONPOPUP_DISBANDCITY);
	for (int type : types)
	{
		for (int answer = 0, answers = 1; answer < answers && player.getNumCities() > 0; answer++)
		{
			int loop;
			CvCity* city = player.firstCity(&loop);
			CvUnit* unit = player.firstUnit(&loop);
			user.unit = unit;
			std::unique_ptr<CvPopupInfo> popup(new CvPopupInfo((ButtonPopupTypes)type));
			switch (type)
			{
			case BUTTONPOPUP_DECLAREWARMOVE: popup->setData1(2); popup->setData2(unit->getX()); popup->setData3(unit->getY() + 1); break;
			case BUTTONPOPUP_CONFIRMCOMMAND:
				for (int i = 0; i < GC.getNumActionInfos(); i++)
					if (GC.getActionInfo(i).getCommandType() == COMMAND_DELETE)
						popup->setData1(i);
				break;
			case BUTTONPOPUP_RAZECITY: popup->setData1(city->getID()); popup->setData2(3); break;
			case BUTTONPOPUP_DISBANDCITY: popup->setData1(city->getID()); break;
			case BUTTONPOPUP_CHOOSEPRODUCTION: popup->setData1(city->getID()); break;
			case BUTTONPOPUP_CHOOSETECH: popup->setData1(0); break;
			case BUTTONPOPUP_VASSAL_DEMAND_TRIBUTE: popup->setData1(1); break;
			case BUTTONPOPUP_VASSAL_GRANT_TRIBUTE: popup->setData1(1); popup->setData2(1); break;
			case BUTTONPOPUP_LAUNCH: popup->setData1(0); break;
			case BUTTONPOPUP_FOUND_RELIGION: popup->setData1(0); Religions::forget(game, (ReligionTypes)0); break;
			case BUTTONPOPUP_CRISIS_REWARD: player.endCrisis(CRISIS_POLITICAL); break;
			case BUTTONPOPUP_CHOOSEELECTION: case BUTTONPOPUP_DIPLOVOTE: case BUTTONPOPUP_EVENT: // see test_votes.cpp and test_events.cpp
			case BUTTONPOPUP_DOESPIONAGE: case BUTTONPOPUP_DOESPIONAGE_TARGET: // see test_espionage.cpp
			case BUTTONPOPUP_CONFIRM_MENU: case BUTTONPOPUP_MAIN_MENU: case BUTTONPOPUP_EXTENDED_GAME: // end the game
				continue;
			}
			CHECK(popup->getButtonPopupType() == type);
			user.popups.clear();
			user.popups.push_back(std::move(popup));
			answers = human.answerPopup(answer);
			human.executeOrders();
		}
	}
	if (getenv("SHOW_TURNS"))
		for (const auto& entry : human.done)
			printf("%s: %d\n", entry.first.c_str(), entry.second);
	CHECK(human.done.size() > 20);
	checkTotals("after every popup");
	CHECK_EQUAL(GAMESTATE_ON, game.getGameState());
	human.playTurns(2, 0);
}

// At the end of a crisis, the popup comes back every turn until the player chooses.
TEST(the_player_chooses_the_reward_after_a_crisis)
{
	for (int reward = 0; reward < GC.getNumCrisisRewardInfos(); reward++)
	{
		startAsHuman("ERA_MEDIEVAL", 5, 4);
		CvPlayer& player = GET_PLAYER((PlayerTypes)0);
		HumanPlayer human(1);
		TestEngine::UserInterface& user = TestEngine::userInterface();
		const auto countPopups = [&]
		{
			int count = 0;
			for (const auto& popup : user.popups)
				count += popup->getButtonPopupType() == BUTTONPOPUP_CRISIS_REWARD;
			return count;
		};
		player.endCrisis(CRISIS_ECONOMIC);
		for (int turn = 0; turn < 2; turn++)
		{
			user.popups.clear();
			player.doTurn();
			CHECK(player.isChoosingCrisisReward());
			CHECK_EQUAL(1, countPopups());
		}
		while (user.popups.front()->getButtonPopupType() != BUTTONPOPUP_CRISIS_REWARD)
			user.popups.pop_front();
		CHECK_EQUAL(GC.getNumCrisisRewardInfos(), human.answerPopup(reward));
		human.executeOrders();
		CHECK(!player.isChoosingCrisisReward());
		CHECK_EQUAL(GC.getCrisisRewardInfo(reward).isGoldenAge(), player.isGoldenAge());
		CHECK_EQUAL(GC.getCrisisRewardInfo(reward).isFreeCivicChange(), player.hasFreeCivicChange());
		user.popups.clear();
		player.doTurn();
		CHECK_EQUAL(0, countPopups());
	}
}

TEST(answers_of_popups_can_be_copied)
{
	PopupReturn answer;
	answer.setCurrentSpinBoxValue(7);
	const PopupReturn copy(answer);
	PopupReturn assigned;
	assigned = answer;
	CHECK_EQUAL(7, copy.getCurrentSpinBoxValue());
	CHECK_EQUAL(7, assigned.getCurrentSpinBoxValue());
}

// The window of a random event: every answer that can be clicked happens, and "examine city" only looks at the city.
static void answerEveryEvent(const char* era, int turns, int seed)
{
	startAsHuman(era, turns, seed);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	HumanPlayer human(1);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	int windows = 0, answered = 0, examined = 0;
	for (int trigger = 0; trigger < GC.getNumEventTriggerInfos(); trigger++)
		for (int answer = 0, answers = 1; answer < answers && player.isAlive() && player.getNumCities() > 0; answer++)
		{
			EventTriggeredData* data = player.initTriggeredData((EventTriggerTypes)trigger);
			if (!data)
				break;
			const int id = data->getID();
			user.popups.clear();
			user.popups.emplace_back(new CvPopupInfo(BUTTONPOPUP_EVENT, id));
			answers = human.answerPopup(answer);
			windows++;
			const int button = answer < (int)user.buttons.size() ? user.buttons[answer] : -1;
			const std::string name = std::string(GC.getEventTriggerInfo((EventTriggerTypes)trigger).getType()) + ", button " + std::to_string(button);
			if (button == GC.getNumEventInfos())
			{
				examined++;
				if (user.popups.size() != 1 || !player.getEventTriggered(id))
					failTest(__FILE__, __LINE__, name + ": the window doesn't come back");
				user.popups.clear();
			}
			else if (button >= 0)
			{
				answered++;
				human.executeOrders();
				// Some end themselves by chance, for example a revolt of slaves.
				if (!player.getEventOccured((EventTypes)button) && GC.getEventInfo((EventTypes)button).getClearEventChance(button) == 0)
					failTest(__FILE__, __LINE__, name + ": didn't happen");
				if (player.getEventTriggered(id))
					failTest(__FILE__, __LINE__, name + ": can still be answered");
			}
			if (player.getEventTriggered(id))
				player.deleteEventTriggered(id);
		}
	if (getenv("SHOW_TURNS"))
		printf("%d windows, %d answers, %d cities examined\n", windows, answered, examined);
	CHECK(answered > 10);
	checkTotals("after every event");
	human.playTurns(2, 0);
}

TEST(every_answer_to_every_event_in_the_renaissance) { answerEveryEvent("ERA_RENAISSANCE", 8, 4); }
TEST(every_answer_to_every_event_in_the_modern_era) { answerEveryEvent("ERA_MODERN", 5, 6); }

static std::wstring missionHelp(CvUnit* unit, MissionTypes mission, int data = -1)
{
	TestEngine::userInterface().unit = unit;
	for (int i = 0; i < GC.getNumActionInfos(); i++)
		if (GC.getActionInfo(i).getMissionType() == mission && (data == -1 || GC.getActionInfo(i).getMissionData() == data))
		{
			CvWidgetDataStruct button = { i, 0, false, WIDGET_ACTION };
			CvWStringBuffer text;
			CvDLLWidgetData::getInstance().parseHelp(text, button);
			TestEngine::userInterface().unit = NULL;
			return text.getCString();
		}
	failTest(__FILE__, __LINE__, "There's no button for this mission");
	return L"";
}

TEST(the_button_of_executives_shows_no_price)
{
	startAsHuman("ERA_MODERN", 2, 6);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	CvCity* city = player.getCapitalCity();
	int shown = 0;
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		for (int j = 0; j < GC.getNumCorporationInfos(); j++)
			if (GC.getUnitInfo((UnitTypes)i).getCorporationSpreads(j) > 0)
			{
				CvUnit* unit = player.initUnit((UnitTypes)i, city->getX(), city->getY());
				CHECK_EQUAL(0, unit->spreadCorporationCost((CorporationTypes)j, city)); // If it costs something again, the button and the AI have to know it.
				const std::wstring help = missionHelp(unit, MISSION_SPREAD_CORPORATION, j);
				CHECK(!help.empty());
				CHECK(help.find(L"\n0 ") == std::wstring::npos);
				unit->kill(false);
				shown++;
			}
	CHECK(shown > 0);
}

// A button that can be clicked has an effect. Otherwise it should be grey.
static void clickForUnits(const char* era, int turns, int seed, MapKind map, size_t enoughKinds)
{
	startGame(era, seed, map);
	playTurns(turns);
	HumanPlayer human(seed);
	const CvPlayer& p = GET_PLAYER((PlayerTypes)0);
	SavedGame before;
	saveGame(before);
	std::map<int, std::vector<int>> units; // for each button, some units that have it
	int loop;
	for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
		for (int i = 0; i < GC.getNumActionInfos(); i++)
			if (units[i].size() < 2 && human.canClick(unit, i))
				units[i].push_back(unit->getID());
	size_t kinds = 0;
	for (const auto& entry : units)
	{
		// Not all orders for a place can be followed, and the player can answer "no" when asked whether to disband or to give away the unit.
		const bool choosesPlace = GC.getActionInfo(entry.first).getInterfaceModeType() != NO_INTERFACEMODE;
		if (choosesPlace || GC.getActionInfo(entry.first).isConfirmCommand() || entry.second.empty())
			continue;
		kinds++;
		for (const int id : entry.second)
		{
			loadGame(before);
			SavedGame loaded, after;
			saveGame(loaded);
			human.click(p.getUnit(id), entry.first);
			saveGame(after);
			if (findDifferences(loaded, after).empty())
				failTest(__FILE__, __LINE__, std::string("nothing happens after a click on ") + GC.getActionInfo(entry.first).getType());
		}
	}
	CHECK_USUAL(kinds > enoughKinds);
}

TEST(buttons_of_units_have_an_effect)
{
	clickForUnits("ERA_RENAISSANCE", 8, 12, ISLANDS, 15);
	clickForUnits("ERA_MODERN", 8, 9, ONE_CONTINENT, 15);
}
