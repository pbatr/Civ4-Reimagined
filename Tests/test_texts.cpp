#include "engine/WholeGame.h"
#include "CvDLLWidgetData.h"
#include "CvGameTextMgr.h"

// The texts that players see when they hover over something or open the Civilopedia

static void checkTexts()
{
	for (const std::string& problem : TestEngine::textProblems())
		failTest(__FILE__, __LINE__, problem);
}

static void checkNotEmpty(CvWStringBuffer& text, const char* what)
{
	if (text.isEmpty())
		failTest(__FILE__, __LINE__, std::string("no text for ") + what);
	text.clear();
}

// Calls function(text, item) for all units, techs or whatever T is.
template <class T, class Info, class F> static void forAll(int count, Info& (CvGlobals::*info)(T), bool pedia, F function)
{
	for (int i = 0; i < count; i++)
	{
		CvWStringBuffer text;
		function(text, (T)i);
		if (!pedia) // The Civilopedia shows the name and some values elsewhere.
			checkNotEmpty(text, (GC.*info)((T)i).getType());
	}
}

// pedia: as in the Civilopedia, otherwise as in the running game. city: as in the city screen.
static void createInfoTexts(bool pedia, CvCity* city)
{
	CvGameTextMgr& t = GAMETEXT;
	forAll<UnitTypes>(GC.getNumUnitInfos(), &CvGlobals::getUnitInfo, pedia, [&](CvWStringBuffer& s, UnitTypes i) { t.setUnitHelp(s, i, pedia, pedia, false, city); });
	forAll<BuildingTypes>(GC.getNumBuildingInfos(), &CvGlobals::getBuildingInfo, pedia, [&](CvWStringBuffer& s, BuildingTypes i) { t.setBuildingHelp(s, i, pedia, pedia, false, city); });
	forAll<ProjectTypes>(GC.getNumProjectInfos(), &CvGlobals::getProjectInfo, pedia, [&](CvWStringBuffer& s, ProjectTypes i) { t.setProjectHelp(s, i, pedia, city); });
	forAll<TechTypes>(GC.getNumTechInfos(), &CvGlobals::getTechInfo, pedia, [&](CvWStringBuffer& s, TechTypes i) { t.setTechHelp(s, i, pedia, !pedia, pedia); });
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
	{
		CvWStringBuffer s;
		t.setUnitHelp(s, (UnitTypes)i, false, false, true, city); // when choosing the next technology
	}
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
	{
		CvWStringBuffer s;
		t.setBuildingHelp(s, (BuildingTypes)i, false, false, true, city);
	}
	CvWStringBuffer s;
	for (int i = 0; i < GC.getNumCivicInfos(); i++) t.parseCivicInfo(s, (CivicTypes)i, pedia, !pedia);
	for (int i = 0; i < GC.getNumBonusInfos(); i++) t.setBonusHelp(s, (BonusTypes)i, pedia);
	for (int i = 0; i < GC.getNumReligionInfos(); i++) t.setReligionHelp(s, (ReligionTypes)i, pedia);
	for (int i = 0; i < GC.getNumCorporationInfos(); i++) t.setCorporationHelp(s, (CorporationTypes)i, pedia);
	for (int i = 0; i < GC.getNumPromotionInfos(); i++) t.setPromotionHelp(s, (PromotionTypes)i, pedia);
	for (int i = 0; i < GC.getNumUnitCombatInfos(); i++) t.setUnitCombatHelp(s, (UnitCombatTypes)i);
	for (int i = 0; i < GC.getNumImprovementInfos(); i++) t.setImprovementHelp(s, (ImprovementTypes)i, pedia);
	for (int i = 0; i < GC.getNumTerrainInfos(); i++) t.setTerrainHelp(s, (TerrainTypes)i, pedia);
	for (int i = 0; i < GC.getNumFeatureInfos(); i++) t.setFeatureHelp(s, (FeatureTypes)i, pedia);
	for (int i = 0; i < GC.getNumProcessInfos(); i++) t.setProcessHelp(s, (ProcessTypes)i);
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++) t.parseSpecialistHelp(s, (SpecialistTypes)i, city, pedia);
	for (int i = 0; i < GC.getNumLeaderHeadInfos(); i++) t.parseLeaderTraits(s, (LeaderHeadTypes)i, NO_CIVILIZATION, !pedia, pedia);
	for (int i = 0; i < GC.getNumCivilizationInfos(); i++) t.parseCivInfos(s, (CivilizationTypes)i, !pedia, pedia);
	t.buildHintsList(s);
	checkNotEmpty(s, "all others");
}

