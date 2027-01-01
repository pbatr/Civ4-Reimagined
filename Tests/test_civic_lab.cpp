// Counts which civics the AI uses in whole games, and which crises it gets. Not a test: it only runs with CIVIC_LAB="era seed turns players".
// Tests/civic_lab.py plays many games and adds up the results.
#include "engine/WholeGame.h"
#include <map>

struct Ratings : CvPlayerAI
{
	static int of(const CvPlayerAI& p, CivicTypes civic) { return (p.*&Ratings::AI_civicValue)(civic, false, p.getStateReligion() != NO_RELIGION, 1, p.getIdeology()); }
};

TEST(civic_lab)
{
	char era[50];
	int seed, turns, players;
	if (!getenv("CIVIC_LAB") || sscanf(getenv("CIVIC_LAB"), "%49s %d %d %d", era, &seed, &turns, &players) != 4)
		return;
	if (getenv("MAP_FILE"))
		startTotestraGame(era, seed, getenv("MAP_FILE"));
	else
		startCrowdedGame(era, seed, players);
	std::map<std::string, int> count;
	struct Watched { bool alive, crisis; int kind, start, cities, population, reform; } last[MAX_CIV_PLAYERS] = {};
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
				if (w.kind == 0)
					w.reform = turn;
			}
			if (!crisis)
			{
				w.cities = p.getNumCities();
				w.population = p.getTotalPopulation();
			}
			w.crisis = crisis;
			// The ideology some turns after a political crisis, when the AI has used its reform. "1" means that the ideology's technology is known.
			std::string known;
			for (int j = 0; j < GC.getNumIdeologyInfos(); j++)
			{
				known += GET_TEAM(p.getTeam()).isHasTech((TechTypes)GC.getIdeologyInfo((IdeologyTypes)j).getTechPrereq()) ? "1" : "0";
				count["knows " + std::to_string(j) + in] += known[j] == '1';
			}
			if (w.reform > 0 && turn == w.reform + 5)
				count["reform " + known + " " + std::to_string((int)p.getIdeology())]++;
			count["turns" + in]++;
			count["in_crisis" + in] += crisis;
			count["cities" + in] += p.getNumCities();
			count["commerce" + in] += p.calculateTotalYield(YIELD_COMMERCE);
			count["broke" + in] += p.getGold() <= 0 && p.calculateGoldRate() < 0;
			count["at_war" + in] += GET_TEAM(p.getTeam()).getAtWarCount(true) > 0;
			count[std::string("ideology ") + std::to_string((int)p.getIdeology()) + in]++;
			for (int j = 0; j < GC.getNumCivicOptionInfos(); j++)
				count[std::string("civic ") + GC.getCivicInfo(p.getCivics((CivicOptionTypes)j)).getType() + in]++;
			// How the AI rates each civic, compared with the best one of its column, in percent of its commerce
			for (int option = 0; turn % 10 == 0 && !crisis && p.getNumCities() > 0 && option < GC.getNumCivicOptionInfos(); option++)
			{
				std::map<int, int> ratings;
				int best = -MAX_INT;
				for (int j = 0; j < GC.getNumCivicInfos(); j++)
					if (GC.getCivicInfo((CivicTypes)j).getCivicOptionType() == option && p.canDoCivics((CivicTypes)j))
					{
						// The AI logs most parts of its rating as "... Value of <reason>: <number>".
						const std::string name = std::string(GC.getCivicInfo((CivicTypes)j).getType()) + in + " ";
						if (getenv("PARTS"))
							TestEngine::onLog([&](const char* line)
							{
								const std::string text(line);
								const size_t end = text.rfind(": ");
								if (text.find("Value of ") != std::string::npos && end != std::string::npos)
									count["part " + name + text.substr(text.find("Value of ") + 9, end - text.find("Value of ") - 9)] += atoi(text.c_str() + end + 2);
							});
						ratings[j] = Ratings::of(p, (CivicTypes)j);
						TestEngine::onLog(NULL);
						best = std::max(best, ratings[j]);
						count["total " + name] += ratings[j];
					}
				for (const auto& rating : ratings)
				{
					const std::string name = std::string(GC.getCivicInfo((CivicTypes)rating.first).getType()) + in;
					count["rated " + name]++;
					count["best " + name] += rating.second == best;
					count["behind " + name] += 100 * (best - rating.second) / std::max(1, p.calculateTotalYield(YIELD_COMMERCE));
				}
			}
			for (int j = 0; j < GC.getNumCivicInfos(); j++)
				count[std::string("possible ") + GC.getCivicInfo((CivicTypes)j).getType() + in] += p.canDoCivics((CivicTypes)j);
		}
	}
	for (int i = 0; i < players; i++)
	{
		const CvPlayerAI& p = GET_PLAYER((PlayerTypes)i);
		count["end_alive"] += p.isAlive();
		count["end_cities"] += p.isAlive() ? p.getNumCities() : 0;
		count["end_commerce"] += p.isAlive() ? p.calculateTotalYield(YIELD_COMMERCE) : 0;
		if (p.isAlive())
			count["end_ideology " + std::to_string((int)p.getIdeology())]++;
		for (int j = 0; p.isAlive() && j < GC.getNumTechInfos(); j++)
			count["end_techs"] += GET_TEAM(p.getTeam()).isHasTech((TechTypes)j);
	}
	count["end_turn"] = GC.getGame().getGameTurn();
	printf("%s, %s, %s, players at %s\n", GC.getWorldInfo(GC.getMap().getWorldSize()).getType(), GC.getHandicapInfo(GC.getGame().getHandicapType()).getType(),
		GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getType(), GC.getHandicapInfo(GET_PLAYER((PlayerTypes)1).getHandicapType()).getType());
	for (const auto& entry : count)
		printf("LAB %s %d\n", entry.first.c_str(), entry.second);
}
