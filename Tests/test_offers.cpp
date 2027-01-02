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
	while (team(0).getPower(true) < 2 * team(1).getPower(true)) // A much stronger AI would want more than peace.
		player(0).initUnit(type<UnitTypes>("UNIT_CUIRASSIER"), player(0).getCapitalCity()->getX(), player(0).getCapitalCity()->getY());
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

TEST(every_item_has_a_text_on_the_diplomacy_screen)
{
	start(3);
	for (const char* key : {"TXT_KEY_TRADE_GOLD_NUM", "TXT_KEY_TRADE_GOLD_PER_TURN_NUM", "TXT_KEY_TRADE_PEACE_TREATY_STRING"})
		gDLL->addText(key, L"%d1", L"", L"");
	player(0).setGold(5000);
	const CivicTypes civic = type<CivicTypes>("CIVIC_SLAVERY");
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_BUDDHISM");
	const TechTypes tech = type<TechTypes>("TECH_MACHINERY");
	const std::wstring thirdTeam = GET_TEAM((TeamTypes)2).getName().GetCString();

	const struct { TradeableItems item; int data; std::wstring text; const char* icon; } items[] = {
		{TRADE_TECHNOLOGIES, tech, GC.getTechInfo(tech).getDescription(), GC.getTechInfo(tech).getButton()},
		{TRADE_CIVIC, civic, GC.getCivicInfo(civic).getDescription(), GC.getCivicInfo(civic).getButton()},
		{TRADE_RELIGION, religion, GC.getReligionInfo(religion).getDescription(), GC.getReligionInfo(religion).getButton()},
		{TRADE_PEACE, 2, thirdTeam, ""},
		{TRADE_WAR, 2, thirdTeam, ""},
		{TRADE_EMBARGO, 2, thirdTeam, ""},
		{TRADE_MAPS, 0, L"WORLD_MAP", ""},
		{TRADE_VASSAL, 0, L"VASSAL", ""},
		{TRADE_SURRENDER, 0, L"CAPITULATE", ""},
		{TRADE_OPEN_BORDERS, 0, L"OPEN_BORDERS", ""},
		{TRADE_DEFENSIVE_PACT, 0, L"DEFENSIVE_PACT", ""},
		{TRADE_PERMANENT_ALLIANCE, 0, L"PERMANENT_ALLIANCE", ""},
		{TRADE_PEACE_TREATY, 0, std::to_wstring(GC.getGame().getPeaceDealLength()), ""},
	};
	CvWString text;
	CvString icon;
	for (const auto& i : items)
		for (int offer = 0; offer < 2; offer++)
		{
			text.clear();
			CHECK(player(0).getItemTradeString((PlayerTypes)1, offer != 0, false, listOf(i.item, i.data).head()->m_data, text, icon));
			if (text.find(i.text) == std::wstring::npos)
				failTest(__FILE__, __LINE__, "wrong text for item " + std::to_string((int)i.item));
			CHECK_EQUAL(std::string(i.icon), std::string(icon.GetCString()));
		}

	// What lies on the table shows its own number, and what could be added shows the most that is possible.
	const struct { TradeableItems item; int most; } gold[] = {{TRADE_GOLD, player(0).AI_maxGoldTrade((PlayerTypes)1)}, {TRADE_GOLD_PER_TURN, player(0).AI_maxGoldPerTurnTrade((PlayerTypes)1)}};
	CHECK(gold[0].most != 7);
	for (const auto& g : gold)
	{
		const TradeData seven = listOf(g.item, 7).head()->m_data;
		CHECK(player(0).getItemTradeString((PlayerTypes)1, true, false, seven, text, icon));
		CHECK_EQUAL(7, std::stoi(text));
		CHECK(player(0).getItemTradeString((PlayerTypes)1, false, false, seven, text, icon));
		CHECK_EQUAL(g.most, std::stoi(text));
	}
	CHECK(!player(0).getItemTradeString((PlayerTypes)1, true, false, listOf(TRADE_ITEM_NONE, 0).head()->m_data, text, icon));
}

// The culture of a city can get very high in a long game.
TEST(famous_cities_belong_to_the_player_who_made_them_famous)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	player(0).found(4, 5);
	player(1).found(15, 5);
	player(0).found(10, 14);
	player(0).found(10, 9);
	CvCity* city = GC.getMap().plot(10, 9)->getPlotCity();
	CHECK_EQUAL(0, (int)city->getLiberationPlayer(false) + 1);
	for (int culture = 1000; culture <= 1000000; culture += culture / 5)
	{
		city->setCulture((PlayerTypes)1, culture, false, false);
		if (city->getLiberationPlayer(false) != 1)
			failTest(__FILE__, __LINE__, "a city with a culture of " + std::to_string(culture) + " belongs to player " + std::to_string(city->getLiberationPlayer(false)));
	}
}

