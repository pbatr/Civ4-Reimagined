// Instability builds up until it causes a civil war, an inflation crisis or a famine.
#include "Testing.h"
#include "engine/MemoryStream.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static const PlayerTypes BARBARIANS = (PlayerTypes)BARBARIAN_PLAYER;

// The civics of both players don't change how fast instability grows.
static void newGame()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	for (int i = 0; i < 2; i++)
	{
		for (const char* civic : {"CIVIC_AUTOCRACY", "CIVIC_DIRECT_RULE", "CIVIC_INDIVIDUALISM", "CIVIC_GUILDS", "CIVIC_PANTHEON", "CIVIC_CONSCRIPTION"})
			player(i).setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>(civic)).getCivicOptionType(), type<CivicTypes>(civic));
		for (int j = 0; j < NUM_CRISIS_TYPES; j++)
			CHECK_EQUAL(0, player(i).getCivicInstabilitySum((CrisisTypes)j));
		CHECK_EQUAL(IDEOLOGY_AUTHORITARIANISM, player(i).getIdeology());
		player(i).resetInstabilityProgress();
	}
}

static CvCity* foundCity(int owner, int x, int y, int population = 1)
{
	player(owner).found(x, y);
	CvCity* city = GC.getMap().plot(x, y)->getPlotCity();
	if (city == NULL)
		throw std::runtime_error("no city was founded");
	city->setPopulation(population);
	player(owner).resetInstabilityProgress();
	return city;
}

static CvCity* foundRichCity(int owner, int x, int y)
{
	CvCity* city = foundCity(owner, x, y);
	city->changeBaseYieldRate(YIELD_COMMERCE, 40);
	return city;
}

static void giveUnits(int owner, const char* unit, int count, int x, int y)
{
	for (int i = 0; i < count; i++)
		player(owner).initUnit(type<UnitTypes>(unit), x, y, UNITAI_CITY_DEFENSE);
}

static void giveTech(int owner, const char* tech)
{
	GET_TEAM(player(owner).getTeam()).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)owner, false, false);
}

static void makeIdeology(int owner, IdeologyTypes ideology, const char* tech)
{
	giveTech(owner, tech);
	player(owner).changeIdeologyInfluence(ideology, 1000);
	player(owner).updateIdeology();
	CHECK_EQUAL(ideology, player(owner).getIdeology());
	player(owner).resetInstabilityProgress();
}

// -------- Building up instability --------

TEST(all_kinds_of_instability_count_towards_the_total)
{
	newGame();
	player(0).changePoliticalInstabilityProgress(1, "test");
	player(0).changeEconomicInstabilityProgress(20, "test");
	player(0).changeHealthInstabilityProgress(300, "test");
	CHECK_EQUAL(1, player(0).getPoliticalInstabilityProgress());
	CHECK_EQUAL(20, player(0).getEconomicInstabilityProgress());
	CHECK_EQUAL(300, player(0).getHealthInstabilityProgress());
	CHECK_EQUAL(321, player(0).getInstabilityProgress());
	CHECK_EQUAL(0, player(1).getInstabilityProgress());
}

TEST(barbarians_have_no_instability)
{
	newGame();
	GET_PLAYER(BARBARIANS).changePoliticalInstabilityProgress(10, "test");
	GET_PLAYER(BARBARIANS).changeEconomicInstabilityProgress(10, "test");
	GET_PLAYER(BARBARIANS).changeHealthInstabilityProgress(10, "test");
	CHECK_EQUAL(0, GET_PLAYER(BARBARIANS).getInstabilityProgress());
}

TEST(instability_does_not_grow_during_a_crisis)
{
	newGame();
	player(0).setIsFamineCrisis(true);
	player(0).changePoliticalInstabilityProgress(10, "test");
	player(0).changeEconomicInstabilityProgress(10, "test");
	player(0).changeHealthInstabilityProgress(10, "test");
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
}

TEST(new_techs_unsettle_authoritarian_civs)
{
	newGame();
	giveTech(0, "TECH_CIVIL_SERVICE");
	const int era = GC.getTechInfo(type<TechTypes>("TECH_CIVIL_SERVICE")).getEra();
	CHECK_EQUAL(3 + 2 * era, player(0).getPoliticalInstabilityProgress());
	CHECK_EQUAL(0, player(1).getInstabilityProgress());
}

TEST(new_techs_do_not_unsettle_liberal_civs)
{
	newGame();
	makeIdeology(0, IDEOLOGY_LIBERALISM, "TECH_LIBERALISM");
	giveTech(0, "TECH_CIVIL_SERVICE");
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
}

TEST(starting_techs_cause_no_instability)
{
	newGame();
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getCivilizationInfo(player(0).getCivilizationType()).isCivilizationFreeTechs(i))
			giveTech(0, GC.getTechInfo((TechTypes)i).getType());
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
}

TEST(a_late_start_causes_no_instability)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE");
	GC.getGame().initFreeState(); // gives the starting techs
	CHECK(GET_TEAM(player(0).getTeam()).isHasTech(type<TechTypes>("TECH_CIVIL_SERVICE")));
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
	CHECK_EQUAL(0, player(1).getInstabilityProgress());
}

