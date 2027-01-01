#include "engine/HumanPlayer.h"
#include "engine/Buttons.h"
#include "CvGameTextMgr.h"
#include "CvDLLInterfaceIFaceBase.h"

// In multiplayer, every computer calculates the whole game by itself. The game goes out of sync when the result depends on
// something that differs between them: who sits in front of the computer, what they look at, or random numbers for the screen.

struct Computer
{
	PlayerTypes activePlayer;
	unsigned long localRandomNumbers;
	bool looksAround; // The player looks at texts and city screens, and uses all options of the BUG mod.
	bool selects; // A unit and a city are selected while the game calculates.
};

static TestEngine::GameRules rules;
static bool simultaneousTurns = false;

// Saves the game as it would look like for the first player.
static void saveAsFirstPlayer(SavedGame& saved)
{
	calculateCityRanks();
	GC.getInitCore().setActivePlayer((PlayerTypes)0);
	for (int i = 0; i < 4; i++) // Changing the active player reserves a slot, too.
		GC.getInitCore().setSlotClaim((PlayerTypes)i, SLOTCLAIM_RESERVED);
	// Only the computer of a human player notes that it still has to ask for the production of a city.
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		int loop;
		for (CvCity* city = player.firstCity(&loop); city && player.isHuman(); city = player.nextCity(&loop))
			city->AI_setChooseProductionDirty(false);
	}
	saveGame(saved);
}

static void lookAround(int turn)
{
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CvPlayer& player = GET_PLAYER(GC.getGame().getActivePlayer());
	CvWStringBuffer text;
	int loop;
	user.bugOptions = user.shift = user.alt = turn % 2;
	for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
		if (unit->plot()->isOwned()) // The game only shows the buttons for spies there.
			user.unit = unit;
	CvCity* producingCity = NULL; // The buttons for hurrying need something that can be hurried.
	for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		if (city->isProductionUnit() || city->isProductionBuilding())
			producingCity = city;
	for (bool inCity : {false, true})
	{
		user.city = inCity ? producingCity : NULL;
		const std::vector<CvWidgetDataStruct>& buttons = allButtons();
		for (size_t i = turn % 5; i < buttons.size(); i += 5)
		{
			CvWidgetDataStruct button = buttons[i];
			CvDLLWidgetData::getInstance().parseHelp(text, button);
			text.clear();
		}
	}
	for (int i = turn % 3; i < GC.getMap().numPlots(); i += 3)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		GAMETEXT.setPlotHelp(text, plot);
		GAMETEXT.setPlotListHelp(text, plot, false, false);
		if (plot->isCity())
			GAMETEXT.setCityBarHelp(text, plot->getPlotCity());
		text.clear();
	}
	user = TestEngine::UserInterface();
}

// Returns the random numbers after each turn, to find the first turn with a difference.
static std::vector<unsigned long> playOnComputer(const Computer& computer, const char* era, int turns, int seed, MapKind map, SavedGame& result)
{
	std::vector<unsigned long> randomNumbers;
	startGame(era, seed, map, rules);
	GC.getGame().setMPOption(MPOPTION_SIMULTANEOUS_TURNS, simultaneousTurns);
	GC.getInitCore().setType(GAME_MP_NEW);
	GC.getGame().setActivePlayer(computer.activePlayer);
	GC.getASyncRand().reseed(computer.localRandomNumbers);
	for (int turn = 0; turn < turns; turn++)
	{
		if (computer.looksAround && turn % 2 == 0)
			lookAround(turn / 2);
		if (computer.selects)
			TestEngine::selectSomething();
		playTurns(1);
		TestEngine::userInterface() = TestEngine::UserInterface();
		randomNumbers.push_back(GC.getGame().getSorenRand().getSeed());
	}
	GC.getInitCore().setType(GAME_SP_NEW);
	saveAsFirstPlayer(result);
	return randomNumbers;
}

