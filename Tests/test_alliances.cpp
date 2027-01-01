#include "engine/WholeGame.h"

// Defensive pacts and permanent alliances. An alliance merges two teams, so all totals of the DLL have to be added up.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void start(const char* era, int turns, int seed)
{
	startGame(era, seed);
	GC.getGame().setOption(GAMEOPTION_PERMANENT_ALLIANCES, true);
	playTurns(turns);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
		{
			team(i).meet((TeamTypes)j, false);
			if (team(i).isAtWar((TeamTypes)j))
				team(i).makePeace((TeamTypes)j);
		}
	for (int i = 0; i < 4; i++)
		for (const char* tech : {"TECH_DEMOCRACY", "TECH_FASCISM"})
			team(i).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)i, false, false);
}

static void sign(int a, int b)
{
	team(a).signDefensivePact((TeamTypes)b);
	CHECK(team(a).isDefensivePact((TeamTypes)b));
	CHECK(team(b).isDefensivePact((TeamTypes)a));
}

static int wars(int a)
{
	int result = 0;
	for (int i = 0; i < 4; i++)
		result = 10 * result + team(a).isAtWar((TeamTypes)i);
	return result;
}

TEST(partners_help_victims_of_an_attack)
{
	start("ERA_RENAISSANCE", 3, 2);
	sign(1, 2);
	sign(1, 3);
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	CHECK_EQUAL(111, wars(0)); // at war with 1, 2 and 3
	CHECK_EQUAL(1000, wars(2));
	CHECK_EQUAL(1000, wars(3));
	CHECK_EQUAL(0, team(1).getDefensivePactCount()); // Somebody at war has no pacts.
	checkTotals("after pacts led to a war");
}

TEST(partners_dont_help_attackers)
{
	start("ERA_RENAISSANCE", 3, 3);
	sign(1, 2);
	team(1).declareWar((TeamTypes)0, false, NO_WARPLAN);
	CHECK_EQUAL(100, wars(0));
	CHECK_EQUAL(0, wars(2));
	CHECK(!team(1).isDefensivePact((TeamTypes)2) && !team(2).isDefensivePact((TeamTypes)1));
	TradeData pact;
	setTradeItem(&pact, TRADE_DEFENSIVE_PACT);
	CHECK(!player(2).canTradeItem((PlayerTypes)1, pact)); // not during a war
}

TEST(vassals_of_partners_also_help)
{
	start("ERA_RENAISSANCE", 3, 4);
	sign(1, 2);
	team(3).setVassal((TeamTypes)2, true, false);
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	CHECK_EQUAL(111, wars(0));
}

static void merge(const char* era, int turns, int seed)
{
	start(era, turns, seed);
	team(0).declareWar((TeamTypes)3, false, NO_WARPLAN);
	const int cities = team(0).getNumCities() + team(1).getNumCities(), people = team(0).getTotalPopulation() + team(1).getTotalPopulation();
	std::vector<bool> known;
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		known.push_back(team(0).isHasTech((TechTypes)i) || team(1).isHasTech((TechTypes)i));
	TradeData alliance;
	setTradeItem(&alliance, TRADE_PERMANENT_ALLIANCE);
	CLinkList<TradeData> first, second;
	first.insertAtEnd(alliance);
	second.insertAtEnd(alliance);
	GC.getGame().implementDeal((PlayerTypes)0, (PlayerTypes)1, &first, &second);
	const TeamTypes both = player(0).getTeam();
	CHECK_EQUAL(both, player(1).getTeam());
	const CvTeam& ally = GET_TEAM(both);
	CHECK_EQUAL(2, ally.getNumMembers());
	CHECK_EQUAL(cities, ally.getNumCities());
	CHECK_EQUAL(people, ally.getTotalPopulation());
	CHECK(ally.isAtWar((TeamTypes)3));
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		CHECK(ally.isHasTech((TechTypes)i) == known[i]);
	checkTotals("after an alliance");
	playTurns(15);
	checkTotals("15 turns after an alliance");
}

TEST(alliances_in_a_classical_game) { merge("ERA_CLASSICAL", 25, 5); }
TEST(alliances_in_a_renaissance_game) { merge("ERA_RENAISSANCE", 15, 6); }
TEST(alliances_in_a_modern_game) { merge("ERA_MODERN", 10, 7); }

static void makeDeal(int a, int b, TradeableItems type)
{
	TradeData item;
	setTradeItem(&item, type);
	CLinkList<TradeData> first, second;
	first.insertAtEnd(item);
	second.insertAtEnd(item);
	GC.getGame().implementDeal((PlayerTypes)a, (PlayerTypes)b, &first, &second);
}

