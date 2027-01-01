#include "engine/WholeGame.h"

// Small consequences of bigger events: what else changes when a resource runs out, a plane is hit, a city changes hands and so on.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

static void start(const char* era, int seed)
{
	startGame(era, seed);
	playTurns(4);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
}

// Trades of resources end as soon as the seller doesn't have them anymore, or if they are obsolete for one of both.
TEST(trades_end_with_the_resource)
{
	enum Reason { LOST, OBSOLETE_FOR_SELLER, OBSOLETE_FOR_BUYER };
	for (const int seller : {0, 1})
		for (const Reason reason : {LOST, OBSOLETE_FOR_SELLER, OBSOLETE_FOR_BUYER})
		{
			start("ERA_RENAISSANCE", 31);
			BonusTypes bonus = NO_BONUS;
			for (int i = 0; i < GC.getNumBonusInfos() && bonus == NO_BONUS; i++)
				if (GC.getBonusInfo((BonusTypes)i).getTechObsolete() != NO_TECH && team(0).isHasTech((TechTypes)GC.getBonusInfo((BonusTypes)i).getTechCityTrade()) && team(1).isHasTech((TechTypes)GC.getBonusInfo((BonusTypes)i).getTechCityTrade()))
					bonus = (BonusTypes)i;
			CHECK(bonus != NO_BONUS);
			for (int i = 0; i < GC.getMap().numPlots(); i++)
				if (GC.getMap().plotByIndex(i)->getBonusType() == bonus)
					GC.getMap().plotByIndex(i)->setBonusType(NO_BONUS);
			const int buyer = 1 - seller;
			player(seller).getCapitalCity()->changeFreeBonus(bonus, 2); // The AI keeps one.
			connectEverybody();
			CLinkList<TradeData> goods, nothing;
			TradeData item;
			setTradeItem(&item, TRADE_RESOURCES, bonus);
			goods.insertAtEnd(item);
			GC.getGame().implementDeal((PlayerTypes)0, (PlayerTypes)1, seller == 0 ? &goods : &nothing, seller == 0 ? &nothing : &goods);
			GC.getGame().verifyDeals();
			CHECK_EQUAL(1, player(seller).getBonusExport(bonus)); // Nothing has happened so far.
			CHECK_EQUAL(1, player(buyer).getNumAvailableBonuses(bonus));
			if (reason == LOST)
				player(seller).getCapitalCity()->changeFreeBonus(bonus, -2);
			else
			{
				const int who = reason == OBSOLETE_FOR_SELLER ? seller : buyer;
				team(who).setHasTech((TechTypes)GC.getBonusInfo(bonus).getTechObsolete(), true, (PlayerTypes)who, false, false);
			}
			GC.getGame().verifyDeals();
			CHECK_EQUAL(0, player(seller).getBonusExport(bonus));
			CHECK_EQUAL(0, player(buyer).getBonusImport(bonus));
			CHECK_EQUAL(0, player(buyer).getNumAvailableBonuses(bonus));
		}
}

// The defenses of a city only recover in turns without bombardment.
TEST(bombarded_cities_need_a_quiet_turn_to_recover)
{
	start("ERA_MEDIEVAL", 32);
	CvCity* city = player(1).getCapitalCity();
	const int rate = GC.getDefineINT("CITY_DEFENSE_DAMAGE_HEAL_RATE");
	city->changeDefenseDamage(40);
	for (const int expected : {40, 40 - rate, 40 - 2 * rate})
	{
		playTurns(1);
		CHECK_EQUAL(expected, city->getDefenseDamage());
	}
	city->changeDefenseDamage(10);
	playTurns(1);
	CHECK_EQUAL(50 - 2 * rate, city->getDefenseDamage());
}

