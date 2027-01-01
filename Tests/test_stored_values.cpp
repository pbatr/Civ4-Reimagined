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
	for (int i = 0; i < MAX_CIV_PLAYERS; i++) // more than four when an empire splits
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

struct PlotValues { int yields[NUM_YIELD_TYPES]; bool irrigated; CvCity* workingCity; int owners[4]; };

static PlotValues valuesOf(const CvPlot& plot)
{
	PlotValues v;
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
		v.yields[i] = plot.getYield((YieldTypes)i);
	v.irrigated = plot.isIrrigated();
	v.workingCity = plot.getWorkingCity();
	for (int i = 0; i < 4; i++)
		v.owners[i] = plot.getRevealedOwner(player(i).getTeam(), false);
	return v;
}

// The same for the plots of the map.
static void recalculatePlots(const std::string& change, std::map<std::string, std::string>* outdated)
{
	static const std::vector<std::pair<const char*, std::function<void(CvPlot&)> > > functions = {
		{"updateWorkingCity", [](CvPlot& p) { p.updateWorkingCity(); }},
		{"updateIrrigated", [](CvPlot& p) { p.updateIrrigated(); }},
		{"updateRevealedOwner", [](CvPlot& p) { for (int i = 0; i < 4; i++) p.updateRevealedOwner(player(i).getTeam()); }},
		{"updateYield", [](CvPlot& p) { p.updateYield(); }},
	};
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		for (const auto& function : functions)
		{
			CvPlot& plot = *GC.getMap().plotByIndex(i);
			const PlotValues before = valuesOf(plot);
			function.second(plot);
			if (!outdated)
				continue;
			const PlotValues after = valuesOf(plot);
			const auto compare = [&](const std::string& what, int old, int now)
			{
				std::string& example = (*outdated)[change + " | " + function.first + " | " + what];
				if (old != now && example.empty())
					example = std::to_string(old) + " instead of " + std::to_string(now) + " at " + std::to_string(plot.getX()) + "/" + std::to_string(plot.getY());
				if (example.empty())
					outdated->erase(change + " | " + function.first + " | " + what);
			};
			for (int j = 0; j < NUM_YIELD_TYPES; j++)
				if (after.workingCity) // Other plots aren't used by anybody, and are updated when a city can use them.
					compare(std::string("plot ") + GC.getYieldInfo((YieldTypes)j).getType(), before.yields[j], after.yields[j]);
			compare("irrigation", before.irrigated, after.irrigated);
			compare("working city", before.workingCity ? before.workingCity->getID() : -1, after.workingCity ? after.workingCity->getID() : -1);
			for (int j = 0; j < 4; j++)
				compare("revealed owner", before.owners[j], after.owners[j]);
		}
}

