#include "WholeGame.h"
#include "CvEventReporter.h"
#include "CvGameTextMgr.h"
#include "CvMapGenerator.h"
#include <fstream>
#include <functional>

static bool isIsland(int x, int y)
{
	const bool home = (x % 14 >= 2 && x % 14 <= 10) && (y % 14 >= 2 && y % 14 <= 10);
	const bool small = (x % 14 == 13 || x % 14 == 12) && (y % 14 >= 12 || (y >= 4 && y <= 8));
	return home || small;
}

static void createIslands()
{
	CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		plot->setPlotType(isIsland(plot->getX(), plot->getY()) ? PLOT_LAND : PLOT_OCEAN, false, false);
	}
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (plot->isWater())
			plot->setTerrainType(type<TerrainTypes>(plot->isAdjacentToLand() ? "TERRAIN_COAST" : "TERRAIN_OCEAN"), false, false);
	}
}

// In the game, the map script does this, because the data of these features says that they never appear by chance.
static void addForests()
{
	CvMap& map = GC.getMap();
	CvRandom& random = GC.getGame().getMapRand();
	const FeatureTypes forest = type<FeatureTypes>("FEATURE_FOREST"), jungle = type<FeatureTypes>("FEATURE_JUNGLE");
	const TerrainTypes grass = type<TerrainTypes>("TERRAIN_GRASS"), tundra = type<TerrainTypes>("TERRAIN_TUNDRA");
	const int size = 4, columns = map.getGridWidth() / size + 1; // Some regions have many trees, others almost none.
	std::vector<int> percent;
	for (int i = 0; i < columns * (map.getGridHeight() / size + 1); i++)
		percent.push_back(random.get(75, "trees"));
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if ((int)random.get(100, "tree") >= percent[plot->getY() / size * columns + plot->getX() / size])
			continue;
		const bool equator = abs(plot->getY() - map.getGridHeight() / 2) < map.getGridHeight() / 5;
		if (equator && plot->getTerrainType() == grass && plot->canHaveFeature(jungle))
			plot->setFeatureType(jungle);
		else if (plot->canHaveFeature(forest))
			plot->setFeatureType(forest, plot->getTerrainType() == tundra ? 2 : random.get(2, "kind of forest"));
	}
}

void createMap(MapKind mapKind)
{
	CvMap& map = GC.getMap();
	CvRandom& random = GC.getGame().getMapRand();
	GC.getGame().setFinalInitialized(false);
	if (mapKind == ISLANDS)
		createIslands();
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (plot->isWater())
			continue;
		const int kind = random.get(20, "plot type");
		plot->setPlotType(kind == 0 ? PLOT_PEAK : kind < 5 ? PLOT_HILLS : PLOT_LAND, false, false);
		const char* terrains[] = {"TERRAIN_GRASS", "TERRAIN_GRASS", "TERRAIN_PLAINS", "TERRAIN_PLAINS", "TERRAIN_DESERT", "TERRAIN_TUNDRA"};
		plot->setTerrainType(type<TerrainTypes>(terrains[random.get(6, "terrain")]), false, false);
	}
	map.recalculateAreas();
	CvMapGenerator& generator = CvMapGenerator::GetInstance();
	generator.addRivers();
	generator.addLakes();
	generator.addFeatures();
	addForests();
	generator.addBonuses();
	generator.addGoodies();
	GC.getGame().setFinalInitialized(true);
}

// In other worlds, this place can be a mountain, a lake or a desert. Then the player starts at the nearest place for a city.
static CvPlot* startingPlot(int x, int y)
{
	CvPlot* best = GC.getMap().plot(x, y);
	if (!getenv("WORLD"))
		return best;
	int bestDistance = INT_MAX;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		const int distance = plotDistance(x, y, plot->getX(), plot->getY());
		if (distance < bestDistance && plot->area()->getNumTiles() > 9 && GET_PLAYER((PlayerTypes)0).canFound(plot->getX(), plot->getY()))
		{
			best = plot;
			bestDistance = distance;
		}
	}
	return best;
}

static std::vector<const char*> chooseCivilizations(int seed, int players)
{
	std::vector<const char*> playable, civilizations;
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++)
		if (GC.getCivilizationInfo((CivilizationTypes)i).isPlayable())
			playable.push_back(GC.getCivilizationInfo((CivilizationTypes)i).getType());
	for (int i = 0; i < players; i++)
		civilizations.push_back(playable[(seed * 4 + i) % playable.size()]);
	return civilizations;
}

static void startPlaying()
{
	GC.getGame().setAIAutoPlay(10000);
	GC.getGame().setInitialItems();
	GC.getGame().initScoreCalculation();
}

void startTotestraGame(const char* startEra, int seed, const char* mapFile)
{
	std::ifstream file(mapFile);
	int players = 0;
	TestEngine::GameRules rules;
	rules.worldSize = "WORLDSIZE_TOTESTRA"; // no size has more plots
	rules.speed = "GAMESPEED_ONLINE";
	rules.handicap = "HANDICAP_EMPEROR";
	rules.onlyAI = true;
	rules.options.push_back(GAMEOPTION_NO_TECH_TRADING);
	if (!(file >> rules.width >> rules.height >> rules.wrapsX >> rules.wrapsY >> players))
		throw std::runtime_error(std::string("no map in ") + mapFile);
	TestEngine::newGame(chooseCivilizations(seed, players), startEra, 0, seed, rules);
	GC.getGame().setFinalInitialized(false);
	CvMap& map = GC.getMap();
	struct Row { int kind, variety, riverSouth, riverSouthDirection, riverEast, riverEastDirection; std::string terrain, feature, bonus; };
	std::vector<Row> rows(map.numPlots());
	for (Row& r : rows)
		if (!(file >> r.kind >> r.terrain >> r.feature >> r.variety >> r.bonus >> r.riverSouth >> r.riverSouthDirection >> r.riverEast >> r.riverEastDirection))
			throw std::runtime_error(std::string("the map ends too early: ") + mapFile);
	for (size_t i = 0; i < rows.size(); i++)
	{
		map.plotByIndex(i)->setPlotType((PlotTypes)rows[i].kind, false, false);
		map.plotByIndex(i)->setTerrainType(type<TerrainTypes>(rows[i].terrain.c_str()), false, false);
	}
	map.recalculateAreas();
	for (size_t i = 0; i < rows.size(); i++)
	{
		const Row& r = rows[i];
		CvPlot* plot = map.plotByIndex(i);
		if (r.riverSouth)
			plot->setNOfRiver(true, (CardinalDirectionTypes)r.riverSouthDirection);
		if (r.riverEast)
			plot->setWOfRiver(true, (CardinalDirectionTypes)r.riverEastDirection);
		if (r.feature != "-")
			plot->setFeatureType(type<FeatureTypes>(r.feature.c_str()), r.variety);
		if (r.bonus != "-")
			plot->setBonusType(type<BonusTypes>(r.bonus.c_str()));
	}
	CvMapGenerator::GetInstance().addGoodies();
	GC.getGame().setFinalInitialized(true);
	for (int i = 0; i < players; i++)
	{
		int x, y;
		if (!(file >> x >> y))
			throw std::runtime_error(std::string("a start is missing in ") + mapFile);
		GET_PLAYER((PlayerTypes)i).setStartingPlot(map.plot(x, y), true);
	}
	startPlaying();
}

void startCrowdedGame(const char* startEra, int seed, int players, MapKind mapKind, const TestEngine::GameRules& rules)
{
	if (getenv("WORLD")) // other civilizations on another map, for every test
		seed += atoi(getenv("WORLD"));
	const std::vector<const char*> civilizations = chooseCivilizations(seed, players);

	int columns = 1; // Everyone starts in the middle of a square of 14 x 14 plots.
	while (columns * columns < players)
		columns++;
	TestEngine::newGame(civilizations, startEra, 14 * columns, seed, rules);
	createMap(mapKind);
	for (int i = 0; i < players; i++)
		GET_PLAYER((PlayerTypes)(i * rules.playerDistance)).setStartingPlot(startingPlot(6 + i % columns * 14, 6 + i / columns * 14), true);
	startPlaying();
}

void startGame(const char* startEra, int seed, MapKind mapKind, const TestEngine::GameRules& rules)
{
	startCrowdedGame(startEra, seed, 4, mapKind, rules);
}

void preventBankruptcy(int gold)
{
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive())
			GET_PLAYER((PlayerTypes)i).setGold(std::max(GET_PLAYER((PlayerTypes)i).getGold(), gold));
}

void preventCrises()
{
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
		GET_PLAYER((PlayerTypes)i).resetInstabilityProgress();
}