static void playTogether(const char* era, int turns, int seed, MapKind map = ONE_CONTINENT)
{
	SavedGame host;
	const std::vector<unsigned long> randomNumbers = playOnComputer({(PlayerTypes)0, 1, false, false}, era, turns, seed, map, host);
	const std::pair<const char*, Computer> guests[] = {{"other active player and selection", {(PlayerTypes)2, 1, false, true}}, {"other local random numbers", {(PlayerTypes)0, 2, false, false}}, {"looks around", {(PlayerTypes)0, 1, true, false}}};
	for (const auto& guest : guests)
	{
		SavedGame saved;
		const std::vector<unsigned long> others = playOnComputer(guest.second, era, turns, seed, map, saved);
		for (int turn = 0; turn < turns; turn++)
			if (others[turn] != randomNumbers[turn])
			{
				failTest(__FILE__, __LINE__, std::string(guest.first) + ": out of sync in turn " + std::to_string(turn + 1));
				break;
			}
		checkEqual(host, saved, guest.first);
	}
}
static void startNetworkGame(const char* era, int seed, MapKind map)
{
	startGame(era, seed, map, rules);
	GC.getGame().setMPOption(MPOPTION_SIMULTANEOUS_TURNS, simultaneousTurns);
	playTurns(2);
	CvTeam& team = GET_TEAM((TeamTypes)0);
	for (int i = 1; i < GC.getGame().countCivTeamsAlive(); i++)
		team.meet((TeamTypes)i, false);
	if (team.canDeclareWar((TeamTypes)1))
	{
		team.declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
		startInvasion(GET_PLAYER((PlayerTypes)0), 15, seed);
	}
	GET_PLAYER((PlayerTypes)0).setGold(5000);
	chooseOptions(GET_PLAYER((PlayerTypes)0), seed);
	GC.getInitCore().setType(GAME_MP_NEW);
	GC.getGame().setAIAutoPlay(0);
}

// Everything a player clicks on has to reach the other computers as an order. Nothing may change only on the own computer.
static void playWithHuman(const char* era, int turns, int clicks, int seed, MapKind map = ONE_CONTINENT)
{
	std::vector<NetworkEvent> events;
	SavedGame own, other;
	startNetworkGame(era, seed, map);
	{
		HumanPlayer human(seed, &events);
		human.playTurns(turns, clicks, clicks);
	}
	GC.getGame().setAIAutoPlay(0);
	saveAsFirstPlayer(own);

	startNetworkGame(era, seed, map);
	GC.getInitCore().setActivePlayer((PlayerTypes)2);
	GC.getASyncRand().reseed(2);
	const std::string difference = replayNetworkEvents(events);
	if (!difference.empty())
		failTest(__FILE__, __LINE__, "out of sync: " + difference);
	saveAsFirstPlayer(other);
	if (difference.empty())
		checkEqual(own, other, "other computer");
	GC.getInitCore().setType(GAME_SP_NEW);
	GC.getGame().setAIAutoPlay(10000);
}
TEST(multiplayer_with_a_human_from_the_ancient_era) { playWithHuman("ERA_ANCIENT", 25, 25, 2); }
TEST(multiplayer_with_a_human_from_the_renaissance) { playWithHuman("ERA_RENAISSANCE", 8, 60, 4); }
TEST(multiplayer_with_a_human_from_the_modern_era) { playWithHuman("ERA_MODERN", 6, 80, 6, ISLANDS); }

// The computer of the player notes that it still has to ask for the production of a city. Other computers don't know that.
TEST(the_governor_ignores_open_questions)
{
	unsigned long randomNumbers[2];
	BuildingTypes chosen[2];
	for (int asks = 0; asks < 2; asks++)
	{
		startNetworkGame("ERA_RENAISSANCE", 4, ONE_CONTINENT);
		CvCityAI* city = (CvCityAI*)GET_PLAYER((PlayerTypes)0).getCapitalCity();
		CHECK(city->isHuman());
		BuildingTypes building = NO_BUILDING;
		for (int i = 0; i < GC.getNumBuildingInfos() && building == NO_BUILDING; i++)
			if (city->canConstruct((BuildingTypes)i) && city->getProductionNeeded((BuildingTypes)i) > 10 * city->getCurrentProductionDifference(true, false))
				building = (BuildingTypes)i;
		CHECK(building != NO_BUILDING);
		city->clearOrderQueue();
		city->pushOrder(ORDER_CONSTRUCT, building, -1, false, false, false);
		city->setProductionAutomated(true, false);
		city->AI_setChooseProductionDirty(asks == 1);
		city->doTurn();
		CHECK_USUAL(city->getProductionBuilding() == building);
		chosen[asks] = city->getProductionBuilding();
		randomNumbers[asks] = GC.getGame().getSorenRand().getSeed();
	}
	CHECK(randomNumbers[0] == randomNumbers[1]);
	CHECK_EQUAL(chosen[0], chosen[1]);
	GC.getInitCore().setType(GAME_SP_NEW);
	GC.getGame().setAIAutoPlay(10000);
}

// Ctrl+Alt+Shift clears the queue, too. Here the city belongs to a player on another computer.
TEST(the_governor_clears_the_queue_on_every_computer)
{
	startNetworkGame("ERA_RENAISSANCE", 4, ONE_CONTINENT);
	CvCity* city = GET_PLAYER((PlayerTypes)0).getCapitalCity();
	GC.getInitCore().setActivePlayer((PlayerTypes)2);
	for (const bool clear : {false, true})
	{
		city->setProductionAutomated(false, false);
		city->clearOrderQueue();
		for (int i = 0; i < GC.getNumBuildingInfos() && city->getOrderQueueLength() < 4; i++)
			if (city->canConstruct((BuildingTypes)i))
				city->pushOrder(ORDER_CONSTRUCT, i, -1, false, false, true);
		CHECK_EQUAL(4, city->getOrderQueueLength());
		city->doTask(TASK_SET_AUTOMATED_PRODUCTION, -1, -1, true, clear, clear, clear);
		CHECK(city->isProductionAutomated());
		CHECK_EQUAL(clear, city->getOrderQueueLength() < 4);
	}
	GC.getInitCore().setActivePlayer((PlayerTypes)0);
	GC.getInitCore().setType(GAME_SP_NEW);
	GC.getGame().setAIAutoPlay(10000);
}

