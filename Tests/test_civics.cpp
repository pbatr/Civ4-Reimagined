#include "engine/WholeGame.h"

// The help of a civic promises certain effects. Adopting the civic has to change exactly that.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

typedef std::map<std::string, int> Numbers;

static bool hasStateReligion(const CvCity& city)
{
	const ReligionTypes religion = GET_PLAYER(city.getOwner()).getStateReligion();
	return religion != NO_RELIGION && city.isHasReligion(religion);
}

static bool isOneOfTheLargest(const CvCity& city)
{
	return city.findPopulationRank() <= GC.getWorldInfo(GC.getMap().getWorldSize()).getTargetNumCities();
}

static bool hasImprovementNearby(const CvCity& city, int improvement)
{
	for (int i = 0; i < NUM_CITY_PLOTS; i++)
	{
		const CvPlot* plot = city.getCityIndexPlot(i);
		if (plot && plot->getOwner() == city.getOwner() && plot->getImprovementType() == improvement)
			return true;
	}
	return false;
}

// The numbers of a city that civics change
static Numbers measureCity(const CvCity& city)
{
	const CvPlayer& owner = GET_PLAYER(city.getOwner());
	Numbers n;
	n["happiness"] = city.happyLevel() - city.getSpecialistHappiness();
	if (hasStateReligion(city)) // Even without civics, a state religion makes people happy.
		n["happiness"] -= GC.getDefineINT("INITIAL_STATE_RELIGION_HAPPINESS");
	n["free specialists"] = city.totalFreeSpecialists();
	n["great people"] = city.getTotalGreatPeopleRateModifier();
	n["trade routes"] = owner.getTradeRoutes();
	n["bad happiness from religions"] = city.getReligionBadHappiness();
	const UnitTypes warrior = type<UnitTypes>("UNIT_WARRIOR"), galley = type<UnitTypes>("UNIT_GALLEY"), worker = type<UnitTypes>("UNIT_WORKER");
	n["experience on land"] = city.getProductionExperience(warrior);
	n["experience at sea"] = city.getProductionExperience(galley);
	n["production of soldiers"] = city.getProductionModifier(warrior);
	n["production of ships"] = city.getProductionModifier(galley);
	n["production of workers"] = city.getProductionModifier(worker);
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
		n[std::string("modifier of ") + GC.getYieldInfo((YieldTypes)i).getType()] = city.getBaseYieldRateModifier((YieldTypes)i);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
		n[std::string("modifier of ") + GC.getCommerceInfo((CommerceTypes)i).getType()] = city.getTotalCommerceRateModifier((CommerceTypes)i);
	for (int i = 0; i < GC.getNumBuildingClassInfos(); i++)
	{
		const int building = GC.getCivilizationInfo(city.getCivilizationType()).getCivilizationBuildings(i);
		if (building != NO_BUILDING)
			n[std::string("production of ") + GC.getBuildingInfo((BuildingTypes)building).getType()] = city.getProductionModifier((BuildingTypes)building);
	}
	return n;
}

// The part of these numbers that comes from the civic
static Numbers promiseForCity(const CvCity& city, const CvCivicInfo& civic)
{
	Numbers n;
	int& happiness = n["happiness"];
	happiness += civic.getExtraHappiness() + civic.getHappyPerMilitaryUnit() * city.getMilitaryHappinessUnits();
	if (isOneOfTheLargest(city))
		happiness += civic.getLargestCityHappiness();
	if (hasStateReligion(city))
		happiness += civic.getStateReligionHappiness();
	for (int i = 0; i < GC.getNumImprovementInfos(); i++)
		if (hasImprovementNearby(city, i))
			happiness += civic.getRadiusImprovementHappinessChanges(i);
	n["free specialists"] = civic.getFreeSpecialist();
	n["great people"] = civic.getGreatPeopleRateModifier() + (hasStateReligion(city) ? civic.getStateReligionGreatPeopleRateModifier() : 0);
	n["trade routes"] = civic.getTradeRoutes();
	for (int i = 0; i < GC.getNumReligionInfos(); i++)
		if (city.isHasReligion((ReligionTypes)i) && GET_PLAYER(city.getOwner()).getStateReligion() != i)
			n["bad happiness from religions"] += civic.getNonStateReligionHappiness();
	const int faith = hasStateReligion(city), soldiers = civic.getMilitaryProductionModifier() + civic.getMilitaryProductionPerEra() * GET_PLAYER(city.getOwner()).getCurrentEra();
	n["experience on land"] = civic.getFreeExperience() + faith * civic.getStateReligionFreeExperience() + civic.getDomainExperienceModifier(DOMAIN_LAND);
	n["experience at sea"] = civic.getFreeExperience() + faith * civic.getStateReligionFreeExperience() + civic.getDomainExperienceModifier(DOMAIN_SEA);
	n["production of workers"] = faith * civic.getStateReligionUnitProductionModifier() + civic.getDomainProductionModifier(DOMAIN_LAND);
	n["production of soldiers"] = n["production of workers"] + soldiers;
	n["production of ships"] = faith * civic.getStateReligionUnitProductionModifier() + civic.getDomainProductionModifier(DOMAIN_SEA) + soldiers;
	for (int i = 0; i < NUM_YIELD_TYPES; i++)
		n[std::string("modifier of ") + GC.getYieldInfo((YieldTypes)i).getType()] = civic.getYieldModifier(i) + (city.isCapital() ? civic.getCapitalYieldModifier(i) : 0);
	for (int i = 0; i < NUM_COMMERCE_TYPES; i++)
	{
		int& modifier = n[std::string("modifier of ") + GC.getCommerceInfo((CommerceTypes)i).getType()];
		modifier = civic.getCommerceModifier(i);
		if (city.isCapital())
			modifier += civic.getCapitalCommerceModifier(i) + std::min(GC.getDefineINT("MAX_CAPITAL_COMMERCE_MODIFIER_FROM_SURPLUS_HAPPINESS"),
				std::max(0, city.happyLevel() - city.unhappyLevel()) * civic.getCapitalCommerceModifierPerHappinessSurplus(i));
	}
	for (int i = 0; i < GC.getNumBuildingClassInfos(); i++)
	{
		const int building = GC.getCivilizationInfo(city.getCivilizationType()).getCivilizationBuildings(i);
		if (building != NO_BUILDING)
			n[std::string("production of ") + GC.getBuildingInfo((BuildingTypes)building).getType()] =
				civic.getBuildingProductionModifier(i) + faith * civic.getStateReligionBuildingProductionModifier()
				+ (isWorldWonderClass((BuildingClassTypes)i) ? civic.getWonderProductionBonus() : 0);
	}
	return n;
}

