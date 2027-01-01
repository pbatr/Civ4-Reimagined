#include "engine/WholeGame.h"

struct Access : CvCity
{
	static bool checkProduction(CvCity& city) { return (city.*&Access::doCheckProduction)(); }
};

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

// Production beyond the cost of a unit pays for more units of the same kind. Only what is left when no more are allowed becomes gold.
TEST(the_last_unit_that_is_allowed_costs_its_full_price)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	player.found(8, 8);
	CvCity* city = player.getCapitalCity();
	const UnitTypes worker = type<UnitTypes>("UNIT_WORKER");
	const int limit = GC.getUnitClassInfo((UnitClassTypes)GC.getUnitInfo(worker).getUnitClassType()).getMaxPlayerInstances();
	CHECK(limit > 2);
	const auto workers = [&]() { return player.getUnitClassCount((UnitClassTypes)GC.getUnitInfo(worker).getUnitClassType()); };
	for (int paid = 1; paid <= 6; paid++) // for how many workers the production is enough
		for (int before = 0; before < limit; before++)
		{
			player.killUnits();
			for (int i = 0; i < before; i++)
				player.initUnit(worker, 8, 8);
			city->clearOrderQueue();
			city->setOverflowProduction(0);
			CHECK(city->canTrain(worker));
			city->pushOrder(ORDER_TRAIN, worker, -1, false, false, -1);
			city->setUnitProduction(worker, paid * city->getProductionNeeded(worker));
			const int gold = player.getGold();
			city->popOrder(0, true);
			// One more than the cost of a worker stays in the city for whatever comes next.
			const int expected = std::min(limit, before + std::max(1, paid - 1));
			CHECK_EQUAL(expected, workers());
			const int lost = std::max(0, paid - 2) - (expected - before - 1);
			if (lost == 0 ? player.getGold() != gold : player.getGold() <= gold)
				failTest(__FILE__, __LINE__, "production for " + std::to_string(paid) + " workers with " + std::to_string(before) + " before: " + std::to_string(player.getGold() - gold) + " gold");
		}
}

// Units that are finished in the same turn also leave the queue together. Units that repeat come back at the end.
TEST(finished_units_leave_the_queue)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	player.found(8, 8);
	CvCity* city = player.getCapitalCity();
	GET_TEAM((TeamTypes)0).setHasTech(type<TechTypes>("TECH_HUNTING"), true, (PlayerTypes)0, false, false);
	const int archer = type<UnitTypes>("UNIT_ARCHER"), worker = type<UnitTypes>("UNIT_WORKER");
	CHECK(city->canTrain((UnitTypes)archer) && city->canTrain((UnitTypes)worker));
	typedef std::vector<std::pair<int, bool> > Queue; // units, and if they repeat
	const struct { int finished; Queue before, after; } cases[] = {
		{1, {{archer, false}, {archer, false}, {worker, false}}, {{archer, false}, {worker, false}}},
		{2, {{archer, false}, {archer, false}, {worker, false}}, {{worker, false}}},
		{3, {{archer, false}, {worker, false}, {archer, false}, {worker, false}}, {{worker, false}, {worker, false}}},
		{2, {{archer, false}, {worker, false}, {archer, false}, {archer, false}}, {{worker, false}, {archer, false}}},
		{1, {{archer, true}, {worker, false}}, {{worker, false}, {archer, true}}},
		{2, {{archer, false}, {archer, true}, {worker, false}}, {{worker, false}, {archer, true}}},
	};
	for (const auto& c : cases)
	{
		const std::string name = "case " + std::to_string(&c - cases + 1) + ": ";
		player.killUnits();
		city->clearOrderQueue();
		city->setOverflowProduction(0);
		for (const auto& entry : c.before)
			city->pushOrder(ORDER_TRAIN, entry.first, -1, entry.second, false, -1, true);
		city->setUnitProduction((UnitTypes)archer, (c.finished + 1) * city->getProductionNeeded((UnitTypes)archer)); // one more remains as overflow
		city->popOrder(0, true);
		CHECK_EQUAL(c.finished, player.getNumUnits());
		Queue after;
		for (int i = 0; i < city->getOrderQueueLength(); i++)
			after.push_back({city->getOrderData(i).iData1, city->getOrderData(i).bSave});
		if (after != c.after)
			failTest(__FILE__, __LINE__, name + "wrong queue with " + std::to_string(after.size()) + " units");
		for (const int unit : {archer, worker})
		{
			int making = 0;
			for (const auto& entry : after)
				making += entry.first == unit;
			if (making != player.getUnitClassMaking((UnitClassTypes)GC.getUnitInfo((UnitTypes)unit).getUnitClassType()))
				failTest(__FILE__, __LINE__, name + "wrong number of " + GC.getUnitInfo((UnitTypes)unit).getType() + " in production");
		}
	}
}

