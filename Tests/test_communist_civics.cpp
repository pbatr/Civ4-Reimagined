// Central Planning turns research into production and angry citizens work in a One-Party State.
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
	player().changeFreeCityCommerce(COMMERCE_RESEARCH, 43);
	const int research = city->getCommerceRateTimes100(COMMERCE_RESEARCH);
	const int production = city->getYieldRate(YIELD_PRODUCTION), perTurn = city->getCurrentProductionDifference(false, false);
	CHECK(research >= 4300);
	adopt("CIVIC_CENTRAL_PLANNING");
	const int moved = research * 20 / 10000;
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

TEST(saved_games_keep_the_production_of_the_communist_civics)
{
	CvCity* city = startGame();
	player().changeFreeCityCommerce(COMMERCE_RESEARCH, 50);
	city->setPopulation(8);
	city->changeExtraHappiness(-20);
	for (const char* civic : {"CIVIC_ONE_PARTY_STATE", "CIVIC_CENTRAL_PLANNING"})
		adopt(civic);
	const int production = city->getYieldRate(YIELD_PRODUCTION), research = city->getCommerceRateTimes100(COMMERCE_RESEARCH);
	MemoryStream saved;
	city->CvCity::write(&saved);
	adopt("CIVIC_GUILDS");
	adopt("CIVIC_CENTRAL_PLANNING");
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
	for (const char* civic : {"CIVIC_ONE_PARTY_STATE", "CIVIC_CENTRAL_PLANNING"})
		adopt(civic);
	CvWStringBuffer production, research; // The functions check that their lines add up to the real value.
	GAMETEXT.setProductionHelp(production, *city);
	GAMETEXT.setCommerceHelp(research, *city, COMMERCE_RESEARCH);
	CHECK(production.getCString() != NULL && research.getCString() != NULL);
}