// The numbers of a player that civics change
static Numbers measurePlayer(CvPlayerAI& p)
{
	Numbers n;
	int freeUnits, freeMilitary, paid, paidMilitary, cost, militaryCost, extraCost;
	p.calculateUnitCost(freeUnits, freeMilitary, paid, paidMilitary, cost, militaryCost, extraCost);
	n["free units"] = freeUnits - p.getTotalPopulation() * p.getFreeUnitsPopulationPercent() / 100;
	n["free units per 100 citizens"] = p.getFreeUnitsPopulationPercent();
	n["growth of cottages"] = p.getImprovementUpgradeRate();
	n["workers"] = p.getWorkerSpeedModifier();
	n["great generals"] = p.getGreatGeneralRateModifier();
	n["war weariness"] = p.getWarWearinessModifier();
	for (int i = 0; i < GC.getNumHurryInfos(); i++)
		n[GC.getHurryInfo((HurryTypes)i).getType()] = p.getHurryCount((HurryTypes)i);
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
	{
		const std::string name = GC.getSpecialistInfo((SpecialistTypes)i).getType();
		n["unlimited " + name] = p.getSpecialistValidCount((SpecialistTypes)i);
		for (int j = 0; j < NUM_YIELD_TYPES; j++)
			n[name + " " + GC.getYieldInfo((YieldTypes)j).getType()] = p.specialistYield((SpecialistTypes)i, (YieldTypes)j);
		for (int j = 0; j < NUM_COMMERCE_TYPES; j++)
			n[name + " " + GC.getCommerceInfo((CommerceTypes)j).getType()] = p.specialistCommerce((SpecialistTypes)i, (CommerceTypes)j);
	}
	return n;
}

static Numbers promiseForPlayer(const CvCivicInfo& civic)
{
	Numbers n;
	n["free units"] = civic.getBaseFreeUnits();
	n["free units per 100 citizens"] = civic.getFreeUnitsPopulationPercent();
	n["growth of cottages"] = civic.getImprovementUpgradeRateModifier();
	n["workers"] = civic.getWorkerSpeedModifier();
	n["great generals"] = civic.getGreatGeneralRateModifier();
	n["war weariness"] = civic.getWarWearinessModifier();
	for (int i = 0; i < GC.getNumHurryInfos(); i++)
		n[GC.getHurryInfo((HurryTypes)i).getType()] = civic.isHurry(i);
	for (int i = 0; i < GC.getNumSpecialistInfos(); i++)
	{
		const std::string name = GC.getSpecialistInfo((SpecialistTypes)i).getType();
		n["unlimited " + name] = civic.isSpecialistValid(i);
		for (int j = 0; j < NUM_YIELD_TYPES; j++)
			n[name + " " + GC.getYieldInfo((YieldTypes)j).getType()] = civic.getSpecialistYieldChanges(i, j);
		for (int j = 0; j < NUM_COMMERCE_TYPES; j++)
			n[name + " " + GC.getCommerceInfo((CommerceTypes)j).getType()] = civic.getSpecialistExtraCommerce(j) + civic.getSpecialistCommerceChanges(i, j);
	}
	return n;
}

