// Lets two versions of the AI play against each other. Tests/arena.py runs this for many maps and compares them.
#include "engine/WholeGame.h"
#include "CvSelectionGroupAI.h"
#include <cstring>
#include <set>

// Which players use the experiments. In all other tests, everyone does.
static std::vector<char> g_experimental(MAX_PLAYERS, true);

bool isExperiment(int player, int number)
{
	static const std::set<int> numbers = []
	{
		std::set<int> result;
		std::stringstream list(getenv("EXPERIMENTS") ? getenv("EXPERIMENTS") : "");
		for (std::string item; std::getline(list, item, ',');)
			result.insert(atoi(item.c_str()));
		return result;
	}();
	return numbers.count(number) && (player < 0 || g_experimental[player]);
}

int experimentValue(const char* name, int normal) { return getenv(name) ? atoi(getenv(name)) : normal; }

// Gives every player three cities and an army for two separate wars: 0 attacks 1, and 3 attacks 2.
// The attackers have a third more units. The wars last until the end.
static void startWar()
{
	const int offsets[][2] = {{0, 0}, {4, 1}, {-1, 4}};
	const UnitAITypes army[] = {UNITAI_CITY_DEFENSE, UNITAI_CITY_DEFENSE, UNITAI_CITY_DEFENSE, UNITAI_ATTACK_CITY, UNITAI_ATTACK_CITY, UNITAI_ATTACK_CITY, UNITAI_ATTACK, UNITAI_ATTACK, UNITAI_COLLATERAL, UNITAI_COUNTER};
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		for (const int* offset : offsets)
		{
			CvPlot* plot = GC.getMap().plot(player.getStartingPlot()->getX() + offset[0], player.getStartingPlot()->getY() + offset[1]);
			plot->setPlotType(PLOT_LAND);
			CvCityAI* city = (CvCityAI*)player.initCity(plot->getX(), plot->getY(), true, true);
			city->setPopulation(5);
			for (int bonus = 0; bonus < GC.getNumBonusInfos(); bonus++)
				city->changeFreeBonus((BonusTypes)bonus, 1);
			for (UnitAITypes role : army)
			{
				const UnitTypes unit = city->AI_bestUnitAI(role);
				if (unit != NO_UNIT)
					for (int copies = (i == 0 || i == 3) && offset == offsets[0] ? 2 : 1; copies > 0; copies--)
						player.initUnit(unit, plot->getX(), plot->getY(), role);
			}
		}
	}
	const int wars[][2] = {{0, 1}, {3, 2}};
	for (const int* war : wars)
	{
		const TeamTypes attacker = (TeamTypes)war[0], defender = (TeamTypes)war[1];
		GET_TEAM(attacker).meet(defender, false);
		GET_TEAM(attacker).declareWar(defender, false, WARPLAN_TOTAL);
		GET_TEAM(attacker).setPermanentWarPeace(defender, true);
		GET_TEAM(defender).setPermanentWarPeace(attacker, true);
	}
}

// Makes the wars more realistic: half of the cities have walls and some have a castle, and nobody has to disband
// the army right away because they can't pay for it.
static void prepareWar(int seed)
{
	const char* buildings[] = {"BUILDING_WALLS", "BUILDING_CASTLE"};
	const int shares[] = {50, 20};
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		player.changeBaseFreeUnits(player.getNumUnits());
		int loop, number = 0;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop), number++)
			for (int kind = 0; kind < 2; kind++)
			{
				const BuildingTypes building = type<BuildingTypes>(buildings[kind]);
				const TechTypes tech = (TechTypes)GC.getBuildingInfo(building).getPrereqAndTech();
				if ((number * 37 + seed * (kind ? 29 : 13)) % 100 < shares[kind] && (tech == NO_TECH || GET_TEAM(player.getTeam()).isHasTech(tech)))
					city->setNumRealBuilding(building, 1);
			}
	}
}

// Gives everyone all technologies that are at most as far in the tech tree as this one
static void giveTechs(const char* last)
{
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getGridX() <= GC.getTechInfo(type<TechTypes>(last)).getGridX())
			for (int player = 0; player < 4; player++)
				GET_TEAM((TeamTypes)player).setHasTech((TechTypes)i, true, (PlayerTypes)player, false, false);
}

// Watches a game and counts what happens, for the side without experiments (0) and with them (1)
struct Statistics
{
	struct Siege { int lastTurn, bestRatio; bool taken, withSiegeUnits; };

