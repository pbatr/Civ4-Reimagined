// Counts which civics the AI uses in whole games, and which crises it gets. Not a test: it only runs with CIVIC_LAB="era seed turns players".
// Tests/civic_lab.py plays many games and adds up the results.
#include "engine/WholeGame.h"
#include <map>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

struct Ratings : CvPlayerAI
{
	static int of(const CvPlayerAI& p, CivicTypes civic) { return (p.*&Ratings::AI_civicValue)(civic, false, p.getStateReligion() != NO_RELIGION, 1, p.getIdeology()); }
};

// Compares the strength of civics: half of the civs must use them as soon as they know all technologies for them, the other half plays as usual.
// BRANCHES="name half civics;name half civics", for example BRANCHES="plan0 0 CIVIC_CENTRAL_PLANNING;plan1 1 CIVIC_CENTRAL_PLANNING".
// The game is the same for all branches until the first civ can adopt the first civic of the first branch. From there on every branch plays its own
// copy of the game to the end, and writes the results to BRANCH_FILE plus its name.
struct Adoption
{
	std::string name;
	int half;
	std::vector<CivicTypes> civics;
	int learned[MAX_CIV_PLAYERS]; // the turn in which a civ could adopt them, for both halves
	Adoption() : half(-1) { std::fill(learned, learned + MAX_CIV_PLAYERS, 0); }
	static std::vector<Adoption> all()
	{
		std::vector<Adoption> result;
		std::stringstream branches(getenv("BRANCHES") ? getenv("BRANCHES") : "");
		for (std::string text; std::getline(branches, text, ';');)
		{
			Adoption a;
			std::stringstream parts(text);
			std::string civics;
			parts >> a.name >> a.half >> civics;
			std::stringstream list(civics);
			for (std::string civic; std::getline(list, civic, ',');)
				a.civics.push_back(type<CivicTypes>(civic.c_str()));
			result.push_back(a);
		}
		return result;
	}
	bool knows(const CvPlayer& p, size_t first, size_t end) const
	{
		for (size_t i = first; i < end; i++)
		{
			const TechTypes tech = (TechTypes)GC.getCivicInfo(civics[i]).getTechPrereq();
			if (tech != NO_TECH && !GET_TEAM(p.getTeam()).isHasTech(tech))
				return false;
		}
		return p.isAlive();
	}
	bool affects(int player) const { return player % 2 == half; }
	void apply(CvPlayerAI& p) const
	{
		if (!affects(p.getID()) || learned[p.getID()] == 0)
			return;
		for (CivicTypes civic : civics)
			p.setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
		p.AI_setCivicTimer(10);
	}
};

// A turn that never ends would also stop the real game. Shows who is still moving.
static void showWhoBlocksTheTurn()
{
	printf("PROBLEM: turn %d never ends\n", GC.getGame().getGameTurn());
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		CvPlayerAI& p = GET_PLAYER((PlayerTypes)i);
		if (!p.isAlive() || !p.isTurnActive())
			continue;
		printf("player %d, %s: human %d, auto moves %d, busy %d, ready %d, crisis %d, %d cities\n", i, GC.getCivilizationInfo(p.getCivilizationType()).getType(), p.isHuman(), p.isAutoMoves(),
			p.hasBusyUnit(), p.hasReadyUnit(true), p.isCrisis(), p.getNumCities());
		int loop;
		for (CvSelectionGroup* group = p.firstSelectionGroup(&loop); group; group = p.nextSelectionGroup(&loop))
		{
			CvUnit* unit = group->getHeadUnit();
			if (!unit || (!group->isBusy() && !group->readyToMove(true)))
				continue;
			printf("  group %d of %d units at %d %d, busy %d, ready %d, activity %d, %d missions (first %d), head %s for %s, moves %d of %d, fighting %d, damage %d, cargo %d, transport %d\n", group->getID(), group->getNumUnits(),
				group->getX(), group->getY(), group->isBusy(), group->readyToMove(true), group->getActivityType(), group->getLengthMissionQueue(),
				group->getLengthMissionQueue() > 0 ? group->getMissionType(0) : -1, GC.getUnitInfo(unit->getUnitType()).getType(), GC.getUnitAIInfo(unit->AI_getUnitAIType()).getType(),
				unit->getMoves(), unit->maxMoves(), unit->isFighting(), unit->getDamage(), unit->getCargo(), unit->getTransportUnit() != NULL);
		}
	}
	TestEngine::onLog([](const char* line) { printf("LOG %s%s", line, strchr(line, '\n') ? "" : "\n"); });
	for (int i = 0; i < 3; i++)
		GC.getGame().update();
	TestEngine::onLog(NULL);
	fflush(stdout);
}

