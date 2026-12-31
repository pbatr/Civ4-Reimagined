#include "engine/WholeGame.h"

// Settlers of the AI go to other islands, no matter how large the ship is.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

// Every player gets a ship, a settler and guards. Returns how many of the settlers are still on board in their port after some turns.
static int settlersInPort(const char* ship, int seed, int& sent)
{
	startGame("ERA_RENAISSANCE", seed, ISLANDS);
	for (int i = 0; i < 4; i++)
		for (int plot = 0; plot < GC.getMap().numPlots(); plot++)
			GC.getMap().plotByIndex(plot)->setRevealed(player(i).getTeam(), true, false, NO_TEAM, false);
	playTurns(12);
	std::map<int, std::pair<int, CvPlot*>> settlers;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& p = player(i);
		int loop;
		CvCity* port = NULL;
		for (CvCity* city = p.firstCity(&loop); city && !port; city = p.nextCity(&loop))
			if (city->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
				port = city;
		bool overseas = false;
		for (int site = 0; port && site < p.AI_getNumCitySites(); site++)
			overseas |= p.AI_getCitySite(site)->getArea() != port->getArea();
		if (!overseas)
			continue;
		for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
			if (unit->AI_getUnitAIType() == UNITAI_SETTLE || unit->AI_getUnitAIType() == UNITAI_SETTLER_SEA)
				unit->kill(false);
		CvUnit* transport = p.initUnit(type<UnitTypes>(ship), port->getX(), port->getY(), UNITAI_SETTLER_SEA);
		CvUnit* settler = p.initUnit(type<UnitTypes>("UNIT_SETTLER"), port->getX(), port->getY(), UNITAI_SETTLE);
		for (int guard = 0; guard < 3; guard++)
			p.initUnit(type<UnitTypes>("UNIT_LONGBOWMAN"), port->getX(), port->getY(), UNITAI_CITY_DEFENSE);
		settler->setTransportUnit(transport);
		settlers[i] = {settler->getID(), port->plot()};
	}
	playTurns(12);
	int waiting = 0;
	for (const auto& entry : settlers)
	{
		const CvUnit* settler = player(entry.first).getUnit(entry.second.first);
		waiting += settler && settler->isCargo() && settler->plot() == entry.second.second;
	}
	sent += (int)settlers.size();
	return waiting;
}

TEST(settlers_do_not_wait_forever_on_large_ships)
{
	int sent = 0, waiting = 0;
	for (const char* ship : {"UNIT_GALLEY", "UNIT_GALLEON", "UNIT_TRANSPORT"})
		for (int seed = 2; seed < 6; seed += 2)
		{
			const int here = settlersInPort(ship, seed, sent);
			if (getenv("VERBOSE"))
				printf("%s seed %d: %d waiting, %d sent so far\n", ship, seed, here, sent);
			waiting += here;
		}
	CHECK_USUAL(sent > 10);
	CHECK(5 * waiting <= std::max(sent, 10));
}

TEST(settlers_get_a_guard_when_the_city_has_none_to_spare)
{
	int sent = 0, waiting = 0;
	for (int seed = 1; seed < 8; seed += 2)
	{
		startGame("ERA_MEDIEVAL", seed, ONE_CONTINENT);
		playTurns(15);
		std::map<int, int> settlers;
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& p = player(i);
			CvCityAI* capital = (CvCityAI*)p.getCapitalCity();
			if (!capital || p.AI_isFinancialTrouble() || GET_TEAM(p.getTeam()).getAtWarCount(true) > 0)
				continue;
			bool site = false;
			for (int s = 0; s < p.AI_getNumCitySites(); s++)
				site |= p.AI_getCitySite(s)->getArea() == capital->getArea();
			if (!site)
				continue;
			int loop;
			for (CvUnit* unit = p.firstUnit(&loop); unit; unit = p.nextUnit(&loop))
				if (unit->AI_getUnitAIType() == UNITAI_SETTLE)
					unit->kill(false);
			// Exactly as many guards as the city needs for itself
			while (capital->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, (PlayerTypes)i, NO_TEAM, PUF_isCityAIType) < capital->AI_neededDefenders())
				p.initUnit(type<UnitTypes>("UNIT_ARCHER"), capital->getX(), capital->getY(), UNITAI_CITY_DEFENSE);
			capital->clearOrderQueue();
			settlers[i] = p.initUnit(type<UnitTypes>("UNIT_SETTLER"), capital->getX(), capital->getY(), UNITAI_SETTLE)->getID();
		}
		playTurns(25);
		for (const auto& entry : settlers)
		{
			const CvUnit* settler = player(entry.first).getUnit(entry.second);
			waiting += settler && settler->plot() == player(entry.first).getCapitalCity()->plot();
		}
		sent += (int)settlers.size();
	}
	if (getenv("VERBOSE"))
		printf("%d of %d settlers wait\n", waiting, sent);
	CHECK(sent > 7);
	CHECK(5 * waiting <= sent);
}

// Units that were bought are mercenaries, and the AI disbands them as soon as they are outdated.
TEST(the_ai_keeps_mercenaries_as_long_as_there_is_nothing_better)
{
	const PromotionTypes mercenary = type<PromotionTypes>("PROMOTION_MERCENARY");
	int kept = 0, disbanded = 0;
	for (int seed = 1; seed < 6; seed += 2)
	{
		startGame("ERA_MEDIEVAL", seed, ONE_CONTINENT);
		playTurns(5);
		for (int i = 0; i < 4; i++)
		{
			CvPlayerAI& p = player(i);
			CvCity* capital = p.getCapitalCity();
			p.setCurrentEra(type<EraTypes>("ERA_MEDIEVAL"));
			CvUnit* bought[2] = {NULL, NULL};
			for (int j = 0; j < GC.getNumUnitInfos(); j++)
			{
				const UnitTypes unit = (UnitTypes)j;
				const CvUnitInfo& info = GC.getUnitInfo(unit);
				const TechTypes tech = (TechTypes)info.getPrereqAndTech();
				if (info.getDomainType() != DOMAIN_LAND || info.getCombat() == 0 || (tech != NO_TECH && GC.getTechInfo(tech).getEra() + 1 >= p.getCurrentEra()))
					continue;
				if (GC.getCivilizationInfo(p.getCivilizationType()).getCivilizationUnits(info.getUnitClassType()) != unit)
					continue;
				const bool trainable = capital->canTrain(unit);
				if (bought[trainable] || (!trainable && capital->allUpgradesAvailable(unit) == NO_UNIT))
					continue;
				bought[trainable] = p.initUnit(unit, capital->getX(), capital->getY(), UNITAI_CITY_DEFENSE);
				bought[trainable]->setHasPromotion(mercenary, true);
			}
			const int useful = bought[1] ? bought[1]->getID() : -1, old = bought[0] ? bought[0]->getID() : -1;
			p.setGold(1000);
			p.AI_doTurnUnitsPost();
			if (useful >= 0)
			{
				CHECK(p.getUnit(useful) != NULL);
				kept++;
			}
			disbanded += old >= 0 && !p.getUnit(old);
		}
	}
	if (getenv("VERBOSE"))
		printf("%d kept, %d disbanded\n", kept, disbanded);
	CHECK_USUAL(kept > 3);
	CHECK_USUAL(disbanded > 0);
}
