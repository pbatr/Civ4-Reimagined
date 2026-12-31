#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// What units find in tribal villages

static CvPlayerAI& us() { return GET_PLAYER((PlayerTypes)0); }
static CvTeam& ourTeam() { return GET_TEAM(us().getTeam()); }

// An empty place some way off, in the middle of land
static CvPlot* villagePlot()
{
	const CvPlot* home = us().getCapitalCity()->plot();
	CvPlot* best = NULL;
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		bool good = plot->area() == home->area() && !plot->isPeak() && !plot->isOwned();
		for (int j = 0; j < NUM_DIRECTION_TYPES && good; j++)
		{
			const CvPlot* near = plotDirection(plot->getX(), plot->getY(), (DirectionTypes)j);
			good = near && !near->isWater() && !near->isPeak() && near->getNumUnits() == 0;
		}
		if (good && plot->getNumUnits() == 0 && (!best || plotDistance(plot->getX(), plot->getY(), home->getX(), home->getY()) > plotDistance(best->getX(), best->getY(), home->getX(), home->getY())))
			best = plot;
	}
	if (!best)
		throw std::runtime_error("no place for a village");
	return best;
}

static CvUnit* visitor(CvPlot* plot, const char* unit = "UNIT_WARRIOR")
{
	return us().initUnit(type<UnitTypes>(unit), plot->getX(), plot->getY());
}

// The AI has the boosts of all technologies from the start, so villages never give it one.
static void forgetBoosts()
{
	for (int i = 0; i < GC.getNumTechInfos(); i++)
	{
		ourTeam().setTechBoosted((TechTypes)i, us().getID(), false);
		if (!ourTeam().isHasTech((TechTypes)i))
			ourTeam().setResearchProgress((TechTypes)i, 0, us().getID());
	}
}

static void startVillages(int seed)
{
	startGame("ERA_ANCIENT", seed, ONE_CONTINENT);
	playTurns(21);
	preventBankruptcy();
	forgetBoosts();
}

static int between(int low, int high, int value)
{
	CHECK(low <= value && value <= high);
	return value;
}

TEST(villages_give_what_they_promise)
{
	startVillages(4);
	CvCity& city = *us().getCapitalCity();
	CvPlot* plot = villagePlot();
	const CvGameSpeedInfo& speed = GC.getGameSpeedInfo(GC.getGame().getGameSpeedType());
	std::set<int> seen;
	for (int round = 0; round < 20; round++)
		for (int i = 0; i < GC.getNumGoodyInfos(); i++)
		{
			const GoodyTypes goody = (GoodyTypes)i;
			const CvGoodyInfo& info = GC.getGoodyInfo(goody);
			CvUnit* unit = visitor(plot);
			unit->setDamage(70);
			us().setGold(0); // a lot of gold boosts Banking
			us().setCombatExperience(0); // otherwise, a Great General is born at some point
			if (info.isTech())
				forgetBoosts();
			if (!us().canReceiveGoody(plot, goody, unit))
			{
				unit->kill(false);
				continue;
			}
			seen.insert(i);
			const int gold = us().getGold(), units = us().getNumUnits(), experience = unit->getExperience(), food = city.getFood(), overflow = city.getOverflowProduction();
			const int general = us().getCombatExperience(), culture = city.getCultureTimes100(us().getID()), barbarians = GET_PLAYER(BARBARIAN_PLAYER).getNumUnits();
			int greatPeople = 0, loop;
			for (CvCity* c = us().firstCity(&loop); c; c = us().nextCity(&loop))
				greatPeople -= c->getGreatPeopleProgress();
			ourTeam().setTechBoosted(type<TechTypes>("TECH_POLYTHEISM"), us().getID(), true); // every village does that
			int boosts = 0;
			for (int j = 0; j < GC.getNumTechInfos(); j++)
				boosts -= ourTeam().isTechBoosted((TechTypes)j);

			us().receiveGoody(plot, goody, unit);

			for (int j = 0; j < GC.getNumTechInfos(); j++)
				boosts += ourTeam().isTechBoosted((TechTypes)j);
			for (CvCity* c = us().firstCity(&loop); c; c = us().nextCity(&loop))
				greatPeople += c->getGreatPeopleProgress();
			CHECK_EQUAL(info.isTech() ? 1 : 0, boosts);
			const int most = info.getGold() + std::max(0, info.getGoldRand1() - 1) + std::max(0, info.getGoldRand2() - 1);
			between(info.getGold() * speed.getGrowthPercent() / 100, most * speed.getGrowthPercent() / 100, us().getGold() - gold);
			const auto randomShare = [&](int value, int percent) { value = value * percent / 100; return std::make_pair((value + 1) / 2, value ? (value + 1) / 2 + value - 1 : 0); };
			const auto grown = randomShare(info.getFood(), speed.getGrowthPercent());
			between(grown.first, grown.second, city.getFood() - food);
			const auto leader = randomShare(info.getGreatGeneralPoints(), speed.getGreatPeoplePercent());
			between(leader.first, leader.second, us().getCombatExperience() - general);
			CHECK_EQUAL(info.getGreatPersonPoints() > 0, greatPeople > 0);
			CHECK_EQUAL(info.getProduction() > 0, city.getOverflowProduction() > overflow);
			CHECK_EQUAL(culture, city.getCultureTimes100(us().getID()));
			CHECK_EQUAL(info.getUnitClassType() != NO_UNITCLASS || info.isUpgrade() ? 1 : 0, us().getNumUnits() - units);
			CHECK_EQUAL(info.getHealing() > 0 ? 0 : 70, unit->getDamage());
			if (info.isSpecialPromotion())
			{
				int promotions = 0;
				for (const char* name : {"PROMOTION_TACTICS", "PROMOTION_LEADERSHIP", "PROMOTION_MORALE", "PROMOTION_COMMANDO"})
					promotions += unit->isHasPromotion(type<PromotionTypes>(name));
				CHECK_EQUAL(1, promotions);
			}
			else
				CHECK_EQUAL(info.getExperience(), unit->getExperience() - experience);
			const int attackers = GET_PLAYER(BARBARIAN_PLAYER).getNumUnits() - barbarians;
			CHECK(info.getBarbarianUnitClass() == NO_UNITCLASS ? attackers == 0 : attackers >= info.getMinBarbarians());

			for (CvUnit* found = us().firstUnit(&loop); found; found = us().nextUnit(&loop))
				if (found->atPlot(plot))
					found->kill(true);
			for (int j = 0; j < NUM_DIRECTION_TYPES; j++)
				while (CvUnit* found = plotDirection(plot->getX(), plot->getY(), (DirectionTypes)j)->getUnitByIndex(0))
					found->kill(false);
			for (CvUnit* found = us().firstUnit(&loop); found; found = us().nextUnit(&loop))
				found->doDelayedDeath();
		}
	CHECK_EQUAL((size_t)GC.getNumGoodyInfos(), seen.size());
	checkTotals("after all villages");
}

