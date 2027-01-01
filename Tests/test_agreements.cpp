#include "engine/WholeGame.h"

// Agreements that end others, and resolutions that nobody needs any more

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct VoteAccess : CvGame
{
	static void count(CvGame& game) { (game.*&VoteAccess::doVoteResults)(); }
};

static void start(const char* era, int seed)
{
	startGame(era, seed);
	playTurns(2);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
		{
			team(i).meet((TeamTypes)j, false);
			if (atWar((TeamTypes)i, (TeamTypes)j))
				team(i).makePeace((TeamTypes)j);
		}
}

// Returns the ID, because deals can disappear.
static int makeDeal(int first, int second, TradeableItems given, int givenData, TradeableItems received, int receivedData, int age)
{
	TradeData item;
	CLinkList<TradeData> ours, theirs;
	setTradeItem(&item, given, givenData);
	ours.insertAtEnd(item);
	if (received != TRADE_ITEM_NONE)
	{
		setTradeItem(&item, received, receivedData);
		theirs.insertAtEnd(item);
	}
	CvGame& game = GC.getGame();
	std::set<int> known;
	int loop;
	for (CvDeal* deal = game.firstDeal(&loop); deal; deal = game.nextDeal(&loop))
		known.insert(deal->getID());
	game.implementDeal((PlayerTypes)first, (PlayerTypes)second, &ours, &theirs, true);
	for (CvDeal* deal = game.firstDeal(&loop); deal; deal = game.nextDeal(&loop))
		if (!known.count(deal->getID()))
		{
			deal->setInitialGameTurn(game.getGameTurn() - age);
			return deal->getID();
		}
	return -1;
}

TEST(an_embargo_ends_the_deals_with_the_victim)
{
	start("ERA_RENAISSANCE", 5);
	CvGame& game = GC.getGame();
	const int length = game.getPeaceDealLength();
	for (int i = 0; i < 4; i++)
		player(i).setGold(1000);
	const int old = makeDeal(1, 2, TRADE_GOLD_PER_TURN, 3, TRADE_ITEM_NONE, 0, length);
	const int young = makeDeal(2, 1, TRADE_GOLD_PER_TURN, 2, TRADE_ITEM_NONE, 0, length - 1);
	const int withAnother = makeDeal(1, 3, TRADE_GOLD_PER_TURN, 1, TRADE_ITEM_NONE, 0, length);
	const int ofAnother = makeDeal(3, 2, TRADE_GOLD_PER_TURN, 1, TRADE_ITEM_NONE, 0, length);
	for (const int deal : {old, young, withAnother, ofAnother})
		CHECK(game.getDeal(deal) != NULL);
	int memories[3][4];
	const MemoryTypes kinds[] = {MEMORY_STOPPED_TRADING, MEMORY_STOPPED_TRADING_RECENT, MEMORY_HIRED_TRADE_EMBARGO};
	for (int kind = 0; kind < 3; kind++)
		for (int i = 0; i < 4; i++)
			memories[kind][i] = player(2).AI_getMemoryCount((PlayerTypes)i, kinds[kind]);

	// Player 0 pays player 1 for it.
	makeDeal(0, 1, TRADE_GOLD, 50, TRADE_EMBARGO, 2, 0);

	CHECK(game.getDeal(old) == NULL);
	CHECK(game.getDeal(young) != NULL); // can't be cancelled yet
	CHECK(game.getDeal(withAnother) != NULL);
	CHECK(game.getDeal(ofAnother) != NULL);
	for (int kind = 0; kind < 3; kind++)
		for (int i = 0; i < 4; i++)
			CHECK_EQUAL(memories[kind][i] + (i == (kind == 2 ? 0 : 1) ? 1 : 0), player(2).AI_getMemoryCount((PlayerTypes)i, kinds[kind]));
	checkTotals("after an embargo");
}

static VoteSourceTypes palace()
{
	return (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>("BUILDING_APOSTOLIC_PALACE")).getVoteSourceType();
}

// Everybody is a full member of the Apostolic Palace.
static void startWithPalace()
{
	start("ERA_MEDIEVAL", 6);
	for (int i = 0; i < 4; i++)
	{
		player(i).getCapitalCity()->setHasReligion((ReligionTypes)0, true, false);
		player(i).setLastStateReligion((ReligionTypes)0);
		if (!player(i).isStateReligion())
			player(i).changeStateReligionCount(1);
	}
	player(0).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>("BUILDING_APOSTOLIC_PALACE"), 1);
	for (int i = 0; i < 4; i++)
		CHECK(player(i).isFullMember(palace()));
}

