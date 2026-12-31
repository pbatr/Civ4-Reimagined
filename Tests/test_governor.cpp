#include "engine/WholeGame.h"

// The governor who chooses the production in cities of human players
static const int BUILDINGFOCUS_EXPERIENCE = (1 << 9); // as in CvCityAI.cpp

struct GovernorAccess : CvCityAI
{
	static void choose(CvCityAI& city) { (city.*&GovernorAccess::AI_buildGovernorChooseProduction)(); }
	static BuildingTypes best(CvCityAI& city, int focus) { return (city.*&GovernorAccess::AI_bestBuildingThreshold)(focus, 0, 0, false, NO_ADVISOR); }
};

TEST(the_governor_builds_barracks_before_soldiers)
{
	int cities = 0, barracks = 0, soldiers = 0, nothing = 0;
	for (int seed = 1; seed < 8; seed += 2)
	{
		startGame("ERA_CLASSICAL", seed, ONE_CONTINENT);
		playTurns(12);
		for (int i = 0; i < 4; i++)
		{
			int loop;
			CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
			for (CvCityAI* city = (CvCityAI*)player.firstCity(&loop); city; city = (CvCityAI*)player.nextCity(&loop))
			{
				// The city already has everything except the buildings for soldiers.
				std::vector<BuildingTypes> others;
				for (int b = 0; b < GC.getNumBuildingInfos(); b++)
				{
					const CvBuildingInfo& info = GC.getBuildingInfo((BuildingTypes)b);
					if (city->canConstruct((BuildingTypes)b) && info.getFreeExperience() + info.getDomainFreeExperience(DOMAIN_LAND) == 0)
					{
						city->setNumRealBuilding((BuildingTypes)b, 1);
						if (!isLimitedWonderClass((BuildingClassTypes)info.getBuildingClassType()))
							others.push_back((BuildingTypes)b);
					}
				}
				city->AI_ClearConstructionValueCache();
				const BuildingTypes military = GovernorAccess::best(*city, BUILDINGFOCUS_EXPERIENCE);
				if (military == NO_BUILDING || GC.getBuildingInfo(military).getFreeExperience() + GC.getBuildingInfo(military).getDomainFreeExperience(DOMAIN_LAND) <= 0)
					continue;
				// Leave out one more building, which is a little better.
				int bestValue = 0;
				BuildingTypes better = NO_BUILDING;
				for (BuildingTypes other : others)
				{
					city->setNumRealBuilding(other, 0);
					city->AI_ClearConstructionValueCache();
					if (GovernorAccess::best(*city, 0) == other && (better == NO_BUILDING || city->AI_buildingValue(other) < bestValue))
					{
						better = other;
						bestValue = city->AI_buildingValue(other);
					}
					city->setNumRealBuilding(other, 1);
				}
				if (better == NO_BUILDING)
					continue;
				city->setNumRealBuilding(better, 0);
				city->AI_ClearConstructionValueCache();
				// Barbarians at the border: now the governor wants soldiers.
				bool danger = false;
				for (int d = 0; d < NUM_DIRECTION_TYPES && !danger; d++)
				{
					CvPlot* plot = plotDirection(city->getX(), city->getY(), (DirectionTypes)d);
					if (plot && !plot->isWater() && !plot->isPeak() && plot->getNumUnits() == 0)
						danger = GET_PLAYER(BARBARIAN_PLAYER).initUnit(type<UnitTypes>("UNIT_AXEMAN"), plot->getX(), plot->getY(), UNITAI_ATTACK) != NULL;
				}
				city->AI_ClearConstructionValueCache();
				if (!danger || GovernorAccess::best(*city, 0) == military)
					continue;
				cities++;
				for (int j = 0; j < 100; j++)
				{
					GovernorAccess::choose(*city);
					barracks += city->getProductionBuilding() == military;
					nothing += !city->isProduction();
					soldiers += city->isProductionUnit() && GC.getUnitInfo(city->getProductionUnit()).getCombat() > 0;
				}
			}
		}
	}
	if (getenv("VERBOSE"))
		printf("%d cities, barracks %d, soldiers %d, nothing %d\n", cities, barracks, soldiers, nothing);
	CHECK(cities > 3);
	CHECK(barracks > 40); // 3 when the governor took the best building instead
	CHECK_EQUAL(nothing, 0);
}