TEST(villages_train_the_spearmen_of_the_civilization)
{
	int own = 0;
	for (const char* civilization : {"CIVILIZATION_ZULU", "CIVILIZATION_GREECE", "CIVILIZATION_MAYA", "CIVILIZATION_FRANCE"})
	{
		TestEngine::newGame({civilization, "CIVILIZATION_CHINA"});
		CvPlot* plot = NULL;
		for (int i = 0; i < GC.getMap().numPlots() && !plot; i++)
		{
			CvPlot* candidate = GC.getMap().plotByIndex(i);
			if (!candidate->isWater() && !candidate->isPeak() && candidate->getNumUnits() == 0)
				plot = candidate;
		}
		CvUnit* unit = visitor(plot);
		unit->setHasPromotion(type<PromotionTypes>("PROMOTION_COMBAT1"), true);
		unit->setExperience(3);
		const GoodyTypes upgrade = type<GoodyTypes>("GOODY_UPGRADE");
		CHECK(us().canReceiveGoody(plot, upgrade, unit));
		us().receiveGoody(plot, upgrade, unit);
		unit->doDelayedDeath();
		CHECK_EQUAL(1, plot->getNumUnits());
		CvUnit* better = plot->getUnitByIndex(0);
		const int spearman = GC.getCivilizationInfo(us().getCivilizationType()).getCivilizationUnits(type<UnitClassTypes>("UNITCLASS_SPEARMAN"));
		CHECK_EQUAL(spearman, (int)better->getUnitType());
		CHECK_EQUAL(3, better->getExperience());
		CHECK(better->isHasPromotion(type<PromotionTypes>("PROMOTION_COMBAT1")));
		CHECK(!better->canMove());
		CHECK(!us().canReceiveGoody(plot, upgrade, better));
		own += spearman != type<UnitTypes>("UNIT_SPEARMAN");
	}
	CHECK_EQUAL(3, own);
}

TEST(villages_offer_nothing_that_cannot_work)
{
	startVillages(4);
	CvPlot* plot = villagePlot();
	CvUnit* unit = visitor(plot);
	const auto offered = [&](const char* goody, CvUnit* to) { return us().canReceiveGoody(plot, type<GoodyTypes>(goody), to); };
	CHECK(!offered("GOODY_HEALING", unit)); // not hurt
	unit->setDamage(59);
	CHECK(!offered("GOODY_HEALING", unit));
	unit->setDamage(60);
	CHECK(offered("GOODY_HEALING", unit));
	CHECK(!offered("GOODY_BARBARIANS_WEAK", visitor(plot, "UNIT_SCOUT"))); // Scouts have no bad luck.
	CHECK(!offered("GOODY_SPECIAL_PROMOTION", visitor(plot, "UNIT_WORKER")));
	for (const char* goody : {"GOODY_EXPERIENCE", "GOODY_HEALING", "GOODY_UPGRADE", "GOODY_SPECIAL_PROMOTION", "GOODY_BARBARIANS_STRONG"})
		CHECK(!offered(goody, NULL)); // when the borders grow over a village

	CHECK(offered("GOODY_TECH", unit));
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).isGoodyTech() && !ourTeam().isHasTech((TechTypes)i))
			ourTeam().setTechBoosted((TechTypes)i, us().getID(), true);
	CHECK(!offered("GOODY_TECH", unit));

	CHECK(offered("GOODY_SETTLER", unit));
}

TEST(villages_have_no_people_for_the_first_20_turns)
{
	startGame("ERA_ANCIENT", 4, ONE_CONTINENT);
	playTurns(5);
	CvPlot* plot = villagePlot();
	CvUnit* unit = visitor(plot);
	for (const char* goody : {"GOODY_SETTLER", "GOODY_WARRIOR", "GOODY_SCOUT", "GOODY_WORKER", "GOODY_BARBARIANS_WEAK"})
		CHECK(!us().canReceiveGoody(plot, type<GoodyTypes>(goody), unit));
	CHECK(us().canReceiveGoody(plot, type<GoodyTypes>("GOODY_LOW_GOLD"), unit));
}
