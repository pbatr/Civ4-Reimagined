#include "engine/HumanPlayer.h"

// The AI contacts the human player: offers, demands, and requests to join a war or to change the religion.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

typedef CLinkList<TradeData> TradeList;

struct Access : CvPlayerAI
{
	static void talk(CvPlayerAI& ai) { (ai.*&Access::AI_doDiplo)(); }
};

static std::string describe(const TradeList& list)
{
	std::string result;
	for (CLLNode<TradeData>* node = list.head(); node; node = list.next(node))
		result += " " + std::to_string(node->m_data.m_eItemType) + ":" + std::to_string(node->m_data.m_iData);
	return result;
}

static void addAll(TradeList& to, const TradeList& from)
{
	for (CLLNode<TradeData>* node = from.head(); node; node = from.next(node))
		to.insertAtEnd(node->m_data);
}

static void checkPossible(int from, int to, const TradeList& items, const std::string& what)
{
	for (CLLNode<TradeData>* node = items.head(); node; node = items.next(node))
		if (!player(from).canTradeItem((PlayerTypes)to, node->m_data))
			failTest(__FILE__, __LINE__, what + ": player " + std::to_string(from) + " can't give" + describe(items));
}

// Does what CvDiplomacy.py does when the player clicks on an answer.
static void answer(HumanPlayer& human, const CvDiploParameters& contact, bool accept)
{
	const PlayerTypes ai = contact.getWhoTalkingTo();
	if (contact.getDiploComment() == -1)
	{
		failTest(__FILE__, __LINE__, "The AI says something that isn't in CIV4DiplomacyInfos.xml");
		return;
	}
	const std::string says = GC.getDiplomacyInfo(contact.getDiploComment()).getType();
	human.done[says + (accept ? " yes" : " no")]++;
	const TradeList &ours = contact.getOurOfferList(), &theirs = contact.getTheirOfferList();
	const bool cancelled = says == "AI_DIPLOCOMMENT_CANCEL_DEAL" || says == "AI_DIPLOCOMMENT_NO_VASSAL";
	if (!cancelled)
	{
		checkPossible(0, ai, ours, says);
		checkPossible(ai, 0, theirs, says);
	}
	static const std::map<std::string, std::pair<int, int>> events = {
		{"AI_DIPLOCOMMENT_ASK_FOR_HELP", {DIPLOEVENT_GIVE_HELP, DIPLOEVENT_REFUSED_HELP}},
		{"AI_DIPLOCOMMENT_DEMAND_TRIBUTE", {DIPLOEVENT_ACCEPT_DEMAND, DIPLOEVENT_REJECTED_DEMAND}},
		{"AI_DIPLOCOMMENT_RELIGION_PRESSURE", {DIPLOEVENT_CONVERT, DIPLOEVENT_NO_CONVERT}},
		{"AI_DIPLOCOMMENT_CIVIC_PRESSURE", {DIPLOEVENT_REVOLUTION, DIPLOEVENT_NO_REVOLUTION}},
		{"AI_DIPLOCOMMENT_JOIN_WAR", {DIPLOEVENT_JOIN_WAR, DIPLOEVENT_NO_JOIN_WAR}},
		{"AI_DIPLOCOMMENT_STOP_TRADING", {DIPLOEVENT_STOP_TRADING, DIPLOEVENT_NO_STOP_TRADING}},
	};
	const auto event = events.find(says);
	if (event != events.end())
		player(ai).handleDiploEvent((DiploEventTypes)(accept ? event->second.first : event->second.second), (PlayerTypes)0, contact.getData(), -1);
	if (says == "AI_DIPLOCOMMENT_DEMAND_TRIBUTE" && !accept && player(ai).AI_demandRebukedWar((PlayerTypes)0))
	{
		human.done["war after a refused demand"]++;
		player(ai).handleDiploEvent(DIPLOEVENT_DEMAND_WAR, (PlayerTypes)0, -1, -1);
	}
	if (accept && !cancelled && ours.getLength() + theirs.getLength() > 0)
	{
		TradeList first, second; // not copied with "=", which would share the items
		addAll(first, ours);
		addAll(second, theirs);
		GC.getGame().implementDeal((PlayerTypes)0, ai, &first, &second);

		// Only now, because the first resource of a kind is worth more than another one
		const bool ongoing = (ours.head() && CvDeal::isAnnual(ours.head()->m_data.m_eItemType)) || (theirs.head() && CvDeal::isAnnual(theirs.head()->m_data.m_eItemType));
		if (says == "AI_DIPLOCOMMENT_OFFER_DEAL" && ongoing && !player(ai).AI_considerOffer((PlayerTypes)0, &ours, &theirs, -1))
			failTest(__FILE__, __LINE__, "The AI would cancel its own offer at the first opportunity: it wants" + describe(ours) + " and gives" + describe(theirs));
	}
	checkTotals("answer to " + says);
}

