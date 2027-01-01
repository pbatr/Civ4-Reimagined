#include "engine/HumanPlayer.h"
#include "CvDLLButtonPopup.h"

struct Access : CvGame
{
	static void process(CvGame& game, const VoteTriggeredData& data, int change) { (game.*&Access::processVote)(data, change); }
	static void count(CvGame& game) { (game.*&Access::doVoteResults)(); }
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
				// The game should go on, so nobody may win by vote if there is something else to choose. test_victories.cpp covers that.
				std::vector<int> choices, others;
				std::set<int> kinds;
				for (int i = 0; i < (int)selection->aVoteOptions.size(); i++)
				{
					choices.push_back(i);
					if (GC.getVoteInfo(selection->aVoteOptions[i].eVote).isVictory())
						continue;
					others.push_back(i);
					kinds.insert(selection->aVoteOptions[i].eVote);
				}
				if (kinds.size() > 1)
					choices = others;
				const int choice = choices[held++ % choices.size()];
				resolutions.insert(GC.getVoteInfo(selection->aVoteOptions[choice].eVote).getType());
				game.setVoteChosen(choice, id);
			}
		preventBankruptcy();
		playTurns(1);
		if (game.getGameState() != GAMESTATE_ON)
			break; // One of the resolutions is the diplomatic victory.
		checkTotals("after a vote in turn " + std::to_string(turn));
	}
	CHECK_USUAL(held > 0); // which needs somebody who chooses the resolutions
	if (getenv("SHOW_TURNS"))
		for (const std::string& name : resolutions)
			printf("%s\n", name.c_str());
	CHECK_USUAL(resolutions.size() > 1);
	return resolutions;
}

TEST(votes_in_the_united_nations) { holdVotes("BUILDING_UNITED_NATIONS", 6, 15, false); }
TEST(votes_in_the_united_nations_in_wartime) { holdVotes("BUILDING_UNITED_NATIONS", 9, 15, true); }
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
	// Wars come last, because they prevent others.
	std::stable_partition(result.begin(), result.end(), [](const VoteSelectionSubData& option) { return !GC.getVoteInfo(option.eVote).isForceWar(); });
	return result;
}

// A deal that a resolution can forbid
static void letDealsAge() // New deals can't be cancelled yet.
{
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
		deal->setInitialGameTurn(GC.getGame().getGameTurn() - 100);
}