static std::string changeSomething(bool events = true)
{
	const std::vector<CvCity*> cities = allCities();
	CvCity* city = cities[upTo((int)cities.size())];
	CvPlayerAI& p = player(cities[upTo((int)cities.size())]->getOwner());
	switch (upTo(47))
	{
	case 46:
	{
		const VoteSourceTypes source = type<VoteSourceTypes>("DIPLOVOTE_POPE");
		if (p.getStateReligion() == NO_RELIGION)
			return "nothing";
		GC.getGame().setVoteSourceReligion(source, p.getStateReligion(), false);
		for (int i = 0; i < GC.getNumVoteInfos(); i++)
			if (GC.getVoteInfo((VoteTypes)i).isVoteSourceType(source) && GC.getVoteInfo((VoteTypes)i).isSecretaryGeneral())
			{
				VoteTriggeredData election = VoteTriggeredData();
				election.eVoteSource = source;
				election.kVoteOption.eVote = (VoteTypes)i;
				GC.getGame().setVoteOutcome(election, (PlayerVoteTypes)p.getTeam());
			}
		return "new Pope";
	}
	case 36: case 37: case 38:
	{
		if (!p.canSplitEmpire())
			return "nothing";
		int loop;
		for (CvArea* area = GC.getMap().firstArea(&loop); area; area = GC.getMap().nextArea(&loop))
			if (p.canSplitArea(area->getID()))
			{
				const std::string name = GC.getCivilizationInfo(p.getCivilizationType()).getType();
				CHECK(p.splitEmpire(area->getID()));
				return "split of " + name;
			}
		return "nothing";
	}
	case 39:
	{
		const ProjectTypes project = (ProjectTypes)upTo(GC.getNumProjectInfos());
		if (GC.getGame().isProjectMaxedOut(project) || GET_TEAM(p.getTeam()).isProjectMaxedOut(project))
			return "nothing";
		GET_TEAM(p.getTeam()).changeProjectCount(project, 1);
		return std::string("project ") + GC.getProjectInfo(project).getType();
	}
	case 40: case 41:
	{
		// The garrison leaves, or a new one arrives.
		CvPlayer& owner = GET_PLAYER(city->getOwner());
		if (city->plot()->getNumUnits() == 0)
		{
			owner.initUnit((UnitTypes)GC.getCivilizationInfo(owner.getCivilizationType()).getCivilizationUnits(type<UnitClassTypes>("UNITCLASS_ARCHER")), city->getX(), city->getY());
			return "new garrison";
		}
		std::vector<CvUnit*> units;
		for (int i = 0; i < city->plot()->getNumUnits(); i++)
			units.push_back(city->plot()->getUnitByIndex(i));
		for (CvUnit* unit : units)
			if (!unit->isCargo())
				unit->kill(false);
		return "lost garrison";
	}
	case 42:
		city->changeOccupationTimer(city->getOccupationTimer() ? -city->getOccupationTimer() : 3);
		return "occupation";
	case 43:
		switch (upTo(5))
		{
		case 0: city->changeHurryAngerTimer(10); return "anger about slavery";
		case 1: city->changeConscriptAngerTimer(10); return "anger about the draft";
		case 2: city->changeDefyResolutionAngerTimer(10); return "anger about a resolution";
		case 3: city->changeHappinessTimer(10); return "celebration";
		default: city->changeEspionageHappinessCounter(5); city->changeEspionageHealthCounter(5); return "spies";
		}
	case 44:
	{
		const TeamTypes other = GET_PLAYER(city->getOwner()).getTeam();
		if (other == p.getTeam() || upTo(4) || GET_TEAM(other).isAVassal() || GET_TEAM(p.getTeam()).isAVassal() || GET_TEAM(p.getTeam()).isAtWar(other))
			return "nothing";
		GET_TEAM(p.getTeam()).addTeam(other);
		return "alliance";
	}
	case 45:
		p.setCombatExperience(p.greatPeopleThreshold(true));
		return "great general";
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
		if (building == NO_BUILDING || GC.getBuildingInfo(building).isCapital() || GET_PLAYER(city->getOwner()).isAnarchy())
			return "nothing";
		if (!city->getNumRealBuilding(building) && GC.getGame().isBuildingClassMaxedOut((BuildingClassTypes)GC.getBuildingInfo(building).getBuildingClassType()))
			return "nothing"; // The wonder exists already.
		city->setNumRealBuilding(building, city->getNumRealBuilding(building) ? 0 : 1);
		city->AI_assignWorkingPlots(); // Specialists may have lost their slots.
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
		if (GET_TEAM(p.getTeam()).isHasTech(tech) || GC.getTechInfo(tech).isRepeat()) // alliances don't share the number of future techs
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
	case 20:
	{
		const CorporationTypes corporation = (CorporationTypes)upTo(GC.getNumCorporationInfos());
		city->setHasCorporation(corporation, !city->isHasCorporation(corporation), false, false);
		return "corporation";
	}
	case 21:
	{
		CvTeam& team = GET_TEAM(p.getTeam());
		const TeamTypes other = GET_PLAYER(city->getOwner()).getTeam();
		if (other == team.getID() || team.isAVassal() || GET_TEAM(other).isAVassal())
			return "nothing";
		if (team.isAtWar(other))
			team.makePeace(other);
		else
			team.declareWar(other, false, NO_WARPLAN);
		return "war or peace";
	}
	case 22:
	{
		CvTeam& team = GET_TEAM(p.getTeam());
		const TeamTypes master = GET_PLAYER(city->getOwner()).getTeam();
		if (master == team.getID() || GET_TEAM(master).isAVassal() || team.getVassalCount() || team.isAtWar(master) || (team.isAVassal() && !team.isVassal(master)))
			return "nothing";
		team.setVassal(master, !team.isVassal(master), false);
		return "vassal";
	}
	case 23:
	{
		CvTeam& team = GET_TEAM(p.getTeam());
		const TeamTypes other = GET_PLAYER(city->getOwner()).getTeam();
		if (other == team.getID())
			return "nothing";
		const bool open = !team.isOpenBorders(other);
		team.setOpenBorders(other, open);
		GET_TEAM(other).setOpenBorders(team.getID(), open);
		return "open borders";
	}
	case 24:
	{
		CvPlot* plot = city->getCityIndexPlot(1 + upTo(NUM_CITY_PLOTS - 1));
		if (!plot || plot->isWater())
			return "nothing";
		plot->setRouteType(plot->getRouteType() == NO_ROUTE ? type<RouteTypes>("ROUTE_RAILROAD") : NO_ROUTE, true);
		return "railroad";
	}
	case 25:
	{
		CvPlot* plot = city->getCityIndexPlot(1 + upTo(NUM_CITY_PLOTS - 1));
		if (!plot || plot->isCity() || plot->isWater())
			return "nothing";
		plot->setBonusType(plot->getBonusType() == NO_BONUS ? (BonusTypes)upTo(GC.getNumBonusInfos()) : NO_BONUS);
		return "resource on the map";
	}
	case 26:
		if (GET_PLAYER(city->getOwner()).getNumCities() < 3)
			return "nothing";
		city->kill(true);
		return "razed city";
	case 27: case 28: case 29:
	{
		// Turns the production of a city into gold, research or culture.
		const ProcessTypes process = (ProcessTypes)upTo(GC.getNumProcessInfos());
		city->clearOrderQueue();
		if (upTo(4))
			city->pushOrder(ORDER_MAINTAIN, process, -1, false, false, false, true);
		return std::string("process ") + GC.getProcessInfo(process).getType();
	}
	case 30: case 31: case 32: case 33: case 34:
		if (!events)
			return "nothing";
		// Few events are possible at a time.
		for (int i = 0; i < 100; i++)
		{
			const EventTriggerTypes trigger = (EventTriggerTypes)upTo(GC.getNumEventTriggerInfos());
			const EventTriggeredData* data = GC.getEventTriggerInfo(trigger).getNumEvents() > 0 ? p.initTriggeredData(trigger) : NULL;
			if (!data)
				continue;
			const int id = data->getID();
			const EventTypes event = (EventTypes)GC.getEventTriggerInfo(trigger).getEvent(upTo(GC.getEventTriggerInfo(trigger).getNumEvents()));
			const bool possible = p.canDoEvent(event, *data);
			if (possible)
				p.applyEvent(event, id);
			p.deleteEventTriggered(id);
			if (possible)
				return std::string("event ") + GC.getEventInfo(event).getType();
		}
		return "nothing";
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

// Without units, cities and borders nobody should see anything.
static void checkSight(const std::string& when)
{
	CvMap& map = GC.getMap();
	map.updateSight(false);
	for (int i = 0; i < map.numPlots(); i++)
		for (int team = 0; team < MAX_TEAMS; team++)
			if (GET_TEAM((TeamTypes)team).isAlive() && map.plotByIndex(i)->getVisibilityCount((TeamTypes)team) != 0)
			{
				failTest(__FILE__, __LINE__, when + ", team " + std::to_string(team) + " still sees a plot: " + std::to_string(map.plotByIndex(i)->getVisibilityCount((TeamTypes)team)));
				i = map.numPlots() - 1;
				break;
			}
	map.updateSight(true);
}

static const int CHANGES = getenv("CHANGES") ? atoi(getenv("CHANGES")) : 50;
static int seedOffset() { return getenv("SEED") ? atoi(getenv("SEED")) : 0; }

// Every civilization gets two cities on a small island, so that they can become independent.
static void foundColonies()
{
	CvMap& map = GC.getMap();
	int loop, next = 0;
	for (CvArea* area = map.firstArea(&loop); area && next < 4; area = map.nextArea(&loop))
	{
		if (area->isWater() || area->getNumCities() > 0)
			continue;
		const int before = player(next).getNumCities();
		for (int i = 0; i < map.numPlots() && player(next).getNumCities() < before + 2; i++)
		{
			CvPlot* plot = map.plotByIndex(i);
			if (plot->getArea() == area->getID() && player(next).canFound(plot->getX(), plot->getY()))
				player(next).found(plot->getX(), plot->getY());
		}
		if (player(next).getNumCities() > before)
			next++;
	}
	CHECK(next > 0);
}

static void checkStoredValues(const char* era, int turns, int seed, int changes, MapKind map = ONE_CONTINENT)
{
	seed += seedOffset();
	startGame(era, seed, map);
	playTurns(turns);
	if (map == ISLANDS)
		foundColonies();
	dice.init(seed);
	checkSight("after the turns");
	std::map<std::string, std::string> outdated;
	recalculatePlots("the game before", &outdated);
	recalculate("", NULL);
	recalculate("", NULL);
	for (int i = 0; i < changes; i++)
	{
		if (i % 5 == 4)
			showExplanations();
		const std::string change = changeSomething();
		if (getenv("SHOW_TURNS"))
		{
			printf("%s\n", change.c_str());
			checkTotals(change);
			checkSight(change);
		}
		const size_t known = outdated.size();
		recalculatePlots(change, &outdated);
		recalculate(change, &outdated);
		if (outdated.size() > known)
			recalculate(change, NULL);
	}
	checkSight("at the end");
	checkTotals("at the end");
	calculateCityRanks();
	SavedGame saved, again;
	saveGame(saved);
	loadGame(saved);
	calculateCityRanks();
	saveGame(again);
	checkEqual(saved, again, "after loading");
	// The game goes on from this strange situation.
	GC.getGame().setAIAutoPlay(10000); // isn't saved
	for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		GC.getGame().setVictoryValid((VictoryTypes)i, false);
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
		player(i).changeGold(1000); // Some of them would go bankrupt.
	playTurns(5);
	checkSight("some turns later");
	checkTotals("some turns later");
	for (const auto& entry : outdated)
		failTest(__FILE__, __LINE__, entry.first + ": " + entry.second);
}

TEST(stored_values_in_an_ancient_game) { checkStoredValues("ERA_ANCIENT", 60, 3, CHANGES); }
TEST(stored_values_in_a_renaissance_game) { checkStoredValues("ERA_RENAISSANCE", 10, 6, CHANGES); }
TEST(stored_values_in_a_modern_game) { checkStoredValues("ERA_MODERN", 5, 9, CHANGES); }
TEST(stored_values_with_colonies) { checkStoredValues("ERA_RENAISSANCE", 5, 4, CHANGES, ISLANDS); }

// Sums that the buildings, specialists, religions and resources of a city add up to
struct Sums : CvCity
{
	static std::map<std::string, int> of(const CvCity* city)
	{
		std::map<std::string, int> sums;
#define SUM(member) sums[#member] = city->*&Sums::member
		SUM(m_iBaseGreatPeopleRate); SUM(m_iGreatPeopleRateModifier); SUM(m_iGreatPeopleRatePerWorldWonder); SUM(m_iNumGreatPeople); SUM(m_iSpecialistPopulation);
		SUM(m_iNumWorldWonders); SUM(m_iNumTeamWonders); SUM(m_iNumNationalWonders); SUM(m_iNumBuildings); SUM(m_iGovernmentCenterCount);
		SUM(m_iMaintenanceModifier); SUM(m_iWarWearinessModifier); SUM(m_iHurryAngerModifier); SUM(m_iHealRate); SUM(m_iEspionageDefenseModifier);
		SUM(m_iBuildingGoodHealth); SUM(m_iBuildingBadHealth); SUM(m_iPowerGoodHealth); SUM(m_iPowerBadHealth); SUM(m_iExtraBuildingGoodHealth); SUM(m_iExtraBuildingBadHealth);
		SUM(m_iBuildingGoodHappiness); SUM(m_iBuildingBadHappiness); SUM(m_iExtraBuildingGoodHappiness); SUM(m_iExtraBuildingBadHappiness);
		SUM(m_iReligionGoodHappiness); SUM(m_iReligionBadHappiness); SUM(m_iNoUnhappinessCount); SUM(m_iUnhealthyPopulationModifier); SUM(m_iBuildingOnlyHealthyCount);
		SUM(m_iMaxFoodKeptPercent); SUM(m_iMilitaryProductionModifier); SUM(m_iBuildingProductionModifier); SUM(m_iNuclearProductionModifier); SUM(m_iSpaceProductionModifier);
		SUM(m_iExtraTradeRoutes); SUM(m_iTradeRouteModifier); SUM(m_iForeignTradeRouteModifier); SUM(m_iOverseaTradeRouteModifier);
		SUM(m_iBuildingDefense); SUM(m_iBuildingBombardDefense); SUM(m_iFreeExperience); SUM(m_iSpecialistFreeExperience); SUM(m_iMaxAirlift); SUM(m_iAirModifier); SUM(m_iAirUnitCapacity);
		SUM(m_iNukeModifier); SUM(m_iFreeSpecialist); SUM(m_iPowerCount); SUM(m_iDirtyPowerCount); SUM(m_iVoteSourceStateReligionUnitProductionModifier);
#undef SUM
#define SUM(member, count) for (int i = 0; i < count; i++) sums[std::string(#member) + " " + std::to_string(i)] = (city->*&Sums::member)[i]
		SUM(m_aiSeaPlotYield, NUM_YIELD_TYPES); SUM(m_aiRiverPlotYield, NUM_YIELD_TYPES); SUM(m_aiYieldRateModifier, NUM_YIELD_TYPES); SUM(m_aiPowerYieldRateModifier, NUM_YIELD_TYPES);
		SUM(m_aiBonusYieldRateModifier, NUM_YIELD_TYPES); SUM(m_aiTechYieldRateModifier, NUM_YIELD_TYPES); SUM(m_aiCorporationYield, NUM_YIELD_TYPES); SUM(m_aiExtraSpecialistYield, NUM_YIELD_TYPES);
		SUM(m_aiFarmAdjacencyBonus, NUM_YIELD_TYPES); SUM(m_aiTechCommerceRateModifier, NUM_COMMERCE_TYPES); SUM(m_aiBuildingCommerce, NUM_COMMERCE_TYPES);
		SUM(m_aiSpecialistCommerce, NUM_COMMERCE_TYPES); SUM(m_aiReligionCommerce, NUM_COMMERCE_TYPES); SUM(m_aiCorporationCommerce, NUM_COMMERCE_TYPES);
		SUM(m_aiCommerceRateModifier, NUM_COMMERCE_TYPES); SUM(m_aiCommerceHappinessPer, NUM_COMMERCE_TYPES); SUM(m_aiDomainFreeExperience, NUM_DOMAIN_TYPES); SUM(m_aiDomainProductionModifier, NUM_DOMAIN_TYPES);
		SUM(m_paiNoBonus, GC.getNumBonusInfos()); SUM(m_paiFreeBonus, GC.getNumBonusInfos()); SUM(m_paiNumCorpProducedBonuses, GC.getNumBonusInfos());
		SUM(m_paiGreatPeopleUnitRate, GC.getNumUnitInfos()); SUM(m_paiMaxSpecialistCount, GC.getNumSpecialistInfos()); SUM(m_paiImprovementFreeSpecialists, GC.getNumImprovementInfos());
		SUM(m_paiReligionInfluence, GC.getNumReligionInfos()); SUM(m_paiStateReligionHappiness, GC.getNumReligionInfos()); SUM(m_paiUnitCombatFreeExperience, GC.getNumUnitCombatInfos());
		SUM(m_paiFreePromotionCount, GC.getNumPromotionInfos()); SUM(m_paiBonusUnitProductionModifier, GC.getNumBonusInfos()); SUM(m_paiBonusBuildingProductionModifier, GC.getNumBonusInfos());
#undef SUM
		return sums;
	}
};

// Everything in a city adds to such sums, and takes its part away again when it goes. If a rule has changed in between, it
// must not take away more or less than it has added.
static void emptyCitiesAndCheck(const std::string& when);

static void checkEmptyCities(const char* era, int turns, int seed)
{
	seed += seedOffset();
	startGame(era, seed);
	playTurns(turns);
	dice.init(seed);
	for (int i = 0; i < CHANGES; i++)
	{
		const std::string change = changeSomething(false);
		if (getenv("SHOW_TURNS"))
			printf("%s\n", change.c_str());
	}
	emptyCitiesAndCheck("");
}

static void emptyCitiesAndCheck(const std::string& when)
{
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
		if (player(i).isAnarchy())
			player(i).changeAnarchyTurns(-player(i).getAnarchyTurns());
	const std::vector<CvCity*> cities = allCities();
	for (CvCity* city : cities)
	{
		for (int i = 0; i < GC.getNumBuildingInfos(); i++)
			city->setNumRealBuilding((BuildingTypes)i, 0);
		for (int i = 0; i < GC.getNumCorporationInfos(); i++)
			city->setHasCorporation((CorporationTypes)i, false, false, false);
		for (int i = 0; i < GC.getNumReligionInfos(); i++)
			city->setHasReligion((ReligionTypes)i, false, false, false);
		for (int i = 0; i < GC.getNumBonusInfos(); i++)
			city->changeFreeBonus((BonusTypes)i, -city->getFreeBonus((BonusTypes)i));
	}
	for (CvCity* city : cities)
		for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
		{
			city->setSpecialistCount((SpecialistTypes)i, 0);
			city->changeFreeSpecialistCount((SpecialistTypes)i, -city->getFreeSpecialistCount((SpecialistTypes)i));
		}
	Values expected; // what a new city has
	expected["m_iAirUnitCapacity"] = GC.getDefineINT("CITY_AIR_UNIT_CAPACITY");
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		expected["m_aiCommerceHappinessPer " + std::to_string(i)] = GC.getCommerceInfo((CommerceTypes)i).getInitialHappiness();
	std::map<std::string, std::string> left;
	for (CvCity* city : cities)
		for (const auto& sum : Sums::of(city))
			if (sum.second != expected[sum.first] && !(city->isHolyCity() && sum.first.find("m_paiReligionInfluence") == 0))
				left[sum.first] = std::to_string(sum.second) + " in a city of " + GC.getCivilizationInfo(city->getCivilizationType()).getType();
	for (const auto& entry : left)
		failTest(__FILE__, __LINE__, when + entry.first + ": " + entry.second);
}

TEST(nothing_is_left_in_empty_cities_of_an_ancient_game) { checkEmptyCities("ERA_ANCIENT", 60, 12); }
TEST(nothing_is_left_in_empty_cities_of_a_medieval_game) { checkEmptyCities("ERA_MEDIEVAL", 10, 15); }
TEST(nothing_is_left_in_empty_cities_of_a_modern_game) { checkEmptyCities("ERA_MODERN", 5, 18); }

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

TEST(nothing_is_left_in_empty_cities_after_all_rules_have_changed)
{
	for (int c = 0; c < GC.getNumCivilizationInfos(); c++)
	{
		if (!GC.getCivilizationInfo((CivilizationTypes)c).isPlayable())
			continue;
		CvCity* city = startWithTwoCities(GC.getCivilizationInfo((CivilizationTypes)c).getType());
		CvPlayerAI& owner = player(0);
		for (int i = 0; i < 3; i++)
			city->setHasReligion((ReligionTypes)i, true, false, false);
		owner.setCivics(type<CivicOptionTypes>("CIVICOPTION_RELIGION"), type<CivicTypes>("CIVIC_ORGANIZED_RELIGION"));
		owner.setLastStateReligion((ReligionTypes)0);
		for (int i = 0; i < GC.getNumBonusInfos(); i++)
			city->changeFreeBonus((BonusTypes)i, 2);
		for (int i = 0; i < GC.getNumBuildingClassInfos(); i++)
		{
			const BuildingTypes building = (BuildingTypes)GC.getCivilizationInfo(owner.getCivilizationType()).getCivilizationBuildings(i);
			if (building != NO_BUILDING && !GC.getBuildingInfo(building).isCapital())
				city->setNumRealBuilding(building, 1);
		}
		for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
			city->changeFreeSpecialistCount((SpecialistTypes)i, 1);
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			if (!GC.getTechInfo((TechTypes)i).isRepeat())
				GET_TEAM(owner.getTeam()).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
		owner.setCurrentEra((EraTypes)(GC.getNumEraInfos() - 1));
		for (int i = 0; i < GC.getNumCivicInfos(); i++) // The last ones stay.
			owner.setCivics((CivicOptionTypes)GC.getCivicInfo((CivicTypes)i).getCivicOptionType(), (CivicTypes)i);
		owner.setLastStateReligion((ReligionTypes)1);
		emptyCitiesAndCheck(std::string(GC.getCivilizationInfo((CivilizationTypes)c).getType()) + " ");
	}
}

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

// They are irrigated without fresh water.
TEST(farms_of_the_maya_stay_irrigated_when_another_farm_is_removed)
{
	startWithTwoCities("CIVILIZATION_MAYA");
	player(0).setAlwaysFreshWater(true);
	GET_TEAM(player(0).getTeam()).setHasTech(type<TechTypes>("TECH_CIVIL_SERVICE"), true, (PlayerTypes)0, false, false);
	const ImprovementTypes farm = type<ImprovementTypes>("IMPROVEMENT_FARM");
	CvPlot* plots[3];
	for (int i = 0; i < 3; i++)
	{
		plots[i] = GC.getMap().plot(9 + i, 6);
		plots[i]->setImprovementType(farm);
		CHECK(!plots[i]->isFreshWater());
		CHECK(plots[i]->isIrrigated());
	}
	plots[1]->setImprovementType(NO_IMPROVEMENT);
	CHECK(plots[0]->isIrrigated());
	CHECK(!plots[1]->isIrrigated());
	CHECK(plots[2]->isIrrigated());
}

// Specialists give more commerce in the largest cities.
TEST(city_states_help_a_city_as_soon_as_it_is_one_of_the_largest)
{
	startWithTwoCities("CIVILIZATION_CHINA");
	for (int y : {10, 15, 20})
		for (int x : {5, 10})
			player(0).found(x, y);
	player(0).setCivics(type<CivicOptionTypes>("CIVICOPTION_GOVERNMENT"), type<CivicTypes>("CIVIC_CITY_STATES"));
	const int large = GC.getWorldInfo(GC.getMap().getWorldSize()).getTargetNumCities();
	std::vector<CvCity*> cities = allCities();
	cities.resize(player(0).getNumCities());
	CHECK((int)cities.size() > large);
	for (CvCity* city : cities)
	{
		city->setPopulation(2);
		city->changeFreeSpecialistCount(type<SpecialistTypes>("SPECIALIST_SCIENTIST"), 1);
	}
	for (CvCity* grows : {cities.back(), cities[large - 1], cities[0]})
	{
		grows->setPopulation(grows->getPopulation() + 1);
		int helped = 0;
		for (CvCity* city : cities)
			helped += city->getExtraSpecialistYield(YIELD_COMMERCE) > 0;
		CHECK_EQUAL(large, helped);
		CHECK(grows->getExtraSpecialistYield(YIELD_COMMERCE) > 0);
	}
}

TEST(cities_that_build_wealth_use_a_new_factory_immediately)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_CHINA");
	city->setBaseYieldRate(YIELD_PRODUCTION, 40);
	city->clearOrderQueue();
	city->pushOrder(ORDER_MAINTAIN, type<ProcessTypes>("PROCESS_WEALTH"), -1, false, false, false, true);
	const int gold = city->getCommerceRateTimes100(COMMERCE_GOLD), production = city->getYieldRate(YIELD_PRODUCTION);
	CHECK(city->isProductionProcess());
	build(city, "BUILDING_FACTORY");
	CHECK(city->getYieldRate(YIELD_PRODUCTION) > production);
	CHECK(city->getCommerceRateTimes100(COMMERCE_GOLD) > gold);
}

TEST(cities_that_build_wealth_use_robotics_in_their_factory_immediately)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_CHINA");
	city->setBaseYieldRate(YIELD_PRODUCTION, 40);
	build(city, "BUILDING_FACTORY");
	city->clearOrderQueue();
	city->pushOrder(ORDER_MAINTAIN, type<ProcessTypes>("PROCESS_WEALTH"), -1, false, false, false, true);
	const TechTypes robotics = type<TechTypes>("TECH_ROBOTICS");
	CHECK(!GET_TEAM(city->getTeam()).isHasTech(robotics) && city->isProductionProcess());
	const int gold = city->getCommerceRateTimes100(COMMERCE_GOLD), production = city->getYieldRate(YIELD_PRODUCTION);
	GET_TEAM(city->getTeam()).setHasTech(robotics, true, city->getOwner(), false, false);
	CHECK(city->getYieldRate(YIELD_PRODUCTION) > production);
	const int now = city->getCommerceRateTimes100(COMMERCE_GOLD);
	CHECK(now > gold);
	city->updateCommerce();
	CHECK_EQUAL(city->getCommerceRateTimes100(COMMERCE_GOLD), now);
}