enum Situation { PEACE, AI_IS_AHEAD, WAR_BETWEEN_AI, AI_IS_VASSAL, HUMAN_IS_VASSAL, AI_HAS_RIVAL, ALLIES, HUMAN_KNOWS_THE_WORLD, AI_CITY_NEAR_HUMAN, MASTER_IS_AHEAD };

static std::map<std::string, int> contacts(const char* era, int seed, int attitude, Situation situation = PEACE)
{
	startGame(era, seed);
	playTurns(4);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	GC.getGame().setOption(GAMEOPTION_NO_TECH_TRADING, false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		if (!GC.getMap().plotByIndex(i)->isWater() && !GC.getMap().plotByIndex(i)->isImpassable())
			GC.getMap().plotByIndex(i)->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true); // for trade
	HumanPlayer human(seed);
	if (situation == WAR_BETWEEN_AI)
		team(1).declareWar((TeamTypes)2, true, WARPLAN_TOTAL);
	if (situation == AI_IS_VASSAL)
		team(0).assignVassal((TeamTypes)1, false);
	if (situation == AI_IS_AHEAD || situation == MASTER_IS_AHEAD)
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
			if (GC.getTechInfo((TechTypes)tech).getEra() <= GC.getGame().getStartEra() + 2 && !GC.getTechInfo((TechTypes)tech).isRepeat())
				for (int ai = 1; ai < (situation == MASTER_IS_AHEAD ? 2 : 4); ai++)
					team(ai).setHasTech((TechTypes)tech, true, (PlayerTypes)ai, false, false);
	if (situation == HUMAN_IS_VASSAL || situation == MASTER_IS_AHEAD)
		team(1).assignVassal((TeamTypes)0, false);
	if (situation == MASTER_IS_AHEAD)
		team(1).assignVassal((TeamTypes)2, false);
	if (situation == AI_HAS_RIVAL)
		for (int ai = 1; ai < 4; ai++)
			player(ai).AI_setAttitudeExtra((PlayerTypes)(ai % 3 + 1), -40);
	if (situation == ALLIES)
	{
		GC.getGame().setOption(GAMEOPTION_PERMANENT_ALLIANCES, true);
		team(0).changePermanentAllianceTradingCount(1);
		for (int i = 0; i < 40; i++) // two others are the strongest
			player(2 + i % 2).initUnit(type<UnitTypes>("UNIT_INFANTRY"), player(2 + i % 2).getCapitalCity()->getX(), player(2 + i % 2).getCapitalCity()->getY());
	}
	if (situation == HUMAN_KNOWS_THE_WORLD)
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	CvPlot* giftPlot = NULL; // The city itself can be conquered, which replaces it by a new one.
	if (situation == AI_CITY_NEAR_HUMAN)
	{
		const CvPlot* home = player(0).getCapitalCity()->plot();
		for (int i = 0; i < GC.getMap().numPlots() && !giftPlot; i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			const int distance = plotDistance(plot->getX(), plot->getY(), home->getX(), home->getY());
			if (distance >= 3 && distance <= 5 && plot->area() == home->area() && !plot->isPeak() && !plot->isCity())
			{
				player(1).found(plot->getX(), plot->getY());
				giftPlot = plot;
			}
		}
		CHECK_USUAL(giftPlot && giftPlot->isCity());
		if (!giftPlot)
			return human.done;
	}
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CvRandom random;
	random.init(seed);
	for (int turn = 0; turn < 6; turn++)
	{
		for (int i = 0; i < 4; i++)
		{
			player(i).setGold(500);
			player(i).getCapitalCity()->changeFreeBonus(type<BonusTypes>(i % 2 ? "BONUS_IRON" : "BONUS_HORSE"), turn == 0 ? 2 : 0);
			player(i).getCapitalCity()->changeFreeBonus(type<BonusTypes>(i % 2 ? "BONUS_WINE" : "BONUS_SPICES"), turn == 0 ? 2 : 0);
		}
		int loop;
		for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
			if (!deal->isVassalDeal())
				deal->kill();
		for (int i = 0; i < 80; i++) // technologies to trade
		{
			const TechTypes tech = (TechTypes)random.get(GC.getNumTechInfos());
			if (player(i % 4).canResearch(tech))
				team(i % 4).setHasTech(tech, true, (PlayerTypes)(i % 4), false, false);
		}
		TradeData openBorders;
		setTradeItem(&openBorders, TRADE_OPEN_BORDERS);
		TradeList ours, theirs;
		ours.insertAtEnd(openBorders);
		theirs.insertAtEnd(openBorders);
		GC.getGame().implementDeal((PlayerTypes)0, (PlayerTypes)(1 + turn % 3), &ours, &theirs); // which others may want to end
		if (situation == AI_HAS_RIVAL)
			for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
				deal->setInitialGameTurn(GC.getGame().getGameTurn() - 100); // new deals can't be cancelled
		for (int ai = 1; ai < 4; ai++)
		{
			const ReligionTypes religion = (ReligionTypes)(ai % 2);
			player(0).getCapitalCity()->setHasReligion(religion, true, false, false);
			player(ai).getCapitalCity()->setHasReligion(religion, true, false, false);
			player(ai).setLastStateReligion(religion);
			player(ai).AI_setAttitudeExtra((PlayerTypes)0, attitude);
			if (situation == ALLIES)
				team(ai).AI_setDefensivePactCounter((TeamTypes)0, 100);
			CvCity* gift = giftPlot ? giftPlot->getPlotCity() : NULL;
			if (gift && ai == 1 && gift->getOwner() == ai)
			{
				gift->setGameTurnAcquired(GC.getGame().getGameTurn() - 4);
				gift->setCulture((PlayerTypes)0, 10000, false, false);
				for (int i = 0; i < NUM_CITY_PLOTS; i++)
					if (CvPlot* plot = gift->getCityIndexPlot(i))
					{
						plot->setCulture((PlayerTypes)0, 100000, false, false);
						if (!plot->isCity())
							plot->setOwner((PlayerTypes)0, false, false);
					}
			}
			for (int i = 0; i < 60 && player(ai).isAlive(); i++)
			{
				if (team(ai).getID() != player(ai).getTeam() || player(0).getTeam() != 0 || team(0).getNumMembers() > 1)
					return human.done; // The human player has an ally now.
				for (int contact = 0; contact < NUM_CONTACT_TYPES; contact++)
					player(ai).AI_changeContactTimer((PlayerTypes)0, (ContactTypes)contact, -player(ai).AI_getContactTimer((PlayerTypes)0, (ContactTypes)contact));
				player(ai).AI_updateAttitudeCache((PlayerTypes)0); // normally once per turn
				Access::talk(player(ai));
				while (!user.contacts.empty())
				{
					const std::unique_ptr<CvDiploParameters> contact = std::move(user.contacts.front());
					user.contacts.pop_front();
					answer(human, *contact, random.get(2) == 0);
				}
				human.executeOrders();
			}
		}
		human.playTurns(1, 0);
		user.contacts.clear();
	}
	checkTotals("contacts");
	if (getenv("SHOW_TURNS"))
		for (const auto& entry : human.done)
			printf("%d: %s %d times\n", (int)situation, entry.first.c_str(), entry.second);
	return human.done;
}

