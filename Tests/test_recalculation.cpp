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

namespace
{

// Something random that can happen in a game, or nothing if it isn't possible right now
std::string changeSomething(CvRandom& random, CivicTypes fixedCivic)
{
	const auto pick = [&](int count) { return (int)random.get(count); };
	const PlayerTypes first = (PlayerTypes)pick(4), second = (PlayerTypes)((first + 1 + pick(3)) % 4);
	CvPlayer& player = GET_PLAYER(first);
	CvTeam& team = GET_TEAM(player.getTeam());
	CvTeam& otherTeam = GET_TEAM(GET_PLAYER(second).getTeam());
	if (!player.isAlive() || player.getNumCities() == 0 || !GET_PLAYER(second).isAlive())
		return "";
	int loop;
	CvCity* city = player.firstCity(&loop);
	for (int i = pick(player.getNumCities()); i > 0; i--)
		city = player.nextCity(&loop);
	CvPlot* plot = city->getCityIndexPlot(1 + pick(NUM_CITY_PLOTS - 1));
	const bool canChangePlot = plot && !plot->isCity() && plot->getOwner() == first;

	switch (pick(fixedCivic == NO_CIVIC ? 25 : 37))
	{
	case 0:
		if (player.getNumCities() == 1)
			return "";
		GET_PLAYER(second).acquireCity(city, true, false, true);
		return "a conquest";
	case 1:
		if (player.getNumCities() == 1)
			return "";
		GET_PLAYER(second).acquireCity(city, false, true, true);
		return "trading a city";
	case 2:
		if (player.getNumCities() == 1)
			return "";
		player.disband(city);
		return "razing a city";
	case 3:
		if (team.isVassal(otherTeam.getID()))
			team.setVassal(otherTeam.getID(), false, false);
		else if (!team.isAVassal() && !otherTeam.isAVassal() && team.getVassalCount() == 0)
			team.setVassal(otherTeam.getID(), true, false);
		return "a change of vassals";
	case 4:
		player.changeGoldenAgeTurns(player.isGoldenAge() ? -player.getGoldenAgeTurns() : 5);
		return "a golden age";
	case 5:
		player.changeAnarchyTurns(player.isAnarchy() ? -player.getAnarchyTurns() : 2);
		return "anarchy";
	case 6:
	{
		const CivicTypes civic = (CivicTypes)pick(GC.getNumCivicInfos());
		if (fixedCivic != NO_CIVIC && GC.getCivicInfo(civic).getCivicOptionType() == GC.getCivicInfo(fixedCivic).getCivicOptionType())
			return "";
		player.setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
		return GC.getCivicInfo(civic).getType();
	}
	case 7:
		player.setLastStateReligion((ReligionTypes)(pick(GC.getNumReligionInfos() + 1) - 1));
		return "a new state religion";
	case 8:
		city->changePopulation(city->getPopulation() > 3 && pick(2) ? -2 : 3);
		return "a change of the population";
	case 9:
	{
		const BuildingTypes building = (BuildingTypes)pick(GC.getNumBuildingInfos());
		if (GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationBuildings(GC.getBuildingInfo(building).getBuildingClassType()) != building)
			return "";
		city->setNumRealBuilding(building, city->getNumRealBuilding(building) ? 0 : 1);
		return GC.getBuildingInfo(building).getType();
	}
	case 10:
	{
		const TechTypes tech = (TechTypes)pick(GC.getNumTechInfos());
		if (team.isHasTech(tech) || player.isAnarchy())
			return "";
		team.setHasTech(tech, true, first, true, false);
		return GC.getTechInfo(tech).getType();
	}
	case 11:
	{
		const ReligionTypes religion = (ReligionTypes)pick(GC.getNumReligionInfos());
		city->setHasReligion(religion, !city->isHasReligion(religion), false, true);
		return "a change of religions";
	}
	case 12:
		city->setOccupationTimer(city->getOccupationTimer() ? 0 : 3);
		return "a revolt";
	case 13:
	{
		const ImprovementTypes improvement = (ImprovementTypes)(pick(GC.getNumImprovementInfos() + 1) - 1);
		if (!canChangePlot || (improvement != NO_IMPROVEMENT && !plot->canHaveImprovement(improvement, first)))
			return "";
		plot->setImprovementType(improvement);
		return "a new improvement";
	}
	case 14:
	{
		const FeatureTypes feature = (FeatureTypes)(pick(GC.getNumFeatureInfos() + 1) - 1);
		if (!canChangePlot || (feature != NO_FEATURE && !plot->canHaveFeature(feature)))
			return "";
		plot->setFeatureType(feature);
		return "a new feature";
	}
	case 15:
		if (!canChangePlot || plot->isWater())
			return "";
		plot->setRouteType((RouteTypes)(pick(GC.getNumRouteInfos() + 1) - 1), true);
		return "a new route";
	case 16:
		if (!canChangePlot)
			return "";
		plot->setBonusType((BonusTypes)(pick(GC.getNumBonusInfos() + 1) - 1));
		return "a new resource";
	case 17:
		if (!canChangePlot)
			return "";
		plot->setOwner(second, true, true);
		return "a new owner of a plot";
	case 18:
	{
		const CorporationTypes corporation = (CorporationTypes)pick(GC.getNumCorporationInfos());
		city->setHasCorporation(corporation, !city->isHasCorporation(corporation), false, true);
		return "a change of corporations";
	}
	case 19:
	{
		const SpecialistTypes specialist = (SpecialistTypes)pick(GC.getNumSpecialistInfos());
		city->changeFreeSpecialistCount(specialist, city->getFreeSpecialistCount(specialist) > 0 && pick(2) ? -1 : 1);
		return GC.getSpecialistInfo(specialist).getType();
	}
	case 20:
		city->changeCulture(first, 1000 * pick(20), true, true);
		return "more culture";
	case 21:
		if (team.isAVassal() || otherTeam.isAVassal())
			return "";
		if (team.isAtWar(otherTeam.getID()))
			team.makePeace(otherTeam.getID());
		else
			team.declareWar(otherTeam.getID(), false, NO_WARPLAN);
		return "war or peace";
	case 22:
	{
		const ProjectTypes project = (ProjectTypes)pick(GC.getNumProjectInfos());
		team.changeProjectCount(project, 1);
		return GC.getProjectInfo(project).getType();
	}
	case 23:
	{
		const BuildingTypes palace = (BuildingTypes)GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationBuildings(type<BuildingClassTypes>("BUILDINGCLASS_PALACE"));
		if (city->isCapital() || !player.getCapitalCity())
			return "";
		player.getCapitalCity()->setNumRealBuilding(palace, 0);
		city->setNumRealBuilding(palace, 1);
		return "a new capital";
	}
	case 24:
		player.setCommercePercent((CommerceTypes)pick(NUM_COMMERCE_TYPES), 10 * pick(11));
		return "a change of the sliders";
	case 25:
		city->changeHurryAngerTimer(city->getHurryAngerTimer() > 0 ? -city->getHurryAngerTimer() : 10);
		return "anger about rushed production";
	case 26:
		city->changeConscriptAngerTimer(city->getConscriptAngerTimer() > 0 ? -city->getConscriptAngerTimer() : 10);
		return "anger about drafted soldiers";
	case 27:
		city->changeDefyResolutionAngerTimer(city->getDefyResolutionAngerTimer() > 0 ? -city->getDefyResolutionAngerTimer() : 10);
		return "anger about a resolution";
	case 28:
		city->changeHappinessTimer(city->getHappinessTimer() > 0 ? -city->getHappinessTimer() : 10);
		return "temporary happiness";
	case 29:
		city->changeEspionageHappinessCounter(city->getEspionageHappinessCounter() > 0 ? -city->getEspionageHappinessCounter() : 5);
		return "anger caused by spies";
	case 30:
		city->changeExtraHappiness(pick(5) - 2);
		return "happiness from an event in a city";
	case 31:
		player.changeExtraHappiness(pick(5) - 2);
		return "happiness from an event in all cities";
	case 32:
		if (pick(2))
			player.initUnit(type<UnitTypes>("UNIT_WARRIOR"), city->getX(), city->getY(), NO_UNITAI, NO_DIRECTION);
		else if (city->plot()->getNumUnits() > 0)
			city->plot()->getUnitByIndex(0)->kill(false);
		return "a change of the garrison";
	case 33:
	{
		const BonusTypes bonus = (BonusTypes)pick(GC.getNumBonusInfos());
		player.changeBonusImport(bonus, player.getBonusImport(bonus) > 0 ? -1 : 1);
		return "a change of imports";
	}
	case 34:
		if (team.isAVassal() || !team.isAtWar(otherTeam.getID()))
			return "";
		team.changeWarWeariness(otherTeam.getID(), 20000);
		player.updateWarWearinessPercentAnger();
		return "weariness of a war";
	case 35:
		city->changeCulture(second, 2000 * pick(5), true, true);
		city->plot()->changeCulture(second, 2000 * pick(5), true);
		return "foreign culture";
	default:
		for (int i = 0; i < 5; i++)
			city->changePopulation(1);
		return "much more population";
	}
}

void checkRandomChanges(const char* era, int seed, MapKind mapKind, int changes, const char* fixedCivic = NULL)
{
	startGame(era, seed, mapKind);
	playTurns(4);
	CvRandom random;
	random.init(changes);
	const CivicTypes civic = fixedCivic ? type<CivicTypes>(fixedCivic) : NO_CIVIC;
	for (int i = 0; i < 4 && civic != NO_CIVIC; i++)
		GET_PLAYER((PlayerTypes)i).setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
	recalculate(std::string(era) + ", at the start");
	for (int i = 0; i < 100; i++)
	{
		const std::string change = changeSomething(random, civic);
		updateBonusRatios(); // Otherwise only updated every turn
		if (civic != NO_CIVIC)
			for (int j = 0; j < 4; j++)
				GET_PLAYER((PlayerTypes)j).AI_updateAssignWork(); // as in every update of the game
		if (!change.empty())
			recalculate(std::string(era) + ", change " + std::to_string(i) + ", after " + change);
	}
	checkTotals("after 100 random changes");
}

} // namespace

