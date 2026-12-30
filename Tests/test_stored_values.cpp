#include "engine/WholeGame.h"

// The DLL stores results such as the maintenance of a city, and calculates them again when something changes. If a rule
// forgets to do that, the old number stays, often for many turns. Here, everything is calculated again after every change.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvRandom dice;
static int upTo(int count) { return count > 0 ? (int)dice.get((unsigned short)count) : 0; }

typedef std::map<std::string, int> Values;

static Values valuesOf(const CvCity& city)
{
	Values v;
	v["maintenance"] = city.getMaintenanceTimes100();
	v["colony"] = city.isColony();
	v["distance to the capital"] = city.getDistanceToCapital();
	v["temple of the state religion"] = city.hasStateReligionTemple();
	v["happiness"] = city.happyLevel();
	v["unhappiness"] = city.unhappyLevel();
	v["health"] = city.goodHealth();
	v["bad health"] = city.badHealth();
	v["defense"] = city.getTotalDefense(false);
	v["great people"] = city.getGreatPeopleRate();
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
	{
		v[std::string(GC.getYieldInfo((YieldTypes)i).getType())] = city.getYieldRate((YieldTypes)i);
		v[std::string(GC.getYieldInfo((YieldTypes)i).getType()) + " from trade"] = city.getTradeYield((YieldTypes)i);
	}
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		v[GC.getCommerceInfo((CommerceTypes)i).getType()] = city.getCommerceRateTimes100((CommerceTypes)i);
	return v;
}

struct Recalculation { const char* name; std::function<void(CvCity&)> run; };

static const std::vector<Recalculation>& recalculations()
{
	static const std::vector<Recalculation> all = {
		{"updateColonialStatus", [](CvCity& c) { c.updateColonialStatus(); }},
		{"updateDistanceToCapital", [](CvCity& c) { c.updateDistanceToCapital(); }},
		{"updateStateReligionTempleCache", [](CvCity& c) { c.updateStateReligionTempleCache(); }},
		{"updateResources", [](CvCity& c) { c.updateResources(); }},
		{"updateFeatureHealth", [](CvCity& c) { c.updateFeatureHealth(); }},
		{"updateFeatureHappiness", [](CvCity& c) { c.updateFeatureHappiness(); }},
		{"updateFreshWaterHealth", [](CvCity& c) { c.updateFreshWaterHealth(); }},
		{"updatePowerHealth", [](CvCity& c) { c.updatePowerHealth(); }},
		{"updateExtraBuildingHappiness", [](CvCity& c) { c.updateExtraBuildingHappiness(); }},
		{"updateExtraBuildingHealth", [](CvCity& c) { c.updateExtraBuildingHealth(); }},
		{"updateReligionHappiness", [](CvCity& c) { c.updateReligionHappiness(); }},
		{"updateCorporation", [](CvCity& c) { c.updateCorporation(); }},
		{"updateExtraSpecialistYield", [](CvCity& c) { c.updateExtraSpecialistYield(); }},
		{"updateYield", [](CvCity& c) { c.updateYield(); }},
		{"updateBuildingCommerce", [](CvCity& c) { c.updateBuildingCommerce(); }},
		{"updateReligionCommerce", [](CvCity& c) { c.updateReligionCommerce(); }},
		{"updateFeatureCommerce", [](CvCity& c) { c.updateFeatureCommerce(); }},
		{"updateGoldForHappinessBonus", [](CvCity& c) { c.updateGoldForHappinessBonus(); }},
		{"updateHappinessCommerce", [](CvCity& c) { c.updateHappinessCommerce(); }},
		{"updateCommerce", [](CvCity& c) { c.updateCommerce(); }},
		{"updateMaintenance", [](CvCity& c) { c.updateMaintenance(); }},
	};
	return all;
}

static std::vector<CvCity*> allCities()
{
	std::vector<CvCity*> cities;
	for (int i = 0; i < 4; i++)
	{
		int loop;
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
			cities.push_back(city);
	}
	return cities;
}

// Calculates everything again and notes what was out of date.
static void recalculate(const std::string& change, std::map<std::string, std::string>* outdated)
{
	for (CvCity* city : allCities())
		for (const Recalculation& r : recalculations())
		{
			const Values before = valuesOf(*city);
			r.run(*city);
			if (!outdated)
				continue;
			for (const auto& now : valuesOf(*city))
				if (now.second != before.at(now.first))
				{
					std::string& example = (*outdated)[change + " | " + r.name + " | " + now.first];
					if (example.empty())
						example = std::to_string(before.at(now.first)) + " instead of " + std::to_string(now.second);
				}
		}
}

