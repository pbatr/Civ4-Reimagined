// City States: a wonder in one city spurs the others on. State Atheism: cities can dissolve their religious buildings once.
#include "Testing.h"
#include "engine/MemoryStream.h"
#include "CvGameTextMgr.h"

static CvPlayerAI& player() { return GET_PLAYER((PlayerTypes)0); }

static void adopt(const char* civic)
{
	player().setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>(civic)).getCivicOptionType(), type<CivicTypes>(civic));
}

static CvCity* foundCity(int x, int population = 4)
{
	player().found(x, 10);
	CvCity* city = GC.getMap().plot(x, 10)->getPlotCity();
	if (city == NULL)
		throw std::runtime_error("no city was founded");
	city->setPopulation(population);
	city->changeExtraHappiness(20);
	city->changeExtraHealth(20);
	city->changeBaseYieldRate(YIELD_PRODUCTION, 40);
	return city;
}

static void finish(CvCity* city, const char* building)
{
	const BuildingTypes type_ = type<BuildingTypes>(building);
	city->pushOrder(ORDER_CONSTRUCT, type_, -1, false, false, false, true);
	city->popOrder(0, true);
	CHECK_EQUAL(1, city->getNumRealBuilding(type_));
}

static int build(CvCity* city, const char* building)
{
	city->setNumRealBuilding(type<BuildingTypes>(building), 1);
	return city->getNumRealBuilding(type<BuildingTypes>(building));
}

TEST(a_wonder_spurs_the_other_city_states_on)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvCity* capital = foundCity(5);
	CvCity* other = foundCity(12);
	const int modifier = other->getBaseYieldRateModifier(YIELD_PRODUCTION), production = other->getYieldRate(YIELD_PRODUCTION);

	finish(capital, "BUILDING_STONEHENGE"); // without City States, nobody cares
	CHECK_EQUAL(modifier, other->getBaseYieldRateModifier(YIELD_PRODUCTION));

	adopt("CIVIC_CITY_STATES");
	finish(capital, "BUILDING_GRANARY");
	CHECK_EQUAL(0, other->getRivalryTurns());
	const int capitalModifier = capital->getBaseYieldRateModifier(YIELD_PRODUCTION);
	finish(capital, "BUILDING_ORACLE");
	CHECK_EQUAL(capitalModifier, capital->getBaseYieldRateModifier(YIELD_PRODUCTION)); // only the others
	CHECK_EQUAL(modifier + 25, other->getBaseYieldRateModifier(YIELD_PRODUCTION));
	CHECK(other->getYieldRate(YIELD_PRODUCTION) > production);
	CHECK_EQUAL(player().getRivalryLength(), other->getRivalryTurns());

	CvWStringBuffer help;
	GAMETEXT.setYieldHelp(help, *other, YIELD_PRODUCTION);
	CHECK(std::wstring(help.getCString()).find(L"Rivalry") != std::wstring::npos);

	// It survives saving, doesn't add up, and ends.
	MemoryStream file;
	other->CvCity::write(&file);
	file.Rewind();
	other->setRivalryTurns(0);
	CHECK_EQUAL(modifier, other->getBaseYieldRateModifier(YIELD_PRODUCTION));
	other->CvCity::read(&file);
	CHECK_EQUAL(modifier + 25, other->getBaseYieldRateModifier(YIELD_PRODUCTION));
	other->setRivalryTurns(1);
	finish(capital, "BUILDING_GREAT_LIBRARY");
	CHECK_EQUAL(modifier + 25, other->getBaseYieldRateModifier(YIELD_PRODUCTION));
	for (int turns = player().getRivalryLength(); turns > 0; turns--)
	{
		CHECK_EQUAL(turns, other->getRivalryTurns());
		other->doTurn();
	}
	CHECK_EQUAL(modifier, other->getBaseYieldRateModifier(YIELD_PRODUCTION));

	finish(capital, "BUILDING_COLOSSUS");
	CHECK_EQUAL(modifier + 25, other->getBaseYieldRateModifier(YIELD_PRODUCTION));
	adopt("CIVIC_DYNASTICISM");
	CHECK_EQUAL(modifier, other->getBaseYieldRateModifier(YIELD_PRODUCTION));
	adopt("CIVIC_CITY_STATES"); // coming back doesn't bring it back
	CHECK_EQUAL(modifier, other->getBaseYieldRateModifier(YIELD_PRODUCTION));
}

