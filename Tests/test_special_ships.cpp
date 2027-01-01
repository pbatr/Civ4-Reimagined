#include "engine/WholeGame.h"

// Ships and airplanes with special tasks, which the computer players of short games hardly ever build: do they do what they are meant for?

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static CvCity* port(int owner)
{
	int loop;
	for (CvCity* city = player(owner).firstCity(&loop); city; city = player(owner).nextCity(&loop))
		if (city->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			return city;
	return NULL;
}

static void startOnIslands(int seed)
{
	for (int attempt = 0; attempt < 20; attempt++) // Without a port, there's nothing to test.
	{
		startGame("ERA_FUTURE", seed + 1000 * attempt, ISLANDS);
		playTurns(5);
		if (port(0) && player(1).getNumCities() > 0)
			break;
	}
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		GC.getMap().plotByIndex(i)->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
}

static CvUnit* build(const char* kind, UnitAITypes task, CvUnit* ship = NULL)
{
	const CvPlot* plot = port(0)->plot();
	CvUnit* unit = player(0).initUnit(type<UnitTypes>(kind), plot->getX(), plot->getY(), task);
	if (ship)
	{
		CHECK(unit->canLoadUnit(ship, plot));
		unit->setTransportUnit(ship);
		CHECK(unit->getTransportUnit() == ship);
	}
	return unit;
}

static void showUnit(int turn, const IDInfo& id)
{
	const CvUnit* unit = ::getUnit(id);
	if (getenv("SHOW_TURNS"))
	{
		if (unit)
			printf("turn %d: %s at %d, %d, owner of the plot %d, cargo %d\n", turn, unit->getUnitInfo().getType(), unit->getX(), unit->getY(), unit->plot()->getOwner(), unit->getCargo());
		else
			printf("turn %d: gone\n", turn);
	}
}

TEST(ships_bring_missionaries_to_other_islands)
{
	startOnIslands(3);
	const ReligionTypes religion = type<ReligionTypes>("RELIGION_BUDDHISM");
	int loop;
	for (int i = 0; i < 4; i++)
		for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
			city->setHasReligion(religion, i == 0, false, false);
	GC.getGame().setHolyCity(religion, player(0).getCapitalCity(), false);
	player(0).setLastStateReligion(religion);
	for (int i = 1; i < 4; i++)
	{
		team(0).setOpenBorders((TeamTypes)i, true);
		team(i).setOpenBorders((TeamTypes)0, true);
	}
	CvUnit* ship = build("UNIT_TRANSPORT", UNITAI_MISSIONARY_SEA);
	const IDInfo id = ship->getIDInfo();
	build("UNIT_BUDDHIST_MISSIONARY", UNITAI_MISSIONARY, ship);
	build("UNIT_BUDDHIST_MISSIONARY", UNITAI_MISSIONARY, ship);
	int converted = 0;
	for (int turn = 0; turn < 15 && converted == 0; turn++)
	{
		preventBankruptcy(1000);
		playTurns(1);
		showUnit(turn, id);
		for (int i = 1; i < 4; i++)
			for (CvCity* city = player(i).firstCity(&loop); city; city = player(i).nextCity(&loop))
				converted += city->isHasReligion(religion);
	}
	CHECK(converted > 0);
}

// Returns whether the ship came close enough to the enemy for its airplanes or missiles, or fired some at another target.
static int sendAgainstEnemy(const char* shipKind, UnitAITypes shipTask, const char* escort, UnitAITypes escortTask, const char* cargo, UnitAITypes cargoTask, int number)
{
	startOnIslands(5);
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CvUnit* ship = build(shipKind, shipTask);
	const IDInfo id = ship->getIDInfo();
	if (escort)
		build(escort, escortTask)->joinGroup(ship->getGroup());
	int range = 0;
	for (int i = 0; i < number; i++)
		range = build(cargo, cargoTask, ship)->airRange();
	int near = 0;
	for (int turn = 0; turn < 12; turn++)
	{
		preventBankruptcy(1000);
		playTurns(1);
		showUnit(turn, id);
		ship = ::getUnit(id);
		if (!ship)
			break;
		near += cargoTask == UNITAI_MISSILE_AIR && ship->getCargo() < number;
		int loop;
		for (CvCity* city = player(1).firstCity(&loop); city; city = player(1).nextCity(&loop))
			near += plotDistance(ship->getX(), ship->getY(), city->getX(), city->getY()) <= range;
		checkTotals("after turn " + std::to_string(turn));
	}
	return near;
}

TEST(carriers_bring_airplanes_near_the_enemy)
{
	CHECK(sendAgainstEnemy("UNIT_CARRIER", UNITAI_CARRIER_SEA, "UNIT_DESTROYER", UNITAI_ESCORT_SEA, "UNIT_JET_FIGHTER", UNITAI_CARRIER_AIR, 3) > 0);
}

TEST(submarines_bring_missiles_near_the_enemy)
{
	CHECK(sendAgainstEnemy("UNIT_ATTACK_SUBMARINE", UNITAI_MISSILE_CARRIER_SEA, NULL, NO_UNITAI, "UNIT_GUIDED_MISSILE", UNITAI_MISSILE_AIR, 3) > 0);
}