TEST(everything_is_updated_after_random_changes_in_the_ancient_era) { checkRandomChanges("ERA_ANCIENT", 31, ONE_CONTINENT, 31); }
TEST(everything_is_updated_after_random_changes_in_the_renaissance) { checkRandomChanges("ERA_RENAISSANCE", 12, ISLANDS, 12); }
TEST(everything_is_updated_after_random_changes_in_the_modern_era) { checkRandomChanges("ERA_MODERN", 213, ONE_CONTINENT, 33); } // also finds outdated ranks of cities after one is lost

// Happy citizens in the capital give more gold with Absolutism, so everything that changes happiness also changes commerce.
TEST(gold_from_happiness_is_updated_after_random_changes) { checkRandomChanges("ERA_RENAISSANCE", 5, ONE_CONTINENT, 5, "CIVIC_ABSOLUTISM"); }

// India gets food from every religion. That changes which of its cities has the most.
TEST(ranks_of_cities_follow_their_religions)
{
	TestEngine::newGame({"CIVILIZATION_INDIA", "CIVILIZATION_FRANCE"});
	CvPlayer& india = GET_PLAYER((PlayerTypes)0);
	for (int x : {5, 10})
		india.found(x, 5);
	CvCity* capital = GC.getMap().plot(5, 5)->getPlotCity();
	CvCity* second = GC.getMap().plot(10, 5)->getPlotCity();
	for (int i = 0; i < 3; i++) // A city without religions comes second.
	{
		CvCity* city = i % 2 ? second : capital;
		CvCity* other = i % 2 ? capital : second;
		calculateCityRanks();
		for (int j = 0; j < GC.getNumReligionInfos(); j++)
			city->setHasReligion((ReligionTypes)j, true, false, true);
		for (int j = 0; j < GC.getNumReligionInfos(); j++)
			other->setHasReligion((ReligionTypes)j, false, false, true);
		CHECK(city->getBaseYieldRate(YIELD_FOOD) > other->getBaseYieldRate(YIELD_FOOD));
		CHECK_EQUAL(1, city->findBaseYieldRateRank(YIELD_FOOD));
		CHECK_EQUAL(2, other->findBaseYieldRateRank(YIELD_FOOD));
	}
}