static int count(const std::map<std::string, int>& done, const std::string& says)
{
	int result = 0;
	for (const char* answer : {" yes", " no"})
	{
		const auto entry = done.find("AI_DIPLOCOMMENT_" + says + answer);
		if (entry != done.end())
			result += entry->second;
	}
	return result;
}

TEST(contacts_with_ai_that_dislikes_the_human)
{
	int demands = 0;
	for (int seed = 4; seed < 10 && demands == 0; seed++) // Not every leader dares to demand something.
	{
		const auto done = contacts("ERA_RENAISSANCE", seed, -15);
		demands += count(done, "ASK_FOR_HELP") + count(done, "DEMAND_TRIBUTE");
	}
	CHECK_USUAL(demands > 0);
}

TEST(contacts_with_neutral_ai)
{
	CHECK_USUAL(count(contacts("ERA_INDUSTRIAL", 6, 0), "OFFER_DEAL") > 5);
}

TEST(contacts_with_ai_that_likes_the_human)
{
	CHECK_USUAL(count(contacts("ERA_RENAISSANCE", 6, 30), "OFFER_DEAL") > 5);
}

TEST(contacts_with_ai_that_is_ahead)
{
	CHECK_USUAL(count(contacts("ERA_CLASSICAL", 10, 30, AI_IS_AHEAD), "GIVE_HELP") > 0);
}

