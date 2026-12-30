#include "engine/WholeGame.h"

// Random deals, wars, vassals and alliances. After each of them, the relations between the teams must make sense.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

typedef CLinkList<TradeData> TradeList;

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

static void checkRelations(const std::string& when)
{
	const auto check = [&](bool ok, const std::string& what, int i, int j)
	{
		if (!ok)
			failTest(__FILE__, __LINE__, "after " + when + ": " + what + " (teams " + std::to_string(i) + " and " + std::to_string(j) + ")");
	};
	for (int i = 0; i < 4; i++)
	{
		if (!team(i).isAlive())
			continue;
		int masters = 0;
		for (int j = 0; j < 4; j++)
		{
			if (i == j || !team(j).isAlive())
				continue;
			const TeamTypes a = (TeamTypes)i, b = (TeamTypes)j;
			const bool war = team(i).isAtWar(b);
			masters += team(i).isVassal(b);
			check(war == team(j).isAtWar(a), "only one is at war", i, j);
			check(team(i).isHasMet(b) == team(j).isHasMet(a), "only one has met the other", i, j);
			check(team(i).isOpenBorders(b) == team(j).isOpenBorders(a), "only one has open borders", i, j);
			check(team(i).isDefensivePact(b) == team(j).isDefensivePact(a), "only one has a defensive pact", i, j);
			check(team(i).isForcePeace(b) == team(j).isForcePeace(a), "only one is bound to peace", i, j);
			check(!war || !team(i).isOpenBorders(b), "open borders in a war", i, j);
			check(!war || !team(i).isDefensivePact(b), "defensive pact in a war", i, j);
			check(!war || !team(i).isVassal(b), "vassal at war with its master", i, j);
			check(!war || team(i).AI_getWarPlan(b) != NO_WARPLAN, "war without a plan", i, j);
			check(!(team(i).isVassal(b) && team(j).isAVassal()), "vassal of a vassal", i, j);
			if (team(i).isVassal(b))
				for (int k = 0; k < 4; k++)
					if (k != i && k != j && team(k).isAlive() && !team(k).isVassal(b))
						check(team(i).isAtWar((TeamTypes)k) == team(j).isAtWar((TeamTypes)k), "vassal and master have different wars, with " + std::to_string(k), i, j);
		}
		check(masters <= 1, "several masters", i, masters);
	}
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
	{
		const int first = player(deal->getFirstPlayer()).getTeam(), second = player(deal->getSecondPlayer()).getTeam();
		check(!team(first).isAtWar((TeamTypes)second), "a deal in a war", first, second);
		check(player(deal->getFirstPlayer()).isAlive() && player(deal->getSecondPlayer()).isAlive(), "a deal with the dead", first, second);
	}
	checkTotals(when);
}

static std::map<std::string, int> randomDiplomacy(const char* era, int seed, int actions)
{
	startGame(era, seed);
	playTurns(4);
	CvGame& game = GC.getGame();
	game.setOption(GAMEOPTION_PERMANENT_ALLIANCES, true);
	game.setOption(GAMEOPTION_NO_TECH_TRADING, false);
	for (int i = 0; i < 4; i++)
	{
		player(i).setGold(3000);
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
			if (GC.getTechInfo((TechTypes)tech).isPermanentAllianceTrading() || GC.getTechInfo((TechTypes)tech).isVassalStateTrading() || GC.getTechInfo((TechTypes)tech).isDefensivePactTrading())
				team(i).setHasTech((TechTypes)tech, true, (PlayerTypes)i, false, false);
	}
	CvRandom random;
	random.init(seed);
	std::map<std::string, int> done;
	for (int action = 0; action < actions; action++)
	{
		const int from = random.get(4), to = random.get(4);
		const TeamTypes a = player(from).getTeam(), b = player(to).getTeam();
		if (from == to || !player(from).isAlive() || !player(to).isAlive())
			continue;
		std::string what;
		switch (random.get(10))
		{
		case 0:
			if (a == b || !team(a).canDeclareWar(b))
				continue;
			what = "war";
			team(a).declareWar(b, random.get(2) == 0, (WarPlanTypes)(WARPLAN_LIMITED + random.get(2)));
			break;
		case 1:
			if (a == b || !team(a).isAtWar(b) || team(a).isAVassal() || team(b).isAVassal())
				continue;
			what = "peace";
			team(a).makePeace(b);
			break;
		case 2:
			if (a == b || team(a).isAVassal() || team(b).isAVassal() || random.get(4))
				continue;
			what = "vassal";
			team(a).assignVassal(b, random.get(2) == 0);
			break;
		case 3:
		{
			std::vector<CvDeal*> deals;
			int loop;
			for (CvDeal* deal = game.firstDeal(&loop); deal; deal = game.nextDeal(&loop))
				deals.push_back(deal);
			if (deals.empty())
				continue;
			what = "end of a deal";
			deals[random.get((unsigned short)deals.size())]->kill();
			break;
		}
		case 4:
			if (random.get(3))
				continue;
			what = "turn";
			playTurns(1);
			break;
		default:
		{
			if (!player(from).canContact((PlayerTypes)to))
				continue;
			const std::vector<TradeData> table = tradeTable(from, to);
			if (table.empty())
				continue;
			// Each kind of item has the same chance. There are many more technologies than pacts.
			std::set<int> kinds;
			for (const TradeData& item : table)
				kinds.insert(item.m_eItemType);
			auto kind = kinds.begin();
			std::advance(kind, random.get((unsigned short)kinds.size()));
			std::vector<TradeData> items;
			for (const TradeData& item : table)
				if (item.m_eItemType == *kind)
					items.push_back(item);
			const TradeData item = items[random.get((unsigned short)items.size())];
			if ((item.m_eItemType == TRADE_PERMANENT_ALLIANCE && random.get(6)) || item.m_eItemType == TRADE_CITIES)
				continue;
			if (item.m_eItemType == TRADE_PEACE && team(item.m_iData).isAVassal())
				continue; // the AI always refuses this (DENIAL_VASSAL)
			TradeList ours, theirs;
			ours.insertAtEnd(item);
			if (CvDeal::isDual((TradeableItems)item.m_eItemType))
			{
				if (!player(to).canTradeItem((PlayerTypes)from, item))
					continue;
				theirs.insertAtEnd(item);
			}
			if (team(a).isAtWar(b) && !CvDeal::isEndWar((TradeableItems)item.m_eItemType))
				continue; // the player can only talk about peace
			what = "deal " + std::to_string(item.m_eItemType);
			game.implementDeal((PlayerTypes)from, (PlayerTypes)to, &ours, &theirs);
		}
		}
		done[what]++;
		checkRelations(std::to_string(action) + ". action, " + what + " (" + std::to_string(from) + ", " + std::to_string(to) + ")");
		if (game.getGameState() != GAMESTATE_ON)
			break;
	}
	for (int i = 0; i < 3 && game.getGameState() == GAMESTATE_ON; i++) // somebody can win by conquest or together with an ally
		playTurns(1);
	if (getenv("SHOW_TURNS"))
		for (const auto& entry : done)
			printf("%s: %d\n", entry.first.c_str(), entry.second);
	return done;
}