// Gold is worth more to players in financial trouble. An offer of gold has to count what it is worth to the one who gets it.
TEST(gold_is_worth_more_to_players_in_trouble)
{
	for (const int poor : {0, 1, 2})
	{
		start(4);
		connectEverybody();
		HumanPlayer human(1);
		if (poor < 2)
		{
			player(poor).setGold(0);
			player(poor).changeGoldPerTurnByPlayer((PlayerTypes)3, -300);
		}
		for (int i = 0; i < 2; i++)
			CHECK_EQUAL(i == poor, player(i).AI_isFinancialTrouble());
		CHECK_EQUAL(poor == 0 ? 600 : 400, player(0).AI_goldTradeValuePercent());
		setAttitude(1, 0, 50);
		offerEverything(0, 1);
	}
}

// How long a city resists after a conquest depends on how many of its citizens feel that they belong to the conqueror.
TEST(famous_cities_remember_their_nationality)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	player(0).found(4, 5);
	CvCity* city = GC.getMap().plot(4, 5)->getPlotCity();
	for (int culture = 1000; culture <= 1000000; culture += culture / 5)
	{
		city->setCulture((PlayerTypes)0, 3 * culture, false, false);
		city->setCulture((PlayerTypes)1, culture, false, false);
		if (city->calculateCulturePercent((PlayerTypes)0) != 75 || city->calculateTeamCulturePercent((TeamTypes)1) != 25)
			failTest(__FILE__, __LINE__, "with a culture of " + std::to_string(culture) + ", " + std::to_string(city->calculateCulturePercent((PlayerTypes)0)) + "% are English and " + std::to_string(city->calculateTeamCulturePercent((TeamTypes)1)) + "% French");
	}
}

static std::string describe(const std::vector<TradeData>& items)
{
	std::string result;
	for (const TradeData& item : items)
		result += " " + std::to_string(item.m_eItemType) + ":" + std::to_string(item.m_iData);
	return result;
}

static bool containsMoney(const std::vector<TradeData>& items)
{
	for (const TradeData& item : items)
		if (item.m_eItemType == TRADE_GOLD || item.m_eItemType == TRADE_GOLD_PER_TURN)
			return true;
	return false;
}

static bool accepts(int ai, int human, const std::vector<TradeData>& theirs, const std::vector<TradeData>& ours)
{
	TradeList theirList, ourList;
	for (const TradeData& item : theirs) theirList.insertAtEnd(item);
	for (const TradeData& item : ours) ourList.insertAtEnd(item);
	return player(ai).AI_considerOffer((PlayerTypes)human, &theirList, &ourList);
}

// Whoever accepts a deal also accepts it with a gift on top, or if they have to give less. Only money for money is always refused.
static int improveOffers(const char* era, int seed, int rounds)
{
	startGame(era, seed);
	playTurns(5);
	connectEverybody();
	HumanPlayer human(1);
	CvRandom random;
	random.init(seed);
	int accepted = 0;
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	for (int i = 0; i < 4; i++)
		player(i).setGold(500);
	for (int ai = 1; ai < 4; ai++)
	{
		if (!player(ai).isAlive() || !player(0).isAlive() || team(ai).isAtWar((TeamTypes)0))
			continue;
		for (int attitude : {0, 10})
		{
			setAttitude(ai, 0, attitude);
			const std::vector<TradeData> theirs = tradeTable(0, ai), ours = tradeTable(ai, 0);
			if (theirs.empty() || ours.empty())
				continue;
			for (int round = 0; round < rounds; round++)
			{
				std::vector<TradeData> give, get;
				const auto add = [&](std::vector<TradeData>& list, const std::vector<TradeData>& all)
				{
					TradeData item = all[random.get(all.size(), "item")];
					if (item.m_eItemType == TRADE_GOLD)
						item.m_iData = 1 + random.get(400, "gold");
					for (const TradeData& other : list)
						if (other.m_eItemType == item.m_eItemType && (other.m_iData == item.m_iData || item.m_eItemType == TRADE_GOLD || item.m_eItemType == TRADE_GOLD_PER_TURN))
							return;
					list.push_back(item);
				};
				const int numGive = 1 + random.get(3, "their items"), numGet = 1 + random.get(2, "our items");
				for (int i = 0; i < numGive; i++) add(give, theirs);
				for (int i = 0; i < numGet; i++) add(get, ours);
				if (!accepts(ai, 0, give, get))
					continue;
				accepted++;
				std::vector<TradeData> more = give, less = get;
				add(more, theirs);
				if (!(containsMoney(more) && containsMoney(get)) && !accepts(ai, 0, more, get))
					failTest(__FILE__, __LINE__, "AI " + std::to_string(ai) + " accepts" + describe(give) + " for" + describe(get) + ", but not" + describe(more));
				less.erase(less.begin() + random.get(less.size(), "less"));
				if (!less.empty() && !accepts(ai, 0, give, less))
					failTest(__FILE__, __LINE__, "AI " + std::to_string(ai) + " gives" + describe(get) + " for" + describe(give) + ", but not" + describe(less));
			}
		}
	}
	return accepted;
}

TEST(a_better_offer_is_never_refused)
{
	int accepted = 0;
	for (const char* era : {"ERA_CLASSICAL", "ERA_RENAISSANCE", "ERA_MODERN"})
		accepted += improveOffers(era, 21, 400);
	if (getenv("SHOW_TURNS"))
		printf("accepted %d\n", accepted);
	CHECK(accepted > 200);
}