TEST(inherited_techs_do_not_unsettle_new_colonies)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND"});
	GC.getGame().setFinalInitialized(false); // the map isn't finished yet
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getX() == 0 || plot->getX() == 10)
		{
			plot->setPlotType(PLOT_OCEAN, false, false);
			plot->setTerrainType(type<TerrainTypes>("TERRAIN_COAST"), false, false);
		}
	}
	GC.getMap().recalculateAreas();
	GC.getGame().setFinalInitialized(true);
	foundCity(0, 5, 5);
	CvCity* overseas = foundCity(0, 14, 5);
	foundCity(0, 14, 12);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getEra() < ERA_RENAISSANCE)
			giveTech(0, GC.getTechInfo((TechTypes)i).getType());
	CHECK(player(0).splitEmpire(overseas->getArea()));
	CHECK(player(1).isAlive());
	CHECK_EQUAL(0, player(1).getParent());
	CHECK_EQUAL(2, player(1).getNumCities());
	CHECK(GET_TEAM(player(1).getTeam()).isHasTech(type<TechTypes>("TECH_CIVIL_SERVICE")));
	CHECK_EQUAL(0, player(1).getPoliticalInstabilityProgress());
	CHECK(player(1).getInstabilityProgress() < player(1).getInstabilityThreshold() / 10);
}

TEST(new_cities_cause_health_instability)
{
	newGame();
	player(0).initCity(5, 5, true, true);
	CHECK_EQUAL(1, player(0).getHealthInstabilityProgress());
}

TEST(losing_the_capital_causes_political_instability)
{
	newGame();
	CvCity* capital = foundCity(0, 5, 5);
	foundCity(0, 12, 12);
	CHECK(capital->isCapital());
	player(1).acquireCity(capital, false, true, true);
	CHECK_EQUAL(25, player(0).getPoliticalInstabilityProgress());
}

TEST(angry_citizens_cause_political_instability)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5);
	city->doInstability();
	CHECK_EQUAL(0, player(0).getPoliticalInstabilityProgress());
	while (city->angryPopulation() == 0)
		city->changePopulation(1);
	const int expected = std::min(9, 3 * city->angryPopulation());
	city->doInstability();
	CHECK_EQUAL(expected, player(0).getPoliticalInstabilityProgress());
	city->changePopulation(10);
	player(0).resetInstabilityProgress();
	city->doInstability();
	CHECK_EQUAL(9, player(0).getPoliticalInstabilityProgress()); // no more than 9 for each city
}

TEST(unhealthy_cities_cause_health_instability)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5);
	player(0).changeExtraHealth(-city->healthRate());
	CHECK_EQUAL(0, city->healthRate());
	city->doInstability();
	CHECK_EQUAL(0, player(0).getHealthInstabilityProgress());
	player(0).changeExtraHealth(-2);
	city->doInstability();
	CHECK_EQUAL(2, player(0).getHealthInstabilityProgress());
	player(0).changeExtraHealth(-10);
	player(0).resetInstabilityProgress();
	city->doInstability();
	CHECK_EQUAL(3, player(0).getHealthInstabilityProgress()); // no more than 3 for each city
}

TEST(foreign_religions_cause_political_instability)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5);
	const ReligionTypes own = type<ReligionTypes>("RELIGION_BUDDHISM"), foreign = type<ReligionTypes>("RELIGION_HINDUISM");
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	player(0).setLastStateReligion(own);
	CHECK_EQUAL(own, player(0).getStateReligion());
	player(0).resetInstabilityProgress();
	city->setHasReligion(own, true, false);
	CHECK_EQUAL(0, player(0).getPoliticalInstabilityProgress());
	city->setHasReligion(foreign, true, false);
	CHECK_EQUAL(1, player(0).getPoliticalInstabilityProgress());
}

TEST(foreign_corporations_cause_economic_instability)
{
	newGame();
	CvCity* headquarters = foundCity(1, 14, 14);
	CvCity* city = foundCity(0, 5, 5);
	const CorporationTypes corporation = (CorporationTypes)0;
	GC.getGame().setHeadquarters(corporation, headquarters, false);
	player(0).resetInstabilityProgress();
	player(1).resetInstabilityProgress();
	city->setHasCorporation(corporation, true, false);
	CHECK_EQUAL(1, player(0).getEconomicInstabilityProgress());
	CHECK_EQUAL(0, player(1).getEconomicInstabilityProgress());
}

TEST(blockades_cause_economic_instability)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5);
	city->setPlundered(true);
	CHECK_EQUAL(3, player(0).getEconomicInstabilityProgress());
	city->setPlundered(false);
	CHECK_EQUAL(3, player(0).getEconomicInstabilityProgress());
}

TEST(pillaging_causes_health_instability_for_the_owner)
{
	TestEngine::newGame({"CIVILIZATION_MALI", "CIVILIZATION_FRANCE"});
	CHECK(!player(0).isNoPillage()); // Protective leaders can't be pillaged
	foundCity(0, 5, 5);
	GET_TEAM(player(1).getTeam()).declareWar(player(0).getTeam(), false, NO_WARPLAN);
	CvPlot* plot = GC.getMap().plot(6, 5);
	CHECK_EQUAL(0, plot->getOwner());
	plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FARM"));
	CvUnit* unit = player(1).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 6, 5, UNITAI_ATTACK);
	CHECK(unit->pillage());
	CHECK_EQUAL(1, player(0).getHealthInstabilityProgress());
	CHECK_EQUAL(0, player(1).getHealthInstabilityProgress());
}

TEST(barbarians_in_the_empire_cause_political_instability)
{
	newGame();
	foundCity(0, 5, 5);
	GET_PLAYER(BARBARIANS).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 6, 5, UNITAI_ATTACK)->doTurn();
	CHECK_EQUAL(1, player(0).getPoliticalInstabilityProgress());
	GET_PLAYER(BARBARIANS).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 15, 15, UNITAI_ATTACK)->doTurn();
	CHECK_EQUAL(1, player(0).getPoliticalInstabilityProgress());
}

