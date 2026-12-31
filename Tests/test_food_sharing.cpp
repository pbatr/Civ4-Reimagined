// Breadbaskets stop growing and send their surplus food to cultural centers.
#include "Testing.h"
#include "engine/MemoryStream.h"
#include "CvCityAI.h"
#include "CvGameTextMgr.h"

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

// How many more citizens the city can have before some are angry
static void setHappinessRoom(CvCity* city, int room) { city->changeExtraHappiness(room - city->happyLevel() + city->unhappyLevel()); }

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

static const int DEVELOPING = 200, REFINED = 600, INFLUENTIAL = 6000;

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
	CHECK_EQUAL(-3, breadbasket->getSharedFood()); // 10% are lost
	shareFood(3);
	CHECK_EQUAL(6, center->getSharedFood()); // the limit of a refined city
	CHECK_EQUAL(-7, breadbasket->getSharedFood());
	CHECK_EQUAL(1 + 6, center->foodDifference(false, true));
	CHECK_EQUAL(9 - 7, breadbasket->foodDifference(false, true));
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
	CHECK_EQUAL(3, center->getSharedFood()); // 2.7 rounded
	CHECK_EQUAL(0, breadbasket->foodDifference(false, true));
}

TEST(never_more_food_arrives_than_was_sent)
{
	const int cultures[] = {DEVELOPING, REFINED, INFLUENTIAL, 100000};
	const int limits[] = {3, 6, 10, 16};
	for (int i = 0; i < 4; i++)
	{
		startGame();
		CvCity* center = foundCity(5, 1);
		CvCity* breadbasket = foundCity(10, 30);
		buildRoad(5, 10);
		CHECK_EQUAL(0, center->getFoodImportLimit());
		center->setCulture((PlayerTypes)0, cultures[i], false, true);
		makeBreadbasket(breadbasket);
		for (int turn = 0; turn < 10; turn++)
		{
			shareFood();
			CHECK(center->getSharedFood() <= -breadbasket->getSharedFood());
		}
		CHECK_EQUAL(limits[i], center->getSharedFood());
		CHECK_EQUAL(90, player(0).getFoodArrivalPercent(breadbasket, center));
	}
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
	CvCity* breadbasket = foundCity(9, 8);
	CvCity* big = foundCity(13, 1, INFLUENTIAL);
	buildRoad(5, 13);
	makeBreadbasket(breadbasket);
	shareFood(6);
	CHECK_EQUAL(-8, breadbasket->getSharedFood());
	CHECK_EQUAL(7, big->getSharedFood()); // 7.28, below its limit of 10
	CHECK_EQUAL(0, small->getSharedFood());
}

TEST(a_full_center_leaves_its_food_to_the_next_one)
{
	startGame();
	CvCity* small = foundCity(5, 1, REFINED);
	CvCity* breadbasket = foundCity(9, 7);
	CvCity* big = foundCity(13, 1, INFLUENTIAL);
	buildRoad(5, 13);
	makeBreadbasket(breadbasket);
	shareFood(6);
	CHECK_EQUAL(6, big->getSharedFood());
	CHECK_EQUAL(0, small->getSharedFood());
	setHappinessRoom(big, 0);
	setSurplus(big, 4);
	for (int turn = 0; turn < 4; turn++)
	{
		shareFood();
		CHECK_EQUAL(2, big->getSharedFood()); // what it eats
		CHECK(big->getSharedFood() + small->getSharedFood() <= -breadbasket->getSharedFood());
	}
	CHECK_EQUAL(0, big->foodDifference(false, true));
	CHECK_EQUAL(4, small->getSharedFood());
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
	check(6, 94, 89);
	giveTech("TECH_ENGINEERING");
	check(9, 96, 91);
	giveTech("TECH_RAILROAD");
	check(100, 97, 97);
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
	CHECK_EQUAL(10, center->getSharedFood());
	GC.getMap().plot(7, 10)->setRouteType(NO_ROUTE, true);
	shareFood();
	CHECK_EQUAL(0, breadbasket->getSharedFood());
	CHECK_EQUAL(8, center->getSharedFood());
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
	setHappinessRoom(center, 0);
	CHECK(center->angryPopulation(1) > 0 && center->angryPopulation() == 0);
	shareFood(3);
	CHECK_EQUAL(0, center->getSharedFood()); // it has a surplus of its own
	center->changeBaseYieldRate(YIELD_FOOD, -4);
	shareFood(5);
	CHECK_EQUAL(3, center->getSharedFood());
	CHECK_EQUAL(0, center->foodDifference(false, true));
	setHappinessRoom(center, 1);
	shareFood(5);
	CHECK_EQUAL(10, center->getSharedFood());
}

