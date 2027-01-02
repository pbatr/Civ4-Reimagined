#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// Nuclear weapons, fallout and accidents. After each of them, all totals of the DLL have to be right.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static int fallout()
{
	const FeatureTypes nuclear = (FeatureTypes)GC.getDefineINT("NUKE_FEATURE");
	int result = 0;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		result += GC.getMap().plotByIndex(i)->getFeatureType() == nuclear;
	return result;
}

static CvUnit* rocket(int id)
{
	CvCity* city = player(id).getCapitalCity();
	city->setNumRealBuilding(type<BuildingTypes>("BUILDING_MISSILE_SILO"), 1);
	return player(id).initUnit(type<UnitTypes>("UNIT_ICBM"), city->getX(), city->getY());
}

// The rocket explodes when it is removed after its flight.
static void fly(CvUnit* unit, const CvCity* target)
{
	CHECK(unit->nuke(target->getX(), target->getY()));
	CHECK(unit->isDelayedDeath());
	CHECK(unit->doDelayedDeath());
}

static void start(int seed)
{
	startGame("ERA_MODERN", seed);
	playTurns(5);
	GC.getGame().makeNukesValid(true);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
}

TEST(rockets_destroy_and_everybody_remembers)
{
	int polluted = 0;
	for (int seed = 1; seed <= 4; seed++)
	{
		start(seed);
		for (int i : {2, 3}) // A rocket doesn't start if it would hit units of others that we aren't at war with.
			player(i).killUnits();
		CvCity* target = player(1).getCapitalCity();
		target->setPopulation(12);
		CHECK(!player(0).initUnit(type<UnitTypes>("UNIT_ICBM"), target->getX() + 3, target->getY(), UNITAI_ICBM)->canNuke(target->plot())); // needs a silo
		CvUnit* unit = rocket(0);
		CHECK(!unit->canNukeAt(unit->plot(), target->getX(), target->getY())); // not in peace
		team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		CHECK(unit->canNukeAt(unit->plot(), target->getX(), target->getY()));
		CHECK(!unit->canNukeAt(unit->plot(), unit->getX(), unit->getY()));
		const int exploded = GC.getGame().getNukesExploded(), victim = player(1).AI_getMemoryCount((PlayerTypes)0, MEMORY_NUKED_US);
		fly(unit, target);
		CHECK_EQUAL(exploded + 1, GC.getGame().getNukesExploded());
		CHECK(player(1).AI_getMemoryCount((PlayerTypes)0, MEMORY_NUKED_US) > victim);
		CHECK(target->getPopulation() < 12 && target->getPopulation() > 0);
		polluted += fallout();
		checkTotals("after a nuclear strike");
		playTurns(3);
		checkTotals("three turns after a nuclear strike");
	}
	CHECK(polluted > 0); // A single rocket can leave no fallout by chance.
}

TEST(bunkers_protect_people)
{
	int lost[2] = {0, 0};
	for (int bunker = 0; bunker < 2; bunker++)
	{
		start(5);
		CvCity* target = player(1).getCapitalCity();
		target->setNumRealBuilding(type<BuildingTypes>("BUILDING_BOMB_SHELTER"), bunker);
		for (int i = 0; i < 200; i++) // The losses depend on chance.
		{
			target->setPopulation(20);
			target->plot()->nukeExplosion(1);
			lost[bunker] += 20 - target->getPopulation();
			target->setNumRealBuilding(type<BuildingTypes>("BUILDING_BOMB_SHELTER"), bunker);
		}
	}
	CHECK(lost[0] > 0);
	const int protection = GC.getBuildingInfo(type<BuildingTypes>("BUILDING_BOMB_SHELTER")).getNukeModifier();
	const int expected = lost[0] * (100 + protection) / 100;
	CHECK(abs(lost[1] - expected) * 100 <= expected * 10);
}

TEST(interception_stops_rockets)
{
	start(6);
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	team(1).changeNukeInterception(50 - team(1).getNukeInterception());
	const int evasion = rocket(0)->getUnitInfo().getEvasionProbability(), exploded = GC.getGame().getNukesExploded();
	CHECK(evasion < 100);
	for (int i : {2, 3}) // A rocket doesn't start if it would hit units of others that we aren't at war with.
		player(i).killUnits();
	const int rockets = 160;
	for (int i = 0; i < rockets; i++)
		fly(rocket(0), player(1).getCapitalCity());
	const int stopped = rockets - (GC.getGame().getNukesExploded() - exploded);
	CHECK(abs(stopped - rockets * 50 * (100 - evasion) / 10000) <= 32);
	if (getenv("SHOW_TURNS"))
		printf("evasion %d%%, stopped %d of %d\n", evasion, stopped, rockets);
	checkTotals("after a nuclear war");
}

