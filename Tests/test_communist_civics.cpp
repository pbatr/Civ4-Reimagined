// Central Planning turns research into production, Collectivism surplus food, and angry citizens work in a One-Party State.
#include "Testing.h"
#include "engine/MemoryStream.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player() { return GET_PLAYER((PlayerTypes)0); }

static void adopt(const char* civic)
{
	player().setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>(civic)).getCivicOptionType(), type<CivicTypes>(civic));
}

static CvCity* foundCity(int x)
{
	player().found(x, 10);
	CvCity* city = GC.getMap().plot(x, 10)->getPlotCity();
	if (city == NULL)
		throw std::runtime_error("no city was founded");
	city->setPopulation(3);
	city->changeExtraHappiness(20);
	city->changeExtraHealth(20);
	return city;
}

static CvCity* startGame()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	adopt("CIVIC_GUILDS"); // no effect on research or production
	return foundCity(5);
}

TEST(central_planning_turns_research_into_production)
{
	CvCity* city = startGame();
	player().changeFreeCityCommerce(COMMERCE_RESEARCH, 86);
	const int research = city->getCommerceRateTimes100(COMMERCE_RESEARCH);
	const int production = city->getYieldRate(YIELD_PRODUCTION), perTurn = city->getCurrentProductionDifference(false, false);
	CHECK(research >= 8500);
	adopt("CIVIC_CENTRAL_PLANNING");
	const int moved = research * 10 / 10000;
	CHECK(moved >= 8);
	CHECK_EQUAL(moved, city->getProductionFromResearch());
	CHECK_EQUAL(research - 100 * moved, city->getCommerceRateTimes100(COMMERCE_RESEARCH)); // nothing is lost in between
	CHECK_EQUAL(production + moved, city->getYieldRate(YIELD_PRODUCTION));
	CHECK_EQUAL(perTurn + moved, city->getCurrentProductionDifference(false, false));

	city->changeYieldRateModifier(YIELD_PRODUCTION, 100); // a factory doesn't multiply it
	CHECK_EQUAL(city->getBaseYieldRate(YIELD_PRODUCTION) * city->getBaseYieldRateModifier(YIELD_PRODUCTION) / 100 + moved, city->getYieldRate(YIELD_PRODUCTION));
	city->changeYieldRateModifier(YIELD_PRODUCTION, -100);

	adopt("CIVIC_GUILDS");
	CHECK_EQUAL(0, city->getProductionFromResearch());
	CHECK_EQUAL(research, city->getCommerceRateTimes100(COMMERCE_RESEARCH));
	CHECK_EQUAL(production, city->getYieldRate(YIELD_PRODUCTION));
}

TEST(production_from_research_can_become_commerce_only_once)
{
	CvCity* city = startGame();
	player().changeFreeCityCommerce(COMMERCE_RESEARCH, 50);
	player().changeResearchPerCulture(15); // the research from culture could start a circle
	for (const CommerceTypes commerce : {COMMERCE_RESEARCH, COMMERCE_CULTURE})
	{
		adopt("CIVIC_GUILDS");
		city->changeProductionToCommerceModifier(commerce, 50);
		adopt("CIVIC_CENTRAL_PLANNING");
		const int moved = city->getProductionFromResearch(), research = city->getCommerceRateTimes100(COMMERCE_RESEARCH), culture = city->getCommerceRateTimes100(COMMERCE_CULTURE);
		CHECK(moved > 0);
		for (int i = 0; i < 3; i++)
			city->updateCommerce();
		CHECK_EQUAL(moved, city->getProductionFromResearch());
		CHECK_EQUAL(research, city->getCommerceRateTimes100(COMMERCE_RESEARCH));
		CHECK_EQUAL(culture, city->getCommerceRateTimes100(COMMERCE_CULTURE));
		city->changeProductionToCommerceModifier(commerce, -50);
	}
	int total = 0, loop;
	for (CvCity* c = player().firstCity(&loop); c; c = player().nextCity(&loop))
		total += c->getCommerceRateTimes100(COMMERCE_RESEARCH);
	CHECK_EQUAL(total / 100, player().getCommerceRate(COMMERCE_RESEARCH));
}

TEST(angry_citizens_work_in_a_one_party_state)
{
	CvCity* city = startGame();
	city->setPopulation(8);
	CHECK_EQUAL(0, city->angryPopulation());
	adopt("CIVIC_ONE_PARTY_STATE");
	const int production = city->getBaseYieldRate(YIELD_PRODUCTION);
	city->changeExtraHappiness(-20);
	const int angry = city->angryPopulation();
	CHECK(angry > 0);
	CHECK_EQUAL(angry, city->getProductionFromAngryCitizens());
	CHECK_EQUAL(production + angry, city->getBaseYieldRate(YIELD_PRODUCTION));
	adopt("CIVIC_AUTOCRACY");
	CHECK_EQUAL(0, city->getProductionFromAngryCitizens());
	adopt("CIVIC_ONE_PARTY_STATE");
	city->changeExtraHappiness(20);
	CHECK_EQUAL(0, city->getProductionFromAngryCitizens());
}

struct Growth : CvCity { using CvCity::doGrowth; };

static void setSurplus(CvCity* city, int surplus)
{
	city->changeBaseYieldRate(YIELD_FOOD, surplus - (city->getYieldRate(YIELD_FOOD) - city->foodConsumption()));
}