TEST(contacts_with_ai_at_war)
{
	CHECK_USUAL(count(contacts("ERA_RENAISSANCE", 7, 4, WAR_BETWEEN_AI), "JOIN_WAR") > 0);
}

TEST(contacts_with_a_vassal)
{
	CHECK_USUAL(count(contacts("ERA_INDUSTRIAL", 8, 4, AI_IS_VASSAL), "OFFER_DEAL") > 5);
}

TEST(contacts_with_the_master)
{
	CHECK_USUAL(count(contacts("ERA_RENAISSANCE", 9, 0, HUMAN_IS_VASSAL), "OFFER_DEAL") > 5);
}

TEST(contacts_with_ai_that_has_a_rival)
{
	CHECK_USUAL(count(contacts("ERA_RENAISSANCE", 11, 10, AI_HAS_RIVAL), "STOP_TRADING") > 0);
}

TEST(contacts_with_ai_that_wants_an_alliance)
{
	bool allied = false;
	for (int seed = 12; seed < 15 && !allied; seed++) // The human player refuses half of the offers, and rarely all of them.
	{
		CHECK_USUAL(count(contacts("ERA_INDUSTRIAL", seed, 40, ALLIES), "OFFER_DEAL") > 0);
		allied = GET_TEAM(player(0).getTeam()).getNumMembers() == 2;
	}
	CHECK_USUAL(allied);
}

TEST(contacts_with_ai_that_wants_maps)
{
	int demands = 0;
	for (int seed = 13; seed < 19 && demands == 0; seed++)
		demands += count(contacts("ERA_RENAISSANCE", seed, -15, HUMAN_KNOWS_THE_WORLD), "DEMAND_TRIBUTE");
	CHECK_USUAL(demands > 0);
}

TEST(contacts_with_ai_that_gives_a_city)
{
	CHECK_USUAL(count(contacts("ERA_RENAISSANCE", 14, 10, AI_CITY_NEAR_HUMAN), "OFFER_CITY") > 0);
}

// Both the human and an AI player are vassals and get technologies for free.
TEST(contacts_with_a_master_that_is_ahead)
{
	CHECK_USUAL(count(contacts("ERA_CLASSICAL", 15, 10, MASTER_IS_AHEAD), "GIVE_HELP") > 0);
}

TEST(contacts_with_ai_in_the_same_team)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	startGame("ERA_RENAISSANCE", 16, ONE_CONTINENT, rules);
	playTurns(4);
	connectEverybody();
	HumanPlayer human(16);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	CvRandom random;
	random.init(16);
	CHECK_EQUAL(player(0).getTeam(), player(1).getTeam());
	for (int turn = 0; turn < 8; turn++)
	{
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
			{
				const BonusTypes bonus = (BonusTypes)random.get(GC.getNumBonusInfos());
				CvCity* capital = player(i).getCapitalCity();
				capital->changeFreeBonus(bonus, random.get(5) - capital->getFreeBonus(bonus));
			}
		for (int i = 0; i < 20; i++)
		{
			for (int ai = 1; ai < 4; ai++)
				Access::talk(player(ai));
			while (!user.contacts.empty())
			{
				const std::unique_ptr<CvDiploParameters> contact = std::move(user.contacts.front());
				user.contacts.pop_front();
				answer(human, *contact, random.get(3) > 0);
			}
		}
		human.playTurns(1, 0);
		user.contacts.clear();
	}
	checkTotals("contacts in a team");
	CHECK_USUAL(count(human.done, "GIVE_HELP") > 0);
}

