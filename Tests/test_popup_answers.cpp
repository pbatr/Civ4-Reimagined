#include "engine/HumanPlayer.h"

// Popups that only open in special situations: does the answer have the effect that the player expects?

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static CvPopupInfo makePopup(ButtonPopupTypes type, int data1 = -1, int data2 = -1)
{
	CvPopupInfo popup(type);
	popup.setData1(data1);
	popup.setData2(data2);
	return popup;
}

// The numbers of all buttons that the popup offers
static std::vector<int> buttonsOf(HumanPlayer& human, const CvPopupInfo& popup)
{
	TestEngine::UserInterface& user = TestEngine::userInterface();
	user.popups.clear();
	user.popups.push_back(std::unique_ptr<CvPopupInfo>(new CvPopupInfo(popup)));
	user.buttons.clear();
	human.answerPopup(INT_MAX); // which only opens it
	return std::vector<int>(user.buttons.begin(), user.buttons.end());
}

// Clicks on the button with the number, and carries out the orders that follow.
static bool answer(HumanPlayer& human, const CvPopupInfo& popup, int button)
{
	const std::vector<int> buttons = buttonsOf(human, popup);
	const auto found = std::find(buttons.begin(), buttons.end(), button);
	if (found == buttons.end())
		return false;
	TestEngine::UserInterface& user = TestEngine::userInterface();
	user.popups.push_back(std::unique_ptr<CvPopupInfo>(new CvPopupInfo(popup)));
	human.answerPopup((int)(found - buttons.begin()));
	user.popups.clear();
	human.executeOrders();
	return true;
}

static CvCity* foundCity(int owner, int x, int y)
{
	player(owner).found(x, y);
	return GC.getMap().plot(x, y)->getPlotCity();
}

// The first player owns the capital in the south, and three cities in the north. Water separates them.
static void startWithColonies()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE", 28);
	for (int x = 0; x < GC.getMap().getGridWidth(); x++)
		for (int y = 10; y <= 12; y++)
			GC.getMap().plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	for (int i = 0; i < 2; i++)
		player(i).setCurrentEra(type<EraTypes>("ERA_RENAISSANCE"));
	foundCity(1, 22, 5);
	foundCity(0, 5, 4);
	foundCity(0, 5, 16);
	foundCity(0, 10, 16);
	foundCity(0, 15, 16);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < 2; i++)
		team(i).AI_updateAreaStragies(); // which happens at the start of the first turn
}

TEST(a_colony_can_be_released)
{
	startWithColonies();
	HumanPlayer human(1);
	const CvPopupInfo popup = makePopup(BUTTONPOPUP_FREE_COLONY);
	const int colony = GC.getMap().plot(5, 16)->getArea();
	const std::vector<int> buttons = buttonsOf(human, popup);
	CHECK_EQUAL((size_t)2, buttons.size()); // the colony, and "never mind"
	CHECK(answer(human, popup, 0));
	CHECK_EQUAL(4, player(0).getNumCities());

	CHECK(answer(human, popup, colony));
	CHECK_EQUAL(1, player(0).getNumCities());
	const PlayerTypes released = GC.getMap().plot(5, 16)->getOwner();
	CHECK(released > 1);
	if (released <= 1)
		return;
	CHECK_EQUAL(3, player(released).getNumCities());
	CHECK_EQUAL(0, (int)player(released).getParent());
	CHECK(GET_TEAM(player(released).getTeam()).isVassal((TeamTypes)0));
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		CHECK_EQUAL(team(0).isHasTech((TechTypes)i), GET_TEAM(player(released).getTeam()).isHasTech((TechTypes)i));
	checkTotals("after the release");
	int loop;
	for (const CvArea* area = GC.getMap().firstArea(&loop); area; area = GC.getMap().nextArea(&loop))
		CHECK_EQUAL((int)AREAAI_NEUTRAL, (int)area->getAreaAIType(player(released).getTeam())); // It isn't at war.

	// A single city that is founded there later can only be given to the former colony.
	CvCity* city = foundCity(0, 20, 16);
	const int id = city->getID();
	CHECK(answer(human, popup, -id));
	CHECK(!player(0).getCity(id));
	CHECK_EQUAL((int)released, (int)GC.getMap().plot(20, 16)->getPlotCity()->getOwner());
	checkTotals("after the gift");
	CHECK_EQUAL((size_t)1, buttonsOf(human, popup).size()); // only "never mind"
	human.playTurns(3, 0);
	checkTotals("later");
}

