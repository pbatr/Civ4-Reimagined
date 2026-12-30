#include "engine/WholeGame.h"

// The turns shown for something in the list have to be the turns that it takes once it is selected.

static int turnsNow(const CvCity& city, OrderTypes order, int what)
{
	if (order == ORDER_TRAIN)
		return city.getProductionTurnsLeft((UnitTypes)what, 0);
	return order == ORDER_CONSTRUCT ? city.getProductionTurnsLeft((BuildingTypes)what, 0) : city.getProductionTurnsLeft((ProjectTypes)what, 0);
}

static std::vector<std::pair<OrderTypes, int> > choices(const CvCity& city)
{
	std::vector<std::pair<OrderTypes, int> > result;
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
		if (city.canTrain((UnitTypes)i))
			result.push_back({ORDER_TRAIN, i});
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		if (city.canConstruct((BuildingTypes)i))
			result.push_back({ORDER_CONSTRUCT, i});
	for (int i = 0; i < GC.getNumProjectInfos(); i++)
		if (city.canCreate((ProjectTypes)i))
			result.push_back({ORDER_CREATE, i});
	return result;
}

static std::string nameOf(OrderTypes order, int what)
{
	if (order == ORDER_TRAIN)
		return GC.getUnitInfo((UnitTypes)what).getType();
	return order == ORDER_CONSTRUCT ? GC.getBuildingInfo((BuildingTypes)what).getType() : GC.getProjectInfo((ProjectTypes)what).getType();
}

static void compareTurns(const char* era, int turns, int seed)
{
	startGame(era, seed + (getenv("SEED") ? atoi(getenv("SEED")) : 0), ISLANDS);
	playTurns(turns);
	int compared = 0, wrong = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		player.changeMeleeMilitaryFoodProductionCount(i % 2);
		int loop;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			city->setFeatureProduction(25);
			city->setOverflowProduction(5);
			const std::vector<std::pair<OrderTypes, int> > all = choices(*city);
			std::map<std::pair<OrderTypes, int>, int> selected;
			for (const auto& choice : all)
			{
				city->clearOrderQueue();
				city->pushOrder(choice.first, choice.second, -1, false, false, false);
				selected[choice] = turnsNow(*city, choice.first, choice.second);
			}
			for (const auto& current : all)
			{
				city->clearOrderQueue();
				city->pushOrder(current.first, current.second, -1, false, false, false);
				for (const auto& choice : all)
				{
					const int shown = turnsNow(*city, choice.first, choice.second);
					compared++;
					if (shown != selected[choice] && wrong++ < 5)
						failTest(__FILE__, __LINE__, "While producing " + nameOf(current.first, current.second) + ", " + nameOf(choice.first, choice.second) + " needs "
							+ std::to_string(shown) + " turns, but " + std::to_string(selected[choice]) + " once it is selected");
				}
			}
		}
	}
	CHECK(compared > 50);
}

TEST(turns_until_completion_in_an_ancient_game) { compareTurns("ERA_ANCIENT", 40, 21); }
TEST(turns_until_completion_in_a_medieval_game) { compareTurns("ERA_MEDIEVAL", 10, 22); }
TEST(turns_until_completion_in_a_modern_game) { compareTurns("ERA_MODERN", 5, 23); }

// The wood of a chopped forest counts twice for ships, but what is left over afterwards counts once.
TEST(chopped_forests_help_ships_twice)
{
	startGame("ERA_CLASSICAL", 24, ISLANDS);
	playTurns(5);
	CvCity* city = GET_PLAYER((PlayerTypes)0).getCapitalCity();
	const UnitTypes ship = type<UnitTypes>("UNIT_GALLEY");
	const auto difference = [&](UnitTypes unit, int needed) { return city->getProductionDifference(needed, 0, 0, false, true, 100, unit); };
	city->setOverflowProduction(0);
	city->setFeatureProduction(0);
	const int without = difference(ship, 1000);
	CHECK_EQUAL(without, difference(NO_UNIT, 1000));
	city->setFeatureProduction(20);
	const int once = difference(NO_UNIT, 1000) - without, twice = difference(ship, 1000) - without;
	CHECK(once >= 20);
	CHECK(twice >= 2 * once - 1 && twice <= 2 * once + 1);
	CHECK_EQUAL(without + once, difference(ship, without)); // done without any wood: only the normal wood is left over
	CHECK_EQUAL(without, city->getProductionDifference(without, 0, 0, false, false, 100, ship));
}
