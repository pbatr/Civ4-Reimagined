#include "engine/HumanPlayer.h"

// How AI players end their wars: with a payment by the side that needs peace more, or by capitulation

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct Wealth
{
	int gold, techs, cities;
	explicit Wealth(int i) : gold(player(i).getGold()), techs(0), cities(player(i).getNumCities())
	{
		for (int j = 0; j < GC.getNumTechInfos(); j++)
			techs += team(i).isHasTech((TechTypes)j);
	}
};

// How often a war ended with gold, technologies, cities and a capitulation
static std::vector<int> ended(4);

// The human player accepts every offer.
static void acceptOffers()
{
	auto& contacts = TestEngine::userInterface().contacts;
	while (!contacts.empty())
	{
		const std::unique_ptr<CvDiploParameters> contact = std::move(contacts.front());
		contacts.pop_front();
		const PlayerTypes ai = contact->getWhoTalkingTo();
		CHECK_EQUAL(GC.getInfoTypeForString("AI_DIPLOCOMMENT_OFFER_PEACE"), (int)contact->getDiploComment());
		CLinkList<TradeData> ours, theirs;
		for (CLLNode<TradeData>* node = contact->getOurOfferList().head(); node; node = contact->getOurOfferList().next(node))
		{
			CHECK(player(0).canTradeItem(ai, node->m_data));
			ours.insertAtEnd(node->m_data);
		}
		for (CLLNode<TradeData>* node = contact->getTheirOfferList().head(); node; node = contact->getTheirOfferList().next(node))
		{
			CHECK(player(ai).canTradeItem((PlayerTypes)0, node->m_data));
			theirs.insertAtEnd(node->m_data);
		}
		GC.getGame().implementDeal((PlayerTypes)0, ai, &ours, &theirs);
	}
}

static void endWars(const char* era, int turns, int seed, bool sellTechs, bool withHuman = false)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startGame(era, seed);
	playTurns(turns);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	GC.getGame().setOption(GAMEOPTION_NO_TECH_TRADING, !sellTechs);
	for (int i = 0; i < 4; i++)
	{
		team(i).changeVassalTradingCount(1);
		team(i).changeTechTradingCount(1);
		team(i).changeGoldTradingCount(1);
	}
	std::unique_ptr<HumanPlayer> human(withHuman ? new HumanPlayer(seed) : NULL);
	TestEngine::userInterface().contacts.clear();
	int peaces = 0, surrenders = 0, paidGold = 0, paidTechs = 0, paidCities = 0;
	for (int round = 0; round < (withHuman ? 400 : 150); round++)
	{
		const int a = round % 4, b = (a + 1 + round / 4 % 3) % 4;
		if (withHuman && b != 0)
			continue;
		if (!player(a).isAlive() || !player(b).isAlive() || team(a).isAVassal() || team(b).isAVassal())
			continue;
		for (int i = 0; i < 4; i++) // only one war at a time, so that nobody else pays
			for (int j = 0; j < i; j++)
				if (team(i).isAtWar((TeamTypes)j))
					team(i).makePeace((TeamTypes)j, false);
		for (const int i : {a, b}) // Here, the human fights every war. Both sides start with the same army.
			if (withHuman)
			{
				player(i).killUnits();
				for (int j = 0; j < 10; j++)
					player(i).initUnit(type<UnitTypes>("UNIT_MODERN_ARMOR"), player(i).getCapitalCity()->getX(), player(i).getCapitalCity()->getY());
			}
		{
			team(a).setForcePeace((TeamTypes)b, false);
			team(a).declareWar((TeamTypes)b, false, WARPLAN_LIMITED);
		}
		if (!team(a).isAtWar((TeamTypes)b) || team(a).getAtWarCount(true) + team(b).getAtWarCount(true) > 2)
			continue;
		for (int i = 0; i < 2; i++)
		{
			team(i ? a : b).AI_setAtWarCounter((TeamTypes)(i ? b : a), 20);
			player(i ? a : b).setGold(300 * (round % 7));
		}
		team(a).AI_setWarSuccess((TeamTypes)b, round % 5 ? round * 7 % 60 : 0);
		team(b).AI_setWarSuccess((TeamTypes)a, round % 5 ? round * 13 % 400 : 600);
		if (round % 5 == 0) // the side that offers has lost its army
		{
			player(a).killUnits();
			player(a).getCapitalCity()->setPopulation(4);
			player(b).getCapitalCity()->setPopulation(40);
			for (int i = 0; i < 40; i++)
				player(b).initUnit(type<UnitTypes>("UNIT_MODERN_ARMOR"), player(b).getCapitalCity()->getX(), player(b).getCapitalCity()->getY());
		}
		for (int i = 0; i < 2; i++) // something to pay with
			for (int j = 0, learned = 0; j < GC.getNumTechInfos() && learned < 1; j++)
				if (player(i ? a : b).canResearch((TechTypes)j) && !team(i ? b : a).isHasTech((TechTypes)j))
				{
					team(i ? a : b).setHasTech((TechTypes)j, true, (PlayerTypes)(i ? a : b), false, false);
					learned++;
				}
		int loop; // cities are only handed over to somebody whose culture they have
		for (CvCity* city = player(a).firstCity(&loop); city; city = player(a).nextCity(&loop))
			city->plot()->setCulture((PlayerTypes)b, city->plot()->getCulture((PlayerTypes)a) / 3 + 1, false, false);
		const Wealth beforeA(a), beforeB(b);
		const int needA = team(a).AI_endWarVal((TeamTypes)b), needB = team(b).AI_endWarVal((TeamTypes)a);
		for (int i = 0; i < 60 && team(a).isAtWar((TeamTypes)b); i++)
		{
			player(a).AI_changeContactTimer((PlayerTypes)b, CONTACT_PEACE_TREATY, -player(a).AI_getContactTimer((PlayerTypes)b, CONTACT_PEACE_TREATY));
			player(a).AI_doPeace();
			acceptOffers();
		}
		if (team(a).isAtWar((TeamTypes)b))
			continue;
		CHECK(!team(b).isAtWar((TeamTypes)a));
		if (team(a).isAVassal() || team(b).isAVassal())
		{
			// only the side that offers can have become a vassal
			CHECK(team(a).isVassal((TeamTypes)b));
			CHECK(!team(b).isAVassal());
			surrenders++;
			team(a).setVassal((TeamTypes)b, false, true);
			continue;
		}
		peaces++;
		const Wealth afterA(a), afterB(b);
		CHECK_EQUAL(beforeA.gold + beforeB.gold, afterA.gold + afterB.gold);
		CHECK_EQUAL(beforeA.cities + beforeB.cities, afterA.cities + afterB.cities);
		CHECK(afterA.gold >= 0 && afterB.gold >= 0);
		CHECK(afterA.techs >= beforeA.techs && afterB.techs >= beforeB.techs);
		const bool aPaid = afterA.gold < beforeA.gold || afterB.techs > beforeB.techs || afterA.cities < beforeA.cities;
		const bool bPaid = afterB.gold < beforeB.gold || afterA.techs > beforeA.techs || afterB.cities < beforeB.cities;
		CHECK(!aPaid || !bPaid);
		if (aPaid)
			CHECK(needA > needB);
		if (bPaid)
			CHECK(needB > needA);
		paidGold += afterA.gold != beforeA.gold;
		paidTechs += afterA.techs + afterB.techs > beforeA.techs + beforeB.techs;
		paidCities += afterA.cities != beforeA.cities;
	}
	checkTotals("after many wars");
	if (getenv("SHOW_TURNS"))
		printf("%s: %d times peace (%d with gold, %d with technologies, %d with cities), %d capitulations\n", era, peaces, paidGold, paidTechs, paidCities, surrenders);
	CHECK(peaces > 0);
	ended[0] += paidGold;
	ended[1] += paidTechs;
	ended[2] += paidCities;
	ended[3] += surrenders;
	CHECK(sellTechs || paidTechs == 0);
}