// An accident destroys the power plant and pollutes the surroundings, but it isn't a bomb.
TEST(nuclear_plants_can_have_accidents)
{
	struct Access : CvCity { static void test(CvCity& c) { (c.*&Access::doMeltdown)(); } };
	start(7);
	CvCity* city = player(2).getCapitalCity();
	const BuildingTypes plant = type<BuildingTypes>("BUILDING_NUCLEAR_PLANT");
	const int chance = GC.getBuildingInfo(plant).getNukeExplosionRand(), exploded = GC.getGame().getNukesExploded();
	CHECK(chance > 100);
	int accidents = 0;
	for (int i = 0; i < 12 * chance; i++)
	{
		city->setNumRealBuilding(plant, 1);
		const int people = city->getPopulation(), units = city->plot()->getNumUnits();
		Access::test(*city);
		if (city->getNumRealBuilding(plant) == 0)
			accidents++;
		CHECK_EQUAL(people, city->getPopulation());
		CHECK_EQUAL(units, city->plot()->getNumUnits());
	}
	CHECK_USUAL(accidents >= 4 && accidents <= 24);
	CHECK(fallout() > 0);
	CHECK_EQUAL(exploded, GC.getGame().getNukesExploded());
	checkTotals("after accidents");
}

// The AI only starts a nuclear war if it is losing or close to victory. But it answers with rockets of both kinds.
TEST(the_ai_answers_nuclear_attacks)
{
	const auto play = [](const char* rocketType, bool attacked, bool byOther)
	{
		start(3);
		CvPlayerAI& p = player(0);
		CvCity* city = p.getCapitalCity();
		city->setNumRealBuilding(type<BuildingTypes>("BUILDING_MISSILE_SILO"), 1);
		// an enemy city nearby, but outside of the blast that hits it
		CvCity* target = NULL;
		for (int distance = 5; distance <= 6 && !target; distance++)
			for (int i = 0; i < GC.getMap().numPlots() && !target; i++)
			{
				CvPlot* plot = GC.getMap().plotByIndex(i);
				if (plotDistance(plot->getX(), plot->getY(), city->getX(), city->getY()) == distance && !plot->isWater() && !plot->isPeak() && !plot->isOwned() && plot->getNumUnits() == 0)
					target = player(1).initCity(plot->getX(), plot->getY(), false, false);
			}
		CHECK(target != NULL);
		target->setPopulation(15);
		for (int i = 0; i < 20; i++)
			player(1).initUnit(type<UnitTypes>("UNIT_TANK"), target->getX(), target->getY(), UNITAI_CITY_DEFENSE);
		for (int i = 0; i < GC.getMap().numPlots(); i++)
			GC.getMap().plotByIndex(i)->changeVisibilityCount((TeamTypes)0, 1, NO_INVISIBLE, true);
		team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
		if (attacked)
			p.AI_changeMemoryCount((PlayerTypes)(byOther ? 2 : 1), MEMORY_NUKED_US, 2);
		if (byOther)
			team(0).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
		p.initUnit(type<UnitTypes>(rocketType), city->getX(), city->getY(), UNITAI_ICBM);
		playTurns(1);
		return GC.getGame().getNukesExploded() > 0;
	};
	for (const char* rocketType : {"UNIT_ICBM", "UNIT_TACTICAL_NUKE"})
	{
		CHECK(!play(rocketType, false, false));
		CHECK(play(rocketType, true, false));
	}
	CHECK(!play("UNIT_TACTICAL_NUKE", true, true)); // Nobody of those is near.
}

TEST(the_treaty_only_bans_research_centers)
{
	startGame("ERA_MODERN", 4, ONE_CONTINENT);
	playTurns(2);
	CvCity* city = player(0).getCapitalCity();
	const UnitTypes rocket = type<UnitTypes>("UNIT_ICBM");
	const BuildingTypes center = type<BuildingTypes>("BUILDING_NUCLEAR_RESEARCH_CENTER");
	const auto unitHelp = [&] { CvWStringBuffer text; GAMETEXT.setUnitHelp(text, rocket, false, false, false, city); return std::wstring(text.getCString()); };
	const auto buildingHelp = [&] { CvWStringBuffer text; GAMETEXT.setBuildingHelp(text, center, false, false, false, city); return std::wstring(text.getCString()); };

	const bool possible = city->canTrain(rocket);
	const std::wstring before = unitHelp();
	CHECK(!possible); // Something else is missing.
	CHECK(buildingHelp().find(L"NO_NUKES") == std::wstring::npos);
	GC.getGame().changeNoNukesCount(1);
	CHECK(!city->canConstruct(center));
	CHECK(buildingHelp().find(L"NO_NUKES") != std::wstring::npos);
	CHECK_EQUAL(possible, city->canTrain(rocket));
	CHECK(unitHelp() == before); // The treaty isn't the reason.
	GC.getGame().changeNoNukesCount(-1);
}

