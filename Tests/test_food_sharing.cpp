// Breadbaskets stop growing and send their surplus food to cultural centers.
#include "Testing.h"
#include "engine/MemoryStream.h"
#include "CvCityAI.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct FoodSharing : CvPlayer
{
	using CvPlayer::doFoodSharing;
};
static void shareFood(int turns = 1)
{
	for (int i = 0; i < turns; i++)
		(static_cast<CvPlayer&>(player(0)).*&FoodSharing::doFoodSharing)();
}

static void startGame() { TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}); }

// Food that is left each turn
static void setSurplus(CvCity* city, int food)
{
	city->changeBaseYieldRate(YIELD_FOOD, food - city->foodDifference(false, true));
	CHECK_EQUAL(food, city->foodDifference(false, true));
}

// All cities are in one row, so that a road connects them.
static CvCity* foundCity(int x, int food, int culture = 0, int owner = 0)
{
	player(owner).found(x, 10);
	CvCity* city = GC.getMap().plot(x, 10)->getPlotCity();
	if (city == NULL)
		throw std::runtime_error("no city was founded");
	city->setPopulation(3);
	city->changeExtraHappiness(20);
	city->changeExtraHealth(20);
	city->setCulture((PlayerTypes)owner, culture, true, true);
	setSurplus(city, food);
	return city;
}

static void buildRoad(int from, int to)
{
	for (int x = from; x <= to; x++)
		GC.getMap().plot(x, 10)->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	for (int x = from; x <= to; x++)
		GC.getMap().plot(x, 10)->setOwner((PlayerTypes)0, false, false);
	player(0).updatePlotGroups();
}

static EmphasizeTypes breadbasketButton()
{
	for (int i = 0; i < GC.getNumEmphasizeInfos(); i++)
		if (GC.getEmphasizeInfo((EmphasizeTypes)i).isAvoidGrowth())
			return (EmphasizeTypes)i;
	throw std::runtime_error("no button for breadbaskets");
}

static void clickBreadbasket(CvCity* city, bool on = true) { city->doTask(TASK_SET_EMPHASIZE, breadbasketButton(), -1, on); }
static void makeBreadbasket(CvCity* city)
{
	const int surplus = city->foodDifference(false, true);
	clickBreadbasket(city);
	setSurplus(city, surplus); // The citizens may have moved to other plots.
}
static void giveTech(const char* tech) { GET_TEAM(player(0).getTeam()).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)0, false, false); }

static const int REFINED = 600, INFLUENTIAL = 6000;

TEST(breadbaskets_feed_a_cultural_center)
{
	startGame();
	CvCity* center = foundCity(5, 1, REFINED);
	CvCity* breadbasket = foundCity(10, 9);
	buildRoad(5, 10);
	shareFood();
	CHECK_EQUAL(0, center->getSharedFood()); // nobody has the role yet
	makeBreadbasket(breadbasket);
	CHECK(breadbasket->isBreadbasket());
	shareFood();
	CHECK_EQUAL(2, center->getSharedFood()); // imports grow slowly
	CHECK_EQUAL(-3, breadbasket->getSharedFood()); // 80% arrive
	shareFood(3);
	CHECK_EQUAL(4, center->getSharedFood()); // the limit of a refined city
	CHECK_EQUAL(-5, breadbasket->getSharedFood());
	CHECK_EQUAL(1 + 4, center->foodDifference(false, true));
	CHECK_EQUAL(9 - 5, breadbasket->foodDifference(false, true));
}

TEST(breadbaskets_only_send_what_they_have)
{
	startGame();
	CvCity* center = foundCity(5, 1, INFLUENTIAL);
	CvCity* breadbasket = foundCity(10, 3);
	buildRoad(5, 10);
	makeBreadbasket(breadbasket);
	shareFood(5);
	CHECK_EQUAL(-3, breadbasket->getSharedFood());
	CHECK_EQUAL(2, center->getSharedFood()); // 2.4 rounded
	CHECK_EQUAL(0, breadbasket->foodDifference(false, true));
}

TEST(breadbaskets_do_not_grow)
{
	startGame();
	CvCity* center = foundCity(5, 1, REFINED);
	CvCity* breadbasket = foundCity(10, 9);
	buildRoad(5, 10);
	makeBreadbasket(breadbasket);
	breadbasket->setFood(breadbasket->growthThreshold());
	const int before = breadbasket->getPopulation();
	breadbasket->doTurn();
	CHECK_EQUAL(before, breadbasket->getPopulation());
	CHECK(!center->isBreadbasket());
}