static void createCityTexts(CvCity& city)
{
	CvGameTextMgr& t = GAMETEXT;
	CvWStringBuffer s;
	t.setCityBarHelp(s, &city);
	t.setGoodHealthHelp(s, city);
	t.setBadHealthHelp(s, city);
	t.setHappyHelp(s, city);
	t.setAngerHelp(s, city);
	t.setProductionHelp(s, city);
	t.parseGreatPeopleHelp(s, city);
	t.parseFreeSpecialistHelp(s, city);
	for (int i = 0; i < NUM_YIELD_TYPES; i++) t.setYieldHelp(s, city, (YieldTypes)i);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++) t.setCommerceHelp(s, city, (CommerceTypes)i);
	for (int i = 0; i < city.getTradeRoutes(); i++) t.setTradeRouteHelp(s, i, &city);
	for (int i = 0; i < GC.getNumReligionInfos(); i++) t.setReligionHelpCity(s, (ReligionTypes)i, &city, true);
	for (int i = 0; i < GC.getNumCorporationInfos(); i++) t.setCorporationHelpCity(s, (CorporationTypes)i, &city, true);
	for (int i = 0; i < GC.getNumBuildingInfos(); i++) t.setBuildingNetEffectsHelp(s, (BuildingTypes)i, &city);
	checkNotEmpty(s, "a city");
	// The sign above the city, which can be empty
	t.buildCityBillboardIconString(s, &city);
	t.buildCityBillboardCityNameString(s, &city);
	t.buildCityBillboardProductionString(s, &city);
}

static void createPlayerTexts(PlayerTypes player)
{
	CvGameTextMgr& t = GAMETEXT;
	CvWStringBuffer s;
	t.setScoreHelp(s, player);
	t.parsePlayerTraits(s, player);
	t.parseGreatGeneralHelp(s, GET_PLAYER(player));
	t.parseSlaveryBarHelp(s, GET_PLAYER(player));
	t.setRevolutionHelp(s, player);
	for (int i = 0; i < GC.getNumReligionInfos(); i++) t.setConvertHelp(s, player, (ReligionTypes)i);
	t.getVassalInfoString(s, player);
	t.buildFinanceInflationString(s, player);
	t.buildFinanceUnitCostString(s, player);
	t.buildFinanceAwaySupplyString(s, player);
	t.buildFinanceCityMaintString(s, player);
	t.buildFinanceCivicUpkeepString(s, player);
	t.buildFinanceForeignIncomeString(s, player);
	for (int i = 0; i < 4; i++)
	{
		const PlayerTypes other = (PlayerTypes)i;
		if (other == player || !GET_PLAYER(other).isAlive())
			continue;
		t.parseLeaderHeadHelp(s, player, other);
		t.parseLeaderLineHelp(s, player, other);
		t.getAttitudeString(s, player, other);
		t.getWarWearinessString(s, player, other);
		t.getEspionageString(s, player, other);
		t.getActiveDealsString(s, player, other);
		t.getOtherRelationsString(s, player, other);
	}
	checkNotEmpty(s, "a player");
}