void allowForeignTrade()
{
	const CivicTypes guilds = type<CivicTypes>("CIVIC_GUILDS");
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		if (player.isAlive() && player.isNoForeignTrade())
			player.setCivics((CivicOptionTypes)GC.getCivicInfo(guilds).getCivicOptionType(), guilds);
		player.setRevolutionTimer(100); // so that the AI keeps it
	}
}

void playTurns(int turns)
{
	CvGame& game = GC.getGame();
	const int end = game.getGameTurn() + turns;
	for (int updates = 0; game.getGameTurn() < end && updates < turns * 200 && game.getGameState() == GAMESTATE_ON; updates++)
	{
		const int before = game.getGameTurn();
		game.update();
		if (game.getGameTurn() != before && getenv("SHOW_TURNS"))
		{
			printf("turn %d:", game.getGameTurn());
			for (int i = 0; i < MAX_CIV_PLAYERS; i++)
			{
				CvPlayer& p = GET_PLAYER((PlayerTypes)i);
				int techs = 0;
				for (int t = 0; t < GC.getNumTechInfos(); t++) techs += GET_TEAM(p.getTeam()).isHasTech((TechTypes)t);
				if (p.isEverAlive()) printf(" [%.6s c%d u%d t%d g%d w%d]", GC.getCivilizationInfo(p.getCivilizationType()).getType() + 13, p.getNumCities(), p.getNumUnits(), techs, p.getGold(), GET_TEAM(p.getTeam()).getAtWarCount(true));
			}
			printf("\n");
		}
	}
	if (game.getGameState() == GAMESTATE_ON || !getenv("WORLD")) // Somebody may win in other worlds.
		CHECK_EQUAL(end, game.getGameTurn());
}

// The game remembers how often it was loaded, which is the only wanted difference.
struct LoadCounter : CvGame
{
	void forget() { clearReplayMessageMap(); m_iNumSessions = 0; }
};

// Deals and orders are saved with the unused bytes at the end of their data, which have random values.
template <class T> static void clearUnusedBytes(CLLNode<T>* node, bool T::* last)
{
	const CLinkList<T> list;
	for (; node; node = list.next(node))
	{
		char* const begin = (char*)&node->m_data;
		char* const unused = (char*)&(node->m_data.*last) + sizeof(bool);
		memset(unused, 0, begin + sizeof(T) - unused);
	}
}

static void clearUnusedBytes()
{
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
	{
		clearUnusedBytes(deal->headFirstTradesNode(), &TradeData::m_bHidden);
		clearUnusedBytes(deal->headSecondTradesNode(), &TradeData::m_bHidden);
	}
	for (int i = 0; i < MAX_PLAYERS; i++)
		for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
			clearUnusedBytes(city->headOrderQueueNode(), &OrderData::bSave);
}

void saveGame(SavedGame& saved)
{
	clearUnusedBytes();
	static_cast<LoadCounter&>(static_cast<CvGame&>(GC.getGame())).forget();
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GC.getInitCore().getSlotClaim((PlayerTypes)i) == SLOTCLAIM_ASSIGNED)
			GC.getInitCore().setSlotClaim((PlayerTypes)i, SLOTCLAIM_RESERVED);
	GC.getInitCore().write(&saved.setup);
	CvEventReporter::getInstance().writeStatistics(&saved.statistics);
	GC.getGame().write(&saved.game);
	GC.getMap().write(&saved.map);
	for (int i = 0; i < MAX_TEAMS; i++)
		GET_TEAM((TeamTypes)i).write(&saved.teams[i]);
	for (int i = 0; i < MAX_PLAYERS; i++)
		GET_PLAYER((PlayerTypes)i).write(&saved.players[i]);
}

template <class T> static void load(T& object, MemoryStream& stream)
{
	stream.Rewind();
	object.read(&stream);
	CHECK(stream.AtEnd());
}

void loadGame(SavedGame& saved)
{
	TestEngine::userInterface().unit = NULL; // Nothing is selected after loading.
	TestEngine::userInterface().city = NULL;
	load(GC.getInitCore(), saved.setup);
	load(GC.getGame(), saved.game);
	load(GC.getMap(), saved.map);
	for (int i = 0; i < MAX_TEAMS; i++)
		load(GET_TEAM((TeamTypes)i), saved.teams[i]);
	for (int i = 0; i < MAX_PLAYERS; i++)
		load(GET_PLAYER((PlayerTypes)i), saved.players[i]);
	saved.statistics.Rewind(); // the last part, because it depends on the players
	CvEventReporter::getInstance().readStatistics(&saved.statistics);
	CHECK(saved.statistics.AtEnd());
}

std::vector<std::string> findDifferences(const SavedGame& expected, const SavedGame& actual)
{
	std::vector<std::string> result;
	const auto compare = [&](const MemoryStream& a, const MemoryStream& b, const std::string& what)
	{
		for (const std::string& difference : a.compare(b))
			result.push_back(what + ": " + difference);
	};
	compare(expected.setup, actual.setup, "setup");
	compare(expected.statistics, actual.statistics, "statistics");
	compare(expected.game, actual.game, "game");
	compare(expected.map, actual.map, "map");
	for (int i = 0; i < MAX_TEAMS; i++)
		compare(expected.teams[i], actual.teams[i], "team " + std::to_string(i));
	for (int i = 0; i < MAX_PLAYERS; i++)
		compare(expected.players[i], actual.players[i], "player " + std::to_string(i));
	return result;
}

void checkEqual(const SavedGame& expected, const SavedGame& actual, const std::string& when)
{
	for (const std::string& difference : findDifferences(expected, actual))
		failTest(__FILE__, __LINE__, when + ", " + difference);
}

// Players remember the sum of what their buildings, technologies, civics and traits give. It has to stay right, whatever comes and goes.
struct Sources
{
	int (CvBuildingInfo::*building)() const;
	int (CvTechInfo::*tech)() const;
	int (CvCivicInfo::*civic)() const;
	int (CvTraitInfo::*trait)() const;
};

static int sumOf(const CvPlayer& p, const std::vector<int>& buildings, const Sources& sources)
{
	int sum = 0;
	if (sources.building)
		for (int j = 0; j < GC.getNumBuildingInfos(); j++)
			sum += buildings[j] ? buildings[j] * (GC.getBuildingInfo((BuildingTypes)j).*sources.building)() : 0;
	if (sources.tech)
		for (int j = 0; j < GC.getNumTechInfos(); j++)
			sum += GET_TEAM(p.getTeam()).isHasTech((TechTypes)j) ? (GC.getTechInfo((TechTypes)j).*sources.tech)() : 0;
	if (sources.civic)
		for (int j = 0; j < GC.getNumCivicOptionInfos(); j++)
			sum += p.getCivics((CivicOptionTypes)j) != NO_CIVIC ? (GC.getCivicInfo(p.getCivics((CivicOptionTypes)j)).*sources.civic)() : 0;
	if (sources.trait)
		for (int j = 0; j < GC.getNumTraitInfos(); j++)
			sum += p.hasTrait((TraitTypes)j) ? (GC.getTraitInfo((TraitTypes)j).*sources.trait)() : 0;
	return sum;
}

