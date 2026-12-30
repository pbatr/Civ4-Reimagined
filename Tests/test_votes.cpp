#include "engine/HumanPlayer.h"

struct Access : CvGame
{
	static void process(CvGame& game, const VoteTriggeredData& data, int change) { (game.*&Access::processVote)(data, change); }
};

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void start(const char* building, int seed)
{
	startGame(building == std::string("BUILDING_UNITED_NATIONS") ? "ERA_MODERN" : "ERA_MEDIEVAL", seed);
	playTurns(3);
	for (int i = 0; i < 4; i++)
	{
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
		player(i).getCapitalCity()->setHasReligion((ReligionTypes)0, true, false);
		// Three full members of the Apostolic Palace, and one who only votes
		player(i).setLastStateReligion((ReligionTypes)(i == 3 ? 1 : 0));
		if (!player(i).isStateReligion())
			player(i).changeStateReligionCount(1); // which the palace requires
	}
	// For open borders and pacts
	for (int i = 0; i < 4; i++)
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
			if (GC.getTechInfo((TechTypes)tech).isDefensivePactTrading() || GC.getTechInfo((TechTypes)tech).isOpenBordersTrading())
				team(i).setHasTech((TechTypes)tech, true, (PlayerTypes)i, false, false);
	player(0).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>(building), 1);
}

// The organization meets every turn, and every possible resolution is put to the vote.
static std::set<std::string> holdVotes(const char* building, int seed, int turns, bool war)
{
	start(building, seed);
	CvGame& game = GC.getGame();
	std::set<std::string> resolutions;
	int source = -1;
	for (int i = 0; i < GC.getNumVoteSourceInfos(); i++)
		if (game.isDiploVote((VoteSourceTypes)i))
			source = i;
	CHECK(source != -1);
	const VoteSourceTypes eSource = (VoteSourceTypes)source;
	if (war)
	{
		team(1).declareWar((TeamTypes)3, true, WARPLAN_TOTAL);
		team(1).declareWar((TeamTypes)2, true, WARPLAN_TOTAL);
	}
	game.setVoteTimer(eSource, 0);
	game.setSecretaryGeneralTimer(eSource, 0);
	int held = 0;
	for (int turn = 0; turn < turns; turn++)
	{
		if (game.getSecretaryGeneral(eSource) != NO_TEAM)
			if (VoteSelectionData* selection = game.addVoteSelection(eSource))
			{
				const int id = selection->getID();
				CHECK(!selection->aVoteOptions.empty());
				for (const VoteSelectionSubData& option : selection->aVoteOptions)
				{
					CHECK(!option.szText.empty());
					CHECK(game.isValidVoteSelection(eSource, option));
					for (int i = 0; i < 4; i++)
						for (bool propose : {false, true})
						{
							const PlayerVoteTypes vote = player(i).AI_diploVote(option, eSource, propose);
							if (vote == PLAYER_VOTE_NEVER)
								CHECK(player(i).canDefyResolution(eSource, option));
						}
				}
				const int choice = held++ % (int)selection->aVoteOptions.size();
				resolutions.insert(GC.getVoteInfo(selection->aVoteOptions[choice].eVote).getType());
				game.setVoteChosen(choice, id);
			}
		playTurns(1);
		checkTotals("after a vote in turn " + std::to_string(turn));
	}
	CHECK(held > 0); // which needs somebody who chooses the resolutions
	if (getenv("SHOW_TURNS"))
		for (const std::string& name : resolutions)
			printf("%s\n", name.c_str());
	CHECK(resolutions.size() > 1);
	return resolutions;
}

TEST(votes_in_the_united_nations) { holdVotes("BUILDING_UNITED_NATIONS", 6, 15, false); }
TEST(votes_in_the_united_nations_in_wartime) { holdVotes("BUILDING_UNITED_NATIONS", 8, 15, true); }
TEST(votes_in_the_apostolic_palace) { holdVotes("BUILDING_APOSTOLIC_PALACE", 10, 15, false); }
TEST(votes_in_the_apostolic_palace_in_wartime) { holdVotes("BUILDING_APOSTOLIC_PALACE", 12, 15, true); }

