// Do-nothing implementations of the interfaces that the game's .exe provides to the DLL.
// Generated once from the CvDLL*IFaceBase.h headers, which can't change because the .exe is fixed.
#pragma once
#include "CvGameCoreDLL.h"
#include "CvDLLEngineIFaceBase.h"
#include "CvDLLEntityIFaceBase.h"
#include "CvDLLEventReporterIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CvDLLFlagEntityIFaceBase.h"
#include "CvDLLIniParserIFaceBase.h"
#include "CvDLLInterfaceIFaceBase.h"
#include "CvDLLPlotBuilderIFaceBase.h"
#include "CvDLLPythonIFaceBase.h"
#include "CvDLLSymbolIFaceBase.h"
#include "CvDLLUtilityIFaceBase.h"
#include "CvDLLXMLIFaceBase.h"

class StubEngine : public CvDLLEngineIFaceBase
{
public:
	void cameraLookAt(NiPoint3 lookingPoint) override {}
	bool isCameraLocked() override { return {}; }
	void SetObeyEntityVisibleFlags(bool bObeyHide) override {}
	void AutoSave(bool bInitial) override {}
	void SaveReplay(PlayerTypes ePlayer) override {}
	void SaveGame(CvString& szFilename, SaveGameTypes eType) override {}
	void DoTurn() override {}
	void ClearMinimap() override {}
	byte GetLandscapePlotTerrainData(uint uiX, uint uiY, uint uiPointX, uint uiPointY) override { return {}; }
	byte GetLandscapePlotHeightData(uint uiX, uint uiY, uint uiPointX, uint uiPointY) override { return {}; }
	LoadType getLoadType() override { return {}; }
	void ClampToWorldCoords(NiPoint3* pPt3, float fOffset) override {}
	void SetCameraZoom(float zoom) override {}
	float GetUpdateRate() override { return {}; }
	bool SetUpdateRate(float fUpdateRate) override { return {}; }
	void toggleGlobeview() override {}
	bool isGlobeviewUp() override { return {}; }
	void toggleResourceLayer() override {}
	void toggleUnitLayer() override {}
	void setResourceLayer(bool bOn) override {}
	void MoveBaseTurnRight(float increment) override {}
	void MoveBaseTurnLeft(float increment) override {}
	void SetFlying(bool value) override {}
	void CycleFlyingMode(int displacement) override {}
	void SetMouseFlying(bool value) override {}
	void SetSatelliteMode(bool value) override {}
	void SetOrthoCamera(bool value) override {}
	bool GetFlying() override { return {}; }
	bool GetMouseFlying() override { return {}; }
	bool GetSatelliteMode() override { return {}; }
	bool GetOrthoCamera() override { return {}; }
	int InitGraphics() override { return {}; }
	void GetLandscapeDimensions(float &fWidth, float &fHeight) override {}
	void GetLandscapeGameDimensions(float &fWidth, float &fHeight) override {}
	uint GetGameCellSizeX() override { return {}; }
	uint GetGameCellSizeY() override { return {}; }
	float GetPointZSpacing() override { return {}; }
	float GetPointXYSpacing() override { return {}; }
	float GetPointXSpacing() override { return {}; }
	float GetPointYSpacing() override { return {}; }
	float GetHeightmapZ(const NiPoint3 &pt3, bool bClampAboveWater) override { return {}; }
	void LightenVisibility(uint) override {}
	void DarkenVisibility(uint) override {}
	void BlackenVisibility(uint) override {}
	void RebuildAllPlots() override {}
	void RebuildPlot(int plotX, int plotY, bool bRebuildHeights, bool bRebuildTextures) override {}
	void RebuildRiverPlotTile(int plotX, int plotY, bool bRebuildHeights, bool bRebuildTextures) override {}
	void RebuildTileArt(int plotX, int plotY) override {}
	void ForceTreeOffsets(int plotX, int plotY) override {}
	bool GetGridMode() override { return {}; }
	void SetGridMode(bool bVal) override {}
	void addColoredPlot(int plotX, int plotY, const NiColorA &color, PlotStyles plotStyle, PlotLandscapeLayers layer) override {}
	void clearColoredPlots(PlotLandscapeLayers layer) override {}
	void fillAreaBorderPlot(int plotX, int plotY, const NiColorA &color, AreaBorderLayers layer) override {}
	void clearAreaBorderPlots(AreaBorderLayers layer) override {}
	void updateFoundingBorder() override {}
	void addLandmark(CvPlot *plot, const wchar *caption) override {}
	void TriggerEffect(int iEffect, NiPoint3 pt3Point, float rotation) override {}
	void printProfileText() override {}
	void clearSigns() override {}
	CvPlot* pickPlot(int x, int y, NiPoint3& worldPoint) override { return {}; }
	void SetDirty(EngineDirtyBits eBit, bool bNewValue) override {}
	bool IsDirty(EngineDirtyBits eBit) override { return {}; }
	void PushFogOfWar(FogOfWarModeTypes eNewMode) override {}
	FogOfWarModeTypes PopFogOfWar() override { return {}; }
	void setFogOfWarFromStack() override {}
	void MarkBridgesDirty() override {}
	void AddLaunch(PlayerTypes playerType) override {}
	void AddGreatWall(CvCity *city) override {}
	void RemoveGreatWall(CvCity *city) override {}
	void MarkPlotTextureAsDirty(int plotX, int plotY) override {}
};