// Yields of the player's improvements
static std::map<const CvPlot*, std::vector<int> > measureLand(int owner)
{
	std::map<const CvPlot*, std::vector<int> > land;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getOwner() == owner && plot->getImprovementType() != NO_IMPROVEMENT)
			for (int j = 0; j < NUM_YIELD_TYPES; j++)
				land[plot].push_back(plot->getYield((YieldTypes)j));
	}
	return land;
}

static const CvCivicInfo& currentCivic(const CvPlayer& p, int option) { return GC.getCivicInfo(p.getCivics((CivicOptionTypes)option)); }

// Everything that doesn't come from civics
static std::map<std::string, Numbers> measureTheRest(CvPlayerAI& p)
{
	std::map<std::string, Numbers> result;
	result[""] = measurePlayer(p);
	int loop;
	for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
		result[" in city " + std::to_string(city->getID())] = measureCity(*city);
	for (int option = 0; option < GC.getNumCivicOptionInfos(); option++)
	{
		for (const auto& entry : promiseForPlayer(currentCivic(p, option)))
			result[""].at(entry.first) -= entry.second;
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
			for (const auto& entry : promiseForCity(*city, currentCivic(p, option)))
				result[" in city " + std::to_string(city->getID())].at(entry.first) -= entry.second;
	}
	return result;
}

static void checkCivics(const char* era, int turns, int seed)
{
	startGame(era, seed + (getenv("SEED") ? atoi(getenv("SEED")) : 0));
	playTurns(turns);
	std::map<std::string, std::string> wrong;
	int compared = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& p = player(i);
		if (!p.getCapitalCity())
			continue;
		if (p.isAnarchy())
			p.changeAnarchyTurns(-p.getAnarchyTurns());
		p.setLastStateReligion((ReligionTypes)0);
		int loop, count = 0;
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop), count++)
		{
			city->setHasReligion((ReligionTypes)0, count % 3 != 2, false, false);
			city->setHasReligion((ReligionTypes)1, count % 2 == 0, false, false);
			CvPlot* plot = city->getCityIndexPlot(1 + count % 8);
			if (plot && !plot->isWater() && !plot->isCity() && plot->getOwner() == i)
				plot->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FORT"));
		}
		for (int c = 0; c < GC.getNumCivicInfos(); c++)
		{
			const CvCivicInfo& civic = GC.getCivicInfo((CivicTypes)c);
			const CivicOptionTypes option = (CivicOptionTypes)civic.getCivicOptionType();
			const CivicTypes old = p.getCivics(option);
			if (old == c || p.getLegacyCivic() == old || p.getLegacyCivic() == c) // Carthage keeps some effects of its first government.
				continue;
			const IdeologyTypes ideology = p.getIdeology();
			const auto before = measureTheRest(p);
			const auto landBefore = measureLand(i);
			p.setCivics(option, (CivicTypes)c);
			if (p.getIdeology() == ideology) // Ideologies have effects of their own.
			{
				compared++;
				const std::string change = std::string(GC.getCivicInfo(old).getType()) + " -> " + civic.getType() + " ";
				const auto after = measureTheRest(p);
				for (const auto& part : before)
					for (const auto& number : part.second)
						if (after.at(part.first).at(number.first) != number.second)
							wrong[change + number.first] = part.first + ": rest was " + std::to_string(number.second) + ", is " + std::to_string(after.at(part.first).at(number.first))
								+ " (" + GC.getCivilizationInfo(p.getCivilizationType()).getType() + ")";
				const auto landAfter = measureLand(i);
				for (const auto& plot : landBefore)
					for (int j = 0; j < NUM_YIELD_TYPES; j++)
					{
						const int improvement = plot.first->getImprovementType();
						const int promised = civic.getImprovementYieldChanges(improvement, j) - GC.getCivicInfo(old).getImprovementYieldChanges(improvement, j);
						const int got = landAfter.at(plot.first)[j] - plot.second[j];
						if (p.getExtraYieldThreshold((YieldTypes)j) > 0 && got != 0 && promised != 0)
							continue; // Financial leaders get even more from plots with a lot of commerce.
						if (got != promised)
							wrong[change + GC.getImprovementInfo((ImprovementTypes)improvement).getType() + " " + GC.getYieldInfo((YieldTypes)j).getType()]
								= ": promised " + std::to_string(promised) + ", got " + std::to_string(got) + " (" + GC.getCivilizationInfo(p.getCivilizationType()).getType() + ")";
					}
			}
			p.setCivics(option, old);
		}
	}
	for (const auto& entry : wrong)
		failTest(__FILE__, __LINE__, entry.first + entry.second);
	CHECK(compared > 50);
}

TEST(civics_keep_their_promises_in_a_medieval_game) { checkCivics("ERA_MEDIEVAL", 5, 3); }
TEST(civics_keep_their_promises_in_a_modern_game) { checkCivics("ERA_MODERN", 3, 6); }