TEST(the_governor_of_a_breadbasket_works_for_food)
{
	startGame();
	foundCity(5, 1, REFINED);
	CvCity* breadbasket = foundCity(10, 2);
	buildRoad(5, 10);
	// Mines with much production next to farms with much food
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
	{
		CvPlot* plot = breadbasket->getCityIndexPlot(i);
		if (plot->getY() < 10)
			plot->setPlotType(PLOT_HILLS, true, true);
		if (plot->getY() != 10)
			plot->setImprovementType(type<ImprovementTypes>(plot->isHills() ? "IMPROVEMENT_MINE" : "IMPROVEMENT_FARM"));
		plot->setIrrigated(!plot->isHills());
	}
	breadbasket->setCitizensAutomated(true);
	breadbasket->AI_assignWorkingPlots();
	const int before = breadbasket->getYieldRate(YIELD_FOOD);
	clickBreadbasket(breadbasket);
	CHECK(breadbasket->getBreadbasketFoodValue() > 0);
	int farms = 0;
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
		farms += breadbasket->isWorkingPlot(i) && breadbasket->getCityIndexPlot(i)->getImprovementType() == type<ImprovementTypes>("IMPROVEMENT_FARM");
	CHECK_EQUAL(breadbasket->getPopulation(), farms);
	CHECK(breadbasket->getYieldRate(YIELD_FOOD) >= before);
}

TEST(the_center_with_the_most_culture_eats_first)
{
	startGame();
	CvCity* small = foundCity(5, 1, REFINED);
	CvCity* breadbasket = foundCity(9, 7);
	CvCity* big = foundCity(13, 1, INFLUENTIAL);
	buildRoad(5, 13);
	makeBreadbasket(breadbasket);
	shareFood(6);
	CHECK_EQUAL(-7, breadbasket->getSharedFood());
	CHECK_EQUAL(6, big->getSharedFood()); // 5.74 of 7, below its limit of 8
	CHECK_EQUAL(0, small->getSharedFood());
}

TEST(food_needs_a_connection)
{
	startGame();
	CvCity* center = foundCity(5, 1, REFINED);
	CvCity* breadbasket = foundCity(10, 9);
	CHECK(!player(0).canTransportFood(breadbasket, center));
	makeBreadbasket(breadbasket);
	shareFood(2);
	CHECK_EQUAL(0, center->getSharedFood());
	CHECK_EQUAL(0, breadbasket->getSharedFood());
	CHECK_EQUAL(0, breadbasket->getBreadbasketFoodValue());
	buildRoad(5, 10);
	CHECK(player(0).canTransportFood(breadbasket, center));
}

TEST(technologies_extend_the_range_and_reduce_the_losses)
{
	startGame();
	const auto check = [](int range, int near, int far)
	{
		CHECK_EQUAL(range, std::min(100, player(0).getFoodTransportRange()));
		CHECK_EQUAL(near, player(0).getFoodTransportPercent(1));
		CHECK_EQUAL(far, player(0).getFoodTransportPercent(6));
	};
	check(6, 88, 78);
	giveTech("TECH_ENGINEERING");
	check(9, 91, 86);
	giveTech("TECH_RAILROAD");
	check(100, 95, 95);
	giveTech("TECH_REFRIGERATION");
	check(100, 100, 100);
	CHECK_EQUAL(0, 100 - player(0).getFoodTransportPercent(50));
}

TEST(lost_imports_shrink_slowly)
{
	startGame();
	CvCity* center = foundCity(5, 1, INFLUENTIAL);
	CvCity* breadbasket = foundCity(10, 12);
	buildRoad(5, 10);
	makeBreadbasket(breadbasket);
	shareFood(5);
	CHECK_EQUAL(8, center->getSharedFood());
	GC.getMap().plot(7, 10)->setRouteType(NO_ROUTE, true);
	shareFood();
	CHECK_EQUAL(0, breadbasket->getSharedFood());
	CHECK_EQUAL(6, center->getSharedFood());
	shareFood(4);
	CHECK_EQUAL(0, center->getSharedFood());
}

TEST(full_centers_only_import_what_they_eat)
{
	startGame();
	CvCity* center = foundCity(5, 1, INFLUENTIAL);
	CvCity* breadbasket = foundCity(10, 12);
	buildRoad(5, 10);
	makeBreadbasket(breadbasket);
	center->changeExtraHappiness(-60);
	CHECK(center->angryPopulation(1) > 0);
	shareFood(3);
	CHECK_EQUAL(0, center->getSharedFood()); // it has a surplus of its own
	center->changeBaseYieldRate(YIELD_FOOD, -4);
	shareFood(5);
	CHECK_EQUAL(3, center->getSharedFood());
	CHECK_EQUAL(0, center->foodDifference(false, true));
}

TEST(foreign_culture_keeps_its_share_of_the_food)
{
	startGame();
	CvCity* center = foundCity(5, 1, INFLUENTIAL);
	CvCity* breadbasket = foundCity(10, 10);
	buildRoad(5, 10);
	makeBreadbasket(breadbasket);
	CvPlot* plot = breadbasket->plot();
	plot->setCulture((PlayerTypes)0, 1000, false, false);
	plot->setCulture((PlayerTypes)1, 4000, false, false);
	CHECK_EQUAL(20, plot->calculateCulturePercent((PlayerTypes)0));
	shareFood();
	CHECK_EQUAL(-2, breadbasket->getSharedFood());
	CHECK_EQUAL(2, center->getSharedFood());
}

