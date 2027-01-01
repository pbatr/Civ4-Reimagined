#include "engine/WholeGame.h"
#include "engine/Buttons.h"
#include "engine/HumanPlayer.h"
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

static void createAllButtonTexts()
{
	CvWStringBuffer s;
	for (CvWidgetDataStruct button : allButtons())
	{
		CvDLLWidgetData::getInstance().parseHelp(s, button);
		CvDLLWidgetData::getInstance().isLink(button);
		s.clear();
	}
}

// The first one in another team
static CvPlayerAI& rival()
{
	int i = 1;
	while (GET_PLAYER((PlayerTypes)i).getTeam() == GET_PLAYER((PlayerTypes)0).getTeam())
		i++;
	return GET_PLAYER((PlayerTypes)i);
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
			if (GC.getActionInfo(action).isVisible() && GC.getGame().canHandleAction(action, NULL, true)) // otherwise, there is no button
				CvDLLWidgetData::getInstance().parseHelp(s, data);
		}
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			if (GC.getMap().plotByIndex(i)->isVisibleEnemyDefender(unit) || GC.getMap().plotByIndex(i)->getNumVisibleEnemyDefenders(unit) || GC.getMap().plotByIndex(i)->isCity())
				combats += GAMETEXT.setCombatPlotHelp(s, GC.getMap().plotByIndex(i));
		for (int mission = 0; mission < GC.getNumEspionageMissionInfos(); mission++)
			GAMETEXT.setEspionageCostHelp(s, (EspionageMissionTypes)mission, rival().getID(), rival().getCapitalCity()->plot(), 0, unit);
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
		const bool withTeam = type == TRADE_WAR || type == TRADE_PEACE || type == TRADE_EMBARGO;
		const TeamTypes team = GET_PLAYER((PlayerTypes)(rival().getID() % 3 + 1)).getTeam(); // the third party
		if (withTeam && (team == GET_PLAYER((PlayerTypes)0).getTeam() || team == rival().getTeam()))
			continue;
		setTradeItem(&item, (TradeableItems)type, type == TRADE_CITIES ? GET_PLAYER((PlayerTypes)0).getCapitalCity()->getID() : withTeam ? team : 1);
		GAMETEXT.getTradeString(s, item, (PlayerTypes)0, rival().getID());

		// The items on the table while talking to somebody
		TestEngine::userInterface().diplomacy = rival().getID();
		for (bool theirs : {false, true})
		{
			const int city = type == TRADE_CITIES ? (theirs ? rival() : GET_PLAYER((PlayerTypes)0)).getCapitalCity()->getID() : 1;
			CvWidgetDataStruct data = { type, withTeam ? team : city, theirs, WIDGET_TRADE_ITEM };
			CvDLLWidgetData::getInstance().parseHelp(s, data);
		}
		TestEngine::userInterface().diplomacy = NO_PLAYER;
	}
	int loop;
	for (CvDeal* deal = GC.getGame().firstDeal(&loop); deal; deal = GC.getGame().nextDeal(&loop))
	{
		GAMETEXT.getDealString(s, *deal, (PlayerTypes)0);
		CvWidgetDataStruct data = { deal->getID(), 0, false, WIDGET_DEAL_KILL };
		CvDLLWidgetData::getInstance().parseHelp(s, data);
	}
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
		if (GET_PLAYER((PlayerTypes)i).getTeam() != team)
			GET_TEAM(team).meet(GET_PLAYER((PlayerTypes)i).getTeam(), false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->changeVisibilityCount(team, 1, NO_INVISIBLE, true);
	if (!GET_TEAM(team).isAtWar(rival().getTeam()))
		GET_TEAM(team).declareWar(rival().getTeam(), false, WARPLAN_TOTAL);
	GET_TEAM(team).changeWarWeariness(rival().getTeam(), 40000);
	GET_TEAM(rival().getTeam()).changeWarWeariness(team, 60000);
}

