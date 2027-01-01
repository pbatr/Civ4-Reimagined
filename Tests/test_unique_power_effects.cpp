#include "Testing.h"
#include "CvGameTextMgr.h"

// The texts of the unique powers promise numbers. These tests look at what cities, land and units really get.
// Powers that start in an era or with a tech must also reach the cities that are already there.

struct Prices : CvCity
{
	static int wonder(const CvCity* city, const char* building)
	{
		int (CvCity::*modifier)(BuildingTypes, bool) const = &Prices::getHurryCostModifier;
		return (city->*modifier)(type<BuildingTypes>(building), true);
	}
	static int gold(const CvCity* city, const char* hurry)
	{
		int (CvCity::*price)(HurryTypes, int) const = &Prices::getHurryGold;
		return (city->*price)(type<HurryTypes>(hurry), 1000);
	}
};

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }
static CvPlot* at(int x, int y) { return GC.getMap().plot(x, y); }

// Two civilizations on one continent. Their capitals are at (5, 5) and (14, 5), and the sea is in the south.
static CvCity* start(const char* civilization, const char* other = "CIVILIZATION_ETHIOPIA")
{
	TestEngine::newGame({civilization, other});
	player(0).found(5, 5);
	player(1).found(14, 5);
	team(0).meet((TeamTypes)1, false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		for (int j = 0; j < 2; j++)
			GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)j, true, false, NO_TEAM, false);
	return player(0).getCapitalCity();
}

static CvCity* found(int owner, int x, int y)
{
	player(owner).found(x, y);
	CHECK(at(x, y)->isCity());
	return at(x, y)->getPlotCity();
}

static void learn(int i, const char* tech) { team(i).setHasTech(type<TechTypes>(tech), true, (PlayerTypes)i, false, false); }

static void adoptReligion(int owner, const char* religion = "RELIGION_CHRISTIANITY")
{
	player(owner).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	player(owner).getCapitalCity()->setHasReligion(type<ReligionTypes>(religion), true, false, false);
	player(owner).setLastStateReligion(type<ReligionTypes>(religion));
	CHECK(player(owner).getStateReligion() != NO_RELIGION);
}

static void put(int x, int y, const char* improvement, const char* bonus = NULL)
{
	if (bonus)
		at(x, y)->setBonusType(type<BonusTypes>(bonus));
	at(x, y)->setImprovementType(type<ImprovementTypes>(improvement));
}

static int yield(int x, int y, YieldTypes type) { return at(x, y)->getYield(type); }

TEST(babylon_gets_commerce_and_no_unhappiness_from_a_big_capital)
{
	CvCity* city = start("CIVILIZATION_BABYLON");
	city->setPopulation(5);
	int before[NUM_COMMERCE_TYPES];
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		before[i] = city->getBaseCommerceRateTimes100((CommerceTypes)i) - city->getCommerceFromPercent((CommerceTypes)i, city->getYieldRate(YIELD_COMMERCE) * 100);
	city->setPopulation(12);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		CHECK_EQUAL(before[i] + 700, city->getBaseCommerceRateTimes100((CommerceTypes)i) - city->getCommerceFromPercent((CommerceTypes)i, city->getYieldRate(YIELD_COMMERCE) * 100));
	CHECK_EQUAL(0, city->unhappyLevel());
	CvCity* second = found(0, 5, 10);
	second->setPopulation(12);
	CHECK(second->unhappyLevel() > 0);
}