// A city that builds a unit when a better one replaces it goes on with the better one, and no production is lost.
TEST(obsolete_units_give_their_production_to_their_successor)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	player.found(8, 8);
	CvCity* city = player.getCapitalCity();
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getEra() <= type<EraTypes>("ERA_MODERN"))
			GET_TEAM((TeamTypes)0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
	int tested = 0;
	for (int i = 0; i < GC.getNumUnitInfos(); i++)
	{
		const UnitTypes unit = (UnitTypes)i;
		if (GC.getCivilizationInfo(player.getCivilizationType()).getCivilizationUnits(GC.getUnitInfo(unit).getUnitClassType()) != unit)
			continue;
		const UnitTypes better = city->allUpgradesAvailable(unit);
		if (better == NO_UNIT)
			continue;
		tested++;
		city->clearOrderQueue();
		city->pushOrder(ORDER_TRAIN, better, -1, false, false, -1);
		city->pushOrder(ORDER_TRAIN, unit, -1, false, false, -1, true);
		city->setUnitProduction(better, 20);
		city->setUnitProduction(unit, 10);
		Access::checkProduction(*city);
		CHECK_EQUAL(2, city->getOrderQueueLength());
		CHECK_EQUAL((int)better, city->getOrderData(1).iData1);
		CHECK_EQUAL(0, city->getUnitProduction(unit));
		if (city->getUnitProduction(better) != 30)
			failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo(unit).getType()) + " becomes " + GC.getUnitInfo(better).getType() + ", production: " + std::to_string(city->getUnitProduction(better)) + " instead of 30");
		city->setUnitProduction(better, 0);
	}
	CHECK(tested > 5);
}

// Shift, Ctrl and Alt put orders at the end, at the beginning or between others. The counters of the player follow.
TEST(the_queue_of_a_city_keeps_every_order_in_its_place)
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)0);
	player.found(8, 8);
	CvCity* city = player.getCapitalCity();
	struct Order { OrderTypes kind; int what; int role; bool repeat; };
	std::vector<Order> possible = {
		{ORDER_TRAIN, type<UnitTypes>("UNIT_WARRIOR"), UNITAI_CITY_DEFENSE, false}, {ORDER_TRAIN, type<UnitTypes>("UNIT_WARRIOR"), UNITAI_ATTACK, true}, {ORDER_TRAIN, type<UnitTypes>("UNIT_SETTLER"), UNITAI_SETTLE, false},
		{ORDER_TRAIN, type<UnitTypes>("UNIT_WORKER"), UNITAI_WORKER, true}, {ORDER_CONSTRUCT, type<BuildingTypes>("BUILDING_BARRACKS"), -1, false}, {ORDER_CONSTRUCT, type<BuildingTypes>("BUILDING_GRANARY"), -1, false},
		{ORDER_CREATE, type<ProjectTypes>("PROJECT_APOLLO_PROGRAM"), -1, false}, {ORDER_MAINTAIN, type<ProcessTypes>("PROCESS_RESEARCH"), -1, false}};
	city->clearOrderQueue();
	std::vector<Order> expected;
	CvRandom dice;
	dice.init(5);
	for (int step = 0; step < 600; step++)
	{
		const int length = expected.size();
		if (dice.get(5) < 3 && length < 12)
		{
			const Order order = possible[dice.get(possible.size())];
			const int position = dice.get(length + 3) - 1; // -1 and numbers that are too big mean the end
			const bool replace = dice.get(6) == 0;
			city->pushOrder(order.kind, order.what, order.role, order.repeat, replace, position, true);
			if (replace && length)
				expected.erase(expected.begin());
			expected.insert(position < 0 || position >= (int)expected.size() ? expected.end() : expected.begin() + position, order);
		}
		else if (length)
		{
			const int position = dice.get(length + 1) - 1; // -1 means the last one
			city->popOrder(position);
			expected.erase(position < 0 ? expected.end() - 1 : expected.begin() + position);
		}
		CHECK_EQUAL((int)expected.size(), city->getOrderQueueLength());
		if ((int)expected.size() != city->getOrderQueueLength())
			return;
		std::map<std::pair<int, int>, int> counts, roles;
		for (size_t i = 0; i < expected.size(); i++)
		{
			const OrderData& order = *city->getOrderFromQueue(i);
			CHECK(order.eOrderType == expected[i].kind && order.iData1 == expected[i].what && order.bSave == expected[i].repeat);
			if (expected[i].kind == ORDER_TRAIN)
				CHECK_EQUAL(expected[i].role, order.iData2);
			counts[{expected[i].kind, expected[i].what}]++;
			roles[{0, expected[i].role}]++;
		}
		for (const Order& order : possible)
		{
			const int count = counts[{order.kind, order.what}];
			if (order.kind == ORDER_TRAIN)
			{
				CHECK_EQUAL(count, player.getUnitClassMaking((UnitClassTypes)GC.getUnitInfo((UnitTypes)order.what).getUnitClassType()));
				CHECK_EQUAL(roles[std::make_pair(0, order.role)], player.AI_getNumTrainAIUnits((UnitAITypes)order.role));
				CHECK_EQUAL(roles[std::make_pair(0, order.role)], city->area()->getNumTrainAIUnits(player.getID(), (UnitAITypes)order.role));
				CHECK_EQUAL(roles[std::make_pair(0, order.role)], city->getNumTrainUnitAI((UnitAITypes)order.role));
			}
			else if (order.kind == ORDER_CONSTRUCT)
				CHECK_EQUAL(count, player.getBuildingClassMaking((BuildingClassTypes)GC.getBuildingInfo((BuildingTypes)order.what).getBuildingClassType()));
			else if (order.kind == ORDER_CREATE)
				CHECK_EQUAL(count, GET_TEAM(player.getTeam()).getProjectMaking((ProjectTypes)order.what));
		}
		const bool first = !expected.empty();
		CHECK_EQUAL(first && expected[0].kind == ORDER_TRAIN ? expected[0].what : -1, (int)city->getProductionUnit());
		CHECK_EQUAL(first && expected[0].kind == ORDER_CONSTRUCT ? expected[0].what : -1, (int)city->getProductionBuilding());
		CHECK_EQUAL(first && expected[0].kind == ORDER_MAINTAIN ? expected[0].what : -1, (int)city->getProductionProcess());
		CHECK_EQUAL(first && expected[0].kind == ORDER_TRAIN && GC.getUnitInfo((UnitTypes)expected[0].what).isFoodProduction(), city->isFoodProduction());
	}
}

