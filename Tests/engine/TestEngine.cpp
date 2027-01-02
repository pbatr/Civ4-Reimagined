#include "TestEngine.h"
#include "DealOrders.h"
#include "CvArtFileMgr.h"
#include "CvEventReporter.h"
#include "CvInfos.h"
#include "CvGameTextMgr.h"
#include "CvXMLLoadUtility.h"
#include "TestTexts.h"
#include "compat/fastar/FAStar.h"
#include <random>
#include <stdexcept>

namespace
{
	TestEngine::UserInterface user;
	std::set<std::string> conditions;

	class TestInterface : public StubInterface
	{
	public:
		int getLengthSelectionList() override { return user.unit ? 1 : 0; }
		void addMessage(PlayerTypes, bool, int, CvWString text, LPCTSTR, InterfaceMessageTypes, LPCSTR, ColorTypes, int, int, bool, bool) override
		{
			user.news.push_back(text.c_str());
		}
		CvSelectionGroup* getSelectionList() override { return user.unit ? user.unit->getGroup() : NULL; }
		CvUnit* getHeadSelectedUnit() override { return user.unit; }
		CvUnit* getSelectionUnit(int i) override { return i == 0 ? user.unit : NULL; }
		CvPlot* getSelectionPlot() override { return user.unit ? user.unit->plot() : NULL; }
		CvCity* getHeadSelectedCity() override { return user.city; }
		bool isCitySelected(CvCity* city) override { return city == user.city; }
		CLLNode<IDInfo>* headSelectedCitiesNode() override
		{
			cities.clear();
			if (user.city)
				cities.insertAtEnd(user.city->getIDInfo());
			return cities.head();
		}
		CLLNode<IDInfo>* nextSelectedCitiesNode(CLLNode<IDInfo>* node) override { return cities.next(node); }
		void clearSelectedCities() override { user.city = NULL; }
		CvUnit* getInterfacePlotUnit(const CvPlot* plot, int index) override { return plot ? plot->getUnitByIndex(index) : NULL; }
		bool isCityScreenUp() override { return user.city != NULL && !user.shift; }
		bool isInAdvancedStart() const override { return user.advancedStart; }
		bool canSelectionListFound() override { return user.unit && user.unit->canFound(user.unit->plot(), true); }
		void insertIntoSelectionList(CvUnit* unit, bool, bool, bool, bool, bool) override { user.unit = unit; }

		void selectUnit(CvUnit* unit, bool, bool, bool) override { user.unit = unit; }
		void selectCity(CvCity* city, bool) override { user.city = city; }
		void clearSelectionList() override { user.unit = NULL; }
		bool removeFromSelectionList(CvUnit* unit) override
		{
			const bool selected = user.unit == unit;
			if (selected)
				user.unit = NULL;
			return selected;
		}
		bool mirrorsSelectionGroup() override { return true; }
		CLLNode<IDInfo>* headSelectionListNode() override { return user.unit ? user.unit->getGroup()->headUnitNode() : NULL; }
		CLLNode<IDInfo>* nextSelectionListNode(CLLNode<IDInfo>* node) override { return user.unit->getGroup()->nextUnitNode(node); }
		bool canHandleAction(int action, CvPlot* plot, bool testVisible) override { return GC.getGame().canHandleAction(action, plot, testVisible); }
		bool canDoInterfaceMode(InterfaceModeTypes mode, CvSelectionGroup* group) override { return mode != NO_INTERFACEMODE && group && group->canDoInterfaceMode(mode); }
		void setInterfaceMode(InterfaceModeTypes mode) override { user.mode = mode; }
		InterfaceModeTypes getInterfaceMode() override { return user.mode; }
		void addPopup(CvPopupInfo* info, PlayerTypes player, bool, bool front) override
		{
			std::unique_ptr<CvPopupInfo> popup(info);
			if (!user.plays || (player != NO_PLAYER && player != GC.getGame().getActivePlayer()))
				return;
			if (front)
				user.popups.push_front(std::move(popup));
			else
				user.popups.push_back(std::move(popup));
		}
		void popupAddGenericButton(CvPopup*, CvWString text, const char*, int id, WidgetTypes, int, int, bool, PopupControlLayout, unsigned int) override
		{
			user.buttons.push_back(id);
			user.buttonTexts.push_back(text.GetCString());
		}
		void popupCreateRadioButtons(CvPopup*, int count, int, WidgetTypes, PopupControlLayout) override { for (int i = 0; i < count; i++) user.buttons.push_back(i); }