static void createMapTexts()
{
	CvWStringBuffer s;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		GAMETEXT.setPlotHelp(s, plot);
		GAMETEXT.setPlotListHelp(s, plot, false, false);
		GAMETEXT.setPlotListHelp(s, plot, true, true);
		GAMETEXT.getPlotHelp(plot, plot->getPlotCity(), NULL, false, s);
	}
	checkNotEmpty(s, "the map");
}

// The help for the buttons. The first number of a button goes from 0 to count1 - 1, the second one from 0 to count2 - 1.
static void createButtonTexts(WidgetTypes button, int count1 = 1, int count2 = 1)
{
	CvWStringBuffer s;
	for (int i = 0; i < count1; i++)
	{
		for (int j = 0; j < count2; j++)
		{
			CvWidgetDataStruct data = { i, j, false, button };
			CvDLLWidgetData::getInstance().parseHelp(s, data);
			data.m_bOption = true;
			CvDLLWidgetData::getInstance().parseHelp(s, data);
			s.clear();
		}
	}
}

static void createAllButtonTexts()
{
	const int techs = GC.getNumTechInfos();
	// Buttons that need no number, or the number of a tech
	for (int i = WIDGET_HELP_TECH_ENTRY; i <= WIDGET_HELP_WATER_WORK; i++)
		if (i != WIDGET_HELP_OBSOLETE_BONUS && i != WIDGET_HELP_OBSOLETE_SPECIAL && i != WIDGET_HELP_FREE_UNIT)
			createButtonTexts((WidgetTypes)i, techs);
	for (int i = WIDGET_HELP_FINANCE_NUM_UNITS; i <= WIDGET_HELP_FINANCE_GOLD_RESERVE; i++)
		createButtonTexts((WidgetTypes)i, 4, 2);
	for (int i : {WIDGET_LIBERATE_CITY, WIDGET_CITY_NAME, WIDGET_CONSCRIPT, WIDGET_AUTOMATE_CITIZENS, WIDGET_AUTOMATE_PRODUCTION, WIDGET_FLAG,
			WIDGET_HELP_MAINTENANCE, WIDGET_HELP_BONUS_RATIO, WIDGET_HELP_BONUS_SUM, WIDGET_HELP_NATIONALITY, WIDGET_HELP_DEFENSE, WIDGET_HELP_HEALTH,
			WIDGET_HELP_HAPPINESS, WIDGET_HELP_POPULATION, WIDGET_HELP_PRODUCTION, WIDGET_HELP_CULTURE, WIDGET_HELP_GREAT_PEOPLE,
			WIDGET_HELP_GREAT_GENERAL, WIDGET_HELP_SLAVERY_BAR, WIDGET_HELP_SELECTED, WIDGET_PRODUCTION_MOD_HELP, WIDGET_ANGRY_CITIZEN,
			WIDGET_HELP_POLLUTION_OFFSETS, WIDGET_HELP_SEA_PLOT_YIELD})
		createButtonTexts((WidgetTypes)i);

	createButtonTexts(WIDGET_TRAIN, GC.getNumUnitClassInfos());
	createButtonTexts(WIDGET_CONSTRUCT, GC.getNumBuildingClassInfos());
	createButtonTexts(WIDGET_CREATE, GC.getNumProjectInfos());
	createButtonTexts(WIDGET_MAINTAIN, GC.getNumProcessInfos());
	createButtonTexts(WIDGET_HURRY, GC.getNumHurryInfos());
	createButtonTexts(WIDGET_CITIZEN, GC.getNumSpecialistInfos(), 2);
	createButtonTexts(WIDGET_FREE_CITIZEN, GC.getNumSpecialistInfos(), 2);
	createButtonTexts(WIDGET_DISABLED_CITIZEN, GC.getNumSpecialistInfos());
	createButtonTexts(WIDGET_CHANGE_SPECIALIST, GC.getNumSpecialistInfos(), 2);
	createButtonTexts(WIDGET_RESEARCH, techs);
	createButtonTexts(WIDGET_TECH_TREE, techs);
	createButtonTexts(WIDGET_CHANGE_PERCENT, NUM_COMMERCE_TYPES, 2);
	createButtonTexts(WIDGET_CONTACT_CIV, 4);
	createButtonTexts(WIDGET_SCORE_BREAKDOWN, 4);
	createButtonTexts(WIDGET_CONVERT, GC.getNumReligionInfos(), 2);
	createButtonTexts(WIDGET_EMPHASIZE, GC.getNumEmphasizeInfos());
	createButtonTexts(WIDGET_HELP_RELIGION_CITY, GC.getNumReligionInfos());
	createButtonTexts(WIDGET_HELP_CORPORATION_CITY, GC.getNumCorporationInfos());
	createButtonTexts(WIDGET_HELP_OBSOLETE_BONUS, GC.getNumBonusInfos());
	createButtonTexts(WIDGET_HELP_OBSOLETE_SPECIAL, GC.getNumSpecialBuildingInfos());
	createButtonTexts(WIDGET_HELP_FREE_UNIT, 1, techs);
	createButtonTexts(WIDGET_HELP_IMPROVEMENT, techs, GC.getNumBuildInfos());
	createButtonTexts(WIDGET_HELP_DOMAIN_EXTRA_MOVES, techs, NUM_DOMAIN_TYPES);
	createButtonTexts(WIDGET_HELP_ADJUST, techs, NUM_COMMERCE_TYPES);
	createButtonTexts(WIDGET_HELP_TERRAIN_TRADE, techs, GC.getNumTerrainInfos());
	createButtonTexts(WIDGET_HELP_SPECIAL_BUILDING, techs, GC.getNumSpecialBuildingInfos());
	createButtonTexts(WIDGET_HELP_YIELD_CHANGE, techs, GC.getNumImprovementInfos());
	createButtonTexts(WIDGET_HELP_BONUS_REVEAL, techs, GC.getNumBonusInfos());
	createButtonTexts(WIDGET_HELP_CIVIC_REVEAL, techs, GC.getNumCivicInfos());
	createButtonTexts(WIDGET_HELP_PROCESS_INFO, techs, GC.getNumProcessInfos());
	createButtonTexts(WIDGET_HELP_FOUND_RELIGION, techs, GC.getNumReligionInfos());
	createButtonTexts(WIDGET_HELP_FOUND_CORPORATION, techs, GC.getNumCorporationInfos());
	createButtonTexts(WIDGET_PEDIA_JUMP_TO_UNIT, GC.getNumUnitInfos(), 2);
	createButtonTexts(WIDGET_PEDIA_JUMP_TO_BUILDING, GC.getNumBuildingInfos(), 2);
	createButtonTexts(WIDGET_PEDIA_JUMP_TO_BONUS, GC.getNumBonusInfos(), 2);
	createButtonTexts(WIDGET_PEDIA_JUMP_TO_IMPROVEMENT, GC.getNumImprovementInfos(), 2);
	createButtonTexts(WIDGET_PEDIA_JUMP_TO_CIVIC, GC.getNumCivicInfos(), 2);
	createButtonTexts(WIDGET_PEDIA_JUMP_TO_CIV, GC.getNumCivilizationInfos(), 2);
	createButtonTexts(WIDGET_LEADERHEAD, 4, 4);
	createButtonTexts(WIDGET_LEADER_LINE, 4, 4);
	createButtonTexts(WIDGET_COMMERCE_MOD_HELP, NUM_COMMERCE_TYPES);
}