static std::string changeSomething()
{
	CvPlayerAI& p = player(upTo(4));
	const std::vector<CvCity*> cities = allCities();
	CvCity* city = cities[upTo((int)cities.size())];
	switch (upTo(21))
	{
	case 0:
	{
		const CivicTypes civic = (CivicTypes)upTo(GC.getNumCivicInfos());
		p.setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
		return std::string("civic ") + GC.getCivicInfo(civic).getType();
	}
	case 1:
		p.setLastStateReligion((ReligionTypes)(upTo(GC.getNumReligionInfos() + 1) - 1));
		return "state religion";
	case 2:
	{
		const ReligionTypes religion = (ReligionTypes)upTo(GC.getNumReligionInfos());
		city->setHasReligion(religion, !city->isHasReligion(religion), false, false);
		return "religion in a city";
	}
	case 3:
		city->setPopulation(1 + upTo(20));
		return "population";
	case 4: case 5: case 6: case 7:
	{
		const BuildingTypes building = (BuildingTypes)GC.getCivilizationInfo(GET_PLAYER(city->getOwner()).getCivilizationType()).getCivilizationBuildings(upTo(GC.getNumBuildingClassInfos()));
		if (building == NO_BUILDING || GC.getBuildingInfo(building).isCapital())
			return "nothing";
		if (!city->getNumRealBuilding(building) && GC.getGame().isBuildingClassMaxedOut((BuildingClassTypes)GC.getBuildingInfo(building).getBuildingClassType()))
			return "nothing"; // The wonder exists already.
		city->setNumRealBuilding(building, city->getNumRealBuilding(building) ? 0 : 1);
		return std::string("building ") + GC.getBuildingInfo(building).getType();
	}
	case 8:
	{
		const BonusTypes bonus = (BonusTypes)upTo(GC.getNumBonusInfos());
		city->changeFreeBonus(bonus, city->getFreeBonus(bonus) ? -1 : 1);
		return "resource";
	}
	case 9:
		city->changeFreeSpecialistCount((SpecialistTypes)upTo(GC.getNumSpecialistInfos()), 1);
		return "specialist";
	case 10:
	{
		const BuildingTypes palace = type<BuildingTypes>("BUILDING_PALACE");
		CvPlayer& owner = GET_PLAYER(city->getOwner());
		if (city->isCapital() || owner.getCapitalCity() == NULL)
			return "nothing";
		owner.getCapitalCity()->setNumRealBuilding(palace, 0);
		city->setNumRealBuilding(palace, 1);
		return "capital";
	}
	case 11: case 12:
	{
		const TechTypes tech = (TechTypes)upTo(GC.getNumTechInfos());
		if (GET_TEAM(p.getTeam()).isHasTech(tech))
			return "nothing";
		GET_TEAM(p.getTeam()).setHasTech(tech, true, p.getID(), false, false);
		return std::string("tech ") + GC.getTechInfo(tech).getType();
	}
	case 13:
		p.changeGoldenAgeTurns(p.isGoldenAge() ? -p.getGoldenAgeTurns() : 5);
		return "golden age";
	case 14:
	{
		CvPlot* plot = city->getCityIndexPlot(1 + upTo(NUM_CITY_PLOTS - 1));
		if (!plot || plot->isWater() || plot->isCity())
			return "nothing";
		if (upTo(2))
		{
			plot->setFeatureType(plot->getFeatureType() == NO_FEATURE ? type<FeatureTypes>("FEATURE_FOREST") : NO_FEATURE);
			return "forest";
		}
		plot->setImprovementType(plot->getImprovementType() == NO_IMPROVEMENT ? type<ImprovementTypes>("IMPROVEMENT_TOWN") : NO_IMPROVEMENT);
		return "improvement";
	}
	case 15:
	{
		const int culture = GC.getGame().getCultureThreshold((CultureLevelTypes)(1 + upTo(3))) + 1;
		if (culture <= city->getCulture(city->getOwner()))
			return "nothing";
		city->setCulture(city->getOwner(), culture, true, true);
		return "culture";
	}
	case 16:
		if (city->getOwner() == p.getID() || GET_PLAYER(city->getOwner()).getNumCities() < 2)
			return "nothing";
		p.acquireCity(city, false, true, true);
		return "traded city";
	case 17:
		if (p.getCurrentEra() >= GC.getNumEraInfos() - 1)
			return "nothing";
		p.setCurrentEra((EraTypes)(p.getCurrentEra() + 1));
		return std::string("era ") + GC.getEraInfo(p.getCurrentEra()).getType() + " for " + GC.getCivilizationInfo(p.getCivilizationType()).getType();
	case 19:
	{
		CvPlot* plot = city->getCityIndexPlot(1 + upTo(NUM_CITY_PLOTS - 1));
		if (!plot || plot->isCity())
			return "nothing";
		plot->setOwner((PlayerTypes)(upTo(5) - 1), true, true);
		return "owner of a plot";
	}
	case 18:
		p.changeAnarchyTurns(p.isAnarchy() ? -p.getAnarchyTurns() : 1);
		return "anarchy";
	default:
	{
		const CommerceTypes commerce = (CommerceTypes)upTo(NUM_COMMERCE_TYPES);
		p.setCommercePercent(commerce, 10 * upTo(11));
		return "slider";
	}
	}
}

static int seedOffset() { return getenv("SEED") ? atoi(getenv("SEED")) : 0; }

