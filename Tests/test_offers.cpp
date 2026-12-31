#include "engine/HumanPlayer.h"

// How the AI answers when a human player offers a deal

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void start(int seed)
{
	startGame("ERA_RENAISSANCE", seed);
	playTurns(4);
	for (int i = 0; i < 4; i++)
	{
		player(i).setGold(1000);
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
		player(i).getCapitalCity()->changeFreeBonus(type<BonusTypes>(i % 2 ? "BONUS_IRON" : "BONUS_HORSE"), 2);
		player(i).getCapitalCity()->changeFreeBonus(type<BonusTypes>(i % 2 ? "BONUS_WINE" : "BONUS_SPICES"), 2);
		team(i).setHasTech(type<TechTypes>(i % 2 ? "TECH_ECONOMICS" : "TECH_CHEMISTRY"), true, (PlayerTypes)i, false, false);
	}
}

static void setAttitude(int from, int to, int value)
{
	player(from).AI_setAttitudeExtra((PlayerTypes)to, value);
	for (int i = 0; i < 4; i++)
		team(from).AI_updateWorstEnemy();
}

typedef CLinkList<TradeData> TradeList;

static TradeList listOf(TradeableItems item, int data = 0)
{
	TradeData trade;
	setTradeItem(&trade, item, data);
	TradeList result;
	result.insertAtEnd(trade);
	return result;
}

static std::vector<TradeData> tradeTable(int from, int to)
{
	TradeList table;
	std::vector<TradeData> result;
	player(from).buildTradeTable((PlayerTypes)to, table);
	for (CLLNode<TradeData>* node = table.head(); node; node = table.next(node))
	{
		TradeData item = node->m_data;
		if (item.m_eItemType == TRADE_GOLD || item.m_eItemType == TRADE_GOLD_PER_TURN)
			item.m_iData = 5;
		if (player(from).canTradeItem((PlayerTypes)to, item))
			result.push_back(item);
	}
	return result;
}

// Everything that the two can offer each other
static int offerEverything(int human, int ai)
{
	int offers = 0;
	const std::vector<TradeData> theirs = tradeTable(human, ai), ours = tradeTable(ai, human);
	for (int i = -1; i < (int)theirs.size(); i++)
		for (int j = -1; j < (int)ours.size(); j++)
		{
			if (i == -1 && j == -1)
				continue;
			TradeList theirList, ourList, theirInventory, ourInventory, theirCounter, ourCounter;
			if (i >= 0) theirList.insertAtEnd(theirs[i]);
			if (j >= 0) ourList.insertAtEnd(ours[j]);
			player(ai).AI_considerOffer((PlayerTypes)human, &theirList, &ourList);
			player(human).buildTradeTable((PlayerTypes)ai, theirInventory);
			player(ai).buildTradeTable((PlayerTypes)human, ourInventory);
			player(human).updateTradeList((PlayerTypes)ai, theirInventory, theirList, ourList);
			player(ai).updateTradeList((PlayerTypes)human, ourInventory, ourList, theirList);
			const bool deal = player(ai).AI_counterPropose((PlayerTypes)human, &theirList, &ourList, &theirInventory, &ourInventory, &theirCounter, &ourCounter);
			if (getenv("SHOW_TURNS"))
				for (CLLNode<TradeData>* node = theirCounter.head(); node; node = theirCounter.next(node))
					printf("COUNTER %d wants %d\n", deal, node->m_data.m_eItemType);
			if (getenv("SHOW_TURNS"))
				for (CLLNode<TradeData>* node = ourCounter.head(); node; node = ourCounter.next(node))
					printf("COUNTER %d gives %d\n", deal, node->m_data.m_eItemType);
			for (CLLNode<TradeData>* node = theirCounter.head(); node; node = theirCounter.next(node))
				CHECK(player(human).canTradeItem((PlayerTypes)ai, node->m_data));
			for (CLLNode<TradeData>* node = ourCounter.head(); node; node = ourCounter.next(node))
				CHECK(player(ai).canTradeItem((PlayerTypes)human, node->m_data));
			// The AI has to accept what it proposes. (Players can't ask for things that it denies, they are red.)
			if (deal && !team(ai).isAtWar((TeamTypes)human) && (j == -1 || player(ai).getTradeDenial((PlayerTypes)human, ours[j]) == NO_DENIAL))
			{
				for (CLLNode<TradeData>* node = theirCounter.head(); node; node = theirCounter.next(node))
					theirList.insertAtEnd(node->m_data);
				for (CLLNode<TradeData>* node = ourCounter.head(); node; node = ourCounter.next(node))
					ourList.insertAtEnd(node->m_data);
				if (!player(ai).AI_considerOffer((PlayerTypes)human, &theirList, &ourList))
				{
					std::string items;
					for (CLLNode<TradeData>* node = theirList.head(); node; node = theirList.next(node))
						items += " wants " + std::to_string(node->m_data.m_eItemType) + ":" + std::to_string(node->m_data.m_iData);
					for (CLLNode<TradeData>* node = ourList.head(); node; node = ourList.next(node))
						items += " gives " + std::to_string(node->m_data.m_eItemType) + ":" + std::to_string(node->m_data.m_iData);
					failTest(__FILE__, __LINE__, "The AI refuses its own proposal:" + items + " (" + std::to_string(player(ai).AI_dealVal((PlayerTypes)human, &theirList)) + " for " + std::to_string(player(human).AI_dealVal((PlayerTypes)ai, &ourList)) + ")" + (team(ai).AI_getWorstEnemy() == human ? " from its worst enemy" : ""));
				}
			}
			offers++;
		}
	return offers;
}

