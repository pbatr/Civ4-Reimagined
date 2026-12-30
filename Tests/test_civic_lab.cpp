// Counts which civics the AI uses in whole games, and which crises it gets. Not a test: it only runs with CIVIC_LAB="era seed turns players".
// Tests/civic_lab.py plays many games and adds up the results.
#include "engine/WholeGame.h"
#include <map>

TEST(civic_lab)
{
	char era[50];
	int seed, turns, players;
	if (!getenv("CIVIC_LAB") || sscanf(getenv("CIVIC_LAB"), "%49s %d %d %d", era, &seed, &turns, &players) != 4)
		return;
	startCrowdedGame(era, seed, players);
	std::map<std::string, int> count;
	struct Watched { bool alive, crisis; int kind, start, cities, population; } last[MAX_CIV_PLAYERS] = {};
	const char* kinds[] = {"political", "economic", "health"};
	for (int turn = 1; turn <= turns && GC.getGame().getGameState() == GAMESTATE_ON; turn++)
	{
		playTurns(1);
		for (int i = 0; i < players; i++)
		{
			CvPlayerAI& p = GET_PLAYER((PlayerTypes)i);
			Watched& w = last[i];
			const std::string in = " " + std::to_string((int)p.getCurrentEra());
			if (!p.isAlive())
			{
				if (w.alive)
					count[(w.crisis ? std::string("died_in_crisis ") + kinds[w.kind] : std::string("died_otherwise")) + in]++;
				w.alive = false;
				continue;
			}
			w.alive = true;
			const bool crisis = p.isCrisis();
			if (crisis && !w.crisis)
			{
				w.kind = p.isCivilWarCrisis() ? 0 : p.isInflationCrisis() ? 1 : 2;
				count[std::string("crisis ") + kinds[w.kind] + in]++;
				w.start = turn;
			}
			else if (!crisis && w.crisis)
			{
				count[std::string("ended ") + kinds[w.kind]]++;
				count[std::string("cities_before ") + kinds[w.kind]] += w.cities;
				count[std::string("cities_after ") + kinds[w.kind]] += p.getNumCities();
				count[std::string("population_before ") + kinds[w.kind]] += w.population;
				count[std::string("population_after ") + kinds[w.kind]] += p.getTotalPopulation();
			}
			if (!crisis)
			{
				w.cities = p.getNumCities();
				w.population = p.getTotalPopulation();
			}
			w.crisis = crisis;
			count["turns" + in]++;
			count["in_crisis" + in] += crisis;
			count[std::string("ideology ") + std::to_string((int)p.getIdeology()) + in]++;
			for (int j = 0; j < GC.getNumCivicOptionInfos(); j++)
				count[std::string("civic ") + GC.getCivicInfo(p.getCivics((CivicOptionTypes)j)).getType() + in]++;
			for (int j = 0; j < GC.getNumCivicInfos(); j++)
				count[std::string("possible ") + GC.getCivicInfo((CivicTypes)j).getType() + in] += p.canDoCivics((CivicTypes)j);
		}
	}
	for (const auto& entry : count)
		printf("LAB %s %d\n", entry.first.c_str(), entry.second);
}