	private:
		CLinkList<IDInfo> cities;
	};

	class TestEntity : public StubEntity
	{
	public:
		// The DLL never looks into an entity, so the unit itself is good enough.
		void createUnitEntity(CvUnit* unit) override { unit->setEntity(reinterpret_cast<CvEntity*>(unit)); }
		void destroyEntity(CvEntity*& entity, bool) override { entity = NULL; }
		bool IsSelected(const CvEntity* entity) const override
		{
			const CvUnit* unit = reinterpret_cast<const CvUnit*>(entity);
			return unit && user.unit && (unit == user.unit || (unit->getOwner() == user.unit->getOwner() && unit->getGroupID() == user.unit->getGroupID()));
		}
	};

	class TestMapView : public StubEngine
	{
	public:
		void addColoredPlot(int, int, const NiColorA&, PlotStyles, PlotLandscapeLayers) override { user.markedPlots++; }
		void fillAreaBorderPlot(int, int, const NiColorA&, AreaBorderLayers) override { user.markedPlots++; }
	};

	// The DLL doesn't set these results itself, it relies on the answer from Python.
	class TestPython : public StubPython
	{
	public:
		using StubPython::callFunction;
		PyObject* MakeFunctionArgs(void** args, int count) override
		{
			arguments.assign(args, args + count);
			return NULL;
		}
		bool callFunction(const char*, const char* functionName, void*) override
		{
			return functionName && TestEngine::mapScript && TestEngine::mapScript(functionName);
		}
		bool callFunction(const char* moduleName, const char* functionName, void*, long* result) override
		{
			const std::string function = functionName ? functionName : "";
			if (function == "calculateScore")
				*result = score((int)(intptr_t)arguments[0], arguments[1] != NULL, arguments[2] != NULL);
			if (function == "doCityCaptureGold")
				*result = captureGold(*(CyCity*)arguments[0]);
			if (function == "getExtraCost" || function == "AI_chooseProduction" || function == "AI_unitUpdate")
				*result = 0;
			if (moduleName && std::string(moduleName) == PYRandomEventModule)
				*result = conditions.count(function);
			// These are the answers of BugGameUtils.py.
			if (function == "canRazeCity" || function == "citiesDestroyFeatures" || function == "canPickPlot")
				*result = 1;
			// The original CvGameUtils.py, which the mod still uses: Nobody wins in the first turns, while others still look for a place for their first city.
			if (function == "isVictoryTest")
				*result = GC.getGame().getElapsedGameTurns() > 10;
			if (function == "getOptionBOOL")
				*result = user.bugOptions && !(user.bugOptions == 2 && ++user.bugQuestions % 5 == 0);
			if (function == "getOptionINT")
				*result = user.bugOptions;
			return false;
		}

	private:
		std::vector<void*> arguments;

		// Like getScoreComponent in the mod's CvUtil.py
		static int part(int value, int start, int most, const char* factor, bool exponential, bool final, bool victory)
		{
			CvGame& game = GC.getGame();
			if (game.getEstimateEndTurn() == 0)
				return 0;
			double highest = most;
			if (final && victory)
			{
				const double time = (double)game.getGameTurn() / game.getEstimateEndTurn();
				highest = exponential && start != 0 ? start * pow((double)(most / start), time) : start + time * (most - start);
			}
			const double free = GC.getDefineINT("SCORE_FREE_PERCENT") * highest / 100;
			double result = GC.getDefineINT(factor);
			if (free + highest != 0)
				result = floor(result * (value + free) / (free + highest));
			if (victory)
				result = (100 + GC.getDefineINT("SCORE_VICTORY_PERCENT")) * result / 100;
			if (final)
				result = (100 + GC.getDefineINT("SCORE_HANDICAP_PERCENT_OFFSET") + game.getHandicapType() * GC.getDefineINT("SCORE_HANDICAP_PERCENT_PER")) * result / 100;
			return (int)result;
		}