// Both sides get tired of a war with nuclear weapons, and about NUKE_BUILDING_DESTRUCTION_PROB percent of the buildings are destroyed.
TEST(nuclear_strikes_destroy_buildings_and_make_people_weary)
{
	int buildings = 0, destroyed = 0;
	for (int seed = 11; seed <= 14; seed++)
	{
		start(seed);
		CvCity* target = player(1).getCapitalCity();
		for (int i = 0; i < 4; i++)
			player(i).killUnits(); // Their loss would make people weary, too.
		const auto count = [&](bool immune)
		{
			int result = 0;
			for (int i = 0; i < GC.getNumBuildingInfos(); i++)
				if (GC.getBuildingInfo((BuildingTypes)i).isNukeImmune() == immune)
					result += target->getNumRealBuilding((BuildingTypes)i);
			return result;
		};
		for (int i = 0; i < GC.getNumBuildingInfos(); i++)
			if (!isLimitedWonderClass((BuildingClassTypes)GC.getBuildingInfo((BuildingTypes)i).getBuildingClassType()) && target->canConstruct((BuildingTypes)i, false, true, true))
				target->setNumRealBuilding((BuildingTypes)i, 1);
		for (const char* immune : {"BUILDING_MISSILE_SILO", "BUILDING_BRANDENBURG_GATE", "BUILDING_STONEHENGE", "BUILDING_COLOSSUS", "BUILDING_ORACLE", "BUILDING_PARTHENON"})
			target->setNumRealBuilding(type<BuildingTypes>(immune), 1);
		CvUnit* unit = rocket(0);
		team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		const int before = count(false), immune = count(true), ours = team(0).getWarWeariness((TeamTypes)1), theirs = team(1).getWarWeariness((TeamTypes)0);
		CHECK(unit->nuke(target->getX(), target->getY()));
		CHECK_EQUAL(ours + 100 * GC.getDefineINT("WW_ATTACKED_WITH_NUKE"), team(0).getWarWeariness((TeamTypes)1));
		CHECK_EQUAL(theirs + 100 * GC.getDefineINT("WW_HIT_BY_NUKE"), team(1).getWarWeariness((TeamTypes)0));
		CHECK(unit->doDelayedDeath());
		CHECK_EQUAL(immune, count(true));
		buildings += before;
		destroyed += before - count(false);
	}
	CHECK(buildings > 40);
	const int share = 100 * destroyed / buildings, expected = GC.getDefineINT("NUKE_BUILDING_DESTRUCTION_PROB");
	if (abs(share - expected) > 20)
		failTest(__FILE__, __LINE__, std::to_string(share) + "% of " + std::to_string(buildings) + " buildings were destroyed");
}

TEST(friends_of_the_victim_remember_a_nuclear_strike)
{
	start(5);
	for (int i : {2, 3}) // A rocket doesn't start if it would hit their units.
		player(i).killUnits();
	player(2).AI_changeMemoryCount((PlayerTypes)1, MEMORY_GIVE_HELP, 20);
	player(3).AI_changeMemoryCount((PlayerTypes)1, MEMORY_DECLARED_WAR, 20);
	for (int i : {2, 3})
		for (int k = 0; k < NUM_MEMORY_TYPES; k++) // Nobody else can be the reason.
			if (k != MEMORY_GIVE_HELP && k != MEMORY_DECLARED_WAR)
				player(i).AI_changeMemoryCount((PlayerTypes)1, (MemoryTypes)k, -player(i).AI_getMemoryCount((PlayerTypes)1, (MemoryTypes)k));
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	for (int i : {2, 3})
		player(i).AI_updateAttitudeCache((PlayerTypes)1);
	CHECK(player(2).AI_getAttitude((PlayerTypes)1) >= ATTITUDE_CAUTIOUS);
	CHECK(player(3).AI_getAttitude((PlayerTypes)1) < ATTITUDE_CAUTIOUS);
	const int friendBefore = player(2).AI_getMemoryCount((PlayerTypes)0, MEMORY_NUKED_FRIEND), enemyBefore = player(3).AI_getMemoryCount((PlayerTypes)0, MEMORY_NUKED_FRIEND);
	fly(rocket(0), player(1).getCapitalCity());
	CHECK_EQUAL(friendBefore + 1, player(2).AI_getMemoryCount((PlayerTypes)0, MEMORY_NUKED_FRIEND));
	CHECK_EQUAL(enemyBefore, player(3).AI_getMemoryCount((PlayerTypes)0, MEMORY_NUKED_FRIEND));
}