TEST(centers_at_their_health_limit_only_import_what_they_eat)
{
	startGame();
	CvCity* center = foundCity(5, 1, INFLUENTIAL);
	CvCity* breadbasket = foundCity(10, 12);
	buildRoad(5, 10);
	makeBreadbasket(breadbasket);
	center->changeExtraHealth(center->badHealth() - center->goodHealth() - 2); // One or two sick citizens are normal.
	CHECK(center->healthRate() == -2 && center->healthRate(false, 1) == -3);
	setSurplus(center, 1);
	shareFood(3);
	CHECK_EQUAL(0, center->getSharedFood());
	setSurplus(center, -3);
	shareFood(5);
	CHECK_EQUAL(3, center->getSharedFood());
	center->changeExtraHealth(1);
	shareFood(5);
	CHECK_EQUAL(10, center->getSharedFood());
}

// Angry citizens don't work, and sick ones eat more. More food would only make this worse.
TEST(struggling_centers_do_not_get_more_food)
{
	for (int sick = 0; sick < 2; sick++)
	{
		startGame();
		CvCity* center = foundCity(5, 1, INFLUENTIAL);
		center->setPopulation(6);
		CvCity* breadbasket = foundCity(10, 12);
		buildRoad(5, 10);
		makeBreadbasket(breadbasket);
		if (sick)
			center->changeExtraHealth(center->badHealth() - center->goodHealth() - 3);
		else
			setHappinessRoom(center, -1);
		CHECK_EQUAL(sick ? 0 : 1, center->angryPopulation());
		CHECK_EQUAL(sick ? -3 : 0, center->healthRate());
		setSurplus(center, -3);
		shareFood(5);
		CHECK_EQUAL(0, center->getSharedFood());
		// What it already gets keeps feeding its people.
		center->setSharedFood(4);
		setSurplus(center, -3);
		shareFood(5);
		CHECK_EQUAL(4, center->getSharedFood());
		setSurplus(center, 2);
		shareFood(5);
		CHECK_EQUAL(2, center->getSharedFood());
	}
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
	CHECK_EQUAL(6, center->getSharedFood());
	CHECK_EQUAL(before, center->getCurrentProductionDifference(false, false));
	CHECK_EQUAL(6, center->foodDifference(false)); // so it still grows with the imports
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
	CHECK_EQUAL(6, center->getSharedFood());
	CHECK_EQUAL(-7, breadbasket->getSharedFood());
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

	// An older save has another version number and ends before the numbers for food sharing.
	std::vector<char> bytes(saved.GetEOF());
	saved.CopyToMem(bytes.data());
	bytes[0] = 1;
	MemoryStream old;
	old.Write((int)bytes.size() - 24 - 4 * (int)city->getFoodPartners().size(), (const byte*)bytes.data());
	old.Rewind();
	city->CvCity::read(&old);
	CHECK(old.AtEnd());
	CHECK_EQUAL(0, city->getSharedFood());
	CHECK_EQUAL(0, city->getBreadbasketLockTurns());
}

// -------- Civics --------

static void adopt(const char* civic)
{
	const CivicTypes type = ::type<CivicTypes>(civic);
	player(0).setCivics((CivicOptionTypes)GC.getCivicInfo(type).getCivicOptionType(), type);
}

