#include "engine/WholeGame.h"

// Finds water that belongs to nobody, and gives it with its surroundings to a player.
static CvPlot* ownWater(PlayerTypes owner, int radius)
{
	CvMap& map = GC.getMap();
	for (int i = 0; i < map.numPlots(); i++)
	{
		CvPlot* center = map.plotByIndex(i);
		bool good = center->isWater() && !center->area()->isLake();
		for (int dx = -radius; good && dx <= radius; dx++)
			for (int dy = -radius; good && dy <= radius; dy++)
			{
				const CvPlot* plot = plotXY(center->getX(), center->getY(), dx, dy);
				good = plot && plot->isWater() && !plot->isOwned() && plot->getNumUnits() == 0;
			}
		if (!good)
			continue;
		for (int dx = -radius; dx <= radius; dx++)
			for (int dy = -radius; dy <= radius; dy++)
				plotXY(center->getX(), center->getY(), dx, dy)->setOwner(owner, false, false);
		return center;
	}
	return NULL;
}

static CvUnit* create(PlayerTypes owner, const char* unit, const CvPlot* plot)
{
	return GET_PLAYER(owner).initUnit(type<UnitTypes>(unit), plot->getX(), plot->getY());
}

TEST(ships_leave_the_waters_of_a_new_enemy)
{
	const PlayerTypes us = (PlayerTypes)1, them = (PlayerTypes)2, others = (PlayerTypes)3;
	for (const bool weDeclare : {true, false})
	{
		startGame("ERA_MODERN", 6, ISLANDS);
		playTurns(1);
		CvTeamAI& ourTeam = GET_TEAM(GET_PLAYER(us).getTeam());
		CvTeamAI& theirTeam = GET_TEAM(GET_PLAYER(them).getTeam());
		ourTeam.meet(theirTeam.getID(), false);
		if (ourTeam.isAtWar(theirTeam.getID()))
			ourTeam.makePeace(theirTeam.getID());
		CvTeamAI& neutralTeam = GET_TEAM(GET_PLAYER(others).getTeam());
		neutralTeam.meet(theirTeam.getID(), false);
		neutralTeam.setOpenBorders(theirTeam.getID(), true);
		theirTeam.setOpenBorders(neutralTeam.getID(), true);
		CvPlot* water = ownWater(them, 1);
		CHECK(water != NULL);
		if (!water)
			return;

		CvUnit* transport = create(us, "UNIT_TRANSPORT", water);
		CvUnit* infantry = create(us, "UNIT_INFANTRY", water);
		infantry->setTransportUnit(transport);
		CvUnit* escort = create(us, "UNIT_DESTROYER", water);
		escort->joinGroup(transport->getGroup());
		// The others have a place of their own, because pirates are everybody's enemies.
		const auto near = [&](int dx, int dy) { return plotXY(water->getX(), water->getY(), dx, dy); };
		CvUnit* submarine = create(us, "UNIT_SUBMARINE", near(-1, -1));
		CvUnit* privateer = create(us, "UNIT_PRIVATEER", near(1, -1));
		CvUnit* own = create(them, "UNIT_TRANSPORT", near(-1, 1));
		CvUnit* neutral = create(others, "UNIT_TRANSPORT", near(1, 1));
		CHECK(infantry->isCargo());

		if (weDeclare)
			ourTeam.declareWar(theirTeam.getID(), false, WARPLAN_LIMITED);
		else
			theirTeam.declareWar(ourTeam.getID(), false, WARPLAN_LIMITED);
		CHECK(ourTeam.isAtWar(theirTeam.getID()));

		CHECK(transport->plot()->getTeam() != theirTeam.getID());
		CHECK(transport->plot()->isWater());
		CHECK(infantry->isCargo() && infantry->getTransportUnit() == transport);
		CHECK(infantry->plot() == transport->plot());
		CHECK(escort->plot()->getTeam() != theirTeam.getID());
		CHECK_EQUAL(escort->plot() == transport->plot(), escort->getGroupID() == transport->getGroupID());
		CHECK(submarine->plot() == near(-1, -1));
		CHECK(privateer->plot() == near(1, -1));
		CHECK(own->plot() == near(-1, 1));
		CHECK(neutral->plot() == near(1, 1));
		checkTotals("after the declaration of war");
		playTurns(2);
	}
}

