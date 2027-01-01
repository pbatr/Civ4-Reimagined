#include "Testing.h"
#include "CvDLLWidgetData.h"
#include <cmath>

static CvPlayerAI& player(int id) { return GET_PLAYER((PlayerTypes)id); }

// Player 1's second city, in which player 2 has some culture
static CvCity* threatenedCity(int ownCulture, int foreignCulture)
{
	// The first player is human, so the computer players are 1 and 2.
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_RENAISSANCE");
	player(1).setCivics(type<CivicOptionTypes>("CIVICOPTION_GOVERNMENT"), type<CivicTypes>("CIVIC_DYNASTICISM")); // Everybody starts with Autocracy, which prevents revolts.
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

struct PlotAccess : CvPlot
{
	static void spreadCulture(CvPlot& plot) { (plot.*&PlotAccess::doCulture)(); }
};

// Every turn until the next revolt. Returns false if nothing happens for a long time.
static bool waitForRevolt(CvPlot* plot)
{
	CvCity* city = plot->getPlotCity();
	const int revolts = city->getNumRevolts((PlayerTypes)2);
	city->setOccupationTimer(0);
	for (int turn = 0; turn < 300; turn++)
	{
		PlotAccess::spreadCulture(*plot);
		if (plot->getOwner() == (PlayerTypes)2 || city->getNumRevolts((PlayerTypes)2) > revolts)
			return true;
	}
	return false;
}

TEST(cities_change_sides_after_two_warnings)
{
	CvCity* city = threatenedCity(10, 5000);
	CvPlot* plot = city->plot();
	CvUnit* guard = player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), plot->getX(), plot->getY(), UNITAI_CITY_DEFENSE);
	for (int warning = 1; warning <= 2; warning++)
	{
		const int health = guard->currHitPoints();
		CHECK(waitForRevolt(plot));
		CHECK_EQUAL(1, (int)plot->getOwner());
		CHECK_EQUAL(warning, city->getNumRevolts((PlayerTypes)2));
		CHECK_EQUAL(1 + warning, city->getOccupationTimer());
		CHECK_EQUAL(health - health / 2, guard->currHitPoints());
		// There's no revolt in a city that is still in revolt.
		for (int i = 0; i < 100; i++)
			PlotAccess::spreadCulture(*plot);
		CHECK_EQUAL(warning, city->getNumRevolts((PlayerTypes)2));
	}
	const int cities = player(2).getNumCities();
	CHECK(waitForRevolt(plot));
	CHECK_EQUAL(2, (int)plot->getOwner());
	CHECK_EQUAL(2, (int)plot->getPlotCity()->getOwner());
	CHECK_EQUAL(cities + 1, player(2).getNumCities());
	CHECK_EQUAL(1, player(1).getNumCities());
}

TEST(autocracy_war_and_the_rules_of_the_game_keep_cities)
{
	for (int reason = 0; reason < 4; reason++)
	{
		CvCity* city = threatenedCity(10, 5000);
		CvPlot* plot = city->plot();
		if (reason == 0)
			player(1).setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_AUTOCRACY")).getCivicOptionType(), type<CivicTypes>("CIVIC_AUTOCRACY"));
		else if (reason == 1)
			GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_LIMITED);
		else if (reason == 2)
			GC.getGame().setOption(GAMEOPTION_NO_CITY_FLIPPING, true);
		else
			city->setPreviousOwner((PlayerTypes)2);
		for (int warning = 1; warning <= 5; warning++)
		{
			CHECK(waitForRevolt(plot));
			CHECK_EQUAL(1, (int)plot->getOwner());
			CHECK_EQUAL(warning, city->getNumRevolts((PlayerTypes)2));
		}
		GC.getGame().setOption(GAMEOPTION_NO_CITY_FLIPPING, false);
	}
}

// The city screen shows this probability.
TEST(revolts_are_as_likely_as_shown)
{
	CvCity* city = threatenedCity(1000, 2000);
	CvPlot* plot = city->plot();
	const int strength = city->cultureStrength((PlayerTypes)2);
	while (3 * city->cultureGarrison((PlayerTypes)1) < strength)
	{
		CvUnit* guard = player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), plot->getX(), plot->getY(), UNITAI_CITY_DEFENSE);
		CHECK(guard->getUnitInfo().getCultureGarrisonValue() > 0);
	}
	const int garrison = city->cultureGarrison((PlayerTypes)1);
	const double shown = (double)(strength - garrison) / (strength + 2 * garrison) * city->getRevoltTestProbability()
		/ GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getVictoryDelayPercent();
	CHECK(shown > 0.02 && shown < 0.12);
	int revolts = 0;
	const int turns = 20000;
	for (int turn = 0; turn < turns; turn++)
	{
		PlotAccess::spreadCulture(*plot);
		revolts += city->isOccupation();
		city->setOccupationTimer(0);
		city->changeNumRevolts((PlayerTypes)2, -city->getNumRevolts((PlayerTypes)2));
	}
	const double error = sqrt(shown * (1 - shown) / turns);
	CHECK(fabs((double)revolts / turns - shown) < 5 * error);
}