TEST(low_gold_reserves_cause_economic_instability)
{
	newGame();
	foundRichCity(0, 5, 5);
	const int commerce = player(0).calculateTotalCommerce();
	CHECK(commerce > 0);
	player(0).setGold(0);
	player(0).updateEconomicInstabilityFromCurrencyDevaluation();
	CHECK_EQUAL(3, player(0).getEconomicInstabilityProgress());
	player(0).resetInstabilityProgress();
	player(0).setGold(commerce);
	player(0).updateEconomicInstabilityFromCurrencyDevaluation();
	CHECK_EQUAL(0, player(0).getEconomicInstabilityProgress());
}

TEST(only_civs_with_currency_suffer_from_low_gold_reserves)
{
	newGame();
	foundRichCity(0, 5, 5);
	player(0).setGold(0);
	player(0).doInstability();
	const int before = player(0).getEconomicInstabilityProgress();
	giveTech(0, "TECH_CURRENCY");
	player(0).resetInstabilityProgress();
	player(0).doInstability();
	CHECK_EQUAL(before + 3, player(0).getEconomicInstabilityProgress());
}

TEST(rapid_economic_growth_causes_instability)
{
	newGame();
	foundRichCity(0, 5, 5);
	const int commerce = player(0).calculateTotalCommerce();
	GC.getGame().setGameTurn(50);
	player(0).updateEconomyHistory(40, commerce);
	player(0).updateEconomicInstabilityFromEconomicGrowth();
	CHECK_EQUAL(0, player(0).getEconomicInstabilityProgress());
	player(0).updateEconomyHistory(40, commerce / 2);
	player(0).updateEconomicInstabilityFromEconomicGrowth();
	CHECK_EQUAL(2, player(0).getEconomicInstabilityProgress());
}

TEST(only_liberal_civs_suffer_from_economic_stagnation)
{
	newGame();
	foundRichCity(0, 5, 5);
	GC.getGame().setGameTurn(50);
	player(0).updateEconomyHistory(49, player(0).calculateTotalCommerce());
	player(0).updateEconomicInstabilityFromLiberalEconomicStagnation();
	CHECK_EQUAL(0, player(0).getEconomicInstabilityProgress());
	makeIdeology(0, IDEOLOGY_LIBERALISM, "TECH_LIBERALISM");
	player(0).updateEconomyHistory(49, player(0).calculateTotalCommerce());
	player(0).updateEconomicInstabilityFromLiberalEconomicStagnation();
	CHECK_EQUAL(5, player(0).getEconomicInstabilityProgress());
}

TEST(negative_income_causes_economic_instability)
{
	newGame();
	player(0).updateEconomicInstabilityFromNegativeIncome();
	CHECK_EQUAL(0, player(0).getEconomicInstabilityProgress());
	player(0).changeGoldPerTurnByPlayer((PlayerTypes)1, -10);
	CHECK(player(0).calculateGoldRate() < 0);
	player(0).updateEconomicInstabilityFromNegativeIncome();
	CHECK_EQUAL(1, player(0).getEconomicInstabilityProgress());
}

TEST(more_debt_causes_more_economic_instability)
{
	const int debts[][2] = {{10, 1}, {39, 1}, {40, 2}, {80, 4}, {100, 5}, {1000, 5}};
	for (const auto& [debt, instability] : debts)
	{
		newGame();
		player(0).setGold(-debt);
		player(0).doTurn();
		CHECK_EQUAL(0, player(0).getGold());
		CHECK_EQUAL(instability, player(0).getEconomicInstabilityProgress());
	}
}

TEST(sacrificing_population_causes_political_instability)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5, 10);
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_LABOR"), type<CivicTypes>("CIVIC_SLAVERY"));
	city->pushOrder(ORDER_CONSTRUCT, type<BuildingTypes>("BUILDING_BARRACKS"), -1, false, false, 0, true);
	const HurryTypes sacrifice = type<HurryTypes>("HURRY_POPULATION_BUILDINGS");
	CHECK(city->canHurry(sacrifice));
	player(0).resetInstabilityProgress();
	city->hurry(sacrifice);
	CHECK(city->getPopulation() < 10);
	CHECK_EQUAL(1, player(0).getPoliticalInstabilityProgress());
}

TEST(buying_with_gold_causes_no_instability)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5);
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_MILITARY"), type<CivicTypes>("CIVIC_MERCENARIES"));
	player(0).setGold(10000);
	city->pushOrder(ORDER_TRAIN, type<UnitTypes>("UNIT_WARRIOR"), UNITAI_ATTACK);
	player(0).resetInstabilityProgress();
	city->hurry(type<HurryTypes>("HURRY_GOLD_UNITS"));
	CHECK(player(0).getGold() < 10000);
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
}

// A city whose citizens are all healthy and happy
static CvCity* foundContentCity(int owner, int population)
{
	player(owner).changeExtraHealth(100);
	player(owner).changeExtraHappiness(100);
	return foundCity(owner, 5, 5, population);
}

TEST(growing_cities_cause_health_instability)
{
	newGame();
	CvCity* city = foundContentCity(0, 1);
	city->doTurn();
	CHECK_EQUAL(1, city->getPopulation());
	CHECK_EQUAL(0, player(0).getHealthInstabilityProgress());
	city->setFood(city->growthThreshold());
	city->doTurn();
	CHECK_EQUAL(2, city->getPopulation());
	CHECK_EQUAL(1, player(0).getHealthInstabilityProgress());
}