static void openBordersByDeal(int first, int second)
{
	CvGame& game = GC.getGame();
	TradeData openBorders;
	setTradeItem(&openBorders, TRADE_OPEN_BORDERS);
	CLinkList<TradeData> ours, theirs;
	ours.insertAtEnd(openBorders);
	theirs.insertAtEnd(openBorders);
	game.implementDeal((PlayerTypes)first, (PlayerTypes)second, &ours, &theirs);
	letDealsAge();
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
	{
		preventBankruptcy();
		playTurns(1);
	}
	CHECK_USUAL(game.getSecretaryGeneral(source) != NO_TEAM); // if a candidate gets enough votes
	if (relations == REBEL)
	{
		// One of them can lose their city, and the other one is still there for the embargo and the war.
		for (const int rebel : {2, 3})
		{
			player(rebel).setLoyalMember(source, false);
			openBordersByDeal(1, rebel);
		}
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
		openBordersByDeal(1, 3);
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
			if (relations == REBEL && vote.isAssignCity() && option.ePlayer == 2)
				continue; // keeps the cities, see above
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
		if (!passed.count(name) && !getenv("WORLD"))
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
	checkPassed(passEverything("BUILDING_UNITED_NATIONS", 15, REBEL), {"VOTE_UN_ASSIGN_CITY", "VOTE_UN_FORCE_NO_TRADE", "VOTE_UN_FORCE_WAR", "defied"});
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
	checkPassed(passEverything("BUILDING_APOSTOLIC_PALACE", 17, REBEL), {"VOTE_ASSIGN_CITY", "VOTE_FORCE_WAR", "defied"});
}

TEST(all_resolutions_of_the_apostolic_palace_against_an_outsider)
{
	checkPassed(passEverything("BUILDING_APOSTOLIC_PALACE", 19, OUTSIDER), {"VOTE_FORCE_NO_TRADE", "VOTE_FORCE_WAR", "defied"});
}

// The answers that a player has in the window that asks for a vote
static std::set<int> answers(int id, int whose)
{
	const PlayerTypes active = GC.getGame().getActivePlayer();
	GC.getInitCore().setActivePlayer((PlayerTypes)whose);
	CvPopupInfo info(BUTTONPOPUP_DIPLOVOTE, id);
	int notUsed;
	TestEngine::userInterface().buttons.clear();
	CHECK(CvDLLButtonPopup::getInstance().launchButtonPopup((CvPopup*)&notUsed, info));
	GC.getInitCore().setActivePlayer(active);
	const std::vector<int>& buttons = TestEngine::userInterface().buttons;
	return std::set<int>(buttons.begin(), buttons.end());
}

// The AI may only vote like a human in its place could.
static void checkAnswers(const char* building, int seed, bool war, bool vassals)
{
	start(building, seed);
	CvGame& game = GC.getGame();
	VoteSourceTypes source = NO_VOTESOURCE;
	for (int i = 0; i < GC.getNumVoteSourceInfos(); i++)
		if (game.isDiploVote((VoteSourceTypes)i))
			source = (VoteSourceTypes)i;
	CHECK(source != NO_VOTESOURCE);
	if (war)
		team(1).declareWar((TeamTypes)2, true, WARPLAN_TOTAL);
	if (vassals)
		for (int master : {0, 1})
			team(master + 2).setVassal((TeamTypes)master, true, master == 0);
	std::map<std::string, int> votes;
	for (int secretary = 0; secretary < 2; secretary++)
	{
		game.setSecretaryGeneralTimer(source, secretary ? 10 : 0);
		game.setVoteTimer(source, 0);
		for (int vote = 0; vote < GC.getNumVoteInfos(); vote++)
			for (int other = -1; other < 4; other++)
			{
				VoteSelectionSubData option;
				option.eVote = (VoteTypes)vote;
				option.iCityId = -1;
				option.ePlayer = (PlayerTypes)other;
				option.eOtherPlayer = NO_PLAYER;
				const CvVoteInfo& info = GC.getVoteInfo((VoteTypes)vote);
				const bool aboutSomebody = info.isForceWar() || info.isForcePeace() || info.isForceNoTrade();
				if (!info.isVoteSourceType(source) || info.isAssignCity() || aboutSomebody != (other != -1))
					continue;
				if (aboutSomebody && !game.isValidVoteSelection(source, option))
					continue;
				const int id = game.addVoteTriggered(source, option)->getID();
				for (int i = 0; i < 4; i++)
				{
					if (!player(i).isVotingMember(source))
						continue;
					const std::set<int> possible = answers(id, i);
					CHECK(!possible.empty());
					if (!game.isTeamVote((VoteTypes)vote))
						CHECK(possible.count(PLAYER_VOTE_YES) && possible.count(PLAYER_VOTE_NO));
					for (int repeat = 0; repeat < 5; repeat++)
					{
						const int chosen = player(i).AI_diploVote(option, source, false);
						votes[info.getType() + std::string(" ") + std::to_string(chosen)]++;
						if (!possible.count(chosen))
							printf("%s: player %d votes %d, which a human couldn't\n", info.getType(), i, chosen);
						CHECK(possible.count(chosen));
					}
				}
				game.deleteVoteTriggered(id);
			}
	}
	if (getenv("SHOW_TURNS"))
		for (const auto& vote : votes)
			printf("%s: %d\n", vote.first.c_str(), vote.second);
	CHECK(votes.size() > 3);
}

TEST(the_ai_votes_like_humans_could_in_the_united_nations)
{
	checkAnswers("BUILDING_UNITED_NATIONS", 6, false, false);
	checkAnswers("BUILDING_UNITED_NATIONS", 7, true, false);
	checkAnswers("BUILDING_UNITED_NATIONS", 8, false, true);
}
TEST(the_ai_votes_like_humans_could_in_the_apostolic_palace)
{
	checkAnswers("BUILDING_APOSTOLIC_PALACE", 10, false, false);
	checkAnswers("BUILDING_APOSTOLIC_PALACE", 11, true, false);
	checkAnswers("BUILDING_APOSTOLIC_PALACE", 12, false, true);
}

// Its power needs a friendly Pope of another civilization. But it still wants to win, and to lead the United Nations.
TEST(the_holy_roman_empire_votes_for_itself_unless_it_is_about_the_pope)
{
	const auto check = [](const char* era, const char* building, const char* vote, bool forItself)
	{
		TestEngine::newGame({"CIVILIZATION_HOLY_ROMAN", "CIVILIZATION_CHINA", "CIVILIZATION_INCA"});
		for (int i = 0; i < 3; i++)
		{
			player(i).found(4 + 5 * i, 10);
			player(i).getCapitalCity()->setHasReligion((ReligionTypes)0, true, false);
			player(i).setLastStateReligion((ReligionTypes)0);
			if (!player(i).isStateReligion())
				player(i).changeStateReligionCount(1);
			for (int j = 0; j < i; j++)
				team(i).meet((TeamTypes)j, false);
		}
		player(0).setCurrentEra(type<EraTypes>(era));
		player(0).getCapitalCity()->setPopulation(12);
		CHECK(player(0).getVoteSourceStateReligionUnitProductionModifier() > 0);
		player(0).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>(building), 1);
		const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>(building)).getVoteSourceType();
		CHECK(GC.getGame().isTeamVoteEligible((TeamTypes)0, source));
		VoteSelectionSubData option;
		option.eVote = type<VoteTypes>(vote);
		option.iCityId = -1;
		option.ePlayer = option.eOtherPlayer = NO_PLAYER;
		CHECK_EQUAL(forItself, player(0).AI_diploVote(option, source, false) == 0);
	};
	check("ERA_MEDIEVAL", "BUILDING_APOSTOLIC_PALACE", "VOTE_POPE", false);
	check("ERA_MEDIEVAL", "BUILDING_APOSTOLIC_PALACE", "VOTE_RELIGIOUS_VICTORY", true);
	check("ERA_MODERN", "BUILDING_UNITED_NATIONS", "VOTE_SECRETARY_GENERAL", true);
	check("ERA_MODERN", "BUILDING_UNITED_NATIONS", "VOTE_VICTORY", true);
}