// Between AI players, a city whose land mostly belongs to a friend can change hands, without anything in return.
TEST(ai_gives_a_city_to_another_ai)
{
	int gifts = 0;
	for (int seed = 1; seed <= 3; seed++)
	{
		startGame("ERA_RENAISSANCE", seed);
		playTurns(4);
		connectEverybody();
		CvPlayerAI& giver = player(1);
		CvPlayerAI& receiver = player(2);
		const CvPlot* home = receiver.getCapitalCity()->plot();
		CvPlot* plot = NULL;
		for (int i = 0; i < GC.getMap().numPlots() && !plot; i++)
		{
			CvPlot* near = GC.getMap().plotByIndex(i);
			const int distance = plotDistance(near->getX(), near->getY(), home->getX(), home->getY());
			if (distance >= 3 && distance <= 5 && near->area() == home->area() && giver.canFound(near->getX(), near->getY()))
				plot = near;
		}
		if (!plot)
			continue;
		giver.found(plot->getX(), plot->getY());
		CHECK(plot->isCity());
		giver.AI_setAttitudeExtra(receiver.getID(), 20);
		giver.AI_updateAttitudeCache();
		CvCity* city = plot->getPlotCity();
		city->setCulture(receiver.getID(), 5000, true, true);
		for (int i = 0; i < NUM_CITY_PLOTS; i++) // The land around belongs to the friend.
			if (CvPlot* around = plotCity(plot->getX(), plot->getY(), i))
			{
				around->setCulture(receiver.getID(), 100000, true, true);
				if (i != CITY_HOME_PLOT)
					around->setOwner(receiver.getID(), true, true);
			}
		if (city->getLiberationPlayer(false) != receiver.getID())
			continue;
		city->setGameTurnAcquired(GC.getGame().getGameTurn() - 4); // They think about it every 20 turns.
		const int deals = GC.getGame().getNumDeals();
		Access::talk(giver);
		CHECK(plot->isCity());
		CHECK_EQUAL(receiver.getID(), plot->getOwner());
		CHECK_EQUAL(receiver.getID(), plot->getPlotCity()->getOwner());
		CHECK(GC.getGame().getNumDeals() >= deals);
		int loop;
		for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
			CHECK(deal->getLengthFirstTrades() + deal->getLengthSecondTrades() > 0);
		checkTotals("after the gift");
		playTurns(3);
		checkTotals("later");
		gifts++;
	}
	CHECK_USUAL(gifts > 0);
}

// Between AI players, a technology can pay for joining a war.
static void hireAllies(bool enemyKnowsThem)
{
	int hired = 0, paid = 0;
	for (int seed = 1; seed <= 4; seed++)
	{
		startGame("ERA_RENAISSANCE", seed);
		playTurns(3);
		connectEverybody();
		GC.getGame().setOption(GAMEOPTION_NO_TECH_TRADING, false);
		CvPlayerAI &us = player(0), &ally = player(1), &enemy = player(2);
		const TeamTypes ourTeam = us.getTeam(), theirTeam = ally.getTeam(), enemyTeam = enemy.getTeam();
		for (int i = 0; i < MAX_CIV_TEAMS; i++)
			if (team(theirTeam).isAtWar((TeamTypes)i) && team(i).isAlive())
				team(theirTeam).makePeace((TeamTypes)i);
		if (!team(ourTeam).isAtWar(enemyTeam))
			team(ourTeam).declareWar(enemyTeam, true, WARPLAN_TOTAL);
		if (team(theirTeam).isAtWar(enemyTeam) || team(theirTeam).isAtWar(ourTeam))
			continue;
		std::vector<TechTypes> missing;
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			if (team(theirTeam).isHasTech((TechTypes)i) == false && player(1).canResearch((TechTypes)i) && !GC.getTechInfo((TechTypes)i).isRepeat() && missing.size() < 3)
			{
				team(ourTeam).setHasTech((TechTypes)i, true, us.getID(), false, false);
				if (enemyKnowsThem && !team(enemyTeam).isHasTech((TechTypes)i))
					team(enemyTeam).changeResearchProgress((TechTypes)i, team(enemyTeam).getResearchLeft((TechTypes)i), enemy.getID());
				CHECK(!enemyKnowsThem || team(enemyTeam).isHasTech((TechTypes)i));
				missing.push_back((TechTypes)i);
			}
		us.AI_setAttitudeExtra(ally.getID(), 30);
		ally.AI_setAttitudeExtra(us.getID(), 30);
		ally.AI_setAttitudeExtra(enemy.getID(), -30);
		us.AI_updateAttitudeCache();
		ally.AI_updateAttitudeCache();
		for (int i = 0; i < 400 && !team(theirTeam).isAtWar(enemyTeam); i++)
		{
			int known = 0;
			for (TechTypes tech : missing)
				known += team(theirTeam).isHasTech(tech);
			const int gold = us.getGold() + ally.getGold();
			Access::talk(us);
			CHECK_EQUAL(gold, us.getGold() + ally.getGold());
			CHECK(us.getGold() >= 0 && ally.getGold() >= 0);
			if (team(theirTeam).isAtWar(enemyTeam))
			{
				hired++;
				for (TechTypes tech : missing)
					known -= team(theirTeam).isHasTech(tech);
				paid += known < 0;
				CHECK(!team(theirTeam).isAtWar(ourTeam));
			}
		}
		checkTotals("an ally was hired");
	}
	CHECK_USUAL(hired > 0);
	CHECK_USUAL(paid > 0);
}