TEST(atheists_dissolve_religious_buildings_once_per_city)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvCity* one = foundCity(5, 8);
	CvCity* many = foundCity(12, 8);
	CvCity* none = foundCity(19, 8);
	for (CvCity* city : {one, many})
		city->setHasReligion(type<ReligionTypes>("RELIGION_BUDDHISM"), true, false, false);
	many->setHasReligion(type<ReligionTypes>("RELIGION_HINDUISM"), true, false, false);
	CHECK_EQUAL(1, build(one, "BUILDING_BUDDHIST_TEMPLE"));
	for (const char* building : {"BUILDING_BUDDHIST_TEMPLE", "BUILDING_BUDDHIST_MONASTERY", "BUILDING_HINDU_TEMPLE", "BUILDING_LIBRARY", "BUILDING_STONEHENGE", "BUILDING_BUDDHIST_SHRINE"})
		CHECK_EQUAL(1, build(many, building));
	CHECK(!many->canSecularize());
	many->secularize();
	CHECK_EQUAL(1, many->getNumRealBuilding(type<BuildingTypes>("BUILDING_HINDU_TEMPLE")));

	adopt("CIVIC_STATE_ATHEISM");
	CHECK(one->canSecularize());
	CHECK(many->canSecularize());
	CHECK(!none->canSecularize()); // nothing to dissolve
	CHECK_EQUAL(8 * 15 * GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getConstructPercent() / 100, many->getSecularizationProduction());
	CHECK_EQUAL(one->getSecularizationProduction(), many->getSecularizationProduction()); // many religions are no advantage

	const int before = many->getOverflowProduction();
	many->doTask(TASK_SECULARIZE);
	CHECK(many->getOverflowProduction() > before);
	for (const char* building : {"BUILDING_BUDDHIST_TEMPLE", "BUILDING_BUDDHIST_MONASTERY", "BUILDING_HINDU_TEMPLE"})
		CHECK_EQUAL(0, many->getNumRealBuilding(type<BuildingTypes>(building)));
	for (const char* building : {"BUILDING_LIBRARY", "BUILDING_STONEHENGE", "BUILDING_BUDDHIST_SHRINE"})
		CHECK_EQUAL(1, many->getNumRealBuilding(type<BuildingTypes>(building)));

	// Not again, also after saving
	build(many, "BUILDING_HINDU_TEMPLE");
	MemoryStream file;
	many->CvCity::write(&file);
	file.Rewind();
	many->CvCity::read(&file);
	CHECK(many->isSecularized());
	CHECK(!many->canSecularize());
}

TEST(the_ai_dissolves_religious_buildings_unless_it_needs_them)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	CvCity* city = foundCity(5, 8);
	city->setHasReligion(type<ReligionTypes>("RELIGION_BUDDHISM"), true, false, false);
	const CivicTypes atheism = type<CivicTypes>("CIVIC_STATE_ATHEISM");
	const int without = player().AI_civicValue(atheism);
	build(city, "BUILDING_BUDDHIST_TEMPLE");
	const CvCityAI& ai = *static_cast<CvCityAI*>(city);
	CHECK(ai.AI_isWorthSecularizing());
	const int with = player().AI_civicValue(atheism);
	CHECK(with > without);
	city->changeExtraHappiness(city->unhappyLevel() - city->happyLevel()); // Now it needs its temple.
	CHECK(!ai.AI_isWorthSecularizing());
}