// Resources are worth less in a large empire, and corporations then earn less.
TEST(corporations_earn_less_when_the_empire_grows)
{
	CvCity* city = startWithTwoCities("CIVILIZATION_CHINA");
	int loop;
	CvCity* other = player(0).firstCity(&loop);
	if (other == city)
		other = player(0).nextCity(&loop);
	CorporationTypes corporation = NO_CORPORATION;
	for (int i = 0; i < GC.getNumCorporationInfos() && corporation == NO_CORPORATION; i++)
		if (GC.getCorporationInfo((CorporationTypes)i).getCommerceProduced(COMMERCE_GOLD) > 0)
			corporation = (CorporationTypes)i;
	CHECK(corporation != NO_CORPORATION);
	const BonusTypes bonus = (BonusTypes)GC.getCorporationInfo(corporation).getPrereqBonus(0);
	const CivicTypes civic = type<CivicTypes>("CIVIC_FREE_MARKET"); // the first civics forbid corporations
	player(0).setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
	CHECK(player(0).isActiveCorporation(corporation));
	player(0).changeTechValue(200);
	player(0).updateBonusRatio(true);
	city->changeFreeBonus(bonus, 5);
	city->setHasCorporation(corporation, true, false, false);
	const int before = city->getCorporationCommerce(COMMERCE_GOLD);
	CHECK(before > 0);
	other->setPopulation(20);
	const int after = city->getCorporationCommerce(COMMERCE_GOLD);
	CHECK(after < before);
	city->updateCorporation();
	CHECK_EQUAL(city->getCorporationCommerce(COMMERCE_GOLD), after);
}