TEST(ai_hires_allies_with_technologies)
{
	hireAllies(false);
}

// What the enemy has researched doesn't matter. The ally still has to.
TEST(ai_hires_allies_with_technologies_of_the_enemy)
{
	hireAllies(true);
}

// Gold is worth more to an ally in financial trouble, so less of it is enough.
TEST(ai_hires_allies_with_gold)
{
	int hired[2] = {0, 0};
	for (int seed = 1; seed <= 8; seed++)
	{
		const bool poor = seed % 2;
		startGame("ERA_RENAISSANCE", seed);
		playTurns(3);
		connectEverybody();
		GC.getGame().setOption(GAMEOPTION_NO_TECH_TRADING, true);
		CvPlayerAI &us = player(0), &ally = player(1), &enemy = player(2);
		const TeamTypes ourTeam = us.getTeam(), theirTeam = ally.getTeam(), enemyTeam = enemy.getTeam();
		for (int i = 0; i < MAX_CIV_TEAMS; i++)
			if (team(theirTeam).isAtWar((TeamTypes)i) && team(i).isAlive())
				team(theirTeam).makePeace((TeamTypes)i);
		if (!team(ourTeam).isAtWar(enemyTeam))
			team(ourTeam).declareWar(enemyTeam, true, WARPLAN_TOTAL);
		if (team(theirTeam).isAtWar(enemyTeam) || team(theirTeam).isAtWar(ourTeam))
			continue;
		us.AI_setAttitudeExtra(ally.getID(), 30);
		ally.AI_setAttitudeExtra(us.getID(), 30);
		ally.AI_setAttitudeExtra(enemy.getID(), -30);
		us.AI_updateAttitudeCache();
		ally.AI_updateAttitudeCache();
		LeaderHeadTypes generous = us.getPersonalityType();
		for (int i = 0; i < GC.getNumLeaderHeadInfos(); i++)
			if (GC.getLeaderHeadInfo((LeaderHeadTypes)i).getMaxGoldTradePercent() > GC.getLeaderHeadInfo(generous).getMaxGoldTradePercent())
				generous = (LeaderHeadTypes)i;
		us.setPersonalityType(generous);
		us.setCommercePercent(COMMERCE_GOLD, 100);
		us.setGold(50000);
		ally.setGold(0);
		if (poor)
			ally.changeGoldPerTurnByPlayer(enemy.getID(), -100);
		CHECK(!us.AI_isFinancialTrouble());
		if (ally.AI_isFinancialTrouble() != poor)
			continue;
		for (int i = 0; i < 400 && !team(theirTeam).isAtWar(enemyTeam); i++)
		{
			const int gold = ally.getGold(), ourGold = us.getGold();
			const int worth = team(ourTeam).AI_declareWarTradeVal(enemyTeam, theirTeam) * 100 / (poor ? 600 : 400);
			const int most = us.AI_maxGoldTrade(ally.getID());
			Access::talk(us);
			if (!team(theirTeam).isAtWar(enemyTeam))
				continue;
			CHECK(worth < most);
			CHECK_EQUAL(worth, ally.getGold() - gold);
			CHECK_EQUAL(worth, ourGold - us.getGold());
			hired[poor]++;
		}
	}
	CHECK_USUAL(hired[0] > 0);
	CHECK_USUAL(hired[1] > 0);
}