TEST(only_communist_civs_suffer_from_food_shortages)
{
	newGame();
	CvCity* city = foundContentCity(0, 25);
	city->setFood(1000);
	CHECK(city->foodDifference() < 0);
	const auto turn = [&]()
	{
		city->setPopulation(25);
		city->setFood(city->growthThreshold() - 1);
		player(0).resetInstabilityProgress();
		city->doTurn();
	};
	turn();
	CHECK_EQUAL(0, player(0).getHealthInstabilityProgress());
	makeIdeology(0, IDEOLOGY_COMMUNISM, "TECH_UTOPIA");
	turn();
	CHECK_EQUAL(3, player(0).getHealthInstabilityProgress());
}

// -------- When a crisis starts and ends --------

TEST(the_threshold_depends_on_game_speed_and_starting_era)
{
	newGame();
	const int base = GC.getDefineINT("CRISIS_THRESHOLD");
	CHECK_EQUAL(base, player(0).getInstabilityThreshold());
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_MARATHON"));
	CHECK_EQUAL(base * 3, player(0).getInstabilityThreshold());
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_NORMAL"));
	GC.getInitCore().setEra(type<EraTypes>("ERA_INDUSTRIAL"));
	CHECK_EQUAL(base * GC.getEraInfo(type<EraTypes>("ERA_INDUSTRIAL")).getCrisisPercent() / 100, player(0).getInstabilityThreshold());
	CHECK(player(0).getInstabilityThreshold() < base);
}

TEST(every_crisis_raises_the_threshold_for_the_next_one)
{
	newGame();
	const int before = player(0).getInstabilityThreshold();
	player(0).changeCrisisCount(2);
	CHECK_EQUAL(before + 2 * GC.getDefineINT("CRISIS_THRESHOLD_INCREASE"), player(0).getInstabilityThreshold());
}

TEST(difficulty_changes_the_threshold_only_for_the_ai)
{
	newGame();
	const int human = player(0).getInstabilityThreshold();
	GC.getGame().setHandicapType(type<HandicapTypes>("HANDICAP_DEITY"));
	CHECK_EQUAL(human, player(0).getInstabilityThreshold());
	CHECK_EQUAL(human * GC.getHandicapInfo(type<HandicapTypes>("HANDICAP_DEITY")).getAIInstabilityThresholdModifier() / 100, player(1).getInstabilityThreshold());
	CHECK(player(1).getInstabilityThreshold() > human);
}

TEST(a_crisis_starts_when_instability_reaches_the_threshold)
{
	newGame();
	const int threshold = player(0).getInstabilityThreshold();
	player(0).changePoliticalInstabilityProgress(threshold - 1, "test");
	player(0).checkInstabilityProgressThreshold();
	CHECK(!player(0).isCrisis());
	player(0).changePoliticalInstabilityProgress(1, "test");
	player(0).checkInstabilityProgressThreshold();
	CHECK(player(0).isCrisis());
	CHECK_EQUAL(1, player(0).getCrisisCount());
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
	CHECK_EQUAL(0, player(0).getPoliticalInstabilityProgress());
}

TEST(the_kind_of_instability_decides_the_kind_of_crisis)
{
	newGame();
	player(0).changePoliticalInstabilityProgress(1000, "test");
	player(0).checkInstabilityProgressThreshold();
	CHECK(player(0).isCivilWarCrisis() && !player(0).isInflationCrisis() && !player(0).isFamineCrisis());
	newGame();
	player(0).changeEconomicInstabilityProgress(1000, "test");
	player(0).checkInstabilityProgressThreshold();
	CHECK(!player(0).isCivilWarCrisis() && player(0).isInflationCrisis() && !player(0).isFamineCrisis());
	newGame();
	player(0).changeHealthInstabilityProgress(1000, "test");
	player(0).checkInstabilityProgressThreshold();
	CHECK(!player(0).isCivilWarCrisis() && !player(0).isInflationCrisis() && player(0).isFamineCrisis());
}

TEST(no_crisis_starts_during_a_golden_age)
{
	newGame();
	player(0).changePoliticalInstabilityProgress(1000, "test");
	player(0).changeGoldenAgeTurns(5);
	player(0).checkInstabilityProgressThreshold();
	CHECK(!player(0).isCrisis());
	CHECK_EQUAL(1000, player(0).getInstabilityProgress());
}

TEST(instability_does_not_grow_during_a_golden_age)
{
	newGame();
	player(0).changePoliticalInstabilityProgress(10, "test");
	player(0).changeGoldenAgeTurns(1);
	player(0).changePoliticalInstabilityProgress(1, "test");
	player(0).changeEconomicInstabilityProgress(1, "test");
	player(0).changeHealthInstabilityProgress(1, "test");
	CHECK_EQUAL(10, player(0).getInstabilityProgress());
	player(0).changePoliticalInstabilityProgress(-4, "test");
	CHECK_EQUAL(6, player(0).getInstabilityProgress());
	player(0).changeGoldenAgeTurns(-1);
	player(0).changeHealthInstabilityProgress(1, "test");
	CHECK_EQUAL(7, player(0).getInstabilityProgress());
}

TEST(the_length_of_a_crisis_depends_on_the_game_speed)
{
	newGame();
	const int base = GC.getDefineINT("BASE_CRISIS_LENGTH");
	CHECK_EQUAL(base, GC.getGame().getCrisisLength());
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>("GAMESPEED_MARATHON"));
	CHECK_EQUAL(base * 3, GC.getGame().getCrisisLength());
}