TEST(only_the_capital_imports_food_under_dynasticism)
{
	startGame();
	CvCity* capital = foundCity(5, 1, REFINED);
	CvCity* center = foundCity(9, 1, INFLUENTIAL);
	CvCity* breadbasket = foundCity(13, 24);
	buildRoad(5, 13);
	CHECK(capital->isCapital());
	CHECK_EQUAL(6, capital->getFoodImportLimit());
	CHECK_EQUAL(10, center->getFoodImportLimit());
	adopt("CIVIC_DYNASTICISM");
	CHECK_EQUAL(20, capital->getFoodImportLimit()); // twice the limit of the next culture level
	CHECK_EQUAL(0, center->getFoodImportLimit());
	giveTech("TECH_ENGINEERING");
	makeBreadbasket(breadbasket);
	shareFood(10);
	CHECK_EQUAL(20, capital->getSharedFood());
	CHECK_EQUAL(0, center->getSharedFood());
}

TEST(the_capital_imports_food_earlier_under_dynasticism)
{
	startGame();
	CvCity* capital = foundCity(5, 1);
	const auto check = [&](int culture, int limit)
	{
		capital->setCulture((PlayerTypes)0, culture, false, true);
		CHECK_EQUAL(limit, capital->getFoodImportLimit());
	};
	check(20, 0); // Fledgling
	adopt("CIVIC_DYNASTICISM");
	check(0, 0);
	check(20, 6);
	check(DEVELOPING, 12);
	check(REFINED, 20);
	check(INFLUENTIAL, 32);
	check(100000, 32); // there is no higher level
}

TEST(dynasticism_gives_no_free_food)
{
	startGame();
	CvCity* capital = foundCity(5, 1);
	foundCity(9, 1);
	foundCity(13, 1);
	const int food = capital->getYieldRate(YIELD_FOOD);
	adopt("CIVIC_DYNASTICISM");
	CHECK_EQUAL(food, capital->getYieldRate(YIELD_FOOD));
}

TEST(a_dynastic_legacy_helps_the_capital_without_starving_the_other_centers)
{
	startGame();
	CvCity* capital = foundCity(5, 1, REFINED);
	CvCity* center = foundCity(9, 1, INFLUENTIAL);
	player(0).setLegacyCivic(type<CivicTypes>("CIVIC_DYNASTICISM"));
	CHECK_EQUAL(20, capital->getFoodImportLimit());
	CHECK_EQUAL(10, center->getFoodImportLimit());
}

struct Growth : CvCity
{
	using CvCity::doGrowth;
};
static void grow(CvCity* city) { (city->*&Growth::doGrowth)(); }

TEST(breadbaskets_are_no_food_shortage_under_communism)
{
	startGame();
	CvCity* city = foundCity(5, 0);
	giveTech("TECH_UTOPIA");
	player(0).changeIdeologyInfluence(IDEOLOGY_COMMUNISM, 1000);
	player(0).updateIdeology();
	CHECK_EQUAL(IDEOLOGY_COMMUNISM, player(0).getIdeology());
	player(0).resetInstabilityProgress();
	grow(city);
	CHECK_EQUAL(3, player(0).getHealthInstabilityProgress());
	makeBreadbasket(city);
	grow(city);
	CHECK_EQUAL(3, player(0).getHealthInstabilityProgress());
	setSurplus(city, -2); // but its own people must not starve
	grow(city);
	CHECK_EQUAL(6, player(0).getHealthInstabilityProgress());
}

// -------- Lost supplies --------

static void declareWar() { GET_TEAM(player(1).getTeam()).declareWar(player(0).getTeam(), false, WARPLAN_TOTAL); }
static void cutTheRoad(int x)
{
	GC.getMap().plot(x, 10)->setRouteType(NO_ROUTE, true);
	player(0).updatePlotGroups();
}
static int instabilityAfter(int turns)
{
	player(0).resetInstabilityProgress();
	shareFood(turns);
	return player(0).getHealthInstabilityProgress();
}

