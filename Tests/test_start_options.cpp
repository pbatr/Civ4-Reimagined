#include "engine/WholeGame.h"

// Options that only matter when a game starts.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void startWith(GameOptionTypes option, int seed)
{
	TestEngine::GameRules rules;
	rules.options.push_back(option);
	startCrowdedGame("ERA_ANCIENT", seed, 9, ONE_CONTINENT, rules);
}

// Everybody behaves like somebody else, but keeps the name, the traits and the favorite civic of the leader.
TEST(random_personalities_differ_from_the_leaders)
{
	int changed = 0, same = 0;
	for (int seed = 1; seed <= 4; seed++)
	{
		startWith(GAMEOPTION_RANDOM_PERSONALITIES, seed);
		std::set<LeaderHeadTypes> personalities;
		for (int i = 0; i < 9; i++)
		{
			const LeaderHeadTypes personality = player(i).getPersonalityType();
			CHECK(personality != NO_LEADER && personality != GC.getDefineINT("BARBARIAN_LEADER"));
			same += !personalities.insert(personality).second;
			changed += personality != player(i).getLeaderType();
			for (int j = 0; j < GC.getNumTraitInfos(); j++)
				CHECK_EQUAL(GC.getLeaderHeadInfo(player(i).getLeaderType()).hasTrait(j), player(i).hasTrait((TraitTypes)j));
		}
		playTurns(5);
	}
	CHECK(changed > 25);
	CHECK_EQUAL(0, same); // The game avoids that two leaders behave the same way.

	startWith(GAMEOPTION_NO_ESPIONAGE, 1);
	for (int i = 0; i < 9; i++)
		CHECK_EQUAL((int)player(i).getLeaderType(), (int)player(i).getPersonalityType());
}

// The difficulty of a multiplayer game is the average of the human players.
TEST(multiplayer_games_use_the_average_difficulty)
{
	const struct { int first, second, average; } cases[] = {{2, 4, 3}, {8, 8, 8}, {0, 0, 0}, {3, 4, 4}, {0, 8, 4}};
	for (const auto& test : cases)
	{
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME", "CIVILIZATION_FRANCE"});
		GC.getInitCore().setSlotStatus((PlayerTypes)1, SS_TAKEN);
		CHECK(player(0).isHuman() && player(1).isHuman() && !player(2).isHuman());
		GC.getInitCore().setHandicap((PlayerTypes)0, (HandicapTypes)test.first);
		GC.getInitCore().setHandicap((PlayerTypes)1, (HandicapTypes)test.second);
		GC.getInitCore().setType(GAME_MP_NEW);
		GC.getGame().setInitialItems();
		CHECK_EQUAL(test.average, (int)GC.getGame().getHandicapType());
		GC.getInitCore().setType(GAME_SP_NEW);
	}
}

// With an advanced start, some may already have cities next to each other, so everybody has to keep peace for some turns.
TEST(peace_after_an_advanced_start)
{
	for (const bool advanced : {false, true})
	{
		TestEngine::GameRules rules;
		if (advanced)
			rules.options.push_back(GAMEOPTION_ADVANCED_START);
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME", "CIVILIZATION_FRANCE"}, "ERA_ANCIENT", 20, 1, rules);
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++)
				if (i != j)
				{
					CHECK_EQUAL(advanced, team(i).isForcePeace((TeamTypes)j));
					team(i).meet((TeamTypes)j, false);
					CHECK_EQUAL(!advanced, team(i).canDeclareWar((TeamTypes)j));
				}
		CHECK(team(0).isAtWar(BARBARIAN_TEAM));
		while (GC.getGame().getGameTurn() < GC.getDefineINT("PEACE_TREATY_LENGTH"))
			GC.getGame().incrementGameTurn();
		CHECK(!team(0).isAtWar((TeamTypes)1));
	}
}

// Shuffled teams keep their size, and only humans change places with each other.
TEST(shuffled_teams_only_swap_humans)
{
	int moved = 0;
	for (int seed = 1; seed <= 12; seed++)
	{
		TestEngine::GameRules rules;
		rules.playersPerTeam = 2;
		TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_ROME", "CIVILIZATION_FRANCE", "CIVILIZATION_GREECE", "CIVILIZATION_ENGLAND", "CIVILIZATION_GERMANY"},
			"ERA_ANCIENT", 20, seed, rules);
		CvInitCore& setup = GC.getInitCore();
		for (int i = 1; i < 4; i++)
			setup.setSlotStatus((PlayerTypes)i, SS_TAKEN);
		setup.setType(GAME_MP_NEW);
		std::vector<int> before, after;
		for (int i = 0; i < 6; i++)
			before.push_back(setup.getTeam((PlayerTypes)i));
		for (const bool shuffle : {false, true})
		{
			setup.setMPOption(MPOPTION_SHUFFLE_TEAMS, shuffle);
			GC.getGame().init(setup.getHandicap((PlayerTypes)0));
			after.clear();
			for (int i = 0; i < 6; i++)
				after.push_back(setup.getTeam((PlayerTypes)i));
			if (!shuffle)
				CHECK(before == after);
		}
		moved += before != after;
		CHECK_EQUAL(before[4], after[4]);
		CHECK_EQUAL(before[5], after[5]);
		std::sort(before.begin(), before.end());
		std::sort(after.begin(), after.end());
		CHECK(before == after);
		setup.setMPOption(MPOPTION_SHUFFLE_TEAMS, false);
		setup.setType(GAME_SP_NEW);
	}
	CHECK(moved >= 4); // two of three orders make new teams
}

