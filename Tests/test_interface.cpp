#include "engine/HumanPlayer.h"
#include "CvGameTextMgr.h"
#include "CvArtFileMgr.h"

// Functions that the game calls to draw the map and the screens, to open menus and to select units and cities

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static void drawPlot(CvPlot* plot)
{
	CvGame& game = GC.getGame();
	TestEngine::UserInterface& user = TestEngine::userInterface();
	if (user.unit) // The player chooses the target of an order.
	{
		for (int mode = INTERFACEMODE_SELECTION; mode < NUM_INTERFACEMODE_TYPES; mode++)
		{
			user.mode = (InterfaceModeTypes)mode;
			game.getPlotHighlightColor(plot);
		}
		user.mode = INTERFACEMODE_SELECTION;
	}
	std::vector<CvUnit*> units;
	game.getPlotUnits(plot, units);
	for (int i = 0; i < (int)units.size(); i++)
		CHECK(game.getPlotUnit(plot, i) != NULL);
	CvWString text;
	GAMETEXT.getRebasePlotHelp(plot, text);
	GAMETEXT.getNukePlotHelp(plot, text);
	ImprovementTypes improvement;
	BonusTypes bonus;
	bool worked, improved;
	plot->getVisibleImprovementState(improvement, worked);
	plot->getVisibleBonusState(bonus, improved, worked);
	plot->getSoundScriptId();
	plot->get3DAudioScriptFootstepIndex(0);
	plot->checkLateEra();
	plot->updateFlagSymbol();
	plot->updateSymbols();
	plot->getSelectedUnit();
	for (int i = 0; i < NUM_DIRECTION_TYPES; i++)
	{
		CvPlot* neighbour = plotDirection(plot->getX(), plot->getY(), (DirectionTypes)i);
		if (neighbour)
			plot->shouldDisplayBridge(neighbour, (PlayerTypes)0);
	}
}

static void drawCity(CvCity* city)
{
	GC.setDefineSTRING("GAME_CITY_SIZE_METHOD", "METHOD_EXPONENTIAL"); // from the base game
	GC.setDefineFLOAT("GAME_CITY_SIZE_EXP_MODIFIER", 1.0f);
	GC.setDefineFLOAT("GAME_CITY_SIZE_MAX_PERCENT_UNIQUE", 0.2f);
	std::list<BuildingTypes> buildings;
	int generics = 0;
	city->getVisibleBuildings(buildings, generics);
	std::vector<const TCHAR*> effects;
	for (int zoom = 0; zoom < 3; zoom++)
		city->getVisibleEffects((ZoomLevelTypes)zoom, effects);
	NiColorA dot, text;
	city->getCityBillboardSizeIconColors(dot, text);
	city->getCityBillboardProductionIcon();
	for (bool food : {true, false})
	{
		std::vector<float> parts;
		if (!(food ? city->getFoodBarPercentages(parts) : city->getProductionBarPercentages(parts)))
			continue;
		for (float part : parts)
			CHECK(part >= 0);
	}
	city->getMusicScriptId();
	city->getSoundscapeScriptId();
	std::vector<std::string> queue;
	city->getBuildQueue(queue);
	CHECK_EQUAL((size_t)city->getOrderQueueLength(), queue.size());
}

