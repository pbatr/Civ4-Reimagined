#include "engine/WholeGame.h"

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

static void endWars(const char* era, int turns, int seed, bool sellTechs)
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
	int peaces = 0, surrenders = 0, paidGold = 0, paidTechs = 0, paidCities = 0;
	for (int round = 0; round < 150; round++)
	{
		const int a = round % 4, b = (a + 1 + round / 4 % 3) % 4;
		if (!player(a).isAlive() || !player(b).isAlive() || team(a).isAVassal() || team(b).isAVassal())
			continue;
		for (int i = 0; i < 4; i++) // only one war at a time, so that nobody else pays
			for (int j = 0; j < i; j++)
				if (team(i).isAtWar((TeamTypes)j))
					team(i).makePeace((TeamTypes)j, false);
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
