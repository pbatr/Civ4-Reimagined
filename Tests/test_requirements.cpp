#include "engine/HumanPlayer.h"
#include "CvGameTextMgr.h"

// The city screen shows some buildings and units that can't be built at the moment. Their text has to say what is missing.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static CvRandom dice;
static int upTo(int end) { return dice.get((unsigned short)end); }

static void changeSomething(CvPlayerAI& owner)
{
	const CivicTypes civic = (CivicTypes)upTo(GC.getNumCivicInfos());
	owner.setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
	GET_TEAM(owner.getTeam()).setHasTech((TechTypes)upTo(GC.getNumTechInfos()), true, owner.getID(), false, false);
	int loop;
	for (CvCity* city = owner.firstCity(&loop); city; city = owner.nextCity(&loop))
	{
		city->setHasReligion((ReligionTypes)upTo(GC.getNumReligionInfos()), upTo(2) == 0, false, false);
		city->changeFreeBonus((BonusTypes)upTo(GC.getNumBonusInfos()), 1);
		const BuildingTypes building = (BuildingTypes)upTo(GC.getNumBuildingInfos());
		if (city->canConstruct(building))
			city->setNumRealBuilding(building, 1);
	}
}

static void checkRequirements(const char* era, int turns, int seed)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startGame(era, seed, ISLANDS);
	playTurns(turns);
	dice.init(seed);
	std::map<std::string, int> silent, wrong;
	int buildings = 0, units = 0;
	for (int round = 0; round < 30; round++)
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& owner = player(i);
			if (!owner.isAlive())
				continue;
			changeSomething(owner);
			int loop;
			for (CvCity* city = owner.firstCity(&loop); city; city = owner.nextCity(&loop))
			{
				city->clearOrderQueue();
				for (int j = 0; j < GC.getNumBuildingInfos(); j++)
				{
					const BuildingTypes building = (BuildingTypes)j;
					const bool possible = city->canConstruct(building);
					if (!possible && !city->canConstruct(building, false, true))
						continue;
					CvWStringBuffer text, all;
					GAMETEXT.buildBuildingRequiresString(text, building, false, false, city);
					GAMETEXT.setBuildingHelp(all, building, false, false, false, city);
					const std::wstring help = all.getCString();
					const BuildingClassTypes buildingClass = (BuildingClassTypes)GC.getBuildingInfo(building).getBuildingClassType();
					const bool limit = help.find(L"WONDERS_PER_CITY") != std::wstring::npos || (isLimitedWonderClass(buildingClass) && owner.getBuildingClassMaking(buildingClass) > 0); // "0 left"
					if (possible && !text.isEmpty())
						wrong[GC.getBuildingInfo(building).getType()]++;
					if (!possible && text.isEmpty() && !limit)
						silent[GC.getBuildingInfo(building).getType()]++;
					buildings += !possible;
				}
				for (int j = 0; j < GC.getNumUnitInfos(); j++)
				{
					const UnitTypes unit = (UnitTypes)j;
					const bool possible = city->canTrain(unit);
					if (possible || !city->canTrain(unit, false, true))
						continue;
					CvWStringBuffer all;
					GAMETEXT.setUnitHelp(all, unit, false, false, false, city);
					const std::wstring help = all.getCString();
					if (help.find(L"Require") == std::wstring::npos && help.find(L"REQUIRE") == std::wstring::npos && help.find(L"COLOR_WARNING_TEXT") == std::wstring::npos && help.find(L"NO_NUKES") == std::wstring::npos)
						silent[GC.getUnitInfo(unit).getType()]++;
					units++;
				}
			}
		}
	CHECK(buildings > 100);
	CHECK(units > 100);
	for (const auto& item : silent)
		failTest(__FILE__, __LINE__, item.first + " can't be built, but the text doesn't say why (" + std::to_string(item.second) + " times)");
	for (const auto& item : wrong)
		failTest(__FILE__, __LINE__, item.first + " can be built, but the text says that something is missing (" + std::to_string(item.second) + " times)");
}

TEST(requirements_in_an_ancient_game) { checkRequirements("ERA_ANCIENT", 40, 3); }
TEST(requirements_in_a_medieval_game) { checkRequirements("ERA_MEDIEVAL", 15, 5); }
TEST(requirements_in_a_modern_game) { checkRequirements("ERA_MODERN", 5, 7); }

TEST(a_resource_in_foreign_borders_is_not_enough)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_INDUSTRIAL");
	player(0).found(8, 8);
	CvCity* city = player(0).getCapitalCity();
	const BuildingTypes ironWorks = type<BuildingTypes>("BUILDING_IRON_WORKS");
	CvPlot* mine = GC.getMap().plot(10, 9);
	mine->setBonusType(type<BonusTypes>("BONUS_IRON"));
	const auto missing = [&]
	{
		CvWStringBuffer text;
		GAMETEXT.buildBuildingRequiresString(text, ironWorks, false, false, city);
		return std::wstring(text.getCString()).find(L"TXT_KEY_BONUS_IRON in City Proximity") != std::wstring::npos;
	};
	for (const int owner : {1, 0, -1})
	{
		mine->setOwner((PlayerTypes)owner, false, false);
		CHECK_EQUAL(1, city->getNumBonusesInFatCross(type<BonusTypes>("BONUS_IRON")));
		CHECK_EQUAL(owner != 0, city->getNumBonusesInFatCross(type<BonusTypes>("BONUS_IRON"), false) == 0);
		CHECK_EQUAL(owner != 0, missing());
	}
}

static std::wstring requirements(CvCity* city, BuildingTypes building)
{
	CvWStringBuffer text;
	GAMETEXT.buildBuildingRequiresString(text, building, false, false, city);
	return text.getCString() ? text.getCString() : L"";
}

// Oxford University needs universities in half of the cities, and one in its own city.
TEST(a_city_without_a_university_says_so)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE");
	const BuildingTypes university = type<BuildingTypes>("BUILDING_UNIVERSITY"), oxford = type<BuildingTypes>("BUILDING_OXFORD_UNIVERSITY");
	std::vector<CvCity*> cities;
	for (int i = 0; i < 4; i++)
	{
		player(0).found(4 + 4 * (i % 2), 4 + 4 * (i / 2));
		cities.push_back(GC.getMap().plot(4 + 4 * (i % 2), 4 + 4 * (i / 2))->getPlotCity());
	}
	const std::wstring name = GC.getBuildingInfo(university).getTextKeyWide();
	CHECK(requirements(cities[0], oxford).find(name + L"[\\LINK] (0/2 Total)") != std::wstring::npos);
	cities[1]->setNumRealBuilding(university, 1);
	CHECK(requirements(cities[0], oxford).find(name + L"[\\LINK] (1/2 Total)") != std::wstring::npos);
	cities[2]->setNumRealBuilding(university, 1);
	CHECK(requirements(cities[0], oxford).find(L"/2 Total)") == std::wstring::npos);
	gDLL->addText("TXT_KEY_BUILDING_REQUIRES_STRING", L"needs %s1", L"", L"");
	CHECK(requirements(cities[0], oxford).find(L"needs " + name) != std::wstring::npos);
	CHECK(requirements(cities[1], oxford).find(L"needs " + name) == std::wstring::npos);
}