TEST(a_crisis_ends_with_a_choice)
{
	for (int kind = 0; kind < 3; kind++)
	{
		newGame();
		foundCity(0, 5, 5);
		player(0).setGold(10000);
		const int health = player(0).getUnhealthyPopulationModifier();
		if (kind == 0)
			player(0).changePoliticalInstabilityProgress(1000, "test");
		else if (kind == 1)
			player(0).changeEconomicInstabilityProgress(1000, "test");
		else
			player(0).changeHealthInstabilityProgress(1000, "test");
		for (int turn = 1; turn <= GC.getGame().getCrisisLength(); turn++)
		{
			player(0).doTurn();
			CHECK(player(0).isCrisis());
			CHECK_EQUAL(turn, player(0).getCrisisTurns());
		}
		CHECK(!player(0).isChoosingCrisisReward());
		player(0).doTurn();
		CHECK(!player(0).isCrisis());
		CHECK_EQUAL(0, player(0).getCrisisTurns());
		CHECK(player(0).isChoosingCrisisReward());
		CHECK(!player(0).isGoldenAge());
		CHECK_EQUAL(health, player(0).getUnhealthyPopulationModifier());
	}
}

// -------- Effects of a civil war --------

TEST(part_of_the_army_joins_the_rebels)
{
	newGame();
	foundCity(1, 4, 4);
	foundCity(1, 10, 10);
	foundCity(1, 16, 16);
	giveUnits(1, "UNIT_AXEMAN", 30, 4, 4);
	const int barbarians = GET_PLAYER(BARBARIANS).getNumUnits();
	player(1).setGold(10000);
	player(1).changePoliticalInstabilityProgress(1000, "test");
	player(1).doTurn();
	CHECK(player(1).isCivilWarCrisis());

	int rebels = 0, loop;
	for (CvUnit* unit = GET_PLAYER(BARBARIANS).firstUnit(&loop); unit != NULL; unit = GET_PLAYER(BARBARIANS).nextUnit(&loop))
	{
		rebels += unit->getUnitType() == type<UnitTypes>("UNIT_AXEMAN");
		CHECK(unit->getImmobileTimer() > 0);
		CHECK_EQUAL(1, unit->plot()->getOwner());
		CHECK(!unit->plot()->isCity());
		CHECK(unit->plot()->getWorkingCity() != player(1).getCapitalCity());
	}
	CHECK_EQUAL(34 * 30 / 100, rebels);
	CHECK_EQUAL(barbarians + rebels, GET_PLAYER(BARBARIANS).getNumUnits());
	int loyal = 0;
	for (CvUnit* unit = player(1).firstUnit(&loop); unit != NULL; unit = player(1).nextUnit(&loop))
		loyal += unit->getUnitType() == type<UnitTypes>("UNIT_AXEMAN");
	CHECK_EQUAL(30 - rebels, loyal);
}

TEST(rebels_keep_their_experience_and_promotions)
{
	newGame();
	foundCity(1, 4, 4);
	foundCity(1, 10, 10);
	const PromotionTypes promotion = type<PromotionTypes>("PROMOTION_COMBAT1");
	for (int i = 0; i < 30; i++)
	{
		CvUnit* unit = player(1).initUnit(type<UnitTypes>("UNIT_AXEMAN"), 4, 4, UNITAI_CITY_DEFENSE);
		unit->setExperience(7);
		unit->setLevel(3);
		unit->setHasPromotion(promotion, true);
	}
	player(1).setGold(10000);
	player(1).changePoliticalInstabilityProgress(1000, "test");
	player(1).doTurn();
	int loop;
	CvUnit* rebel = GET_PLAYER(BARBARIANS).firstUnit(&loop);
	CHECK(rebel != NULL);
	if (rebel != NULL)
	{
		CHECK_EQUAL(7, rebel->getExperience());
		CHECK_EQUAL(3, rebel->getLevel());
		CHECK(rebel->isHasPromotion(promotion));
	}
}

TEST(angry_cities_create_rebels_during_a_civil_war)
{
	newGame();
	foundCity(1, 4, 4);
	foundCity(1, 10, 10, 15);
	CHECK_EQUAL(0, GET_PLAYER(BARBARIANS).getNumUnits());
	player(1).setGold(10000);
	player(1).changePoliticalInstabilityProgress(1000, "test");
	player(1).doTurn();
	CHECK(GET_PLAYER(BARBARIANS).getNumUnits() > 0);
}

TEST(civil_war_and_inflation_make_cities_unhappier)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5, 10);
	const int before = city->getOvercrowdingPercentAnger();
	CHECK(before > 0);
	player(0).setIsCivilWarCrisis(true);
	CHECK_EQUAL(before * 3 / 2, city->getOvercrowdingPercentAnger());
	player(0).setIsCivilWarCrisis(false);
	player(0).setIsInflationCrisis(true);
	CHECK_EQUAL(before * 3 / 2, city->getOvercrowdingPercentAnger());
	player(0).setIsInflationCrisis(false);
	CHECK_EQUAL(before, city->getOvercrowdingPercentAnger());
}

// -------- Effects of an inflation crisis --------

TEST(inflation_destroys_most_of_the_treasury_once)
{
	newGame();
	player(0).setGold(1000);
	player(0).changeEconomicInstabilityProgress(1000, "test");
	player(0).doTurn();
	CHECK(player(0).isInflationCrisis());
	const int income = player(0).calculateGoldRate();
	CHECK_EQUAL(250 + income, player(0).getGold());
	player(0).doTurn();
	CHECK_EQUAL(250 + 2 * income, player(0).getGold());
}

