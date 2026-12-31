#include "engine/WholeGame.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM(player(i).getTeam()); }

static void setAttitude(int of, int towards, int extra)
{
	player(of).AI_setAttitudeExtra((PlayerTypes)towards, extra);
	player(of).AI_updateAttitudeCache((PlayerTypes)towards);
}

static TradeData item(TradeableItems kind, int data)
{
	TradeData result;
	setTradeItem(&result, kind, data);
	return result;
}

TEST(ai_players_change_their_religion_in_a_deal)
{
	startGame("ERA_MEDIEVAL", 4);
	playTurns(2);
	team(0).meet(team(1).getID(), false);
	const ReligionTypes ours = (ReligionTypes)0, theirs = (ReligionTypes)1;
	int loop;
	for (int i = 0; i < 2; i++)
	{
		player(i).changeStateReligionCount(1);
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
		{
			city->setHasReligion(ours, i == 0, false, false);
			city->setHasReligion(theirs, i == 1, false, false);
		}
	}
	player(0).setLastStateReligion(ours);
	player(1).setLastStateReligion(theirs);
	const TradeData religion = item(TRADE_RELIGION, ours);

	// None of their cities has it.
	setAttitude(1, 0, 50);
	CHECK(!player(1).canTradeItem((PlayerTypes)0, religion, false));
	player(1).getCapitalCity()->setHasReligion(ours, true, false, false);
	player(1).changeConversionTimer(-player(1).getConversionTimer());
	CHECK(player(1).canTradeItem((PlayerTypes)0, religion, false));

	CHECK_EQUAL((int)NO_DENIAL, (int)player(1).getTradeDenial((PlayerTypes)0, religion));
	setAttitude(1, 0, -50);
	CHECK_EQUAL((int)DENIAL_ATTITUDE, (int)player(1).getTradeDenial((PlayerTypes)0, religion));
	setAttitude(1, 0, 50);
	player(1).getCapitalCity()->setPopulation(10);
	CHECK(player(0).AI_religionTradeVal(ours, (PlayerTypes)1) > 0);

	CLinkList<TradeData> nothing, wanted;
	wanted.insertAtEnd(religion);
	GC.getGame().implementDeal((PlayerTypes)0, (PlayerTypes)1, &nothing, &wanted, true);
	CHECK_EQUAL((int)ours, (int)player(1).getLastStateReligion());
	CHECK(player(1).getConversionTimer() > 0 || player(1).isAnarchy());
	CHECK(!player(1).canTradeItem((PlayerTypes)0, religion, false)); // It has it already.
	checkTotals("after the conversion");
	playTurns(3);
}

TEST(ai_players_keep_their_religion_if_it_is_more_common)
{
	startGame("ERA_RENAISSANCE", 7);
	playTurns(2);
	const ReligionTypes ours = (ReligionTypes)0, theirs = (ReligionTypes)1;
	team(0).meet(team(1).getID(), false);
	player(1).changeStateReligionCount(1);
	int loop, cities = 0;
	for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop), cities++)
	{
		city->setHasReligion(theirs, true, false, false);
		city->setHasReligion(ours, false, false, false);
	}
	CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots() && cities < 5; i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		if (!plot->isOwned() && player(1).canFound(plot->getX(), plot->getY()))
		{
			CvCity* city = player(1).initCity(plot->getX(), plot->getY(), true, true);
			city->setHasReligion(theirs, true, false, false);
			cities++;
		}
	}
	CHECK(cities >= 5);
	player(1).setLastStateReligion(theirs);
	setAttitude(1, 0, 50);
	CHECK_EQUAL((int)DENIAL_MINORITY_RELIGION, (int)player(1).AI_religionTrade(ours, (PlayerTypes)0));
	int converted = 0;
	for (CvCity* city = player(1).firstCity(&loop); city && converted < cities / 2; city = player(1).nextCity(&loop), converted++)
		city->setHasReligion(ours, true, false, false);
	CHECK_EQUAL((int)NO_DENIAL, (int)player(1).AI_religionTrade(ours, (PlayerTypes)0));
}

TEST(ai_players_change_their_civics_in_a_deal)
{
	int deals = 0, refusals = 0;
	for (int seed = 1; seed <= 4; seed++)
	{
		startGame("ERA_INDUSTRIAL", seed);
		playTurns(2);
		team(0).meet(team(1).getID(), false);
		for (int i = 0; i < GC.getNumCivicInfos(); i++)
		{
			const CivicTypes civic = (CivicTypes)i;
			const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType();
			player(1).changeRevolutionTimer(-player(1).getRevolutionTimer());
			player(1).changeAnarchyTurns(-player(1).getAnarchyTurns());
			if (!player(0).canDoCivics(civic) || !player(1).canDoCivics(civic) || player(1).isCivic(civic))
				continue;
			const CivicTypes before = player(0).getCivics(option);
			player(0).setCivics(option, civic);
			const TradeData wish = item(TRADE_CIVIC, civic);
			CHECK(player(1).canTradeItem((PlayerTypes)0, wish, false));
			setAttitude(1, 0, -50);
			CHECK(player(1).getTradeDenial((PlayerTypes)0, wish) != NO_DENIAL);
			setAttitude(1, 0, 50);
			CHECK(player(0).AI_civicTradeVal(civic, (PlayerTypes)1) > 0);
			const DenialTypes answer = player(1).getTradeDenial((PlayerTypes)0, wish);
			CHECK(answer != DENIAL_ATTITUDE);
			if (answer == NO_DENIAL)
			{
				CLinkList<TradeData> nothing, wanted;
				wanted.insertAtEnd(wish);
				GC.getGame().implementDeal((PlayerTypes)0, (PlayerTypes)1, &nothing, &wanted, true);
				CHECK(player(1).isCivic(civic));
				CHECK(player(1).getRevolutionTimer() > 0 || player(1).isAnarchy());
				deals++;
			}
			else
				refusals++;
			player(0).setCivics(option, before);
		}
		checkTotals("after the revolutions");
		playTurns(2);
	}
	CHECK(deals > 5);
	CHECK(refusals > 0);
}