		// These two follow the game's CvGameUtils.py.
		static int score(int id, bool final, bool victory)
		{
			CvGame& game = GC.getGame();
			const CvPlayer& player = GET_PLAYER((PlayerTypes)id);
			return part(player.getPopScore(), game.getInitPopulation(), game.getMaxPopulation(), "SCORE_POPULATION_FACTOR", true, final, victory)
				+ part(player.getLandScore(), game.getInitLand(), game.getMaxLand(), "SCORE_LAND_FACTOR", true, final, victory)
				+ part(player.getTechScore(), game.getInitTech(), game.getMaxTech(), "SCORE_TECH_FACTOR", true, final, victory)
				+ part(player.getWondersScore(), game.getInitWonders(), game.getMaxWonders(), "SCORE_WONDER_FACTOR", false, final, victory);
		}

		static int captureGold(CyCity& city)
		{
			CvGame& game = GC.getGame();
			int gold = GC.getDefineINT("BASE_CAPTURE_GOLD") + city.getPopulation() * GC.getDefineINT("CAPTURE_GOLD_PER_POPULATION");
			gold += game.getSorenRandNum(GC.getDefineINT("CAPTURE_GOLD_RAND1"), "Capture Gold 1");
			gold += game.getSorenRandNum(GC.getDefineINT("CAPTURE_GOLD_RAND2"), "Capture Gold 2");
			const int turns = GC.getDefineINT("CAPTURE_GOLD_MAX_TURNS");
			return turns > 0 ? gold * range(game.getGameTurn() - city.getGameTurnAcquired(), 0, turns) / turns : gold;
		}
	};

	// Everything that isn't overridden here does nothing and returns 0, false or "".
	class TestUtility : public StubUtility
	{
	public:
		TestXml xml;
		TestTexts texts;
		std::vector<std::string> messages;
		std::function<void(const char*)> logListener;
		std::function<void(const std::wstring&)> textListener;

		CvDLLEntityIFaceBase* getEntityIFace() override { return &entity; }
		CvDLLInterfaceIFaceBase* getInterfaceIFace() override { return &interface_; }
		CvDLLEngineIFaceBase* getEngineIFace() override { return &engine; }
		CvDLLIniParserIFaceBase* getIniParserIFace() override { return &iniParser; }
		CvDLLSymbolIFaceBase* getSymbolIFace() override { return &symbol; }
		CvDLLFeatureIFaceBase* getFeatureIFace() override { return &feature; }
		CvDLLRouteIFaceBase* getRouteIFace() override { return &route; }
		CvDLLPlotBuilderIFaceBase* getPlotBuilderIFace() override { return &plotBuilder; }
		CvDLLRiverIFaceBase* getRiverIFace() override { return &river; }
		CvDLLFAStarIFaceBase* getFAStarIFace() override { return &fastar; }
		CvDLLXmlIFaceBase* getXMLIFace() override { return &xml; }
		CvDLLFlagEntityIFaceBase* getFlagEntityIFace() override { return &flagEntity; }
		CvDLLPythonIFaceBase* getPythonIFace() override { return &python; }

		void beginDiplomacy(CvDiploParameters* contact, PlayerTypes toPlayer) override
		{
			std::unique_ptr<CvDiploParameters> owned(contact);
			if (user.plays && toPlayer == GC.getGame().getActivePlayer())
				user.contacts.push_back(std::move(owned));
		}

		void* newMem(size_t size) override { return malloc(size); }
		void* newMem(size_t size, const char*, int) override { return malloc(size); }
		void* newMemArray(size_t size, const char*, int) override { return malloc(size); }
		void* reallocMem(void* p, unsigned int size, const char*, int) override { return realloc(p, size); }
		void delMem(void* p) override { free(p); }
		void delMem(void* p, const char*, int) override { free(p); }
		void delMemArray(void* p, const char*, int) override { free(p); }
		void clearVector(std::vector<int>& vec) override { vec.clear(); }
		void clearVector(std::vector<byte>& vec) override { vec.clear(); }
		void clearVector(std::vector<float>& vec) override { vec.clear(); }

		void initGlobals() override
		{
			GC.setPathFinder(fastar.create());
			GC.setInterfacePathFinder(fastar.create());
			GC.setStepFinder(fastar.create());
			GC.setRouteFinder(fastar.create());
			GC.setBorderFinder(fastar.create());
			GC.setAreaFinder(fastar.create());
			GC.setPlotGroupFinder(fastar.create());
		}