class StubEventReporter : public CvDLLEventReporterIFaceBase
{
public:
	void genericEvent(const char* szEventName, void* pythonArgs) override {}
	void mouseEvent(int evt, const POINT& ptCursor) override {}
	void kbdEvent(int evt, int key) override {}
	void gameEnd() override {}
	void beginGameTurn(int iGameTurn) override {}
	void endGameTurn(int iGameTurn) override {}
	void beginPlayerTurn(int iGameTurn, PlayerTypes) override {}
	void endPlayerTurn(int iGameTurn, PlayerTypes) override {}
	void firstContact(TeamTypes eTeamID1, TeamTypes eTeamID2) override {}
	void combatResult(CvUnit* pWinner, CvUnit* pLoser) override {}
	void improvementBuilt(int iImprovementType, int iX, int iY) override {}
	void improvementDestroyed(int iImprovementType, int iPlayer, int iX, int iY) override {}
	void routeBuilt(int RouteType, int iX, int iY) override {}
	void plotRevealed(CvPlot *pPlot, TeamTypes eTeam) override {}
	void plotFeatureRemoved(CvPlot *pPlot, FeatureTypes eFeature, CvCity* pCity) override {}
	void plotPicked(CvPlot *pPlot) override {}
	void nukeExplosion(CvPlot *pPlot, CvUnit* pNukeUnit) override {}
	void gotoPlotSet(CvPlot *pPlot, PlayerTypes ePlayer) override {}
	void cityBuilt(CvCity *pCity) override {}
	void cityRazed(CvCity *pCity, PlayerTypes ePlayer) override {}
	void cityAcquired(PlayerTypes eOldOwner, PlayerTypes ePlayer, CvCity* pCity, bool bConquest, bool bTrade) override {}
	void cityAcquiredAndKept(PlayerTypes ePlayer, CvCity* pCity) override {}
	void cityLost(CvCity *pCity) override {}
	void cultureExpansion(CvCity *pCity, PlayerTypes ePlayer) override {}
	void cityGrowth(CvCity *pCity, PlayerTypes ePlayer) override {}
	void cityDoTurn(CvCity *pCity, PlayerTypes ePlayer) override {}
	void cityBuildingUnit(CvCity* pCity, UnitTypes eUnitType) override {}
	void cityBuildingBuilding(CvCity* pCity, BuildingTypes eBuildingType) override {}
	void cityRename(CvCity* pCity) override {}
	void cityHurry(CvCity* pCity, HurryTypes eHurry) override {}
	void selectionGroupPushMission(CvSelectionGroup* pSelectionGroup, MissionTypes eMission) override {}
	void unitMove(CvPlot* pPlot, CvUnit* pUnit, CvPlot* pOldPlot) override {}
	void unitSetXY(CvPlot* pPlot, CvUnit* pUnit) override {}
	void unitCreated(CvUnit *pUnit) override {}
	void unitBuilt(CvCity *pCity, CvUnit *pUnit) override {}
	void unitKilled(CvUnit *pUnit, PlayerTypes eAttacker) override {}
	void unitLost(CvUnit *pUnit) override {}
	void unitPromoted(CvUnit *pUnit, PromotionTypes ePromotion) override {}
	void unitSelected(CvUnit *pUnit) override {}
	void unitRename(CvUnit* pUnit) override {}
	void unitPillage(CvUnit* pUnit, ImprovementTypes eImprovement, RouteTypes eRoute, PlayerTypes ePlayer) override {}
	void unitSpreadReligionAttempt(CvUnit* pUnit, ReligionTypes eReligion, bool bSuccess) override {}
	void unitGifted(CvUnit* pUnit, PlayerTypes eGiftingPlayer, CvPlot* pPlotLocation) override {}
	void unitBuildImprovement(CvUnit* pUnit, BuildTypes eBuild, bool bFinished) override {}
	void goodyReceived(PlayerTypes ePlayer, CvPlot *pGoodyPlot, CvUnit *pGoodyUnit, GoodyTypes eGoodyType) override {}
	void greatPersonBorn(CvUnit *pUnit, PlayerTypes ePlayer, CvCity *pCity) override {}
	void buildingBuilt(CvCity *pCity, BuildingTypes eBuilding) override {}
	void projectBuilt(CvCity *pCity, ProjectTypes eProject) override {}
	void techAcquired(TechTypes eType, TeamTypes eTeam, PlayerTypes ePlayer, bool bAnnounce) override {}
	void techSelected(TechTypes eTech, PlayerTypes ePlayer) override {}
	void religionFounded(ReligionTypes eType, PlayerTypes ePlayer) override {}
	void religionSpread(ReligionTypes eType, PlayerTypes ePlayer, CvCity* pSpreadCity) override {}
	void religionRemove(ReligionTypes eType, PlayerTypes ePlayer, CvCity* pSpreadCity) override {}
	void corporationFounded(CorporationTypes eType, PlayerTypes ePlayer) override {}
	void corporationSpread(CorporationTypes eType, PlayerTypes ePlayer, CvCity* pSpreadCity) override {}
	void corporationRemove(CorporationTypes eType, PlayerTypes ePlayer, CvCity* pSpreadCity) override {}
	void goldenAge(PlayerTypes ePlayer) override {}
	void endGoldenAge(PlayerTypes ePlayer) override {}
	void changeWar(bool bWar, TeamTypes eTeam, TeamTypes eOtherTeam) override {}
	void setPlayerAlive(PlayerTypes ePlayerID, bool bNewValue) override {}
	void playerChangeStateReligion(PlayerTypes ePlayerID, ReligionTypes eNewReligion, ReligionTypes eOldReligion) override {}
	void playerGoldTrade(PlayerTypes eFromPlayer, PlayerTypes eToPlayer, int iAmount) override {}
	void chat(char *szString) override {}
	void victory(TeamTypes eNewWinner, VictoryTypes eNewVictory) override {}
	void vassalState(TeamTypes eMaster, TeamTypes eVassal, bool bVassal) override {}
};

