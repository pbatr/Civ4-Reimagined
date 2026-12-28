#include "TestEngine.h"
#include "CvArtFileMgr.h"
#include "CvInfos.h"
#include "CvXMLLoadUtility.h"
#include "compat/fastar/FAStar.h"
#include <stdexcept>

namespace
{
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
			return false;
		}
	};

	// Everything that isn't overridden here does nothing and returns 0, false or "".
	class TestUtility : public StubUtility
	{
	public:
		TestXml xml;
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
		CvWString getText(CvWString tag, ...) override { return tag; }
		CvWString getObjectText(CvWString tag, uint, bool) override { return tag; }
		uint getNumForms(CvWString) override { return 1; }

	private:
		CvDLLEntityIFaceBase entity;
		StubInterface interface_;
		StubEngine engine;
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

const std::vector<std::string>& TestEngine::messages() { return utility.messages; }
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
	require(loader.SetGlobalTypes(), "SetGlobalTypes");
	require(loader.LoadBasicInfos(), "LoadBasicInfos");
	require(loader.SetGlobalArtDefines(), "SetGlobalArtDefines");
	ARTFILEMGR.buildArtFileInfoMaps();
	require(loader.LoadPreMenuGlobals(), "LoadPreMenuGlobals");
	require(loader.SetPostGlobalsGlobalDefines(), "SetPostGlobalsGlobalDefines");
	require(loader.LoadPostMenuGlobals(), "LoadPostMenuGlobals");
}

void TestEngine::newGame(const std::vector<const char*>& civilizations, const char* startEra, int mapSize, int seed)
{
	CvInitCore& initCore = GC.getInitCore();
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
	initCore.setSlotStatus(BARBARIAN_PLAYER, SS_COMPUTER);
	initCore.setActivePlayer((PlayerTypes)0);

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