static void drawScreens()
{
	CvGame& game = GC.getGame();
	CvGameTextMgr& t = GAMETEXT;
	CvWString text;
	for (int i = 0; i < 4; i++)
	{
		const PlayerTypes id = (PlayerTypes)i;
		t.setInterfaceTime(text, id);
		t.setGoldStr(text, id);
		if (player(i).getCurrentResearch() != NO_TECH)
			t.setResearchStr(text, id);
		t.setNetStats(text, id);
		for (int j = 0; j < 4; j++)
		{
			if (i == j)
				continue;
			t.getTradeScreenHeader(text, id, (PlayerTypes)j, true);
			CvWStringBuffer revolt;
			t.setVassalRevoltHelp(revolt, player(i).getTeam(), player(j).getTeam());
			player(i).getIntroMusicScriptId((PlayerTypes)j);
			player(i).getMusicScriptId((PlayerTypes)j);
		}
		for (int unit = 0; unit < GC.getNumUnitInfos(); unit++)
			player(i).getUnitArtInfo((UnitTypes)unit);
	}
	for (int leader = 0; leader < GC.getNumLeaderHeadInfos(); leader++)
	{
		CvWStringBuffer traits;
		t.parseLeaderShortTraits(traits, (LeaderHeadTypes)leader);
	}
	for (int state = 0; state < 2; state++)
	{
		t.getInterfaceCenterText(text);
		t.getTurnTimerText(text);
	}
	std::vector<std::vector<wchar>> symbols;
	std::vector<int> rows;
	t.getFontSymbols(symbols, rows);

	for (int i = 0; i < GC.getNumBonusInfos(); i++) game.getWidgetShow((BonusTypes)i);
	for (int i = 0; i < GC.getNumImprovementInfos(); i++) game.getWidgetShow((ImprovementTypes)i);
	for (int i = 0; i < GC.getNumBuildingInfos(); i++) { game.getBuildingArtInfo((BuildingTypes)i); game.isWaterBuilding((BuildingTypes)i); }
	for (int i = 0; i < GC.getNumUnitInfos(); i++) game.getUnitDomain((UnitTypes)i);
	CvString soundtrack;
	game.isSoundtrackOverride(soundtrack);
	for (int i = 0; i < GC.getNumEraInfos(); i++)
		if (game.getNextSoundtrack((EraTypes)i, 0) < -1)
			CHECK(false);
	game.getSpaceVictory();
	game.shouldDisplayReturn(); game.shouldDisplayEndTurn(); game.shouldDisplayWaitingOthers(); game.shouldDisplayWaitingYou();
	game.shouldDisplayEndTurnButton(); game.shouldDisplayFlag(); game.shouldDisplayUnitModel(); game.shouldShowResearchButtons();
	game.shouldCenterMinimap(); game.getEndTurnState(); game.getNewHighlightPlot();
	std::vector<CvGlobeLayerData> layers;
	game.getGlobeLayers(layers);
	bool stars, round;
	game.getGlobeviewConfigurationParameters((TeamTypes)0, stars, round);

	std::vector<CvWBData> a, b, c, d;
	t.getCityDataForAS(a, b, c);
	t.getUnitDataForAS(a);
	t.getImprovementDataForAS(a, b);
	t.getVisibilityDataForAS(a);
	t.getTechDataForAS(a);
	t.getUnitDataForWB(a);
	t.getBuildingDataForWB(false, a);
	t.getBuildingDataForWB(true, a);
	t.getTerrainDataForWB(a, b, c, d);
	t.getTerritoryDataForWB(a);
	t.getTechDataForWB(a);
	t.getPromotionDataForWB(a);
	t.getBonusDataForWB(a);
	t.getImprovementDataForWB(a);
	t.getReligionDataForWB(false, a);
	t.getCorporationDataForWB(false, a);
}

static void startAsHuman(const char* era, int turns, int seed)
{
	startGame(era, seed);
	playTurns(turns);
	for (int i = 1; i < 4; i++)
		GET_TEAM((TeamTypes)0).meet((TeamTypes)i, false);
}

// Only one computer in a multiplayer game draws this, so it must not change the game.
static void drawEverything(const char* era, int turns, int seed)
{
	startAsHuman(era, turns, seed);
	HumanPlayer human(seed);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	SavedGame before, after;
	calculateCityRanks();
	saveGame(before);
	int loop;
	for (int selected = 0; selected < 3; selected++)
	{
		user.unit = selected == 1 ? player(0).firstUnit(&loop) : NULL;
		user.city = selected == 2 ? player(0).getCapitalCity() : NULL;
		drawScreens();
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			drawPlot(GC.getMap().plotByIndex(i));
	}
	for (int i = 0; i < 4; i++)
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
			drawCity(city);
	saveGame(after);
	checkEqual(before, after, "after drawing");
}

TEST(drawing_changes_nothing_in_the_ancient_era) { drawEverything("ERA_ANCIENT", 30, 1); }
TEST(drawing_changes_nothing_in_the_modern_era) { drawEverything("ERA_MODERN", 5, 6); }

// The menu that opens with a right click on a plot: every entry can be clicked.
TEST(every_entry_of_the_menu_of_a_plot)
{
	startAsHuman("ERA_MODERN", 5, 6);
	HumanPlayer human(1);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	std::map<int, int> clicked;
	int loop;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getOwner() != 0 || !(plot->isCity() || plot->getNumUnits() > 0))
			continue;
		std::vector<CvFlyoutMenuData> menu;
		user.unit = player(0).firstUnit(&loop);
		GC.getGame().startFlyoutMenu(plot, menu);
		for (const CvFlyoutMenuData& entry : menu)
		{
			if (clicked[entry.m_eFlyout]++ > 60)
				continue;
			user.unit = player(0).firstUnit(&loop);
			GC.getGame().applyFlyoutMenu(entry);
			human.executeOrders();
		}
	}
	CHECK(clicked.size() > 6);
	user.unit = NULL;
	checkTotals("after all menus");
	human.playTurns(1, 0);
}