static void checkStoredValues(const char* era, int turns, int seed, int changes)
{
	seed += seedOffset();
	startGame(era, seed);
	playTurns(turns);
	dice.init(seed);
	std::map<std::string, std::string> outdated;
	recalculate("", NULL);
	recalculate("", NULL);
	for (int i = 0; i < changes; i++)
	{
		const std::string change = changeSomething();
		const size_t known = outdated.size();
		recalculate(change, &outdated);
		if (outdated.size() > known)
			recalculate(change, NULL);
	}
	for (const auto& entry : outdated)
		failTest(__FILE__, __LINE__, entry.first + ": " + entry.second);
}

TEST(stored_values_in_an_ancient_game) { checkStoredValues("ERA_ANCIENT", 60, 3, 50); }
TEST(stored_values_in_a_renaissance_game) { checkStoredValues("ERA_RENAISSANCE", 10, 6, 50); }
TEST(stored_values_in_a_modern_game) { checkStoredValues("ERA_MODERN", 5, 9, 50); }

static CvCity* startWithTwoCities(const char* civilization)
{
	TestEngine::newGame({civilization, "CIVILIZATION_FRANCE"}, "ERA_ANCIENT", 24);
	player(1).found(20, 20);
	player(0).found(5, 5);
	player(0).found(10, 5);
	CvCity* city = GC.getMap().plot(10, 5)->getPlotCity();
	city->setPopulation(10);
	return city;
}

static void build(CvCity* city, const char* building) { city->setNumRealBuilding(type<BuildingTypes>(building), 1); }

TEST(the_great_wall_lowers_maintenance_immediately)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_CHINA");
	const int before = city->getMaintenanceTimes100();
	build(player(0).getCapitalCity(), "BUILDING_GREAT_WALL");
	CHECK(city->getMaintenanceTimes100() < before);
}

TEST(the_sistine_chapel_helps_other_cities_immediately)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_CHINA");
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	player(0).setLastStateReligion(type<ReligionTypes>("RELIGION_HINDUISM"));
	city->setHasReligion(type<ReligionTypes>("RELIGION_HINDUISM"), true, false, false);
	build(city, "BUILDING_HINDU_TEMPLE");
	const int before = city->getBuildingCommerce(COMMERCE_CULTURE);
	build(player(0).getCapitalCity(), "BUILDING_SISTINE_CHAPEL");
	CHECK_EQUAL(before + GC.getBuildingInfo(type<BuildingTypes>("BUILDING_SISTINE_CHAPEL")).getStateReligionCommerce(COMMERCE_CULTURE), city->getBuildingCommerce(COMMERCE_CULTURE));
}

TEST(hotels_count_new_wonders_and_culture)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_CHINA");
	build(city, "BUILDING_HOTEL");
	const int before = city->getBuildingCommerce(COMMERCE_GOLD), level = city->getCultureLevel();
	build(city, "BUILDING_STONEHENGE");
	CHECK_EQUAL(before + 1, city->getBuildingCommerce(COMMERCE_GOLD));
	city->setCulture((PlayerTypes)0, GC.getGame().getCultureThreshold((CultureLevelTypes)3) + 1, true, true);
	CHECK_EQUAL(3, (int)city->getCultureLevel());
	CHECK_EQUAL(before + 1 + 3 - level, city->getBuildingCommerce(COMMERCE_GOLD));
}

// Celtic cities get culture from every forest in their borders.
TEST(cities_lose_the_bonuses_of_lost_plots)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_CELT");
	CvPlot* plot = GC.getMap().plot(11, 6);
	CHECK_EQUAL(0, (int)plot->getOwner());
	const int without = city->getBaseCommerceRateTimes100(COMMERCE_CULTURE);
	plot->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
	const int with = city->getBaseCommerceRateTimes100(COMMERCE_CULTURE);
	CHECK(with > without);
	plot->setOwner((PlayerTypes)1, false, false);
	CHECK_EQUAL(without, city->getBaseCommerceRateTimes100(COMMERCE_CULTURE));
	plot->setOwner((PlayerTypes)0, false, false);
	CHECK_EQUAL(with, city->getBaseCommerceRateTimes100(COMMERCE_CULTURE));
	plot->setOwner(NO_PLAYER, false, false);
	CHECK_EQUAL(without, city->getBaseCommerceRateTimes100(COMMERCE_CULTURE));
}

TEST(khmer_cities_get_gold_as_soon_as_they_have_the_state_religion)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_KHMER");
	player(0).setCurrentEra(ERA_MEDIEVAL);
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
	city->setHasReligion(type<ReligionTypes>("RELIGION_HINDUISM"), true, false, false);
	const auto stored = [&]() { return city->getCommerceRateTimes100(COMMERCE_GOLD); };
	const auto calculated = [&]() { city->updateCommerce(); return stored(); };
	for (const char* religion : {"RELIGION_HINDUISM", "RELIGION_BUDDHISM"})
	{
		player(0).setLastStateReligion(type<ReligionTypes>(religion));
		const int gold = stored();
		CHECK_EQUAL(calculated(), gold);
	}
}