class StubFAStar : public CvDLLFAStarIFaceBase
{
public:
	FAStar* create() override { return {}; }
	void destroy(FAStar*& ptr, bool bSafeDelete) override {}
	bool GeneratePath(FAStar*, int iXstart, int iYstart, int iXdest, int iYdest, bool bCardinalOnly, int iInfo, bool bReuse) override { return {}; }
	void Initialize(FAStar*, int iColumns, int iRows, bool bWrapX, bool bWrapY, FAPointFunc DestValidFunc, FAHeuristic HeuristicFunc, FAStarFunc CostFunc, FAStarFunc ValidFunc, FAStarFunc NotifyChildFunc, FAStarFunc NotifyListFunc, void *pData) override {}
	void SetData(FAStar*, const void* pData) override {}
	FAStarNode * GetLastNode(FAStar*) override { return {}; }
	bool IsPathStart(FAStar*, int iX, int iY) override { return {}; }
	bool IsPathDest(FAStar*, int iX, int iY) override { return {}; }
	int GetStartX(FAStar*) override { return {}; }
	int GetStartY(FAStar*) override { return {}; }
	int GetDestX(FAStar*) override { return {}; }
	int GetDestY(FAStar*) override { return {}; }
	int GetInfo(FAStar*) override { return {}; }
	void ForceReset(FAStar*) override {}
};

class StubFlagEntity : public CvDLLFlagEntityIFaceBase
{
public:
	CvFlagEntity * create(PlayerTypes ePlayer) override { return {}; }
	PlayerTypes getPlayer(CvFlagEntity * pkFlag) const override { return {}; }
	CvPlot* getPlot(CvFlagEntity * pkFlag) const override { return {}; }
	void setPlot(CvFlagEntity * pkFlag, CvPlot * pkPlot, bool bOffset) override {}
	void updateUnitInfo(CvFlagEntity * pkFlag, const CvPlot * pkPlot, bool bOffset) override {}
	void updateGraphicEra(CvFlagEntity *pkFlag) override {}
	void destroy(CvFlagEntity*& pImp, bool bSafeDelete) override {}
};

class StubIniParser : public CvDLLIniParserIFaceBase
{
public:
	FIniParser* create(const char* szFile) override { return {}; }
	void destroy(FIniParser*& pParser, bool bSafeDelete) override {}
	bool SetGroupKey(FIniParser* pParser, const LPCTSTR pGroupKey) override { return {}; }
	bool GetKeyValue(FIniParser* pParser, const LPCTSTR szKey, bool *iValue) override { return {}; }
	bool GetKeyValue(FIniParser* pParser, const LPCTSTR szKey, short *iValue) override { return {}; }
	bool GetKeyValue(FIniParser* pParser, const LPCTSTR szKey, int *iValue) override { return {}; }
	bool GetKeyValue(FIniParser* pParser, const LPCTSTR szKey, float *fValue) override { return {}; }
	bool GetKeyValue(FIniParser* pParser, const LPCTSTR szKey, LPTSTR szValue) override { return {}; }
};

