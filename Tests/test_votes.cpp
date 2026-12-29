#include "engine/HumanPlayer.h"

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
	}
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
				const int choice = turn * 7 % (int)selection->aVoteOptions.size();
				resolutions.insert(GC.getVoteInfo(selection->aVoteOptions[choice].eVote).getType());
				game.setVoteChosen(choice, id);
			}
		playTurns(1);
		checkTotals("after a vote in turn " + std::to_string(turn));
	}
	CHECK(game.getSecretaryGeneral(eSource) != NO_TEAM);
	CHECK(resolutions.size() > 1);
	return resolutions;
}

TEST(votes_in_the_united_nations) { holdVotes("BUILDING_UNITED_NATIONS", 6, 15, false); }
TEST(votes_in_the_united_nations_in_wartime) { holdVotes("BUILDING_UNITED_NATIONS", 8, 15, true); }
TEST(votes_in_the_apostolic_palace) { holdVotes("BUILDING_APOSTOLIC_PALACE", 10, 15, false); }
TEST(votes_in_the_apostolic_palace_in_wartime) { holdVotes("BUILDING_APOSTOLIC_PALACE", 12, 15, true); }
