#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// What the map shows for the selected unit or city: recommendations, ranges, city sites. Only one player sees it, so it must not change the game.

static TestEngine::UserInterface& user() { return TestEngine::userInterface(); }

static int updateMarkers()
{
	const int before = user().markedPlots;
	GC.getGame().updateColoredPlots();
	return user().markedPlots - before;
}

static void lookAtMarkers(const char* era, int turns, int seed)
{
	startGame(era, seed);
	playTurns(turns);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	CvPlot* capital = player.getCapitalCity()->plot();
	CvPlot* coast = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && !coast; i++)
		if (GC.getMap().plotByIndex(i)->isCoastalLand() == false && GC.getMap().plotByIndex(i)->isWater())
			coast = GC.getMap().plotByIndex(i);
	std::map<UnitTypes, int> marked;
	for (int type = 0; type < GC.getNumUnitInfos(); type++)
	{
		const CvUnitInfo& info = GC.getUnitInfo((UnitTypes)type);
		CvPlot* plot = info.getDomainType() == DOMAIN_SEA ? coast : capital;
		player.initUnit((UnitTypes)type, plot->getX(), plot->getY());
	}
	player.getCapitalCity()->setRallyPlot(capital);
	SavedGame before, after;
	saveGame(before);
	int loop, workers = 0, settlers = 0, aircraft = 0;
	for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
	{
		user().unit = unit;
		const int markers = updateMarkers();
		if (unit->AI_getUnitAIType() == UNITAI_WORKER)
			workers += markers;
		if (unit->isFound())
			settlers += markers;
		if (unit->getDomainType() == DOMAIN_AIR)
			aircraft += markers;
	}
	CHECK_USUAL(workers > 0);
	CHECK(settlers > 0);
	CHECK(aircraft > 0);
	user().unit = NULL;
	for (const bool map : {false, true})
	{
		user().shift = map; // the city is selected on the map, not in its own screen
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			user().city = city;
			CHECK(updateMarkers() > 0 || city != player.getCapitalCity());
		}
	}
	user().city = NULL;
	user().cheats = true;
	GC.getGame().toggleDebugMode();
	updateMarkers();
	GC.getGame().toggleDebugMode();
	user().cheats = false;
	user().advancedStart = true;
	updateMarkers();
	user().advancedStart = false;
	saveGame(after);
	checkEqual(before, after, "looking at the map");
}

TEST(map_markers_of_an_ancient_game) { lookAtMarkers("ERA_ANCIENT", 25, 4); }
TEST(map_markers_of_a_modern_game) { lookAtMarkers("ERA_MODERN", 5, 5); }

TEST(map_markers_of_a_blockade)
{
	startGame("ERA_RENAISSANCE", 6, ISLANDS);
	playTurns(3);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isWater() || plot->isLake())
			continue;
		plot->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
		CvUnit* ship = player.initUnit(type<UnitTypes>("UNIT_PRIVATEER"), plot->getX(), plot->getY());
		ship->setBlockading(true);
		CHECK(ship->isBlockading());
		user().unit = ship;
		CHECK(updateMarkers() > 5);
		return;
	}
	CHECK(false);
}

TEST(the_player_can_go_through_the_units_on_a_plot)
{
	startGame("ERA_MEDIEVAL", 7);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	CvPlot* plot = player.getStartingPlot();
	std::set<CvUnit*> units, seen;
	for (int i = 0; i < 5; i++)
		player.initUnit(type<UnitTypes>("UNIT_AXEMAN"), plot->getX(), plot->getY());
	for (int i = 0; i < plot->getNumUnits(); i++)
		units.insert(plot->getUnitByIndex(i));
	for (const bool forward : {true, false})
	{
		seen.clear();
		for (int i = 0; i < (int)units.size(); i++)
		{
			CHECK(GC.getGame().cyclePlotUnits(plot, forward, false, i + 1));
			CHECK(user().unit != NULL);
			seen.insert(user().unit);
		}
		CHECK_EQUAL((int)units.size(), (int)seen.size());
	}
	GC.getGame().cyclePlotUnits(plot, true, true, 0);
	GC.getGame().cyclePlotUnits(plot, true, false, -1);
}

TEST(minimized_popups_have_a_text)
{
	startGame("ERA_MEDIEVAL", 8);
	playTurns(3);
	const int city = GET_PLAYER((PlayerTypes)0).getCapitalCity()->getID();
	const CvPopupInfo popups[] = {
		CvPopupInfo(BUTTONPOPUP_CHOOSEPRODUCTION, city, ORDER_TRAIN, 3), CvPopupInfo(BUTTONPOPUP_CHOOSEPRODUCTION, city, ORDER_CONSTRUCT, 3),
		CvPopupInfo(BUTTONPOPUP_CHOOSEPRODUCTION, city, ORDER_CREATE, 0), CvPopupInfo(BUTTONPOPUP_CHOOSEPRODUCTION, city, NO_ORDER, -1),
		CvPopupInfo(BUTTONPOPUP_CHANGERELIGION, 1), CvPopupInfo(BUTTONPOPUP_CHOOSETECH, 1), CvPopupInfo(BUTTONPOPUP_CHOOSETECH, 0), CvPopupInfo(BUTTONPOPUP_CHANGECIVIC, 0, 2)};
	for (const CvPopupInfo& popup : popups)
	{
		CvWString text;
		GAMETEXT.setMinimizePopupHelp(text, popup);
		CHECK(!text.empty());
	}
	CHECK(TestEngine::textProblems().empty());
}