// Only the computer of the player who looks at a text creates it. If that changed the game, it would run out of sync.
static void lookAtEverything(const char* era, int turns, int seed, const TestEngine::GameRules& rules = TestEngine::GameRules(), std::function<void(const std::wstring&)> listener = NULL)
{
	SavedGame before, after;
	startGame(era, seed, ONE_CONTINENT, rules);
	playTurns(turns);
	TestEngine::onText(listener);
	seeEverythingAndStartWar();
	const HumanPlayer human(seed); // Many buttons only exist during the player's turn.
	calculateCityRanks(); // otherwise, the first text that needs them does it
	saveGame(before);
	int loop;
	TestEngine::UserInterface& user = TestEngine::userInterface();
	for (int more : {0, 1, 2, 3})
	{
		user.bugOptions = more;
		user.shift = user.alt = more == 1 || more == 2;
		user.ctrl = more == 2;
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
	TestEngine::onText(NULL);
	saveGame(after);
	checkEqual(before, after, "after looking at all texts");
	checkTexts();
}

TEST(texts_of_an_ancient_game) { lookAtEverything("ERA_ANCIENT", 40, 1); }
TEST(texts_of_a_renaissance_game) { lookAtEverything("ERA_RENAISSANCE", 10, 4); }
TEST(texts_of_a_modern_game) { lookAtEverything("ERA_MODERN", 6, 6); }

// The debug mode also shows what the AI thinks about a plot, a unit or a player, depending on the keys that are held down.
static void lookAtDebugTexts(const char* era, int turns, int seed)
{
	startGame(era, seed);
	playTurns(turns);
	seeEverythingAndStartWar();
	const HumanPlayer human(seed);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	user.cheats = true;
	GC.getGame().toggleDebugMode();
	CHECK(GC.getGame().isDebugMode());
	CvWStringBuffer s;
	for (int keys = 0; keys < 8; keys++)
	{
		user.shift = keys & 1;
		user.ctrl = (keys & 2) != 0;
		user.alt = (keys & 4) != 0;
		int emptyPlots = 0;
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (!plot->isCity() && !plot->isUnit() && emptyPlots++ % 40 != keys)
				continue;
			GAMETEXT.setPlotHelp(s, plot);
			GAMETEXT.setPlotListHelp(s, plot, false, false);
			if (plot->isCity())
				GAMETEXT.setCityBarHelp(s, plot->getPlotCity());
			s.clear();
		}
		int loop;
		user.city = GET_PLAYER((PlayerTypes)0).getCapitalCity();
		user.unit = GET_PLAYER((PlayerTypes)0).firstUnit(&loop);
		for (CvWidgetDataStruct button : allButtons())
			CvDLLWidgetData::getInstance().parseHelp(s, button);
		s.clear();
		createInfoTexts(false, user.city);
	}
	GC.getGame().toggleDebugMode();
	checkTexts();
}

TEST(debug_texts_of_a_renaissance_game) { lookAtDebugTexts("ERA_RENAISSANCE", 10, 4); }
TEST(debug_texts_of_a_modern_game) { lookAtDebugTexts("ERA_MODERN", 6, 6); }

static std::wstring plotText(CvPlot* plot)
{
	CvWStringBuffer text;
	GAMETEXT.setPlotHelp(text, plot);
	return text.getCString();
}

static std::string readable(const std::wstring& text)
{
	std::string result;
	for (wchar_t c : text)
		result += c == L'\n' ? '|' : c < 32 || c > 126 ? '?' : (char)c;
	return result;
}