		bool cacheWrite(CvCacheObject*) override { return true; }
		bool fileManagerEnabled() override { return true; }
		void MessageBox(const TCHAR* text, const TCHAR*) override { messages.push_back(text); }
		void logMsg(const TCHAR*, const TCHAR* text, bool, bool) override { if (logListener) logListener(text); }
		void sendMessageData(CvMessageData* message) override
		{
			std::unique_ptr<CvMessageData> order(message);
			if (user.plays)
				user.orders.push_back(std::move(order));
		}
		void sendImplementDealMessage(PlayerTypes otherPlayer, CLinkList<TradeData>* ourList, CLinkList<TradeData>* theirList) override
		{
			sendMessageData(new SignDeal(GC.getGame().getActivePlayer(), otherPlayer, ourList, theirList));
		}
		void sendKillDeal(int deal, bool) override { sendMessageData(new CancelDeal(deal)); }
		bool getGraphicOption(GraphicOptionTypes) override { return true; }
		int getChtLvl() override { return user.cheats ? 1 : 0; }
		bool isDiplomacy() override { return user.diplomacy != NO_PLAYER; }
		int getDiplomacyPlayer() override { return user.diplomacy; }
		int getTurnsPerMinute() override { return 240; }
		bool shiftKey() override { return user.shift; }
		bool ctrlKey() override { return user.ctrl; }
		bool altKey() override { return user.alt; }
		int getSymbolID(int symbol) override { return 0x2300 + symbol; }
		void addText(const TCHAR* tag, const wchar* text, const wchar*, const wchar*) override { texts.add(tag, text); }
		void enumerateFiles(std::vector<CvString>& files, const char* pattern) override { xml.enumerateFiles(files, pattern); }
		CvWString getText(CvWString tag, ...) override
		{
			va_list args;
			va_start(args, tag);
			const std::wstring result = texts.format(tag.c_str(), args);
			va_end(args);
			if (textListener)
				textListener(result);
			return result.c_str();
		}
		CvWString getObjectText(CvWString tag, uint, bool) override { return getText(tag); }
		uint getNumForms(CvWString) override { return 1; }

	private:
		TestEntity entity;
		TestInterface interface_;
		TestMapView engine;
		StubIniParser iniParser;
		StubSymbol symbol;
		StubFeature feature;
		StubRoute route;
		StubPlotBuilder plotBuilder;
		StubRiver river;
		oc4::host::PathFinder fastar;
		StubFlagEntity flagEntity;
		TestPython python;
	};

	// Never destroyed: the DLL's own globals still use it while the program exits.
	TestUtility& utility = *new TestUtility;

	void require(bool ok, const char* step)
	{
		if (!ok)
			throw std::runtime_error(std::string(step) + " failed");
	}
}

int findType(const char* name)
{
	const int result = GC.getInfoTypeForString(name, true);
	if (result == -1)
		throw std::runtime_error(std::string("unknown type ") + name);
	return result;
}

TestEngine::UserInterface& TestEngine::userInterface() { return user; }
std::function<bool(const std::string&)> TestEngine::mapScript;
std::set<std::string>& TestEngine::fulfilledConditions() { return conditions; }

void TestEngine::selectSomething()
{
	CvPlayer& player = GET_PLAYER(GC.getGame().getActivePlayer());
	const int turn = GC.getGame().getGameTurn();
	int loop, i = 0;
	user.unit = NULL;
	user.city = NULL;
	for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
		if (i++ <= turn % std::max(1, player.getNumUnits()))
			user.unit = unit;
	i = 0;
	for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		if (i++ <= turn % std::max(1, player.getNumCities()))
			user.city = city;
	user.shift = turn % 2; // without the city screen
}
void TestEngine::onLog(std::function<void(const char*)> listener) { utility.logListener = listener; }
void TestEngine::onText(std::function<void(const std::wstring&)> listener) { utility.textListener = listener; }
const std::vector<std::string>& TestEngine::messages() { return utility.messages; }
void TestEngine::addText(const char* tag, const wchar_t* text) { utility.texts.add(tag, text); }
const std::set<std::string>& TestEngine::textProblems() { return utility.texts.problems; }
const std::set<std::string>& TestEngine::missingXmlFiles() { return utility.xml.missingFiles; }