// The Great Dam replaces the dirty power of all cities on the continent.
TEST(clean_power_is_healthier)
{
	start("ERA_MODERN", 33);
	CvCity* city = player(1).getCapitalCity();
	const BuildingTypes dam = type<BuildingTypes>("BUILDING_GREAT_DAM"), plant = type<BuildingTypes>("BUILDING_COAL_PLANT");
	city->changeFreeBonus(type<BonusTypes>("BONUS_COAL"), 1);
	city->setNumRealBuilding(plant, 1);
	CHECK(city->isPower() && city->isDirtyPower());
	const int dirty = city->getPowerBadHealth();
	CvCity* other = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && !other; i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->area() == city->area() && player(1).canFound(plot->getX(), plot->getY()))
		{
			player(1).found(plot->getX(), plot->getY());
			other = plot->getPlotCity();
		}
	}
	CHECK(other != NULL);
	other->setNumRealBuilding(dam, 1);
	CHECK(city->isPower() && !city->isDirtyPower());
	CHECK_EQUAL(dirty - GC.getDefineINT("DIRTY_POWER_HEALTH_CHANGE"), city->getPowerBadHealth());
	other->setNumRealBuilding(dam, 0);
	CHECK_EQUAL(dirty, city->getPowerBadHealth());
}

// For the rule that eliminates players who have lost too many cities.
TEST(reconquered_cities_are_not_lost)
{
	start("ERA_MEDIEVAL", 34);
	team(2).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CvPlot* plot = player(1).getCapitalCity()->plot();
	const int lost = player(1).getCitiesLost();
	plot->getPlotCity()->setPopulation(8);
	player(2).acquireCity(plot->getPlotCity(), true, false, true);
	CHECK_EQUAL((PlayerTypes)2, plot->getOwner());
	CHECK_EQUAL(lost + 1, player(1).getCitiesLost());
	player(3).acquireCity(plot->getPlotCity(), false, true, true);
	CHECK_EQUAL(lost + 1, player(1).getCitiesLost());
	CHECK_EQUAL(0, player(2).getCitiesLost()); // It wasn't theirs in the first place.
	player(1).acquireCity(plot->getPlotCity(), false, true, true);
	CHECK_EQUAL((PlayerTypes)1, plot->getOwner());
	CHECK_EQUAL(lost, player(1).getCitiesLost());
}

static int ownPlotsWith(const CvCity& city, FeatureTypes feature)
{
	int result = 0;
	for (int i = 0; i < NUM_CITY_PLOTS; i++)
		if (const CvPlot* plot = city.getCityIndexPlot(i))
			result += plot->getOwner() == city.getOwner() && plot->getFeatureType() == feature;
	return result;
}

// Some civics let people like or dislike forests and so on.
TEST(people_notice_when_features_around_their_city_change)
{
	start("ERA_MEDIEVAL", 35);
	const FeatureTypes forest = type<FeatureTypes>("FEATURE_FOREST");
	CvCity* city = player(1).getCapitalCity();
	CvPlot* plot = NULL;
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
		if (CvPlot* p = city->getCityIndexPlot(i))
			if (!p->isWater() && !p->isPeak() && p->getOwner() == 1)
				plot = p;
	CHECK(plot != NULL);
	plot->setFeatureType(forest);
	const int good = city->getFeatureGoodHappiness(), bad = city->getFeatureBadHappiness();
	const int forests = ownPlotsWith(*city, forest), before = player(1).getFeatureHappiness(forest);
	CHECK_EQUAL(0, before);
	player(1).changeFeatureHappiness(forest, -1);
	CHECK_EQUAL(good, city->getFeatureGoodHappiness());
	CHECK_EQUAL(bad - forests, city->getFeatureBadHappiness());
	plot->setFeatureType(NO_FEATURE);
	CHECK_EQUAL(bad - forests + 1, city->getFeatureBadHappiness());
	plot->setFeatureType(forest);
	player(1).changeFeatureHappiness(forest, 3);
	CHECK_EQUAL(bad, city->getFeatureBadHappiness());
	CHECK_EQUAL(good + 2 * forests, city->getFeatureGoodHappiness());
}

