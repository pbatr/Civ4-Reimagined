#include "TestEngine.h"
#include "CvArtFileMgr.h"
#include "CvEventReporter.h"
#include "CvInfos.h"
#include "CvGameTextMgr.h"
#include "CvXMLLoadUtility.h"
#include "TestTexts.h"
#include "compat/fastar/FAStar.h"
#include <stdexcept>

namespace
{
	TestEngine::UserInterface user;

	class TestInterface : public StubInterface
	{
	public:
		int getLengthSelectionList() override { return user.unit ? 1 : 0; }
		CvSelectionGroup* getSelectionList() override { return user.unit ? user.unit->getGroup() : NULL; }
		CvUnit* getHeadSelectedUnit() override { return user.unit; }
		CvUnit* getSelectionUnit(int i) override { return i == 0 ? user.unit : NULL; }
		CvPlot* getSelectionPlot() override { return user.unit ? user.unit->plot() : NULL; }
		CvCity* getHeadSelectedCity() override { return user.city; }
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
		void popupAddGenericButton(CvPopup*, CvWString, const char*, int id, WidgetTypes, int, int, bool, PopupControlLayout, unsigned int) override { user.buttons.push_back(id); }
		void popupCreateRadioButtons(CvPopup*, int count, int, WidgetTypes, PopupControlLayout) override { for (int i = 0; i < count; i++) user.buttons.push_back(i); }

	private:
		CLinkList<IDInfo> cities;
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
		bool callFunction(const char* moduleName, const char* functionName, void*, long* result) override
		{
			const std::string function = functionName ? functionName : "";
			if (function == "getExtraCost" || function == "AI_chooseProduction" || function == "AI_unitUpdate"
				|| (moduleName && std::string(moduleName) == PYRandomEventModule))
				*result = 0;
			// These are the answers of BugGameUtils.py.
			if (function == "canRazeCity" || function == "citiesDestroyFeatures" || function == "canPickPlot")
				*result = 1;
			if (function == "getOptionBOOL" || function == "getOptionINT")
				*result = user.bugOptions ? 1 : 0;
			return false;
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
			return result.c_str();
		}
		CvWString getObjectText(CvWString tag, uint, bool) override { return getText(tag); }
		uint getNumForms(CvWString) override { return 1; }

	private:
		CvDLLEntityIFaceBase entity;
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
const std::vector<std::string>& TestEngine::messages() { return utility.messages; }
const std::set<std::string>& TestEngine::textProblems() { return utility.texts.problems; }
const std::set<std::string>& TestEngine::missingXmlFiles() { return utility.xml.missingFiles; }
void TestEngine::onLog(std::function<void(const char*)> listener) { utility.logListener = listener; }

static std::map<std::string, int>& asserts() { static std::map<std::string, int> all; return all; }
const std::map<std::string, int>& TestEngine::failedAsserts() { return asserts(); }
void reportAssert(const char* file, int line, const char* condition)
{
	const char* name = strrchr(file, '/');
	if (name && !strcmp(name, "/CvDLLEntityIFaceBase.h"))
		return; // There are no graphics in the tests.
	asserts()[std::string(name ? name + 1 : file) + ":" + std::to_string(line) + ": " + condition]++;
}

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

void TestEngine::newGame(const std::vector<const char*>& civilizations, const char* startEra, int mapSize, int seed)
{
	CvInitCore& initCore = GC.getInitCore();
	user = UserInterface();
	for (int i = 0; i < MAX_PLAYERS; i++)
		GET_PLAYER((PlayerTypes)i).reset((PlayerTypes)i);
	for (int i = 0; i < MAX_TEAMS; i++)
		GET_TEAM((TeamTypes)i).reset((TeamTypes)i);

	initCore.init(GAMEMODE_NORMAL);
	initCore.setType(GAME_SP_NEW);
	initCore.setWorldSize(type<WorldSizeTypes>("WORLDSIZE_STANDARD"));
	initCore.setClimate((ClimateTypes)GC.getDefineINT("STANDARD_CLIMATE"));
	initCore.setSeaLevel((SeaLevelTypes)GC.getDefineINT("STANDARD_SEALEVEL"));
	initCore.setEra(type<EraTypes>(startEra));
	initCore.setGameSpeed(type<GameSpeedTypes>("GAMESPEED_NORMAL"));
	initCore.setCalendar((CalendarTypes)GC.getDefineINT("STANDARD_CALENDAR"));
	initCore.setSyncRandSeed(seed);
	initCore.setMapRandSeed(seed);

	for (size_t i = 0; i < civilizations.size(); i++)
	{
		const PlayerTypes player = (PlayerTypes)i;
		const CivilizationTypes civilization = type<CivilizationTypes>(civilizations[i]);
		initCore.setCiv(player, civilization);
		for (int leader = GC.getNumLeaderHeadInfos() - 1; leader >= 0; leader--)
			if (GC.getCivilizationInfo(civilization).isLeaders(leader))
				initCore.setLeader(player, (LeaderHeadTypes)leader);
		initCore.setTeam(player, (TeamTypes)i);
		initCore.setHandicap(player, type<HandicapTypes>("HANDICAP_NOBLE"));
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
	GC.getGame().init(type<HandicapTypes>("HANDICAP_NOBLE"));
	CvMapInitData mapData(mapSize, mapSize);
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
	GC.getGame().setFinalInitialized(true);
}