TEST(an_empire_without_colonies_has_nothing_to_release)
{
	startGame("ERA_MODERN", 6);
	HumanPlayer human(1);
	CHECK_EQUAL((size_t)1, buttonsOf(human, makePopup(BUTTONPOPUP_FREE_COLONY)).size());
}

TEST(the_space_ship_only_starts_after_yes)
{
	startGame("ERA_MODERN", 2);
	playTurns(3);
	const VictoryTypes victory = type<VictoryTypes>("VICTORY_SPACE_RACE");
	GC.getInitCore().setVictory(victory, true);
	HumanPlayer human(2);
	const CvPopupInfo popup = makePopup(BUTTONPOPUP_LAUNCH, victory);
	CHECK(buttonsOf(human, popup).empty()); // There is no ship.
	for (int i = 0; i < GC.getNumProjectInfos(); i++)
		team(0).changeProjectCount((ProjectTypes)i, std::max(0, GC.getProjectInfo((ProjectTypes)i).getVictoryThreshold(victory)));
	CHECK(answer(human, popup, 1));
	CHECK_EQUAL(-1, team(0).getVictoryCountdown(victory));
	CHECK(answer(human, popup, 0));
	CHECK_EQUAL(team(0).getVictoryDelay(victory), team(0).getVictoryCountdown(victory));
	CHECK(buttonsOf(human, popup).empty()); // It is on its way.
}

TEST(a_new_civic_can_be_adopted_at_once)
{
	startGame("ERA_RENAISSANCE", 4);
	playTurns(3);
	HumanPlayer human(4);
	CvPlayerAI& p = player(0);
	int adopted = 0;
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
	{
		const CivicTypes civic = (CivicTypes)i;
		const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType();
		p.changeAnarchyTurns(-p.getAnarchyTurns());
		p.setRevolutionTimer(0);
		p.setGold(10000);
		const CvPopupInfo popup = makePopup(BUTTONPOPUP_CHANGECIVIC, option, civic);
		std::vector<CivicTypes> expected;
		for (int j = 0; j < GC.getNumCivicOptionInfos(); j++)
			expected.push_back(p.getCivics((CivicOptionTypes)j));
		std::vector<CivicTypes> wanted = expected;
		wanted[option] = civic;
		const bool possible = p.canDoCivics(civic) && p.getCivics(option) != civic && p.canRevolution(&wanted[0]); // Not every civic fits the ideology.
		if (!possible)
			continue; // Then the game doesn't ask.
		CHECK(answer(human, popup, 1)); // no
		CHECK(p.getCivics(option) == expected[option]);
		expected[option] = civic;
		const int cost = p.getCivicChangeGoldCost(&expected[0]);
		CHECK(answer(human, popup, 0)); // yes
		for (int j = 0; j < GC.getNumCivicOptionInfos(); j++)
			CHECK_EQUAL((int)expected[j], (int)p.getCivics((CivicOptionTypes)j));
		CHECK_EQUAL(0, p.getAnarchyTurns());
		CHECK_EQUAL(10000 - cost, p.getGold());
		adopted++;
	}
	CHECK(adopted > 3);
	checkTotals("after the revolutions");
}