TEST(multiplayer_from_the_ancient_era) { playTogether("ERA_ANCIENT", 24, 3); }
TEST(multiplayer_from_the_renaissance) { playTogether("ERA_RENAISSANCE", 8, 5, ISLANDS); }
TEST(multiplayer_from_the_modern_era) { playTogether("ERA_MODERN", 5, 7); }

TEST(multiplayer_with_other_rules)
{
	rules = TestEngine::GameRules::random(8);
	playWithHuman("ERA_RENAISSANCE", 6, 60, 8);
	playTogether("ERA_MEDIEVAL", 6, 8, ISLANDS);
	rules = TestEngine::GameRules();
}

TEST(multiplayer_with_teams)
{
	rules.playersPerTeam = 2;
	playWithHuman("ERA_MEDIEVAL", 6, 60, 3);
	rules = TestEngine::GameRules();
}

// For example: MULTIPLAYER="ERA_MODERN 20 60 6 1" (era, turns, clicks in each turn, seed, islands); RANDOM_RULES=1; SIMULTANEOUS=1
TEST(multiplayer_on_demand)
{
	char era[50];
	int turns, clicks, seed, islands;
	if (!getenv("MULTIPLAYER") || sscanf(getenv("MULTIPLAYER"), "%49s %d %d %d %d", era, &turns, &clicks, &seed, &islands) != 5)
		return;
	if (getenv("RANDOM_RULES"))
		rules = TestEngine::GameRules::random(seed);
	simultaneousTurns = getenv("SIMULTANEOUS") != NULL;
	playWithHuman(era, turns, clicks, seed, islands ? ISLANDS : ONE_CONTINENT);
	playTogether(era, turns, seed, islands ? ISLANDS : ONE_CONTINENT);
	simultaneousTurns = false;
	rules = TestEngine::GameRules();
}

// Everybody moves at the same time. The order of the players changes every turn, but has to be the same on every computer.
TEST(multiplayer_with_simultaneous_turns)
{
	simultaneousTurns = true;
	playTogether("ERA_MEDIEVAL", 10, 10);
	playWithHuman("ERA_RENAISSANCE", 6, 60, 9);
	CHECK(GC.getGame().isMPOption(MPOPTION_SIMULTANEOUS_TURNS));
	simultaneousTurns = false;
	GC.getGame().setMPOption(MPOPTION_SIMULTANEOUS_TURNS, false);
}

// Whoever moves a unit at the very end of a turn can't move it again at once in the next turn, before the others can react.
TEST(no_double_moves_in_simultaneous_turns)
{
	const int wait = GC.getDefineINT("MIN_TIMER_UNIT_DOUBLE_MOVES");
	CHECK(wait > 0);
	enum Case { NORMAL, NO_SIMULTANEOUS_TURNS, NOBODY_ELSE, EARLY_MOVE };
	for (const Case what : {NORMAL, NO_SIMULTANEOUS_TURNS, NOBODY_ELSE, EARLY_MOVE})
	{
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME", "CIVILIZATION_FRANCE"});
		CvGame& game = GC.getGame();
		if (what != NOBODY_ELSE)
			GC.getInitCore().setSlotStatus((PlayerTypes)1, SS_TAKEN);
		GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
		GC.getInitCore().setType(GAME_MP_NEW);
		game.setMPOption(MPOPTION_SIMULTANEOUS_TURNS, what != NO_SIMULTANEOUS_TURNS);
		CvUnit* unit = GET_PLAYER((PlayerTypes)0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5, 5);
		game.setTurnSlice(100);
		unit->setXY(6, 5);
		CHECK_EQUAL(100, unit->getLastMoveTurn());
		game.setTurnSlice(what == EARLY_MOVE ? 100 + wait : 110);
		unit->getGroup()->doTurn();
		CHECK_EQUAL(what == NORMAL ? wait - 10 : 0, unit->getGroup()->getMissionTimer());
		CHECK_EQUAL(what == NORMAL, unit->getGroup()->isBusy());
		game.setMPOption(MPOPTION_SIMULTANEOUS_TURNS, false);
		GC.getInitCore().setType(GAME_SP_NEW);
	}
}