class StubInterface : public CvDLLInterfaceIFaceBase
{
public:
	void lookAtSelectionPlot(bool bRelease) override {}
	bool canHandleAction(int iAction, CvPlot* pPlot, bool bTestVisible) override { return {}; }
	bool canDoInterfaceMode(InterfaceModeTypes eInterfaceMode, CvSelectionGroup* pSelectionGroup) override { return {}; }
	CvPlot* getLookAtPlot() override { return {}; }
	CvPlot* getSelectionPlot() override { return {}; }
	CvUnit* getInterfacePlotUnit(const CvPlot* pPlot, int iIndex) override { return {}; }
	CvUnit* getSelectionUnit(int iIndex) override { return {}; }
	CvUnit* getHeadSelectedUnit() override { return {}; }
	void selectUnit(CvUnit* pUnit, bool bClear, bool bToggle, bool bSound) override {}
	void selectGroup(CvUnit* pUnit, bool bShift, bool bCtrl, bool bAlt) override {}
	void selectAll(CvPlot* pPlot) override {}
	bool removeFromSelectionList(CvUnit* pUnit) override { return {}; }
	void makeSelectionListDirty() override {}
	bool mirrorsSelectionGroup() override { return {}; }
	bool canSelectionListFound() override { return {}; }
	void bringToTop(CvPopup *pPopup) override {}
	bool isPopupUp() override { return {}; }
	bool isPopupQueued() override { return {}; }
	bool isDiploOrPopupWaiting() override { return {}; }
	CvUnit* getLastSelectedUnit() override { return {}; }
	void setLastSelectedUnit(CvUnit* pUnit) override {}
	void changePlotListColumn(int iChange) override {}
	CvPlot* getGotoPlot() override { return {}; }
	CvPlot* getSingleMoveGotoPlot() override { return {}; }
	CvPlot* getOriginalPlot() override { return {}; }
	void playGeneralSound(LPCTSTR pszSound, NiPoint3 vPos) override {}
	void playGeneralSound(int iSoundId, int iSoundType, NiPoint3 vPos) override {}
	void clearQueuedPopups() override {}
	CvSelectionGroup* getSelectionList() override { return {}; }
	void clearSelectionList() override {}
	void insertIntoSelectionList(CvUnit* pUnit, bool bClear, bool bToggle, bool bGroup, bool bSound, bool bMinimalChange) override {}
	void selectionListPostChange() override {}
	void selectionListPreChange() override {}
	int getSymbolID(int iSymbol) override { return {}; }
	CLLNode<IDInfo>* deleteSelectionListNode(CLLNode<IDInfo>* pNode) override { return {}; }
	CLLNode<IDInfo>* nextSelectionListNode(CLLNode<IDInfo>* pNode) override { return {}; }
	int getLengthSelectionList() override { return {}; }
	CLLNode<IDInfo>* headSelectionListNode() override { return {}; }
	void selectCity(CvCity* pNewValue, bool bTestProduction) override {}
	void selectLookAtCity(bool bAdd) override {}
	void addSelectedCity(CvCity* pNewValue, bool bToggle) override {}
	void clearSelectedCities() override {}
	bool isCitySelected(CvCity *pCity) override { return {}; }
	CvCity* getHeadSelectedCity() override { return {}; }
	bool isCitySelection() override { return {}; }
	CLLNode<IDInfo>* nextSelectedCitiesNode(CLLNode<IDInfo>* pNode) override { return {}; }
	CLLNode<IDInfo>* headSelectedCitiesNode() override { return {}; }
	void addMessage(PlayerTypes ePlayer, bool bForce, int iLength, CvWString szString, LPCTSTR pszSound, InterfaceMessageTypes eType, LPCSTR pszIcon, ColorTypes eFlashColor, int iFlashX, int iFlashY, bool bShowOffScreenArrows, bool bShowOnScreenArrows) override {}
	void addCombatMessage(PlayerTypes ePlayer, CvWString szString) override {}
	void addQuestMessage(PlayerTypes ePlayer, CvWString szString, int iQuestId) override {}
	void showMessage(CvTalkingHeadMessage& msg) override {}
	void flushTalkingHeadMessages() override {}
	void clearEventMessages() override {}
	void addPopup(CvPopupInfo* pInfo, PlayerTypes ePlayer, bool bImmediate, bool bFront) override {}
	void getDisplayedButtonPopups(CvPopupQueue& infos) override {}
	int getCycleSelectionCounter() override { return {}; }
	void setCycleSelectionCounter(int iNewValue) override {}
	void changeCycleSelectionCounter(int iChange) override {}
	int getEndTurnCounter() override { return {}; }
	void setEndTurnCounter(int iNewValue) override {}
	void changeEndTurnCounter(int iChange) override {}
	bool isCombatFocus() override { return {}; }
	void setCombatFocus(bool bNewValue) override {}
	void setDiploQueue(CvDiploParameters* pDiploParams, PlayerTypes ePlayer) override {}
	bool isDirty(InterfaceDirtyBits eDirtyItem) override { return {}; }
	void setDirty(InterfaceDirtyBits eDirtyItem, bool bNewValue) override {}
	void makeInterfaceDirty() override {}
	bool updateCursorType() override { return {}; }
	void updatePythonScreens() override {}
	void lookAt(NiPoint3 pt3Target, CameraLookAtTypes type, NiPoint3 attackDirection) override {}
	void centerCamera(CvUnit*) override {}
	void releaseLockedCamera() override {}
	bool isFocusedWidget() override { return {}; }
	bool isFocused() override { return {}; }
	bool isBareMapMode() override { return {}; }
	void toggleBareMapMode() override {}
	bool isShowYields() override { return {}; }
	void toggleYieldVisibleMode() override {}
	bool isScoresVisible() override { return {}; }
	void toggleScoresVisible() override {}
	bool isScoresMinimized() override { return {}; }
	void toggleScoresMinimized() override {}
	bool isNetStatsVisible() override { return {}; }
	int getOriginalPlotCount() override { return {}; }
	bool isCityScreenUp() override { return {}; }
	bool isEndTurnMessage() override { return {}; }
	void setInterfaceMode(InterfaceModeTypes eNewValue) override {}
	InterfaceModeTypes getInterfaceMode() override { return {}; }
	InterfaceVisibility getShowInterface() override { return {}; }
	CvPlot* getMouseOverPlot() override { return {}; }
	void setFlashing(PlayerTypes eWho, bool bFlashing) override {}
	bool isFlashing(PlayerTypes eWho) override { return {}; }
	void setDiplomacyLocked(bool bLocked) override {}
	bool isDiplomacyLocked() override { return {}; }
	void setMinimapColor(MinimapModeTypes eMinimapMode, int iX, int iY, ColorTypes eColor, float fAlpha) override {}
	unsigned char* getMinimapBaseTexture() const override { return {}; }
	void setEndTurnMessage(bool bNewValue) override {}
	bool isHasMovedUnit() override { return {}; }
	void setHasMovedUnit(bool bNewValue) override {}
	bool isForcePopup() override { return {}; }
	void setForcePopup(bool bNewValue) override {}
	void lookAtCityOffset(int iCity) override {}
	void toggleTurnLog() override {}
	void showTurnLog(ChatTargetTypes eTarget) override {}
	void dirtyTurnLog(PlayerTypes ePlayer) override {}
	int getPlotListColumn() override { return {}; }
	void verifyPlotListColumn() override {}
	int getPlotListOffset() override { return {}; }
	void unlockPopupHelp() override {}
	void showDetails(bool bPasswordOnly) override {}
	void showAdminDetails() override {}
	void toggleClockAlarm(bool bValue, int iHour, int iMin) override {}
	bool isClockAlarmOn() override { return {}; }
	void setScreenDying(int iPythonFileID, bool bDying) override {}
	bool isExitingToMainMenu() override { return {}; }
	void exitingToMainMenu(const char* szLoadFile) override {}
	void setWorldBuilder(bool bTurnOn) override {}
	int getFontLeftJustify() override { return {}; }
	int getFontRightJustify() override { return {}; }
	int getFontCenterJustify() override { return {}; }
	int getFontCenterVertically() override { return {}; }
	int getFontAdditive() override { return {}; }
	void popupSetHeaderString(CvPopup* pPopup, CvWString szText, uint uiFlags) override {}
	void popupSetBodyString(CvPopup* pPopup, CvWString szText, uint uiFlags, char *szName, CvWString szHelpText) override {}
	void popupLaunch(CvPopup* pPopup, bool bCreateOkButton, PopupStates bState, int iNumPixelScroll) override {}
	void popupSetPopupType(CvPopup* pPopup, PopupEventTypes ePopupType, LPCTSTR szArtFileName) override {}
	void popupSetStyle(CvPopup* pPopup, const char* styleId) override {}
	void popupAddDDS(CvPopup* pPopup, const char* szIconFilename, int iWidth, int iHeight, CvWString szHelpText) override {}
	void popupAddSeparator(CvPopup* pPopup, int iSpace) override {}
	void popupAddGenericButton(CvPopup* pPopup, CvWString szText, const char* szIcon, int iButtonId, WidgetTypes eWidgetType, int iData1, int iData2, bool bOption, PopupControlLayout ctrlLayout, unsigned int textJustifcation) override {}
	void popupCreateEditBox(CvPopup* pPopup, CvWString szDefaultString, WidgetTypes eWidgetType, CvWString szHelpText, int iGroup, PopupControlLayout ctrlLayout, unsigned int preferredCharWidth, unsigned int maxCharCount) override {}
	void popupEnableEditBox(CvPopup* pPopup, int iGroup, bool bEnable) override {}
	void popupCreateRadioButtons(CvPopup * pPopup, int iNumButtons, int iGroup, WidgetTypes eWidgetType, PopupControlLayout ctrlLayout) override {}
	void popupSetRadioButtonText(CvPopup * pPopup, int iRadioButtonID, CvWString szText, int iGroup, CvWString szHelpText) override {}
	void popupCreateCheckBoxes(CvPopup* pPopup, int iNumBoxes, int iGroup, WidgetTypes eWidgetType, PopupControlLayout ctrlLayout) override {}
	void popupSetCheckBoxText(CvPopup* pPopup, int iCheckBoxID, CvWString szText, int iGroup, CvWString szHelpText) override {}
	void popupSetCheckBoxState(CvPopup* pPopup, int iCheckBoxID, bool bChecked, int iGroup) override {}
	void popupSetAsCancelled(CvPopup* pPopup) override {}
	bool popupIsDying(CvPopup* pPopup) override { return {}; }
	void setCityTabSelectionRow(CityTabTypes eTabType) override {}
	bool noTechSplash() override { return {}; }
	bool isInAdvancedStart() const override { return {}; }
	void setInAdvancedStart(bool bAdvancedStart) override {}
	bool isSpaceshipScreenUp() const override { return {}; }
	bool isDebugMenuCreated() const override { return {}; }
	void setBusy(bool bBusy) override {}
	void getInterfaceScreenIdsForInput(std::vector<int>& aIds) override {}
	void doPing(int iX, int iY, PlayerTypes ePlayer) override {}
};

