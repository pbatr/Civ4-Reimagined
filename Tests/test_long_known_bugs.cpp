#include "Testing.h"
#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

struct TalkingPlayer : CvPlayerAI
{
	static void talk(CvPlayerAI& ai) { (ai.*&TalkingPlayer::AI_doDiplo)(); }
};

struct PlanningCity : CvCityAI
{
	static int magicValue(CvCity* city, CvPlot* plot, bool planned) { return (static_cast<CvCityAI*>(city)->*&PlanningCity::AI_getPlotMagicValue)(plot, true, planned); }
};

struct StrandedUnit : CvUnitAI
{
	static bool wait(CvUnit* unit) { return (static_cast<CvUnitAI*>(unit)->*&StrandedUnit::AI_handleStranded)(0); }
};

// The message used to come a second time when the celebration was over.
TEST(cities_announce_only_the_start_of_a_celebration)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	CvCity* city = player(0).initCity(8, 8, false, false);
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		if (!std::wstring(GC.getCivicInfo((CivicTypes)i).getWeLoveTheKing()).empty())
			player(0).setCivics((CivicOptionTypes)GC.getCivicInfo((CivicTypes)i).getCivicOptionType(), (CivicTypes)i);
	std::vector<std::wstring>& news = TestEngine::userInterface().news;
	news.clear();
	city->setWeLoveTheKingDay(true);
	CHECK_EQUAL(1, (int)news.size());
	city->setWeLoveTheKingDay(false);
	CHECK_EQUAL(1, (int)news.size());
}

// The AI used to choose the technology by how far its enemy was from it, and not the helper who gets it.
TEST(the_ai_pays_helpers_with_technologies_that_are_useful_to_them)
{
	for (int round = 0; round < 5; round++)
	{
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND", "CIVILIZATION_EGYPT"}, "ERA_CLASSICAL");
		const TechTypes nearlyKnown = type<TechTypes>("TECH_PHILOSOPHY"), unknown = type<TechTypes>("TECH_PAPER");
		for (int i = 0; i < 4; i++)
		{
			player(i).found(2 + 5 * i, 10);
			for (int j = 0; j < i; j++)
				team(i).meet((TeamTypes)j, false);
			for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
				if ((i == 1 || (tech != nearlyKnown && tech != unknown)) && GC.getTechInfo((TechTypes)tech).getEra() <= ERA_MEDIEVAL)
					team(i).setHasTech((TechTypes)tech, true, (PlayerTypes)i, false, false);
			player(i).setGold(0);
		}
		team(2).setResearchProgress(nearlyKnown, team(2).getResearchCost(nearlyKnown) - 1, (PlayerTypes)2);
		GC.getGame().setOption(GAMEOPTION_NO_TECH_TRADING, false);
		team(1).changeTechTradingCount(1);
		player(2).AI_setAttitudeExtra((PlayerTypes)1, 30);
		player(1).AI_setAttitudeExtra((PlayerTypes)2, 30);
		player(2).AI_setAttitudeExtra((PlayerTypes)3, -30);
		for (int i = 0; i < 5; i++)
			player(2).initUnit(type<UnitTypes>("UNIT_KNIGHT"), 12, 10);
		team(1).declareWar((TeamTypes)3, false, WARPLAN_TOTAL);
		for (int i = 0; i < round; i++)
			GC.getGame().getSorenRandNum(100, "another round");
		for (int i = 0; i < 200 && !team(2).isAtWar((TeamTypes)3); i++)
			TalkingPlayer::talk(player(1));
		CHECK(team(2).isAtWar((TeamTypes)3));
		CHECK(team(2).isHasTech(unknown));
		CHECK(!team(2).isHasTech(nearlyKnown));
	}
}

