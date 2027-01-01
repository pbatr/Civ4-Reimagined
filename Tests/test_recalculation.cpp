#include "engine/WholeGame.h"

// Cities and players remember most of their numbers and only update them when something changes.
// If the game forgets such an update, calculating everything again in the middle of a game changes a number.

namespace
{

struct Update
{
	std::string name;
	void (*run)();
};

template <void (CvCity::*update)()> void inAllCities()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		int loop;
		const CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			(city->*update)();
	}
}

template <void (CvPlayer::*update)()> void forAllPlayers()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive())
			(GET_PLAYER((PlayerTypes)i).*update)();
}

void updateBonusRatios()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
		if (GET_PLAYER((PlayerTypes)i).isAlive())
			GET_PLAYER((PlayerTypes)i).updateBonusRatio(true);
}

void updateThresholds()
{
	for (int i = 0; i < MAX_PLAYERS; i++)
		for (int j = 0; j < NUM_YIELD_TYPES && GET_PLAYER((PlayerTypes)i).isAlive(); j++)
			GET_PLAYER((PlayerTypes)i).updateExtraYieldThreshold((YieldTypes)j);
}

// Without what the game updates only once a turn on purpose, such as trade routes, inflation and the anger about wars.
const Update updates[] = {
	{"yields of the cities", inAllCities<&CvCity::updateYield>},
	{"distance to the capital", inAllCities<&CvCity::updateDistanceToCapital>},
	{"colonies", inAllCities<&CvCity::updateColonialStatus>},
	{"maintenance", inAllCities<&CvCity::updateMaintenance>},
	{"health from fresh water", inAllCities<&CvCity::updateFreshWaterHealth>},
	{"health from features", inAllCities<&CvCity::updateFeatureHealth>},
	{"health from power", inAllCities<&CvCity::updatePowerHealth>},
	{"happiness from buildings", inAllCities<&CvCity::updateExtraBuildingHappiness>},
	{"health from buildings", inAllCities<&CvCity::updateExtraBuildingHealth>},
	{"happiness from features", inAllCities<&CvCity::updateFeatureHappiness>},
	{"commerce from features", inAllCities<&CvCity::updateFeatureCommerce>},
	{"happiness from religions", inAllCities<&CvCity::updateReligionHappiness>},
	{"yields of specialists", inAllCities<&CvCity::updateExtraSpecialistYield>},
	{"commerce", inAllCities<&CvCity::updateCommerce>},
	{"commerce from happiness", inAllCities<&CvCity::updateHappinessCommerce>},
	{"commerce from buildings", inAllCities<&CvCity::updateBuildingCommerce>},
	{"commerce from religions", inAllCities<&CvCity::updateReligionCommerce>},
	{"corporations", inAllCities<&CvCity::updateCorporation>},
	{"free buildings", inAllCities<&CvCity::updateFreeBuildings>},
	{"temples of the state religion", inAllCities<&CvCity::updateStateReligionTempleCache>},
	{"longest anarchy", forAllPlayers<&CvPlayer::updateMaxAnarchyTurns>},
	{"production turned into commerce", forAllPlayers<&CvPlayer::updateProductionToCommerceModifier>},
	{"colonial cities", forAllPlayers<&CvPlayer::updateColonialCities>},
	{"value of resources", updateBonusRatios},
	{"thresholds of extra yields", updateThresholds},
};

void recalculate(const std::string& when)
{
	for (int i = 0; i < GC.getMap().numPlots(); i++) // Without a city that can work them, plots only show their yield. It's updated later.
		if (!GC.getMap().plotByIndex(i)->getWorkingCity())
			GC.getMap().plotByIndex(i)->updateYield();
	for (const Update& update : updates)
	{
		SavedGame before, after;
		calculateCityRanks();
		saveGame(before);
		update.run();
		calculateCityRanks();
		saveGame(after);
		checkEqual(before, after, when + ", after updating " + update.name);
	}
}

void checkRecalculation(const char* era, int seed, int turns, MapKind mapKind)
{
	startGame(era, seed, mapKind);
	for (int turn = 5; turn <= turns; turn += 5)
	{
		playTurns(5);
		recalculate(std::string(era) + ", turn " + std::to_string(turn));
	}
}

// What a file of the World Builder contains
struct Scenario
{
	struct City { int x, y, owner, population; std::vector<int> buildings, religions, holy, corporations, headquarters, specialists, culture; };
	struct Unit { int x, y, owner, type, role, level, experience; std::vector<int> promotions; };
	struct Plot { int bonus, improvement, feature, variety, route; };
	struct Player { int gold, religion, era; std::vector<int> civics, techs, met, wars, projects; };
	std::vector<City> cities;
	std::vector<Unit> units;
	std::vector<Plot> plots;
	std::vector<Player> players;
};