TEST(resolutions_are_cancelled_when_they_become_impossible)
{
	const VoteSourceTypes source = palace();
	gDLL->addText("TXT_KEY_ELECTION_CANCELLED", L"[cancelled]", L"", L"");
	int openBorders = 0;
	while (!GC.getVoteInfo((VoteTypes)openBorders).isOpenBorders() || !GC.getVoteInfo((VoteTypes)openBorders).isVoteSourceType(source))
		openBorders++;
	for (const bool war : {false, true})
	{
		startWithPalace();
		CvGame& game = GC.getGame();
		GC.getInitCore().setSlotStatus((PlayerTypes)3, SS_TAKEN);
		CHECK(player(3).isHuman());
		for (int i = 0; i < 4; i++)
			for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
				if (GC.getTechInfo((TechTypes)tech).isOpenBordersTrading())
					team(i).setHasTech((TechTypes)tech, true, (PlayerTypes)i, false, false);
		team(0).setOpenBorders((TeamTypes)3, false);
		team(3).setOpenBorders((TeamTypes)0, false);
		VoteSelectionSubData option;
		option.eVote = (VoteTypes)openBorders;
		option.ePlayer = NO_PLAYER;
		option.iCityId = -1;
		option.eOtherPlayer = NO_PLAYER;
		option.szText = L"Open borders";
		CHECK(game.isValidVoteSelection(source, option));
		CHECK(game.canDoResolution(source, option));
		const VoteTriggeredData* vote = game.addVoteTriggered(source, option);
		CHECK(vote != NULL);
		const int id = vote->getID();
		for (int i = 0; i < 4; i++)
			game.castVote((PlayerTypes)i, id, PLAYER_VOTE_YES);
		// All four want it, but two of them start a war before the votes are counted.
		if (war)
			team(1).declareWar((TeamTypes)2, true, WARPLAN_TOTAL);
		TestEngine::userInterface().news.clear();
		VoteAccess::count(game);
		CHECK(game.getVoteTriggered(id) == NULL);
		CHECK_EQUAL(!war, team(0).isOpenBorders((TeamTypes)3));
		int cancelled = 0;
		for (const std::wstring& text : TestEngine::userInterface().news)
			cancelled += text.find(L"[cancelled]") != std::wstring::npos;
		CHECK_EQUAL(war ? 1 : 0, cancelled); // only humans get messages
	}
}

TEST(passengers_stay_on_board_when_a_ship_is_upgraded)
{
	int upgrades = 0;
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
	{
		const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)i);
		if (info.getCargoSpace() <= 0 || info.getDomainCargo() != DOMAIN_LAND)
			continue;
		for (int j = 0; j < GC.getNumUnitInfos(); j++)
		{
			const UnitTypes better = (UnitTypes)j;
			if (!info.getUpgradeUnitClass(GC.getUnitInfo(better).getUnitClassType()))
				continue;
			start("ERA_MODERN", 6);
			const CvPlot* plot = player(0).getCapitalCity()->plot();
			CvUnit* ship = player(0).initUnit((UnitTypes)i, plot->getX(), plot->getY());
			const UnitTypes passenger = type<UnitTypes>(info.getSpecialCargo() == NO_SPECIALUNIT ? "UNIT_INFANTRY" : "UNIT_SPY");
			std::vector<IDInfo> passengers;
			while (ship->cargoSpaceAvailable((SpecialUnitTypes)GC.getUnitInfo(passenger).getSpecialUnitType(), DOMAIN_LAND) > 0)
			{
				CvUnit* unit = player(0).initUnit(passenger, plot->getX(), plot->getY());
				unit->setTransportUnit(ship);
				passengers.push_back(unit->getIDInfo());
			}
			CHECK_EQUAL(info.getCargoSpace(), (int)passengers.size());
			CvUnit* upgraded = player(0).initUnit(better, plot->getX(), plot->getY());
			upgraded->convert(ship);
			CHECK_EQUAL((int)passengers.size(), upgraded->getCargo());
			for (const IDInfo& id : passengers)
				CHECK(::getUnit(id)->getTransportUnit() == upgraded);
			upgrades++;
		}
	}
	CHECK(upgrades >= 5);
}

enum Fate { NOTHING_HAPPENS, NEW_OWNER_DIES, CITY_IS_SOLD };

// Otherwise the city would bring the dead player back to life.
TEST(cities_are_only_assigned_if_both_sides_still_exist)
{
	gDLL->addText("TXT_KEY_ELECTION_CANCELLED", L"[cancelled]", L"", L"");
	int assignCity = 0;
	while (!GC.getVoteInfo((VoteTypes)assignCity).isAssignCity() || !GC.getVoteInfo((VoteTypes)assignCity).isVoteSourceType(palace()))
		assignCity++;
	for (const Fate fate : {NOTHING_HAPPENS, NEW_OWNER_DIES, CITY_IS_SOLD})
	{
		startWithPalace();
		CvGame& game = GC.getGame();
		GC.getInitCore().setSlotStatus((PlayerTypes)3, SS_TAKEN);
		CvPlot* plot = player(1).getCapitalCity()->plot();
		VoteSelectionSubData option;
		option.eVote = (VoteTypes)assignCity;
		option.ePlayer = (PlayerTypes)1;
		option.iCityId = plot->getPlotCity()->getID();
		option.eOtherPlayer = (PlayerTypes)2;
		option.szText = L"A city";
		const int id = game.addVoteTriggered(palace(), option)->getID();
		for (int i = 0; i < 4; i++)
			game.castVote((PlayerTypes)i, id, PLAYER_VOTE_YES);
		if (fate == NEW_OWNER_DIES)
		{
			player(2).killCities();
			player(2).killUnits();
			player(2).setAlive(false);
		}
		if (fate == CITY_IS_SOLD)
			player(0).acquireCity(plot->getPlotCity(), false, true, false);
		TestEngine::userInterface().news.clear();
		VoteAccess::count(game);
		CHECK(game.getVoteTriggered(id) == NULL);
		CHECK_EQUAL(fate == NOTHING_HAPPENS ? 2 : fate == NEW_OWNER_DIES ? 1 : 0, (int)plot->getPlotCity()->getOwner());
		int cancelled = 0;
		for (const std::wstring& text : TestEngine::userInterface().news)
			cancelled += text.find(L"[cancelled]") != std::wstring::npos;
		CHECK_EQUAL(fate == NOTHING_HAPPENS ? 0 : 1, cancelled);
		CHECK_EQUAL(fate != NEW_OWNER_DIES, player(2).isAlive());
		checkTotals("after the resolution");
	}
}