// Everyone votes on everything in many political situations. This only looks for errors and for votes that make no sense.
static void voteInManySituations(const char* building, int seed, int least)
{
	start(building, seed);
	CvGame& game = GC.getGame();
	VoteSourceTypes source = NO_VOTESOURCE;
	for (int i = 0; i < GC.getNumVoteSourceInfos(); i++)
		if (game.isDiploVote((VoteSourceTypes)i))
			source = (VoteSourceTypes)i;
	CHECK(source != NO_VOTESOURCE);
	CvRandom dice;
	dice.init(seed);
	const auto upTo = [&](int count) { return (int)dice.get((unsigned short)count, "situation"); };
	std::map<std::string, std::set<int>> votes;
	for (int round = 0; round < 60; round++)
	{
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& p = player(i);
			p.setLoyalMember(source, upTo(3) > 0);
			p.setLastStateReligion((ReligionTypes)(upTo(3) == 0 ? 1 : 0));
			for (int civic = 0; civic < GC.getNumCivicInfos(); civic++)
				if (upTo(6) == 0)
					p.setCivics((CivicOptionTypes)GC.getCivicInfo((CivicTypes)civic).getCivicOptionType(), (CivicTypes)civic);
			for (int j = 0; j < 4; j++)
			{
				if (i == j)
					continue;
				p.AI_changeAttitudeExtra((PlayerTypes)j, upTo(31) - 15 - p.AI_getAttitudeExtra((PlayerTypes)j));
				if (j > i && !team(i).isAVassal() && !team(j).isAVassal())
				{
					const bool war = upTo(4) == 0;
					if (war && !team(i).isAtWar((TeamTypes)j))
					{
						team(i).AI_setWarPlan((TeamTypes)j, NO_WARPLAN);
						team(j).AI_setWarPlan((TeamTypes)i, NO_WARPLAN);
						team(i).declareWar((TeamTypes)j, false, WARPLAN_TOTAL);
					}
					else if (!war && team(i).isAtWar((TeamTypes)j))
						team(i).makePeace((TeamTypes)j, false);
					if (!war && upTo(2) == 0 && !team(i).isOpenBorders((TeamTypes)j))
						openBordersByDeal(i, j);
				}
				if (team(i).isAtWar((TeamTypes)j))
					team(i).AI_changeWarSuccess((TeamTypes)j, upTo(80));
				else if (upTo(5) == 0)
					team(i).AI_setWarPlan((TeamTypes)j, upTo(2) ? WARPLAN_PREPARING_LIMITED : NO_WARPLAN);
			}
		}
		for (int i = 0; i < 4; i++)
			player(i).AI_updateAttitudeCache();
		game.setSecretaryGeneralTimer(source, upTo(2) ? 10 : 0);
		game.setVoteTimer(source, 0);
		for (int vote = 0; vote < GC.getNumVoteInfos(); vote++)
		{
			const CvVoteInfo& info = GC.getVoteInfo((VoteTypes)vote);
			if (!info.isVoteSourceType(source))
				continue;
			const bool aboutSomebody = info.isForceWar() || info.isForcePeace() || info.isForceNoTrade() || info.isAssignCity();
			for (int whom = aboutSomebody ? 0 : -1; whom < (aboutSomebody ? 4 : 0); whom++)
				for (int newOwner = info.isAssignCity() ? 0 : -1; newOwner < (info.isAssignCity() ? 4 : 0); newOwner++)
				{
					VoteSelectionSubData option;
					option.eVote = (VoteTypes)vote;
					option.ePlayer = (PlayerTypes)whom;
					option.eOtherPlayer = (PlayerTypes)newOwner;
					option.iCityId = info.isAssignCity() && player(whom).getCapitalCity() ? player(whom).getCapitalCity()->getID() : -1;
					if (info.isAssignCity() && (whom == newOwner || option.iCityId == -1))
						continue;
					if (!game.isValidVoteSelection(source, option))
						continue;
					for (int i = 0; i < 4; i++)
						if (player(i).isVotingMember(source))
							for (const bool propose : {false, true})
							{
								const PlayerVoteTypes chosen = player(i).AI_diploVote(option, source, propose);
								votes[info.getType()].insert(chosen);
								if (info.isAssignCity() && whom == i && team(i).getID() != game.getSecretaryGeneral(source))
									CHECK(chosen != PLAYER_VOTE_YES); // nobody gives away their capital
								if (info.isForceWar() && whom == i)
									CHECK(chosen != PLAYER_VOTE_YES || team(i).getID() == game.getSecretaryGeneral(source));
							}
				}
		}
	}
	if (getenv("SHOW_TURNS"))
		for (const auto& vote : votes)
		{
			printf("%s:", vote.first.c_str());
			for (const int chosen : vote.second)
				printf(" %d", chosen);
			printf("\n");
		}
	CHECK_USUAL((int)votes.size() >= least);
}