// Every kind of unit of the first player attacks every plot with units of somebody else, and every spy mission.
static void createSelectedUnitTexts()
{
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	std::set<UnitTypes> seen;
	int loop, combats = 0;
	CvWStringBuffer s;
	for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
	{
		if (!seen.insert(unit->getUnitType()).second)
			continue;
		TestEngine::userInterface().unit = unit;
		GAMETEXT.setUnitHelp(s, unit);
		for (int action = 0; action < GC.getNumActionInfos(); action++)
		{
			CvWidgetDataStruct data = { action, 0, false, WIDGET_ACTION };
			if (GC.getGame().canHandleAction(action, NULL, true)) // otherwise, there is no button
				CvDLLWidgetData::getInstance().parseHelp(s, data);
		}
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			if (GC.getMap().plotByIndex(i)->isVisibleEnemyDefender(unit) || GC.getMap().plotByIndex(i)->getNumVisibleEnemyDefenders(unit) || GC.getMap().plotByIndex(i)->isCity())
				combats += GAMETEXT.setCombatPlotHelp(s, GC.getMap().plotByIndex(i));
		for (int mission = 0; mission < GC.getNumEspionageMissionInfos(); mission++)
			GAMETEXT.setEspionageCostHelp(s, (EspionageMissionTypes)mission, (PlayerTypes)1, GET_PLAYER((PlayerTypes)1).getCapitalCity()->plot(), 0, unit);
		s.clear();
	}
	CHECK(combats > 0);
	TestEngine::userInterface().unit = NULL;
}