TEST(civic_lab)
{
	std::vector<Adoption> branches = Adoption::all();
	Adoption adoption;
	char era[50];
	int seed, turns, players;
	if (!getenv("CIVIC_LAB") || sscanf(getenv("CIVIC_LAB"), "%49s %d %d %d", era, &seed, &turns, &players) != 4)
		return;
	if (getenv("MAP_FILE"))
		startTotestraGame(era, seed, getenv("MAP_FILE"));
	else
		startCrowdedGame(era, seed, players);
	std::map<std::string, int> count;
	struct Watched { bool alive, crisis; int kind, start, cities, population, reform, planned; } last[MAX_CIV_PLAYERS] = {};
	const char* kinds[] = {"political", "economic", "health"};
	for (int turn = 1; turn <= turns && GC.getGame().getGameState() == GAMESTATE_ON; turn++)
	{
		const int before = GC.getGame().getGameTurn();
		playTurns(1);
		if (GC.getGame().getGameTurn() == before && GC.getGame().getGameState() == GAMESTATE_ON)
			return showWhoBlocksTheTurn();
		for (int i = 0; i < players && !branches.empty(); i++)
			if (branches[0].knows(GET_PLAYER((PlayerTypes)i), 0, 1))
			{
				fflush(stdout);
				bool child = false;
				for (size_t j = 0; j < branches.size() && !child; j++)
				{
					const pid_t process = fork();
					CHECK(process >= 0);
					child = process == 0;
					if (child)
					{
						adoption = branches[j];
						CHECK(freopen((std::string(getenv("BRANCH_FILE")) + adoption.name + ".txt").c_str(), "w", stdout) != NULL);
					}
					else
						waitpid(process, NULL, 0);
				}
				if (!child)
					return;
				branches.clear();
				count["branched"] = turn;
			}
		int techs = 0, alive = 0;
		const auto countTechs = [](const CvPlayerAI& p)
		{
			int n = 0;
			for (int j = 0; j < GC.getNumTechInfos(); j++)
				n += GET_TEAM(p.getTeam()).isHasTech((TechTypes)j);
			return n;
		};
		for (int i = 0; i < players; i++)
			if (GET_PLAYER((PlayerTypes)i).isAlive())
			{
				techs += countTechs(GET_PLAYER((PlayerTypes)i));
				alive++;
			}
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
			count["production" + in] += p.calculateTotalYield(YIELD_PRODUCTION);
			if (!adoption.civics.empty())
			{
				if (adoption.learned[i] == 0 && adoption.knows(p, 0, adoption.civics.size()))
					adoption.learned[i] = turn;
				std::vector<std::string> groups;
				const std::string side = adoption.affects(i) ? "with " : "without ";
				if (turn % 10 == 0)
					groups.push_back(side + "turn " + std::to_string(turn) + " "); // all civs
				if (adoption.learned[i] > 0 && (turn - adoption.learned[i]) % 10 == 0)
					groups.push_back(side + "since " + std::to_string(turn - adoption.learned[i]) + " "); // since they could adopt the civics
				for (const std::string& group : groups)
				{
					count[group + "civs"]++;
					count[group + "techs"] += 100 * countTechs(p);
					count[group + "ahead"] += 100 * countTechs(p) - 100 * techs / alive;
					count[group + "cities"] += 100 * p.getNumCities();
					count[group + "population"] += 100 * p.getTotalPopulation();
					count[group + "trust"] += 100 * p.getTrustModifier();
					count[group + "production"] += 100 * p.calculateTotalYield(YIELD_PRODUCTION);
					count[group + "commerce"] += 100 * p.calculateTotalYield(YIELD_COMMERCE);
					count[group + "research"] += 100 * p.calculateResearchRate();
					count[group + "power"] += p.getPower();
					count[group + "crises"] += 100 * p.getCrisisCount();
					count[group + "workshops"] += 100 * p.getImprovementCount(type<ImprovementTypes>("IMPROVEMENT_WORKSHOP"));
					count[group + "towns"] += 100 * p.getImprovementCount(type<ImprovementTypes>("IMPROVEMENT_TOWN"));
				}
				adoption.apply(p);
			}
			// How Central Planning works out, in steps of 10 turns since its start, compared with the average civ
			if (!p.isCivic(type<CivicTypes>("CIVIC_CENTRAL_PLANNING")))
				w.planned = 0;
			else if (w.planned == 0)
				w.planned = turn;
			if (w.planned > 0 && p.getNumCities() > 0)
			{
				const std::string step = " " + std::to_string((turn - w.planned) / 10);
				count["planning turns" + step]++;
				count["planning techs" + step] += 100 * countTechs(p) - 100 * techs / alive;
				count["planning production" + step] += 100 * p.calculateTotalYield(YIELD_PRODUCTION) / p.getNumCities();
			}
			if (p.isCivic(type<CivicTypes>("CIVIC_COLLECTIVISM")) || p.isCivic(type<CivicTypes>("CIVIC_ONE_PARTY_STATE")))
			{
				const std::string civic = p.isCivic(type<CivicTypes>("CIVIC_COLLECTIVISM")) ? "collective " : "party ";
				int loop;
				for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
				{
					count[civic + "cities"]++;
					count[civic + "angry"] += city->angryPopulation();
				}
			}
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
	if (GC.getGame().getVictory() != NO_VICTORY)
		printf("WON in turn %d: %s by team %d, %s\n", GC.getGame().getGameTurn(), GC.getVictoryInfo(GC.getGame().getVictory()).getType(), GC.getGame().getWinner(),
			adoption.affects(GC.getGame().getWinner()) ? "with the civics" : "without the civics");
	printf("%s, %s, %s, players at %s\n", GC.getWorldInfo(GC.getMap().getWorldSize()).getType(), GC.getHandicapInfo(GC.getGame().getHandicapType()).getType(),
		GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getType(), GC.getHandicapInfo(GET_PLAYER((PlayerTypes)1).getHandicapType()).getType());
	for (const auto& entry : count)
		printf("LAB %s %d\n", entry.first.c_str(), entry.second);
}