// The same for everything that changes the happiness of all cities at once
TEST(gold_from_happiness_follows_every_change_of_the_whole_empire)
{
	TestEngine::newGame({"CIVILIZATION_ROME", "CIVILIZATION_FRANCE"}, "ERA_RENAISSANCE");
	CvPlayer& rome = GET_PLAYER((PlayerTypes)0);
	CvPlayer& france = GET_PLAYER((PlayerTypes)1);
	rome.found(5, 5);
	france.found(14, 14);
	CvCity* city = rome.getCapitalCity();
	city->setPopulation(10);
	city->changeExtraHappiness(20);
	city->changeBuildingCommerceChange(type<BuildingClassTypes>("BUILDINGCLASS_PALACE"), COMMERCE_GOLD, 100); // so that every percent counts
	city->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_ARTIST"), 1);
	city->changeMilitaryHappinessUnits(4);
	city->plot()->changeCulture((PlayerTypes)1, 2 * city->plot()->countTotalCulture() + 1000, false);
	rome.setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_ABSOLUTISM")).getCivicOptionType(), type<CivicTypes>("CIVIC_ABSOLUTISM"));

	GET_TEAM((TeamTypes)0).changeCommerceFlexibleCount(COMMERCE_CULTURE, 1);
	rome.setCommercePercent(COMMERCE_CULTURE, 50);

	const std::pair<const char*, std::function<void()>> changes[] = {
		{"happiness from events and technologies", [&] { rome.changeExtraHappiness(2); }},
		{"happiness from civics", [&] { rome.changeCivicHappiness(2); }},
		{"happiness from wonders", [&] { rome.changeBuildingHappiness(2); }},
		{"happiness from wonders on the continent", [&] { city->area()->changeBuildingHappiness((PlayerTypes)0, 2); }},
		{"happiness in the largest cities", [&] { rome.changeLargestCityHappiness(2); }},
		{"happiness from soldiers", [&] { rome.changeHappyPerMilitaryUnit(1); }},
		{"limit for the happiness from soldiers", [&] { rome.changeMilitaryHappinessLimit(1); }},
		{"happiness from specialists", [&] { rome.changeExtraSpecialistHappiness(type<SpecialistTypes>("SPECIALIST_ARTIST"), 2); }},
		{"happiness from culture", [&] { rome.changeCommerceHappiness(COMMERCE_CULTURE, 10); }},
		{"anger about global warming", [&] { rome.setGwPercentAnger(20); }},
		{"anger about the population", [&] { rome.changePopulationUnhappinessModifier(-50); }},
		{"foreign culture", [&] { city->plot()->setCulture((PlayerTypes)1, 0, false, false); }},
		{"a vassal", [&] { GET_TEAM((TeamTypes)1).setVassal((TeamTypes)0, true, false); }},
		{"independence of a vassal", [&] { GET_TEAM((TeamTypes)1).setVassal((TeamTypes)0, false, false); }},
		{"weariness of a war", [&] { GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN); city->updateCommerce(); GET_TEAM((TeamTypes)0).setWarWeariness((TeamTypes)1, 100000); rome.updateWarWearinessPercentAnger(); }},
		{"no anger in the capital", [&] { rome.changeNoCapitalUnhappinessCount(1); }},
	};
	for (const auto& change : changes)
	{
		// Keep the surplus small, because there's a limit for the gold.
		city->changeExtraHappiness(5 - (city->happyLevel() - city->unhappyLevel()));
		city->updateCommerce();
		const int surplus = city->happyLevel() - city->unhappyLevel();
		change.second();
		rome.AI_updateAssignWork(); // as in every update of the game
		if (city->happyLevel() - city->unhappyLevel() == surplus)
			failTest(__FILE__, __LINE__, std::string("no change of happiness: ") + change.first);
		const int gold = city->getCommerceRateTimes100(COMMERCE_GOLD);
		city->updateCommerce();
		if (gold != city->getCommerceRateTimes100(COMMERCE_GOLD))
			failTest(__FILE__, __LINE__, std::string(change.first) + ": " + std::to_string(gold) + " gold instead of " + std::to_string(city->getCommerceRateTimes100(COMMERCE_GOLD)));
	}
}