// Every option of every resolution, not only those that the game suggests by chance
static std::vector<VoteSelectionSubData> allOptions(VoteSourceTypes source)
{
	std::vector<VoteSelectionSubData> result;
	const auto add = [&](int vote, PlayerTypes first, int city, PlayerTypes second)
	{
		VoteSelectionSubData option;
		option.eVote = (VoteTypes)vote;
		option.ePlayer = first;
		option.iCityId = city;
		option.eOtherPlayer = second;
		option.szText = L"A resolution";
		if (GC.getGame().isValidVoteSelection(source, option))
			result.push_back(option);
	};
	for (int i = 0; i < GC.getNumVoteInfos(); i++)
	{
		const CvVoteInfo& vote = GC.getVoteInfo((VoteTypes)i);
		if (!vote.isVoteSourceType(source) || vote.isVictory())
			continue;
		if (vote.isAssignCity())
		{
			int loop;
			for (int j = 0; j < 4; j++)
				for (CvCity* city = player(j).firstCity(&loop); city; city = player(j).nextCity(&loop))
					for (int k = 0; k < 4; k++)
						add(i, (PlayerTypes)j, city->getID(), (PlayerTypes)k);
		}
		else if (vote.isForcePeace() || vote.isForceNoTrade() || vote.isForceWar())
			for (int j = 0; j < 4; j++)
				add(i, (PlayerTypes)j, -1, NO_PLAYER);
		else
			add(i, NO_PLAYER, -1, NO_PLAYER);
	}
	return result;
}

enum Relations { PEACE, WAR, REBEL, OUTSIDER };

// Every resolution passes, whatever the players think of it, and is repealed later. Those who can defy one do so.
static std::set<std::string> passEverything(const char* building, int seed, Relations relations)
{
	start(building, seed);
	CvGame& game = GC.getGame();
	const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>(building)).getVoteSourceType();
	std::set<std::string> passed;
	game.setSecretaryGeneralTimer(source, 0);
	for (int i = 0; i < 8 && game.getSecretaryGeneral(source) == NO_TEAM; i++)
		playTurns(1);
	CHECK(game.getSecretaryGeneral(source) != NO_TEAM);
	if (relations == REBEL)
	{
		player(3).setLoyalMember(source, false);
		player(3).getCapitalCity()->setCulture((PlayerTypes)0, 5000, true, true);
		player(3).getCapitalCity()->plot()->setCulture((PlayerTypes)0, 5000000, true, true);
	}
	if (relations == OUTSIDER)
	{
		int loop;
		for (CvCity* city = player(3).firstCity(&loop); city; city = player(3).nextCity(&loop))
			city->setHasReligion(game.getVoteSourceReligion(source), false, false);
		CHECK(!player(3).isVotingMember(source));
		team(0).declareWar((TeamTypes)3, true, WARPLAN_TOTAL);
		TradeData openBorders;
		setTradeItem(&openBorders, TRADE_OPEN_BORDERS);
		CLinkList<TradeData> ours, theirs;
		ours.insertAtEnd(openBorders);
		theirs.insertAtEnd(openBorders);
		game.implementDeal((PlayerTypes)1, (PlayerTypes)3, &ours, &theirs); // which can be forbidden
		for (CvDeal* deal = game.firstDeal(&loop); deal; deal = game.nextDeal(&loop))
			deal->setInitialGameTurn(game.getGameTurn() - 100); // new deals can't be cancelled yet
	}
	if (relations == WAR)
	{
		team(1).declareWar((TeamTypes)2, true, WARPLAN_TOTAL);
		team(1).declareWar((TeamTypes)3, true, WARPLAN_TOTAL);
	}
	for (int round = 0; round < 2; round++)
	{
		VoteSelectionData selection;
		selection.setID(5);
		selection.eVoteSource = source;
		selection.aVoteOptions = allOptions(source);
		MemoryStream first, second;
		selection.write(&first);
		first.Rewind();
		VoteSelectionData loaded;
		loaded.read(&first);
		loaded.write(&second);
		CHECK(first.compare(second).empty());
		CHECK_EQUAL(selection.aVoteOptions.size(), loaded.aVoteOptions.size());
		for (const VoteSelectionSubData& option : loaded.aVoteOptions)
		{
			const CvVoteInfo& vote = GC.getVoteInfo(option.eVote);
			// An earlier resolution may have ended the war or given the city away.
			if (vote.isAssignCity() && !player(option.ePlayer).getCity(option.iCityId))
				continue;
			if (!game.isValidVoteSelection(source, option))
				continue;
			if (round == 0)
				for (int i = 0; i < 4; i++)
					if (player(i).isVotingMember(source) && player(i).isLoyalMember(source) && player(i).canDefyResolution(source, option))
					{
						CvCity* capital = player(i).getCapitalCity();
						const int anger = capital->getDefyResolutionAngerTimer();
						player(i).setDefiedResolution(source, option);
						CHECK(!player(i).isLoyalMember(source));
						CHECK(capital->getDefyResolutionAngerTimer() > anger);
						player(i).setLoyalMember(source, true);
						passed.insert("defied");
					}
			VoteTriggeredData data;
			data.setID(-1);
			data.eVoteSource = source;
			data.kVoteOption = option;
			Access::process(game, data, 1);
			passed.insert(vote.getType());
			checkTotals(std::string("after ") + vote.getType());
			Access::process(game, data, -1);
		}
		playTurns(1);
		checkTotals("after the resolutions");
	}
	if (getenv("SHOW_TURNS"))
		for (const std::string& name : passed)
			printf("%s\n", name.c_str());
	return passed;
}