TEST(imported_food_does_not_build_settlers)
{
	startGame();
	CvCity* center = foundCity(5, 3, REFINED);
	CvCity* breadbasket = foundCity(10, 9);
	buildRoad(5, 10);
	center->pushOrder(ORDER_TRAIN, type<UnitTypes>("UNIT_SETTLER"), -1, false, true, false);
	CHECK(center->isFoodProduction());
	const int before = center->getCurrentProductionDifference(false, false);
	makeBreadbasket(breadbasket);
	shareFood(3);
	CHECK_EQUAL(4, center->getSharedFood());
	CHECK_EQUAL(before, center->getCurrentProductionDifference(false, false));
	CHECK_EQUAL(4, center->foodDifference(false)); // so it still grows with the imports
}

TEST(breadbaskets_send_food_while_they_build_settlers)
{
	startGame();
	CvCity* center = foundCity(5, 1, REFINED);
	CvCity* breadbasket = foundCity(10, 9);
	buildRoad(5, 10);
	makeBreadbasket(breadbasket);
	breadbasket->pushOrder(ORDER_TRAIN, type<UnitTypes>("UNIT_SETTLER"), -1, false, true, false);
	shareFood(3);
	CHECK_EQUAL(4, center->getSharedFood());
	CHECK_EQUAL(-5, breadbasket->getSharedFood());
}

TEST(the_role_is_locked_for_some_turns)
{
	startGame();
	foundCity(5, 1, REFINED);
	CvCity* city = foundCity(10, 9);
	buildRoad(5, 10);
	const auto lock = [&](const char* speed)
	{
		GC.getInitCore().setGameSpeed(type<GameSpeedTypes>(speed));
		return city->getBreadbasketLockTurns();
	};
	clickBreadbasket(city);
	clickBreadbasket(city, false); // a misclick can be taken back
	CHECK(!city->isBreadbasket());
	clickBreadbasket(city);
	CHECK(city->isBreadbasket());
	CHECK_EQUAL(0, city->getBreadbasketLockTurns());

	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + 1);
	CHECK_EQUAL(4, lock("GAMESPEED_ONLINE"));
	CHECK_EQUAL(6, lock("GAMESPEED_QUICK"));
	CHECK_EQUAL(14, lock("GAMESPEED_EPIC"));
	CHECK_EQUAL(29, lock("GAMESPEED_MARATHON"));
	CHECK_EQUAL(9, lock("GAMESPEED_NORMAL"));
	clickBreadbasket(city, false);
	CHECK(city->isBreadbasket());
	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + 9);
	clickBreadbasket(city, false);
	CHECK(!city->isBreadbasket());
}

TEST(without_a_center_the_button_only_stops_growth)
{
	startGame();
	foundCity(5, 1);
	CvCity* city = foundCity(10, 9);
	buildRoad(5, 10);
	clickBreadbasket(city);
	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + 1);
	shareFood();
	CHECK_EQUAL(0, city->getSharedFood());
	CHECK_EQUAL(0, city->getBreadbasketLockTurns());
	clickBreadbasket(city, false);
	CHECK(!city->isBreadbasket());
}

TEST(the_ai_keeps_its_breadbaskets)
{
	startGame();
	CvCity* city = foundCity(10, 9, 0, 1);
	static_cast<CvCityAI*>(city)->AI_setEmphasize(breadbasketButton(), true);
	city->AI_doTurn();
	CHECK(city->isBreadbasket());
}

// The name CvCity::write is spelled out, so that only the part of CvCity is saved and not that of CvCityAI.
TEST(shared_food_is_saved_and_older_saves_still_load)
{
	startGame();
	foundCity(5, 1, REFINED);
	CvCity* city = foundCity(10, 9);
	buildRoad(5, 10);
	clickBreadbasket(city);
	shareFood();
	const int food = city->getSharedFood(), value = city->getBreadbasketFoodValue();
	CHECK(food < 0);
	CHECK(value > 0);
	MemoryStream saved;
	city->CvCity::write(&saved);
	city->setSharedFood(0);
	city->setBreadbasketFoodValue(0);
	saved.Rewind();
	city->CvCity::read(&saved);
	CHECK(saved.AtEnd());
	CHECK_EQUAL(food, city->getSharedFood());
	CHECK_EQUAL(value, city->getBreadbasketFoodValue());

	// An older save has another version number and ends before the three new numbers.
	std::vector<char> bytes(saved.GetEOF());
	saved.CopyToMem(bytes.data());
	bytes[0] = 1;
	MemoryStream old;
	old.Write((int)bytes.size() - 12, (const byte*)bytes.data());
	old.Rewind();
	city->CvCity::read(&old);
	CHECK(old.AtEnd());
	CHECK_EQUAL(0, city->getSharedFood());
	CHECK_EQUAL(0, city->getBreadbasketLockTurns());
}