// Ships on patrol attack enemies who loot fishing boats next to them, if they are strong enough.
TEST(patrols_stop_looters_at_sea)
{
	const PlayerTypes us = (PlayerTypes)1, them = (PlayerTypes)2;
	const ImprovementTypes boats = type<ImprovementTypes>("IMPROVEMENT_FISHING_BOATS");
	for (int i = 0; i < 4; i++)
	{
		const bool patrols = i > 0, strong = i != 2, invisible = i == 3;
		startGame("ERA_MODERN", 6, ISLANDS);
		CvTeamAI& ourTeam = GET_TEAM(GET_PLAYER(us).getTeam());
		ourTeam.meet(GET_PLAYER(them).getTeam(), false);
		CvPlot* water = ownWater(them, 1);
		CHECK(water != NULL);
		if (!water)
			return;
		if (!ourTeam.isAtWar(GET_PLAYER(them).getTeam()))
			ourTeam.declareWar(GET_PLAYER(them).getTeam(), false, WARPLAN_LIMITED);
		water->setImprovementType(boats);
		const int looter = create(us, "UNIT_FRIGATE", water)->getID();
		CvUnit* guard = create(them, invisible ? "UNIT_SUBMARINE" : "UNIT_DESTROYER", plotXY(water->getX(), water->getY(), 1, 0));
		if (!strong)
			guard->setBaseCombatStr(1);
		if (patrols)
			guard->getGroup()->setActivityType(ACTIVITY_PATROL);
		// Nobody can loot the land and the waters of Protective leaders.
		CHECK_EQUAL(!GET_PLAYER(them).isNoPillage(), GET_PLAYER(us).getUnit(looter)->canPillage(water));
		if (GET_PLAYER(them).isNoPillage())
		{
			CHECK(!GET_PLAYER(us).getUnit(looter)->pillage());
			CHECK_EQUAL((int)boats, (int)water->getImprovementType());
			continue;
		}

		const bool looted = GET_PLAYER(us).getUnit(looter)->pillage();
		const bool stopped = patrols && strong && !invisible;
		CHECK_EQUAL(!stopped, looted);
		CHECK_EQUAL(stopped, water->getImprovementType() == boats);
		CHECK_EQUAL(stopped, GET_PLAYER(us).getUnit(looter) == NULL || GET_PLAYER(us).getUnit(looter)->getDamage() > 0);
		checkTotals("after the attempt");
	}
}