Scenario writeScenario()
{
	Scenario result;
	CvGame& game = GC.getGame();
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot& p = *GC.getMap().plotByIndex(i);
		result.plots.push_back({p.getBonusType(), p.getImprovementType(), p.getFeatureType(), p.getFeatureVariety(), p.getRouteType()});
	}
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		CvTeam& team = GET_TEAM((TeamTypes)i);
		Scenario::Player p = {player.getGold(), player.getLastStateReligion(), player.getCurrentEra(), {}, {}, {}, {}, {}};
		for (int j = 0; j < GC.getNumCivicOptionInfos(); j++) p.civics.push_back(player.getCivics((CivicOptionTypes)j));
		for (int j = 0; j < GC.getNumTechInfos(); j++) if (team.isHasTech((TechTypes)j)) p.techs.push_back(j);
		for (int j = 0; j < 4; j++) if (j != i && team.isHasMet((TeamTypes)j)) p.met.push_back(j);
		for (int j = 0; j < 4; j++) if (j != i && team.isAtWar((TeamTypes)j)) p.wars.push_back(j);
		for (int j = 0; j < GC.getNumProjectInfos(); j++) for (int k = 0; k < team.getProjectCount((ProjectTypes)j); k++) p.projects.push_back(j);
		result.players.push_back(p);
		int loop;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			Scenario::City c = {city->getX(), city->getY(), i, city->getPopulation(), {}, {}, {}, {}, {}, {}, {}};
			for (int j = 0; j < GC.getNumBuildingInfos(); j++) if (city->getNumRealBuilding((BuildingTypes)j) > 0) c.buildings.push_back(j);
			for (int j = 0; j < GC.getNumReligionInfos(); j++) if (city->isHasReligion((ReligionTypes)j)) c.religions.push_back(j);
			for (int j = 0; j < GC.getNumReligionInfos(); j++) if (game.getHolyCity((ReligionTypes)j) == city) c.holy.push_back(j);
			for (int j = 0; j < GC.getNumCorporationInfos(); j++) if (city->isHasCorporation((CorporationTypes)j)) c.corporations.push_back(j);
			for (int j = 0; j < GC.getNumCorporationInfos(); j++) if (game.getHeadquarters((CorporationTypes)j) == city) c.headquarters.push_back(j);
			for (int j = 0; j < GC.getNumSpecialistInfos(); j++) for (int k = 0; k < city->getFreeSpecialistCount((SpecialistTypes)j); k++) c.specialists.push_back(j);
			for (int j = 0; j < MAX_CIV_PLAYERS; j++) c.culture.push_back(city->getCulture((PlayerTypes)j));
			result.cities.push_back(c);
		}
		for (CvUnit* unit = player.firstUnit(&loop); unit; unit = player.nextUnit(&loop))
		{
			Scenario::Unit u = {unit->getX(), unit->getY(), i, unit->getUnitType(), unit->AI_getUnitAIType(), unit->getLevel(), unit->getExperience(), {}};
			for (int j = 0; j < GC.getNumPromotionInfos(); j++) if (unit->isHasPromotion((PromotionTypes)j)) u.promotions.push_back(j);
			result.units.push_back(u);
		}
	}
	return result;
}

// The same calls in the same order as in the game's CvWBDesc.py
void readScenario(const Scenario& scenario)
{
	CvGame& game = GC.getGame();
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		int loop;
		for (CvUnit* unit = GET_PLAYER((PlayerTypes)i).firstUnit(&loop); unit; unit = GET_PLAYER((PlayerTypes)i).nextUnit(&loop))
			unit->kill(false);
	}
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot& p = *GC.getMap().plotByIndex(i);
		p.setBonusType((BonusTypes)scenario.plots[i].bonus);
		p.setImprovementType((ImprovementTypes)scenario.plots[i].improvement);
		p.setFeatureType((FeatureTypes)scenario.plots[i].feature, scenario.plots[i].variety);
		p.setRouteType((RouteTypes)scenario.plots[i].route, true);
	}
	for (int i = 0; i < 4; i++)
	{
		CvTeam& team = GET_TEAM((TeamTypes)i);
		const Scenario::Player& p = scenario.players[i];
		for (int j : p.techs) team.setHasTech((TechTypes)j, true, NO_PLAYER, false, false);
		for (int j : p.met) team.meet((TeamTypes)j, false);
		for (int j : p.wars) team.declareWar((TeamTypes)j, false, NO_WARPLAN);
		for (int j : p.projects) team.changeProjectCount((ProjectTypes)j, 1);
	}
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		const Scenario::Player& p = scenario.players[i];
		player.setGold(p.gold);
		if (p.religion != NO_RELIGION) player.setLastStateReligion((ReligionTypes)p.religion);
		player.setCurrentEra((EraTypes)p.era);
		for (size_t j = 0; j < p.civics.size(); j++) player.setCivics((CivicOptionTypes)j, (CivicTypes)p.civics[j]);
	}
	for (const Scenario::City& c : scenario.cities)
	{
		CvCity* city = GET_PLAYER((PlayerTypes)c.owner).initCity(c.x, c.y, true, true);
		city->setPopulation(c.population);
		city->setCulture((PlayerTypes)c.owner, c.culture[c.owner], true, true);
		for (int j : c.buildings) city->setNumRealBuilding((BuildingTypes)j, 1);
		for (int j : c.religions) city->setHasReligion((ReligionTypes)j, true, false, true);
		for (int j : c.holy) game.setHolyCity((ReligionTypes)j, city, false);
		for (int j : c.corporations) city->setHasCorporation((CorporationTypes)j, true, false, true);
		for (int j : c.headquarters) game.setHeadquarters((CorporationTypes)j, city, false);
		for (int j : c.specialists) city->changeFreeSpecialistCount((SpecialistTypes)j, 1);
		for (int j = 0; j < MAX_CIV_PLAYERS; j++) if (c.culture[j] > 0) city->setCulture((PlayerTypes)j, c.culture[j], true, true);
	}
	for (const Scenario::Unit& u : scenario.units)
	{
		CvUnit* unit = GET_PLAYER((PlayerTypes)u.owner).initUnit((UnitTypes)u.type, u.x, u.y, (UnitAITypes)u.role, NO_DIRECTION);
		unit->setLevel(u.level);
		unit->setExperience(u.experience);
		for (int j : u.promotions) unit->setHasPromotion((PromotionTypes)j, true);
	}
}

