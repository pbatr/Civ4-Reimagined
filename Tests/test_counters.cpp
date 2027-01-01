#include "engine/WholeGame.h"
#include "CvGameCoreUtils.h"

// The game doesn't count the farms of a player each time, it adds or subtracts one whenever something changes. If one change is
// forgotten, the number stays wrong for the rest of the game. These tests count everything again after some turns.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static std::string text(const char* what, int number) { return std::string(what) + " " + std::to_string(number); }

static void compare(const std::string& what, int counted, int stored)
{
	if (counted != stored)
		failTest(__FILE__, __LINE__, what + ": counted " + std::to_string(counted) + ", stored " + std::to_string(stored));
}

static void countCity(CvCity* city, const std::string& who, std::map<int, int>& unitsMade, std::map<int, int>& buildingsMade, std::map<int, int>& tasksMade)
{
	const std::string where = who + text(", city", city->getID());
	int worldWonders = 0, nationalWonders = 0, governmentCenters = 0, working = 0;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
	{
		const BuildingTypes building = (BuildingTypes)i;
		const BuildingClassTypes kind = (BuildingClassTypes)GC.getBuildingInfo(building).getBuildingClassType();
		if (!GC.getBuildingClassInfo(kind).isNoLimit()) // like the Palace
		{
			worldWonders += isWorldWonderClass(kind) ? city->getNumRealBuilding(building) : 0;
			nationalWonders += isNationalWonderClass(kind) ? city->getNumRealBuilding(building) : 0;
		}
		governmentCenters += GC.getBuildingInfo(building).isGovernmentCenter() ? city->getNumActiveBuilding(building) : 0;
	}
	compare(where + ", world wonders", worldWonders, city->getNumWorldWonders());
	compare(where + ", national wonders", nationalWonders, city->getNumNationalWonders());
	compare(where + ", government center", governmentCenters > 0, city->isGovernmentCenter());
	const int guards = city->plot()->plotCount(PUF_isMilitaryHappiness, -1, -1, city->getOwner()), limit = GET_PLAYER(city->getOwner()).getMilitaryHappinessLimit();
	compare(where + ", units that make it happy", limit > 0 ? std::min(guards, limit) : guards, city->getMilitaryHappinessUnits());
	for (int i = 0; i < NUM_CITY_PLOTS; i++)
	{
		if (!city->isWorkingPlot(i))
			continue;
		const CvPlot* plot = city->getCityIndexPlot(i);
		working += i != CITY_HOME_PLOT;
		CHECK(plot->getWorkingCity() == city);
		for (int j = 0; j < NUM_YIELD_TYPES; j++)
			compare(where + text(", plot", i) + text(", yield", j), plot->calculateYield((YieldTypes)j), plot->getYield((YieldTypes)j));
	}
	compare(where + ", working population", working, city->getWorkingPopulation());
	for (CLLNode<OrderData>* order = city->headOrderQueueNode(); order; order = city->nextOrderQueueNode(order))
	{
		if (order->m_data.eOrderType == ORDER_TRAIN)
		{
			unitsMade[GC.getUnitInfo((UnitTypes)order->m_data.iData1).getUnitClassType()]++;
			tasksMade[order->m_data.iData2]++;
		}
		else if (order->m_data.eOrderType == ORDER_CONSTRUCT)
			buildingsMade[GC.getBuildingInfo((BuildingTypes)order->m_data.iData1).getBuildingClassType()]++;
	}
}

static void countDeals(int i, const std::string& who)
{
	std::map<int, int> exports, imports, gold;
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
		for (const bool second : {false, true})
		{
			const int from = second ? deal->getSecondPlayer() : deal->getFirstPlayer(), to = second ? deal->getFirstPlayer() : deal->getSecondPlayer();
			for (CLLNode<TradeData>* node = second ? deal->headSecondTradesNode() : deal->headFirstTradesNode(); node; node = second ? deal->nextSecondTradesNode(node) : deal->nextFirstTradesNode(node))
			{
				const TradeData& trade = node->m_data;
				if (trade.m_eItemType == TRADE_RESOURCES)
				{
					exports[trade.m_iData] += from == i;
					imports[trade.m_iData] += to == i;
				}
				else if (trade.m_eItemType == TRADE_GOLD_PER_TURN)
				{
					gold[to] -= from == i ? trade.m_iData : 0;
					gold[from] += to == i ? trade.m_iData : 0;
				}
			}
		}
	for (int j = 0; j < GC.getNumBonusInfos(); j++)
	{
		compare(who + text(", exports of resource", j), exports[j], player(i).getBonusExport((BonusTypes)j));
		compare(who + text(", imports of resource", j), imports[j], player(i).getBonusImport((BonusTypes)j));
	}
	for (int j = 0; j < MAX_PLAYERS; j++)
		compare(who + text(", gold per turn from player", j), gold[j], player(i).getGoldPerTurnByPlayer((PlayerTypes)j));
}