TEST(inflation_makes_rushing_production_expensive)
{
	newGame();
	CvCity* city = foundCity(0, 5, 5);
	city->pushOrder(ORDER_TRAIN, type<UnitTypes>("UNIT_WARRIOR"), UNITAI_ATTACK);
	const HurryTypes gold = type<HurryTypes>("HURRY_GOLD_UNITS");
	const int before = city->hurryGold(gold);
	CHECK(before > 1);
	player(0).setIsInflationCrisis(true);
	CHECK_EQUAL(4 * before, city->hurryGold(gold));
}

TEST(inflation_hurts_trade)
{
	newGame();
	CvCity* city = foundCity(0, 3, 3, 10);
	CvCity* partner = foundCity(1, 15, 15, 10);
	const int before = city->getBaseTradeProfit(partner);
	CHECK(before >= 4);
	player(0).setIsInflationCrisis(true);
	CHECK_EQUAL(before / 4, city->getBaseTradeProfit(partner));
	CHECK_EQUAL(before, partner->getBaseTradeProfit(city));
}

TEST(inflation_crisis_raises_the_inflation_rate)
{
	newGame();
	foundCity(0, 5, 5);
	GC.getGame().setGameTurn(480);
	player(0).updateInflationRate();
	const int before = player(0).getInflationRate();
	CHECK(before > 0);
	player(0).setIsInflationCrisis(true); // changes the costs at once
	CHECK_EQUAL(8 * before, player(0).getInflationRate());
	player(0).setIsInflationCrisis(false); // Afterwards nobody pays for the crisis anymore.
	CHECK_EQUAL(before, player(0).getInflationRate());
}

TEST(inflation_and_famine_make_resources_less_useful)
{
	newGame();
	const int before = player(0).calculateBonusRatioModifier();
	player(0).setIsInflationCrisis(true);
	CHECK_EQUAL(before - 50, player(0).calculateBonusRatioModifier());
	player(0).setIsInflationCrisis(false);
	player(0).setIsFamineCrisis(true);
	CHECK_EQUAL(before - 50, player(0).calculateBonusRatioModifier());
}

// -------- Effects of a famine --------

TEST(famine_reduces_food_from_the_land_only_for_the_affected_civ)
{
	newGame();
	const CvPlot* plot = GC.getMap().plot(5, 5);
	const int food = plot->calculateNatureYield(YIELD_FOOD, (PlayerTypes)0);
	const int production = plot->calculateNatureYield(YIELD_PRODUCTION, (PlayerTypes)0);
	CHECK(food > 0);
	player(0).setIsFamineCrisis(true);
	CHECK_EQUAL(food - 1, plot->calculateNatureYield(YIELD_FOOD, (PlayerTypes)0));
	CHECK_EQUAL(production, plot->calculateNatureYield(YIELD_PRODUCTION, (PlayerTypes)0));
	CHECK_EQUAL(food, plot->calculateNatureYield(YIELD_FOOD, (PlayerTypes)1));
}

TEST(famine_never_makes_food_negative)
{
	newGame();
	CvPlot* plot = GC.getMap().plot(5, 5);
	plot->setTerrainType(type<TerrainTypes>("TERRAIN_DESERT"), false, false);
	CHECK_EQUAL(0, plot->calculateNatureYield(YIELD_FOOD, (PlayerTypes)0));
	player(0).setIsFamineCrisis(true);
	CHECK_EQUAL(0, plot->calculateNatureYield(YIELD_FOOD, (PlayerTypes)0));
}

TEST(famine_makes_population_unhealthier_and_units_desert)
{
	newGame();
	foundCity(0, 5, 5);
	giveUnits(0, "UNIT_WARRIOR", 30, 5, 5);
	player(0).setGold(10000);
	const int health = player(0).getUnhealthyPopulationModifier();
	const int units = player(0).getNumUnits();
	player(0).changeHealthInstabilityProgress(1000, "test");
	player(0).doTurn();
	CHECK(player(0).isFamineCrisis());
	CHECK_EQUAL(health + 150, player(0).getUnhealthyPopulationModifier());
	CHECK_EQUAL(units - units / 14, player(0).getNumUnits());
	player(0).doTurn();
	CHECK_EQUAL(health + 150, player(0).getUnhealthyPopulationModifier());
}

TEST(starving_cities_shrink_faster_during_a_famine)
{
	newGame();
	CvCity* city = foundContentCity(0, 25);
	city->setFood(0);
	city->doTurn();
	CHECK_EQUAL(24, city->getPopulation());
	player(0).setIsFamineCrisis(true);
	city->setPopulation(25);
	city->setFood(0);
	city->doTurn();
	CHECK_EQUAL(23, city->getPopulation());
}

// -------- Strikes --------

static CvPlayer& newGameWithUnits()
{
	newGame();
	foundCity(0, 5, 5, 5);
	giveUnits(0, "UNIT_WARRIOR", 60, 5, 5);
	return player(0); // a human player, because the AI avoids strikes
}

struct PlayerAccess : CvPlayer
{
	using CvPlayer::doGold;
};

// How many units are lost in one turn with too little (or enough) gold
static int unitsLost(CvPlayer& p, bool strike)
{
	const int units = p.getNumUnits();
	p.setGold(0);
	p.changeGoldPerTurnByPlayer((PlayerTypes)1, strike ? -1000 : 1000);
	GC.getGame().setGameTurn(GC.getGame().getGameTurn() + 1);
	p.setIsInflationCrisis(true); // Otherwise the AI should never run out of gold.
	(p.*&PlayerAccess::doGold)();
	p.setIsInflationCrisis(false);
	p.changeGoldPerTurnByPlayer((PlayerTypes)1, strike ? 1000 : -1000);
	CHECK(p.isStrike() == strike);
	return units - p.getNumUnits();
}

