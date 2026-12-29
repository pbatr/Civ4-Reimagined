#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"
#include "CvReplayInfo.h"

// Functions that only the game's .exe calls

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

// In multiplayer, every computer calculates these numbers. If they differ, the game is out of sync.
static std::vector<int> checksums()
{
	std::vector<int> result;
	for (int i = 0; i < 8; i++)
	{
		GC.getGame().changeTurnSlice(1);
		result.push_back(GC.getGame().calculateSyncChecksum());
	}
	GC.getGame().changeTurnSlice(-8);
	return result;
}

TEST(checksums_are_the_same_after_loading)
{
	startGame("ERA_MODERN", 13);
	playTurns(5);
	const std::vector<int> before = checksums();
	CHECK(before == checksums());
	SavedGame saved;
	saveGame(saved);
	loadGame(saved);
	GC.getGame().setAIAutoPlay(10000); // isn't saved
	const std::vector<int> after = checksums();
	for (int i = 0; i < 8; i++)
		if (before[i] != after[i])
			failTest(__FILE__, __LINE__, "checksum " + std::to_string(i) + " is different after loading");
	player(1).changeGold(1);
	CHECK(before != checksums());
}

TEST(map_layers)
{
	startGame("ERA_MODERN", 14);
	playTurns(5);
	team(0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	const CvCity* capital = player(0).getCapitalCity();
	CvPlot* plot = plotXY(capital->getX(), capital->getY(), 1, 1);
	player(1).initUnit(type<UnitTypes>("UNIT_INFANTRY"), plot->getX(), plot->getY());
	player(0).getCapitalCity()->setHasReligion((ReligionTypes)0, true, false);
	std::vector<CvGlobeLayerData> layers;
	GC.getGame().getGlobeLayers(layers);
	CHECK_EQUAL(5, (int)layers.size());
	for (const CvGlobeLayerData& layer : layers)
	{
		int shown = 0;
		for (int option = 0; option < std::max(1, layer.m_iNumOptions); option++)
		{
			std::vector<NiColorA> colors;
			std::vector<CvPlotIndicatorData> symbols;
			player(0).getGlobeLayerColors(layer.m_eType, option, colors, symbols);
			CvWString name;
			GAMETEXT.getGlobeLayerName(layer.m_eType, option, name);
			CHECK(!name.empty() || layer.m_iNumOptions == 0);
			for (const NiColorA& color : colors)
				shown += color.a > 0;
			shown += (int)symbols.size();
			for (const CvPlotIndicatorData& symbol : symbols)
			{
				CHECK(symbol.m_kColor.r >= 0 && symbol.m_kColor.r <= 1);
				if (layer.m_eType == GLOBE_LAYER_UNIT && option == SHOW_ENEMIES_IN_TERRITORY)
					CHECK(symbol.m_kColor.r == 1 && symbol.m_kColor.g == 0 && symbol.m_kColor.b == 0);
			}
		}
		if (shown == 0)
			failTest(__FILE__, __LINE__, std::string("nothing in the layer ") + layer.m_strName.GetCString());
	}
}

TEST(replays_can_be_saved)
{
	startGame("ERA_CLASSICAL", 15);
	playTurns(5);
	CvReplayInfo info;
	info.createInfo((PlayerTypes)0);
	MemoryStream first, second;
	info.write(first);
	CvReplayInfo loaded;
	first.Rewind();
	CHECK(loaded.read(first));
	CHECK(first.AtEnd());
	loaded.write(second);
	CHECK(first.compare(second).empty());
	CHECK_EQUAL(4, loaded.getNumPlayers() - (GET_PLAYER(BARBARIAN_PLAYER).isEverAlive() ? 1 : 0));
	CHECK_EQUAL(GC.getGame().getGameTurn(), loaded.getFinalTurn());
	CHECK_EQUAL((int)info.getNumReplayMessages(), (int)loaded.getNumReplayMessages());
	CHECK(loaded.getNumReplayMessages() >= 4); // the founding of the capitals
	CHECK_EQUAL(player(0).getEconomyHistory(loaded.getFinalTurn()), loaded.getFinalEconomy());
	CHECK_EQUAL(player(0).getAgricultureHistory(loaded.getFinalTurn()), loaded.getFinalAgriculture());
}

// The AI keeps or razes small cities that it has conquered.
TEST(the_ai_decides_about_conquered_cities)
{
	int kept = 0, razed = 0;
	for (int seed = 0; seed < 3; seed++)
	{
		startGame("ERA_RENAISSANCE", 20 + seed);
		playTurns(2);
		for (int i = 1; i < 4; i++)
			for (int j = 0; j < 4; j++)
			{
				const int loser = (i + 1 + j % 2) % 4;
				if (loser == i)
					continue;
				if (!team(i).isAtWar((TeamTypes)loser))
					team(i).declareWar((TeamTypes)loser, true, WARPLAN_TOTAL);
				const CvCity* capital = player(loser).getCapitalCity();
				if (!capital)
					continue;
				CvPlot* plot = plotXY(capital->getX(), capital->getY(), j < 2 ? 4 : -4, j % 2 ? 4 : -4);
				if (!plot || plot->isCity() || !player(loser).canFound(plot->getX(), plot->getY()))
					continue;
				player(loser).found(plot->getX(), plot->getY());
				CvCity* city = plot->getPlotCity();
				city->setPopulation(2);
				city->setCulture((PlayerTypes)loser, 20, true, true);
				player(i).acquireCity(city, true, false, true);
				(plot->isCity() ? kept : razed)++;
				checkTotals("after the decision about a city");
			}
		playTurns(2);
		checkTotals("two turns later");
	}
	if (getenv("SHOW_TURNS"))
		printf("%d kept, %d razed\n", kept, razed);
	CHECK(kept > 0);
	CHECK(razed > 0);
}