static void countPlayer(int i, const std::string& when)
{
	CvPlayerAI& p = player(i);
	CvMap& map = GC.getMap();
	const std::string who = when + text(", player", i);
	std::map<int, int> improvements, religions, corporations, units, unitsMade, buildingsMade, tasksMade, animals;
	std::map<std::pair<int, int>, int> tasks;
	int loop;
	for (int j = 0; j < map.numPlots(); j++)
		if (map.plotByIndex(j)->getOwner() == i)
			improvements[map.plotByIndex(j)->getImprovementType()]++;
	for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
	{
		units[unit->getUnitClassType()]++;
		tasks[{unit->area()->getID(), unit->AI_getUnitAIType()}]++;
		animals[unit->area()->getID()] += unit->isAnimal();
	}
	for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
	{
		for (int j = 0; j < GC.getNumReligionInfos(); j++)
			religions[j] += city->isHasReligion((ReligionTypes)j);
		for (int j = 0; j < GC.getNumCorporationInfos(); j++)
			corporations[j] += city->isHasCorporation((CorporationTypes)j);
		countCity(city, who, unitsMade, buildingsMade, tasksMade);
	}
	for (int j = 0; j < GC.getNumImprovementInfos(); j++)
		compare(who + text(", improvement", j), improvements[j], p.getImprovementCount((ImprovementTypes)j));
	for (int j = 0; j < GC.getNumReligionInfos(); j++)
		compare(who + text(", cities with religion", j), religions[j], p.getHasReligionCount((ReligionTypes)j));
	for (int j = 0; j < GC.getNumCorporationInfos(); j++)
		compare(who + text(", cities with corporation", j), p.isActiveCorporation((CorporationTypes)j) ? corporations[j] : 0, p.getHasCorporationCount((CorporationTypes)j));
	for (int j = 0; j < GC.getNumUnitClassInfos(); j++)
	{
		compare(who + text(", units of class", j), units[j], p.getUnitClassCount((UnitClassTypes)j));
		compare(who + text(", units in production of class", j), unitsMade[j], p.getUnitClassMaking((UnitClassTypes)j));
	}
	for (int j = 0; j < GC.getNumBuildingClassInfos(); j++)
		compare(who + text(", buildings in production of class", j), buildingsMade[j], p.getBuildingClassMaking((BuildingClassTypes)j));
	for (int j = 0; j < NUM_UNITAI_TYPES; j++)
		compare(who + text(", units in production with task", j), tasksMade[j], p.AI_getNumTrainAIUnits((UnitAITypes)j));
	for (CvArea* area = map.firstArea(&loop); area; area = map.nextArea(&loop))
	{
		compare(who + ", animals", animals[area->getID()], area->getAnimalsPerPlayer((PlayerTypes)i));
		for (int j = 0; j < NUM_UNITAI_TYPES; j++)
			compare(who + text(", area", area->getID()) + text(", units with task", j), tasks[{area->getID(), j}], area->getNumAIUnits((PlayerTypes)i, (UnitAITypes)j));
	}
	countDeals(i, who);
}

static void countArea(CvArea* area, const std::string& when)
{
	CvMap& map = GC.getMap();
	const std::string where = when + text(", area", area->getID());
	std::map<int, int> improvements, resources, revealed, power, obstacles;
	int plots = 0, owned = 0;
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		if (plot->area() != area)
			continue;
		plots++;
		owned += plot->isOwned();
		improvements[plot->getImprovementType()]++;
		resources[plot->getBonusType()]++;
		for (int j = 0; j < MAX_TEAMS; j++)
			revealed[j] += plot->isRevealed((TeamTypes)j, false);
		if (const CvCity* city = plot->getPlotCity())
			for (int j = 0; j < GC.getNumBuildingInfos(); j++)
			{
				power[city->getTeam()] += GC.getBuildingInfo((BuildingTypes)j).isAreaCleanPower() ? city->getNumActiveBuilding((BuildingTypes)j) : 0;
				obstacles[city->getTeam()] += GC.getBuildingInfo((BuildingTypes)j).isAreaBorderObstacle() ? city->getNumActiveBuilding((BuildingTypes)j) : 0;
			}
	}
	compare(where + ", plots", plots, area->getNumTiles());
	compare(where + ", owned plots", owned, area->getNumOwnedTiles());
	for (int i = 0; i < GC.getNumImprovementInfos(); i++)
		compare(where + text(", improvement", i), improvements[i], area->getNumImprovements((ImprovementTypes)i));
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		compare(where + text(", resource", i), resources[i], area->getNumBonuses((BonusTypes)i));
	for (int i = 0; i < MAX_TEAMS; i++)
	{
		compare(where + text(", plots revealed to team", i), revealed[i], area->getNumRevealedTiles((TeamTypes)i));
		compare(where + text(", clean power of team", i), power[i] > 0, area->isCleanPower((TeamTypes)i));
		compare(where + text(", border obstacle of team", i), obstacles[i] > 0, area->isBorderObstacle((TeamTypes)i));
	}
}

