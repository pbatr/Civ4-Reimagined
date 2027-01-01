#include "Testing.h"

// Effects of civics that show up in special moments: a conquest, a revolt, an upgrade, a missionary.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

// The first civilization has two cities, and so has the second one. Nobody has unique powers that matter here.
static void start(const char* era = "ERA_MEDIEVAL")
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_JAPAN"}, era);
	player(0).found(4, 4);
	player(0).found(4, 12);
	player(1).found(15, 4);
	player(1).found(15, 12);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < 2; i++)
	{
		player(i).setCurrentEra(type<EraTypes>(era));
		CHECK(player(i).getCapitalCity() != NULL);
	}
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		for (int j = 0; j < 2; j++)
			GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)j, true, false, NO_TEAM, false);
}

static CvCity* cityAt(int x, int y)
{
	CvCity* city = GC.getMap().plot(x, y)->getPlotCity();
	CHECK(city);
	return city;
}

static void adopt(int owner, const char* civic)
{
	const CivicTypes adopted = type<CivicTypes>((std::string("CIVIC_") + civic).c_str());
	player(owner).setCivics((CivicOptionTypes)GC.getCivicInfo(adopted).getCivicOptionType(), adopted);
	CHECK(player(owner).isCivic(adopted));
}

TEST(dynasticism_calms_only_the_capital)
{
	start();
	CvCity *capital = cityAt(4, 4), *other = cityAt(4, 12);
	for (CvCity* city : {capital, other})
	{
		city->setPopulation(12);
		CHECK(city->unhappyLevel() >= 12);
	}
	adopt(0, "DYNASTICISM");
	CHECK(capital->isCapital());
	CHECK_EQUAL(0, capital->unhappyLevel());
	CHECK_EQUAL(0, capital->angryPopulation());
	CHECK(other->unhappyLevel() >= 12);
	CHECK(other->angryPopulation() > 0);
}

TEST(crowded_cities_are_calmer_with_state_atheism_and_angrier_with_the_warrior_code)
{
	start();
	CvCity* city = cityAt(4, 12);
	city->setPopulation(20);
	const int usual = city->unhappyLevel();
	CHECK(usual >= 20);
	const CivicTypes before = player(0).getCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_STATE_ATHEISM")).getCivicOptionType());
	adopt(0, "STATE_ATHEISM");
	CHECK_EQUAL(usual - 2, city->unhappyLevel());
	player(0).setCivics((CivicOptionTypes)GC.getCivicInfo(before).getCivicOptionType(), before);
	CHECK_EQUAL(usual, city->unhappyLevel());
	adopt(0, "WARRIOR_CODE");
	CHECK_EQUAL(usual + 4, city->unhappyLevel());
}

TEST(autocracy_has_neither_great_people_nor_revolting_cities)
{
	start();
	CvCity* city = cityAt(4, 12);
	city->setPopulation(8);
	city->changeBaseGreatPeopleRate(6);
	const BuildingTypes library = type<BuildingTypes>("BUILDING_LIBRARY");
	CHECK(city->getGreatPeopleRate() >= 6);
	city->changeNumRevolts((PlayerTypes)1, GC.getNUM_WARNING_REVOLTS());
	CHECK(city->canCultureFlip((PlayerTypes)1));

	adopt(0, "AUTOCRACY");
	CHECK_EQUAL(0, city->getGreatPeopleRate());
	CHECK_EQUAL(0, city->getAdditionalGreatPeopleRateByBuilding(library));
	CHECK_EQUAL(0, city->getAdditionalGreatPeopleRateBySpecialist(type<SpecialistTypes>("SPECIALIST_SCIENTIST"), 1));
	const int progress = city->getGreatPeopleProgress();
	city->doTurn();
	CHECK_EQUAL(progress, city->getGreatPeopleProgress());
	CHECK(!city->canCultureFlip((PlayerTypes)1));
}

TEST(cities_do_not_resist_totalitarian_conquerors)
{
	for (const bool totalitarian : {false, true})
	{
		start();
		team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		CvCity* city = cityAt(15, 12);
		city->setPopulation(8);
		const CvPlot *near = GC.getMap().plot(16, 12), *far = GC.getMap().plot(17, 12);
		for (int x : {16, 17})
			GC.getMap().plot(x, 12)->setCulture((PlayerTypes)1, 500, true, false);
		if (totalitarian)
			adopt(0, "TOTALITARIANISM");
		player(0).acquireCity(city, true, false, true);
		city = cityAt(15, 12);
		CHECK_EQUAL(0, city->getOwner());
		CHECK_EQUAL(totalitarian, city->getOccupationTimer() == 0);
		CHECK_EQUAL(totalitarian, near->getCulture((PlayerTypes)1) == 0);
		CHECK(far->getCulture((PlayerTypes)1) > 0);
	}
}