class StubPlotBuilder : public CvDLLPlotBuilderIFaceBase
{
public:
	void init(CvPlotBuilder*, CvPlot*) override {}
	CvPlotBuilder* create() override { return {}; }
};

class StubPython : public CvDLLPythonIFaceBase
{
public:
	bool isInitialized() override { return {}; }
	const char* getMapScriptModule() override { return {}; }
	PyObject* MakeFunctionArgs(void** args, int argc) override { return {}; }
	bool moduleExists(const char* moduleName, bool bLoadIfNecessary) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg, long* result) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg, CvString* result) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg, CvWString* result) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg, std::vector<byte>* pList) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg, std::vector<int> *pIntList) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg, int* pIntList, int* iListSize) override { return {}; }
	bool callFunction(const char* moduleName, const char* fxnName, void* fxnArg, std::vector<float> *pFloatList) override { return {}; }
	bool callPythonFunction(const char* szModName, const char* szFxnName, int iArg, long* result) override { return {}; }
	bool pythonUsingDefaultImpl() override { return {}; }
};

class StubSymbol : public CvDLLSymbolIFaceBase
{
public:
	void init(CvSymbol* , int iID, int iOffset, int iType, CvPlot* pPlot) override {}
	CvSymbol* createSymbol() override { return {}; }
	void destroy(CvSymbol*&, bool bSafeDelete) override {}
	void setAlpha(CvSymbol*, float fAlpha) override {}
	void setScale(CvSymbol*, float fScale) override {}
	void Hide(CvSymbol*, bool bHide) override {}
	bool IsHidden(CvSymbol*) override { return {}; }
	void updatePosition(CvSymbol*) override {}
	int getID(CvSymbol*) override { return {}; }
	SymbolTypes getSymbol(CvSymbol* pSym) override { return {}; }
	void setTypeYield(CvSymbol *, int iType, int count) override {}
};

class StubFeature : public CvDLLFeatureIFaceBase
{
public:
	CvFeature* createFeature() override { return {}; }
	void init(CvFeature*, int iID, int iOffset, int iType, CvPlot* pPlot) override {}
	FeatureTypes getFeature(CvFeature* pObj) override { return {}; }
	void setDummyVisibility(CvFeature *feature, const char *dummyTag, bool show) override {}
	void addDummyModel(CvFeature *feature, const char *dummyTag, const char *modelTag) override {}
	void setDummyTexture(CvFeature *feature, const char *dummyTag, const char *textureTag) override {}
	CvString pickDummyTag(CvFeature *feature, int mouseX, int mouseY) override { return {}; }
	void resetModel(CvFeature *feature) override {}
};

class StubRoute : public CvDLLRouteIFaceBase
{
public:
	CvRoute* createRoute() override { return {}; }
	void init(CvRoute*, int iID, int iOffset, int iType, CvPlot* pPlot) override {}
	RouteTypes getRoute(CvRoute* pObj) override { return {}; }
	int getConnectionMask(CvRoute* pObj) override { return {}; }
	void updateGraphicEra(CvRoute *pObj) override {}
};

