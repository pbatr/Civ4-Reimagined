#include "Testing.h"
#include "CvDLLWidgetData.h"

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

static std::wstring help(MissionTypes mission)
{
	std::wstring result;
	for (int i = 0; i < GC.getNumActionInfos(); i++)
		if (GC.getActionInfo(i).getMissionType() == mission)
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
