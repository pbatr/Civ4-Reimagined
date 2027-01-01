#include "engine/WholeGame.h"

// Numbers that the screens of the advisors show.

TEST(the_demographics_add_up_the_numbers_of_all_cities)
{
	startGame("ERA_INDUSTRIAL", 45);
	playTurns(5);
	int players = 0;
	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		const CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		if (!player.isAlive())
			continue;
		players++;
		int happy = 0, unhappy = 0, healthy = 0, sick = 0, loop;
		long people = 0;
		for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
		{
			happy += city->happyLevel();
			unhappy += city->unhappyLevel();
			healthy += city->goodHealth();
			sick += city->badHealth();
			people += city->getRealPopulation();
		}
		CHECK(people > 0);
		CHECK_EQUAL(happy, player.calculateTotalCityHappiness());
		CHECK_EQUAL(unhappy, player.calculateTotalCityUnhappiness());
		CHECK_EQUAL(healthy, player.calculateTotalCityHealthiness());
		CHECK_EQUAL(sick, player.calculateTotalCityUnhealthiness());
		CHECK_EQUAL(people, player.getRealPopulation());
	}
	CHECK(players > 2);
}

TEST(the_domestic_advisor_shows_the_time_for_any_production)
{
	startGame("ERA_INDUSTRIAL", 46);
	playTurns(2);
	CvCity* city = GET_PLAYER((PlayerTypes)1).getCapitalCity();
	city->clearOrderQueue();
	CHECK_EQUAL(0, city->getGeneralProductionTurnsLeft());
	const UnitTypes unit = type<UnitTypes>("UNIT_WORKER");
	city->pushOrder(ORDER_TRAIN, unit, UNITAI_WORKER, false, false, false);
	CHECK(city->getProductionTurnsLeft(unit, 0) > 0);
	CHECK_EQUAL(city->getProductionTurnsLeft(unit, 0), city->getGeneralProductionTurnsLeft());
	city->clearOrderQueue();
	BuildingTypes building = NO_BUILDING;
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		if (city->canConstruct((BuildingTypes)i) && city->getProductionTurnsLeft((BuildingTypes)i, 0) > 1)
			building = (BuildingTypes)i;
	CHECK(building != NO_BUILDING);
	city->pushOrder(ORDER_CONSTRUCT, building, -1, false, false, false);
	CHECK_EQUAL(city->getProductionTurnsLeft(building, 0), city->getGeneralProductionTurnsLeft());
	city->clearOrderQueue();
	city->pushOrder(ORDER_MAINTAIN, 0, -1, false, false, false);
	CHECK_EQUAL(0, city->getGeneralProductionTurnsLeft());
}

TEST(the_technology_screen_shows_the_position_in_the_queue)
{
	startGame("ERA_MEDIEVAL", 47);
	playTurns(1);
	CvPlayer& player = GET_PLAYER((PlayerTypes)1);
	player.clearResearchQueue();
	std::vector<TechTypes> queue;
	for (int i = 0; i < GC.getNumTechInfos() && queue.size() < 3; i++)
		if (player.canResearch((TechTypes)i))
		{
			CHECK_EQUAL(-1, player.getQueuePosition((TechTypes)i));
			player.pushResearch((TechTypes)i);
			queue.push_back((TechTypes)i);
		}
	CHECK_EQUAL(3, (int)queue.size());
	for (int i = 0; i < 3; i++)
		CHECK_EQUAL(i + 1, player.getQueuePosition(queue[i]));
	player.popResearch(queue[0]);
	CHECK_EQUAL(-1, player.getQueuePosition(queue[0]));
	CHECK_EQUAL(1, player.getQueuePosition(queue[1]));
}