// Technologies cost more for a team with more members. What is already known stays the same share of it.
TEST(allies_keep_their_share_of_unfinished_research)
{
	start("ERA_MEDIEVAL", 36);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
	{
		const TechTypes tech = (TechTypes)i;
		for (int j = 0; j < 2; j++)
			if (!team(j).isHasTech(tech))
				team(j).setResearchProgress(tech, 0, (PlayerTypes)j);
	}
	TechTypes tech = NO_TECH;
	for (int i = 0; i < GC.getNumTechInfos() && tech == NO_TECH; i++)
		if (player(0).canResearch((TechTypes)i) && !team(1).isHasTech((TechTypes)i))
			tech = (TechTypes)i;
	CHECK(tech != NO_TECH);
	const int cost = team(0).getResearchCost(tech);
	team(0).setResearchProgress(tech, cost / 2, (PlayerTypes)0);
	team(0).addTeam((TeamTypes)1);
	CHECK_EQUAL(2, team(0).getNumMembers());
	CHECK(!team(0).isHasTech(tech));
	const int newCost = team(0).getResearchCost(tech), progress = team(0).getResearchProgress(tech);
	CHECK(newCost > cost);
	CHECK(abs(progress - newCost / 2) <= newCost / 50);
}

// Customs houses and the like raise the income from trade immediately.
TEST(trade_bonuses_apply_immediately)
{
	start("ERA_RENAISSANCE", 37);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).setOpenBorders((TeamTypes)j, true), team(j).setOpenBorders((TeamTypes)i, true);
	connectEverybody();
	int more = 0;
	for (int i = 0; i < 4; i++)
	{
		CvCity* city = player(i).getCapitalCity();
		player(i).updateTradeRoutes();
		const int before = city->getTradeYield(YIELD_COMMERCE);
		city->changeForeignTradeRouteModifier(500);
		const int after = city->getTradeYield(YIELD_COMMERCE);
		more += after > before;
		player(i).updateTradeRoutes();
		CHECK_EQUAL(city->getTradeYield(YIELD_COMMERCE), after);
	}
	CHECK_USUAL(more > 0);
}

struct Access : CvUnit
{
	static void fight(CvUnit& unit, CvUnit& interceptor, CvPlot& plot, CvAirMissionDefinition& battle) { (unit.*&Access::resolveAirCombat)(&interceptor, &plot, battle); }
};

// Two fighters fight until one of them is shot down. The other one learns from that, and the screen shows the right damage.
TEST(fighters_learn_from_their_victories)
{
	start("ERA_MODERN", 38);
	team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	CvPlot* ours = player(0).getCapitalCity()->plot();
	CvPlot* theirs = player(1).getCapitalCity()->plot();
	const UnitTypes fighter = type<UnitTypes>("UNIT_FIGHTER");
	int won = 0;
	for (int i = 0; i < 300; i++)
	{
		CvUnit* unit = player(0).initUnit(fighter, ours->getX(), ours->getY());
		CvUnit* enemy = player(1).initUnit(fighter, theirs->getX(), theirs->getY());
		unit->setExperience(0);
		enemy->setExperience(0);
		CvAirMissionDefinition battle;
		Access::fight(*unit, *enemy, *theirs, battle);
		CHECK(unit->isDead() != enemy->isDead());
		CHECK_EQUAL(unit->getDamage(), std::min(100, battle.getDamage(BATTLE_UNIT_ATTACKER)));
		CHECK_EQUAL(enemy->getDamage(), std::min(100, battle.getDamage(BATTLE_UNIT_DEFENDER)));
		CHECK_EQUAL(enemy->isDead(), unit->getExperience() > 0);
		CHECK_EQUAL(unit->isDead(), enemy->getExperience() > 0);
		won += enemy->isDead();
		unit->kill(false);
		enemy->kill(false);
	}
	CHECK(won > 90 && won < 210);
}