static void checkPassed(const std::set<std::string>& passed, std::initializer_list<const char*> expected)
{
	for (const char* name : expected)
		if (!passed.count(name))
			failTest(__FILE__, __LINE__, std::string(name) + " never happened");
}

TEST(all_resolutions_of_the_united_nations)
{
	checkPassed(passEverything("BUILDING_UNITED_NATIONS", 7, PEACE), {"VOTE_SECRETARY_GENERAL", "VOTE_SINGLE_CURRENCY", "VOTE_NO_NUKES", "defied"});
}

TEST(all_resolutions_of_the_united_nations_in_wartime)
{
	checkPassed(passEverything("BUILDING_UNITED_NATIONS", 9, WAR), {"VOTE_UN_FORCE_PEACE", "defied"});
}

TEST(all_resolutions_of_the_united_nations_against_a_rebel)
{
	checkPassed(passEverything("BUILDING_UNITED_NATIONS", 15, REBEL), {"VOTE_UN_ASSIGN_CITY", "defied"});
}

TEST(all_resolutions_of_the_apostolic_palace)
{
	checkPassed(passEverything("BUILDING_APOSTOLIC_PALACE", 11, PEACE), {"VOTE_POPE", "VOTE_OPEN_BORDERS", "VOTE_DEFENSIVE_PACT", "defied"});
}

TEST(all_resolutions_of_the_apostolic_palace_in_wartime)
{
	checkPassed(passEverything("BUILDING_APOSTOLIC_PALACE", 13, WAR), {"VOTE_FORCE_PEACE", "defied"});
}

TEST(all_resolutions_of_the_apostolic_palace_against_a_rebel)
{
	checkPassed(passEverything("BUILDING_APOSTOLIC_PALACE", 17, REBEL), {"VOTE_ASSIGN_CITY", "defied"});
}

TEST(all_resolutions_of_the_apostolic_palace_against_an_outsider)
{
	checkPassed(passEverything("BUILDING_APOSTOLIC_PALACE", 19, OUTSIDER), {"VOTE_FORCE_NO_TRADE", "VOTE_FORCE_WAR", "defied"});
}
