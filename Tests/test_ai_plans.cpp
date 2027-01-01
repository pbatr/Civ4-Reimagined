#include "engine/WholeGame.h"
#include "CvCityAI.h"
#include "AI_Defines.h"

// Many plans of the AI are rare: to win by culture, to sell technologies before the last war, or to hold out in the last city.
// Here, the players get any mix of plans. Whatever they plan, they must be able to rate everything and to find something to do.

struct Plans : CvPlayerAI
{
	static void set(CvPlayerAI& ai, int strategies, int victories)
	{
		ai.*&Plans::m_iStrategyHash = strategies;
		ai.*&Plans::m_iVictoryStrategyHash = victories;
	}
	static void decide(CvPlayerAI& ai)
	{
		ai.AI_updateCommerceWeights();
		ai.AI_updateGreatPersonWeights();
		(ai.*&Plans::AI_doMilitary)();
		(ai.*&Plans::AI_doCivics)();
		(ai.*&Plans::AI_doReligion)();
		(ai.*&Plans::AI_doDiplo)();
		ai.AI_doCommerce();
		ai.AI_updateGoldToUpgradeAllUnits();
	}
};

struct CityPlans : CvCityAI
{
	static void hurry(CvCityAI& city)
	{
		(city.*&CityPlans::AI_doDraft)(false);
		(city.*&CityPlans::AI_doHurry)(false);
		(city.*&CityPlans::AI_doEmphasize)();
	}
};

static int randomPlans(CvRandom& dice, int& victories)
{
	int strategies = 1;
	for (int bit = 1; bit <= 18; bit++)
		if (dice.get(5) == 0)
			strategies |= 1 << bit;
	victories = 1;
	for (int victory = 0; victory < 5; victory++) // Each level includes the lower ones.
		for (int level = dice.get(8), i = 0; i < std::min(level, 4); i++)
			victories |= 1 << (1 + 4 * victory + i);
	return strategies;
}

static void checkRange(int value, int limit, const std::string& what, const CvPlayer& player)
{
	if (value < -limit || value > limit)
		failTest(__FILE__, __LINE__, "player " + std::to_string(player.getID()) + " rates " + what + " with " + std::to_string(value));
}

static void rateEverything(CvPlayerAI& ai)
{
	const int limit = 10000000;
	CvCity* capital = ai.getCapitalCity();
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		if (ai.canDoCivics((CivicTypes)i))
			checkRange(ai.AI_civicValue((CivicTypes)i), limit, GC.getCivicInfo((CivicTypes)i).getType(), ai);
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		for (int role = 0; role < NUM_UNITAI_TYPES; role++)
			if (capital && capital->canTrain((UnitTypes)i))
				checkRange(ai.AI_unitValue((UnitTypes)i, (UnitAITypes)role, capital->area()), limit, GC.getUnitInfo((UnitTypes)i).getType(), ai);
	if (!ai.isAnarchy()) // There's no research then, so the AI doesn't choose any.
	{
		ai.AI_bestTech(1);
		ai.AI_bestTech(3);
	}
	int loop;
	for (CvCity* city = ai.firstCity(&loop); city; city = ai.nextCity(&loop))
	{
		CvCityAI& cityAI = static_cast<CvCityAI&>(*city);
		for (int i = 0; i < GC.getNumBuildingInfos(); i++)
			if (city->canConstruct((BuildingTypes)i))
				checkRange(cityAI.AI_buildingValue((BuildingTypes)i), limit, GC.getBuildingInfo((BuildingTypes)i).getType(), ai);
		for (int i = 0; i < GC.getNumProjectInfos(); i++)
			if (city->canCreate((ProjectTypes)i))
				checkRange(cityAI.AI_projectValue((ProjectTypes)i), limit, GC.getProjectInfo((ProjectTypes)i).getType(), ai);
	}
}

static void playWithRandomPlans(const char* era, int seed, MapKind map, int turns, const TestEngine::GameRules& rules = TestEngine::GameRules())
{
	startGame(era, seed, map, rules);
	playTurns(5);
	CvRandom dice;
	dice.init(seed);
	int idle = 0, busy = 0;
	for (int turn = 0; turn < turns; turn++)
	{
		if (turn == 2) // Some plans only matter in wars.
			for (int i = 0; i + 1 < MAX_CIV_TEAMS; i += 2)
				if (GET_TEAM((TeamTypes)i).isAlive() && GET_TEAM((TeamTypes)(i + 1)).isAlive() && GET_TEAM((TeamTypes)i).canDeclareWar((TeamTypes)(i + 1)))
					GET_TEAM((TeamTypes)i).declareWar((TeamTypes)(i + 1), true, WARPLAN_TOTAL);
		for (int i = 0; i < MAX_CIV_PLAYERS; i++)
		{
			CvPlayerAI& ai = GET_PLAYER((PlayerTypes)i);
			if (!ai.isAlive())
				continue;
			int victories;
			const int strategies = randomPlans(dice, victories);
			Plans::set(ai, strategies, victories);
			rateEverything(ai);
			Plans::decide(ai);
			int loop;
			for (CvCity* city = ai.firstCity(&loop); city; city = ai.nextCity(&loop))
			{
				CvCityAI& cityAI = static_cast<CvCityAI&>(*city);
				city->clearOrderQueue();
				cityAI.AI_chooseProduction();
				(city->isProduction() || city->isDisorder() ? busy : idle)++;
				cityAI.AI_updateAssignWork();
				CityPlans::hurry(cityAI);
			}
		}
		playTurns(1);
		checkTotals("random plans");
	}
	if (getenv("SHOW_TURNS"))
		printf("%d cities with and %d without something to do\n", busy, idle);
	CHECK_EQUAL(0, idle);
}