struct Supply { CvCity *center, *breadbasket; };
static Supply startSupply()
{
	startGame();
	Supply s;
	s.center = foundCity(5, 1, REFINED);
	s.breadbasket = foundCity(10, 9);
	buildRoad(5, 10);
	makeBreadbasket(s.breadbasket);
	shareFood(5);
	CHECK_EQUAL(6, s.center->getSharedFood());
	CHECK_EQUAL(1, (int)s.center->getFoodPartners().size());
	CHECK_EQUAL(s.breadbasket->getID(), s.center->getFoodPartners()[0]);
	CHECK_EQUAL(s.center->getID(), s.breadbasket->getFoodPartners()[0]);
	return s;
}

TEST(a_blocked_supply_causes_instability_for_some_turns)
{
	Supply s = startSupply();
	declareWar();
	CHECK_EQUAL(0, instabilityAfter(3));
	cutTheRoad(7);
	CHECK_EQUAL(3, instabilityAfter(1)); // 6 food are missing
	CHECK_EQUAL(27, instabilityAfter(30)); // for 9 more turns
	CHECK_EQUAL(0, instabilityAfter(5));
	CHECK_EQUAL(0, s.center->getSharedFood());
}

TEST(a_supply_that_is_lost_in_peace_causes_no_instability)
{
	Supply s = startSupply();
	cutTheRoad(7);
	CHECK_EQUAL(0, instabilityAfter(10));
	CHECK_EQUAL(0, s.center->getSharedFood());
}

TEST(the_instability_ends_when_the_supply_is_back)
{
	Supply s = startSupply();
	declareWar();
	cutTheRoad(7);
	CHECK(instabilityAfter(2) > 0);
	buildRoad(5, 10);
	shareFood(3);
	CHECK_EQUAL(6, s.center->getSharedFood());
	CHECK_EQUAL(0, instabilityAfter(10));
}

TEST(a_conquered_breadbasket_causes_instability)
{
	Supply s = startSupply();
	declareWar();
	player(1).acquireCity(s.breadbasket, true, false, false);
	CvCity* city = GC.getMap().plot(10, 10)->getPlotCity();
	CHECK_EQUAL(0, city ? city->getSharedFood() : 0);
	CHECK(s.center->getLostFoodSupplyTurns() > 0);
	CHECK_EQUAL(30, instabilityAfter(30));
	CHECK_EQUAL(0, s.center->getSharedFood());
}

TEST(a_breadbasket_that_is_given_away_causes_no_instability)
{
	Supply s = startSupply();
	player(1).acquireCity(s.breadbasket, false, true, false);
	CHECK_EQUAL(0, instabilityAfter(10));
}

TEST(lost_supplies_are_saved)
{
	Supply s = startSupply();
	declareWar();
	cutTheRoad(7);
	shareFood();
	CHECK_EQUAL(9, s.center->getLostFoodSupplyTurns());
	MemoryStream stream;
	s.center->CvCity::write(&stream);
	shareFood(3);
	CHECK_EQUAL(6, s.center->getLostFoodSupplyTurns());
	stream.Rewind();
	s.center->CvCity::read(&stream);
	CHECK(stream.AtEnd());
	CHECK_EQUAL(9, s.center->getLostFoodSupplyTurns());
	CHECK_EQUAL(0, (int)s.center->getFoodPartners().size());
}

// -------- The AI --------

// England is played by the AI. It looks for breadbaskets every 10 turns.
static void letAiChoose()
{
	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + 20 - GC.getGame().getGameTurn() % 10);
	player(0).AI_updateBreadbaskets();
}

// A cultural center that can still grow, and a full city with much food next to it
static Supply startAiSupply()
{
	startGame();
	GC.getGame().setAIAutoPlay(10000);
	Supply s;
	s.center = foundCity(5, 1, REFINED);
	s.breadbasket = foundCity(10, 1);
	s.breadbasket->setPopulation(5);
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
		if (CvPlot* plot = s.breadbasket->getCityIndexPlot(i))
			if (plot->getY() != 10)
			{
				plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
				plot->setIrrigated(true);
			}
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
		if (CvPlot* plot = s.center->getCityIndexPlot(i))
			plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_TOWN"));
	s.breadbasket->changeExtraHappiness(-s.breadbasket->happyLevel() + s.breadbasket->unhappyLevel());
	buildRoad(5, 10);
	CHECK(s.breadbasket->angryPopulation(1) > 0);
	CHECK(!player(0).isHuman());
	return s;
}