class StubRiver : public CvDLLRiverIFaceBase
{
public:
	CvRiver* createRiver() override { return {}; }
	void init(CvRiver*, int iID, int iOffset, int iType, CvPlot* pPlot) override {}
};

class StubUtility : public CvDLLUtilityIFaceBase
{
public:
	CvDLLEntityIFaceBase* getEntityIFace() override { return {}; }
	CvDLLInterfaceIFaceBase* getInterfaceIFace() override { return {}; }
	CvDLLEngineIFaceBase* getEngineIFace() override { return {}; }
	CvDLLIniParserIFaceBase* getIniParserIFace() override { return {}; }
	CvDLLSymbolIFaceBase* getSymbolIFace() override { return {}; }
	CvDLLFeatureIFaceBase* getFeatureIFace() override { return {}; }
	CvDLLRouteIFaceBase* getRouteIFace() override { return {}; }
	CvDLLPlotBuilderIFaceBase* getPlotBuilderIFace() override { return {}; }
	CvDLLRiverIFaceBase* getRiverIFace() override { return {}; }
	CvDLLFAStarIFaceBase* getFAStarIFace() override { return {}; }
	CvDLLXmlIFaceBase* getXMLIFace() override { return {}; }
	CvDLLFlagEntityIFaceBase* getFlagEntityIFace() override { return {}; }
	CvDLLPythonIFaceBase* getPythonIFace() override { return {}; }
	void delMem(void *p) override {}
	void* newMem(size_t size) override { return {}; }
	void delMem(void *p, const char* pcFile, int iLine) override {}
	void* newMem(size_t size, const char* pcFile, int iLine) override { return {}; }
	void delMemArray(void *p, const char* pcFile, int iLine) override {}
	void* newMemArray(size_t size, const char* pcFile, int iLine) override { return {}; }
	void* reallocMem(void* a, unsigned int uiBytes, const char* pcFile, int iLine) override { return {}; }
	unsigned int memSize(void* a) override { return {}; }
	void clearVector(std::vector<int>& vec) override {}
	void clearVector(std::vector<byte>& vec) override {}
	void clearVector(std::vector<float>& vec) override {}
	int getAssignedNetworkID(int iPlayerID) override { return {}; }
	bool isConnected(int iNetID) override { return {}; }
	bool isGameActive() override { return {}; }
	int GetLocalNetworkID() override { return {}; }
	int GetSyncOOS(int iNetID) override { return {}; }
	int GetOptionsOOS(int iNetID) override { return {}; }
	int GetLastPing(int iNetID) override { return {}; }
	bool IsModem() override { return {}; }
	void SetModem(bool bModem) override {}
	void AcceptBuddy(const char * szName, int iRequestID) override {}
	void RejectBuddy(const char * szName, int iRequestID) override {}
	void messageControlLog(char* s) override {}
	int getChtLvl() override { return {}; }
	void setChtLvl(int iLevel) override {}
	bool GetWorldBuilderMode() override { return {}; }
	int getCurrentLanguage() const override { return {}; }
	void setCurrentLanguage(int iNewLanguage) override {}
	bool isModularXMLLoading() const override { return {}; }
	bool IsPitbossHost() const override { return {}; }
	CvString GetPitbossSmtpHost() const override { return {}; }
	CvWString GetPitbossSmtpLogin() const override { return {}; }
	CvWString GetPitbossSmtpPassword() const override { return {}; }
	CvString GetPitbossEmail() const override { return {}; }
	void sendMessageData(CvMessageData* pData) override {}
	void sendPlayerInfo(PlayerTypes eActivePlayer) override {}
	void sendGameInfo(const CvWString& szGameName, const CvWString& szAdminPassword) override {}
	void sendPlayerOption(PlayerOptionTypes eOption, bool bValue) override {}
	void sendChat(const CvWString& szChatString, ChatTargetTypes eTarget) override {}
	void sendPause(int iPauseID) override {}
	void sendMPRetire() override {}
	void sendToggleTradeMessage(PlayerTypes eWho, TradeableItems eItemType, int iData, int iOtherWho, bool bAIOffer, bool bSendToAll) override {}
	void sendClearTableMessage(PlayerTypes eWhoTradingWith) override {}
	void sendImplementDealMessage(PlayerTypes eOtherWho, CLinkList<TradeData>* pOurList, CLinkList<TradeData>* pTheirList) override {}
	void sendContactCiv(NetContactTypes eContactType, PlayerTypes eWho) override {}
	void sendOffer() override {}
	void sendDiploEvent(PlayerTypes eWhoTradingWith, DiploEventTypes eDiploEvent, int iData1, int iData2) override {}
	void sendRenegotiate(PlayerTypes eWhoTradingWith) override {}
	void sendRenegotiateThisItem(PlayerTypes ePlayer2, TradeableItems eItemType, int iData) override {}
	void sendExitTrade() override {}
	void sendKillDeal(int iDealID, bool bFromDiplomacy) override {}
	void sendDiplomacy(PlayerTypes ePlayer, CvDiploParameters* pParams) override {}
	void sendPopup(PlayerTypes ePlayer, CvPopupInfo* pInfo) override {}
	int getMillisecsPerTurn() override { return {}; }
	float getSecsPerTurn() override { return {}; }
	int getTurnsPerSecond() override { return {}; }
	int getTurnsPerMinute() override { return {}; }
	void openSlot(PlayerTypes eID) override {}
	void closeSlot(PlayerTypes eID) override {}
	CvWString getMapScriptName() override { return {}; }
	bool getTransferredMap() override { return {}; }
	bool isDescFileName(const char * szFileName) override { return {}; }
	bool isWBMapScript() override { return {}; }
	bool isWBMapNoPlayers() override { return {}; }
	bool pythonMapExists(const char * szMapName) override { return {}; }
	void stripSpecialCharacters(CvWString& szName) override {}
	void initGlobals() override {}
	void uninitGlobals() override {}
	void callUpdater() override {}
	bool Uncompress(byte** bufIn, unsigned long* bufLenIn, unsigned long maxBufLenOut, int offset) override { return {}; }
	bool Compress(byte** bufIn, unsigned long* bufLenIn, int offset) override { return {}; }
	void NiTextOut(const TCHAR* szText) override {}
	void MessageBox(const TCHAR* szText, const TCHAR* szCaption) override {}
	void SetDone(bool bDone) override {}
	bool GetDone() override { return {}; }
	bool GetAutorun() override { return {}; }
	void beginDiplomacy(CvDiploParameters* pDiploParams, PlayerTypes ePlayer) override {}
	void endDiplomacy() override {}
	bool isDiplomacy() override { return {}; }
	int getDiplomacyPlayer() override { return {}; }
	void updateDiplomacyAttitude(bool bForce) override {}
	bool isMPDiplomacy() override { return {}; }
	bool isMPDiplomacyScreenUp() override { return {}; }
	int getMPDiplomacyPlayer() override { return {}; }
	void beginMPDiplomacy(PlayerTypes eWhoTalkingTo, bool bRenegotiate, bool bSimultaneous) override {}
	void endMPDiplomacy() override {}
	bool getAudioDisabled() override { return {}; }
	int getAudioTagIndex(const TCHAR* szTag, int iScriptType) override { return {}; }
	void DoSound(int iScriptId) override {}
	void Do3DSound(int iScriptId, NiPoint3 vPosition) override {}
	FDataStreamBase* createFileStream() override { return {}; }
	void destroyDataStream(FDataStreamBase*& stream) override {}
	CvCacheObject* createGlobalTextCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createGlobalDefinesCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createTechInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createBuildingInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createUnitInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createLeaderHeadInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createCivilizationInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createPromotionInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createDiplomacyInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createEventInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createEventTriggerInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createCivicInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createHandicapInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createBonusInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	CvCacheObject* createImprovementInfoCacheObject(const TCHAR* szCacheFileName) override { return {}; }
	bool cacheRead(CvCacheObject* pCache, const TCHAR* szSourceFileName) override { return {}; }
	bool cacheWrite(CvCacheObject* pCache) override { return {}; }
	void destroyCache(CvCacheObject*& pCache) override {}
	bool fileManagerEnabled() override { return {}; }
	void logMsg(const TCHAR* pLogFileName, const TCHAR* pBuf, bool bWriteToConsole, bool bTimeStamp) override {}
	void logMemState(const char* msg) override {}
	int getSymbolID(int iID) override { return {}; }
	void setSymbolID(int iID, int iValue) override {}
	CvWString getText(CvWString szIDTag, ...) override { return {}; }
	CvWString getObjectText(CvWString szIDTag, uint uiForm, bool bNoSubs) override { return {}; }
	void addText(const TCHAR* szIDTag, const wchar* szString, const wchar* szGender, const wchar* szPlural) override {}
	uint getNumForms(CvWString szIDTag) override { return {}; }
	WorldSizeTypes getWorldSize() override { return {}; }
	uint getFrameCounter() const override { return {}; }
	bool altKey() override { return {}; }
	bool shiftKey() override { return {}; }
	bool ctrlKey() override { return {}; }
	bool scrollLock() override { return {}; }
	bool capsLock() override { return {}; }
	bool numLock() override { return {}; }
	void ProfilerBegin() override {}
	void ProfilerEnd() override {}
	void BeginSample(ProfileSample *pSample) override {}
	void EndSample(ProfileSample *pSample) override {}
	bool isGameInitializing() override { return {}; }
	void enumerateFiles(std::vector<CvString>& files, const char* szPattern) override {}
	void enumerateModuleFiles(std::vector<CvString>& aszFiles, const CvString& refcstrRootDirectory, const CvString& refcstrModularDirectory, const CvString& refcstrExtension, bool bSearchSubdirectories) override {}
	void SaveGame(SaveGameTypes eSaveGame) override {}
	void LoadGame() override {}
	int loadReplays(std::vector<CvReplayInfo*>& listReplays) override { return {}; }
	void QuickSave() override {}
	void QuickLoad() override {}
	void sendPbemTurn(PlayerTypes ePlayer) override {}
	void getPassword(PlayerTypes ePlayer) override {}
	bool getGraphicOption(GraphicOptionTypes eGraphicOption) override { return {}; }
	bool getPlayerOption(PlayerOptionTypes ePlayerOption) override { return {}; }
	int getMainMenu() override { return {}; }
	bool isFMPMgrHost() override { return {}; }
	bool isFMPMgrPublic() override { return {}; }
	void handleRetirement(PlayerTypes ePlayer) override {}
	PlayerTypes getFirstBadConnection() override { return {}; }
	int getConnState(PlayerTypes ePlayer) override { return {}; }
	bool ChangeINIKeyValue(const char* szGroupKey, const char* szKeyValue, const char* szOut) override { return {}; }
	char* md5String(char* szString) override { return {}; }
	const char* getModName(bool bFullPath) const override { return {}; }
	bool hasSkippedSaveChecksum() const override { return {}; }
	void reportStatistics() override {}
};