static void createTradeTexts()
{
	CvWStringBuffer s;
	for (int type = TRADE_GOLD; type < NUM_TRADEABLE_ITEMS; type++)
	{
		TradeData item;
		setTradeItem(&item, (TradeableItems)type, type == TRADE_CITIES ? GET_PLAYER((PlayerTypes)0).getCapitalCity()->getID() : 1);
		GAMETEXT.getTradeString(s, item, (PlayerTypes)0, (PlayerTypes)1);
	}
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
		GAMETEXT.getDealString(s, *deal, (PlayerTypes)0);
	checkNotEmpty(s, "trades");
}

TEST(the_civilopedia_can_show_everything)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND"});
	createInfoTexts(true, NULL);
	checkTexts();
}

static void seeEverythingAndStartWar()
{
	const TeamTypes team = GET_PLAYER((PlayerTypes)0).getTeam();
	for (int i = 1; i < 4; i++)
		GET_TEAM(team).meet(GET_PLAYER((PlayerTypes)i).getTeam(), false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->changeVisibilityCount(team, 1, NO_INVISIBLE, true);
	if (!GET_TEAM(team).isAtWar(GET_PLAYER((PlayerTypes)1).getTeam()))
		GET_TEAM(team).declareWar(GET_PLAYER((PlayerTypes)1).getTeam(), false, WARPLAN_TOTAL);
}

// Only the computer of the player who looks at a text creates it. If that changed the game, it would run out of sync.
static void lookAtEverything(const char* era, int turns, int seed)
{
	SavedGame before, after;
	startGame(era, seed);
	playTurns(turns);
	seeEverythingAndStartWar();
	saveGame(before);
	int loop;
	TestEngine::UserInterface& user = TestEngine::userInterface();
	for (bool more : {false, true})
	{
		user.bugOptions = user.shift = user.alt = more;
		user.city = NULL;
		createInfoTexts(false, NULL);
		createSelectedUnitTexts();
		createAllButtonTexts();
		user.city = GET_PLAYER((PlayerTypes)0).getCapitalCity();
		createInfoTexts(false, user.city);
		createAllButtonTexts();
	}
	createTradeTexts();
	for (int i = 0; i < 4; i++)
	{
		createPlayerTexts((PlayerTypes)i);
		for (CvCity* city = GET_PLAYER((PlayerTypes)i).firstCity(&loop); city; city = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
			createCityTexts(*city);
	}
	createMapTexts();
	saveGame(after);
	checkEqual(before, after, "after looking at all texts");
	checkTexts();
}

TEST(texts_of_an_ancient_game) { lookAtEverything("ERA_ANCIENT", 40, 1); }
TEST(texts_of_a_renaissance_game) { lookAtEverything("ERA_RENAISSANCE", 10, 4); }
TEST(texts_of_a_modern_game) { lookAtEverything("ERA_MODERN", 6, 6); }