TEST(ai_players_end_their_wars)
{
	ended.assign(4, 0);
	endWars("ERA_RENAISSANCE", 10, 3, false);
	endWars("ERA_MEDIEVAL", 10, 5, true);
	endWars("ERA_MODERN", 6, 5, false);
	for (int i = 0; i < 4; i++)
		CHECK_USUAL(ended[i] > 0);
}

TEST(ai_players_offer_peace_to_a_human)
{
	ended.assign(4, 0);
	endWars("ERA_RENAISSANCE", 10, 3, false, true);
	endWars("ERA_MEDIEVAL", 10, 5, true, true);
	endWars("ERA_MODERN", 6, 5, false, true);
	for (int i = 0; i < 4; i++)
		CHECK_USUAL(ended[i] > 0);
}

// Armies grow large in long games on large maps. Only the proportions decide who is winning.
TEST(the_size_of_the_armies_doesnt_change_who_is_winning)
{
	startGame("ERA_MODERN", 4);
	playTurns(3);
	for (int i = 1; i < 4; i++)
		for (int j = 0; j < i; j++)
			if (team(i).isAtWar((TeamTypes)j))
				team(i).makePeace((TeamTypes)j);
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	for (int i = 0; i < 2; i++)
		for (int j = 0; j < 200; j++)
			player(i).initUnit(type<UnitTypes>("UNIT_INFANTRY"), player(i).getCapitalCity()->getX(), player(i).getCapitalCity()->getY());
	const auto setPower = [](int i, int power) { player(i).changePower(power - player(i).getPower()); };
	for (int size = 1; size <= 1000; size *= 10)
	{
		setPower(0, 100 * size);
		setPower(1, 300 * size);
		const std::string when = "size " + std::to_string(size);
		if (team(0).AI_getWarSuccessRating() >= -20 || team(1).AI_getWarSuccessRating() <= 10)
			failTest(__FILE__, __LINE__, when + ": " + std::to_string(team(0).AI_getWarSuccessRating()) + " and " + std::to_string(team(1).AI_getWarSuccessRating()));
	}
}
