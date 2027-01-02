// Games on maps of the game's own Totestra script. Everything happens in the same order as in the real game:
// The script makes the land, the DLL places the resources, the script chooses the starting positions, and then the DLL improves them.
#include "WholeGame.h"
#include "CvMapGenerator.h"
#include <algorithm>
#include <fstream>
#include <random>

// See WholeGame.cpp
std::vector<const char*> chooseCivilizations(int seed, int players);
void startPlaying();

static bool mayPlace(BonusTypes bonus, const CvPlot* plot, bool ignoreRange, bool ignoreArea, bool ignoreNeighbours)
{
	const CvBonusInfo& info = GC.getBonusInfo(bonus);
	if (!ignoreArea && info.isOneArea() && GC.getMap().getNumBonuses(bonus) > 0 && plot->area()->getNumBonuses(bonus) == 0)
		return false;
	for (int i = 0; i < NUM_DIRECTION_TYPES && !ignoreNeighbours; i++)
	{
		const CvPlot* next = plotDirection(plot->getX(), plot->getY(), (DirectionTypes)i);
		if (next && next->getBonusType() != NO_BONUS && next->getBonusType() != bonus)
			return false;
	}
	const int range = ignoreRange ? -1 : info.getUniqueRange();
	for (int dx = -range; dx <= range; dx++)
		for (int dy = -range; dy <= range; dy++)
		{
			const CvPlot* next = plotXY(plot->getX(), plot->getY(), dx, dy);
			if (next && next->getBonusType() == bonus)
				return false;
		}
	return true;
}

// Like BonusBalancer.normalizeAddExtras in the mod's CvMapGeneratorUtil.py: gives everybody iron, copper and oil, if there is a place for them.
static void balanceResources()
{
	const std::set<BonusTypes> needed = {type<BonusTypes>("BONUS_IRON"), type<BonusTypes>("BONUS_OIL"), type<BonusTypes>("BONUS_COPPER")};
	std::vector<const CvPlot*> starts;
	for (int player = 0; player < MAX_CIV_PLAYERS; player++)
	{
		if (!GET_PLAYER((PlayerTypes)player).isAlive())
			continue;
		const CvPlot* start = GET_PLAYER((PlayerTypes)player).getStartingPlot();
		std::set<BonusTypes> placed;
		std::vector<CvPlot*> near, edge, outside;
		for (int dx = -9; dx < 9; dx++)
			for (int dy = -9; dy < 9; dy++)
			{
				CvPlot* plot = plotXY(start->getX(), start->getY(), dx, dy);
				if (!plot)
					continue;
				if (abs(dx) < 5 && abs(dy) < 5)
				{
					near.push_back(plot);
					if (needed.count(plot->getBonusType()))
						placed.insert(plot->getBonusType());
					continue;
				}
				if (abs(dx) == 5 || abs(dy) == 5)
					edge.push_back(plot);
				if (std::none_of(starts.begin(), starts.end(), [&](const CvPlot* other) { return abs(other->getX() - plot->getX()) <= 5 && abs(other->getY() - plot->getY()) <= 5; }))
					outside.push_back(plot);
			}
		std::mt19937 random(GC.getGame().getSorenRandNum(10000, "random shuffle seed"));
		for (std::vector<CvPlot*>* plots : {&near, &edge, &outside})
			std::shuffle(plots->begin(), plots->end(), random);
		for (int pass = 0; pass < 5; pass++)
			for (BonusTypes bonus : needed)
			{
				const std::vector<CvPlot*>& plots = pass < 4 ? near : edge;
				const auto place = std::find_if(plots.begin(), plots.end(), [&](const CvPlot* plot)
					{ return plot != start && plot->canHaveBonus(bonus, true) && mayPlace(bonus, plot, pass >= 1, pass >= 2, pass >= 3); });
				if (placed.count(bonus) || place == plots.end())
					continue;
				(*place)->setBonusType(bonus);
				placed.insert(bonus);
				// If there is one farther away, it disappears.
				const auto old = std::find_if(outside.begin(), outside.end(), [&](const CvPlot* plot) { return plot->getBonusType() == bonus && plot != *place; });
				if (old != outside.end())
					(*old)->setBonusType(NO_BONUS);
			}
		starts.push_back(start);
	}
}

// Starts a game with the map of the file, up to the starting positions. Returns the number of players.
static int loadMap(std::ifstream& file, const char* startEra, int seed, const char* mapFile)
{
	int players = 0;
	TestEngine::GameRules rules;
	rules.onlyAI = true;
	rules.worldSize = "WORLDSIZE_TOTESTRA"; // no size has more plots
	rules.speed = "GAMESPEED_ONLINE";
	rules.handicap = "HANDICAP_EMPEROR";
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
	return players;
}

void placeTotestraResources(int seed, const char* mapFile, const char* resultFile)
{
	std::ifstream file(mapFile);
	loadMap(file, "ERA_ANCIENT", seed, mapFile);
	CvMapGenerator::GetInstance().addBonuses();
	std::ofstream result(resultFile);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const BonusTypes bonus = GC.getMap().plotByIndex(i)->getBonusType();
		result << (bonus == NO_BONUS ? "-" : GC.getBonusInfo(bonus).getType()) << "\n";
	}
}

void startTotestraGame(const char* startEra, int seed, const char* mapFile)
{
	std::ifstream file(mapFile);
	const int players = loadMap(file, startEra, seed, mapFile);
	CvMap& map = GC.getMap();
	int resources = 0;
	for (int i = 0; i < map.numPlots(); i++)
		resources += map.plotByIndex(i)->getBonusType() != NO_BONUS;
	if (resources == 0) // Games without iron, horses and so on look normal, but say little about the real game.
		throw std::runtime_error(std::string("There are no resources in ") + mapFile + ". Make the map again with Tests/mapscripts/make_map.py.");
	CvMapGenerator::GetInstance().addGoodies();
	GC.getGame().setFinalInitialized(true);
	for (int i = 0; i < players; i++)
	{
		int x, y;
		if (!(file >> x >> y))
			throw std::runtime_error(std::string("a start is missing in ") + mapFile);
		GET_PLAYER((PlayerTypes)i).setStartingPlot(map.plot(x, y), true);
	}
	TestEngine::mapScript = [](const std::string& function)
	{
		if (function == "normalizeAddExtras")
			balanceResources(); // The DLL then adds its own extras.
		return function == "normalizeAddRiver" || function == "normalizeAddLakes" || function == "normalizeRemovePeaks"; // Totestra leaves these out.
	};
	startPlaying(); // also improves the starting positions
	TestEngine::mapScript = nullptr;
	GC.getGame().initEvents(); // The game does this after creating the map.
}
