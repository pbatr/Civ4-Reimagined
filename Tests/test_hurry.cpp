#include "engine/WholeGame.h"

// Paying with gold or people has to finish an order, whatever changes the price.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static int hurried[4] = {0, 0, 0, 0};

static void hurryOrder(CvCity& city, HurryTypes hurry, const std::string& what)
{
	CvPlayer& p = GET_PLAYER(city.getOwner());
	const int needed = city.getProductionNeeded();
	city.setPopulation(4 + GC.getASyncRand().get(20, "population"));
	city.setProduction(GC.getASyncRand().get(needed, "begun"));
	p.setGold(100000);
	if (!city.canHurry(hurry))
		return;
	const int gold = city.hurryGold(hurry), population = city.hurryPopulation(hurry), before = city.getPopulation();
	const std::string name = what + " with " + GC.getHurryInfo(hurry).getType() + ", " + std::to_string(city.productionLeft()) + " of " + std::to_string(needed) + " left, "
		+ std::to_string(gold) + " gold, " + std::to_string(population) + " people";
	if ((gold > 0) == (population > 0))
		failTest(__FILE__, __LINE__, name + ": wrong price");
	city.hurry(hurry);
	hurried[hurry]++;
	if (city.getProduction() < needed)
		failTest(__FILE__, __LINE__, name + ": not finished, has " + std::to_string(city.getProduction()));
	CHECK_EQUAL(100000 - gold, p.getGold());
	CHECK_EQUAL(before - population, city.getPopulation());
	city.changeHurryAngerTimer(-city.getHurryAngerTimer());
}

static void checkHurry(const char* era, int seed, const char* speed)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	startGame(era, seed);
	playTurns(3);
	GC.getInitCore().setGameSpeed((GameSpeedTypes)findType(speed));
	for (int i = 0; i < 4 * GC.getNumHurryInfos(); i++)
	{
		const HurryTypes hurry = (HurryTypes)(i / 4);
		CvCity* city = player(i % 4).getCapitalCity();
		player(i % 4).changeHurryCount(hurry, 1);
		for (int unit = 0; unit < GC.getNumUnitInfos(); unit++)
			if (city->canTrain((UnitTypes)unit))
			{
				city->clearOrderQueue();
				city->pushOrder(ORDER_TRAIN, unit, -1, false, false, false);
				hurryOrder(*city, hurry, GC.getUnitInfo((UnitTypes)unit).getType());
			}
		for (int building = 0; building < GC.getNumBuildingInfos(); building++)
			if (city->canConstruct((BuildingTypes)building))
			{
				city->clearOrderQueue();
				city->pushOrder(ORDER_CONSTRUCT, building, -1, false, false, false);
				hurryOrder(*city, hurry, GC.getBuildingInfo((BuildingTypes)building).getType());
			}
	}
}

TEST(hurrying_finishes_an_order)
{
	std::fill_n(hurried, 4, 0);
	checkHurry("ERA_ANCIENT", 1, "GAMESPEED_QUICK");
	checkHurry("ERA_MEDIEVAL", 2, "GAMESPEED_MARATHON");
	checkHurry("ERA_INDUSTRIAL", 3, "GAMESPEED_EPIC");
	checkHurry("ERA_FUTURE", 4, "GAMESPEED_NORMAL");
	for (int i = 0; i < 4; i++)
		CHECK(hurried[i] > 10);
}

// At faster speeds, the remaining time was rounded differently than the length of the anger, so that a new colosseum
// could make another citizen angry.
TEST(a_colosseum_never_causes_anger_about_hurrying)
{
	const BuildingTypes colosseum = type<BuildingTypes>("BUILDING_COLOSSEUM");
	CHECK(GC.getBuildingInfo(colosseum).getHurryAngerModifier() < 0);
	for (int speed = 0; speed < GC.getNumGameSpeedInfos(); speed++)
	{
		TestEngine::GameRules rules;
		rules.speed = GC.getGameSpeedInfo((GameSpeedTypes)speed).getType();
		TestEngine::newGame({"CIVILIZATION_FRANCE"}, "ERA_CLASSICAL", 20, 1, rules);
		CvCity* city = GET_PLAYER((PlayerTypes)0).initCity(5, 5, true, true);
		city->setPopulation(10);
		for (int turns = 1; turns < 100; turns++)
		{
			city->changeHurryAngerTimer(turns - city->getHurryAngerTimer());
			const int before = city->getHurryPercentAnger();
			city->setNumRealBuilding(colosseum, 1);
			CHECK_EQUAL(before, city->getHurryPercentAnger());
			city->setNumRealBuilding(colosseum, 0);
		}
	}
}