TEST(a_strike_takes_more_units_each_turn)
{
	CvPlayer& p = newGameWithUnits();
	for (const int lost : {0, 1, 1, 2, 2, 3})
		CHECK_EQUAL(lost, unitsLost(p, true));
}

TEST(old_strikes_are_forgotten)
{
	CvPlayer& p = newGameWithUnits();
	for (int i = 0; i < 6; i++)
		unitsLost(p, true);
	for (int i = 0; i < 15; i++)
		CHECK_EQUAL(0, unitsLost(p, false));
	CHECK_EQUAL(3, p.getStrikeTurns());
	for (int i = 0; i < 50; i++)
		CHECK_EQUAL(0, unitsLost(p, false));
	CHECK_EQUAL(0, p.getStrikeTurns());
	for (const int lost : {0, 1, 1, 2})
		CHECK_EQUAL(lost, unitsLost(p, true));
}

TEST(a_strike_every_other_turn_still_costs_units)
{
	CvPlayer& p = newGameWithUnits();
	int lost = 0;
	for (int i = 0; i < 10; i++)
		lost += unitsLost(p, true) + unitsLost(p, false);
	CHECK(lost >= 5);
}

// -------- Multiplayer --------

// Where the rebels of a civil war appear, and which units they are
static std::vector<std::vector<int>> rebelsOf(unsigned long localSeed)
{
	newGame();
	for (int i = 0; i < 4; i++)
		foundCity(1, 4 + 5 * i, 4 + 5 * i, 12);
	giveUnits(1, "UNIT_AXEMAN", 15, 4, 4);
	giveUnits(1, "UNIT_ARCHER", 15, 4, 4);
	player(1).setGold(10000);
	GC.getASyncRand().reseed(localSeed);
	GC.getGame().getSorenRand().reseed(1);
	player(1).changePoliticalInstabilityProgress(1000, "test");
	player(1).doTurn();

	std::vector<std::vector<int>> rebels;
	int loop;
	for (CvUnit* unit = GET_PLAYER(BARBARIANS).firstUnit(&loop); unit != NULL; unit = GET_PLAYER(BARBARIANS).nextUnit(&loop))
		rebels.push_back({unit->getX(), unit->getY(), unit->getUnitType()});
	return rebels;
}

TEST(rebels_are_the_same_on_every_computer)
{
	const auto rebels = rebelsOf(1);
	CHECK(rebels.size() > 5);
	for (unsigned long seed = 2; seed < 6; seed++)
		CHECK(rebels == rebelsOf(seed));
}

// -------- The AI --------

static CvPlayerAI& newAIGame(int population = 10)
{
	newGame();
	CHECK(!player(1).isHuman());
	foundCity(1, 5, 5, population);
	giveTech(1, "TECH_CURRENCY");
	giveUnits(1, "UNIT_ARCHER", 6, 5, 5);
	GC.getGame().setGameTurn(200);
	return player(1);
}

static void startInflation(CvPlayerAI& ai, int gold)
{
	ai.setIsInflationCrisis(true);
	ai.changeCrisisTurns(1);
	ai.updateInflationRate();
	ai.setGold(gold);
}

TEST(the_ai_values_happiness_twice_during_a_civil_war)
{
	CvPlayerAI& ai = newAIGame(20);
	CHECK(ai.getCapitalCity()->happyLevel() + 3 < ai.getCapitalCity()->unhappyLevel());
	const int gain = ai.AI_getHappinessWeight(1, 0);
	const int loss = ai.AI_getHappinessWeight(-1, 0);
	CHECK(gain > 0);
	CHECK(loss < 0);
	ai.setIsCivilWarCrisis(true);
	CHECK_EQUAL(2 * gain, ai.AI_getHappinessWeight(1, 0));
	CHECK_EQUAL(2 * loss, ai.AI_getHappinessWeight(-1, 0));
}

// How much culture the AI chooses if the capital and another city have this many angry citizens
static int culturePercent(int angryInCapital, int angryInOtherCity, bool civilWar)
{
	CvPlayerAI& ai = newAIGame(3);
	giveTech(1, "TECH_DRAMA");
	for (int i = 0; i < 3; i++)
		foundCity(1, 9 + 4 * i, 9, 12);
	ai.setGold(10000);
	ai.setIsCivilWarCrisis(civilWar);
	CvCity* capital = ai.getCapitalCity();
	CvCity* other = NULL;
	int loop;
	for (CvCity* city = ai.firstCity(&loop); city != NULL; city = ai.nextCity(&loop))
	{
		city->setNumRealBuilding(type<BuildingTypes>("BUILDING_THEATRE"), 1);
		if (city != capital)
			other = city;
		city->changeExtraHappiness(city->unhappyLevel() - city->happyLevel());
	}
	capital->changeExtraHappiness(-angryInCapital);
	other->changeExtraHappiness(-angryInOtherCity);
	CHECK_EQUAL(angryInCapital, capital->angryPopulation());
	CHECK_EQUAL(angryInOtherCity, other->angryPopulation());
	ai.AI_doCommerce();
	CHECK(!civilWar || angryInOtherCity > 6 || other->angryPopulation() == 0);
	return ai.getCommercePercent(COMMERCE_CULTURE);
}

TEST(the_ai_calms_every_city_with_culture_during_a_civil_war)
{
	CHECK_EQUAL(0, culturePercent(0, 1, false));
	CHECK_EQUAL(10, culturePercent(0, 1, true)); // 17 happiness at 100%
	CHECK_EQUAL(20, culturePercent(0, 2, true));
	CHECK_EQUAL(30, culturePercent(0, 5, true));
	CHECK_EQUAL(40, culturePercent(0, 9, true)); // the limit
	CHECK_EQUAL(0, culturePercent(0, 0, true));
	CHECK_EQUAL(0, culturePercent(1, 0, true)); // no rebels at the capital
}

