#include "engine/WholeGame.h"

// The AI must never think less of a building or a civic because one of its effects gets better, whether the civic is already in use or not.

template <class T> struct Effect
{
	const char* name;
	int T::*number;
	int* T::*list; // one number for each yield or commerce
	int better;
};

#define NUMBER(name, better) {#name, static_cast<int Info::*>(&Access::name), NULL, better}
#define LIST(name, better) {#name, NULL, static_cast<int* Info::*>(&Access::name), better}

struct BuildingAccess : CvBuildingInfo
{
	typedef CvBuildingInfo Info;
	typedef BuildingAccess Access;
	static std::vector<Effect<Info>> effects()
	{
		return {
			NUMBER(m_iHappiness, 2), NUMBER(m_iAreaHappiness, 2), NUMBER(m_iGlobalHappiness, 2), NUMBER(m_iStateReligionHappiness, 2),
			NUMBER(m_iHealth, 2), NUMBER(m_iAreaHealth, 2), NUMBER(m_iGlobalHealth, 2), NUMBER(m_iUnhealthyPopulationModifier, -50),
			NUMBER(m_iGreatPeopleRateModifier, 50), NUMBER(m_iGlobalGreatPeopleRateModifier, 50), NUMBER(m_iGreatPeopleRateChange, 3),
			NUMBER(m_iGreatGeneralRateModifier, 50), NUMBER(m_iDomesticGreatGeneralRateModifier, 50), NUMBER(m_iAnarchyModifier, -50), NUMBER(m_iGoldenAgeModifier, 50),
			NUMBER(m_iGlobalHurryModifier, -25), NUMBER(m_iHurryAngerModifier, -50), NUMBER(m_iFreeExperience, 4), NUMBER(m_iGlobalFreeExperience, 4), NUMBER(m_iStateReligionFreeExperience, 4),
			NUMBER(m_iFoodKept, 50), NUMBER(m_iAirlift, 1), NUMBER(m_iAirUnitCapacity, 4), NUMBER(m_iFreeSpecialist, 1), NUMBER(m_iAreaFreeSpecialist, 1), NUMBER(m_iGlobalFreeSpecialist, 1),
			NUMBER(m_iWorkerSpeedModifier, 50), NUMBER(m_iMilitaryProductionModifier, 50), NUMBER(m_iBuildingProductionModifier, 50), NUMBER(m_iSpaceProductionModifier, 50), NUMBER(m_iGlobalSpaceProductionModifier, 50),
			NUMBER(m_iTradeRoutes, 1), NUMBER(m_iCoastalTradeRoutes, 1), NUMBER(m_iGlobalTradeRoutes, 1), NUMBER(m_iTradeRouteModifier, 50), NUMBER(m_iForeignTradeRouteModifier, 50), NUMBER(m_iOverseaTradeRouteModifier, 50),
			NUMBER(m_iMaintenanceModifier, -50), NUMBER(m_iAreaDistanceMaintenanceModifier, -50), NUMBER(m_iAreaCorporationMaintenanceModifier, -50),
			NUMBER(m_iWarWearinessModifier, -50), NUMBER(m_iGlobalWarWearinessModifier, -50), NUMBER(m_iEnemyWarWearinessModifier, 50),
			NUMBER(m_iHealRateChange, 20), NUMBER(m_iGlobalPopulationChange, 1), NUMBER(m_iFreeTechs, 1), NUMBER(m_iDefenseModifier, 50), NUMBER(m_iAllCityDefenseModifier, 50), NUMBER(m_iEspionageDefenseModifier, 50),
			NUMBER(m_iLootingModifier, 50), NUMBER(m_iReligionSpreadBoost, 50), NUMBER(m_iFarmAdjacencyBonus, 1),
			LIST(m_piYieldChange, 2), LIST(m_piYieldModifier, 50), LIST(m_piAreaYieldModifier, 50), LIST(m_piGlobalYieldModifier, 50), LIST(m_piPowerYieldModifier, 50), LIST(m_piAreaTradeYieldModifier, 50),
			LIST(m_piSeaPlotYieldChange, 1), LIST(m_piRiverPlotYieldChange, 1), LIST(m_piGlobalSeaPlotYieldChange, 1), LIST(m_piGlobalLakePlotYieldChange, 1),
			LIST(m_piCommerceChange, 3), LIST(m_piObsoleteSafeCommerceChange, 3), LIST(m_piCommerceModifier, 50), LIST(m_piGlobalCommerceModifier, 50), LIST(m_piSpecialistExtraCommerce, 1),
			LIST(m_piStateReligionCommerce, 2), LIST(m_piCommerceHappiness, 20), LIST(m_piCommercePerCultureLevel, 1), LIST(m_piCommercePerWorldWonder, 1), LIST(m_piCommerceFromCoast, 1)};
	}
};

