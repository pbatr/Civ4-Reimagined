#include "engine/WholeGame.h"

// The interface says how many turns something takes and what it costs. These tests wait that long and pay.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct Access : CvPlot
{
	static void grow(CvPlot& plot) { (plot.*&Access::doImprovementUpgrade)(); }
};

static void start(const char* era, int seed, int turns)
{
	startGame(era, seed + (getenv("SEED") ? atoi(getenv("SEED")) : 0));
	playTurns(turns);
	for (int i = 0; i < 4; i++)
		player(i).setGold(1000000);
}

static UnitTypes unitOf(CvPlayer& p, const char* unitClass)
{
	return (UnitTypes)GC.getCivilizationInfo(p.getCivilizationType()).getCivilizationUnits(type<UnitClassTypes>(unitClass));
}

TEST(wounded_units_heal_as_long_as_shown)
{
	start("ERA_MEDIEVAL", 21, 5);
	int healed = 0;
	for (int i = 0; i < GC.getMap().numPlots(); i += 7)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		CvPlayer& p = player(i % 4);
		if (plot->isWater() || plot->isImpassable() || plot->getNumUnits() > 0)
			continue;
		CvUnit* unit = p.initUnit(unitOf(p, "UNITCLASS_SPEARMAN"), plot->getX(), plot->getY());
		if (i % 3 == 0) // a healer
			p.initUnit(unitOf(p, "UNITCLASS_SPEARMAN"), plot->getX(), plot->getY())->setHasPromotion(type<PromotionTypes>("PROMOTION_MEDIC1"), true);
		unit->setDamage(10 + i % 80, NO_PLAYER);
		unit->setMoves(0);
		const int turns = unit->healTurns(plot);
		if (turns == MAX_INT)
		{
			CHECK(unit->healRate(plot) <= (plot->getFeatureType() == NO_FEATURE ? 0 : GC.getFeatureInfo(plot->getFeatureType()).getTurnDamage()));
			continue;
		}
		for (int turn = 0; turn < turns; turn++)
		{
			CHECK(unit->isHurt());
			unit->doTurn();
		}
		CHECK(!unit->isHurt());
		healed++;
	}
	CHECK(healed > 20);
}

TEST(workers_finish_when_shown)
{
	start("ERA_RENAISSANCE", 22, 10);
	int finished = 0;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->getOwner() == NO_PLAYER || plot->isWater() || plot->isCity() || plot->getNumUnits() > 0) // others may work there
			continue;
		CvPlayer& p = player(plot->getOwner());
		for (int j = 0; j < GC.getNumBuildInfos(); j++)
		{
			const BuildTypes build = (BuildTypes)((i + j) % GC.getNumBuildInfos());
			CvUnit* worker = p.initUnit(unitOf(p, "UNITCLASS_WORKER"), plot->getX(), plot->getY());
			if (!worker->canBuild(plot, build))
			{
				worker->kill(false);
				continue;
			}
			// As the text for the order does: the selected worker doesn't work yet.
			const int turns = plot->getBuildTurnsLeft(build, worker->workRate(false, build), worker->workRate(true, build));
			const int cost = p.getBuildCost(plot, build), gold = p.getGold();
			bool done = false;
			for (int turn = 0; turn < turns; turn++)
			{
				CHECK(!done);
				worker->setMoves(0);
				done = worker->build(build);
			}
			CHECK(done);
			CHECK_EQUAL(cost * turns, gold - p.getGold());
			if (!worker->isDelayedDeath())
				worker->kill(false);
			finished++;
			break;
		}
	}
	CHECK(finished > 20);
}