// Same order as in the game
void TestEngine::loadMod(const std::vector<std::string>& xmlFolders)
{
	for (const std::string& folder : xmlFolders)
		utility.xml.addFolder(folder);

	GC.setDLLIFace(&utility);
	GC.init();
	ARTFILEMGR.Init();

	CvXMLLoadUtility loader;
	require(loader.SetGlobalDefines(), "SetGlobalDefines");
	require(loader.LoadGlobalText(), "LoadGlobalText");
	require(loader.SetGlobalTypes(), "SetGlobalTypes");
	require(loader.LoadBasicInfos(), "LoadBasicInfos");
	require(loader.SetGlobalArtDefines(), "SetGlobalArtDefines");
	ARTFILEMGR.buildArtFileInfoMaps();
	require(loader.LoadPreMenuGlobals(), "LoadPreMenuGlobals");
	require(loader.SetPostGlobalsGlobalDefines(), "SetPostGlobalsGlobalDefines");
	require(loader.LoadPostMenuGlobals(), "LoadPostMenuGlobals");
	GAMETEXT.assignFontIds(0x2100, 25);
}

TestEngine::GameRules TestEngine::GameRules::random(int seed)
{
	std::mt19937 generator(seed); // the game's own generator would give similar rules for similar seeds
	const auto random = [&](int limit) { return (int)(generator() % limit); };
	GameRules rules;
	rules.speed = GC.getGameSpeedInfo((GameSpeedTypes)random(GC.getNumGameSpeedInfos())).getType();
	rules.handicap = GC.getHandicapInfo((HandicapTypes)random(GC.getNumHandicapInfos())).getType();
	rules.worldSize = GC.getWorldInfo((WorldSizeTypes)random(GC.getNumWorldInfos())).getType();
	rules.leader = random(3);
	const int frequency = 2 + random(5);
	for (int i = 0; i < NUM_GAMEOPTION_TYPES; i++)
	{
		if (i == GAMEOPTION_ADVANCED_START) // has its own tests
			continue;
		if (random(frequency) == 0)
			rules.options.push_back((GameOptionTypes)i);
	}
	rules.wrapsX = random(4) != 0;
	rules.wrapsY = random(4) == 0;
	return rules;
}

std::string TestEngine::GameRules::describe() const
{
	std::string text = std::string(speed) + " " + handicap + " " + worldSize + " leader " + std::to_string(leader) + (wrapsX ? " wraps X" : "") + (wrapsY ? " wraps Y" : "");
	for (GameOptionTypes option : options)
		text += std::string(" ") + GC.getGameOptionInfo(option).getType();
	return text;
}

