#include "engine/HumanPlayer.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static void start(int seed)
{
	startGame("ERA_RENAISSANCE", seed);
	playTurns(4);
	for (int i = 0; i < 4; i++)
	{
		player(i).setGold(1000);
		for (int j = 0; j < i; j++)
			GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
		// Something to trade
		player(i).getCapitalCity()->changeFreeBonus(type<BonusTypes>(i % 2 ? "BONUS_IRON" : "BONUS_HORSE"), 2);
		player(i).getCapitalCity()->changeFreeBonus(type<BonusTypes>(i % 2 ? "BONUS_WINE" : "BONUS_SPICES"), 2);
		GET_TEAM((TeamTypes)i).setHasTech(type<TechTypes>(i % 2 ? "TECH_ECONOMICS" : "TECH_CHEMISTRY"), true, (PlayerTypes)i, false, false);
	}
}

static std::vector<int> availableBonuses()
{
	std::vector<int> result;
	for (int i = 0; i < 4; i++)
		for (int bonus = 0; bonus < GC.getNumBonusInfos(); bonus++)
			result.push_back(player(i).getNumAvailableBonuses((BonusTypes)bonus));
	return result;
}

// Everything that a player can put on the table, given to every other player. Afterwards, the deals are cancelled.
static int giveEverything(int from, int to)
{
	int given = 0;
	CLinkList<TradeData> table, nothing;
	player(from).buildTradeTable((PlayerTypes)to, table);
	for (CLLNode<TradeData>* node = table.head(); node; node = table.next(node))
	{
		TradeData item = node->m_data;
		if (item.m_eItemType == TRADE_GOLD || item.m_eItemType == TRADE_GOLD_PER_TURN)
			item.m_iData = 5;
		if (item.m_eItemType == TRADE_SURRENDER || item.m_eItemType == TRADE_VASSAL || item.m_eItemType == TRADE_PERMANENT_ALLIANCE)
			continue; // see test_wars_and_diplomacy.cpp
		if (!player(from).canTradeItem((PlayerTypes)to, item))
			continue;
		const std::string what = "deal " + std::to_string(from) + " to " + std::to_string(to) + ", item " + std::to_string(item.m_eItemType) + " " + std::to_string(item.m_iData);
		const std::vector<int> bonuses = availableBonuses();
		const int gold = player(from).getGold() + player(to).getGold();
		CLinkList<TradeData> ours, theirs;
		ours.insertAtEnd(item);
		if (CvDeal::isDual((TradeableItems)item.m_eItemType))
			theirs.insertAtEnd(item);
		GC.getGame().implementDeal((PlayerTypes)from, (PlayerTypes)to, &ours, &theirs);
		given++;
		if (item.m_eItemType != TRADE_CIVIC) // changing a civic costs gold
			CHECK_EQUAL(gold, player(from).getGold() + player(to).getGold());
		checkTotals(what);
		int loop;
		for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
			deal->kill();
		if (bonuses != availableBonuses() && item.m_eItemType != TRADE_CITIES && item.m_eItemType != TRADE_TECHNOLOGIES)
			failTest(__FILE__, __LINE__, what + " changes the available resources after it has ended");
		checkTotals(what + ", cancelled");
	}
	return given;
}

TEST(deals)
{
	int given = 0;
	start(4);
	HumanPlayer human(1);
	for (int from = 0; from < 4; from++)
		for (int to = 0; to < 4; to++)
			if (from != to && !GET_TEAM((TeamTypes)from).isAtWar((TeamTypes)to))
				given += giveEverything(from, to);
	CHECK(given > 20);
	human.playTurns(3, 0);
}

// What a human player can answer when an AI player asks for something
TEST(answers_in_diplomacy)
{
	start(7);
	HumanPlayer human(1);
	for (int event = 0; event < NUM_DIPLOEVENT_TYPES; event++)
	{
		int data1 = -1, data2 = -1;
		switch (event)
		{
		case DIPLOEVENT_JOIN_WAR: case DIPLOEVENT_STOP_TRADING: data1 = 2; break;
		case DIPLOEVENT_RESEARCH_TECH: data1 = type<TechTypes>("TECH_PHYSICS"); break;
		case DIPLOEVENT_TARGET_CITY: data1 = 2; data2 = player(2).getCapitalCity()->getID(); break;
		case DIPLOEVENT_SET_WARPLAN: data1 = NO_TEAM; data2 = NO_WARPLAN; break;
		}
		player(1).handleDiploEvent((DiploEventTypes)event, (PlayerTypes)0, data1, data2);
		checkTotals("diplomacy " + std::to_string(event));
	}
	human.playTurns(3, 10);
}