// Water flows from rivers and lakes through farms and cities to other farms.
static void checkIrrigation(const std::string& when)
{
	CvMap& map = GC.getMap();
	std::vector<bool> irrigated(map.numPlots());
	std::vector<CvPlot*> open;
	const auto irrigate = [&](CvPlot* plot) {
		const int i = map.plotNum(plot->getX(), plot->getY());
		if (irrigated[i] || !plot->isPotentialIrrigation())
			return;
		irrigated[i] = true;
		open.push_back(plot);
	};
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (plot->isFreshWater() || (plot->isOwned() && GET_PLAYER(plot->getOwner()).isAlwaysFreshWater()))
			irrigate(plot);
	}
	while (!open.empty())
	{
		const CvPlot* plot = open.back();
		open.pop_back();
		for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
			if (CvPlot* neighbor = plotDirection(plot->getX(), plot->getY(), (DirectionTypes)i))
				irrigate(neighbor);
	}
	for (int i = 0; i < map.numPlots(); i++)
		compare(when + text(", irrigation of plot", i), irrigated[i], map.plotByIndex(i)->isIrrigated());
}

// Connected plots belong to the same trade network. A plot that a player hasn't discovered can be connected in one direction only.
static void checkTradeNetworks(const std::string& when)
{
	CvMap& map = GC.getMap();
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		if (!player(i).isAlive())
			continue;
		const TeamTypes team = player(i).getTeam();
		for (int j = 0; j < map.numPlots(); j++)
		{
			const CvPlot* plot = map.plotByIndex(j);
			// A plot that belonged to no other keeps its own network when it shouldn't have one anymore. That has no effect.
			CvPlotGroup* network = plot->getPlotGroup((PlayerTypes)i);
			CHECK(plot->isTradeNetwork(team) ? network != NULL : network == NULL || network->getLengthPlots() == 1);
			for (int k = 0; k < NUM_DIRECTION_TYPES && plot->isTradeNetwork(team); k++)
			{
				const CvPlot* neighbor = plotDirection(plot->getX(), plot->getY(), (DirectionTypes)k);
				if (neighbor && neighbor->isTradeNetwork(team) && plot->isTradeNetworkConnected(neighbor, team) && neighbor->isTradeNetworkConnected(plot, team) && plot->getPlotGroup((PlayerTypes)i) != neighbor->getPlotGroup((PlayerTypes)i))
					failTest(__FILE__, __LINE__, when + text(", player", i) + text(": no trade between plot", j) + text(" and plot", map.plotNum(neighbor->getX(), neighbor->getY())));
			}
		}
	}
}

// Without blockades and sight, nothing may be left. The game can't go on afterwards.
static void removeBlockadesAndSight(const std::string& when)
{
	CvMap& map = GC.getMap();
	int loop;
	for (int i = 0; i < MAX_PLAYERS; i++)
		for (CvUnit* unit = player(i).firstUnit(&loop); unit; unit = player(i).nextUnit(&loop))
			unit->setBlockading(false);
	for (int i = 0; i < map.numPlots(); i++)
		map.plotByIndex(i)->updateSight(false, false);
	for (int i = 0; i < map.numPlots(); i++)
		for (int j = 0; j < MAX_TEAMS; j++)
		{
			const std::string where = when + text(", plot", i) + text(", team", j);
			compare(where + ", blockades", 0, map.plotByIndex(i)->getBlockadedCount((TeamTypes)j));
			compare(where + ", sight", 0, map.plotByIndex(i)->getVisibilityCount((TeamTypes)j));
			for (int k = 0; k < GC.getNumInvisibleInfos(); k++)
				compare(where + ", sight of invisible units", 0, map.plotByIndex(i)->getInvisibleVisibilityCount((TeamTypes)j, (InvisibleTypes)k));
		}
}