class StubXml : public CvDLLXmlIFaceBase
{
public:
	FXml* CreateFXml(FXmlSchemaCache* pSchemaCache) override { return {}; }
	void DestroyFXml(FXml*& xml) override {}
	void DestroyFXmlSchemaCache(FXmlSchemaCache*&) override {}
	FXmlSchemaCache* CreateFXmlSchemaCache() override { return {}; }
	bool LoadXml(FXml* xml, const TCHAR* pszXmlFile) override { return {}; }
	bool Validate(FXml* xml, TCHAR* pszError) override { return {}; }
	bool LocateNode(FXml* xml, const TCHAR* pszXmlNode) override { return {}; }
	bool LocateFirstSiblingNodeByTagName(FXml* xml, TCHAR* pszTagName) override { return {}; }
	bool LocateNextSiblingNodeByTagName(FXml* xml, TCHAR* pszTagName) override { return {}; }
	bool NextSibling(FXml* xml) override { return {}; }
	bool PrevSibling(FXml* xml) override { return {}; }
	bool SetToChild(FXml* xml) override { return {}; }
	bool SetToChildByTagName(FXml* xml, const TCHAR* szTagName) override { return {}; }
	bool SetToParent(FXml* xml) override { return {}; }
	bool AddChildNode(FXml* xml, TCHAR* pszNewNode) override { return {}; }
	bool AddSiblingNodeBefore(FXml* xml, TCHAR* pszNewNode) override { return {}; }
	bool AddSiblingNodeAfter(FXml* xml, TCHAR* pszNewNode) override { return {}; }
	bool WriteXml(FXml* xml, TCHAR* pszXmlFile) override { return {}; }
	bool SetInsertedNodeAttribute(FXml* xml, TCHAR* pszAttributeName, TCHAR* pszAttributeValue) override { return {}; }
	int GetLastNodeTextSize(FXml* xml) override { return {}; }
	bool GetLastNodeText(FXml* xml, TCHAR* pszText) override { return {}; }
	bool GetLastNodeValue(FXml* xml, std::string& pszText) override { return {}; }
	bool GetLastNodeValue(FXml* xml, std::wstring& pszText) override { return {}; }
	bool GetLastNodeValue(FXml* xml, char* pszText) override { return {}; }
	bool GetLastNodeValue(FXml* xml, wchar* pszText) override { return {}; }
	bool GetLastNodeValue(FXml* xml, bool* pbVal) override { return {}; }
	bool GetLastNodeValue(FXml* xml, int* piVal) override { return {}; }
	bool GetLastNodeValue(FXml* xml, float* pfVal) override { return {}; }
	bool GetLastNodeValue(FXml* xml, unsigned int* puiVal) override { return {}; }
	int GetInsertedNodeTextSize(FXml* xml) override { return {}; }
	bool GetInsertedNodeText(FXml* xml, TCHAR* pszText) override { return {}; }
	bool SetInsertedNodeText(FXml* xml, TCHAR* pszText) override { return {}; }
	bool GetLastLocatedNodeType(FXml* xml, TCHAR* pszType) override { return {}; }
	bool GetLastInsertedNodeType(FXml* xml, TCHAR* pszType) override { return {}; }
	bool IsLastLocatedNodeCommentNode(FXml* xml) override { return {}; }
	int NumOfElementsByTagName(FXml* xml, TCHAR* pszTagName) override { return {}; }
	int NumOfChildrenByTagName(FXml* xml, const TCHAR* pszTagName) override { return {}; }
	int GetNumSiblings(FXml* xml) override { return {}; }
	int GetNumChildren(FXml* xml) override { return {}; }
	bool GetLastLocatedNodeTagName(FXml* xml, TCHAR* pszTagName) override { return {}; }
	bool IsAllowXMLCaching() override { return {}; }
	void MapChildren(FXml*) override {}
};