struct CivicAccess : CvCivicInfo
{
	typedef CvCivicInfo Info;
	typedef CivicAccess Access;
	static std::vector<Effect<Info>> effects()
	{
		return {
			NUMBER(m_iExtraHealth, 2), NUMBER(m_iPollutionModifier, -50), NUMBER(m_iUnhealthyPopulationModifier, -50), NUMBER(m_iExtraHappiness, 2), NUMBER(m_iLargestCityHappiness, 2), NUMBER(m_iHappyPerMilitaryUnit, 1),
			NUMBER(m_iStateReligionHappiness, 2), NUMBER(m_iNonStateReligionHappiness, 1), NUMBER(m_iWarWearinessModifier, -50), NUMBER(m_iAnarchyLength, -1),
			NUMBER(m_iGreatPeopleRateModifier, 50), NUMBER(m_iStateReligionGreatPeopleRateModifier, 50), NUMBER(m_iGreatGeneralRateModifier, 50), NUMBER(m_iDomesticGreatGeneralRateModifier, 50),
			NUMBER(m_iDistanceMaintenanceModifier, -50), NUMBER(m_iNumCitiesMaintenanceModifier, -50), NUMBER(m_iColonyMaintenanceModifier, -50), NUMBER(m_iCorporationMaintenanceModifier, -50),
			NUMBER(m_iFreeExperience, 4), NUMBER(m_iStateReligionFreeExperience, 4), NUMBER(m_iWorkerSpeedModifier, 50), NUMBER(m_iMilitaryProductionModifier, 50),
			NUMBER(m_iStateReligionUnitProductionModifier, 50), NUMBER(m_iStateReligionBuildingProductionModifier, 50), NUMBER(m_iWonderProductionBonus, 25), NUMBER(m_iProductionPerSurplusHappiness, 50),
			NUMBER(m_iBaseFreeUnits, 10), NUMBER(m_iBaseFreeMilitaryUnits, 10), NUMBER(m_iFreeUnitsPopulationPercent, 20), NUMBER(m_iFreeMilitaryUnitsPopulationPercent, 20), NUMBER(m_iGoldPerMilitaryUnit, -50),
			NUMBER(m_iUnitUpgradeCostModifier, -25), NUMBER(m_iFreeSpecialist, 1), NUMBER(m_iTradeRoutes, 1), NUMBER(m_iDomesticTradeModifier, 50), NUMBER(m_iCapitalTradeModifier, 50), NUMBER(m_iResearchPerCulture, 10),
			LIST(m_piYieldModifier, 50), LIST(m_piExtraYield, 1), LIST(m_piCapitalYieldModifier, 50), LIST(m_piTradeYieldModifier, 50), LIST(m_piCommerceModifier, 50), LIST(m_piCapitalCommerceModifier, 50),
			LIST(m_piSpecialistExtraCommerce, 1), LIST(m_piSpecialistExtraYield, 1), LIST(m_piExtraCommerceHappiness, 20), LIST(m_piStateReligionBuildingCommerce, 1)};
	}
};

// Improves the effects one after the other. Returns how many of them the AI likes at all.
template <class T, class Rate> static int improveEach(const std::vector<Effect<T>>& effects, T& info, const std::string& who, Rate rate)
{
	const int before = rate();
	int liked = 0;
	for (const Effect<T>& effect : effects)
	{
		const int length = effect.list ? (int)NUM_YIELD_TYPES : 1;
		bool better = false;
		for (int i = 0; i < length; i++)
		{
			int after;
			if (effect.number)
			{
				info.*effect.number += effect.better;
				after = rate();
				info.*effect.number -= effect.better;
			}
			else
			{
				int* const old = info.*effect.list;
				int improved[NUM_COMMERCE_TYPES] = {};
				const int known = std::string(effect.name).find("Commerce") != std::string::npos ? (int)NUM_COMMERCE_TYPES : (int)NUM_YIELD_TYPES;
				for (int j = 0; old && j < known; j++)
					improved[j] = old[j];
				improved[i] += effect.better;
				info.*effect.list = improved;
				after = rate();
				info.*effect.list = old;
			}
			better |= after > before;
			if (after < before)
				failTest(__FILE__, __LINE__, who + " with a better " + effect.name + " " + std::to_string(i) + ": " + std::to_string(after) + " instead of " + std::to_string(before));
		}
		liked += better;
	}
	CHECK_EQUAL(before, rate());
	return liked;
}

static void improveEverything(const char* era, int seed, MapKind map, int turns)
{
	startGame(era, seed, map);
	preventBankruptcy();
	playTurns(turns);
	int inUse = 0;
	for (int i = 1; i < MAX_CIV_PLAYERS; i++)
	{
		CvPlayerAI& ai = GET_PLAYER((PlayerTypes)i);
		if (!ai.isAlive() || !ai.getCapitalCity())
			continue;
		CvCityAI* const city = static_cast<CvCityAI*>(ai.getCapitalCity());
		for (const char* name : {"BUILDING_BARRACKS", "BUILDING_MARKET", "BUILDING_THEATRE"})
		{
			const BuildingTypes building = type<BuildingTypes>(name);
			const int liked = improveEach(BuildingAccess::effects(), GC.getBuildingInfo(building), name, [&]() { city->AI_ClearConstructionValueCache(); return city->AI_buildingValue(building); });
			CHECK(liked > 40);
		}
		for (int j = 0; j < GC.getNumCivicInfos(); j++)
		{
			const CivicTypes civic = (CivicTypes)j;
			const bool used = ai.isCivic(civic);
			if (!used && !ai.canDoCivics(civic))
				continue;
			inUse += used;
			const int liked = improveEach(CivicAccess::effects(), GC.getCivicInfo(civic), std::string(GC.getCivicInfo(civic).getType()) + (used ? " (in use)" : ""), [&]() { return ai.AI_civicValue(civic); });
			CHECK(liked > 15);
		}
	}
	CHECK(inUse > 5);
}

TEST(the_ai_likes_better_buildings_and_civics_in_the_medieval_era) { improveEverything("ERA_MEDIEVAL", 3, ONE_CONTINENT, 20); }
TEST(the_ai_likes_better_buildings_and_civics_in_the_industrial_era) { improveEverything("ERA_INDUSTRIAL", 2, ISLANDS, 15); }
