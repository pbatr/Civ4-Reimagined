#include "engine/WholeGame.h"

// Permanent alliances: two teams become one, and nobody loses anything.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& teamOf(int i) { return GET_TEAM(player(i).getTeam()); }

static void giveTech(int i, const char* tech)
{
	teamOf(i).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)i, false, false);
}

// Starts a game in which the civilization is the first or the second member of the alliance.
static int start(const char* civilization, bool first)
{
	if (first)
		TestEngine::newGame({civilization, "CIVILIZATION_ROME"});
	else
		TestEngine::newGame({"CIVILIZATION_ROME", civilization});
	player(0).found(4, 5);
	player(1).found(14, 5);
	teamOf(0).meet(player(1).getTeam(), false);
	return first ? 0 : 1;
}

static void unite()
{
	teamOf(0).addTeam(player(1).getTeam());
	CHECK_EQUAL((int)player(0).getTeam(), (int)player(1).getTeam());
	checkTotals("alliance");
}

TEST(the_maya_can_still_farm_everywhere_in_an_alliance)
{
	for (const bool first : {true, false})
	{
		const int maya = start("CIVILIZATION_MAYA", first);
		CvPlot* plot = GC.getMap().plot(player(maya).getCapitalCity()->getX() + 1, 5);
		const ImprovementTypes farm = type<ImprovementTypes>("IMPROVEMENT_FARM");
		plot->setImprovementType(farm);
		CHECK(!plot->isFreshWater());
		CHECK(plot->isIrrigated());
		CHECK(plot->canHaveImprovement(farm, (PlayerTypes)maya));
		const int food = plot->getYield(YIELD_FOOD);
		unite();
		CHECK(teamOf(maya).isIrrigation());
		CHECK(teamOf(maya).isIgnoreIrrigation());
		CHECK(plot->canHaveImprovement(farm, (PlayerTypes)maya));
		plot->setImprovementType(NO_IMPROVEMENT);
		plot->setImprovementType(farm);
		CHECK(plot->isIrrigated());
		CHECK_EQUAL(food, plot->getYield(YIELD_FOOD));
	}
}

TEST(the_ottomans_can_still_draft_without_anger_in_an_alliance)
{
	for (const bool first : {true, false})
		for (const char* whoLearnsIt : {"both", "ottomans", "partner"})
		{
			const int ottomans = start("CIVILIZATION_OTTOMAN", first);
			if (whoLearnsIt[0] != 'p')
				giveTech(ottomans, "TECH_GUNPOWDER");
			if (whoLearnsIt[0] != 'o')
				giveTech(1 - ottomans, "TECH_GUNPOWDER");
			CHECK_EQUAL(whoLearnsIt[0] != 'p', teamOf(ottomans).isNoConscriptUnhappiness());
			unite();
			CHECK(player(ottomans).isConscriptInfidels());
			CHECK(teamOf(ottomans).isNoConscriptUnhappiness());
			CHECK_EQUAL(1, teamOf(ottomans).getNoConscriptUnhappinessCount());
		}
}

TEST(plantations_of_the_netherlands_still_give_more_in_an_alliance)
{
	const BonusTypes spices = type<BonusTypes>("BONUS_SPICES");
	for (const bool first : {true, false})
	{
		const int netherlands = start("CIVILIZATION_NETHERLANDS", first);
		for (int i = 0; i < 2; i++)
			for (const char* tech : {"TECH_CALENDAR", "TECH_THE_WHEEL"})
				giveTech(i, tech);
		giveTech(netherlands, "TECH_CORPORATION");
		for (int i = 0; i < 2; i++)
		{
			CvPlot* plot = GC.getMap().plot(player(i).getCapitalCity()->getX() + 1, 5);
			plot->setBonusType(spices);
			plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_PLANTATION"));
			plot->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
		}
		CHECK_EQUAL(2, player(netherlands).getNumAvailableBonuses(spices));
		CHECK_EQUAL(1, player(1 - netherlands).getNumAvailableBonuses(spices));
		unite();
		for (int i = 0; i < 2; i++)
			CHECK_EQUAL(2, player(i).getNumAvailableBonuses(spices));
		// Nothing stays behind when the resources are gone.
		for (int i = 0; i < 2; i++)
			GC.getMap().plot(player(i).getCapitalCity()->getX() + 1, 5)->setImprovementType(NO_IMPROVEMENT);
		for (int i = 0; i < 2; i++)
			CHECK_EQUAL(0, player(i).getNumAvailableBonuses(spices));
	}
}