// The active player has seen these plots, but doesn't see them now. Whatever others do there, the text stays the same.
TEST(texts_tell_nothing_new_about_plots_in_the_fog)
{
	std::map<std::string, int> tried;
	for (int seed = 1; seed <= 3; seed++)
	{
		startGame("ERA_RENAISSANCE", seed);
		playTurns(5);
		const HumanPlayer human(seed);
		const TeamTypes active = GC.getGame().getActiveTeam();
		for (int i = 1; i < 4; i++)
			GET_TEAM((TeamTypes)i).meet(active, false);
		const PlayerTypes other = (PlayerTypes)1;
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			CvPlot* plot = GC.getMap().plotByIndex(i);
			if (plot->isWater() || plot->isImpassable() || plot->isCity() || plot->isVisible(active, false))
				continue;
			if (i % 4 == 0) // Some already have something when the player sees them.
				for (const char* improvement : {"IMPROVEMENT_LUMBERMILL", "IMPROVEMENT_WORKSHOP", "IMPROVEMENT_FARM", "IMPROVEMENT_MINE"})
					if (plot->canHaveImprovement(type<ImprovementTypes>(improvement), other, true))
						plot->setImprovementType(type<ImprovementTypes>(improvement));
			plot->setRevealed(active, true, false, NO_TEAM, false);
			if (plot->getBonusType(active) == NO_BONUS && i % 5 != 0)
				continue;
			std::wstring before = plotText(plot);
			CHECK(!before.empty());
			const auto check = [&](const std::string& what)
			{
				const std::wstring after = plotText(plot);
				if (after != before)
					failTest(__FILE__, __LINE__, what + " is known: " + readable(before) + " -> " + readable(after));
				before = after;
				tried[what]++;
			};
			for (int improvement = 0; improvement < GC.getNumImprovementInfos(); improvement++)
				if (plot->canHaveImprovement((ImprovementTypes)improvement, other, true) && plot->getImprovementType() != improvement)
				{
					plot->setImprovementType((ImprovementTypes)improvement);
					check("an improvement");
				}
			plot->setImprovementType(NO_IMPROVEMENT);
			check("pillaging");
			for (const char* route : {"ROUTE_ROAD", "ROUTE_RAILROAD"})
			{
				plot->setRouteType(type<RouteTypes>(route), true);
				check("a road");
			}
			plot->setRouteType(NO_ROUTE, true);
			check("a lost road");
			CvUnit* unit = GET_PLAYER(other).initUnit(type<UnitTypes>("UNIT_WORKER"), plot->getX(), plot->getY());
			check("a unit");
			unit->kill(false);
			if (!plot->isOwned() && !plot->isAdjacentVisible(active, false)) // Borders next to visible land are visible.
			{
				plot->setOwner(other, false, false);
				check("a new owner");
				plot->setOwner(NO_PLAYER, false, false);
				check("a lost owner");
			}
		}
	}
	for (const char* what : {"an improvement", "pillaging", "a road", "a unit", "a new owner"})
		CHECK_USUAL(tried[what] > 10);
}

// Usually, a player and their team have the same number, which hides texts that confuse them (see also test_team_numbers).
static void compareTexts(const char* era, int turns, int seed, int members)
{
	if (getenv("SEED"))
		seed += atoi(getenv("SEED"));
	std::set<std::wstring> known;
	std::vector<const std::wstring*> usual;
	TestEngine::GameRules rules;
	rules.playersPerTeam = members;
	lookAtEverything(era, turns, seed, rules); // The DLL looks up some texts only once.
	lookAtEverything(era, turns, seed, rules, [&](const std::wstring& text) { usual.push_back(&*known.insert(text).first); });
	size_t next = 0;
	int differences = 0;
	rules.teamDistance = 3;
	lookAtEverything(era, turns, seed, rules, [&](const std::wstring& text)
	{
		if ((next >= usual.size() || *usual[next] != text) && differences++ < 5)
			failTest(__FILE__, __LINE__, "text " + std::to_string(next) + " depends on the number of the team: " + (next < usual.size() ? readable(*usual[next]) : "nothing") + " / " + readable(text));
		next++;
	});
	CHECK(usual.size() > 10000);
	CHECK_EQUAL(usual.size(), next);
}

TEST(texts_dont_depend_on_the_numbers_of_teams)
{
	compareTexts("ERA_RENAISSANCE", 10, 7, 1);
	compareTexts("ERA_MODERN", 6, 8, 2);
}

// The list of missions stays open while others play. Meanwhile, the tile of the spy can lose its owner.
TEST(a_spy_has_no_costs_where_nobody_lives)
{
	startGame("ERA_RENAISSANCE", 9);
	playTurns(3);
	const CvCity* city = GET_PLAYER((PlayerTypes)1).getCapitalCity();
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
	CvPlot* plot = plotDirection(city->getX(), city->getY(), DIRECTION_NORTH);
	CvUnit* spy = GET_PLAYER((PlayerTypes)0).initUnit(type<UnitTypes>("UNIT_SPY"), plot->getX(), plot->getY());
	TestEngine::userInterface().unit = spy;
	for (int owned = 1; owned >= 0; owned--)
	{
		plot->setOwner(owned ? (PlayerTypes)1 : NO_PLAYER, false, false);
		for (int i = 0; i < GC.getNumEspionageMissionInfos(); i++)
		{
			CvWidgetDataStruct data = {i, -1, false, WIDGET_HELP_ESPIONAGE_COST};
			if (GC.getEspionageMissionInfo((EspionageMissionTypes)i).isTwoPhases() || GC.getEspionageMissionInfo((EspionageMissionTypes)i).isPassive())
				continue;
			CvWStringBuffer text;
			CvDLLWidgetData::getInstance().parseHelp(text, data);
			CHECK_EQUAL(owned == 0, text.isEmpty());
		}
	}
	TestEngine::userInterface().unit = NULL;
}