TEST(collectivism_turns_half_of_the_surplus_food_into_production)
{
	CvCity* city = startGame();
	const int production = city->getBaseYieldRate(YIELD_PRODUCTION);
	adopt("CIVIC_COLLECTIVISM");
	for (int surplus : {-3, 0, 1, 2, 7})
	{
		setSurplus(city, surplus);
		const int moved = std::max(0, surplus) / 2;
		CHECK_EQUAL(moved, city->getProductionFromFood());
		CHECK_EQUAL(production + moved, city->getBaseYieldRate(YIELD_PRODUCTION));
		CHECK_EQUAL(surplus - moved, city->foodDifference(false, true));
	}

	const int food = city->getFood();
	(city->*&Growth::doGrowth)();
	CHECK_EQUAL(food + 4, city->getFood());

	adopt("CIVIC_MANORIALISM");
	CHECK_EQUAL(0, city->getProductionFromFood());
	CHECK_EQUAL(7, city->foodDifference(false, true));
}

TEST(collectivism_counts_food_only_once_while_a_city_builds_settlers)
{
	CvCity* city = startGame();
	setSurplus(city, 8);
	city->pushOrder(ORDER_TRAIN, type<UnitTypes>("UNIT_SETTLER"), -1, false, false, false);
	CHECK(city->isFoodProduction());
	const int before = city->getCurrentProductionDifference(false, false), modifier = city->getBaseYieldRateModifier(YIELD_PRODUCTION, city->getProductionModifier());
	adopt("CIVIC_COLLECTIVISM");
	CHECK_EQUAL(4, city->getProductionFromFood());
	CHECK_EQUAL(0, city->foodDifference());
	CHECK(std::abs(city->getCurrentProductionDifference(false, false) - (before - 4 + 4 * modifier / 100)) <= 1);
}

TEST(surplus_food_follows_population_and_health)
{
	CvCity* city = startGame();
	adopt("CIVIC_COLLECTIVISM");
	setSurplus(city, 10);
	city->setPopulation(city->getPopulation() + 1);
	const auto expected = [&] { return std::max(0, city->getYieldRate(YIELD_FOOD) - city->foodConsumption()) / 2; };
	CHECK_EQUAL(expected(), city->getProductionFromFood());
	const int healthy = city->getProductionFromFood();
	city->changeExtraHealth(-28);
	CHECK_EQUAL(expected(), city->getProductionFromFood());
	CHECK(city->getProductionFromFood() < healthy);
}

TEST(the_ai_likes_collectivism_more_if_full_cities_have_surplus_food)
{
	CvCity* city = startGame();
	const CivicTypes collectivism = type<CivicTypes>("CIVIC_COLLECTIVISM");
	const auto valueOfSurplus = [&]
	{
		setSurplus(city, 0);
		const int before = player().AI_civicValue(collectivism);
		setSurplus(city, 12);
		return player().AI_civicValue(collectivism) - before;
	};
	CHECK_EQUAL(0, city->angryPopulation(1));
	CHECK(valueOfSurplus() <= 0); // Growth is worth more.
	city->changeExtraHappiness(-40);
	CHECK(city->angryPopulation(1) > 0);
	CHECK(valueOfSurplus() > 0);
}

TEST(saved_games_keep_the_production_of_the_communist_civics)
{
	CvCity* city = startGame();
	player().changeFreeCityCommerce(COMMERCE_RESEARCH, 50);
	city->setPopulation(8);
	city->changeExtraHappiness(-20);
	for (const char* civic : {"CIVIC_ONE_PARTY_STATE", "CIVIC_COLLECTIVISM", "CIVIC_CENTRAL_PLANNING"})
		adopt(civic);
	setSurplus(city, 6);
	CHECK_EQUAL(3, city->getProductionFromFood());
	const int production = city->getYieldRate(YIELD_PRODUCTION), research = city->getCommerceRateTimes100(COMMERCE_RESEARCH);
	MemoryStream saved;
	city->CvCity::write(&saved);
	adopt("CIVIC_GUILDS");
	adopt("CIVIC_CENTRAL_PLANNING");
	setSurplus(city, 0);
	city->changeExtraHappiness(20);
	city->updateAngryWorkers();
	CHECK(production != city->getYieldRate(YIELD_PRODUCTION));
	saved.Rewind();
	city->CvCity::read(&saved);
	CHECK(saved.AtEnd());
	CHECK_EQUAL(production, city->getYieldRate(YIELD_PRODUCTION));
	CHECK_EQUAL(research, city->getCommerceRateTimes100(COMMERCE_RESEARCH));
}

TEST(the_city_screen_explains_the_production_of_the_communist_civics)
{
	CvCity* city = startGame();
	player().changeFreeCityCommerce(COMMERCE_RESEARCH, 50);
	city->setPopulation(8);
	city->changeExtraHappiness(-20);
	for (const char* civic : {"CIVIC_ONE_PARTY_STATE", "CIVIC_COLLECTIVISM", "CIVIC_CENTRAL_PLANNING"})
		adopt(civic);
	setSurplus(city, 6);
	CHECK_EQUAL(3, city->getProductionFromFood());
	CvWStringBuffer production, research; // The functions check that their lines add up to the real value.
	GAMETEXT.setProductionHelp(production, *city);
	GAMETEXT.setCommerceHelp(research, *city, COMMERCE_RESEARCH);
	CHECK(production.getCString() != NULL && research.getCString() != NULL);
}
