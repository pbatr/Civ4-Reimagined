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
		CHECK(GET_PLAYER(us).getUnit(looter)->canPillage(water));

		const bool looted = GET_PLAYER(us).getUnit(looter)->pillage();
		const bool stopped = patrols && strong && !invisible;
		CHECK_EQUAL(!stopped, looted);
		CHECK_EQUAL(stopped, water->getImprovementType() == boats);
		CHECK_EQUAL(stopped, GET_PLAYER(us).getUnit(looter) == NULL || GET_PLAYER(us).getUnit(looter)->getDamage() > 0);
		checkTotals("after the attempt");
	}
}
