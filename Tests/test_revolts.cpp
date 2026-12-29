#include "Testing.h"

static CvPlayerAI& player(int id) { return GET_PLAYER((PlayerTypes)id); }

// Player 1's second city, in which player 2 has some culture
static CvCity* threatenedCity(int ownCulture, int foreignCulture)
{
	// The first player is human, so the computer players are 1 and 2.
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_RENAISSANCE");
	player(1).initCity(4, 4, true, true);
	player(2).initCity(13, 10, true, true)->setCulture((PlayerTypes)2, 5000, false, true); // its borders reach the city
	CvCity* city = player(1).initCity(10, 10, true, true);
	city->setPopulation(8);
	city->plot()->setCulture((PlayerTypes)1, ownCulture, false, false);
	city->plot()->setCulture((PlayerTypes)2, foreignCulture, false, false);
	CHECK(city->plot()->isWithinCultureRange((PlayerTypes)2));
	return city;
}

TEST(more_foreign_culture_never_lowers_the_risk_of_a_revolt)
{
	CvCity* city = threatenedCity(0, 0);
	int last = 0;
	for (int culture = 10; culture <= 10000000; culture *= 10)
	{
		city->plot()->setCulture((PlayerTypes)2, culture, false, false);
		CHECK(city->cultureStrength((PlayerTypes)2) >= last);
		last = city->cultureStrength((PlayerTypes)2);
	}
	CHECK(last > 1000 * city->cultureGarrison((PlayerTypes)1));
}

TEST(own_culture_prevents_revolts)
{
	CvCity* city = threatenedCity(100000, 10);
	CHECK(city->cultureStrength((PlayerTypes)2) <= city->cultureGarrison((PlayerTypes)1));
}

static int valueOfAutocracy()
{
	return player(1).AI_civicValue(type<CivicTypes>("CIVIC_AUTOCRACY"));
}

// Autocracy prevents that cities change their owner because of culture.
TEST(the_ai_knows_that_garrisons_prevent_revolts)
{
	int values[2];
	for (int guarded = 0; guarded < 2; guarded++)
	{
		CvCity* city = threatenedCity(1000, 1100);
		CvPlot* plot = guarded ? city->plot() : player(1).getCapitalCity()->plot();
		for (int i = 0; i < 40; i++)
			player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), plot->getX(), plot->getY(), UNITAI_CITY_DEFENSE);
		CHECK_EQUAL(guarded == 1, city->cultureGarrison((PlayerTypes)1) > city->cultureStrength((PlayerTypes)2));
		values[guarded] = valueOfAutocracy();
	}
	CHECK(values[1] < values[0]);
}

TEST(the_ai_expects_no_revolts_in_cities_with_its_own_culture)
{
	CvCity* city = threatenedCity(0, 0);
	player(1).getCapitalCity()->plot()->setCulture((PlayerTypes)1, 0, false, false);
	const int value = valueOfAutocracy();
	city->plot()->setCulture((PlayerTypes)1, 1000, false, false);
	const int own = valueOfAutocracy();
	city->plot()->setCulture((PlayerTypes)2, 100000, false, false);
	CHECK_EQUAL(value, own);
	CHECK(valueOfAutocracy() > own);
}