static void playAndCount(const char* era, int turns, int seed, MapKind map)
{
	startGame(era, seed + (getenv("SEED") ? atoi(getenv("SEED")) : 0), map);
	for (int i = 1; i <= 3; i++)
	{
		for (int turn = 0; turn < turns / 3; turn++)
		{
			preventBankruptcy(200);
			playTurns(1);
		}
		const std::string when = std::string(era) + text(", turn", i * (turns / 3));
		int loop;
		for (int j = 0; j < MAX_PLAYERS; j++)
			if (player(j).isEverAlive())
				countPlayer(j, when);
		for (CvArea* area = GC.getMap().firstArea(&loop); area; area = GC.getMap().nextArea(&loop))
			countArea(area, when);
		checkIrrigation(when);
		checkTradeNetworks(when);
	}
	removeBlockadesAndSight(era);
}

TEST(counters_stay_right_from_the_ancient_era) { playAndCount("ERA_ANCIENT", 90, 1, ONE_CONTINENT); }
TEST(counters_stay_right_from_the_medieval_era) { playAndCount("ERA_MEDIEVAL", 60, 2, ISLANDS); }
TEST(counters_stay_right_from_the_industrial_era) { playAndCount("ERA_INDUSTRIAL", 45, 3, ONE_CONTINENT); }
TEST(counters_stay_right_from_the_modern_era) { playAndCount("ERA_MODERN", 45, 4, ISLANDS); }

// With Autocracy, units make a city happy, but only those of its owner. Units of others may pass through with open borders.
TEST(units_of_others_make_no_city_happy)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_CLASSICAL", 40);
	const UnitTypes spearman = type<UnitTypes>("UNIT_SPEARMAN");
	player(0).setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_AUTOCRACY")).getCivicOptionType(), type<CivicTypes>("CIVIC_AUTOCRACY"));
	CHECK(player(0).getHappyPerMilitaryUnit() > 0);
	player(0).initUnit(spearman, 5, 5);
	CvUnit* guest = player(1).initUnit(spearman, 5, 5);
	CHECK(guest->isMilitaryHappiness());
	CvCity* city = player(0).initCity(5, 5, false, false);
	CHECK_EQUAL(1, city->getMilitaryHappinessUnits());
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(1, city->getMilitaryHappinessUnits());
	guest->kill(false);
	CHECK_EQUAL(1, city->getMilitaryHappinessUnits());
}

// The demographics show the income from trade routes with other players.
TEST(exports_of_all_players_are_the_imports_of_the_others)
{
	startGame("ERA_RENAISSANCE", 4);
	for (int i = 1; i < 4; i++)
		for (int j = 0; j < i; j++)
		{
			GET_TEAM(player(i).getTeam()).meet(player(j).getTeam(), false);
			GET_TEAM(player(i).getTeam()).setOpenBorders(player(j).getTeam(), true);
			GET_TEAM(player(j).getTeam()).setOpenBorders(player(i).getTeam(), true);
		}
	connectEverybody();
	allowForeignTrade();
	playTurns(15);
	int exports = 0, imports = 0, players = 0;
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		if (!player(i).isAlive())
			continue;
		players++;
		int own = 0, loop;
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
			for (int j = 0; j < city->getTradeRoutes(); j++)
				if (CvCity* partner = city->getTradeCity(j))
					if (partner->getOwner() != i)
						own += city->calculateTradeYield(YIELD_COMMERCE, city->calculateTradeProfitTimes100(partner));
		CHECK_EQUAL(own / 100, player(i).calculateTotalExports(YIELD_COMMERCE));
		exports += player(i).calculateTotalExports(YIELD_COMMERCE);
		imports += player(i).calculateTotalImports(YIELD_COMMERCE);
	}
	CHECK_USUAL(exports > 0);
	CHECK(abs(exports - imports) < players); // Each total is rounded down.
}

// When a player dies, the vassals get free before the units disappear.
TEST(a_dead_player_has_no_units_abroad)
{
	startGame("ERA_RENAISSANCE", 5);
	playTurns(3);
	CvTeam& vassal = GET_TEAM((TeamTypes)2);
	vassal.meet((TeamTypes)1, false);
	vassal.setVassal((TeamTypes)1, true, false);
	const CvCity* city = player(2).getCapitalCity();
	const int before = player(1).getNumOutsideUnits();
	for (int i = 0; i < 3; i++)
		player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), city->getX(), city->getY());
	CHECK_EQUAL(before, player(1).getNumOutsideUnits());
	player(1).setAlive(false);
	CHECK(!vassal.isVassal((TeamTypes)1));
	CHECK_EQUAL(0, player(1).getNumUnits());
	CHECK_EQUAL(0, player(1).getNumOutsideUnits());
}