// The AI used the position in the list of resolutions as if it were the kind of resolution, so it proposed what was already in force.
TEST(the_ai_does_not_propose_resolutions_that_are_already_in_force)
{
	startGame("ERA_MODERN", 4);
	playTurns(3);
	CvGame& game = GC.getGame();
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++)
			if (i != j)
			{
				team(i).meet((TeamTypes)j, false);
				player(i).AI_setAttitudeExtra((PlayerTypes)j, 30);
			}
	player(0).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>("BUILDING_UNITED_NATIONS"), 1);
	for (int vote = 0; vote < GC.getNumVoteInfos(); vote++)
		if (GC.getVoteInfo((VoteTypes)vote).isSecretaryGeneral())
		{
			VoteTriggeredData election;
			election.setID(0);
			election.kVoteOption.eVote = (VoteTypes)vote;
			game.setVoteOutcome(election, (PlayerVoteTypes)1);
		}
	int checked = 0;
	for (int source = 0; source < GC.getNumVoteSourceInfos(); source++)
	{
		const TeamTypes secretary = game.getSecretaryGeneral((VoteSourceTypes)source);
		if (secretary == NO_TEAM)
			continue;
		for (int vote = 0; vote < GC.getNumVoteInfos(); vote++)
		{
			if (!GC.getVoteInfo((VoteTypes)vote).isVoteSourceType(source) || !game.isChooseElection((VoteTypes)vote) || game.isTeamVote((VoteTypes)vote))
				continue;
			const CvVoteInfo& info = GC.getVoteInfo((VoteTypes)vote);
			if (info.isForcePeace() || info.isForceWar() || info.isForceNoTrade() || info.isAssignCity())
				continue; // They are about a certain player.
			VoteSelectionData selection;
			selection.eVoteSource = (VoteSourceTypes)source;
			VoteSelectionSubData option;
			option.eVote = (VoteTypes)vote;
			option.ePlayer = NO_PLAYER;
			option.eOtherPlayer = NO_PLAYER;
			option.iCityId = -1;
			if (!game.isValidVoteSelection((VoteSourceTypes)source, option))
				continue;
			selection.aVoteOptions.push_back(option);
			if (team(secretary).AI_chooseElection(selection) != 0)
				continue; // The AI doesn't like it anyway.
			VoteTriggeredData result;
			result.setID(0);
			result.eVoteSource = (VoteSourceTypes)source;
			result.kVoteOption = option;
			game.setVoteOutcome(result, PLAYER_VOTE_YES);
			if (!game.isVotePassed((VoteTypes)vote))
				continue; // This one has an effect only once.
			CHECK_EQUAL(-1, team(secretary).AI_chooseElection(selection));
			checked++;
		}
	}
	CHECK(checked > 0);
}

// If the master wants to end the deal, a text explains why it isn't possible yet. It always described the master's own land instead of the vassal's.
TEST(deals_describe_the_vassal_and_not_the_master)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	team(0).meet((TeamTypes)1, false);
	player(0).found(4, 8);
	player(1).found(14, 8);
	player(0).getCapitalCity()->setPopulation(20);
	team(0).assignVassal((TeamTypes)1, true);
	CvWStringBuffer expected;
	GAMETEXT.setVassalRevoltHelp(expected, (TeamTypes)0, (TeamTypes)1);
	CHECK(!std::wstring(expected.getCString()).empty());
	int loop, checked = 0;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
	{
		CvWString reason;
		if (deal->isUncancelableVassalDeal((PlayerTypes)0, &reason))
		{
			CHECK(std::wstring(reason.GetCString()) == expected.getCString());
			checked++;
		}
	}
	CHECK_EQUAL(1, checked);
}

// The experience that a specialist gives to new units used to count as a loss when the city decided whether to keep the specialist.
TEST(cities_keep_specialists_who_give_experience)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	CvCityAI* city = static_cast<CvCityAI*>(player(1).initCity(8, 8, false, false));
	city->setPopulation(5);
	const SpecialistTypes engineer = type<SpecialistTypes>("SPECIALIST_ENGINEER");
	const auto value = [&](bool remove) { return city->AI_specialistValue(engineer, remove, false, 0); };
	const int hired = value(false), kept = value(true);
	player(1).changeExtraSpecialistExperience(engineer, 2);
	CHECK(value(false) > hired);
	CHECK(value(true) > kept);
}