TEST(random_diplomacy_in_the_renaissance) { CHECK(randomDiplomacy("ERA_RENAISSANCE", 4, 400).size() > 10); }
TEST(random_diplomacy_in_the_modern_era) { CHECK(randomDiplomacy("ERA_MODERN", 5, 400).size() > 10); }
TEST(random_diplomacy_in_the_industrial_era) { CHECK(randomDiplomacy("ERA_INDUSTRIAL", 6, 400).size() > 10); }

// A vassal can pay somebody to attack its master. That also leads to a war between the two partners of the deal.
TEST(a_vassal_can_hire_somebody_against_its_master)
{
	startGame("ERA_RENAISSANCE", 4);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	team(2).assignVassal((TeamTypes)1, true);
	player(1).setGold(500);
	player(3).setGold(0);
	TradeList war, gold;
	TradeData item;
	setTradeItem(&item, TRADE_WAR, 2);
	war.insertAtEnd(item);
	setTradeItem(&item, TRADE_GOLD, 100);
	gold.insertAtEnd(item);
	CHECK(player(3).canTradeItem((PlayerTypes)1, war.head()->m_data));
	GC.getGame().implementDeal((PlayerTypes)3, (PlayerTypes)1, &war, &gold);
	CHECK(team(3).isAtWar((TeamTypes)2));
	CHECK(team(3).isAtWar((TeamTypes)1));
	checkRelations("the war");
	CHECK_EQUAL(100, player(3).getGold()); // paid, although the partners are enemies now
	int loop, vassalDeals = 0;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
		vassalDeals += deal->isVassalDeal();
	CHECK_EQUAL(1, vassalDeals);
	team(2).freeVassal((TeamTypes)1);
	CHECK(!team(1).isAVassal());
	playTurns(2);
}

// The power of the vassal is compared with its power at the time of the deal. So the cities have to change hands first.
TEST(cities_change_hands_before_a_surrender)
{
	for (bool first : {true, false})
	{
		startGame("ERA_RENAISSANCE", 4);
		playTurns(4);
		team(0).meet((TeamTypes)1, false);
		team(1).declareWar((TeamTypes)0, false, WARPLAN_TOTAL);
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
			if (GC.getTechInfo((TechTypes)tech).isVassalStateTrading())
				team(0).setHasTech((TechTypes)tech, true, (PlayerTypes)0, false, false);
		CvCity* capital = player(1).getCapitalCity();
		CvCity* second = NULL;
		int loop;
		for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop))
			if (city != capital)
				second = city;
		if (!second)
		{
			for (int i = 0; i < GC.getMap().numPlots() && !second; i++)
			{
				CvPlot* plot = GC.getMap().plotByIndex(i);
				if (plot->area() == capital->area() && player(1).canFound(plot->getX(), plot->getY()))
				{
					player(1).found(plot->getX(), plot->getY());
					second = plot->getPlotCity();
				}
			}
		}
		CHECK(second != NULL);
		TradeList surrender, nothing;
		TradeData item;
		setTradeItem(&item, TRADE_SURRENDER, 0);
		surrender.insertAtEnd(item);
		setTradeItem(&item, TRADE_CITIES, second->getID());
		surrender.insertAtEnd(item);
		if (first)
			GC.getGame().implementDeal((PlayerTypes)1, (PlayerTypes)0, &surrender, &nothing, true);
		else
			GC.getGame().implementDeal((PlayerTypes)0, (PlayerTypes)1, &nothing, &surrender, true);
		CHECK(team(1).isVassal((TeamTypes)0));
		CHECK_EQUAL(1, player(1).getNumCities());
		CHECK_EQUAL(team(1).getTotalLand(false), team(1).getVassalPower());
	}
}