TEST(votes_in_many_situations_in_the_united_nations) { voteInManySituations("BUILDING_UNITED_NATIONS", 5, 8); }
TEST(votes_in_many_situations_in_the_apostolic_palace) { voteInManySituations("BUILDING_APOSTOLIC_PALACE", 6, 8); }

// The less somebody likes a player, the more they are for an embargo against that player. A vassal is always against it.
TEST(those_who_dislike_a_player_vote_for_the_embargo)
{
	int yes = 0, no = 0;
	for (int seed = 1; seed <= 4; seed++)
	{
		start("BUILDING_UNITED_NATIONS", seed);
		CvGame& game = GC.getGame();
		const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>("BUILDING_UNITED_NATIONS")).getVoteSourceType();
		VoteSelectionSubData option;
		option.iCityId = -1;
		option.eOtherPlayer = NO_PLAYER;
		for (int i = 0; i < GC.getNumVoteInfos(); i++)
			if (GC.getVoteInfo((VoteTypes)i).isForceNoTrade() && GC.getVoteInfo((VoteTypes)i).isVoteSourceType(source))
				option.eVote = (VoteTypes)i;
		letDealsAge(); // The players may have made some on their own.
		const TeamTypes secretary = game.getSecretaryGeneral(source);
		for (int target = 0; target < 4; target++)
		{
			option.ePlayer = (PlayerTypes)target;
			for (int i = 0; i < 4; i++)
			{
				if (i == target || i == secretary || team(i).isAtWar((TeamTypes)target) || team(i).AI_getWarPlan((TeamTypes)target) != NO_WARPLAN)
					continue;
				if (!team(i).isOpenBorders((TeamTypes)target))
					openBordersByDeal(i, target);
				CHECK(player(i).canStopTradingWithTeam((TeamTypes)target));
				bool liked = false;
				for (int extra = -40; extra <= 40; extra += 5)
				{
					player(i).AI_setAttitudeExtra((PlayerTypes)target, extra);
					player(i).AI_updateAttitudeCache((PlayerTypes)target);
					for (const bool propose : {false, true})
						if (player(i).AI_diploVote(option, source, propose) == PLAYER_VOTE_YES)
						{
							yes++;
							if (liked && !propose)
								failTest(__FILE__, __LINE__, "votes for the embargo with " + std::to_string(extra) + ", but not when the target is liked less");
						}
						else
						{
							no++;
							liked |= !propose;
						}
				}
			}
		}
		for (int i = 0; i < 4; i++)
			for (int target = 0; target < 4; target++)
				if (i != target && i != secretary && !team(i).isAVassal() && !team(target).isAVassal() && team(i).getVassalCount() == 0 && !team(i).isAtWar((TeamTypes)target))
				{
					team(target).assignVassal((TeamTypes)i, false);
					player(i).AI_setAttitudeExtra((PlayerTypes)target, -40);
					player(i).AI_updateAttitudeCache((PlayerTypes)target);
					option.ePlayer = (PlayerTypes)target;
					CHECK(team(i).isVassal((TeamTypes)target));
					CHECK(player(i).AI_diploVote(option, source, false) != PLAYER_VOTE_YES);
				}
	}
	CHECK_USUAL(yes > 20);
	CHECK_USUAL(no > 20);
}