static void checkSums(const CvPlayer& p, const std::string& when)
{
	std::vector<int> buildings(GC.getNumBuildingInfos());
	int loop;
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).getTeam() == p.getTeam()) // Some wonders also help the partners in the team.
			for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
				for (int j = 0; j < GC.getNumBuildingInfos(); j++)
					if (i == p.getID() || GC.getBuildingInfo((BuildingTypes)j).isTeamShare())
						buildings[j] += city->getNumActiveBuilding((BuildingTypes)j);
	typedef CvBuildingInfo B;
	typedef CvTechInfo T;
	typedef CvCivicInfo C;
	typedef CvTraitInfo R;
	const int general = GC.getDefineINT("COMBAT_EXPERIENCE_IN_BORDERS_PERCENT");
	const auto perEra = [&](int (CvCivicInfo::*bonus)() const)
	{
		int sum = 0;
		for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
			if (p.getCivics((CivicOptionTypes)i) != NO_CIVIC)
				sum += (GC.getCivicInfo(p.getCivics((CivicOptionTypes)i)).*bonus)();
		return sum * std::max(0, (int)p.getCurrentEra());
	};
	// unique: what a unique power can add
	const struct { const char* what; int stored; int start; Sources sources; int unique; } sums[] = {
		{"trade routes", p.getTradeRoutes(), GC.getDefineINT("INITIAL_TRADE_ROUTES"), {&B::getGlobalTradeRoutes, &T::getTradeRoutes, &C::getTradeRoutes, NULL}, 0},
		{"trade routes at the coast", p.getCoastalTradeRoutes(), 0, {&B::getCoastalTradeRoutes, NULL, NULL, NULL}, 0},
		{"anarchy", p.getAnarchyModifier(), 0, {&B::getAnarchyModifier, NULL, NULL, NULL}, 100},
		{"golden ages", p.getGoldenAgeModifier(), 0, {&B::getGoldenAgeModifier, NULL, NULL, NULL}, 100},
		{"hurrying", p.getHurryModifier(), 0, {&B::getGlobalHurryModifier, NULL, NULL, NULL}, 0},
		{"experience", p.getFreeExperience(), 0, {&B::getGlobalFreeExperience, NULL, &C::getFreeExperience, NULL}, 0},
		{"experience with a state religion", p.getStateReligionFreeExperience(), 0, {&B::getStateReligionFreeExperience, NULL, &C::getStateReligionFreeExperience, NULL}, 0},
		{"looting", p.getLootingModifier(), 0, {&B::getLootingModifier, NULL, NULL, NULL}, 0},
		{"war weariness", p.getWarWearinessModifier(), 0, {&B::getGlobalWarWearinessModifier, NULL, &C::getWarWearinessModifier, NULL}, 0},
		{"great people", p.getGreatPeopleRateModifier(), p.getUniquePowerGreatPeopleModifier(), {&B::getGlobalGreatPeopleRateModifier, NULL, &C::getGreatPeopleRateModifier, &R::getGreatPeopleRateModifier}, 0},
		{"great generals", p.getGreatGeneralRateModifier(), 0, {&B::getGreatGeneralRateModifier, NULL, &C::getGreatGeneralRateModifier, &R::getGreatGeneralRateModifier}, 0},
		{"great generals at home", p.getDomesticGreatGeneralRateModifier(), general, {&B::getDomesticGreatGeneralRateModifier, NULL, &C::getDomesticGreatGeneralRateModifier, &R::getDomesticGreatGeneralRateModifier}, 100},
		{"workers", p.getWorkerSpeedModifier(), 0, {&B::getWorkerSpeedModifier, &T::getWorkerSpeedModifier, &C::getWorkerSpeedModifier, NULL}, 0},
		{"chopping", p.getFeatureProductionModifier(), 0, {NULL, &T::getFeatureProductionModifier, NULL, NULL}, 0},
		{"distance maintenance", p.getDistanceMaintenanceModifier(), 0, {NULL, NULL, &C::getDistanceMaintenanceModifier, &R::getDistanceMaintenanceModifier}, -25},
		{"maintenance for the number of cities", p.getNumCitiesMaintenanceModifier(), 0, {NULL, NULL, &C::getNumCitiesMaintenanceModifier, NULL}, 0},
		{"corporation maintenance", p.getCorporationMaintenanceModifier(), 0, {NULL, NULL, &C::getCorporationMaintenanceModifier, NULL}, -50},
		{"colony maintenance", p.getColonyMaintenanceModifier(), 0, {NULL, NULL, &C::getColonyMaintenanceModifier, NULL}, 0},
		{"defense of all cities", p.getCityDefenseModifier(), 0, {&B::getAllCityDefenseModifier, NULL, NULL, NULL}, 5},
		{"military production", p.getMilitaryProductionModifier(), perEra(&C::getMilitaryProductionPerEra), {NULL, NULL, &C::getMilitaryProductionModifier, NULL}, 25},
		{"upkeep", p.getUpkeepModifier(), 0, {NULL, NULL, NULL, &R::getUpkeepModifier}, -50},
		{"experience for levels", p.getLevelExperienceModifier(), 0, {NULL, NULL, NULL, &R::getLevelExperienceModifier}, 0},
	};
	for (const auto& sum : sums)
	{
		const int real = sum.start + sumOf(p, buildings, sum.sources);
		if (real != sum.stored && real + sum.unique != sum.stored)
			failTest(__FILE__, __LINE__, when + ", player " + std::to_string(p.getID()) + ", bonus for " + sum.what + ": " + std::to_string(sum.stored) + " instead of " + std::to_string(real));
	}
}

// Cities remember the sum of what their buildings give. Nothing else changes these bonuses.
static void checkBuildings(const CvCity& city, const std::string& when)
{
	typedef CvBuildingInfo B;
	typedef CvCity Y;
	const auto check = [&](const std::string& what, int counted, int stored)
	{
		if (counted != stored)
			failTest(__FILE__, __LINE__, when + ", city " + std::to_string(city.getID()) + " of player " + std::to_string(city.getOwner()) + ", bonus for " + what + ": "
				+ std::to_string(stored) + " instead of " + std::to_string(counted));
	};
	const auto sum = [&](const std::function<int(const CvBuildingInfo&)>& bonus)
	{
		int result = 0;
		for (int i = 0; i < GC.getNumBuildingInfos(); i++)
			if (const int active = city.getNumActiveBuilding((BuildingTypes)i))
				result += active * bonus(GC.getBuildingInfo((BuildingTypes)i));
		return result;
	};
	static const struct { const char* what; int (CvCity::*stored)() const; int (CvBuildingInfo::*bonus)() const; } simple[] = {
		{"protection against air raids", &Y::getAirModifier, &B::getAirModifier},
		{"production of buildings", &Y::getBuildingProductionModifier, &B::getBuildingProductionModifier},
		{"protection against spies", &Y::getEspionageDefenseModifier, &B::getEspionageDefenseModifier},
		{"trade routes", &Y::getExtraTradeRoutes, &B::getTradeRoutes},
		{"foreign trade routes", &Y::getForeignTradeRouteModifier, &B::getForeignTradeRouteModifier},
		{"trade routes overseas", &Y::getOverseaTradeRouteModifier, &B::getOverseaTradeRouteModifier},
		{"income from trade routes", &Y::getTradeRouteModifier, &B::getTradeRouteModifier},
		{"experience", &Y::getFreeExperience, &B::getFreeExperience},
		{"free specialists", &Y::getFreeSpecialist, &B::getFreeSpecialist},
		{"great people", &Y::getGreatPeopleRateModifier, &B::getGreatPeopleRateModifier},
		{"great people for world wonders", &Y::getGreatPeopleRatePerWorldWonder, &B::getGreatPeopleRateChangePerWorldWonder},
		{"healing", &Y::getHealRate, &B::getHealRateChange},
		{"anger about hurrying", &Y::getHurryAngerModifier, &B::getHurryAngerModifier},
		{"maintenance", &Y::getMaintenanceModifier, &B::getMaintenanceModifier},
		{"airlifts", &Y::getMaxAirlift, &B::getAirlift},
		{"stored food", &Y::getMaxFoodKeptPercent, &B::getFoodKept},
		{"military production", &Y::getMilitaryProductionModifier, &B::getMilitaryProductionModifier},
		{"production of nuclear weapons", &Y::getNuclearProductionModifier, &B::getNuclearProductionModifier},
		{"protection against nuclear weapons", &Y::getNukeModifier, &B::getNukeModifier},
		{"war weariness", &Y::getWarWearinessModifier, &B::getWarWearinessModifier},
	};
	for (const auto& entry : simple)
		check(entry.what, sum([&](const CvBuildingInfo& info) { return (info.*entry.bonus)(); }), (city.*entry.stored)());
	int defense = 0, bombardment = 0;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++) // Obsolete walls and castles still protect the city.
	{
		defense += city.getNumBuilding((BuildingTypes)i) * GC.getBuildingInfo((BuildingTypes)i).getDefenseModifier();
		bombardment += city.getNumBuilding((BuildingTypes)i) * GC.getBuildingInfo((BuildingTypes)i).getBombardDefenseModifier();
	}
	// Events can change the happiness and health of a building.
	const auto withEvents = [&](bool good, int (CvBuildingInfo::*bonus)() const, int (CvCity::*change)(BuildingClassTypes) const)
	{
		return sum([&](const CvBuildingInfo& info)
		{
			int result = 0;
			for (const int part : {(info.*bonus)(), (city.*change)((BuildingClassTypes)info.getBuildingClassType())})
				result += good ? std::max(0, part) : std::min(0, part);
			return result;
		});
	};
	check("happiness", withEvents(true, &B::getHappiness, &Y::getBuildingHappyChange), city.getBuildingGoodHappiness());
	check("unhappiness", withEvents(false, &B::getHappiness, &Y::getBuildingHappyChange), city.getBuildingBadHappiness());
	check("health", withEvents(true, &B::getHealth, &Y::getBuildingHealthChange), city.getBuildingGoodHealth());
	check("sickness", withEvents(false, &B::getHealth, &Y::getBuildingHealthChange), city.getBuildingBadHealth());
	check("defense", defense, city.getBuildingDefense(false));
	check("protection against bombardment", bombardment, city.getBuildingBombardDefense());
	check("government centers", sum([](const CvBuildingInfo& info) { return (int)info.isGovernmentCenter(); }), city.getGovernmentCenterCount());
	check("farms next to each other", sum([](const CvBuildingInfo& info) { return info.getFarmAdjacencyBonus(); }), city.getFarmAdjacencyBonus(YIELD_FOOD));
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
	{
		const std::string yield = GC.getYieldInfo((YieldTypes)i).getType();
		check(yield, sum([&](const CvBuildingInfo& info) { return info.getYieldModifier(i); }), city.getYieldRateModifier((YieldTypes)i));
		check(yield + " with power", sum([&](const CvBuildingInfo& info) { return info.getPowerYieldModifier(i); }), city.getPowerYieldRateModifier((YieldTypes)i));
		check(yield + " at rivers", sum([&](const CvBuildingInfo& info) { return info.getRiverPlotYieldChange(i); }), city.getRiverPlotYield((YieldTypes)i));
		check(yield + " at sea", sum([&](const CvBuildingInfo& info) { return info.getSeaPlotYieldChange(i); }), city.getSeaPlotYield((YieldTypes)i));
	}
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		check(GC.getCommerceInfo((CommerceTypes)i).getType(), sum([&](const CvBuildingInfo& info) { return info.getCommerceModifier(i); }), city.getCommerceRateModifier((CommerceTypes)i));
	for (int i = 0; i < NUM_DOMAIN_TYPES; i++)
	{
		const std::string domain = GC.getDomainInfo((DomainTypes)i).getType();
		check("experience of " + domain, sum([&](const CvBuildingInfo& info) { return info.getDomainFreeExperience(i); }), city.getDomainFreeExperience((DomainTypes)i));
		check("production of " + domain, sum([&](const CvBuildingInfo& info) { return info.getDomainProductionModifier(i); }), city.getDomainProductionModifier((DomainTypes)i));
	}
	for (int i = 0; i < GC.getNumUnitCombatInfos(); i++)
		check(std::string("experience of ") + GC.getUnitCombatInfo((UnitCombatTypes)i).getType(),
			sum([&](const CvBuildingInfo& info) { return info.getUnitCombatFreeExperience(i); }), city.getUnitCombatFreeExperience((UnitCombatTypes)i));
	for (int i = 0; i < GC.getNumImprovementInfos(); i++)
		check(std::string("specialists for ") + GC.getImprovementInfo((ImprovementTypes)i).getType(),
			sum([&](const CvBuildingInfo& info) { return info.getImprovementFreeSpecialist(i); }), city.getImprovementFreeSpecialists((ImprovementTypes)i));
	for (int i = 0; i < GC.getNumPromotionInfos(); i++)
		check(std::string("free ") + GC.getPromotionInfo((PromotionTypes)i).getType(),
			sum([&](const CvBuildingInfo& info) { return (int)(info.getFreePromotion() == i); }), city.getFreePromotionCount((PromotionTypes)i));
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		check(std::string("no ") + GC.getBonusInfo((BonusTypes)i).getType(),
			sum([&](const CvBuildingInfo& info) { return (int)(info.getNoBonus() == i); }), city.getNoBonusCount((BonusTypes)i));
}