// A colony that becomes independent also gets a random personality.
TEST(colonies_get_random_personalities)
{
	std::set<LeaderHeadTypes> personalities;
	int changed = 0;
	for (int seed = 1; seed <= 4; seed++)
	{
		TestEngine::GameRules rules;
		rules.options.push_back(GAMEOPTION_RANDOM_PERSONALITIES);
		startCrowdedGame("ERA_RENAISSANCE", seed, 4, ISLANDS, rules);
		playTurns(2);
		const CvArea* home = player(0).getCapitalCity()->area();
		const CvArea* colony = NULL;
		for (int i = 0; i < GC.getMap().numPlots() && (colony == NULL || colony->getCitiesPerPlayer((PlayerTypes)0) < 2); i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (plot->area() == home || (colony != NULL && plot->area() != colony) || plot->area()->getNumTiles() < 20 || !player(0).canFound(plot->getX(), plot->getY()))
				continue;
			player(0).found(plot->getX(), plot->getY());
			colony = plot->area();
		}
		CHECK_USUAL(colony != NULL && player(0).canSplitArea(colony->getID()));
		if (colony == NULL || !player(0).canSplitArea(colony->getID()))
			continue;
		CHECK(player(0).splitEmpire(colony->getID()));
		const LeaderHeadTypes personality = player(4).getPersonalityType();
		CHECK(player(4).isAlive());
		CHECK(personality != NO_LEADER && personality != GC.getDefineINT("BARBARIAN_LEADER"));
		changed += personality != player(4).getLeaderType();
		personalities.insert(personality);
		playTurns(2);
	}
	CHECK_USUAL(changed >= 3);
	CHECK_USUAL(personalities.size() >= 3);
}

TEST(the_worker_limit_is_the_promised_one)
{
	const UnitTypes worker = type<UnitTypes>("UNIT_WORKER");
	const std::wstring help = gDLL->getText("TXT_KEY_GAMEOPTION_UNLIMITED_WORKERS_HELP").GetCString();
	const size_t number = help.find_first_of(L"0123456789");
	CHECK(number != std::wstring::npos);
	const int limit = std::stoi(help.substr(number));
	for (const bool unlimited : {false, true})
	{
		TestEngine::GameRules rules;
		if (unlimited)
			rules.options.push_back(GAMEOPTION_UNLIMITED_WORKERS);
		startCrowdedGame("ERA_MEDIEVAL", 3, 3, ONE_CONTINENT, rules);
		playTurns(1);
		CvCity* city = player(0).getCapitalCity();
		int workers = player(0).getUnitClassCount((UnitClassTypes)GC.getUnitInfo(worker).getUnitClassType());
		while (city->canTrain(worker) && workers < 3 * limit)
		{
			player(0).initUnit(worker, city->getX(), city->getY());
			workers++;
		}
		CHECK_EQUAL(unlimited ? 3 * limit : limit, workers);
	}
}

// Nobody meets the same leader twice, no matter who behaves like whom.
TEST(colonies_get_leaders_that_are_not_in_the_game)
{
	TestEngine::GameRules rules;
	rules.options.push_back(GAMEOPTION_RANDOM_PERSONALITIES);
	rules.options.push_back(GAMEOPTION_LEAD_ANY_CIV);
	startCrowdedGame("ERA_ANCIENT", 2, 6, ONE_CONTINENT, rules);
	std::set<LeaderHeadTypes> leaders;
	for (int i = 0; i < 6; i++)
		leaders.insert(player(i).getLeaderType());
	CivLeaderArray possible;
	CHECK(player(0).getSplitEmpireLeaders(possible));
	std::set<LeaderHeadTypes> found;
	for (const auto& choice : possible)
	{
		CHECK(!leaders.count(choice.second));
		found.insert(choice.second);
	}
	// Everybody else is possible, even if somebody has that personality.
	for (int i = 0; i < GC.getNumLeaderHeadInfos(); i++)
		CHECK_EQUAL(!leaders.count((LeaderHeadTypes)i), found.count((LeaderHeadTypes)i) > 0);
}