// A vassal goes to war together with the master. So the question is whether the master can declare it, for every member of the vassal's team.
TEST(all_members_of_a_team_give_the_same_answer)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = 2;
	startCrowdedGame("ERA_MODERN", 5, 6, ONE_CONTINENT, rules);
	playTurns(3);
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>("BUILDING_UNITED_NATIONS")).getVoteSourceType();
	VoteSelectionSubData war;
	war.eVote = type<VoteTypes>("VOTE_UN_FORCE_WAR");
	war.ePlayer = (PlayerTypes)4;
	war.iCityId = -1;
	war.eOtherPlayer = NO_PLAYER;
	for (int master = 0; master < 2; master++)
	{
		const int vassal = 1 - master;
		team(master).assignVassal((TeamTypes)vassal, false);
		CHECK(team(vassal).isVassal((TeamTypes)master));
		CHECK(!team(vassal).canDeclareWar((TeamTypes)2));
		CHECK(team(master).canDeclareWar((TeamTypes)2));
		for (int i = 0; i < 4; i++)
			CHECK(player(i).canDoResolution(source, war));
		team(master).freeVassal((TeamTypes)vassal);
	}
}

// When the team of the secretary general joins another one, the new team takes over the office, if it is a full member.
TEST(an_alliance_keeps_the_office_of_the_secretary_general)
{
	int kept = 0, vacant = 0;
	for (const char* building : {"BUILDING_UNITED_NATIONS", "BUILDING_APOSTOLIC_PALACE"})
		for (const int partner : {0, 3}) // the owner of the palace and one with another religion
		{
			start(building, 2);
			CvGame& game = GC.getGame();
			const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>(building)).getVoteSourceType();
			VoteTriggeredData result;
			result.iId = 0;
			result.eVoteSource = source;
			result.kVoteOption.iCityId = -1;
			result.kVoteOption.ePlayer = NO_PLAYER;
			for (int i = 0; i < GC.getNumVoteInfos(); i++)
				if (GC.getVoteInfo((VoteTypes)i).isSecretaryGeneral() && GC.getVoteInfo((VoteTypes)i).isVoteSourceType(source))
					result.kVoteOption.eVote = (VoteTypes)i;
			game.setVoteOutcome(result, (PlayerVoteTypes)1);
			CHECK_EQUAL((TeamTypes)1, game.getSecretaryGeneral(source));

			if (team(partner).isAtWar((TeamTypes)1))
				team(partner).makePeace((TeamTypes)1);
			team(partner).addTeam((TeamTypes)1);
			CHECK(!team(1).isAlive());
			const bool member = team(partner).isFullMember(source);
			CHECK_EQUAL(member ? partner : (int)NO_TEAM, (int)game.getSecretaryGeneral(source));
			(member ? kept : vacant)++;
			playTurns(2);
		}
	CHECK_EQUAL(3, kept);
	CHECK_EQUAL(1, vacant);
}