// Teams count how many of their technologies give them an ability.
static void checkTechs(const CvTeam& team, const std::string& when)
{
	typedef CvTechInfo T;
	typedef CvTeam M;
	const auto check = [&](const std::string& what, int counted, int stored)
	{
		if (counted != stored)
			failTest(__FILE__, __LINE__, when + ", team " + std::to_string(team.getID()) + ", " + what + ": " + std::to_string(stored) + " instead of " + std::to_string(counted));
	};
	const auto sum = [&](const std::function<int(int)>& bonus)
	{
		int result = 0;
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			result += team.isHasTech((TechTypes)i) ? bonus(i) : 0;
		return result;
	};
	static const struct { const char* what; int (CvTeam::*stored)() const; bool (CvTechInfo::*ability)() const; } abilities[] = {
		{"sight across water", &M::getExtraWaterSeeFromCount, &T::isExtraWaterSeeFrom},
		{"trade of maps", &M::getMapTradingCount, &T::isMapTrading},
		{"trade of technologies", &M::getTechTradingCount, &T::isTechTrading},
		{"trade of gold", &M::getGoldTradingCount, &T::isGoldTrading},
		{"open borders", &M::getOpenBordersTradingCount, &T::isOpenBordersTrading},
		{"defensive pacts", &M::getDefensivePactTradingCount, &T::isDefensivePactTrading},
		{"alliances", &M::getPermanentAllianceTradingCount, &T::isPermanentAllianceTrading},
		{"vassals", &M::getVassalTradingCount, &T::isVassalStateTrading},
		{"bridges", &M::getBridgeBuildingCount, &T::isBridgeBuilding},
		{"work on water", &M::getWaterWorkCount, &T::isWaterWork},
		{"trade on rivers", &M::getRiverTradeCount, &T::isRiverTrade},
	};
	for (const auto& entry : abilities)
	{
		const int counted = sum([&](int tech) { return (int)(GC.getTechInfo((TechTypes)tech).*entry.ability)(); }), stored = (team.*entry.stored)();
		if (stored != counted + 1) // Some tests let teams trade without the technology.
			check(entry.what, counted, stored);
	}
	for (int i = 0; i < GC.getNumTerrainInfos(); i++)
		check(std::string("trade on ") + GC.getTerrainInfo((TerrainTypes)i).getType(),
			sum([&](int tech) { return (int)GC.getTechInfo((TechTypes)tech).isTerrainTrade(i); }), team.getTerrainTradeCount((TerrainTypes)i));
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
	{
		const CvBuildingInfo& info = GC.getBuildingInfo((BuildingTypes)i);
		const int special = info.getSpecialBuildingType();
		check(std::string("obsolete ") + info.getType(), sum([&](int tech)
		{
			return (info.getObsoleteTech() == tech) + (special != NO_SPECIALBUILDING && GC.getSpecialBuildingInfo((SpecialBuildingTypes)special).getObsoleteTech() == tech);
		}), team.getObsoleteBuildingCount((BuildingTypes)i));
	}
}