	std::map<CvPlot*, int> owners;
	std::map<std::pair<int, CvPlot*>, std::vector<Siege>> sieges;
	int conquests[2] = {0, 0};
	int unitsAtStart[4], unitsAfterOneTurn[4];
	static inline int battles, disbanded;

	static void onLog(const char* line)
	{
		// Battles are logged as "0.95<tab>1": the odds and who won.
		battles += strstr(line, "Combat: ") != NULL || (isdigit(line[0]) && line[1] == '.' && strchr(line, '\t'));
		disbanded += strstr(line, "due to financial trouble") != NULL;
		if (getenv("SHOW_LOG"))
			printf("%s", line);
	}

	void start()
	{
		battles = disbanded = 0;
		for (int i = 0; i < 4; i++)
			unitsAtStart[i] = unitsAfterOneTurn[i] = GET_PLAYER((PlayerTypes)i).getNumMilitaryUnits();
	}

	void afterTurn(int turn, int turnsPlayed)
	{
		for (int i = 0; i < 4; i++)
		{
			CvPlayer& player = GET_PLAYER((PlayerTypes)i);
			if (turnsPlayed == 1)
				unitsAfterOneTurn[i] = player.getNumMilitaryUnits();
			int loop;
			for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			{
				const auto old = owners.find(city->plot());
				if (old != owners.end() && old->second != i)
				{
					conquests[g_experimental[i]]++;
					std::vector<Siege>& stacks = sieges[{i, city->plot()}];
					if (!stacks.empty() && turn - stacks.back().lastTurn <= 2)
						stacks.back().taken = true;
				}
				owners[city->plot()] = i;
			}
		}
		for (int i = 0; i < 4; i++)
		{
			int loop;
			CvPlayer& player = GET_PLAYER((PlayerTypes)i);
			for (CvSelectionGroup* group = player.firstSelectionGroup(&loop); group; group = player.nextSelectionGroup(&loop))
				if (group->getNumUnits() >= 4 && group->getDomainType() == DOMAIN_LAND && group->getHeadUnit()->canFight() && !group->plot()->isCity())
					for (int direction = 0; direction < NUM_DIRECTION_TYPES; direction++)
					{
						CvPlot* plot = plotDirection(group->getX(), group->getY(), (DirectionTypes)direction);
						if (plot && plot->isCity() && atWar(plot->getTeam(), player.getTeam()))
							watchSiege(i, plot, (CvSelectionGroupAI*)group, turn);
					}
		}
	}

	void watchSiege(int player, CvPlot* city, CvSelectionGroupAI* group, int turn)
	{
		std::vector<Siege>& stacks = sieges[{player, city}];
		if (stacks.empty() || turn - stacks.back().lastTurn > 2 || stacks.back().taken)
			stacks.push_back({turn, 0, false, false});
		Siege& siege = stacks.back();
		siege.lastTurn = turn;
		siege.bestRatio = std::max(siege.bestRatio, group->AI_compareStacks(city, false));
		for (CLLNode<IDInfo>* node = group->headUnitNode(); node; node = group->nextUnitNode(node))
			siege.withSiegeUnits |= ::getUnit(node->m_data)->combatLimit() < 100;
	}

	void print() const
	{
		int cities[2] = {0, 0}, population[2] = {0, 0}, army[2] = {0, 0}, siege[2][4] = {{0}};
		for (int i = 0; i < 4; i++)
		{
			CvPlayer& player = GET_PLAYER((PlayerTypes)i);
			const int side = g_experimental[i];
			cities[side] += player.getNumCities();
			population[side] += player.getTotalPopulation();
			int loop;
			for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
				if (unit->canFight())
					army[side] += std::max(0, unit->getUnitInfo().getProductionCost());
		}
		for (const auto& [key, stacks] : sieges)
			for (const Siege& stack : stacks)
			{
				int* counts = siege[g_experimental[key.first]];
				counts[0]++;
				counts[1] += stack.taken;
				counts[2] += stack.bestRatio < 125;
				counts[3] += stack.withSiegeUnits;
			}
		printf("\nARENA {\"battles\": %d, \"disbanded\": %d, \"start\": [%d, %d, %d, %d], \"after\": [%d, %d, %d, %d]", battles, disbanded,
			unitsAtStart[0], unitsAtStart[1], unitsAtStart[2], unitsAtStart[3], unitsAfterOneTurn[0], unitsAfterOneTurn[1], unitsAfterOneTurn[2], unitsAfterOneTurn[3]);
		const std::pair<const char*, const int*> values[] = {{"cities", cities}, {"population", population}, {"army", army}, {"conquests", conquests}};
		for (const auto& value : values)
			printf(", \"%s\": [%d, %d]", value.first, value.second[0], value.second[1]);
		printf(", \"sieges\": [[%d, %d, %d, %d], [%d, %d, %d, %d]]}\n", siege[0][0], siege[0][1], siege[0][2], siege[0][3], siege[1][0], siege[1][1], siege[1][2], siege[1][3]);
	}
};