// What players get from their technologies, religion, era, civics and buildings
std::vector<std::vector<int>> getEffects()
{
	std::vector<std::vector<int>> result;
	for (int i = 0; i < 4; i++)
	{
		const CvPlayer& p = GET_PLAYER((PlayerTypes)i);
		std::vector<int> effects = {GC.getGame().areIdeologiesEnabled(), p.getIdeology(), p.getStateReligion(), p.getTradeRoutes(), p.getWorkerSpeedModifier(),
			p.getFeatureProductionModifier(), p.getExtraHealth(), p.getFreeExperience(), p.getLevelExperienceModifier(), p.getMaxConscript(), p.getNumCities(), p.getNumUnits()};
		for (int j = 0; j < NUM_COMMERCE_TYPES; j++) effects.push_back(p.getCommerceRateModifier((CommerceTypes)j));
		for (int j = 0; j < NUM_YIELD_TYPES; j++) effects.push_back(p.getYieldRateModifier((YieldTypes)j));
		for (int j = 0; j < NUM_YIELD_TYPES; j++) effects.push_back(p.getSeaPlotYield((YieldTypes)j));
		result.push_back(effects);
	}
	return result;
}

void checkScenario(const char* era, int seed, int turns, MapKind mapKind)
{
	startGame(era, seed, mapKind);
	playTurns(turns);
	const Scenario scenario = writeScenario();
	const std::vector<std::vector<int>> original = getEffects();
	startGame("ERA_ANCIENT", seed, mapKind);
	readScenario(scenario);
	const std::vector<std::vector<int>> copy = getEffects();
	for (size_t i = 0; i < original.size(); i++)
		for (size_t j = 0; j < original[i].size(); j++)
			if (original[i][j] != copy[i][j])
				failTest(__FILE__, __LINE__, std::string(era) + ", player " + std::to_string(i) + ", effect " + std::to_string(j) + ": " + std::to_string(copy[i][j]) + " instead of " + std::to_string(original[i][j]));
	checkTotals("after loading a scenario");
	recalculate(std::string("scenario from ") + era);
	playTurns(3);
	checkTotals("3 turns after loading a scenario");
	recalculate(std::string("3 turns after the scenario from ") + era);
}

} // namespace

TEST(nothing_changes_when_it_is_calculated_again_in_the_ancient_era) { checkRecalculation("ERA_ANCIENT", 1, 50, ONE_CONTINENT); }
TEST(nothing_changes_when_it_is_calculated_again_in_the_renaissance) { checkRecalculation("ERA_RENAISSANCE", 3, 30, ISLANDS); }
TEST(nothing_changes_when_it_is_calculated_again_in_the_modern_era) { checkRecalculation("ERA_MODERN", 6, 30, ONE_CONTINENT); }

// Scenarios and maps of the World Builder set technologies, religions, eras and civics before the first city exists.
TEST(scenarios_start_with_the_right_numbers_in_the_renaissance) { checkScenario("ERA_RENAISSANCE", 3, 15, ONE_CONTINENT); }
TEST(scenarios_start_with_the_right_numbers_in_the_modern_era) { checkScenario("ERA_MODERN", 6, 10, ISLANDS); }
TEST(scenarios_start_with_the_right_numbers_in_the_ancient_era) { checkScenario("ERA_ANCIENT", 1, 50, ONE_CONTINENT); }

// Maintenance, colonies and some unique powers depend on where the capital is. Everything has to follow when the Palace moves.
TEST(everything_is_updated_when_the_capital_moves)
{
	startGame("ERA_MODERN", 7, ISLANDS);
	playTurns(3);
	const BuildingClassTypes palace = type<BuildingClassTypes>("BUILDINGCLASS_PALACE");
	int moves = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		const BuildingTypes building = (BuildingTypes)GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationBuildings(palace);
		int loop;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
			if (!city->isCapital())
			{
				player.getCapitalCity()->setNumRealBuilding(building, 0);
				city->setNumRealBuilding(building, 1);
				CHECK(city->isCapital());
				moves++;
				break;
			}
	}
	CHECK_USUAL(moves > 0);
	checkTotals("after moving the capitals");
	recalculate("after moving the capitals");
}
