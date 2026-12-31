#include "engine/HumanPlayer.h"
#include <set>

// Commands that people give with the keyboard, for example to go to the next unit or city

static CvPlayerAI& me() { return GET_PLAYER((PlayerTypes)0); }

static void press(ControlTypes control)
{
	CHECK(GC.getGame().canDoControl(control));
	GC.getGame().doControl(control);
}

TEST(every_command_works_with_and_without_a_selection)
{
	startGame("ERA_RENAISSANCE", 3);
	playTurns(3);
	HumanPlayer human(3);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CvGame& game = GC.getGame();
	std::set<int> popups;
	int works = 0;
	for (int selected = 0; selected < 4; selected++)
		for (int i = 0; i < CONTROL_FREE_COLONY + 1; i++)
		{
			const ControlTypes control = (ControlTypes)i;
			int loop;
			user.unit = selected & 1 ? me().firstUnit(&loop) : NULL;
			user.city = selected & 2 ? me().getCapitalCity() : NULL;
			works += game.canDoControl(control);
			game.doControl(control);
			for (const auto& popup : user.popups)
				popups.insert(popup->getButtonPopupType());
			user.popups.clear();
			user.orders.clear();
		}
	CHECK(works > 100);
	CHECK(popups.count(BUTTONPOPUP_CONFIRM_MENU) == 1); // retire and world builder
	CHECK(popups.count(BUTTONPOPUP_FREE_COLONY) == 1);
	CHECK(popups.count(BUTTONPOPUP_DIPLOMACY) == 1);
}

// Everybody who still can do something gets their turn once before the first one comes again.
TEST(the_next_unit_key_visits_every_waiting_unit)
{
	for (const bool forward : {true, false})
	{
		startGame("ERA_RENAISSANCE", 3);
		playTurns(3);
		HumanPlayer human(3);
		TestEngine::UserInterface& user = TestEngine::userInterface();
		CvPlot* capital = me().getCapitalCity()->plot();
		for (int i = 0; i < 6; i++)
			me().initUnit(type<UnitTypes>(i % 2 ? "UNIT_PIKEMAN" : "UNIT_WORKER"), capital->getX(), capital->getY());
		std::set<int> waiting, workers, visited;
		int loop;
		for (CvSelectionGroup* group = me().firstSelectionGroup(&loop); group; group = me().nextSelectionGroup(&loop))
		{
			group->clearMissionQueue();
			group->setActivityType(ACTIVITY_AWAKE);
			if (!group->readyToSelect())
				continue;
			waiting.insert(group->getID());
			if (group->hasWorker())
				workers.insert(group->getID());
		}
		CHECK(waiting.size() >= 6 && workers.size() >= 3 && workers.size() < waiting.size());
		GC.getGame().m_ActivePlayerCycledGroups.clear();
		user.unit = NULL;
		for (size_t i = 0; i < waiting.size(); i++)
		{
			GC.getGame().cycleSelectionGroups(true, forward);
			if (!user.unit)
				break;
			CHECK(visited.insert(user.unit->getGroupID()).second);
		}
		CHECK(visited == waiting);

		GC.getGame().m_ActivePlayerCycledGroups.clear();
		visited.clear();
		user.unit = NULL;
		for (size_t i = 0; i < workers.size(); i++)
		{
			press(CONTROL_CYCLEWORKER);
			CHECK(user.unit != NULL && user.unit->getGroup()->hasWorker());
			if (user.unit)
				visited.insert(user.unit->getGroupID());
		}
		CHECK(visited == workers);
	}
}

TEST(the_next_city_key_visits_every_city)
{
	startGame("ERA_INDUSTRIAL", 5);
	playTurns(10);
	HumanPlayer human(5);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CHECK_USUAL(me().getNumCities() > 2);
	for (const bool forward : {true, false})
	{
		std::set<int> visited;
		user.city = me().getCapitalCity();
		for (int i = 0; i < me().getNumCities(); i++)
		{
			GC.getGame().cycleCities(forward, false);
			CHECK(user.city != NULL && user.city->getOwner() == 0);
			visited.insert(user.city->getID());
		}
		CHECK_EQUAL(me().getNumCities(), (int)visited.size());
		CHECK(user.city == me().getCapitalCity());
	}
	user.city = NULL;
	press(CONTROL_SELECTCAPITAL);
	CHECK(user.city == me().getCapitalCity());
}