void TestEngine::newGame(const std::vector<const char*>& civilizations, const char* startEra, int mapSize, int seed, const GameRules& chosenRules)
{
	GameRules rules = chosenRules;
	if (getenv("ALL_RULES"))
	{
		rules = GameRules::random(atoi(getenv("ALL_RULES")));
		rules.options.erase(std::remove(rules.options.begin(), rules.options.end(), GAMEOPTION_ONE_CITY_CHALLENGE), rules.options.end()); // most tests need several cities
	}
	if (getenv("TEAMS")) // players in each team, for every test
		rules.playersPerTeam = std::max(1, atoi(getenv("TEAMS")));
	if (getenv("TEAM_DISTANCE"))
		rules.teamDistance = std::max(1, atoi(getenv("TEAM_DISTANCE")));
	if (const char* wraps = getenv("WRAPS")) // "X", "Y" or "XY": for every test
	{
		rules.wrapsX = strchr(wraps, 'X') != NULL;
		rules.wrapsY = strchr(wraps, 'Y') != NULL;
	}
	CvInitCore& initCore = GC.getInitCore();
	user = UserInterface();
	conditions.clear();
	mapScript = nullptr;
	for (int i = 0; i < MAX_PLAYERS; i++)
		GET_PLAYER((PlayerTypes)i).reset((PlayerTypes)i);
	for (int i = 0; i < MAX_TEAMS; i++)
		GET_TEAM((TeamTypes)i).reset((TeamTypes)i);

	initCore.init(GAMEMODE_NORMAL);
	initCore.setType(GAME_SP_NEW);
	initCore.setWorldSize(type<WorldSizeTypes>(rules.worldSize));
	initCore.setClimate((ClimateTypes)GC.getDefineINT("STANDARD_CLIMATE"));
	initCore.setSeaLevel((SeaLevelTypes)GC.getDefineINT("STANDARD_SEALEVEL"));
	initCore.setEra(type<EraTypes>(startEra));
	initCore.setGameSpeed(type<GameSpeedTypes>(rules.speed));
	for (GameOptionTypes option : rules.options)
		initCore.setOption(option, true);
	initCore.resetAdvancedStartPoints(); // The original does this in the menu.
	initCore.setCalendar((CalendarTypes)GC.getDefineINT("STANDARD_CALENDAR"));
	initCore.setSyncRandSeed(seed);
	initCore.setMapRandSeed(seed);

	for (size_t i = 0; i < civilizations.size(); i++)
	{
		const PlayerTypes player = (PlayerTypes)(i * rules.playerDistance);
		const CivilizationTypes civilization = type<CivilizationTypes>(civilizations[i]);
		initCore.setCiv(player, civilization);
		std::vector<LeaderHeadTypes> leaders;
		for (int leader = 0; leader < GC.getNumLeaderHeadInfos(); leader++)
			if (GC.getCivilizationInfo(civilization).isLeaders(leader))
				leaders.push_back((LeaderHeadTypes)leader);
		initCore.setLeader(player, leaders[rules.leader % leaders.size()]);
		initCore.setTeam(player, (TeamTypes)(i / rules.playersPerTeam * rules.teamDistance));
		initCore.setHandicap(player, i == 0 && !rules.onlyAI ? type<HandicapTypes>(rules.handicap) : (HandicapTypes)GC.getDefineINT("AI_HANDICAP"));
		initCore.setColor(player, (PlayerColorTypes)GC.getCivilizationInfo(civilization).getDefaultPlayerColor());
		initCore.setSlotStatus(player, i == 0 ? SS_TAKEN : SS_COMPUTER);
	}
	initCore.setCiv(BARBARIAN_PLAYER, (CivilizationTypes)GC.getDefineINT("BARBARIAN_CIVILIZATION"));
	initCore.setLeader(BARBARIAN_PLAYER, (LeaderHeadTypes)GC.getDefineINT("BARBARIAN_LEADER"));
	initCore.setTeam(BARBARIAN_PLAYER, BARBARIAN_TEAM);
	initCore.setHandicap(BARBARIAN_PLAYER, (HandicapTypes)GC.getDefineINT("BARBARIAN_HANDICAP"));
	initCore.setColor(BARBARIAN_PLAYER, (PlayerColorTypes)GC.getCivilizationInfo(initCore.getCiv(BARBARIAN_PLAYER)).getDefaultPlayerColor());
	initCore.setSlotStatus(BARBARIAN_PLAYER, SS_COMPUTER);
	initCore.setActivePlayer((PlayerTypes)0);

	CvEventReporter::getInstance().resetStatistics();
	GC.getGame().init(type<HandicapTypes>(rules.handicap));
	CvMapInitData mapData(rules.width ? rules.width : mapSize, rules.height ? rules.height : mapSize, 90, -90, rules.wrapsX, rules.wrapsY);
	GC.getMap().init(&mapData);
	for (int i = 0; i < MAX_TEAMS; i++)
		GET_TEAM((TeamTypes)i).init((TeamTypes)i);
	for (int i = 0; i < MAX_PLAYERS; i++)
		GET_PLAYER((PlayerTypes)i).init((PlayerTypes)i);
	GC.getGame().initDiplomacy();

	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		const bool water = plot->getY() == 0;
		plot->setPlotType(water ? PLOT_OCEAN : PLOT_LAND, false, false);
		plot->setTerrainType(type<TerrainTypes>(water ? "TERRAIN_COAST" : "TERRAIN_GRASS"), false, false);
	}
	GC.getMap().recalculateAreas();
	GC.getGame().initScoreCalculation();
	GC.getGame().setFinalInitialized(true);
}