// Players remember what their civics give. Nothing else changes these bonuses.
static void checkCivics(const CvPlayer& p, const std::string& when)
{
	typedef CvPlayer P;
	typedef CvCivicInfo C;
	const auto check = [&](const std::string& what, int stored, const std::function<int(const CvCivicInfo&)>& bonus)
	{
		int counted = 0;
		for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
			counted += p.getCivics((CivicOptionTypes)i) != NO_CIVIC ? bonus(GC.getCivicInfo(p.getCivics((CivicOptionTypes)i))) : 0;
		if (counted != stored)
			failTest(__FILE__, __LINE__, when + ", player " + std::to_string(p.getID()) + ", civics, " + what + ": " + std::to_string(stored) + " instead of " + std::to_string(counted));
	};
	static const struct { const char* what; int (CvPlayer::*stored)() const; int (CvCivicInfo::*bonus)() const; } numbers[] = {
		{"capital trade", &P::getCapitalTradeModifier, &C::getCapitalTradeModifier},
		{"happiness", &P::getCivicHappiness, &C::getExtraHappiness},
		{"trade with colonies", &P::getColonyTradeModifier, &C::getColonyTradeModifier},
		{"free specialists on the continent of the capital", &P::getCoreFreeSpecialist, &C::getCoreFreeSpecialist},
		{"experience within borders", &P::getExpInBorderModifier, &C::getExpInBorderModifier},
		{"free workers", &P::getFreeWorkers, &C::getFreeWorkers},
		{"gold for military units", &P::getGoldPerMilitaryUnit, &C::getGoldPerMilitaryUnit},
		{"happiness for military units", &P::getHappyPerMilitaryUnit, &C::getHappyPerMilitaryUnit},
		{"happiness of the largest cities", &P::getLargestCityHappiness, &C::getLargestCityHappiness},
		{"pollution", &P::getPollutionModifier, &C::getPollutionModifier},
		{"unhappiness for the population", &P::getPopulationUnhappinessModifier, &C::getPopulationUnhappinessModifier},
		{"processes", &P::getProcessModifier, &C::getProcessModifier},
		{"production for happiness", &P::getProductionPerSurplusHappiness, &C::getProductionPerSurplusHappiness},
		{"research for culture", &P::getResearchPerCulture, &C::getResearchPerCulture},
		{"base threshold for specialists", &P::getSpecialistExtraYieldBaseThreshold, &C::getSpecialistExtraYieldBaseThreshold},
		{"threshold for specialists by era", &P::getSpecialistExtraYieldEraThreshold, &C::getSpecialistExtraYieldEraThreshold},
		{"buildings with a state religion", &P::getStateReligionBuildingProductionModifier, &C::getStateReligionBuildingProductionModifier},
		{"great people with a state religion", &P::getStateReligionGreatPeopleRateModifier, &C::getStateReligionGreatPeopleRateModifier},
		{"units with a state religion", &P::getStateReligionUnitProductionModifier, &C::getStateReligionUnitProductionModifier},
		{"upgrades", &P::getUnitUpgradeCostModifier, &C::getUnitUpgradeCostModifier},
	};
	for (const auto& entry : numbers)
		check(entry.what, (p.*entry.stored)(), [&](const CvCivicInfo& civic) { return (civic.*entry.bonus)(); });
	check("units that make people happy", p.getMilitaryHappinessLimit(),
		[&](const CvCivicInfo& civic) { return civic.getMilitaryHappinessLimit() + civic.getMilitaryHappinessPerEra() * std::max(0, (int)p.getCurrentEra()); });
	int religions = 0;
	for (int i = 0; i < GC.getNumCivicOptionInfos(); i++)
		religions += p.getCivics((CivicOptionTypes)i) != NO_CIVIC && GC.getCivicInfo(p.getCivics((CivicOptionTypes)i)).isStateReligion();
	if (p.getStateReligionCount() != religions + 1) // Some tests allow a state religion without the civic.
		check("state religion", p.getStateReligionCount(), [](const CvCivicInfo& civic) { return (int)civic.isStateReligion(); });
	check("supply of units abroad", p.getForeignUnitSupply() - 100, [](const CvCivicInfo& civic) { return civic.getForeignUnitSupply(); }); // in percent
	static const struct { const char* what; int (CvPlayer::*stored)() const; bool (CvCivicInfo::*rule)() const; } rules[] = {
		{"slaves", &P::getEnableSlavesCount, &C::enablesSlaves},
		{"melee units made with food", &P::getMeleeMilitaryFoodProductionCount, &C::isMeleeMilitaryFoodProduction},
		{"units made with food", &P::getMilitaryFoodProductionCount, &C::isMilitaryFoodProduction},
		{"no capital", &P::getNoCapitalCount, &C::isNoCapital},
		{"no corporations", &P::getNoCorporationsCount, &C::isNoCorporations},
		{"no revolts", &P::getNoCultureFlipCount, &C::isNoCultureFlip},
		{"no foreign corporations", &P::getNoForeignCorporationsCount, &C::isNoForeignCorporations},
		{"no foreign trade", &P::getNoForeignTradeCount, &C::isNoForeignTrade},
		{"no great people", &P::getNoGreatPeopleCount, &C::isNoGreatPeople},
		{"no drawbacks for military production", &P::getNoMilitaryProductionMaliCount, &C::isNoMilitaryProductionMali},
		{"no supply costs", &P::getNoUnitSupplyCount, &C::isNoUnitSupply},
	};
	for (const auto& entry : rules)
		check(entry.what, (p.*entry.stored)(), [&](const CvCivicInfo& civic) { return (int)(civic.*entry.rule)(); });
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
	{
		check("CapitalCommerceRateModifier " + std::to_string(i), p.getCapitalCommerceRateModifier((CommerceTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getCapitalCommerceModifier(i); });
		check("CapitalCommerceRateModifierPerHappinessSurplus " + std::to_string(i), p.getCapitalCommerceRateModifierPerHappinessSurplus((CommerceTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getCapitalCommerceModifierPerHappinessSurplus(i); });
		check("CommerceHappiness " + std::to_string(i), p.getCommerceHappiness((CommerceTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getExtraCommerceHappiness(i); });
	}
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
	{
		check("CapitalYieldRateModifier " + std::to_string(i), p.getCapitalYieldRateModifier((YieldTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getCapitalYieldModifier(i); });
		check("ExtraYield " + std::to_string(i), p.getExtraYield((YieldTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getExtraYield(i); });
		check("SpecialistThresholdExtraYield " + std::to_string(i), p.getSpecialistThresholdExtraYield((YieldTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getSpecialistThresholdExtraYield(i); });
	}
	for (int i = 0; i < NUM_DOMAIN_TYPES; i++)
	{
		check("DomainExperienceModifier " + std::to_string(i), p.getDomainExperienceModifier((DomainTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getDomainExperienceModifier(i); });
	}
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
	{
		check("ExtraSpecialists " + std::to_string(i), p.getExtraSpecialists((SpecialistTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getExtraSpecialists(i); });
		check("SpecialistValidCount " + std::to_string(i), p.getSpecialistValidCount((SpecialistTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.isSpecialistValid(i); });
	}
	for (int i = 0; i < GC.getNumFeatureInfos(); i++)
	{
		check("FeatureHappiness " + std::to_string(i), p.getFeatureHappiness((FeatureTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getFeatureHappinessChanges(i); });
	}
	for (int i = 0; i < GC.getNumImprovementInfos(); i++)
	{
		check("RadiusImprovementHappiness " + std::to_string(i), p.getRadiusImprovementHappiness((ImprovementTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.getRadiusImprovementHappinessChanges(i); });
	}
	for (int i = 0; i < GC.getNumSpecialBuildingInfos(); i++)
	{
		check("SpecialBuildingNotRequiredCount " + std::to_string(i), p.getSpecialBuildingNotRequiredCount((SpecialBuildingTypes)i), [&](const CvCivicInfo& civic) { return (int)civic.isSpecialBuildingNotRequired(i); });
	}
}

// Plots remember how many cities can use them, how many rivers surround them and which planes explore them.
static void checkPlots(const std::string& when)
{
	CvMap& map = GC.getMap();
	int loop;
	std::vector<std::map<int, int> > cities(map.numPlots());
	std::map<const CvPlot*, int> explorers;
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		const CvPlayer& p = GET_PLAYER((PlayerTypes)i);
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
			for (int j = 0; j < NUM_CITY_PLOTS; j++)
				if (const CvPlot* plot = plotCity(city->getX(), city->getY(), j))
					cities[map.plotNum(plot->getX(), plot->getY())][i]++;
		for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
			if (unit->getReconPlot())
				explorers[unit->getReconPlot()]++;
	}
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		const auto check = [&](const std::string& what, int counted, int stored)
		{
			if (counted != stored)
				failTest(__FILE__, __LINE__, when + ", plot " + std::to_string(i) + ", " + what + ": " + std::to_string(stored) + " instead of " + std::to_string(counted));
		};
		int all = 0, rivers = 0;
		for (int j = 0; j < MAX_PLAYERS; j++)
		{
			const int own = cities[i].count(j) ? cities[i][j] : 0;
			all += own;
			check("cities of player " + std::to_string(j), own, plot->getPlayerCityRadiusCount((PlayerTypes)j));
		}
		check("cities", all, plot->getCityRadiusCount());
		for (int j = 0; j < NUM_DIRECTION_TYPES; j++)
			rivers += plot->isRiverCrossing((DirectionTypes)j);
		check("rivers", rivers, plot->getRiverCrossingCount());
		check("explorers", explorers.count(plot) ? explorers[plot] : 0, plot->getReconCount());
		if (const CvCity* city = plot->getWorkingCity())
		{
			check("owner of the city that uses it", plot->getOwner(), city->getOwner());
			check("can the city use it", true, city->getCityPlotIndex(plot) >= 0);
		}
	}
}

// War, peace and pacts have two sides, and vassals fight the wars of their masters.
static void checkRelations(const std::string& when)
{
	for (int i = 0; i < MAX_TEAMS; i++)
	{
		const CvTeamAI& team = GET_TEAM((TeamTypes)i);
		if (!team.isAlive())
			continue;
		int masters = 0;
		for (int j = 0; j < MAX_TEAMS; j++)
		{
			const TeamTypes id = (TeamTypes)j;
			const CvTeamAI& other = GET_TEAM(id);
			if (i == j || !other.isAlive())
				continue;
			const auto check = [&](const std::string& what, bool good)
			{
				if (!good)
					failTest(__FILE__, __LINE__, when + ", teams " + std::to_string(i) + " and " + std::to_string(j) + " disagree: " + what);
			};
			check("war", team.isAtWar(id) == other.isAtWar(team.getID()));
			check("contact", team.isHasMet(id) == other.isHasMet(team.getID()));
			check("defensive pact", team.isDefensivePact(id) == other.isDefensivePact(team.getID()));
			check("treaty", team.isForcePeace(id) == other.isForcePeace(team.getID()));
			check("permanent war or peace", team.isPermanentWarPeace(id) == other.isPermanentWarPeace(team.getID()));
			check("war without a plan", !team.isAtWar(id) || team.AI_getWarPlan(id) != NO_WARPLAN);
			check("plan for an attack during the war", !team.isAtWar(id) || (team.AI_getWarPlan(id) != WARPLAN_PREPARING_LIMITED && team.AI_getWarPlan(id) != WARPLAN_PREPARING_TOTAL));
			if (!team.isVassal(id))
				continue;
			masters++;
			check("war with the master", !team.isAtWar(id));
			check("vassal of a vassal", !other.isAVassal());
			for (int k = 0; k < MAX_CIV_TEAMS; k++)
				if (k != i && k != j && GET_TEAM((TeamTypes)k).isAlive())
					check("wars of the vassal, against team " + std::to_string(k), team.isAtWar((TeamTypes)k) == other.isAtWar((TeamTypes)k));
		}
		if (masters > 1 || (masters > 0) != team.isAVassal())
			failTest(__FILE__, __LINE__, when + ", team " + std::to_string(i) + " has " + std::to_string(masters) + " masters");
	}
}

// Only promotions change these values of a unit.
static void checkPromotions(const CvUnit& unit, const std::string& when)
{
	typedef CvPromotionInfo I;
	typedef CvUnit U;
	std::vector<const I*> promotions;
	for (int i = 0; i < GC.getNumPromotionInfos(); i++)
		if (unit.isHasPromotion((PromotionTypes)i))
			promotions.push_back(&GC.getPromotionInfo((PromotionTypes)i));
	const auto check = [&](const std::string& what, int stored, const std::function<int(const I&)>& bonus, int start = 0)
	{
		int counted = start;
		for (const I* promotion : promotions)
			counted += bonus(*promotion);
		if (counted != stored)
			failTest(__FILE__, __LINE__, when + ", " + unit.getUnitInfo().getType() + " of player " + std::to_string(unit.getOwner()) + ", " + what + ": " + std::to_string(stored) + " instead of " + std::to_string(counted));
	};
	static const struct { const char* name; int (U::*stored)() const; int (I::*bonus)() const; } numbers[] =
	{
		{"ExtraVisibilityRange", &U::getExtraVisibilityRange, &I::getVisibilityChange},
		{"ExtraMoves", &U::getExtraMoves, &I::getMovesChange},
		{"ExtraMoveDiscount", &U::getExtraMoveDiscount, &I::getMoveDiscountChange},
		{"ExtraAirRange", &U::getExtraAirRange, &I::getAirRangeChange},
		{"ExtraIntercept", &U::getExtraIntercept, &I::getInterceptChange},
		{"ExtraEvasion", &U::getExtraEvasion, &I::getEvasionChange},
		{"ExtraFirstStrikes", &U::getExtraFirstStrikes, &I::getFirstStrikesChange},
		{"ExtraChanceFirstStrikes", &U::getExtraChanceFirstStrikes, &I::getChanceFirstStrikesChange},
		{"ExtraWithdrawal", &U::getExtraWithdrawal, &I::getWithdrawalChange},
		{"ExtraCollateralDamage", &U::getExtraCollateralDamage, &I::getCollateralDamageChange},
		{"ExtraBombardRate", &U::getExtraBombardRate, &I::getBombardRateChange},
		{"ExtraEnemyHeal", &U::getExtraEnemyHeal, &I::getEnemyHealChange},
		{"ExtraNeutralHeal", &U::getExtraNeutralHeal, &I::getNeutralHealChange},
		{"ExtraFriendlyHeal", &U::getExtraFriendlyHeal, &I::getFriendlyHealChange},
		{"SameTileHeal", &U::getSameTileHeal, &I::getSameTileHealChange},
		{"ExtraCombatPercent", &U::getExtraCombatPercent, &I::getCombatPercent},
		{"ExtraCombatPercentAgainstWoodenShips", &U::getExtraCombatPercentAgainstWoodenShips, &I::getCombatPercentAgainstWoodenShips},
		{"ExtraCityAttackPercent", &U::getExtraCityAttackPercent, &I::getCityAttackPercent},
		{"ExtraCityDefensePercent", &U::getExtraCityDefensePercent, &I::getCityDefensePercent},
		{"ExtraHillsAttackPercent", &U::getExtraHillsAttackPercent, &I::getHillsAttackPercent},
		{"ExtraHillsDefensePercent", &U::getExtraHillsDefensePercent, &I::getHillsDefensePercent},
		{"RevoltProtection", &U::getRevoltProtection, &I::getRevoltProtection},
		{"CollateralDamageProtection", &U::getCollateralDamageProtection, &I::getCollateralDamageProtection},
		{"PillageChange", &U::getPillageChange, &I::getPillageChange},
		{"UpgradeDiscount", &U::getUpgradeDiscount, &I::getUpgradeDiscount},
		{"ExperiencePercent", &U::getExperiencePercent, &I::getExperiencePercent},
		{"KamikazePercent", &U::getKamikazePercent, &I::getKamikazePercent},
		{"ExtraUpkeep", &U::getExtraUpkeep, &I::getExtraUpkeep},
	};
	for (const auto& number : numbers)
		check(number.name, (unit.*number.stored)(), std::mem_fn(number.bonus));
	static const struct { const char* name; int (U::*stored)() const; bool (I::*rule)() const; } rules[] =
	{
		{"Blitz", &U::getBlitzCount, &I::isBlitz},
		{"Amphib", &U::getAmphibCount, &I::isAmphib},
		{"River", &U::getRiverCount, &I::isRiver},
		{"EnemyRoute", &U::getEnemyRouteCount, &I::isEnemyRoute},
		{"AlwaysHeal", &U::getAlwaysHealCount, &I::isAlwaysHeal},
		{"HillsDoubleMove", &U::getHillsDoubleMoveCount, &I::isHillsDoubleMove},
		{"ImmuneToFirstStrikes", &U::getImmuneToFirstStrikesCount, &I::isImmuneToFirstStrikes},
		{"NoUpgrade", &U::getNoUpgradeCount, &I::isNoUpgrade},
	};
	for (const auto& rule : rules)
		check(rule.name, (unit.*rule.stored)(), std::mem_fn(rule.rule));
	check("cargo space", unit.cargoSpace(), std::mem_fn(&I::getCargoChange), unit.getUnitInfo().getCargoSpace());
	for (int i = 0; i < NUM_DOMAIN_TYPES; i++)
		check("ExtraDomainModifier " + std::to_string(i), unit.getExtraDomainModifier((DomainTypes)i), [&](const I& info) { return (int)info.getDomainModifierPercent(i); });
	for (int i = 0; i < GC.getNumTerrainInfos(); i++)
		check("TerrainDoubleMoveCount " + std::to_string(i), unit.getTerrainDoubleMoveCount((TerrainTypes)i), [&](const I& info) { return (int)info.getTerrainDoubleMove(i); });
	for (int i = 0; i < GC.getNumFeatureInfos(); i++)
		check("FeatureDoubleMoveCount " + std::to_string(i), unit.getFeatureDoubleMoveCount((FeatureTypes)i), [&](const I& info) { return (int)info.getFeatureDoubleMove(i); });
	for (int i = 0; i < GC.getNumTerrainInfos(); i++)
		check("ExtraTerrainAttackPercent " + std::to_string(i), unit.getExtraTerrainAttackPercent((TerrainTypes)i), [&](const I& info) { return (int)info.getTerrainAttackPercent(i); });
	for (int i = 0; i < GC.getNumTerrainInfos(); i++)
		check("ExtraTerrainDefensePercent " + std::to_string(i), unit.getExtraTerrainDefensePercent((TerrainTypes)i), [&](const I& info) { return (int)info.getTerrainDefensePercent(i); });
	for (int i = 0; i < GC.getNumFeatureInfos(); i++)
		check("ExtraFeatureAttackPercent " + std::to_string(i), unit.getExtraFeatureAttackPercent((FeatureTypes)i), [&](const I& info) { return (int)info.getFeatureAttackPercent(i); });
	for (int i = 0; i < GC.getNumFeatureInfos(); i++)
		check("ExtraFeatureDefensePercent " + std::to_string(i), unit.getExtraFeatureDefensePercent((FeatureTypes)i), [&](const I& info) { return (int)info.getFeatureDefensePercent(i); });
	for (int i = 0; i < GC.getNumUnitCombatInfos(); i++)
		check("ExtraUnitCombatModifier " + std::to_string(i), unit.getExtraUnitCombatModifier((UnitCombatTypes)i), [&](const I& info) { return (int)info.getUnitCombatModifierPercent(i); });
}

// What the buildings of a player change on a whole continent, and what else continents and seas remember
static void checkAreas(const std::string& when)
{
	typedef CvBuildingInfo B;
	CvMap& map = GC.getMap();
	int areaLoop, loop;
	std::map<const CvArea*, int> rivers, starts;
	for (int i = 0; i < map.numPlots(); i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		rivers[plot->area()] += plot->isNOfRiver() + plot->isWOfRiver();
	}
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).getStartingPlot())
			starts[GET_PLAYER((PlayerTypes)i).getStartingPlot()->area()]++;
	for (CvArea* area = map.firstArea(&areaLoop); area; area = map.nextArea(&areaLoop))
	{
		const std::string where = when + ", area " + std::to_string(area->getID());
		const auto check = [&](const std::string& what, int counted, int stored)
		{
			if (counted != stored)
				failTest(__FILE__, __LINE__, where + ", " + what + ": " + std::to_string(stored) + " instead of " + std::to_string(counted));
		};
		check("rivers", rivers[area], area->getNumRiverEdges());
		check("starting positions", starts[area], area->getNumStartingPlots());
		for (int i = 0; i < MAX_PLAYERS; i++)
		{
			const PlayerTypes id = (PlayerTypes)i;
			const CvPlayer& p = GET_PLAYER(id);
			if (!p.isEverAlive())
				continue;
			const std::string player = "player " + std::to_string(i) + ", ";
			std::vector<int> buildings(GC.getNumBuildingInfos());
			std::vector<int> orders(NUM_UNITAI_TYPES);
			for (int j = 0; j < MAX_PLAYERS; j++)
				if (GET_PLAYER((PlayerTypes)j).getTeam() == p.getTeam())
					for (CvCity* city = GET_PLAYER((PlayerTypes)j).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)j).nextCity(&loop))
					{
						if (city->area() != area)
							continue;
						for (int k = 0; k < GC.getNumBuildingInfos(); k++)
							if (i == j || GC.getBuildingInfo((BuildingTypes)k).isTeamShare())
								buildings[k] += city->getNumActiveBuilding((BuildingTypes)k);
						for (int k = 0; k < NUM_UNITAI_TYPES && i == j; k++)
							orders[k] += city->getNumTrainUnitAI((UnitAITypes)k);
					}
			const auto sum = [&](const std::function<int(const B&)>& bonus)
			{
				int result = 0;
				for (size_t j = 0; j < buildings.size(); j++)
					if (buildings[j])
						result += buildings[j] * bonus(GC.getBuildingInfo((BuildingTypes)j));
				return result;
			};
			for (int j = 0; j < NUM_UNITAI_TYPES; j++)
				check(player + "units in training with task " + std::to_string(j), orders[j], area->getNumTrainAIUnits(id, (UnitAITypes)j));
			check(player + "free specialists", sum(std::mem_fn(&B::getAreaFreeSpecialist)), area->getFreeSpecialist(id));
			check(player + "health", sum([](const B& info) { return std::max(0, info.getAreaHealth()); }), area->getBuildingGoodHealth(id));
			check(player + "sickness", sum([](const B& info) { return std::min(0, info.getAreaHealth()); }), area->getBuildingBadHealth(id));
			check(player + "happiness", sum(std::mem_fn(&B::getAreaHappiness)), area->getBuildingHappiness(id));
			check(player + "distance maintenance", sum(std::mem_fn(&B::getAreaDistanceMaintenanceModifier)), area->getDistanceMaintenanceModifier(id));
			check(player + "corporation maintenance", sum(std::mem_fn(&B::getAreaCorporationMaintenanceModifier)), area->getCorporationMaintenanceModifier(id));
			for (int j = 0; j < NUM_YIELD_TYPES; j++)
			{
				check(player + "yield modifier " + std::to_string(j), sum([&](const B& info) { return info.getAreaYieldModifier(j); }), area->getYieldRateModifier(id, (YieldTypes)j));
				check(player + "trade modifier " + std::to_string(j), sum([&](const B& info) { return info.getAreaTradeYieldModifier(j); }), area->getTradeYieldModifier(id, (YieldTypes)j));
			}
			if (sum(std::mem_fn(&B::isAreaCleanPower)) > 0)
				check(player + "clean power", true, area->isCleanPower(p.getTeam()));
			for (int j = 0; j < GC.getNumBuildingInfos(); j++)
			{
				const int kind = GC.getBuildingInfo((BuildingTypes)j).getBuildingClassType();
				if (GC.getCivilizationInfo(p.getCivilizationType()).getCivilizationBuildings(kind) == j)
					check(player + "free building " + std::to_string(j), sum([&](const B& info) { return info.getAreaFreeBuildingClass() == kind; }), area->getFreeBuildingCount(id, (BuildingTypes)j));
			}
		}
	}
}

// Every plot knows the trade network that it belongs to, and every network knows its plots.
static void checkTradeNetworks(const std::string& when)
{
	const CvMap& map = GC.getMap();
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		const CvPlayer& p = GET_PLAYER((PlayerTypes)i);
		if (!p.isAlive())
			continue;
		std::map<CvPlotGroup*, int> plots;
		for (int j = 0; j < map.numPlots(); j++)
			if (CvPlotGroup* group = map.plotByIndex(j)->getPlotGroup((PlayerTypes)i))
				plots[group]++;
		int loop;
		for (CvPlotGroup* group = p.firstPlotGroup(&loop); group; group = p.nextPlotGroup(&loop))
			if (plots[group] != group->getLengthPlots())
				failTest(__FILE__, __LINE__, when + ", player " + std::to_string(i) + ": " + std::to_string(plots[group]) + " plots belong to a trade network that knows " + std::to_string(group->getLengthPlots()));
	}
}

// The civics decide about the ideology, as soon as its technology is known. Bonuses depend on how many players share one.
static void checkIdeologies(const std::string& when)
{
	int players[NUM_IDEOLOGY_TYPES] = {};
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		const CvPlayer& p = GET_PLAYER((PlayerTypes)i);
		if (!p.isAlive())
			continue;
		players[p.getIdeology()]++;
		int best = IDEOLOGY_AUTHORITARIANISM;
		for (int j = 0; j < NUM_IDEOLOGY_TYPES && !p.isBarbarian(); j++)
			if (GET_TEAM(p.getTeam()).isHasTech((TechTypes)GC.getIdeologyInfo((IdeologyTypes)j).getTechPrereq()) && p.getIdeologyInfluence((IdeologyTypes)j) > p.getIdeologyInfluence((IdeologyTypes)best))
				best = j;
		if (best != p.getIdeology())
			failTest(__FILE__, __LINE__, when + ", player " + std::to_string(i) + ": " + GC.getIdeologyInfo(p.getIdeology()).getType() + " instead of " + GC.getIdeologyInfo((IdeologyTypes)best).getType());
	}
	for (int j = 0; j < NUM_IDEOLOGY_TYPES; j++)
		if (players[j] != GC.getGame().getIdeologyCount((IdeologyTypes)j))
			failTest(__FILE__, __LINE__, when + ", players with " + GC.getIdeologyInfo((IdeologyTypes)j).getType() + ": " + std::to_string(GC.getGame().getIdeologyCount((IdeologyTypes)j)) + " instead of " + std::to_string(players[j]));
}

void checkTotals(const std::string& when)
{
	checkTradeNetworks(when);
	checkIdeologies(when);
	CvMap& map = GC.getMap();
	checkPlots(when);
	checkAreas(when);
	checkRelations(when);
	for (int i = 0; i < MAX_TEAMS; i++)
		if (GET_TEAM((TeamTypes)i).isAlive())
			checkTechs(GET_TEAM((TeamTypes)i), when);
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		CvPlayerAI& p = GET_PLAYER((PlayerTypes)i);
		const CvTeam& team = GET_TEAM(p.getTeam());
		if (!p.isEverAlive())
			continue;
		checkSums(p, when);
		checkCivics(p, when);
		const auto check = [&](const std::string& what, int counted, int stored)
		{
			if (counted != stored)
				failTest(__FILE__, __LINE__, when + ", player " + std::to_string(i) + ", " + what + ": " + std::to_string(stored) + " instead of " + std::to_string(counted));
		};

		int loop, population = 0, power = 0, assets = 0, military = 0, nukes = 0, outside = 0, land = 0;
		std::vector<int> unitClasses(GC.getNumUnitClassInfos()), buildingClasses(GC.getNumBuildingClassInfos()), unitAIs(NUM_UNITAI_TYPES);
		std::vector<int> religions(GC.getNumReligionInfos()), corporations(GC.getNumCorporationInfos());
		std::map<const CvArea*, int> areaCities, areaPopulation, areaUnits, areaPower;
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
		{
			checkBuildings(*city, when);
			population += city->getPopulation();
			areaCities[city->area()]++;
			areaPopulation[city->area()] += city->getPopulation();
			areaPower[city->area()] += getPopulationPower(city->getPopulation());
			for (int j = 0; j < GC.getNumBuildingInfos(); j++)
			{
				const CvBuildingInfo& info = GC.getBuildingInfo((BuildingTypes)j);
				buildingClasses[info.getBuildingClassType()] += city->getNumBuilding((BuildingTypes)j);
				const int active = city->getNumActiveBuilding((BuildingTypes)j);
				power += active * info.getPowerValue();
				areaPower[city->area()] += active * info.getPowerValue();
				assets += active * info.getAssetValue();
			}
			for (size_t j = 0; j < religions.size(); j++)
				religions[j] += city->isHasReligion((ReligionTypes)j);
			for (size_t j = 0; j < corporations.size(); j++)
				corporations[j] += city->isHasCorporation((CorporationTypes)j);
			// Not while the citizens wait for new work, for example because the market of the merchants was destroyed.
			for (int j = 0; j < NUM_YIELD_TYPES && !city->AI_isAssignWorkDirty(); j++)
			{
				int extra = city->getExtraSpecialistThresholdYield((YieldTypes)j);
				for (int k = 0; k < GC.getNumSpecialistInfos(); k++)
					extra += city->getExtraSpecialistYield((YieldTypes)j, (SpecialistTypes)k);
				check(std::string(GC.getYieldInfo((YieldTypes)j).getType()) + " of specialists in city " + std::to_string(city->getID()), extra, city->getExtraSpecialistYield((YieldTypes)j));
			}
		}
		for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
		{
			checkPromotions(*unit, when);
			const CvUnitInfo& info = unit->getUnitInfo();
			unitClasses[info.getUnitClassType()]++;
			unitAIs[unit->AI_getUnitAIType()]++;
			military += info.isMilitarySupport();
			nukes += info.getNukeRange() != -1;
			assets += info.getAssetValue();
			power += info.isHiddenNationality() ? 0 : info.getPowerValue();
			const CvPlot* plot = unit->plot();
			areaUnits[plot->area()]++;
			areaPower[plot->area()] += info.getPowerValue();
			if (plot->getTeam() != unit->getTeam() && (plot->getTeam() == NO_TEAM || !GET_TEAM(plot->getTeam()).isVassal(unit->getTeam())) && !unit->isNoUpkeep())
				outside++;
		}
		for (int j = 0; j < map.numPlots(); j++)
			if (map.plotByIndex(j)->getOwner() == i)
				land += !map.plotByIndex(j)->isWater();
		for (int j = 0; j < GC.getNumTechInfos(); j++)
		{
			const CvTechInfo& info = GC.getTechInfo((TechTypes)j);
			const int count = info.isRepeat() ? team.getTechCount((TechTypes)j) : team.isHasTech((TechTypes)j);
			power += count * info.getPowerValue();
			assets += count * info.getAssetValue();
		}
		power += getPopulationPower(population);
		assets += getPopulationAsset(population) + getLandPlotsAsset(p.getTotalLandScored());

		check("population", population, p.getTotalPopulation());
		check("land", land, p.getTotalLand());
		check("power", p.isHuman() ? power * 6 / 5 : power, p.getPower()); // a human's power counts more, so that the AI takes it seriously
		check("assets", assets, p.getAssets());
		check("military units", military, p.getNumMilitaryUnits());
		check("nukes", nukes, p.getNumNukeUnits());
		check("units outside", outside, p.getNumOutsideUnits());
		for (size_t j = 0; j < unitClasses.size(); j++)
			check(GC.getUnitClassInfo((UnitClassTypes)j).getType(), unitClasses[j], p.getUnitClassCount((UnitClassTypes)j));
		for (size_t j = 0; j < buildingClasses.size(); j++)
			check(GC.getBuildingClassInfo((BuildingClassTypes)j).getType(), buildingClasses[j], p.getBuildingClassCount((BuildingClassTypes)j));
		for (size_t j = 0; j < religions.size(); j++)
			check(GC.getReligionInfo((ReligionTypes)j).getType(), religions[j], p.getHasReligionCount((ReligionTypes)j));
		for (size_t j = 0; j < corporations.size(); j++)
			check(GC.getCorporationInfo((CorporationTypes)j).getType(), p.isActiveCorporation((CorporationTypes)j) ? corporations[j] : 0, p.getHasCorporationCount((CorporationTypes)j));
		for (size_t j = 0; j < unitAIs.size(); j++)
			check("units with task " + std::to_string(j), unitAIs[j], p.AI_totalUnitAIs((UnitAITypes)j) - p.AI_getNumTrainAIUnits((UnitAITypes)j));
		for (const CvArea* area = map.firstArea(&loop); area; area = map.nextArea(&loop))
		{
			const std::string where = " in area " + std::to_string(area->getID());
			check("cities" + where, areaCities[area], area->getCitiesPerPlayer((PlayerTypes)i));
			check("population" + where, areaPopulation[area], area->getPopulationPerPlayer((PlayerTypes)i));
			check("units" + where, areaUnits[area], area->getUnitsPerPlayer((PlayerTypes)i));
			check("power" + where, areaPower[area], area->getPower((PlayerTypes)i));
		}
	}
}

void calculateCityRanks()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		int loop;
		for (CvCity* c = GET_PLAYER((PlayerTypes)i).firstCity(&loop); c; c = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
		{
			c->findPopulationRank();
			for (int j = 0; j < NUM_YIELD_TYPES; j++)
			{
				c->findBaseYieldRateRank((YieldTypes)j);
				c->findYieldRateRank((YieldTypes)j);
			}
			for (int j = 0; j < NUM_COMMERCE_TYPES; j++)
				c->findCommerceRateRank((CommerceTypes)j);
		}
	}
}

static void explainCity(CvCity& city)
{
	CvGameTextMgr& t = GAMETEXT;
	CvWStringBuffer text;
	t.setGoodHealthHelp(text, city);
	t.setBadHealthHelp(text, city);
	t.setHappyHelp(text, city);
	t.setAngerHelp(text, city);
	t.setProductionHelp(text, city);
	t.parseGreatPeopleHelp(text, city);
	t.parseFreeSpecialistHelp(text, city);
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
		t.setYieldHelp(text, city, (YieldTypes)i);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		t.setCommerceHelp(text, city, (CommerceTypes)i);
	for (int i = 0; i < city.getTradeRoutes(); i++)
		t.setTradeRouteHelp(text, i, &city);
	for (int i = 0; i < GC.getNumReligionInfos(); i++)
		t.setReligionHelpCity(text, (ReligionTypes)i, &city, true, true);
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
		t.setCorporationHelpCity(text, (CorporationTypes)i, &city, true, true);
}

static void explainEspionage(PlayerTypes target)
{
	CvWStringBuffer text;
	const CvPlayer& us = GET_PLAYER(GC.getGame().getActivePlayer());
	int loop;
	for (CvCity* city = GET_PLAYER(target).firstCity(&loop); city; city = GET_PLAYER(target).nextCity(&loop))
		for (int i = 0; i < GC.getNumEspionageMissionInfos(); i++)
		{
			const EspionageMissionTypes mission = (EspionageMissionTypes)i;
			const CvEspionageMissionInfo& info = GC.getEspionageMissionInfo(mission);
			const int choices = info.getBuyTechCostFactor() > 0 ? GC.getNumTechInfos() : info.getSwitchCivicCostFactor() > 0 ? GC.getNumCivicInfos()
				: info.getSwitchReligionCostFactor() > 0 ? GC.getNumReligionInfos() : info.getDestroyBuildingCostFactor() > 0 ? GC.getNumBuildingInfos()
				: info.getDestroyUnitCostFactor() > 0 || info.getBuyUnitCostFactor() > 0 ? GC.getNumSpecialistInfos() : info.getDestroyProjectCostFactor() > 0 ? GC.getNumProjectInfos() : 1;
			for (int choice = 0; choice < choices; choice++)
				if (us.canDoEspionageMission(mission, target, city->plot(), choice, NULL))
					GAMETEXT.setEspionageCostHelp(text, mission, target, city->plot(), choice, NULL);
		}
}

void showExplanations()
{
	CvWStringBuffer text;
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		CvPlayer& p = GET_PLAYER((PlayerTypes)i);
		if (!p.isAlive())
			continue;
		int loop;
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
			explainCity(*city);
		if (p.getTeam() != GC.getGame().getActiveTeam())
			explainEspionage(p.getID());
		GAMETEXT.buildFinanceInflationString(text, p.getID());
		GAMETEXT.buildFinanceUnitCostString(text, p.getID());
		GAMETEXT.buildFinanceAwaySupplyString(text, p.getID());
		GAMETEXT.buildFinanceCityMaintString(text, p.getID());
		GAMETEXT.buildFinanceCivicUpkeepString(text, p.getID());
		GAMETEXT.buildFinanceForeignIncomeString(text, p.getID());
	}
}

void connectEverybody()
{
	for (int i = 0; i < MAX_CIV_TEAMS; i++)
		for (int j = 0; j < i; j++)
		{
			if (!GET_TEAM((TeamTypes)i).isAlive() || !GET_TEAM((TeamTypes)j).isAlive())
				continue;
			GET_TEAM((TeamTypes)i).meet((TeamTypes)j, false);
			if (GET_TEAM((TeamTypes)i).isAtWar((TeamTypes)j))
				GET_TEAM((TeamTypes)i).makePeace((TeamTypes)j);
		}
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isWater() && !plot->isPeak())
			plot->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
		for (int j = 0; j < MAX_CIV_TEAMS; j++)
			plot->setRevealed((TeamTypes)j, true, false, NO_TEAM, true);
	}
}