TEST(any_plans_in_an_ancient_game) { playWithRandomPlans("ERA_ANCIENT", 3, ONE_CONTINENT, 25); }
TEST(any_plans_in_a_renaissance_game) { playWithRandomPlans("ERA_RENAISSANCE", 4, ISLANDS, 20); }
TEST(any_plans_in_a_modern_game) { playWithRandomPlans("ERA_MODERN", 5, ONE_CONTINENT, 15); }
TEST(any_plans_in_a_future_game) { playWithRandomPlans("ERA_FUTURE", 6, ISLANDS, 12); }

struct Weights : CvPlayerAI
{
	static std::map<UnitClassTypes, int>& of(CvPlayerAI& ai) { return ai.*&Weights::m_GreatPersonWeights; }
};

// The AI weighs great people by how much they can do. While it compares them, all of them count the same. Before, those that were already
// rated counted up to a hundred times too much for the others.
TEST(great_people_are_weighed_independently)
{
	startGame("ERA_RENAISSANCE", 5, ONE_CONTINENT);
	playTurns(40);
	int compared = 0;
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		CvPlayerAI& ai = GET_PLAYER((PlayerTypes)i);
		if (!ai.isAlive() || ai.getNumCities() == 0 || ai.isGainGreatWorkGoldWithHitBonuses() || ai.getGreatGeneralGoldenAgeLength() > 0)
			continue;
		Weights::of(ai).clear();
		ai.AI_ClearConstructionValueCache();
		std::map<UnitClassTypes, int> values;
		for (int j = 0; j < GC.getNumSpecialistInfos(); j++)
		{
			const UnitClassTypes unitClass = (UnitClassTypes)GC.getSpecialistInfo((SpecialistTypes)j).getGreatPeopleUnitClass();
			if (unitClass == NO_UNITCLASS)
				continue;
			const CvCivilizationInfo& civilization = GC.getCivilizationInfo(ai.getCivilizationType());
			const CvUnitInfo& person = GC.getUnitInfo((UnitTypes)civilization.getCivilizationUnits(unitClass));
			if (person.getUnitCombatType() != NO_UNITCOMBAT)
				continue;
			int value = 0, loop;
			for (CvCity* city = ai.firstCity(&loop); city; city = ai.nextCity(&loop))
			{
				for (int k = 0; k < GC.getNumSpecialistInfos(); k++)
					if (person.getGreatPeoples(k))
						value = std::max(value, static_cast<CvCityAI*>(city)->AI_permanentSpecialistValue((SpecialistTypes)k) / 4);
				for (int k = 0; k < GC.getNumBuildingClassInfos(); k++)
				{
					const BuildingTypes building = (BuildingTypes)civilization.getCivilizationBuildings(k);
					if (building == NO_BUILDING || city->getNumRealBuilding(building) > 0)
						continue;
					if (!person.getForceBuildings(building) && !(person.getBuildings(building) && ai.canConstruct(building, false, false, true) && city->canConstruct(building, false, false, true)))
						continue;
					int worth = static_cast<CvCityAI*>(city)->AI_buildingValue(building) * 25;
					if (isWorldWonderClass((BuildingClassTypes)k))
						worth = 3 * worth / 2;
					value = std::max(value, worth / (1 + ai.AI_totalUnitAIs((UnitAITypes)person.getDefaultUnitAIType())));
				}
			}
			values[unitClass] = value;
		}
		int mean = 0;
		for (const auto& value : values)
			mean += value.second;
		mean /= std::max<int>(1, values.size());
		const int science = ai.AI_getFlavorValue((FlavorTypes)FLAVOR_SCIENCE);
		const int lowest = science == 0 ? 50 : 35 - science;
		ai.AI_ClearConstructionValueCache();
		ai.AI_updateGreatPersonWeights();
		for (const auto& value : values)
		{
			const int percent = 100 * value.second / std::max(1, mean);
			CHECK_EQUAL((800 * lowest + (900 - 8 * lowest) * percent) / (800 + percent), ai.AI_getGreatPersonWeight(value.first));
			compared++;
		}
	}
	CHECK(compared > 20);
}