// Saved games contain the whole struct. Bytes that nobody sets would make two saves of the same game differ.
TEST(trade_items_have_no_random_bytes)
{
	TradeData item, same;
	memset(&item, 0xAB, sizeof(TradeData));
	memset(&same, 0xCD, sizeof(TradeData));
	setTradeItem(&item, TRADE_GOLD, 5);
	setTradeItem(&same, TRADE_GOLD, 5);
	CHECK(memcmp(&item, &same, sizeof(TradeData)) == 0);
}

// A leader who should stop trading with a rival only loses the deals with that rival.
TEST(the_price_for_an_embargo_only_contains_deals_with_the_rival)
{
	start(4);
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
		deal->kill();
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			if (GET_TEAM((TeamTypes)i).isAtWar((TeamTypes)j))
				GET_TEAM((TeamTypes)i).makePeace((TeamTypes)j);
	player(1).AI_setAttitudeExtra((PlayerTypes)2, -100); // The price also depends on the mood, which the payments improve.
	const auto price = [] { return player(0).AI_stopTradingTradeVal((TeamTypes)2, (PlayerTypes)1); };
	const auto give = [](int from, int to)
	{
		CLinkList<TradeData> ours, theirs;
		TradeData gold;
		setTradeItem(&gold, TRADE_GOLD_PER_TURN, 60);
		ours.insertAtEnd(gold);
		GC.getGame().implementDeal((PlayerTypes)from, (PlayerTypes)to, &ours, &theirs);
	};
	give(3, 1);
	CHECK_EQUAL(1, GC.getGame().getNumDeals());
	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + GC.getGame().getPeaceDealLength()); // Now it can be cancelled.
	const int withThird = price();
	GC.getGame().firstDeal(&loop)->kill();
	const int without = price();
	CHECK_EQUAL(without, withThird);
	give(2, 1);
	CHECK_EQUAL(without, price()); // It can't be cancelled yet.
	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + GC.getGame().getPeaceDealLength());
	const int withRival = price();
	GC.getGame().firstDeal(&loop)->kill();
	CHECK(withRival > price() + 100);
}

// Payments start with the deal, in both directions, and end with it.
TEST(payments_end_with_the_deal)
{
	for (const int payer : {1, 2})
	{
		start(4);
		const int receiver = 3 - payer;
		const auto paid = [](int to, int from) { return player(to).getGoldPerTurnByPlayer((PlayerTypes)from); };
		const int before = paid(receiver, payer), income = player(receiver).getGoldPerTurn();
		CHECK_EQUAL(-before, paid(payer, receiver));
		CLinkList<TradeData> payment, nothing;
		TradeData gold;
		setTradeItem(&gold, TRADE_GOLD_PER_TURN, 7);
		payment.insertAtEnd(gold);
		GC.getGame().implementDeal((PlayerTypes)1, (PlayerTypes)2, payer == 1 ? &payment : &nothing, payer == 1 ? &nothing : &payment);
		CHECK_EQUAL(before + 7, paid(receiver, payer));
		CHECK_EQUAL(-before - 7, paid(payer, receiver));
		CHECK_EQUAL(income + 7, player(receiver).getGoldPerTurn());
		int loop;
		CvDeal* deal = GC.getGame().firstDeal(&loop);
		for (; deal; deal = GC.getGame().nextDeal(&loop))
		{
			const CLLNode<TradeData>* item = deal->getFirstPlayer() == payer ? deal->headFirstTradesNode() : deal->getSecondPlayer() == payer ? deal->headSecondTradesNode() : NULL;
			if (item && item->m_data.m_eItemType == TRADE_GOLD_PER_TURN && item->m_data.m_iData == 7)
				break;
		}
		CHECK(deal != NULL);
		deal->kill();
		CHECK_EQUAL(before, paid(receiver, payer));
		CHECK_EQUAL(-before, paid(payer, receiver));
		checkTotals("after the payments");
	}
}