// The first player leads the United Nations.
static VoteSourceTypes leadTheUnitedNations(HumanPlayer& human)
{
	const BuildingTypes building = type<BuildingTypes>("BUILDING_UNITED_NATIONS");
	const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(building).getVoteSourceType();
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	player(0).getCapitalCity()->setNumRealBuilding(building, 1);
	VoteTriggeredData data;
	data.setID(-1);
	data.eVoteSource = source;
	for (int i = 0; i < GC.getNumVoteInfos(); i++)
		if (GC.getVoteInfo((VoteTypes)i).isSecretaryGeneral() && GC.getVoteInfo((VoteTypes)i).isVoteSourceType(source))
			data.kVoteOption.eVote = (VoteTypes)i;
	GC.getGame().setVoteOutcome(data, (PlayerVoteTypes)0);
	CHECK_EQUAL(0, (int)GC.getGame().getSecretaryGeneral(source));
	return source;
}

TEST(the_secretary_general_chooses_a_resolution_and_votes)
{
	startGame("ERA_MODERN", 6);
	playTurns(3);
	HumanPlayer human(6);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CvGame& game = GC.getGame();
	const VoteSourceTypes source = leadTheUnitedNations(human);
	int chosen = 0;
	for (int round = 0; round < 6; round++)
	{
		const VoteSelectionData* selection = game.addVoteSelection(source);
		if (!selection)
			continue;
		const int id = selection->getID(), options = (int)selection->aVoteOptions.size();
		const VoteTypes vote = selection->aVoteOptions[round % options].eVote;
		const CvPopupInfo popup = makePopup(BUTTONPOPUP_CHOOSEELECTION, id);
		CHECK_EQUAL((size_t)options + 1, buttonsOf(human, popup).size()); // and "none"
		// Every member votes after the choice. The own vote comes with another popup.
		const std::vector<int> buttons = buttonsOf(human, popup);
		user.popups.push_back(std::unique_ptr<CvPopupInfo>(new CvPopupInfo(popup)));
		human.answerPopup(round % options);
		user.popups.clear();
		CHECK_EQUAL((size_t)1, user.orders.size());
		game.setVoteChosen(round % options, id); // what the order does
		user.orders.clear();
		CHECK(!game.getVoteSelection(id));
		CHECK_EQUAL((size_t)1, user.popups.size());
		if (user.popups.empty())
			return;
		const CvPopupInfo question(*user.popups.front());
		CHECK_EQUAL((int)BUTTONPOPUP_DIPLOVOTE, (int)question.getButtonPopupType());
		const VoteTriggeredData* triggered = game.getVoteTriggered(question.getData1());
		CHECK(triggered && triggered->kVoteOption.eVote == vote);
		const std::vector<int> votes = buttonsOf(human, question);
		CHECK(votes.size() > 1);
		for (const int button : votes)
		{
			CHECK(answer(human, question, button));
			CHECK_EQUAL(button, (int)game.getPlayerVote((PlayerTypes)0, question.getData1()));
		}
		game.deleteVoteTriggered(question.getData1());
		chosen++;
	}
	CHECK(chosen > 2);
}

// A master can ask vassals for a resource. Who refuses, starts a war.
TEST(vassals_give_the_resource_or_fight)
{
	int given = 0, refused = 0;
	for (int seed = 2; seed < 8; seed++)
	{
		startGame("ERA_RENAISSANCE", seed);
		allowForeignTrade();
		playTurns(3);
		for (int i = 1; i < 4; i++)
			team(0).meet((TeamTypes)i, false);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			if (CvPlot* plot = GC.getMap().plotByIndex(i))
				if (!plot->isWater() && !plot->isPeak())
					plot->setRouteType(type<RouteTypes>("ROUTE_ROAD"), false);
		int resource = 0;
		for (int i = 1; i < 4; i++)
			for (int given = 0; given < 3; resource++)
				if (player(0).getNumAvailableBonuses((BonusTypes)resource) == 0 && ++given)
					player(i).getCapitalCity()->changeFreeBonus((BonusTypes)resource, 1 + given % 2);
		HumanPlayer human(seed);
		for (int i = 1; i < 4; i++)
			team(0).assignVassal((TeamTypes)i, seed % 2 == 0);
		for (int i = 1; i < 4; i++)
		{
			const CvPopupInfo popup = makePopup(BUTTONPOPUP_VASSAL_DEMAND_TRIBUTE, i);
			const std::vector<int> buttons = buttonsOf(human, popup);
			for (const int button : buttons)
			{
				if (button >= GC.getNumBonusInfos() || !team(i).isVassal((TeamTypes)0))
					continue;
				const BonusTypes resource = (BonusTypes)button;
				CHECK_EQUAL(0, player(0).getNumAvailableBonuses(resource));
				if (player(0).getNumAvailableBonuses(resource) > 0 || !answer(human, popup, button))
					continue; // Another vassal has already given it.
				const bool war = team(0).isAtWar((TeamTypes)i);
				if ((war ? 0 : 1) != player(0).getNumAvailableBonuses(resource))
					failTest(__FILE__, __LINE__, std::string(GC.getBonusInfo(resource).getType()) + " from " + std::to_string(i) + (war ? " in war: " : ": ") + std::to_string(player(0).getNumAvailableBonuses(resource))
						+ ", import " + std::to_string(player(0).getBonusImport(resource)) + ", export " + std::to_string(player(i).getBonusExport(resource)) + ", vassal " + std::to_string(team(i).isVassal((TeamTypes)0)));
				(war ? refused : given)++;
			}
		}
		checkTotals("after the tribute");
	}
	if (getenv("SHOW_TURNS"))
		printf("given %d, refused %d\n", given, refused);
	CHECK_USUAL(given > 0);
}