TEST(the_ai_considers_every_offer)
{
	start(4);
	HumanPlayer human(1);
	int offers = 0;
	for (int attitude : {-50, 0, 50})
		for (int ai = 1; ai < 4; ai++)
		{
			setAttitude(ai, 0, attitude);
			offers += offerEverything(0, ai);
		}
	CHECK(offers > 100);
	checkTotals("offers"); // considering an offer changes nothing
}

// With trade routes between the capitals, they can also bargain over resources.
TEST(the_ai_bargains_over_resources)
{
	for (int seed : {4, 6, 8})
	{
		start(seed);
		connectEverybody();
		HumanPlayer human(1);
		for (int i = 0; i < 4; i++) // Money alone doesn't settle everything.
			player(i).setGold(i == 2 ? 1000 : 0);
		int offers = 0;
		for (int attitude : {0, 50})
			for (int ai = 1; ai < 4; ai++)
			{
				setAttitude(ai, 0, attitude);
				offers += offerEverything(0, ai);
			}
		CHECK(offers > 100);
		checkTotals("bargaining");
	}
}

TEST(the_ai_considers_offers_in_wartime)
{
	start(5);
	HumanPlayer human(1);
	team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	int offers = 0;
	for (int attitude : {-50, 0, 50})
	{
		setAttitude(1, 0, attitude);
		offers += offerEverything(0, 1);
	}
	CHECK(offers > 5);
}

// The worst enemy wants to become a vassal and asks for nothing in return.
TEST(the_worst_enemy_can_become_a_vassal)
{
	start(5);
	HumanPlayer human(1);
	setAttitude(1, 0, -50);
	CHECK_EQUAL(0, (int)team(1).AI_getWorstEnemy());
	const TradeList nothing;
	const TradeList vassal = listOf(TRADE_VASSAL);
	CHECK(player(1).AI_considerOffer((PlayerTypes)0, &vassal, &nothing));
	team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	const TradeList surrender = listOf(TRADE_SURRENDER);
	player(1).AI_considerOffer((PlayerTypes)0, &surrender, &nothing);
}

