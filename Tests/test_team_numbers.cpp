#include "engine/WholeGame.h"

// Usually, every player has a team with the same number. That hides mistakes when the DLL confuses players and teams.
// With other numbers in the same order, a game has to go on in exactly the same way, down to the last random number.

// The log mentions the numbers of teams, too.
static std::string withoutNumber(std::string line, int distance)
{
	if (line.find(" has met: ") != std::string::npos)
		return "";
	for (size_t i = line.find("eam "); i != std::string::npos; i = line.find("eam ", i + 1))
	{
		size_t end = i + 4;
		while (end < line.size() && isdigit(line[end]))
			end++;
		const int number = atoi(line.c_str() + i + 4);
		if (end > i + 4 && number != BARBARIAN_TEAM)
			line.replace(i + 4, end - i - 4, std::to_string(number / distance));
	}
	return line;
}

static std::vector<std::string> history(const char* era, int seed, MapKind map, int turns, int members, int distance, int playerDistance, std::vector<std::string>* log)
{
	TestEngine::GameRules rules;
	rules.playersPerTeam = members;
	rules.teamDistance = distance;
	rules.playerDistance = playerDistance;
	startGame(era, seed, map, rules);
	if (log)
		TestEngine::onLog([=](const char* line) { log->push_back(withoutNumber(line, distance)); });
	std::vector<std::string> turnsPlayed;
	for (int turn = 0; turn < turns; turn++)
	{
		playTurns(1);
		std::string now = "turn " + std::to_string(turn) + " random " + std::to_string(GC.getGame().getSorenRand().getSeed());
		for (int i = 0; i < 4; i++)
		{
			const CvPlayer& player = GET_PLAYER((PlayerTypes)(i * playerDistance));
			CHECK_EQUAL(i / members * distance, (int)player.getTeam());
			now += " | " + std::to_string(player.getNumCities()) + " " + std::to_string(player.getTotalPopulation()) + " " + std::to_string(player.getNumUnits())
				+ " " + std::to_string(player.getGold()) + " " + std::to_string(player.calculateScore());
		}
		turnsPlayed.push_back(now);
	}
	if (log)
		TestEngine::onLog(NULL);
	return turnsPlayed;
}

static void compareGames(const char* era, int seed, MapKind map, int turns, int members = 1, int playerDistance = 1)
{
	if (getenv("SEED"))
		seed += atoi(getenv("SEED"));
	std::vector<std::string> logs[2];
	const bool show = getenv("SHOW_LOG") != NULL;
	const std::vector<std::string> usual = history(era, seed, map, turns, members, 1, 1, show ? &logs[0] : NULL);
	const std::vector<std::string> other = history(era, seed, map, turns, members, 3, playerDistance, show ? &logs[1] : NULL);
	for (size_t i = 0; i < std::min(logs[0].size(), logs[1].size()); i++)
		if (logs[0][i] != logs[1][i])
		{
			for (size_t j = i < 25 ? 0 : i - 25; j < i; j++)
				printf("both: %s\n", logs[0][j].c_str());
			for (int j = 0; j < 2; j++)
				for (size_t k = i; k < std::min(i + 6, logs[j].size()); k++)
					printf("%s: %s\n", j ? "other numbers" : "same numbers", logs[j][k].c_str());
			break;
		}
	for (size_t i = 0; i < usual.size(); i++)
		if (usual[i] != other[i])
			return failTest(__FILE__, __LINE__, "The game depends on the numbers of the teams or players:\n  " + usual[i] + "\n  " + other[i]);
}

TEST(team_numbers_dont_matter_in_an_ancient_game) { compareGames("ERA_ANCIENT", 1, ONE_CONTINENT, 150); }
TEST(team_numbers_dont_matter_in_a_medieval_game) { compareGames("ERA_MEDIEVAL", 2, ONE_CONTINENT, 80); }
TEST(team_numbers_dont_matter_in_a_modern_game) { compareGames("ERA_MODERN", 3, ISLANDS, 60); }
TEST(team_numbers_dont_matter_for_partners)
{
	compareGames("ERA_CLASSICAL", 4, ONE_CONTINENT, 80, 2);
	compareGames("ERA_INDUSTRIAL", 5, ISLANDS, 60, 2);
}

// There can be closed slots between the players.
TEST(closed_slots_dont_matter)
{
	compareGames("ERA_ANCIENT", 6, ONE_CONTINENT, 120, 1, 3);
	compareGames("ERA_MEDIEVAL", 7, ISLANDS, 60, 1, 3);
	compareGames("ERA_MODERN", 8, ONE_CONTINENT, 50, 1, 3);
}

// In the menu for custom games, players can choose any team. New colonies need one that nobody has.
TEST(a_colony_gets_a_team_of_its_own)
{
	TestEngine::GameRules rules;
	rules.teamDistance = 2; // The second player has the number of the first closed slot.
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE", 24, 1, rules);
	CvPlayerAI& england = GET_PLAYER((PlayerTypes)0);
	CvPlayerAI& france = GET_PLAYER((PlayerTypes)1);
	CvPlayerAI& colony = GET_PLAYER((PlayerTypes)2);
	CHECK_EQUAL(2, (int)france.getTeam());
	std::set<TeamTypes> teams;
	for (int i = 0; i < MAX_PLAYERS; i++)
		CHECK(teams.insert(GET_PLAYER((PlayerTypes)i).getTeam()).second);

	for (int x = 0; x < 24; x++)
		for (int y = 10; y <= 12; y++)
			GC.getMap().plot(x, y)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	france.found(18, 5);
	england.found(5, 4);
	england.found(5, 17);
	england.found(12, 17);
	CHECK(england.splitEmpire(GC.getMap().plot(5, 17)->getArea()));
	CHECK(colony.isAlive());
	CHECK_EQUAL(1, GET_TEAM(colony.getTeam()).getNumMembers());
	CHECK_EQUAL(1, GET_TEAM(france.getTeam()).getNumMembers());
	CHECK_EQUAL(2, colony.getNumCities());
	CHECK(GET_TEAM(colony.getTeam()).isVassal(england.getTeam()));
}