// The graphics of units and cities, which the tests do not have
class StubEntity : public CvDLLEntityIFaceBase
{
public:
	void removeEntity(CvEntity*) override {}
	void addEntity(CvEntity*, uint uiEntAddFlags) override {}
	void setup(CvEntity*) override {}
	void setVisible(CvEntity*, bool) override {}
	void createCityEntity(CvCity*) override {}
	void createUnitEntity(CvUnit*) override {}
	void destroyEntity(CvEntity*&, bool bSafeDelete) override {}
	void updatePosition(CvEntity *gameEntity) override {}
	void setupFloodPlains(CvRiver *river) override {}
	bool IsSelected(const CvEntity*) const override { return {}; }
	void PlayAnimation(CvEntity*, AnimationTypes eAnim, float fSpeed, bool bQueue, int iLayer, float fStartPct, float fEndPct) override {}
	void StopAnimation(CvEntity*, AnimationTypes eAnim) override {}
	void StopAnimation(CvEntity * ) override {}
	void NotifyEntity(CvUnitEntity*, MissionTypes eMission) override {}
	void MoveTo(CvUnitEntity*, const CvPlot * pkPlot ) override {}
	void QueueMove(CvUnitEntity*, const CvPlot * pkPlot ) override {}
	void ExecuteMove(CvUnitEntity*, float fTimeToExecute, bool bCombat ) override {}
	void SetPosition(CvUnitEntity* pEntity, const CvPlot * pkPlot ) override {}
	void AddMission(const CvMissionDefinition* pDefinition) override {}
	void RemoveUnitFromBattle(CvUnit* pUnit) override {}
	void showPromotionGlow(CvUnitEntity* pEntity, bool show) override {}
	void updateEnemyGlow(CvUnitEntity* pEntity) override {}
	void updatePromotionLayers(CvUnitEntity* pEntity) override {}
	void updateGraphicEra(CvUnitEntity* pEntity, EraTypes eOldEra) override {}
	void SetSiegeTower(CvUnitEntity *pEntity, bool show) override {}
	bool GetSiegeTower(CvUnitEntity *pEntity) override { return {}; }
};