TEST(the_ai_knows_when_inflation_will_cause_a_strike)
{
	CvPlayerAI& ai = newAIGame();
	ai.changeGoldPerTurnByPlayer((PlayerTypes)0, -100);
	ai.setGold(0);
	CHECK(!ai.AI_isCrisisBankruptcy()); // only during a crisis
	startInflation(ai, 0);
	const int turns = GC.getGame().getCrisisLength();
	const int rate = ai.AI_maxGoldRate();
	CHECK(rate < 0);
	CHECK(ai.AI_isCrisisBankruptcy());
	CHECK(!ai.AI_isCrisisBankruptcy(-rate));
	ai.setGold(-rate * turns);
	CHECK(!ai.AI_isCrisisBankruptcy());
	ai.changeGold(-1);
	CHECK(ai.AI_isCrisisBankruptcy());
	ai.changeCrisisTurns(1);
	CHECK(!ai.AI_isCrisisBankruptcy());
}

TEST(the_ai_counts_the_gold_it_gets_without_research)
{
	CvPlayerAI& ai = newAIGame();
	ai.getCapitalCity()->changeBaseYieldRate(YIELD_COMMERCE, 40);
	ai.setCommercePercent(COMMERCE_GOLD, 0);
	const int estimate = ai.AI_maxGoldRate();
	CHECK(estimate > ai.calculateGoldRate());
	ai.setCommercePercent(COMMERCE_GOLD, 100);
	CHECK(abs(estimate - ai.calculateGoldRate()) <= 2);
	CHECK_EQUAL(ai.calculateGoldRate(), ai.AI_maxGoldRate());
}

TEST(the_ai_produces_wealth_only_if_this_prevents_a_strike)
{
	const auto produces = [](int missingGold)
	{
		CvPlayerAI& ai = newAIGame();
		CvCity* city = ai.getCapitalCity();
		city->changeBaseYieldRate(YIELD_PRODUCTION, 40);
		ai.changeGoldPerTurnByPlayer((PlayerTypes)0, -100);
		startInflation(ai, 0);
		CHECK(ai.AI_possibleWealth() >= 20);
		ai.setGold(-ai.AI_maxGoldRate() * GC.getGame().getCrisisLength() - missingGold);
		city->AI_chooseProduction();
		CHECK(!city->isProductionUnit());
		return city->getProductionProcess() == type<ProcessTypes>("PROCESS_WEALTH");
	};
	CHECK(produces(1));
	CHECK(produces(200));
	CHECK(!produces(1000)); // too late: a building is more useful
}

TEST(wealth_counts_only_once)
{
	CvPlayerAI& ai = newAIGame();
	CvCity* city = ai.getCapitalCity();
	city->changeBaseYieldRate(YIELD_PRODUCTION, 40);
	const int wealth = ai.AI_possibleWealth();
	CHECK_EQUAL(city->getYieldRate(YIELD_PRODUCTION) / 2, wealth);
	const int rate = ai.calculateGoldRate();
	city->pushOrder(ORDER_MAINTAIN, type<ProcessTypes>("PROCESS_WEALTH"));
	CHECK_EQUAL(0, ai.AI_possibleWealth());
	CHECK(ai.calculateGoldRate() >= rate + wealth);
}

TEST(the_ai_scraps_no_units_during_inflation_if_this_does_not_prevent_a_strike)
{
	for (const int deficit : {0, -1000})
	{
		CvPlayerAI& ai = newAIGame();
		giveUnits(1, "UNIT_WARRIOR", 40, 6, 6);
		ai.AI_updateAvailableIncome();
		CHECK(deficit == 0 || ai.AI_isFinancialTrouble());
		if (deficit != 0)
			ai.changeGoldPerTurnByPlayer((PlayerTypes)0, deficit);
		startInflation(ai, deficit == 0 ? 100000 : 0);
		CHECK(ai.calculateUnitCost() > 0);
		CHECK(ai.AI_isCrisisBankruptcy() == (deficit != 0));
		const int units = ai.getNumUnits();
		ai.AI_doTurnPre();
		CHECK_EQUAL(units, ai.getNumUnits());
	}
}

// -------- Saved games --------

TEST(a_crisis_survives_saving_and_loading)
{
	newGame();
	player(0).changePoliticalInstabilityProgress(1, "test");
	player(0).changeEconomicInstabilityProgress(20, "test");
	player(0).changeHealthInstabilityProgress(300, "test");
	player(0).setIsInflationCrisis(true);
	player(0).changeCrisisTurns(4);
	player(0).changeCrisisCount(2);
	MemoryStream save;
	player(0).write(&save);
	save.Rewind();
	player(0).reset((PlayerTypes)0);
	CHECK(!player(0).isCrisis());
	player(0).read(&save);
	CHECK(save.AtEnd());
	CHECK(player(0).isInflationCrisis() && !player(0).isCivilWarCrisis() && !player(0).isFamineCrisis());
	CHECK_EQUAL(4, player(0).getCrisisTurns());
	CHECK_EQUAL(2, player(0).getCrisisCount());
	CHECK_EQUAL(1, player(0).getPoliticalInstabilityProgress());
	CHECK_EQUAL(20, player(0).getEconomicInstabilityProgress());
	CHECK_EQUAL(300, player(0).getHealthInstabilityProgress());
	CHECK_EQUAL(321, player(0).getInstabilityProgress());
}