// The buttons to load and unload units, and to give a ship away together with its passengers
TEST(commands_for_passengers_of_ships)
{
	const PlayerTypes us = (PlayerTypes)1, them = (PlayerTypes)2;
	startGame("ERA_MODERN", 6, ISLANDS);
	playTurns(3);
	CvPlayerAI& p = GET_PLAYER(us);
	GET_TEAM(p.getTeam()).meet(GET_PLAYER(them).getTeam(), false);
	CvPlot* water = ownWater(them, 1);
	const CvCity* city = NULL;
	int loop;
	for (int i = 1; i < 4 && !city; i++)
		for (CvCity* candidate = GET_PLAYER((PlayerTypes)i).firstCity(&loop); candidate && !city; candidate = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
			if (candidate->isCoastal(1))
				city = candidate;
	CHECK_USUAL(water && city);
	if (!water || !city)
		return;

	const PlayerTypes owner = city->getOwner();
	CvUnit* transport = create(owner, "UNIT_TRANSPORT", city->plot());
	CvUnit* other = create(owner, "UNIT_TRANSPORT", city->plot());
	CvUnit* first = create(owner, "UNIT_INFANTRY", city->plot());
	CvUnit* second = create(owner, "UNIT_INFANTRY", city->plot());
	for (CvUnit* unit : {first, second})
	{
		CHECK(unit->canDoCommand(COMMAND_LOAD_UNIT, owner, transport->getID()));
		CHECK(!unit->canDoCommand(COMMAND_UNLOAD, -1, -1));
		unit->doCommand(COMMAND_LOAD_UNIT, owner, transport->getID());
		CHECK(unit->getTransportUnit() == transport);
		CHECK(!unit->canDoCommand(COMMAND_LOAD_UNIT, owner, transport->getID()));
		CHECK(unit->canDoCommand(COMMAND_LOAD_UNIT, owner, other->getID()));
	}
	CHECK_EQUAL(2, transport->getCargo());
	first->doCommand(COMMAND_UNLOAD, -1, -1);
	CHECK(!first->isCargo());
	CHECK_EQUAL(1, transport->getCargo());
	first->doCommand(COMMAND_LOAD, -1, -1);
	CHECK(first->isCargo());
	CHECK(transport->canDoCommand(COMMAND_UNLOAD_ALL, -1, -1) || other->canDoCommand(COMMAND_UNLOAD_ALL, -1, -1));
	transport->doCommand(COMMAND_UNLOAD_ALL, -1, -1);
	other->doCommand(COMMAND_UNLOAD_ALL, -1, -1);
	CHECK(!first->isCargo() && !second->isCargo());
	CHECK_EQUAL(0, transport->getCargo() + other->getCargo());
	checkTotals("after unloading");

	if (atWar(p.getTeam(), GET_PLAYER(them).getTeam()))
		GET_TEAM(p.getTeam()).makePeace(GET_PLAYER(them).getTeam());
	GET_TEAM(p.getTeam()).setOpenBorders(GET_PLAYER(them).getTeam(), true);
	GET_TEAM(GET_PLAYER(them).getTeam()).setOpenBorders(p.getTeam(), true);
	CvUnit* gift = create(us, "UNIT_TRANSPORT", water);
	for (int i = 0; i < 2; i++)
		create(us, "UNIT_INFANTRY", water)->setTransportUnit(gift);
	CHECK_EQUAL(2, gift->getCargo());
	const int ours = p.getNumUnits(), theirs = GET_PLAYER(them).getNumUnits();
	const bool possible = gift->canDoCommand(COMMAND_GIFT, -1, -1);
	CHECK(possible);
	gift->doCommand(COMMAND_GIFT, -1, -1);
	CvSelectionGroup* group;
	for (group = p.firstSelectionGroup(&loop); group; group = p.nextSelectionGroup(&loop))
		group->doDelayedDeath();
	CHECK_EQUAL(ours - 3, p.getNumUnits());
	CHECK_EQUAL(theirs + 3, GET_PLAYER(them).getNumUnits());
	CHECK_EQUAL(3, water->getNumUnits());
	int aboard = 0;
	for (int i = 0; i < water->getNumUnits(); i++)
	{
		const CvUnit* unit = water->getUnitByIndex(i);
		CHECK_EQUAL((int)them, (int)unit->getOwner());
		if (unit->getDomainType() == DOMAIN_LAND)
			aboard += unit->isCargo() && unit->getTransportUnit()->getOwner() == them;
	}
	CHECK_EQUAL(2, aboard);
	checkTotals("after the gift");
	playTurns(3);
}

// Submarines can share a plot with our ships. If a destroyer there sees them, other ships can't enter. An AI ship that wanted to join
// the destroyer tried it again and again, and its turn never ended.
TEST(ships_do_not_join_others_next_to_a_visible_submarine)
{
	struct Access : CvGame { static void update(CvGame& game) { (game.*&Access::updateMoves)(); } };
	for (const bool submarine : {false, true})
	{
		TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_MODERN", 24);
		CvPlayer& ai = GET_PLAYER((PlayerTypes)1);
		CvPlayer& enemy = GET_PLAYER((PlayerTypes)2);
		ai.found(10, 1);
		GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
		GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
		ai.killUnits();
		ai.initUnit(type<UnitTypes>("UNIT_MECHANIZED_INFANTRY"), 10, 1, UNITAI_CITY_DEFENSE);
		if (submarine)
			enemy.initUnit(type<UnitTypes>("UNIT_SUBMARINE"), 11, 0);
		CvUnit* destroyer = ai.initUnit(type<UnitTypes>("UNIT_DESTROYER"), 11, 0, UNITAI_RESERVE_SEA);
		CHECK_EQUAL(submarine ? 2 : 1, destroyer->plot()->getNumUnits());
		CvUnit* ship = ai.initUnit(type<UnitTypes>("UNIT_SHIP_OF_THE_LINE"), 10, 1, UNITAI_RESERVE_SEA);
		CHECK_EQUAL(!submarine, ship->canMoveInto(destroyer->plot()));
		destroyer->finishMoves();
		ai.setTurnActive(true, false);
		const int group = ship->getGroupID();
		ship->getGroup()->pushMission(MISSION_MOVE_TO_UNIT, 1, destroyer->getID(), 0, false, false, MISSIONAI_GROUP, NULL, destroyer);
		CHECK_EQUAL(!submarine, ship->at(11, 0));
		CHECK_EQUAL(group, ship->getGroupID());
		CHECK_EQUAL(0, ship->getGroup()->getLengthMissionQueue());
		for (int i = 0; i < 30 && ai.hasReadyUnit(true); i++)
			Access::update(GC.getGame());
		CHECK(!ai.hasReadyUnit(true));
	}
}

// A ship blockades an enemy while the AI prepares the next war. It can't enter the closed borders of the next victim yet.
// It tried it 100 times per turn and did nothing else.
TEST(ships_wait_for_the_war_before_they_blockade)
{
	struct Access : CvGame { static void update(CvGame& game) { (game.*&Access::updateMoves)(); } };
	for (const bool open : {true, false})
	{
		TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND", "CIVILIZATION_ROME"}, "ERA_INDUSTRIAL", 32);
		CvPlayer& ai = GET_PLAYER((PlayerTypes)1);
		CvPlayer& enemy = GET_PLAYER((PlayerTypes)2);
		CvPlayer& current = GET_PLAYER((PlayerTypes)3);
		ai.found(5, 1);
		enemy.found(20, 1);
		current.found(13, 5);
		enemy.getCapitalCity()->setPopulation(8);
		enemy.getCapitalCity()->setCulture((PlayerTypes)2, 5000, true, true);
		CvTeamAI& team = GET_TEAM((TeamTypes)1);
		team.meet((TeamTypes)2, false);
		team.meet((TeamTypes)3, false);
		team.declareWar((TeamTypes)3, false, WARPLAN_LIMITED);
		team.setOpenBorders((TeamTypes)2, open);
		GET_TEAM((TeamTypes)2).setOpenBorders((TeamTypes)1, open);
		team.AI_setWarPlan((TeamTypes)2, WARPLAN_LIMITED); // Ships only begin limited wars.
		CHECK(team.AI_isSneakAttackReady((TeamTypes)2));
		ai.killUnits();
		ai.initUnit(type<UnitTypes>("UNIT_INFANTRY"), 5, 1, UNITAI_CITY_DEFENSE);
		current.killUnits();
		for (int x = 11; x < 15; x++)
			GC.getMap().plot(x, 0)->setOwner((PlayerTypes)3, false, false);
		CvUnit* ship = ai.initUnit(type<UnitTypes>("UNIT_CRUISER"), 13, 0, UNITAI_ATTACK_SEA);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)1, true, false, NO_TEAM, true);
		ai.setTurnActive(true, false);
		for (int i = 0; i < 30 && ai.hasReadyUnit(true); i++)
			Access::update(GC.getGame()); // The DLL checks itself that no unit tries something too often.
		CHECK(!ai.hasReadyUnit(true));
		if (getenv("SHOW_TURNS"))
			printf("open borders %d: ship at %d, moves %d, mission %d, war %d\n", open, ship->getX(), ship->getMoves(), (int)ship->getGroup()->AI_getMissionAIType(), team.isAtWar((TeamTypes)2));
		CHECK(open || !team.isAtWar((TeamTypes)2));
	}
}
