#include "engine/HumanPlayer.h"

// Only the computer of the player who asks for advice or negotiates calculates this. If it changed the game, or used the
// random numbers that all computers share, a multiplayer game would run out of sync.

static void giveAdvice(const char* era, int turns, int seed, MapKind map = ONE_CONTINENT)
{
	startGame(era, seed, map);
	playTurns(turns);
	connectEverybody();
	const HumanPlayer human(seed);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	player.clearResearchQueue(); // The game asks when nothing is left.
	calculateCityRanks();
	SavedGame before;
	saveGame(before);
	const auto check = [&](const char* what)
	{
		SavedGame after;
		saveGame(after);
		checkEqual(before, after, what);
	};
	std::set<int> technologies, units, buildings;
	for (int again = 0; again < 5; again++)
		for (const bool free : {false, true})
		{
			const TechTypes best = player.AI_bestTech(1, free, true);
			technologies.insert(best);
			if (best != NO_TECH)
			{
				CHECK(player.canResearch(best, false, free));
				const TechTypes other = player.AI_bestTech(1, free, true, best, (AdvisorTypes)GC.getTechInfo(best).getAdvisorType());
				CHECK(other == NO_TECH || other != best);
			}
		}
	check("advice about technologies");
	int loop;
	for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		for (int again = 0; again < 5; again++)
		{
			const UnitTypes unit = city->AI_bestUnit(true);
			const BuildingTypes building = city->AI_bestBuilding(0, 50, true);
			CHECK(unit == NO_UNIT || city->canTrain(unit));
			CHECK(building == NO_BUILDING || city->canConstruct(building));
			units.insert(unit);
			buildings.insert(building);
		}
	check("advice about production");
	CHECK_USUAL(*technologies.rbegin() != NO_TECH && *units.rbegin() != NO_UNIT && *buildings.rbegin() != NO_BUILDING);
}

TEST(advice_in_the_ancient_era_changes_nothing) { giveAdvice("ERA_ANCIENT", 30, 2); }
TEST(advice_in_the_middle_ages_changes_nothing) { giveAdvice("ERA_MEDIEVAL", 10, 3); }
TEST(advice_in_the_renaissance_changes_nothing) { giveAdvice("ERA_RENAISSANCE", 8, 4, ISLANDS); }
TEST(advice_in_the_modern_era_changes_nothing) { giveAdvice("ERA_MODERN", 6, 6); }

TEST(negotiations_change_nothing)
{
	for (const char* era : {"ERA_CLASSICAL", "ERA_RENAISSANCE", "ERA_MODERN"})
	{
		startGame(era, 5);
		playTurns(4);
		connectEverybody();
		const HumanPlayer human(5);
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
		for (int i = 1; i < 4; i++)
			GET_TEAM((TeamTypes)0).meet((TeamTypes)i, false);
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)3, false, WARPLAN_TOTAL);
		calculateCityRanks();
		SavedGame before, after;
		saveGame(before);
		int offers = 0;
		for (int i = 1; i < 4; i++)
		{
			CvPlayerAI& other = GET_PLAYER((PlayerTypes)i);
			other.AI_isWillingToTalk((PlayerTypes)0);
			other.AI_getGreeting((PlayerTypes)0);
			CLinkList<TradeData> theirInventory, ourInventory;
			player.buildTradeTable(other.getID(), theirInventory);
			other.buildTradeTable((PlayerTypes)0, ourInventory);
			for (CLLNode<TradeData>* theirs = theirInventory.head(); theirs; theirs = theirInventory.next(theirs))
				for (CLLNode<TradeData>* ours = ourInventory.head(); ours; ours = ourInventory.next(ours))
				{
					if (!player.canTradeItem(other.getID(), theirs->m_data) || !other.canTradeItem((PlayerTypes)0, ours->m_data))
						continue;
					CLinkList<TradeData> theirList, ourList, theirCounter, ourCounter;
					theirList.insertAtEnd(theirs->m_data);
					ourList.insertAtEnd(ours->m_data);
					other.AI_considerOffer((PlayerTypes)0, &theirList, &ourList);
					other.AI_counterPropose((PlayerTypes)0, &theirList, &ourList, &theirInventory, &ourInventory, &theirCounter, &ourCounter);
					offers++;
				}
		}
		saveGame(after);
		checkEqual(before, after, "negotiations");
		CHECK_USUAL(offers > 10);
	}
}

// The Oracle and CERN only offer technologies up to the current era. The game recommended others, which weren't in the list.
TEST(the_game_recommends_free_technologies_that_can_be_chosen)
{
	startGame("ERA_ANCIENT", 1);
	playTurns(2);
	HumanPlayer human(1);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CvRandom dice;
	dice.init(1);
	int lists = 0;
	while (player.getCurrentEra() < type<EraTypes>("ERA_MODERN"))
	{
		std::vector<TechTypes> possible;
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			if (player.canResearch((TechTypes)i))
				possible.push_back((TechTypes)i);
		const TechTypes next = possible.at(dice.get((unsigned short)possible.size(), "technology"));
		player.clearResearchQueue();
		player.pushResearch(next);
		user.popups.clear();
		player.chooseTech(1);
		CHECK_EQUAL((size_t)1, user.popups.size());
		human.answerPopup(1000); // only looks at the answers
		int recommended = 0;
		for (size_t i = 0; i < user.buttons.size(); i++)
		{
			CHECK(player.canResearch((TechTypes)user.buttons[i], false, true));
			CHECK(GC.getTechInfo((TechTypes)user.buttons[i]).getEra() <= player.getCurrentEra());
			if (user.buttonTexts[i].find(L"RECOMMENDED") != std::wstring::npos)
				recommended++;
		}
		if (user.buttons.size() > 0)
		{
			CHECK(recommended > 0);
			lists++;
		}
		player.changeChoosingFreeTechCount(-1);
		GET_TEAM(player.getTeam()).setHasTech(next, true, player.getID(), false, false);
	}
	CHECK(lists > 40);
}