// One game. PLAY is the era, the number of turns and the map's number, such as "ERA_CLASSICAL 260 1".
// ARENA=1 gives the experiments to players 0 and 3, ARENA=0 to players 1 and 2. Without it, everyone gets them.
// WAR=1 starts with armies at war, ISLANDS=1 gives everyone an island, and TECHS=TECH_CHEMISTRY all technologies up to there.
// SHOW_TURNS=1 prints the state of each player every turn, SHOW_LOG=1 what the AI writes to its log and the result of every battle.
TEST(arena_game)
{
	char era[50];
	int turns, seed;
	if (!getenv("PLAY") || sscanf(getenv("PLAY"), "%49s %d %d", era, &turns, &seed) != 3)
		return;
	for (int i = 0; i < 4; i++)
		g_experimental[i] = !getenv("ARENA") || (i == 0 || i == 3) == (atoi(getenv("ARENA")) == 1);
	TestEngine::onLog(Statistics::onLog);
	TestEngine::GameRules rules;
	rules.onlyAI = true;
	startGame(era, seed, getenv("ISLANDS") ? ISLANDS : ONE_CONTINENT, rules);
	if (getenv("TECHS"))
		giveTechs(getenv("TECHS"));
	if (getenv("WAR"))
	{
		startWar();
		prepareWar(seed);
	}
	Statistics statistics;
	statistics.start();
	// The game can end early if someone wins.
	for (int turn = 1; turn <= turns && GC.getGame().getGameState() == GAMESTATE_ON; turn++)
	{
		playTurns(1);
		statistics.afterTurn(GC.getGame().getGameTurn(), turn);
	}
	TestEngine::onLog(NULL);
	statistics.print();
	std::fill(g_experimental.begin(), g_experimental.end(), true);
}

// The same with many civilizations on a map of Tests/mapscripts/make_map.py, whose path is in MAP_FILE.
// BIG_ARENA=1 gives the experiments to the players with odd numbers, BIG_ARENA=0 to the others.
TEST(big_arena_game)
{
	char era[50];
	int turns, seed;
	if (!getenv("BIG_ARENA") || !getenv("MAP_FILE") || !getenv("PLAY") || sscanf(getenv("PLAY"), "%49s %d %d", era, &turns, &seed) != 3)
		return;
	for (size_t i = 0; i < g_experimental.size(); i++)
		g_experimental[i] = (int)i % 2 == atoi(getenv("BIG_ARENA"));
	startTotestraGame(era, seed, getenv("MAP_FILE"));
	playTurns(turns);
	long alive[2] = {0, 0}, cities[2] = {0, 0}, population[2] = {0, 0}, land[2] = {0, 0}, commerce[2] = {0, 0}, techs[2] = {0, 0}, score[2] = {0, 0};
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		const CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		const int side = g_experimental[i];
		if (!player.isAlive())
			continue;
		alive[side]++;
		cities[side] += player.getNumCities();
		population[side] += player.getTotalPopulation();
		land[side] += player.getTotalLand();
		commerce[side] += player.calculateTotalYield(YIELD_COMMERCE);
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
			techs[side] += GET_TEAM(player.getTeam()).isHasTech((TechTypes)tech);
		score[side] += GC.getGame().getPlayerScore((PlayerTypes)i);
	}
	printf("\nBIG {\"turn\": %d", GC.getGame().getGameTurn());
	const std::pair<const char*, const long*> values[] = {{"alive", alive}, {"cities", cities}, {"population", population}, {"land", land}, {"commerce", commerce}, {"techs", techs}, {"score", score}};
	for (const auto& value : values)
		printf(", \"%s\": [%ld, %ld]", value.first, value.second[0], value.second[1]);
	printf("}\n");
	std::fill(g_experimental.begin(), g_experimental.end(), true);
}

// Used by Tests/mapscripts/make_map.py. PLACE_RESOURCES is the map's number.
TEST(place_totestra_resources)
{
	if (getenv("PLACE_RESOURCES") && getenv("MAP_FILE") && getenv("RESULT_FILE"))
		placeTotestraResources(atoi(getenv("PLACE_RESOURCES")), getenv("MAP_FILE"), getenv("RESULT_FILE"));
}
