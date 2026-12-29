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
			if (button.m_eWidgetType == WIDGET_END_TURN || player.getNumCities() == 0)
				continue;
			int loop;
			user.city = player.firstCity(&loop);
			user.shift = button.m_iData1 % 4 == 1;
			user.ctrl = button.m_iData1 % 4 == 2;
			user.alt = button.m_iData1 % 4 == 3;
			user.unit = button.m_bOption ? player.firstUnit(&loop) : NULL;
			// The shown buttons are for things that the city can do.
			if (button.m_eWidgetType == WIDGET_CONSCRIPT && !user.city->canConscript())
				continue;
			if (button.m_eWidgetType == WIDGET_HURRY && !user.city->canHurry((HurryTypes)button.m_iData1))
				continue;
			if (button.m_eWidgetType == WIDGET_LIBERATE_CITY && user.city->getLiberationPlayer(false) == NO_PLAYER)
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
			case BUTTONPOPUP_CONFIRMCOMMAND: popup->setData1(COMMAND_DELETE); break;
			case BUTTONPOPUP_RAZECITY: popup->setData1(city->getID()); popup->setData2(3); break;
			case BUTTONPOPUP_DISBANDCITY: popup->setData1(city->getID()); break;
			case BUTTONPOPUP_CHOOSEPRODUCTION: popup->setData1(city->getID()); break;
			case BUTTONPOPUP_CHOOSETECH: popup->setData1(0); break;
			case BUTTONPOPUP_VASSAL_DEMAND_TRIBUTE: popup->setData1(1); break;
			case BUTTONPOPUP_VASSAL_GRANT_TRIBUTE: popup->setData1(1); popup->setData2(1); break;
			case BUTTONPOPUP_LAUNCH: popup->setData1(0); break;
			case BUTTONPOPUP_FOUND_RELIGION: popup->setData1(0); break;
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
	CHECK(human.done.size() > 25);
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