TEST(the_ai_uses_full_cities_as_breadbaskets)
{
	Supply s = startAiSupply();
	letAiChoose();
	CHECK(s.breadbasket->isBreadbasket());
	CHECK(!s.center->isBreadbasket());
	shareFood(5);
	CHECK_EQUAL(6, s.center->getSharedFood());
}

// The city could send as much food as the one above, but would lose all of its production.
TEST(the_ai_keeps_productive_cities)
{
	Supply s = startAiSupply();
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
		if (CvPlot* plot = s.breadbasket->getCityIndexPlot(i))
			if (plot->getY() == 11)
			{
				plot->setImprovementType(NO_IMPROVEMENT);
				GC.getGame().setPlotExtraYield(plot->getX(), plot->getY(), YIELD_PRODUCTION, 10);
				if (plot->getWorkingCity() == s.breadbasket)
					s.breadbasket->setWorkingPlot(i, true);
			}
	int cost;
	CHECK(static_cast<CvCityAI*>(s.breadbasket)->AI_potentialSurplusFood(cost) >= 3);
	CHECK(cost > 200);
	letAiChoose();
	CHECK(!s.breadbasket->isBreadbasket());
}

TEST(the_ai_lets_small_cities_grow_first)
{
	Supply s = startAiSupply();
	s.center->setPopulation(15);
	s.breadbasket->changeExtraHappiness(10);
	setSurplus(s.breadbasket, 10);
	CHECK(s.center->getFoodImportNeed() > 0);
	letAiChoose();
	CHECK(!s.breadbasket->isBreadbasket());
	s.breadbasket->changeExtraHappiness(-10);
	letAiChoose();
	CHECK(s.breadbasket->isBreadbasket());
}

TEST(the_ai_only_uses_cities_that_are_almost_full)
{
	Supply s = startAiSupply();
	const auto setRoom = [&s](int room) { setHappinessRoom(s.breadbasket, room); };
	setRoom(3);
	setSurplus(s.breadbasket, 0); // even though it can't grow at the moment
	letAiChoose();
	CHECK(!s.breadbasket->isBreadbasket());
	setRoom(2);
	letAiChoose();
	CHECK(s.breadbasket->isBreadbasket());
	setRoom(4); // a little more room doesn't end the role
	letAiChoose();
	letAiChoose();
	CHECK(s.breadbasket->isBreadbasket());
	setRoom(5);
	letAiChoose();
	CHECK(!s.breadbasket->isBreadbasket());
}

TEST(the_ai_needs_a_center_that_wants_food)
{
	Supply s = startAiSupply();
	s.center->setCulture((PlayerTypes)0, 0, true, true);
	letAiChoose();
	CHECK(!s.breadbasket->isBreadbasket());
}

TEST(the_ai_does_not_rely_on_threatened_cities)
{
	Supply s = startAiSupply();
	declareWar();
	player(1).initUnit(type<UnitTypes>("UNIT_AXEMAN"), 11, 10, UNITAI_ATTACK);
	CHECK(static_cast<CvCityAI*>(s.breadbasket)->AI_isDanger());
	letAiChoose();
	CHECK(!s.breadbasket->isBreadbasket());
}

TEST(the_ai_ends_the_role_when_no_center_needs_food)
{
	Supply s = startAiSupply();
	letAiChoose();
	CHECK(s.breadbasket->isBreadbasket());
	letAiChoose();
	CHECK(s.breadbasket->isBreadbasket());
	s.center->setCulture((PlayerTypes)0, 0, true, true);
	letAiChoose();
	CHECK(!s.breadbasket->isBreadbasket());
}

TEST(breadbaskets_of_the_ai_do_not_give_up_production_for_a_little_food)
{
	Supply s = startAiSupply();
	letAiChoose();
	CHECK(s.breadbasket->isBreadbasket());
	shareFood();
	const int value = player(0).calculateBreadbasketFoodValue(s.breadbasket);
	CHECK(value > 1);
	CHECK_EQUAL(value * GC.getDefineINT("BREADBASKET_AI_FOOD_VALUE_PERCENT") / 100, s.breadbasket->getBreadbasketFoodValue());
	CHECK(s.breadbasket->getBreadbasketFoodValue() < value);
}