// A colony that gets a city from its mother country also gets half of its culture, and spreads it on the land around.
TEST(the_new_owner_of_a_legendary_city_spreads_culture_everywhere_around)
{
	CvCity* city = threatenedCity(100000, 0);
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_MARATHON")); // Culture levels need the most culture there.
	const int legendary = CvCity::getCultureThreshold((CultureLevelTypes)(GC.getNumCultureLevelInfos() - 1));
	city->setCulture((PlayerTypes)1, legendary, false, true);
	CvPlot* center = city->plot();
	center->setCulture((PlayerTypes)2, 0, false, false);
	player(2).setParent((PlayerTypes)1);
	city->liberate(false);
	city = center->getPlotCity();
	CHECK_EQUAL(2, (int)city->getOwner());
	CHECK_EQUAL(legendary / 2, city->getCulture((PlayerTypes)2));
	const int inCity = center->getCulture((PlayerTypes)2), nextToCity = plotXY(center->getX(), center->getY(), 1, 0)->getCulture((PlayerTypes)2), farAway = plotXY(center->getX(), center->getY(), 4, 0)->getCulture((PlayerTypes)2);
	CHECK(farAway > legendary / 2);
	CHECK(nextToCity > farAway);
	CHECK(inCity > nextToCity);
}

// The nationality bar of a city shows the chance of a revolt. It has to be the real one.
TEST(the_displayed_chance_of_a_revolt_is_right)
{
	gDLL->addText("TXT_KEY_MISC_CHANCE_OF_REVOLT", L"chance %s1", L"", L"");
	for (const char* speed : {"GAMESPEED_NORMAL", "GAMESPEED_QUICK", "GAMESPEED_MARATHON"})
		for (const int garrison : {0, 50, 100}) // percent of the strength of the foreign culture
		{
			CvCity* city = threatenedCity(100, 1000);
			CvPlot* plot = city->plot();
			GC.getInitCore().setGameSpeed(type<GameSpeedTypes>(speed));
			while (city->cultureGarrison((PlayerTypes)1) * 100 < city->cultureStrength((PlayerTypes)2) * garrison)
				player(1).initUnit(type<UnitTypes>("UNIT_MUSKETMAN"), plot->getX(), plot->getY(), UNITAI_CITY_DEFENSE);
			TestEngine::userInterface().city = city;
			CvWStringBuffer text;
			CvWidgetDataStruct data = {0, 0, false, WIDGET_HELP_NATIONALITY};
			CvDLLWidgetData::getInstance().parseHelp(text, data);
			const std::wstring help = text.getCString();
			const size_t position = help.find(L"chance ");
			const double promised = position == std::wstring::npos ? 0 : std::stod(help.substr(position + 7));
			CHECK_EQUAL(garrison < 100, promised > 0);
			int revolts = 0;
			const int turns = 20000;
			for (int i = 0; i < turns; i++)
			{
				PlotAccess::spreadCulture(*plot);
				const int now = city->getNumRevolts((PlayerTypes)2);
				revolts += now;
				city->changeNumRevolts((PlayerTypes)2, -now);
				city->setOccupationTimer(0);
			}
			const double expected = promised / 100 * turns;
			CHECK(std::abs(revolts - expected) <= 5 * std::sqrt(expected) + expected / 50);
		}
}

// A vassal becomes free if it loses much land, or if its master does. A city that the master gives to the vassal is no loss.
TEST(a_gift_of_the_master_does_not_count_as_a_loss)
{
	CvCity* city = threatenedCity(1000, 0);
	CvPlot* center = city->plot();
	GET_TEAM((TeamTypes)2).setVassal((TeamTypes)1, true, false);
	player(2).setParent((PlayerTypes)1);
	CvTeam& vassal = GET_TEAM((TeamTypes)2);
	CvTeam& master = GET_TEAM((TeamTypes)1);
	const int masterLand = master.getTotalLand() - vassal.getMasterPower(), vassalLand = vassal.getTotalLand(false) - vassal.getVassalPower(), land = vassal.getTotalLand(false);
	city->liberate(false);
	CHECK_EQUAL(2, (int)center->getOwner());
	CHECK(vassal.isVassal((TeamTypes)1));
	CHECK(vassal.getTotalLand(false) > land);
	CHECK_EQUAL(masterLand, master.getTotalLand() - vassal.getMasterPower());
	CHECK_EQUAL(vassalLand, vassal.getTotalLand(false) - vassal.getVassalPower());
}