TEST(cycling_through_units_and_cities)
{
	startAsHuman("ERA_MODERN", 5, 6);
	HumanPlayer human(1);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	const CvGame& game = GC.getGame();
	int loop;
	for (int keys = 0; keys < 8; keys++)
	{
		const bool a = (keys & 1) != 0, b = (keys & 2) != 0, c = (keys & 4) != 0;
		for (int i = 0; i < 10; i++)
		{
			user.unit = i % 3 ? player(0).firstUnit(&loop) : NULL;
			user.city = i % 5 == 0 ? player(0).getCapitalCity() : NULL;
			game.cycleCities(a, b);
			game.cycleSelectionGroups(a, b, c);
			game.cyclePlotUnits(player(0).getCapitalCity()->plot(), a, b, i - 1);
			game.selectCity(player(0).getCapitalCity(), a, b, c);
			game.selectUnit(player(0).firstUnit(&loop), a, b, c);
			game.selectGroup(player(0).firstUnit(&loop), a, b, c);
			game.selectAll(player(0).getCapitalCity()->plot());
			game.initSelection();
			CvPlot* plot = player(0).getCapitalCity()->getCityIndexPlot(i);
			user.city = player(0).getCapitalCity();
			game.handleCityScreenPlotPicked(user.city, plot, a, b, c);
			game.handleCityScreenPlotDoublePicked(user.city, plot, a, b, c);
			game.handleCityScreenPlotRightPicked(user.city, plot, a, b, c);
			game.handleCityPlotRightPicked(user.city, plot, a, b, c);
			human.executeOrders();
		}
		GC.getGame().updateSelectionList();
		GC.getGame().updateTestEndTurn();
	}
	user.unit = NULL;
	user.city = NULL;
	checkTotals("after cycling");
	human.playTurns(1, 0);
}

// The names for the log of the AI
TEST(everything_has_a_name_in_the_log)
{
	CvWString name;
	for (int i = 0; i < NUM_MISSION_TYPES; i++) { getMissionTypeString(name, (MissionTypes)i); CHECK(!name.empty()); }
	for (int i = 0; i <= MISSIONAI_STRANDED; i++) { getMissionAIString(name, (MissionAITypes)i); CHECK(!name.empty()); }
	for (int i = 0; i < NUM_ACTIVITY_TYPES; i++) { getActivityTypeString(name, (ActivityTypes)i); CHECK(!name.empty()); }
	for (int i = 0; i < NUM_DIRECTION_TYPES; i++) { getDirectionTypeString(name, (DirectionTypes)i); CHECK(!name.empty()); }
}

// The diplomacy screen explains how much land and people a vassal still needs to break free.
TEST(vassals_that_lose_their_land_can_break_free)
{
	startGame("ERA_RENAISSANCE", 5);
	playTurns(3);
	const TeamTypes master = player(1).getTeam(), vassal = player(2).getTeam();
	GET_TEAM(master).meet(vassal, false);
	if (GET_TEAM(master).isAtWar(vassal))
		GET_TEAM(master).makePeace(vassal);
	const auto explained = [&](const wchar_t* line)
	{
		CvWStringBuffer text;
		GAMETEXT.setVassalRevoltHelp(text, master, vassal);
		return std::wstring(text.getCString()).find(line) != std::wstring::npos;
	};
	CHECK(!explained(L"VASSAL"));
	player(1).getCapitalCity()->setPopulation(20); // so that the vassal isn't an equal partner
	player(2).getCapitalCity()->setPopulation(1);
	GET_TEAM(master).assignVassal(vassal, true);
	CHECK(GET_TEAM(vassal).isVassal(master));
	CHECK(explained(L"TXT_KEY_MISC_VASSAL_LAND_STATS"));
	CHECK(explained(L"TXT_KEY_MISC_VASSAL_POPULATION_STATS"));
	CHECK(explained(L"TXT_KEY_MISC_VASSAL_AREA_LOSS"));
	CHECK(!GET_TEAM(vassal).canVassalRevolt(master));

	const int before = GET_TEAM(vassal).getTotalLand(false);
	CHECK_EQUAL(before, GET_TEAM(vassal).getVassalPower());
	CvMap& map = GC.getMap();
	bool free = false;
	for (int i = 0; i < map.numPlots() && !free; i++)
	{
		CvPlot* plot = map.plotByIndex(i);
		if (plot->getOwner() != 2 || plot->isCity() || plot->isWater())
			continue;
		plot->setOwner(NO_PLAYER, false, false);
		free = GET_TEAM(vassal).canVassalRevolt(master);
		CHECK_EQUAL(100 * GET_TEAM(vassal).getTotalLand(false) < GC.getDefineINT("VASSAL_REVOLT_OWN_LOSSES_FACTOR") * before, free);
	}
	CHECK(free);
}