// A city keeps up to the price of what it finished. Everything above that becomes gold, without the bonus for this kind of item.
TEST(too_much_production_becomes_overflow_and_gold)
{
	startGame("ERA_MODERN", 29);
	playTurns(2);
	CvPlayerAI& player = GET_PLAYER((PlayerTypes)1);
	CvCity* city = player.getCapitalCity();
	const UnitTypes unit = type<UnitTypes>("UNIT_INFANTRY");
	const BuildingTypes building = type<BuildingTypes>("BUILDING_OBSERVATORY");
	const ProjectTypes project = type<ProjectTypes>("PROJECT_SS_CASING");
	const int percents[] = {GC.getDefineINT("MAXED_UNIT_GOLD_PERCENT"), GC.getDefineINT("MAXED_BUILDING_GOLD_PERCENT"), GC.getDefineINT("MAXED_PROJECT_GOLD_PERCENT")};
	for (bool withBonus : {false, true})
		for (OrderTypes order : {ORDER_TRAIN, ORDER_CONSTRUCT, ORDER_CREATE})
			for (int extra : {0, 40, 5000})
			{
				if (order == ORDER_TRAIN && extra == 5000)
					continue; // builds more units of the same kind instead
				while (city->getOrderQueueLength() > 0)
					city->popOrder(0);
				city->setNumRealBuilding(building, 0);
				if (GET_TEAM(player.getTeam()).getProjectCount(project) > 0)
					GET_TEAM(player.getTeam()).changeProjectCount(project, -1);
				city->setOverflowProduction(0);
				const int what = order == ORDER_TRAIN ? (int)unit : order == ORDER_CONSTRUCT ? (int)building : (int)project;
				const int wanted = withBonus ? 50 : 0;
				if (order == ORDER_TRAIN)
					city->changeMilitaryProductionModifier(wanted);
				else if (order == ORDER_CREATE)
					city->changeSpaceProductionModifier(wanted);
				const int bonus = order == ORDER_TRAIN ? city->getProductionModifier(unit) : order == ORDER_CONSTRUCT ? city->getProductionModifier(building) : city->getProductionModifier(project);
				CHECK(order == ORDER_CONSTRUCT || bonus >= wanted);
				city->pushOrder(order, what, order == ORDER_TRAIN ? UNITAI_ATTACK : -1, false, false, false, true);
				const int needed = city->getProductionNeeded();
				city->setProduction(needed + extra);
				const int kept = std::min(extra, std::max(needed, city->getCurrentProductionDifference(false, false)));
				const int gold = player.getGold();
				city->popOrder(0, true);
				CHECK_EQUAL(100 * kept / city->getBaseYieldRateModifier(YIELD_PRODUCTION, bonus), city->getOverflowProduction());
				const int lost = (extra - kept) * city->getBaseYieldRateModifier(YIELD_PRODUCTION) / city->getBaseYieldRateModifier(YIELD_PRODUCTION, bonus);
				CHECK_EQUAL(gold + lost * percents[order == ORDER_TRAIN ? 0 : order == ORDER_CONSTRUCT ? 1 : 2] / 100, player.getGold());
				if (order == ORDER_TRAIN)
					city->changeMilitaryProductionModifier(-wanted);
				else if (order == ORDER_CREATE)
					city->changeSpaceProductionModifier(-wanted);
			}
}