// Who defied a resolution isn't a full member anymore, until they vote for one that passes.
TEST(rebels_become_loyal_when_they_support_a_resolution)
{
	for (const bool support : {false, true})
	{
		start("BUILDING_UNITED_NATIONS", 21);
		CvGame& game = GC.getGame();
		const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>("BUILDING_UNITED_NATIONS")).getVoteSourceType();
		VoteSelectionSubData option;
		option.eVote = NO_VOTE;
		for (const VoteSelectionSubData& possible : allOptions(source))
			if (option.eVote == NO_VOTE && !GC.getVoteInfo(possible.eVote).isSecretaryGeneral() && !GC.getVoteInfo(possible.eVote).isVictory() && game.isValidVoteSelection(source, possible))
				option = possible;
		CHECK(option.eVote != NO_VOTE);
		player(2).setLoyalMember(source, false);
		CHECK(!player(2).isFullMember(source));
		const int id = game.addVoteTriggered(source, option)->getID();
		for (int i = 0; i < 4; i++)
		{
			CHECK(player(i).isVotingMember(source));
			game.setPlayerVote((PlayerTypes)i, id, i == 2 && !support ? PLAYER_VOTE_NO : PLAYER_VOTE_YES);
		}
		player(2).getCapitalCity()->setPopulation(1); // can't prevent it alone
		Access::count(game);
		CHECK(game.isVotePassed(option.eVote));
		CHECK_EQUAL(support, player(2).isLoyalMember(source));
		CHECK_EQUAL(support, player(2).isFullMember(source));
	}
}

// Who wants to take a city away from somebody isn't their friend, but who votes against it is.
TEST(owners_remember_votes_about_their_cities)
{
	start("BUILDING_APOSTOLIC_PALACE", 22);
	CvGame& game = GC.getGame();
	const VoteSourceTypes source = (VoteSourceTypes)GC.getBuildingInfo(type<BuildingTypes>("BUILDING_APOSTOLIC_PALACE")).getVoteSourceType();
	VoteSelectionSubData option;
	option.eVote = NO_VOTE;
	for (int i = 0; i < GC.getNumVoteInfos(); i++)
		if (GC.getVoteInfo((VoteTypes)i).isAssignCity() && GC.getVoteInfo((VoteTypes)i).isVoteSourceType(source))
			option.eVote = (VoteTypes)i;
	CHECK(option.eVote != NO_VOTE);
	option.ePlayer = (PlayerTypes)1;
	option.iCityId = player(1).getCapitalCity()->getID();
	option.eOtherPlayer = (PlayerTypes)2;
	const int id = game.addVoteTriggered(source, option)->getID();
	const auto against = [](int voter) { return player(1).AI_getMemoryCount((PlayerTypes)voter, MEMORY_VOTED_AGAINST_US); };
	const auto forUs = [](int voter) { return player(1).AI_getMemoryCount((PlayerTypes)voter, MEMORY_VOTED_FOR_US); };
	const struct { int voter; PlayerVoteTypes vote; int against, forUs; } votes[] = {
		{2, PLAYER_VOTE_YES, 1, 0}, {0, PLAYER_VOTE_NO, 0, 1}, {3, PLAYER_VOTE_ABSTAIN, 0, 0}, {1, PLAYER_VOTE_NO, 0, 0}};
	for (const auto& entry : votes)
	{
		const int badBefore = against(entry.voter), goodBefore = forUs(entry.voter);
		game.castVote((PlayerTypes)entry.voter, id, entry.vote);
		CHECK_EQUAL((int)entry.vote, (int)game.getPlayerVote((PlayerTypes)entry.voter, id));
		CHECK_EQUAL(badBefore + entry.against, against(entry.voter));
		CHECK_EQUAL(goodBefore + entry.forUs, forUs(entry.voter));
	}
}