// The AI is losing a war and wants peace. That must also work if the human player is its worst enemy, which is likely in a war.
TEST(peace_with_the_worst_enemy)
{
	start(5);
	HumanPlayer human(1);
	team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	human.playTurns(12, 0);
	team(0).AI_changeWarSuccess((TeamTypes)1, 200);
	const TradeList peace = listOf(TRADE_PEACE_TREATY);
	for (int other : {-100, 0})
	{
		setAttitude(1, 2, other);
		CHECK_EQUAL(other == 0 ? 0 : 2, (int)team(1).AI_getWorstEnemy());
		CHECK(player(1).AI_considerOffer((PlayerTypes)0, &peace, &peace));
	}
}

// Only the computer of the human player shows the trade screen. If offers without a result changed the game, it would run out of sync.
static void talkAboutEverything(const char* era, int turns, int seed)
{
	startGame(era, seed);
	playTurns(turns);
	for (int i = 1; i < 4; i++)
	{
		team(0).meet((TeamTypes)i, false);
		player(i).setGold(500);
	}
	const HumanPlayer human(seed);
	SavedGame before, after;
	calculateCityRanks();
	saveGame(before);
	int offers = 0;
	for (int i = 1; i < 4; i++)
	{
		offers += offerEverything(0, i);
		for (const TradeData& item : tradeTable(0, i))
			player(0).getTradeDenial((PlayerTypes)i, item);
		for (const TradeData& item : tradeTable(i, 0))
			player(i).getTradeDenial((PlayerTypes)0, item);
		player(i).AI_isWillingToTalk((PlayerTypes)0);
	}
	saveGame(after);
	checkEqual(before, after, "after talking");
	CHECK(offers > 0);
}

TEST(talking_changes_nothing_in_the_renaissance) { talkAboutEverything("ERA_RENAISSANCE", 8, 4); }
TEST(talking_changes_nothing_in_the_modern_era) { talkAboutEverything("ERA_MODERN", 5, 6); }

// The diplomacy screen shows what a player has twice: in the owner's list, and on the table once it's offered. For the
// table, it asks the other player for the text.
TEST(diplomacy_screen_shows_the_same_on_the_table)
{
	start(3);
	gDLL->addText("TXT_KEY_TRADE_RESOURCE", L"%s1 (%d2)", L"", L"");
	const BonusTypes iron = type<BonusTypes>("BONUS_IRON");
	player(0).changeBonusImport(iron, 3);
	player(1).changeBonusImport(iron, 1);
	int loop;
	CvCity* city = player(1).firstCity(&loop);
	while (city && city->isCapital())
		city = player(1).nextCity(&loop);
	CHECK_USUAL(city != NULL);
	if (!city)
		return;
	const int x = city->getX(), y = city->getY();
	city->setCulture((PlayerTypes)1, 100000, false, false);
	player(0).acquireCity(city, false, true, false);
	city = GC.getMap().plot(x, y)->getPlotCity();
	CHECK_EQUAL(1, (int)city->getLiberationPlayer(false));

	CvWString listed, offered;
	CvString icon;
	const TradeData cityItem = listOf(TRADE_CITIES, city->getID()).head()->m_data, ironItem = listOf(TRADE_RESOURCES, iron).head()->m_data;
	for (int to = 1; to < 4; to++)
	{
		CHECK(player(0).getItemTradeString((PlayerTypes)to, false, false, cityItem, listed, icon));
		CHECK(player(to).getItemTradeString((PlayerTypes)0, true, false, cityItem, offered, icon));
		CHECK_EQUAL(to == 1, listed.find(L"TXT_KEY_LIBERATE_CITY") != std::wstring::npos);
		CHECK(listed == offered);
		CHECK(player(0).getItemTradeString((PlayerTypes)to, false, false, ironItem, listed, icon));
		CHECK(player(to).getItemTradeString((PlayerTypes)0, true, false, ironItem, offered, icon));
		CHECK_EQUAL(player(0).getNumAvailableBonuses(iron), std::stoi(listed.substr(listed.find(L"(") + 1)));
		CHECK_EQUAL(player(0).getNumAvailableBonuses(iron), std::stoi(offered.substr(offered.find(L"(") + 1)));
	}
}