// The button of a deal asks before it cancels the deal, or says that it isn't possible yet.
TEST(a_deal_can_be_cancelled_after_some_turns)
{
	startGame("ERA_RENAISSANCE", 4);
	playTurns(3);
	for (int i = 1; i < 4; i++)
		team(0).meet((TeamTypes)i, false);
	HumanPlayer human(4);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CvGame& game = GC.getGame();
	user.popups.clear();
	CLinkList<TradeData> given, taken;
	TradeData item;
	setTradeItem(&item, TRADE_OPEN_BORDERS, 0);
	given.insertAtEnd(item);
	taken.insertAtEnd(item);
	game.implementDeal((PlayerTypes)0, (PlayerTypes)1, &given, &taken, true);
	CHECK(team(0).isOpenBorders((TeamTypes)1));
	int loop;
	CvDeal* deal = NULL;
	for (CvDeal* d = game.firstDeal(&loop); d; d = game.nextDeal(&loop))
		if (d->getFirstPlayer() == 0 && d->getSecondPlayer() == 1 && d->headFirstTradesNode() && d->headFirstTradesNode()->m_data.m_eItemType == TRADE_OPEN_BORDERS)
			deal = d;
	CHECK(deal);
	if (!deal)
		return;
	const int id = deal->getID();
	CvWidgetDataStruct button = { id, -1, false, WIDGET_DEAL_KILL };
	CHECK(!deal->isCancelable((PlayerTypes)0));
	CvDLLWidgetData::getInstance().executeAction(button);
	CHECK_EQUAL((size_t)1, user.popups.size());
	CHECK_EQUAL((int)BUTTONPOPUP_TEXT, (int)user.popups.front()->getButtonPopupType());
	user.popups.clear();

	game.setGameTurn(game.getGameTurn() + deal->turnsToCancel((PlayerTypes)0));
	CHECK(deal->isCancelable((PlayerTypes)0));
	CvDLLWidgetData::getInstance().executeAction(button);
	CHECK_EQUAL((size_t)1, user.popups.size());
	const CvPopupInfo popup(*user.popups.front());
	CHECK_EQUAL((int)BUTTONPOPUP_DEAL_CANCELED, (int)popup.getButtonPopupType());
	const std::vector<int> buttons = buttonsOf(human, popup);
	CHECK_EQUAL((size_t)2, buttons.size());
	CHECK(answer(human, popup, 1)); // no
	CHECK(team(0).isOpenBorders((TeamTypes)1));
	CHECK(answer(human, popup, 0)); // yes
	CHECK(!team(0).isOpenBorders((TeamTypes)1));
	CHECK(!team(1).isOpenBorders((TeamTypes)0));
	CHECK(!game.getDeal(id));
}