// The treaties that one or both partners have with somebody else are treaties of the new team.
static void mergeWithTreaties(int seed, bool firstHasThem, bool secondHasThem)
{
	const std::string when = "seed " + std::to_string(seed) + (firstHasThem ? ", first" : "") + (secondHasThem ? ", second" : "");
	start("ERA_RENAISSANCE", 3, seed);
	for (int partner = 0; partner < 2; partner++)
		if (partner == 0 ? firstHasThem : secondHasThem)
			for (TradeableItems type : {TRADE_OPEN_BORDERS, TRADE_DEFENSIVE_PACT, TRADE_PEACE_TREATY})
				makeDeal(partner, 2, type);
	team(secondHasThem ? 1 : 0).assignVassal((TeamTypes)3, false);
	CHECK(team(3).isVassal((TeamTypes)(secondHasThem ? 1 : 0)));
	makeDeal(0, 1, TRADE_PERMANENT_ALLIANCE);
	const TeamTypes both = player(0).getTeam(), other = (TeamTypes)2;
	CHECK_EQUAL(both, player(1).getTeam());
	const CvTeam& ally = GET_TEAM(both);
	CHECK(ally.isOpenBorders(other) && team(2).isOpenBorders(both));
	CHECK(ally.isDefensivePact(other) && team(2).isDefensivePact(both));
	CHECK(ally.isForcePeace(other) && team(2).isForcePeace(both));
	CHECK(team(3).isVassal(both));
	checkTotals(("after an alliance with treaties, " + when).c_str());
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
		deal->kill();
	CHECK_EQUAL(0, GC.getGame().getNumDeals());
	CHECK(!ally.isOpenBorders(other) && !team(2).isOpenBorders(both));
	CHECK(!ally.isDefensivePact(other) && !team(2).isDefensivePact(both));
	CHECK(!ally.isForcePeace(other) && !team(2).isForcePeace(both));
	CHECK(!team(3).isAVassal());
	checkTotals(("without the treaties, " + when).c_str());
}
TEST(an_alliance_keeps_the_treaties_of_the_first_partner) { mergeWithTreaties(5, true, false); }
TEST(an_alliance_keeps_the_treaties_of_the_second_partner) { mergeWithTreaties(6, false, true); }
TEST(an_alliance_keeps_the_treaties_of_both_partners) { mergeWithTreaties(7, true, true); }

// Late technologies cost so much in long games that multiplying two of these numbers exceeds the largest int.
// The AI has its own difficulty, so the technologies also get cheaper for the new team.
TEST(allies_share_their_research_even_for_expensive_technologies)
{
	TestEngine::GameRules rules;
	rules.speed = "GAMESPEED_MARATHON";
	rules.handicap = "HANDICAP_EMPEROR";
	rules.worldSize = "WORLDSIZE_HUGE";
	startGame("ERA_ANCIENT", 8, ONE_CONTINENT, rules);
	playTurns(1);
	CvTeamAI& first = GET_TEAM((TeamTypes)0);
	CvTeamAI& second = GET_TEAM((TeamTypes)1);
	int expensive = 0;
	std::vector<int> percents(GC.getNumTechInfos(), 0);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
	{
		const TechTypes tech = (TechTypes)i;
		if (first.isHasTech(tech) || second.isHasTech(tech))
			continue;
		expensive += first.getResearchCost(tech) > 50000;
		first.setResearchProgress(tech, first.getResearchCost(tech) * (i % 10) / 10, (PlayerTypes)0);
		second.setResearchProgress(tech, second.getResearchCost(tech) * (i / 10 % 10) / 10, (PlayerTypes)1);
		percents[i] = 10 * std::max(i % 10, i / 10 % 10);
	}
	CHECK(expensive > 5);
	first.meet((TeamTypes)1, false);
	const int before = first.getResearchCost((TechTypes)(GC.getNumTechInfos() - 1), true, false);
	first.addTeam((TeamTypes)1);
	CHECK(first.getResearchCost((TechTypes)(GC.getNumTechInfos() - 1), true, false) < before);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (!first.isHasTech((TechTypes)i) && percents[i] > 0)
			CHECK(std::abs(100LL * first.getResearchProgress((TechTypes)i) / first.getResearchCost((TechTypes)i) - percents[i]) <= 1);
}

// After a permanent alliance, one of the two teams is empty. Other players used to ask for its leader, and the game could crash.
TEST(others_research_defensive_pacts_after_an_alliance)
{
	startGame("ERA_RENAISSANCE", 3);
	playTurns(1);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
	GET_TEAM((TeamTypes)0).addTeam((TeamTypes)1);
	CHECK(!GET_TEAM((TeamTypes)1).isAlive());
	CHECK_EQUAL((int)NO_PLAYER, (int)GET_TEAM((TeamTypes)1).getLeaderID());
	TechTypes pacts = NO_TECH;
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).isDefensivePactTrading())
			pacts = (TechTypes)i;
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (i != pacts && !GC.getTechInfo((TechTypes)i).isRepeat())
			GET_TEAM((TeamTypes)2).setHasTech((TechTypes)i, true, (PlayerTypes)2, false, false);
	CHECK(!GET_TEAM((TeamTypes)2).isHasTech(pacts));
	GET_PLAYER((PlayerTypes)2).changeAnarchyTurns(-GET_PLAYER((PlayerTypes)2).getAnarchyTurns());
	CHECK_EQUAL((int)pacts, (int)GET_PLAYER((PlayerTypes)2).AI_bestTech());
}

// Partners share all technologies, also Future Tech, which everybody can research several times.
TEST(allies_share_future_tech)
{
	TechTypes future = NO_TECH;
	startGame("ERA_FUTURE", 5);
	playTurns(1);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).isRepeat())
			future = (TechTypes)i;
	CHECK(future != NO_TECH);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	for (const int i : {0, 1, 1, 1, 1})
		GET_TEAM((TeamTypes)i).setHasTech(future, true, (PlayerTypes)i, false, false);
	const int health[] = {GET_PLAYER((PlayerTypes)0).getExtraHealth(), GET_PLAYER((PlayerTypes)1).getExtraHealth()};
	GET_TEAM((TeamTypes)0).addTeam((TeamTypes)1);
	CHECK_EQUAL(4, GET_TEAM((TeamTypes)0).getTechCount(future));
	CHECK_EQUAL(health[0] + 3 * GC.getTechInfo(future).getHealth(), GET_PLAYER((PlayerTypes)0).getExtraHealth());
	CHECK_EQUAL(health[1], GET_PLAYER((PlayerTypes)1).getExtraHealth());
	checkTotals("after the alliance");
}