TEST(cottages_grow_when_shown)
{
	start("ERA_RENAISSANCE", 23, 5);
	int grown = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayer& p = player(i);
		int loop;
		for (CvCity* city = p.firstCity(&loop); city; city = p.nextCity(&loop))
			for (int j = 1; j < NUM_CITY_PLOTS; j++)
			{
				CvPlot* plot = city->getCityIndexPlot(j);
				if (!plot || plot->isWater() || plot->isCity() || plot->getOwner() != i || !city->isWorkingPlot(j))
					continue;
				for (const char* name : {"IMPROVEMENT_COTTAGE", "IMPROVEMENT_HAMLET", "IMPROVEMENT_VILLAGE"})
				{
					const ImprovementTypes improvement = type<ImprovementTypes>(name);
					plot->setImprovementType(improvement);
					const int turns = plot->getUpgradeTimeLeft((ImprovementTypes)GC.getImprovementInfo(improvement).getImprovementUpgrade(), p.getID());
					const int left = plot->getUpgradeTimeLeft(improvement, p.getID());
					CHECK(turns > 0);
					for (int turn = 0; turn < left; turn++)
					{
						CHECK_EQUAL(improvement, plot->getImprovementType());
						CHECK_EQUAL(left - turn, plot->getUpgradeTimeLeft(improvement, p.getID()));
						Access::grow(*plot);
					}
					CHECK_EQUAL(GC.getImprovementInfo(improvement).getImprovementUpgrade(), (int)plot->getImprovementType());
					grown++;
				}
			}
	}
	CHECK(grown > 20);
}

TEST(upgrades_cost_what_is_shown)
{
	int upgrades = 0;
	for (const char* era : {"ERA_CLASSICAL", "ERA_INDUSTRIAL"})
	{
		start(era, 24, 3);
		for (int i = 0; i < 4; i++)
		{
			CvPlayer& p = player(i);
			CvPlot* plot = p.getCapitalCity()->plot();
			for (int from = 0; from < GC.getNumUnitInfos(); from++)
				for (int to = 0; to < GC.getNumUnitInfos(); to++)
				{
					if (GC.getUnitInfo((UnitTypes)from).getDomainType() != DOMAIN_LAND || !GC.getUnitInfo((UnitTypes)from).getUpgradeUnitClass(GC.getUnitInfo((UnitTypes)to).getUnitClassType()))
						continue;
					CvUnit* unit = p.initUnit((UnitTypes)from, plot->getX(), plot->getY());
					if (!unit->canUpgrade((UnitTypes)to))
					{
						unit->kill(false);
						continue;
					}
					const int price = unit->upgradePrice((UnitTypes)to), gold = p.getGold(), units = p.getUnitClassCount((UnitClassTypes)GC.getUnitInfo((UnitTypes)to).getUnitClassType());
					unit->upgrade((UnitTypes)to);
					CHECK_EQUAL(price, gold - p.getGold());
					CHECK_EQUAL(units + 1, p.getUnitClassCount((UnitClassTypes)GC.getUnitInfo((UnitTypes)to).getUnitClassType()));
					upgrades++;
				}
		}
	}
	CHECK(upgrades > 10);
}

TEST(anarchy_lasts_as_long_as_shown)
{
	start("ERA_RENAISSANCE", 25, 5);
	int revolutions = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& p = player(i);
		p.changeGoldenAgeTurns(-p.getGoldenAgeTurns());
		for (int changed = 1; changed <= GC.getNumCivicOptionInfos(); changed++)
		{
			p.changeAnarchyTurns(-p.getAnarchyTurns());
			p.setRevolutionTimer(0);
			std::vector<CivicTypes> civics;
			for (int option = 0; option < GC.getNumCivicOptionInfos(); option++)
			{
				civics.push_back(p.getCivics((CivicOptionTypes)option));
				for (int civic = 0; civic < GC.getNumCivicInfos() && option < changed; civic++)
					if (GC.getCivicInfo((CivicTypes)civic).getCivicOptionType() == option && civic != civics.back() && p.canDoCivics((CivicTypes)civic))
					{
						civics.back() = (CivicTypes)civic;
						break;
					}
			}
			if (!p.canRevolution(&civics[0]))
				continue;
			const int turns = p.getCivicAnarchyLength(&civics[0]);
			p.revolution(&civics[0]);
			for (int turn = 0; turn < turns; turn++)
			{
				CHECK(p.isAnarchy());
				p.doTurn();
			}
			CHECK(!p.isAnarchy());
			for (int option = 0; option < GC.getNumCivicOptionInfos(); option++)
				CHECK_EQUAL(civics[option], p.getCivics((CivicOptionTypes)option));
			revolutions++;
		}
	}
	CHECK(revolutions > 4);
}