TEST(central_planning_closes_only_foreign_corporations)
{
	start("ERA_MODERN");
	const CorporationTypes ours = type<CorporationTypes>("CORPORATION_1"), theirs = type<CorporationTypes>("CORPORATION_2");
	GC.getGame().setHeadquarters(ours, cityAt(4, 4), false);
	GC.getGame().setHeadquarters(theirs, cityAt(15, 4), false);
	CHECK(player(0).isActiveCorporation(ours));
	CHECK(player(0).isActiveCorporation(theirs));
	adopt(0, "CENTRAL_PLANNING");
	CHECK(player(0).isActiveCorporation(ours));
	CHECK(!player(0).isActiveCorporation(theirs));
	CHECK(player(1).isActiveCorporation(ours));
	CHECK(player(1).isActiveCorporation(theirs));
}

TEST(foreign_missionaries_stay_out_of_fanatic_and_atheist_countries)
{
	const ReligionTypes ours = type<ReligionTypes>("RELIGION_JUDAISM"), theirs = type<ReligionTypes>("RELIGION_CHRISTIANITY");
	for (const char* civic : {"", "FANATICISM", "STATE_ATHEISM"})
	{
		const std::string name = civic;
		start();
		team(0).signOpenBorders((TeamTypes)1);
		GC.getGame().setHolyCity(ours, cityAt(4, 4), false);
		GC.getGame().setHolyCity(theirs, cityAt(15, 4), false);
		player(0).setLastStateReligion(ours);
		if (name != "")
			adopt(0, civic);
		CvCity* city = cityAt(4, 12);
		city->setHasReligion(ours, false, false, false);
		city->setHasReligion(theirs, false, false, false);
		city->setPopulation(20);
		CvUnit *guest = player(1).initUnit(type<UnitTypes>("UNIT_CHRISTIAN_MISSIONARY"), 4, 13), *believer = player(1).initUnit(type<UnitTypes>("UNIT_JEWISH_MISSIONARY"), 4, 13);
		CHECK_EQUAL(name == "", guest->canSpread(city->plot(), theirs));
		const bool stateReligion = player(0).getStateReligion() == ours;
		CHECK_EQUAL(name == "" || stateReligion, believer->canSpread(city->plot(), ours));
		// Our own missionaries may still do it.
		CHECK(player(0).initUnit(type<UnitTypes>("UNIT_CHRISTIAN_MISSIONARY"), 4, 13)->canSpread(city->plot(), theirs));
	}
}

TEST(standing_armies_upgrade_for_less)
{
	start();
	CvUnit* unit = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 4, 4);
	const UnitTypes better = type<UnitTypes>("UNIT_AXEMAN");
	const int usual = unit->upgradePrice(better);
	CHECK(usual > 20);
	adopt(0, "STANDING_ARMY");
	CHECK_EQUAL(usual - usual * 25 / 100, unit->upgradePrice(better));
}

TEST(warriors_abroad_cost_nothing_with_the_warrior_code)
{
	start();
	team(0).signOpenBorders((TeamTypes)1);
	for (int i = 0; i < 20; i++)
		player(0).initUnit(type<UnitTypes>("UNIT_AXEMAN"), 15, 5);
	CHECK_EQUAL(20, player(0).getNumOutsideUnits());
	CHECK(player(0).calculateUnitSupply() > 0);
	adopt(0, "WARRIOR_CODE");
	CHECK_EQUAL(0, player(0).calculateUnitSupply());
}

TEST(city_states_and_bureaucracy_change_the_costs_of_many_cities)
{
	start();
	CvCity* city = cityAt(4, 12);
	const int usual = city->calculateNumCitiesMaintenanceTimes100(), distance = city->calculateDistanceMaintenanceTimes100();
	CHECK(usual > 10);
	adopt(0, "BUREAUCRACY");
	CHECK_EQUAL(usual / 2, city->calculateNumCitiesMaintenanceTimes100());
	CHECK_EQUAL(distance, city->calculateDistanceMaintenanceTimes100());
	adopt(0, "CITY_STATES");
	CHECK_EQUAL(usual * 150 / 100, city->calculateNumCitiesMaintenanceTimes100()); // both together: +100% and -50%
}