// Land with a planned improvement counted a hundred times less than land without one.
TEST(cities_look_forward_to_planned_improvements)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
		if (GC.getTechInfo((TechTypes)tech).getEra() <= ERA_CLASSICAL)
			team(1).setHasTech((TechTypes)tech, true, (PlayerTypes)1, false, false);
	CvCityAI* city = static_cast<CvCityAI*>(player(1).initCity(8, 8, false, false));
	city->setPopulation(5);
	CvPlot* plot = GC.getMap().plot(9, 8);
	plot->setOwner((PlayerTypes)1, false, false);
	city->AI_updateBestBuild();
	CHECK(city->AI_getBestBuild(city->getCityPlotIndex(plot)) != NO_BUILD);
	CHECK(PlanningCity::magicValue(city, plot, true) > PlanningCity::magicValue(city, plot, false));
}

// Units that can't leave their island wait for a ship at the coast. They used to go to the nearest lake, where no ship ever comes.
TEST(stranded_units_wait_at_the_sea_and_not_at_a_lake)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	CvMap& map = GC.getMap();
	for (int y = 0; y < 20; y++)
		for (int x : {0, 7, 8, 19})
			map.plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	for (int x = 0; x < 20; x++)
		for (int y : {0, 19})
			map.plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	map.plot(14, 10)->setPlotType(PLOT_OCEAN, false, false); // the lake
	map.recalculateAreas();
	player(1).found(3, 10);
	for (int i = 0; i < map.numPlots(); i++)
		map.plotByIndex(i)->setRevealed((TeamTypes)1, true, false, NO_TEAM, false);
	CvUnit* unit = player(1).initUnit(type<UnitTypes>("UNIT_WORKER"), 14, 12);
	CHECK_EQUAL(0, unit->area()->getNumCities());
	CHECK(StrandedUnit::wait(unit));
	const CvPlot* goal = unit->getGroup()->AI_getMissionAIPlot();
	CHECK(goal != NULL);
	if (goal)
		CHECK(goal->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()));
}

// Withdrawal can't be raised above 90% by promotions. An upgrade can lift a unit above that, and then it couldn't get any other promotion either.
TEST(units_above_the_withdrawal_limit_still_get_other_promotions)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	player(1).found(3, 10);
	CvUnit* knight = player(1).initUnit(type<UnitTypes>("UNIT_KNIGHT"), 3, 10);
	for (const char* promotion : {"PROMOTION_FLANKING1", "PROMOTION_FLANKING2", "PROMOTION_LEADER", "PROMOTION_TACTICS"})
		knight->setHasPromotion(type<PromotionTypes>(promotion), true);
	CvUnit* cuirassier = player(1).initUnit(type<UnitTypes>("UNIT_CUIRASSIER"), 3, 10);
	cuirassier->convert(knight); // what an upgrade does
	CHECK_EQUAL(100, cuirassier->getUnitInfo().getWithdrawalProbability() + cuirassier->getExtraWithdrawal());
	CHECK_EQUAL(90, GC.getDefineINT("MAX_WITHDRAWAL_PROBABILITY"));
	CHECK(cuirassier->isPromotionValid(type<PromotionTypes>("PROMOTION_COMBAT1")));

	// The limit still holds for promotions that raise it.
	CvUnit* numidian = player(1).initUnit(type<UnitTypes>("UNIT_CARTHAGE_NUMIDIAN_CAVALRY"), 3, 10);
	CHECK(numidian->isPromotionValid(type<PromotionTypes>("PROMOTION_TACTICS")));
	numidian->setHasPromotion(type<PromotionTypes>("PROMOTION_FLANKING1"), true);
	CHECK(!numidian->isPromotionValid(type<PromotionTypes>("PROMOTION_TACTICS")));
	CHECK(numidian->isPromotionValid(type<PromotionTypes>("PROMOTION_FLANKING2")));
}