TEST(byzantine_culture_religion_and_spies)
{
	CvCity* city = start("CIVILIZATION_BYZANTIUM");
	city->setCultureTimes100((PlayerTypes)0, 100000, true, true);
	CHECK_EQUAL(2, player(1).AI_getCapitalCultureAttitude((PlayerTypes)0));
	CHECK_EQUAL(0, player(0).AI_getCapitalCultureAttitude((PlayerTypes)1));
	adoptReligion(0);
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_CHRISTIAN_TEMPLE"), 1);
	city->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_SPY"), 1);
	const int espionage = city->getBuildingCommerce(COMMERCE_ESPIONAGE), spies = city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_GREAT_SPY")), all = city->getBaseGreatPeopleRate();
	CHECK(spies > 0);
	CvUnit* galley = player(0).initUnit(type<UnitTypes>("UNIT_GALLEY"), 5, 0);
	const PromotionTypes fire = type<PromotionTypes>("PROMOTION_GREEK_FIRE");
	CHECK(!galley->isPromotionValid(fire));
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(espionage + 2, city->getBuildingCommerce(COMMERCE_ESPIONAGE));
	CHECK_EQUAL(2 * spies, city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_GREAT_SPY")));
	CHECK_EQUAL(all + spies, city->getBaseGreatPeopleRate());
	CHECK(galley->isPromotionValid(fire));
}

TEST(celts_see_iron_and_use_mines_and_forests)
{
	CvCity* city = start("CIVILIZATION_CELT");
	put(6, 5, "IMPROVEMENT_MINE", "BONUS_IRON");
	CHECK_EQUAL(type<BonusTypes>("BONUS_IRON"), at(6, 5)->getBonusType((TeamTypes)0));
	CHECK_EQUAL(NO_BONUS, at(6, 5)->getBonusType((TeamTypes)1));
	put(13, 5, "IMPROVEMENT_MINE", "BONUS_COPPER");
	put(4, 5, "IMPROVEMENT_MINE", "BONUS_COPPER");
	learn(0, "TECH_MINING"); learn(1, "TECH_MINING");
	CHECK_EQUAL(yield(13, 5, YIELD_COMMERCE) + 2, yield(4, 5, YIELD_COMMERCE));
	const int culture = city->getBaseCommerceRateTimes100(COMMERCE_CULTURE);
	at(5, 6)->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
	at(4, 6)->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
	CHECK_EQUAL(culture + 50, city->getBaseCommerceRateTimes100(COMMERCE_CULTURE));
	at(4, 6)->setFeatureType(NO_FEATURE);
	CHECK_EQUAL(culture + 25, city->getBaseCommerceRateTimes100(COMMERCE_CULTURE));
}

TEST(china_farms_well_and_learns_from_great_people)
{
	CvCity* city = start("CIVILIZATION_CHINA");
	for (const char* food : {"BONUS_WHEAT", "BONUS_CORN", "BONUS_RICE"})
	{
		put(6, 5, "IMPROVEMENT_FARM", food);
		put(13, 5, "IMPROVEMENT_FARM", food);
		CHECK_EQUAL(yield(13, 5, YIELD_FOOD) + 2, yield(6, 5, YIELD_FOOD));
	}
	city->setPopulation(12);
	player(1).getCapitalCity()->setPopulation(12);
	CHECK_EQUAL(player(1).getCapitalCity()->unhealthyPopulation() * 3 / 4, city->unhealthyPopulation());
	const UnitTypes scientist = type<UnitTypes>("UNIT_SCIENTIST");
	CHECK_EQUAL(player(1).initUnit(scientist, 14, 5)->getDiscoverResearch(NO_TECH) * 3 / 2, player(0).initUnit(scientist, 5, 5)->getDiscoverResearch(NO_TECH));
}

TEST(egypt_hurries_early_wonders)
{
	CvCity* city = start("CIVILIZATION_EGYPT");
	CvCity* other = player(1).getCapitalCity();
	CHECK(Prices::wonder(other, "BUILDING_PYRAMID") > 100);
	CHECK_EQUAL(100, Prices::wonder(city, "BUILDING_PYRAMID"));
	CHECK_EQUAL(Prices::wonder(other, "BUILDING_BROADWAY"), Prices::wonder(city, "BUILDING_BROADWAY"));
}

TEST(ethiopia_likes_peaks_and_hills)
{
	start("CIVILIZATION_ETHIOPIA", "CIVILIZATION_CHINA");
	at(7, 7)->setPlotType(PLOT_PEAK);
	at(12, 7)->setPlotType(PLOT_PEAK);
	for (int i = 0; i < GC.getMap().numPlots(); i++) // Peaks don't come up during a game.
		GC.getMap().plotByIndex(i)->updateYield();
	CHECK_EQUAL(yield(13, 6, YIELD_COMMERCE) + 1, yield(6, 6, YIELD_COMMERCE));
	CHECK_EQUAL(yield(14, 6, YIELD_COMMERCE), yield(5, 6, YIELD_COMMERCE)); // not adjacent
	at(5, 12)->setPlotType(PLOT_HILLS);
	at(14, 12)->setPlotType(PLOT_HILLS);
	found(0, 5, 12);
	found(1, 14, 12);
	CHECK_EQUAL(yield(14, 12, YIELD_FOOD) + 1, yield(5, 12, YIELD_FOOD));
}

TEST(french_capital_has_no_shortage_and_honours_great_people)
{
	CvCity* city = start("CIVILIZATION_FRANCE");
	for (int i = 0; i < 2; i++)
		player(i).getCapitalCity()->setPopulation(20);
	CvCity* second = found(0, 5, 10);
	second->setPopulation(20);
	player(0).updateBonusRatio(true);
	CHECK_EQUAL(100, city->getBonusValueTimes100(1));
	CHECK(second->getBonusValueTimes100(1) < 100);

	adoptReligion(0);
	const int engineers = city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_ENGINEER")), rate = city->getGreatPeopleRateWithoutModifier();
	const int own = GC.getBuildingInfo(type<BuildingTypes>("BUILDING_CHRISTIAN_CATHEDRAL")).getGreatPeopleRateChange();
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_CHRISTIAN_CATHEDRAL"), 1);
	CHECK_EQUAL(engineers + 6, city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_ENGINEER")));
	CHECK_EQUAL(rate + own + 6, city->getGreatPeopleRateWithoutModifier());

	city->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_GREAT_ARTIST"), 2);
	second->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_GREAT_ARTIST"), 2);
	const int gold = city->getCommerceRateTimes100(COMMERCE_GOLD), goldElsewhere = second->getCommerceRateTimes100(COMMERCE_GOLD);
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(gold + 600 * city->getTotalCommerceRateModifier(COMMERCE_GOLD) / 100, city->getCommerceRateTimes100(COMMERCE_GOLD));
	CHECK_EQUAL(goldElsewhere, second->getCommerceRateTimes100(COMMERCE_GOLD));
}

TEST(the_french_ai_wants_cathedrals_for_their_engineers)
{
	CvCity* city = start("CIVILIZATION_FRANCE");
	city->setPopulation(10);
	adoptReligion(0);
	const auto value = [&](const char* building)
	{
		static_cast<CvCityAI*>(city)->AI_ClearConstructionValueCache(); // It remembers the values for a turn.
		return static_cast<CvCityAI*>(city)->AI_buildingValue(type<BuildingTypes>(building));
	};
	const int cathedral = value("BUILDING_CHRISTIAN_CATHEDRAL"), temple = value("BUILDING_CHRISTIAN_TEMPLE"), other = value("BUILDING_JEWISH_CATHEDRAL");
	player(0).changeGreatEngineerPointsFromCathedrals(-6);
	CHECK(cathedral > value("BUILDING_CHRISTIAN_CATHEDRAL") + 20);
	CHECK_EQUAL(value("BUILDING_CHRISTIAN_TEMPLE"), temple);
	CHECK_EQUAL(value("BUILDING_JEWISH_CATHEDRAL"), other); // Only the state religion counts.
}

TEST(germany_and_carthage_pay_less)
{
	for (bool germany : {true, false})
	{
		CvCity* city = start(germany ? "CIVILIZATION_GERMANY" : "CIVILIZATION_CARTHAGE");
		const int buildings = Prices::gold(city, "HURRY_GOLD_BUILDINGS"), units = Prices::gold(city, "HURRY_GOLD_UNITS");
		player(0).setCurrentEra(ERA_INDUSTRIAL);
		CHECK_EQUAL(germany ? buildings * 67 / 100 : buildings, Prices::gold(city, "HURRY_GOLD_BUILDINGS"));
		CHECK_EQUAL(germany ? units : units / 2, Prices::gold(city, "HURRY_GOLD_UNITS"));
	}
}

TEST(carthage_trades_with_capitals_except_in_war)
{
	CvCity* city = start("CIVILIZATION_CARTHAGE");
	CvCity* other = player(1).getCapitalCity();
	for (int x = 5; x <= 14; x++)
	{
		at(x, 5)->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	}
	const auto trades = [&]
	{
		city->updateTradeRoutes();
		for (int i = 0; i < GC.getDefineINT("MAX_TRADE_ROUTES"); i++)
			if (city->getTradeCity(i) == other)
				return true;
		return false;
	};
	player(0).changeTradeRoutes(2);
	CHECK(!trades()); // no open borders
	const int modifier = city->totalTradeModifier(other);
	player(0).setCurrentEra(ERA_CLASSICAL);
	CHECK(trades());
	CHECK_EQUAL(modifier + 200, city->totalTradeModifier(other));
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	CHECK(!trades());
}

TEST(greek_coasts_and_governments)
{
	CvCity* city = start("CIVILIZATION_GREECE");
	CvCity* coast = found(0, 9, 1);
	CvCity* otherCoast = found(1, 12, 1);
	CHECK_EQUAL(otherCoast->totalTradeModifier(NULL) + 100, coast->totalTradeModifier(NULL));
	CHECK_EQUAL(player(1).getCapitalCity()->totalTradeModifier(NULL), city->totalTradeModifier(NULL));
}

TEST(holy_roman_forts_bring_spies)
{
	CvCity* city = start("CIVILIZATION_HOLY_ROMAN");
	CvCity* second = found(0, 5, 10);
	put(6, 4, "IMPROVEMENT_FORT");
	const UnitTypes spy = type<UnitTypes>("UNIT_GREAT_SPY");
	const int before = city->getGreatPeopleUnitRate(spy);
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(before + 10, city->getGreatPeopleUnitRate(spy));
	CHECK_EQUAL(0, second->getGreatPeopleUnitRate(spy));
	at(6, 4)->setImprovementType(NO_IMPROVEMENT);
	CHECK_EQUAL(before, city->getGreatPeopleUnitRate(spy));
}

TEST(inca_work_on_peaks)
{
	start("CIVILIZATION_INCA");
	at(6, 5)->setPlotType(PLOT_PEAK);
	at(13, 5)->setPlotType(PLOT_PEAK);
	CHECK_EQUAL(3, yield(6, 5, YIELD_PRODUCTION));
	CHECK_EQUAL(1, yield(6, 5, YIELD_COMMERCE));
	CHECK_EQUAL(0, yield(6, 5, YIELD_FOOD));
	CHECK_EQUAL(0, yield(13, 5, YIELD_PRODUCTION));
	at(6, 6)->setPlotType(PLOT_HILLS);
	put(6, 6, "IMPROVEMENT_TERRACE");
	CHECK_EQUAL(1, yield(6, 5, YIELD_FOOD));
	at(6, 6)->setImprovementType(NO_IMPROVEMENT);
	CHECK_EQUAL(0, yield(6, 5, YIELD_FOOD));
}

TEST(indian_cities_grow_with_religions)
{
	CvCity* city = start("CIVILIZATION_INDIA");
	CHECK(GC.getCivilizationInfo(player(0).getCivilizationType()).isCivilizationFreeTechs(type<TechTypes>("TECH_MYSTICISM")));
	const int food = city->getBaseYieldRate(YIELD_FOOD), people = city->getTotalGreatPeopleRateModifier();
	for (int i = 0; i < 3; i++)
		city->setHasReligion((ReligionTypes)i, true, false, false);
	CHECK_EQUAL(food + 3, city->getBaseYieldRate(YIELD_FOOD));
	CHECK_EQUAL(people + 3 * 35, city->getTotalGreatPeopleRateModifier());
}

TEST(japanese_harbors_are_healthy)
{
	int gained[2];
	for (int i = 0; i < 2; i++)
	{
		start(i ? "CIVILIZATION_CHINA" : "CIVILIZATION_JAPAN");
		CvCity* city = found(0, 9, 1);
		for (const char* food : {"BONUS_CLAM", "BONUS_CRAB", "BONUS_FISH"})
			city->changeFreeBonus(type<BonusTypes>(food), 5);
		const int before = city->goodHealth();
		city->setNumRealBuilding(type<BuildingTypes>("BUILDING_HARBOR"), 1);
		gained[i] = city->goodHealth() - before;
	}
	CHECK_EQUAL(gained[1] + 3, gained[0]);
}

TEST(khmer_priests_and_temples)
{
	CvCity* city = start("CIVILIZATION_KHMER");
	const SpecialistTypes priest = type<SpecialistTypes>("SPECIALIST_PRIEST");
	adoptReligion(0);
	city->setPopulation(10);
	const int gold = city->getCommerceRateTimes100(COMMERCE_GOLD), perPriest = player(0).specialistCommerce(priest, COMMERCE_GOLD);
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(gold + 400 * city->getTotalCommerceRateModifier(COMMERCE_GOLD) / 100, city->getCommerceRateTimes100(COMMERCE_GOLD));
	CHECK_EQUAL(perPriest + 1, player(0).specialistCommerce(priest, COMMERCE_GOLD));
	CHECK(!city->isSpecialistValid(priest, 5));
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_CHRISTIAN_TEMPLE"), 1);
	CHECK(city->isSpecialistValid(priest, 5));
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_CHRISTIAN_TEMPLE"), 0);
	CHECK(!city->isSpecialistValid(priest, 5));
}

TEST(korean_towns_and_temples)
{
	CvCity* city = start("CIVILIZATION_KOREA");
	adoptReligion(0);
	adoptReligion(1);
	for (int i = 0; i < 2; i++)
		player(i).getCapitalCity()->setNumRealBuilding(type<BuildingTypes>("BUILDING_CHRISTIAN_TEMPLE"), 1);
	CHECK_EQUAL(player(1).getCapitalCity()->getBuildingCommerce(COMMERCE_CULTURE) + 2, city->getBuildingCommerce(COMMERCE_CULTURE));
	put(6, 5, "IMPROVEMENT_TOWN");
	const int alone = yield(6, 5, YIELD_COMMERCE);
	put(6, 6, "IMPROVEMENT_TOWN");
	put(6, 4, "IMPROVEMENT_TOWN");
	put(5, 6, "IMPROVEMENT_TOWN");
	CHECK_EQUAL(alone, yield(6, 5, YIELD_COMMERCE));
	player(0).setCurrentEra(ERA_INDUSTRIAL);
	CHECK_EQUAL(alone + 1, yield(6, 5, YIELD_COMMERCE));
	at(5, 6)->setImprovementType(NO_IMPROVEMENT);
	CHECK_EQUAL(alone, yield(6, 5, YIELD_COMMERCE));
}

TEST(malian_oases)
{
	start("CIVILIZATION_MALI");
	at(6, 5)->setTerrainType(type<TerrainTypes>("TERRAIN_DESERT"));
	at(6, 5)->setFeatureType(type<FeatureTypes>("FEATURE_OASIS"));
	const int food = yield(6, 5, YIELD_FOOD);
	player(0).setCurrentEra(ERA_CLASSICAL);
	CHECK_EQUAL(food + 2, yield(6, 5, YIELD_FOOD));
}

TEST(maya_need_no_rivers)
{
	CvCity* city = start("CIVILIZATION_MAYA");
	const BuildTypes farm = type<BuildTypes>("BUILD_FARM");
	learn(0, "TECH_AGRICULTURE"); learn(1, "TECH_AGRICULTURE");
	CHECK(player(0).canBuild(at(6, 5), farm));
	CHECK(!player(1).canBuild(at(13, 5), farm));
	put(6, 5, "IMPROVEMENT_FARM");
	CHECK(at(6, 5)->isIrrigationAvailable());
	CHECK(city->plot()->isFreshWater() || player(0).isAlwaysFreshWater());
	at(6, 6)->setFeatureType(type<FeatureTypes>("FEATURE_JUNGLE"));
	CHECK(player(0).canBuild(at(6, 6), type<BuildTypes>("BUILD_REMOVE_JUNGLE")));
	at(5, 12)->setBonusType(type<BonusTypes>("BONUS_WHEAT"));
	at(14, 12)->setBonusType(type<BonusTypes>("BONUS_WHEAT"));
	found(0, 5, 12);
	found(1, 14, 12);
	CHECK_EQUAL(yield(14, 12, YIELD_FOOD) + GC.getImprovementInfo(type<ImprovementTypes>("IMPROVEMENT_FARM")).getImprovementBonusYield(type<BonusTypes>("BONUS_WHEAT"), YIELD_FOOD), yield(5, 12, YIELD_FOOD));
}

TEST(mongols_and_portuguese_trade)
{
	CvCity* city = start("CIVILIZATION_MONGOL");
	CvCity* second = found(0, 5, 10);
	const int before = city->totalTradeModifier(second), foreign = city->totalTradeModifier(player(1).getCapitalCity());
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(before + 100, city->totalTradeModifier(second));
	CHECK_EQUAL(foreign, city->totalTradeModifier(player(1).getCapitalCity()));

	start("CIVILIZATION_PORTUGAL");
	CvUnit* ships[2];
	for (int i = 0; i < 2; i++)
		ships[i] = player(i).initUnit(type<UnitTypes>("UNIT_GALLEY"), 5, 0);
	CHECK_EQUAL(at(6, 0)->movementCost(ships[1], at(5, 0)) * 3 / 4, at(6, 0)->movementCost(ships[0], at(5, 0)));
}

TEST(native_americans_learn_from_the_land)
{
	CvCity* city = start("CIVILIZATION_NATIVE_AMERICA");
	const SpecialistTypes artist = type<SpecialistTypes>("SPECIALIST_ARTIST");
	const ImprovementTypes boats = type<ImprovementTypes>("IMPROVEMENT_FISHING_BOATS");
	const BuildingTypes totem = type<BuildingTypes>("BUILDING_NATIVE_AMERICA_TOTEM");
	const int maintenance = player(0).getDistanceMaintenanceModifier(), food = player(0).getImprovementYieldChange(boats, YIELD_FOOD), culture = player(0).specialistCommerce(artist, COMMERCE_CULTURE), defense = city->getTotalDefense(false);
	CHECK(!city->canConstruct(totem, false, true, true));
	for (int round = 0; round < 2; round++) // Every bonus comes only once.
	{
		const int x = 5 + 4 * round;
		at(x, 8)->setTerrainType(type<TerrainTypes>("TERRAIN_TUNDRA"));
		found(0, x, 8);
		CHECK_EQUAL(food + 1, player(0).getImprovementYieldChange(boats, YIELD_FOOD));
		at(x, 11)->setTerrainType(type<TerrainTypes>("TERRAIN_DESERT"));
		at(x, 11)->setFeatureType(NO_FEATURE);
		found(0, x, 11);
		CHECK_EQUAL(culture + 1, player(0).specialistCommerce(artist, COMMERCE_CULTURE));
		at(x, 14)->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
		found(0, x, 14);
		CHECK(city->canConstruct(totem, false, true, true));
		at(x, 17)->setFeatureType(type<FeatureTypes>("FEATURE_JUNGLE"));
		found(0, x, 17);
		CHECK_EQUAL(defense + 5, city->getTotalDefense(false));
	}
	CHECK_EQUAL(maintenance, player(0).getDistanceMaintenanceModifier());
}

TEST(dutch_windmills_plantations_and_merchants)
{
	CvCity* city = start("CIVILIZATION_NETHERLANDS");
	for (int x : {6, 13})
	{
		at(x, 5)->setPlotType(PLOT_HILLS);
		put(x, 5, "IMPROVEMENT_WINDMILL");
	}
	CHECK_EQUAL(yield(13, 5, YIELD_COMMERCE) + 1, yield(6, 5, YIELD_COMMERCE));
	found(0, 9, 2);
	learn(0, "TECH_ENGINEERING"); learn(1, "TECH_ENGINEERING");
	CHECK(at(9, 1)->isCoastalLand());
	CHECK(player(0).canBuild(at(9, 1), type<BuildTypes>("BUILD_WINDMILL")));
	CHECK(!player(0).canBuild(at(9, 3), type<BuildTypes>("BUILD_WINDMILL")));

	learn(0, "TECH_CALENDAR");
	put(4, 5, "IMPROVEMENT_PLANTATION", "BONUS_DYE");
	at(4, 5)->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	CHECK_EQUAL(1, city->getNumBonuses(type<BonusTypes>("BONUS_DYE")));
	city->setTradeYield(YIELD_COMMERCE, 20);
	const int merchants = city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_MERCHANT")), rate = city->getGreatPeopleRateWithoutModifier();
	learn(0, "TECH_CORPORATION");
	CHECK_EQUAL(2, city->getNumBonuses(type<BonusTypes>("BONUS_DYE")));
	city->setTradeYield(YIELD_COMMERCE, 20);
	CHECK_EQUAL(merchants + 4, city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_MERCHANT")));
	CHECK_EQUAL(rate + 4, city->getGreatPeopleRateWithoutModifier());
}

TEST(persian_golden_ages_and_artists)
{
	CvCity* city = start("CIVILIZATION_PERSIA");
	CHECK_EQUAL(2 * player(1).getGoldenAgeLength(), player(0).getGoldenAgeLength());
	CvUnit* warrior = player(0).initUnit(type<UnitTypes>("UNIT_WARRIOR"), 5, 5);
	const int moves = warrior->baseMoves();
	player(0).changeGoldenAgeTurns(5);
	CHECK_EQUAL(moves + 1, warrior->baseMoves());
	city->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_ARTIST"), 1);
	const int artists = city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_ARTIST"));
	CHECK(artists > 0);
	learn(0, "TECH_LITERATURE");
	CHECK_EQUAL(2 * artists, city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_ARTIST")));
	CHECK_EQUAL(2 * artists, city->getBaseGreatPeopleRate());
	city->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_ARTIST"), -1);
	CHECK_EQUAL(0, city->getGreatPeopleUnitRate(type<UnitTypes>("UNIT_ARTIST")));
	CHECK_EQUAL(0, city->getBaseGreatPeopleRate());
}

TEST(roman_buildings_towns_and_roads)
{
	CvCity* city = start("CIVILIZATION_ROME");
	CvCity* second = found(0, 5, 10);
	const BuildingTypes library = type<BuildingTypes>("BUILDING_LIBRARY"), university = type<BuildingTypes>("BUILDING_UNIVERSITY");
	const int before = second->getProductionModifier(library), late = second->getProductionModifier(university);
	city->setNumRealBuilding(library, 1);
	city->setNumRealBuilding(university, 1);
	CHECK_EQUAL(before + 50, second->getProductionModifier(library));
	CHECK_EQUAL(late, second->getProductionModifier(university));
	put(6, 5, "IMPROVEMENT_TOWN"); put(13, 5, "IMPROVEMENT_TOWN");
	put(6, 6, "IMPROVEMENT_VILLAGE"); put(13, 6, "IMPROVEMENT_VILLAGE");
	CHECK_EQUAL(yield(13, 5, YIELD_COMMERCE) + 1, yield(6, 5, YIELD_COMMERCE));
	CHECK_EQUAL(yield(13, 6, YIELD_COMMERCE) + 1, yield(6, 6, YIELD_COMMERCE));
	learn(0, "TECH_PRINTING_PRESS"); learn(1, "TECH_PRINTING_PRESS");
	CHECK_EQUAL(yield(13, 5, YIELD_COMMERCE), yield(6, 5, YIELD_COMMERCE));
	CHECK_EQUAL(yield(13, 6, YIELD_COMMERCE), yield(6, 6, YIELD_COMMERCE));
}

TEST(russian_land)
{
	start("CIVILIZATION_RUSSIA");
	for (int x : {6, 13})
	{
		at(x, 4)->setTerrainType(type<TerrainTypes>("TERRAIN_TUNDRA"));
		at(x, 6)->setPlotType(PLOT_HILLS);
		put(x, 6, "IMPROVEMENT_MINE", "BONUS_IRON");
		put(x, 5, "IMPROVEMENT_WORKSHOP");
	}
	for (int i = 0; i < 2; i++)
	{
		learn(i, "TECH_IRON_WORKING");
		player(i).setCurrentEra(ERA_MEDIEVAL);
	}
	CHECK_EQUAL(yield(13, 4, YIELD_PRODUCTION) + 1, yield(6, 4, YIELD_PRODUCTION));
	CHECK_EQUAL(yield(13, 6, YIELD_PRODUCTION) + GC.getImprovementInfo(type<ImprovementTypes>("IMPROVEMENT_MINE")).getImprovementBonusYield(type<BonusTypes>("BONUS_IRON"), YIELD_PRODUCTION), yield(6, 6, YIELD_PRODUCTION));
	CHECK_EQUAL(yield(13, 5, YIELD_COMMERCE) + 2, yield(6, 5, YIELD_COMMERCE));
}

TEST(russian_resources_only_give_more_on_the_home_continent)
{
	TestEngine::newGame({"CIVILIZATION_RUSSIA", "CIVILIZATION_FRANCE"});
	for (int x = 14; x < 19; x++)
		for (int y = 8; y < 13; y++)
			if (x == 14 || x == 18 || y == 8 || y == 12) // The sea around an island
				at(x, y)->setPlotType(PLOT_OCEAN, false, false);
	at(16, 10)->setPlotType(PLOT_HILLS, false, false);
	GC.getMap().recalculateAreas();
	player(0).found(5, 5);
	at(6, 6)->setPlotType(PLOT_HILLS);
	learn(0, "TECH_IRON_WORKING");
	player(0).setCurrentEra(ERA_MEDIEVAL);
	const ImprovementTypes mine = type<ImprovementTypes>("IMPROVEMENT_MINE");
	const BonusTypes iron = type<BonusTypes>("BONUS_IRON");
	at(6, 6)->setBonusType(iron);
	at(16, 10)->setBonusType(iron);
	CHECK(at(6, 6)->getArea() != at(16, 10)->getArea());
	CHECK_EQUAL(at(16, 10)->calculateImprovementYieldChange(mine, YIELD_PRODUCTION, (PlayerTypes)0) + GC.getImprovementInfo(mine).getImprovementBonusYield(iron, YIELD_PRODUCTION),
		at(6, 6)->calculateImprovementYieldChange(mine, YIELD_PRODUCTION, (PlayerTypes)0));
}

TEST(spanish_settlers)
{
	CvCity* city = start("CIVILIZATION_SPAIN");
	adoptReligion(0);
	CvCity* second = found(0, 5, 10);
	const UnitTypes settler = type<UnitTypes>("UNIT_SETTLER");
	const int before = city->getProductionModifier(settler), without = second->getProductionModifier(settler);
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CHECK_EQUAL(before + 100, city->getProductionModifier(settler));
	CHECK_EQUAL(without, second->getProductionModifier(settler));
}

TEST(sumerian_prophets_and_inspirations)
{
	int boost[2];
	for (int i = 0; i < 2; i++)
	{
		CvCity* city = start(i ? "CIVILIZATION_CHINA" : "CIVILIZATION_SUMERIA");
		const int happiness = city->happyLevel();
		city->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_GREAT_PRIEST"), 1);
		CHECK_EQUAL(happiness + 1 - i, city->happyLevel());
		const TechTypes tech = type<TechTypes>("TECH_BRONZE_WORKING");
		CHECK(!team(0).isHasTech(tech));
		const int before = team(0).getResearchProgress(tech);
		team(0).setTechBoosted(tech, (PlayerTypes)0, true);
		boost[i] = team(0).getResearchProgress(tech) - before;
	}
	CHECK(boost[1] > 0);
	CHECK(abs(boost[0] - 2 * boost[1]) <= 1);
}

TEST(viking_ships_and_soldiers)
{
	CvCity* city = start("CIVILIZATION_VIKING");
	for (int x : {6, 13})
		at(x, 5)->setTerrainType(type<TerrainTypes>("TERRAIN_TUNDRA"));
	CHECK_EQUAL(yield(13, 5, YIELD_COMMERCE) + 1, yield(6, 5, YIELD_COMMERCE));
	CHECK(player(0).initUnit(type<UnitTypes>("UNIT_AXEMAN"), 5, 5)->isHasPromotion(type<PromotionTypes>("PROMOTION_AMPHIBIOUS")));
	CHECK(!player(0).initUnit(type<UnitTypes>("UNIT_ARCHER"), 5, 5)->isHasPromotion(type<PromotionTypes>("PROMOTION_AMPHIBIOUS")));
	CHECK_EQUAL(player(1).getCapitalCity()->getProductionModifier(type<UnitTypes>("UNIT_GALLEY")) + 50, city->getProductionModifier(type<UnitTypes>("UNIT_GALLEY")));
}

TEST(zulu_drafts_and_instructors)
{
	CvCity* city = start("CIVILIZATION_ZULU");
	CHECK(player(0).canHurry(type<HurryTypes>("HURRY_POPULATION_UNITS")));
	const SpecialistTypes general = type<SpecialistTypes>("SPECIALIST_GREAT_GENERAL");
	const int before = city->getProductionExperience(type<UnitTypes>("UNIT_WARRIOR"));
	city->changeFreeSpecialistCount(general, 1);
	CHECK_EQUAL(before + GC.getSpecialistInfo(general).getExperience() + 2, city->getProductionExperience(type<UnitTypes>("UNIT_WARRIOR")));
}

TEST(ottoman_civics_are_cheap)
{
	start("CIVILIZATION_OTTOMAN");
	const CivicTypes civic = type<CivicTypes>("CIVIC_THEOCRACY");
	for (int i = 0; i < 2; i++)
		player(i).getCapitalCity()->setPopulation(60);
	const int ours = player(0).getSingleCivicUpkeep(civic, true), theirs = player(1).getSingleCivicUpkeep(civic, true);
	CHECK(theirs > 1);
	CHECK(abs(theirs - 2 * ours) <= 1);
}

TEST(ottomans_trade_with_isolated_civilizations)
{
	for (const char* civilization : {"CIVILIZATION_OTTOMAN", "CIVILIZATION_CHINA"})
	{
		start(civilization);
		const bool ottoman = std::string(civilization) == "CIVILIZATION_OTTOMAN";
		found(1, 14, 10);
		CHECK_EQUAL(0, player(0).AI_countPotentialForeignTradeCities(false, true));
		team(0).setOpenBorders((TeamTypes)1, true);
		team(1).setOpenBorders((TeamTypes)0, true);
		CHECK(player(0).canHaveTradeRoutesWith((PlayerTypes)1));
		CHECK_EQUAL(2, player(0).AI_countPotentialForeignTradeCities(false, true));
		player(1).setCivics(type<CivicOptionTypes>("CIVICOPTION_ECONOMY"), type<CivicTypes>("CIVIC_MERCANTILISM"));
		CHECK(player(1).isNoForeignTrade());
		CHECK_EQUAL(ottoman, player(0).canHaveTradeRoutesWith((PlayerTypes)1));
		CHECK_EQUAL(ottoman ? 2 : 0, player(0).AI_countPotentialForeignTradeCities(false, true));
		CHECK_EQUAL(2, player(0).AI_countPotentialForeignTradeCities(false, false));
	}
}

TEST(arabia_and_the_shrine)
{
	CvCity* city = start("CIVILIZATION_ARABIA");
	adoptReligion(0);
	const ReligionTypes religion = player(0).getStateReligion();
	player(1).getCapitalCity()->setHasReligion(religion, true, false, false);
	const int before = player(0).getShrineCommerceIncome(COMMERCE_GOLD, religion);
	CHECK(before > 0);
	learn(0, "TECH_DIVINE_RIGHT");
	CHECK_EQUAL(before * 3 / 2, player(0).getShrineCommerceIncome(COMMERCE_GOLD, religion));
	CHECK_EQUAL(before, player(1).getShrineCommerceIncome(COMMERCE_GOLD, religion));
	CHECK(city != NULL);
}

// "+3 food with Farm": what the help of a plot says about its resource. The improvement has to give exactly that.
TEST(yields_of_improved_resources_are_shown_correctly)
{
	int shown = 0;
	for (const char* civilization : {"CIVILIZATION_CHINA", "CIVILIZATION_CELT", "CIVILIZATION_RUSSIA", "CIVILIZATION_FRANCE"})
	{
		start(civilization);
		player(0).setCurrentEra(ERA_MEDIEVAL);
		CvPlot* plot = at(6, 6);
		for (int hills = 0; hills < 2; hills++)
			for (int i = 0; i < GC.getNumBonusInfos(); i++)
			{
				const BonusTypes bonus = (BonusTypes)i;
				if (GC.getBonusInfo(bonus).getTechReveal() != NO_TECH)
					team(0).setHasTech((TechTypes)GC.getBonusInfo(bonus).getTechReveal(), true, (PlayerTypes)0, false, false);
				plot->setPlotType(hills ? PLOT_HILLS : PLOT_LAND);
				plot->setBonusType(bonus);
				if (plot->getBonusType((TeamTypes)0) != bonus || team(0).isBonusObsolete(bonus))
					continue;
				ImprovementTypes improvement = NO_IMPROVEMENT;
				for (int j = 0; j < GC.getNumBuildInfos() && improvement == NO_IMPROVEMENT; j++)
				{
					const ImprovementTypes candidate = (ImprovementTypes)GC.getBuildInfo((BuildTypes)j).getImprovement();
					if (candidate != NO_IMPROVEMENT && GC.getImprovementInfo(candidate).isImprovementBonusTrade(bonus) && plot->canHaveImprovement(candidate, (PlayerTypes)0, true))
						improvement = candidate;
				}
				if (improvement == NO_IMPROVEMENT)
					continue;
				std::wstring expected;
				for (int j = 0; j < NUM_YIELD_TYPES; j++)
				{
					const int change = plot->calculateImprovementYieldChange(improvement, (YieldTypes)j, (PlayerTypes)0)
						- player(0).getImprovementYieldChange(improvement, (YieldTypes)j) - team(0).getImprovementYieldChange(improvement, (YieldTypes)j); // civics and techs are not part of the text
					if (change != 0)
						expected += (expected.empty() ? L"\n" : L", ") + std::wstring(change > 0 ? L"+" : L"") + std::to_wstring(change) + (wchar_t)GC.getYieldInfo((YieldTypes)j).getChar();
				}
				if (expected.empty())
					continue;
				CvWStringBuffer text;
				GAMETEXT.setPlotHelp(text, plot);
				shown++;
				if (std::wstring(text.getCString()).find(expected) == std::wstring::npos)
					failTest(__FILE__, __LINE__, std::string(civilization) + " " + GC.getBonusInfo(bonus).getType() + (hills ? " on hills" : "") + ": the help doesn't show" + std::string(expected.begin(), expected.end()));
			}
	}
	CHECK(shown > 40);
}

// The Mayan city on the marble is older than Masonry.
TEST(maya_use_the_resource_under_their_city_as_soon_as_they_can)
{
	start("CIVILIZATION_MAYA");
	const BonusTypes marble = type<BonusTypes>("BONUS_MARBLE");
	at(5, 12)->setBonusType(marble);
	found(0, 5, 12);
	const int before = yield(5, 12, YIELD_PRODUCTION);
	learn(0, "TECH_MASONRY");
	CHECK_EQUAL(before + GC.getImprovementInfo(type<ImprovementTypes>("IMPROVEMENT_QUARRY")).getImprovementBonusYield(marble, YIELD_PRODUCTION), yield(5, 12, YIELD_PRODUCTION));
}

// Mines can discover resources, and events can reveal them.
TEST(russian_workshops_profit_from_discovered_resources)
{
	for (const bool revealed : {false, true})
	{
		start("CIVILIZATION_RUSSIA");
		const BonusTypes iron = type<BonusTypes>("BONUS_IRON");
		player(0).setCurrentEra(ERA_MEDIEVAL);
		put(6, 5, "IMPROVEMENT_WORKSHOP");
		if (!revealed)
			learn(0, "TECH_IRON_WORKING");
		const int before = yield(6, 5, YIELD_COMMERCE);
		at(6, 6)->setBonusType(iron);
		if (revealed)
		{
			CHECK_EQUAL(before, yield(6, 5, YIELD_COMMERCE));
			team(0).setForceRevealedBonus(iron, true);
		}
		CHECK_EQUAL(before + 2, yield(6, 5, YIELD_COMMERCE));
	}
}

TEST(russian_resources_follow_the_capital_to_another_continent)
{
	TestEngine::newGame({"CIVILIZATION_RUSSIA", "CIVILIZATION_FRANCE"});
	for (int y = 0; y < GC.getMap().getGridHeight(); y++) // Two continents
		for (int x : {0, 10})
			at(x, y)->setPlotType(PLOT_OCEAN, false, false);
	GC.getMap().recalculateAreas();
	learn(0, "TECH_IRON_WORKING");
	player(0).setCurrentEra(ERA_MEDIEVAL);
	CvCity* west = found(0, 5, 5);
	CvCity* east = found(0, 15, 5);
	CHECK(west->area() != east->area());
	for (int x : {6, 16})
	{
		at(x, 6)->setPlotType(PLOT_HILLS);
		at(x, 6)->setBonusType(type<BonusTypes>("BONUS_IRON"));
		at(x, 6)->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_MINE"));
	}
	const int home = yield(6, 6, YIELD_PRODUCTION), abroad = yield(16, 6, YIELD_PRODUCTION);
	CHECK(home > abroad);
	const BuildingTypes palace = type<BuildingTypes>("BUILDING_PALACE");
	west->setNumRealBuilding(palace, 0);
	east->setNumRealBuilding(palace, 1);
	CHECK(east->isCapital());
	CHECK_EQUAL(abroad, yield(6, 6, YIELD_PRODUCTION));
	CHECK_EQUAL(home, yield(16, 6, YIELD_PRODUCTION));
}