TEST(units_in_the_land_of_an_ally_are_not_outside)
{
	start("CIVILIZATION_CHINA", true);
	for (int i = 0; i < 2; i++)
	{
		CvCity* city = player(1 - i).getCapitalCity();
		CHECK_EQUAL(0, player(i).getNumOutsideUnits());
		player(i).initUnit(type<UnitTypes>("UNIT_WARRIOR"), city->getX() + 1, city->getY());
		CHECK_EQUAL(1, player(i).getNumOutsideUnits());
	}
	unite();
	for (int i = 0; i < 2; i++)
		CHECK_EQUAL(0, player(i).getNumOutsideUnits());
}

TEST(a_new_oasis_gives_fresh_water_immediately)
{
	start("CIVILIZATION_CHINA", true);
	CvCity* city = player(0).getCapitalCity();
	CHECK(!city->plot()->isFreshWater());
	const int health = city->goodHealth();
	giveTech(0, "TECH_CROP_ROTATION");
	CvPlot* oasis = GC.getMap().plot(city->getX() + 1, 6);
	CvPlot* farm = GC.getMap().plot(city->getX() + 2, 6);
	farm->setOwner((PlayerTypes)0, false, true);
	farm->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	CHECK(!farm->isIrrigated());
	oasis->setFeatureType(type<FeatureTypes>("FEATURE_OASIS"));
	CHECK(city->plot()->isFreshWater());
	CHECK_EQUAL(health + GC.getDefineINT("FRESH_WATER_HEALTH_CHANGE"), city->goodHealth());
	CHECK(farm->isIrrigated());
}

TEST(sight_through_a_vassal_counts_once_in_an_alliance)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	for (int i = 0; i < 3; i++)
	{
		player(i).found(3 + 6 * i, 5);
		for (int j = 0; j < i; j++)
			teamOf(i).meet(player(j).getTeam(), false);
	}
	CvPlot* city = player(2).getCapitalCity()->plot();
	teamOf(2).setVassal(player(1).getTeam(), true, true);
	CHECK(!city->isVisible(player(0).getTeam(), false));
	unite();
	CHECK(teamOf(2).isVassal(player(0).getTeam()));
	CHECK(teamOf(2).isCapitulated());
	CHECK_EQUAL(1, teamOf(0).getVassalCount());
	CHECK(city->isVisible(player(0).getTeam(), false));
	teamOf(2).setVassal(player(0).getTeam(), false, false);
	CHECK(!city->isVisible(player(0).getTeam(), false));
	CHECK(player(1).getCapitalCity()->plot()->isVisible(player(0).getTeam(), false));
}

// The culture of a plot decays, the culture of a city doesn't.
TEST(lost_culture_never_makes_the_culture_of_a_plot_negative)
{
	start("CIVILIZATION_CHINA", true);
	CvCity* city = player(0).getCapitalCity();
	city->setCulture((PlayerTypes)0, 1000, true, true);
	CvPlot* plot = GC.getMap().plot(city->getX() + 1, city->getY());
	CHECK(plot->getCulture((PlayerTypes)0) > 0);
	plot->setCulture((PlayerTypes)0, 5, true, true);
	city->changeCulture((PlayerTypes)0, -900, true, true);
	CHECK_EQUAL(0, plot->getCulture((PlayerTypes)0));
}
