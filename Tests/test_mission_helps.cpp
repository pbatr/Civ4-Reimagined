#include "Testing.h"
#include "CvDLLWidgetData.h"
#include "CvGameTextMgr.h"
#include <set>

// The help of the buttons for missions of a unit

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

static void start(const char* civilization = "CIVILIZATION_CHINA")
{
	TestEngine::newGame({civilization, "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	player(0).found(5, 5);
	player(1).found(12, 12);
	GET_TEAM((TeamTypes)0).meet((TeamTypes)1, false);
}

static CvUnit* create(const char* unit, int x, int y)
{
	CvUnit* result = player(0).initUnit(type<UnitTypes>(unit), x, y);
	TestEngine::userInterface().unit = result;
	return result;
}

static std::wstring help(MissionTypes mission, int missionData = -1)
{
	std::wstring result;
	for (int i = 0; i < GC.getNumActionInfos(); i++)
		if (GC.getActionInfo(i).getMissionType() == mission && (missionData == -1 || GC.getActionInfo(i).getMissionData() == missionData))
		{
			CvWStringBuffer text;
			CvWidgetDataStruct data = {i, 0, false, WIDGET_ACTION};
			CvDLLWidgetData::getInstance().parseHelp(text, data);
			result += text.getCString();
		}
	return result;
}

static bool has(const std::wstring& text, const std::wstring& part) { return text.find(part) != std::wstring::npos; }

static std::wstring text(const char* tag) { return gDLL->getText(tag).GetCString(); }
static std::wstring symbol(int number, CommerceTypes commerce) { return L"+" + std::to_wstring(number) + (wchar_t)GC.getCommerceInfo(commerce).getChar(); }

TEST(engineers_explain_what_they_can_hurry)
{
	start();
	CvCity* city = player(0).getCapitalCity();
	CvUnit* engineer = create("UNIT_ENGINEER", 5, 5);
	const std::wstring warning = text("TXT_KEY_ACTION_BUILDING_HURRY"), extra = text("TXT_KEY_ACTION_EXTRA_CONSTRUCTION"), finish = text("TXT_KEY_ACTION_FINISH_CONSTRUCTION");
	const ProjectTypes apollo = type<ProjectTypes>("PROJECT_APOLLO_PROGRAM");
	GET_TEAM((TeamTypes)0).setHasTech((TechTypes)GC.getProjectInfo(apollo).getTechPrereq(), true, (PlayerTypes)0, false, false);

	const BuildingTypes building = type<BuildingTypes>("BUILDING_BROADWAY");
	GET_TEAM((TeamTypes)0).setHasTech((TechTypes)GC.getBuildingInfo(building).getPrereqAndTech(), true, (PlayerTypes)0, false, false);

	city->pushOrder(ORDER_TRAIN, type<UnitTypes>("UNIT_WARRIOR"), UNITAI_ATTACK, false, false, false);
	CHECK(!engineer->canHurry(city->plot()));
	CHECK(has(help(MISSION_HURRY), warning));

	for (const bool project : {false, true})
	{
		city->clearOrderQueue();
		if (project)
			city->pushOrder(ORDER_CREATE, apollo, -1, false, false, false);
		else
			city->pushOrder(ORDER_CONSTRUCT, building, -1, false, false, false);
		CHECK_EQUAL(project, city->isProductionProject());
		CHECK_EQUAL(!project, city->isProductionBuilding());
		const int points = engineer->getHurryProduction(city->plot());
		CHECK(points > 50);
		for (const bool enough : {false, true})
		{
			if (!project && !enough)
				continue; // The engineer can pay for a whole building.
			city->setProduction(enough ? city->getProductionNeeded() - 50 : 0);
			CHECK(engineer->canHurry(city->plot()));
			CHECK_EQUAL(enough, city->productionLeft() <= points);
			CHECK(!has(help(MISSION_HURRY), warning));
			CHECK_EQUAL(!enough, has(help(MISSION_HURRY), extra));
			CHECK_EQUAL(enough, has(help(MISSION_HURRY), finish));
		}
	}
}

TEST(great_spies_show_their_points)
{
	start();
	const std::wstring foreign = text("TXT_KEY_ACTION_INFILTRATE_MISSION_FOREIGN");
	const std::wstring points = symbol(create("UNIT_GREAT_SPY", 5, 5)->getEspionagePoints(NULL), COMMERCE_ESPIONAGE);
	CHECK(has(help(MISSION_INFILTRATE), foreign));
	CHECK(!has(help(MISSION_INFILTRATE), points));
	CvUnit* spy = create("UNIT_GREAT_SPY", 12, 12);
	for (const int moves : {0, 1})
	{
		spy->changeMoves(moves);
		CHECK(spy->canInfiltrate(spy->plot()));
		CHECK(!has(help(MISSION_INFILTRATE), foreign));
		CHECK(has(help(MISSION_INFILTRATE), points));
	}
}

TEST(other_missions_show_what_they_bring)
{
	start();
	const std::wstring tooClose = text("TXT_KEY_ACTION_CANNOT_FOUND"), foreign = text("TXT_KEY_ACTION_TRADE_MISSION_FOREIGN");
	create("UNIT_SETTLER", 5, 6);
	CHECK(has(help(MISSION_FOUND), tooClose));
	create("UNIT_SETTLER", 16, 5);
	CHECK(!has(help(MISSION_FOUND), tooClose));

	create("UNIT_MERCHANT", 5, 5);
	CHECK(has(help(MISSION_TRADE), foreign));
	CvUnit* merchant = create("UNIT_MERCHANT", 12, 12);
	CHECK(!has(help(MISSION_TRADE), foreign));
	CHECK(has(help(MISSION_TRADE), symbol(merchant->getTradeGold(merchant->plot()), COMMERCE_GOLD)));

	CvUnit* artist = create("UNIT_ARTIST", 5, 5);
	CHECK(has(help(MISSION_GREAT_WORK), symbol(artist->getGreatWorkCulture(artist->plot()), COMMERCE_CULTURE)));

	start("CIVILIZATION_AZTEC");
	CvCity* city = player(0).getCapitalCity();
	CvUnit* captive = create("UNIT_AZTEC_CAPTIVE", 5, 5);
	const std::wstring culture = symbol(captive->getGreatWorkCulture(captive->plot()), COMMERCE_CULTURE);
	const std::wstring happy = std::wstring(L"+1") + (wchar_t)gDLL->getSymbolID(HAPPY_CHAR);
	CHECK(!has(help(MISSION_SACRIFICE), culture));
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_AZTEC_SACRIFICIAL_ALTAR"), 1);
	CHECK(has(help(MISSION_SACRIFICE), culture));
	CHECK(has(help(MISSION_SACRIFICE), symbol(GC.getDefineINT("UNIQUE_POWER_AZTEC"), COMMERCE_GOLD)));
	CHECK(has(help(MISSION_SACRIFICE), happy));
	city->setHappinessTimer(5);
	CHECK(!has(help(MISSION_SACRIFICE), happy)); // The city is already happy.
}

// Many units on a plot: the first ones have a line of their own, the others are counted by type and owner.
TEST(crowded_plots_list_every_unit_once)
{
	for (const int number : {10, 15, 16, 24, 60})
		for (const bool strongestIsLast : {false, true})
		{
			start();
			CvPlot* plot = at(8, 8);
			const UnitTypes types[] = {type<UnitTypes>("UNIT_ARCHER"), type<UnitTypes>("UNIT_WARRIOR"), type<UnitTypes>("UNIT_WORKER")};
			for (int i = 0; i < number; i++)
				player(i % 5 == 0).initUnit(types[i % 3], 8, 8);
			std::vector<CvUnit*> units;
			GC.getGame().getPlotUnits(plot, units);
			CHECK_EQUAL(number, (int)units.size());
			plot->setCenterUnit(strongestIsLast ? units.back() : units.front());
			CvWStringBuffer buffer;
			GAMETEXT.setPlotListHelp(buffer, plot, false, false);
			const std::wstring list = buffer.getCString();
			int listed = 0;
			for (const UnitTypes unit : types)
			{
				const std::wstring name = std::wstring(GC.getUnitInfo(unit).getDescription()) + L"</color>";
				for (size_t i = list.find(name); i != std::wstring::npos; i = list.find(name, i + 1))
				{
					const std::wstring rest = list.substr(i + name.size(), 10);
					listed += rest.compare(0, 2, L" (") == 0 ? std::stoi(rest.substr(2)) : 1;
				}
			}
			CHECK_EQUAL(number, listed);
		}
}

TEST(crowded_plots_show_the_average_strength)
{
	start();
	const UnitTypes archer = type<UnitTypes>("UNIT_ARCHER");
	for (int i = 0; i < 16; i++)
		player(0).initUnit(archer, 8, 8);
	for (int i = 0; i < 4; i++)
		player(1).initUnit(archer, 8, 8)->setDamage(i < 2 ? 50 : 0); // on average three quarters of the strength
	CvPlot* plot = at(8, 8);
	std::vector<CvUnit*> units;
	GC.getGame().getPlotUnits(plot, units);
	plot->setCenterUnit(units.front());
	CvWStringBuffer buffer;
	GAMETEXT.setPlotListHelp(buffer, plot, false, false);
	const int strength = GC.getUnitInfo(archer).getCombat() * 75;
	wchar_t expected[50];
	swprintf(expected, 50, L" (4) %d.%02d/%d", strength / 100, strength % 100, GC.getUnitInfo(archer).getCombat());
	CHECK(has(buffer.getCString(), expected));
	CHECK(has(buffer.getCString(), L" (1) " + std::to_wstring(GC.getUnitInfo(archer).getCombat())));
	CHECK(has(buffer.getCString(), player(1).getName()));
}

// Railroads are slower if the player has little coal. The help says so before the land is connected to the cities.
TEST(railroads_are_as_fast_as_their_help_says)
{
	start();
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getEra() <= type<EraTypes>("ERA_INDUSTRIAL"))
			GET_TEAM((TeamTypes)0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
	TestEngine::addText("TXT_KEY_ACTION_MOVEMENT_COST", L"[%d1 moves]");
	TestEngine::addText("TXT_KEY_ACTION_FLAT_MOVEMENT_COST", L"[%d1 moves]");
	CvCity* city = player(0).getCapitalCity();
	city->changeFreeBonus(type<BonusTypes>("BONUS_COAL"), 1);
	const RouteTypes railroad = type<RouteTypes>("ROUTE_RAILROAD");
	CvPlot* plots[] = {at(6, 6), at(6, 5)};
	for (CvPlot* plot : plots)
		plot->setFeatureType(NO_FEATURE);
	std::set<int> speeds;
	for (const int population : {1, 200, 250, 300})
	{
		city->setPopulation(population);
		player(0).updateBonusRatio(true);
		for (const char* route : {"", "ROUTE_ROAD"})
		{
			for (CvPlot* plot : plots)
				plot->setRouteType(*route ? type<RouteTypes>(route) : NO_ROUTE, true);
			CvUnit* worker = create("UNIT_WORKER", 6, 6);
			const std::wstring promise = help(MISSION_BUILD, type<BuildTypes>("BUILD_RAILROAD"));
			worker->kill(false);
			for (CvPlot* plot : plots)
				plot->setRouteType(railroad, true);
			CvUnit* soldier = player(0).initUnit(type<UnitTypes>("UNIT_INFANTRY"), 6, 6);
			CHECK_EQUAL(1, soldier->baseMoves());
			const int cost = plots[1]->movementCost(soldier, plots[0]), moves = (GC.getMOVE_DENOMINATOR() + cost - 1) / cost;
			soldier->kill(false);
			speeds.insert(moves);
			if (!has(promise, L"[" + std::to_wstring(moves) + L" moves]"))
				failTest(__FILE__, __LINE__, "with a population of " + std::to_string(population) + " and the route '" + route + "', the help doesn't promise " + std::to_string(moves) + " moves");
		}
	}
	CHECK(speeds.size() > 2);
}
