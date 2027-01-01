#include "Testing.h"

// Units that may not stay where they are move to the nearest plot where they may. What if there is none?

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

// A ship of player 0 with two passengers, and another one that swims next to them. The whole sea belongs to player 1, except maybe one plot.
static CvPlot* startAtSea(bool refuge)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	player(0).found(5, 12);
	player(1).found(10, 5);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		plot->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
		if (plot->isWater())
			plot->setOwner(refuge && plot->getX() == 3 ? NO_PLAYER : (PlayerTypes)1, false, false);
	}
	CvPlot* sea = GC.getMap().plot(10, 0);
	const struct { const char* ship; const char* passenger; } ships[] = {{"UNIT_TRANSPORT", "UNIT_INFANTRY"}, {"UNIT_CARRIER", "UNIT_FIGHTER"}};
	for (const auto& entry : ships)
	{
		CvUnit* ship = player(0).initUnit(type<UnitTypes>(entry.ship), 10, 0);
		for (int i = 0; i < 2; i++)
			player(0).initUnit(type<UnitTypes>(entry.passenger), 10, 0)->setTransportUnit(ship);
	}
	return sea;
}

static void checkSea(const CvPlot* sea, bool refuge)
{
	CHECK_EQUAL(0, sea->getNumUnits());
	int loop, ships = 0, passengers = 0;
	for (CvUnit* unit = player(0).firstUnit(&loop); unit != NULL; unit = player(0).nextUnit(&loop))
		if (unit->getDomainType() == DOMAIN_SEA)
		{
			ships++;
			CHECK(unit->getX() == 3 && unit->getY() == 0);
			CHECK_EQUAL(2, unit->getCargo());
		}
		else if (unit->isCargo())
		{
			passengers++;
			CHECK(unit->atPlot(unit->getTransportUnit()->plot()));
		}
	CHECK_EQUAL(refuge ? 2 : 0, ships);
	CHECK_EQUAL(refuge ? 4 : 0, passengers);
}

// A ship that can't stay anywhere sinks with everybody on board. This used to crash the game.
TEST(ships_without_a_refuge_sink_with_their_passengers)
{
	for (const bool refuge : {true, false})
	{
		CvPlot* sea = startAtSea(refuge);
		sea->verifyUnitValidPlot(); // peace with closed borders
		checkSea(sea, refuge);

		sea = startAtSea(refuge);
		sea->forceBumpUnits(); // as if a city was founded there
		checkSea(sea, refuge);

		sea = startAtSea(refuge);
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		checkSea(sea, refuge);
	}
}

// Submarines may stay in foreign waters, transports have to leave them. Nobody can command a group that is spread over two places.
TEST(groups_split_when_only_some_ships_have_to_leave)
{
	for (const bool submarineLeads : {true, false})
		for (const int owner : {0, 1}) // a human and an AI
		{
			startAtSea(true);
			for (int i = 0; i < GC.getMap().numPlots(); i++)
			{
				CvPlot* plot = GC.getMap().plotByIndex(i);
				plot->setRevealed((TeamTypes)owner, true, false, NO_TEAM, false);
				if (plot->isWater() && plot->isOwned())
					plot->setOwner((PlayerTypes)(1 - owner), false, false);
			}
			std::vector<CvUnit*> ships;
			for (const bool submarine : {submarineLeads, !submarineLeads, false, true})
			{
				ships.push_back(player(owner).initUnit(type<UnitTypes>(submarine ? "UNIT_SUBMARINE" : "UNIT_TRANSPORT"), 12, 0, submarine ? UNITAI_ATTACK_SEA : UNITAI_ASSAULT_SEA));
				ships.back()->joinGroup(ships[0]->getGroup());
			}
			CHECK_EQUAL(4, ships[0]->getGroup()->getNumUnits());
			GC.getMap().plot(12, 0)->verifyUnitValidPlot();
			for (const CvUnit* ship : ships)
			{
				const bool submarine = ship->getUnitType() == type<UnitTypes>("UNIT_SUBMARINE");
				CHECK_EQUAL(submarine ? 12 : 3, ship->getX());
				for (const CvUnit* other : ships)
					if (owner == 0 || ship->getGroup() == other->getGroup()) // the AI sometimes prefers single ships
						CHECK_EQUAL(ship->getUnitType() == other->getUnitType(), ship->getGroup() == other->getGroup());
			}
		}
}

// Before a unit enters closed borders, the game asks whether to declare war. It asks about the owner that the player knows, even if the land belongs to somebody else by now, or to nobody.
TEST(the_known_owner_decides_about_war)
{
	for (const PlayerTypes owner : {(PlayerTypes)1, (PlayerTypes)2, NO_PLAYER})
		for (const bool warWithKnown : {false, true})
			for (const bool warWithOther : {false, true})
			{
				TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE", "CIVILIZATION_ROME"}, "ERA_MODERN");
				player(0).found(5, 12);
				player(1).found(10, 5);
				player(2).found(15, 12);
				for (const int i : {1, 2})
					GET_TEAM((TeamTypes)0).meet((TeamTypes)i, false);
				if (warWithKnown)
					GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN);
				if (warWithOther)
					GET_TEAM((TeamTypes)0).declareWar((TeamTypes)2, false, NO_WARPLAN);
				CvPlot* plot = GC.getMap().plot(3, 5);
				plot->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
				plot->setOwner(owner, false, false);
				plot->setRevealedOwner((TeamTypes)0, (PlayerTypes)1);
				const CvUnit* soldier = player(0).initUnit(type<UnitTypes>("UNIT_INFANTRY"), 5, 12); // too far away to see the plot
				CHECK_EQUAL(warWithKnown ? (int)NO_TEAM : 1, (int)soldier->getDeclareWarMove(plot));
			}
}