TEST(automated_workers_value_food_more_for_breadbaskets)
{
	Supply s = startAiSupply();
	int food, breadbasketFood, production, commerce, desired;
	CvCityAI* city = static_cast<CvCityAI*>(s.breadbasket);
	city->AI_getYieldMultipliers(food, production, commerce, desired);
	city->setBreadbasketFoodValue(20);
	city->AI_getYieldMultipliers(breadbasketFood, production, commerce, desired);
	CHECK(breadbasketFood > food);
}

// -------- Texts --------

static std::wstring foodText(CvCity* city)
{
	CvWStringBuffer text;
	GAMETEXT.setFoodSharingHelp(text, *city);
	return text.getCString();
}
static std::wstring buttonText(CvCity* city)
{
	CvWStringBuffer text;
	GAMETEXT.setBreadbasketHelp(text, *city);
	return text.getCString();
}
static bool has(const std::wstring& text, const std::wstring& part) { return text.find(part) != std::wstring::npos; }

TEST(the_city_screen_explains_shared_food)
{
	Supply s = startSupply();
	s.center->setName(L"Thebes", false);
	s.breadbasket->setName(L"Memphis", false);
	CHECK(has(foodText(s.center), L"Gets 6") && has(foodText(s.center), L"from Memphis"));
	CHECK(has(foodText(s.breadbasket), L"to Thebes"));
	CHECK(!has(foodText(s.center), L"enemy"));
	CHECK(!has(foodText(s.center), L"angry or sick"));
	setHappinessRoom(s.center, 0);
	CHECK(has(foodText(s.center), L"angry or sick"));
	setHappinessRoom(s.center, 5);
	declareWar();
	cutTheRoad(7);
	shareFood();
	CHECK(has(foodText(s.center), L"enemy"));
	CHECK(has(foodText(s.breadbasket), L"sends no"));
	s.center->setCulture((PlayerTypes)0, 0, true, true);
	CHECK(has(foodText(s.center), L"culture"));
	for (const std::string& problem : TestEngine::textProblems())
		failTest(__FILE__, __LINE__, problem);
}

TEST(the_breadbasket_button_explains_the_role)
{
	Supply s = startSupply();
	s.center->setName(L"Thebes", false);
	CHECK(has(buttonText(s.breadbasket), L"Thebes (90%)"));
	CHECK(has(buttonText(s.breadbasket), L"final"));
	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + 3);
	CHECK(has(buttonText(s.breadbasket), L"changed again in 7"));
	CHECK(has(buttonText(s.center), L"No connected"));
	giveTech("TECH_RAILROAD");
	CHECK(!has(buttonText(s.center), L"1006"));
	for (const std::string& problem : TestEngine::textProblems())
		failTest(__FILE__, __LINE__, problem);
}

TEST(techs_and_civics_explain_their_effect_on_breadbaskets)
{
	startGame();
	const auto tech = [](const char* name) { CvWStringBuffer text; GAMETEXT.setTechHelp(text, type<TechTypes>(name)); return std::wstring(text.getCString()); };
	CHECK(has(tech("TECH_ENGINEERING"), L"+3 Range"));
	CHECK(has(tech("TECH_RAILROAD"), L"every connected city"));
	CHECK(has(tech("TECH_REFRIGERATION"), L"-3%"));
	CHECK(!has(tech("TECH_MYSTICISM"), L"Breadbasket"));
	CvWStringBuffer civic;
	GAMETEXT.parseCivicInfo(civic, type<CivicTypes>("CIVIC_DYNASTICISM"));
	CHECK(has(civic.getCString(), L"100% more"));
	CHECK(has(civic.getCString(), L"as if its culture were 1"));
	for (const std::string& problem : TestEngine::textProblems())
		failTest(__FILE__, __LINE__, problem);
}
