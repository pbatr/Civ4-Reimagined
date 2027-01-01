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
	allowForeignTrade();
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

static void happen(CvPlayer& player, const char* triggerName, const char* eventName)
{
	const EventTypes event = type<EventTypes>(eventName);
	EventTriggeredData* data = player.addEventTriggered();
	data->m_eTrigger = type<EventTriggerTypes>(triggerName);
	data->m_ePlayer = player.getID();
	data->m_iTurn = GC.getGame().getGameTurn();
	// New data contains whatever was in the memory before.
	data->m_eOtherPlayer = NO_PLAYER;
	data->m_iCityId = data->m_iOtherPlayerCityId = data->m_iUnitId = -1;
	data->m_iPlotX = data->m_iPlotY = INVALID_PLOT_COORD;
	data->m_eReligion = NO_RELIGION;
	data->m_eCorporation = NO_CORPORATION;
	data->m_eBuilding = NO_BUILDING;
	player.changeGold(-player.getEventCost(event, NO_PLAYER, false));
	CHECK(player.canDoEvent(event, *data));
	player.applyEvent(event, data->getID());
}

// A better forge helps the units that are there already and all later ones, but only those of the right kind.
TEST(events_promote_existing_and_later_units)
{
	start("ERA_CLASSICAL", 39);
	CvPlayer& owner = player(1);
	CvCity* city = owner.getCapitalCity();
	const PromotionTypes shock = type<PromotionTypes>("PROMOTION_SHOCK");
	const auto create = [&](int who, const char* unit) { return player(who).initUnit(type<UnitTypes>(unit), city->getX(), city->getY()); };
	CvUnit* axeman = create(1, "UNIT_AXEMAN");
	CvUnit* spearman = create(1, "UNIT_SPEARMAN");
	CHECK(!axeman->isHasPromotion(shock));
	happen(owner, "EVENTTRIGGER_AXE_HAFT", "EVENT_AXE_HAFT_1");
	CHECK(axeman->isHasPromotion(shock));
	CHECK(!spearman->isHasPromotion(shock));
	CHECK(create(1, "UNIT_AXEMAN")->isHasPromotion(shock));
	CHECK(!create(1, "UNIT_SPEARMAN")->isHasPromotion(shock));
	CHECK(!create(2, "UNIT_AXEMAN")->isHasPromotion(shock));
}

// Better coal makes dry docks healthier, in all cities of the player and nowhere else.
TEST(events_make_buildings_healthier)
{
	start("ERA_INDUSTRIAL", 40);
	const BuildingTypes dock = type<BuildingTypes>("BUILDING_DRYDOCK");
	CvPlayer& owner = player(1);
	int with[2], without[2];
	team(1).setHasTech(type<TechTypes>("TECH_STEEL"), true, (PlayerTypes)1, false, false); // The event needs it.
	const auto measure = [&](int i)
	{
		for (int present = 0; present < 2; present++)
		{
			for (int who : {1, 2})
				player(who).getCapitalCity()->setNumRealBuilding(dock, present);
			(present ? with : without)[i] = owner.getCapitalCity()->goodHealth() - owner.getCapitalCity()->badHealth();
		}
	};
	measure(0);
	const int other = player(2).getCapitalCity()->goodHealth() - player(2).getCapitalCity()->badHealth();
	happen(owner, "EVENTTRIGGER_BETTER_COAL", "EVENT_BETTER_COAL_2");
	CHECK_EQUAL(other, player(2).getCapitalCity()->goodHealth() - player(2).getCapitalCity()->badHealth());
	CHECK_EQUAL(with[0] + 1, owner.getCapitalCity()->goodHealth() - owner.getCapitalCity()->badHealth()); // at once
	measure(1);
	CHECK_EQUAL(without[0], without[1]);
	CHECK_EQUAL(with[0] + 1, with[1]);
}

TEST(a_marathon_starts_a_golden_age)
{
	start("ERA_CLASSICAL", 41);
	CvPlayer& owner = player(1);
	const int before = owner.getGoldenAgeTurns();
	happen(owner, "EVENTTRIGGER_MARATHON", "EVENT_MARATHON_1");
	CHECK_EQUAL(before + owner.getGoldenAgeLength(), owner.getGoldenAgeTurns());
	CHECK(owner.isGoldenAge());
}

// The AI remembers how the player has answered, and about whom it was.
TEST(leaders_remember_every_answer)
{
	struct Case { DiploEventTypes event; MemoryTypes memory; int times; } cases[] = {
		{DIPLOEVENT_GIVE_HELP, MEMORY_GIVE_HELP, 1}, {DIPLOEVENT_REFUSED_HELP, MEMORY_REFUSED_HELP, 1},
		{DIPLOEVENT_ACCEPT_DEMAND, MEMORY_ACCEPT_DEMAND, 1}, {DIPLOEVENT_REJECTED_DEMAND, MEMORY_REJECTED_DEMAND, 1},
		{DIPLOEVENT_CONVERT, MEMORY_ACCEPTED_RELIGION, 1}, {DIPLOEVENT_NO_CONVERT, MEMORY_DENIED_RELIGION, 1},
		{DIPLOEVENT_REVOLUTION, MEMORY_ACCEPTED_CIVIC, 1}, {DIPLOEVENT_NO_REVOLUTION, MEMORY_DENIED_CIVIC, 1},
		{DIPLOEVENT_JOIN_WAR, MEMORY_ACCEPTED_JOIN_WAR, 1}, {DIPLOEVENT_STOP_TRADING, MEMORY_ACCEPTED_STOP_TRADING, 1},
		{DIPLOEVENT_NO_STOP_TRADING, MEMORY_DENIED_STOP_TRADING, 2}, {DIPLOEVENT_ASK_HELP, MEMORY_MADE_DEMAND_RECENT, 1},
		{DIPLOEVENT_MADE_DEMAND, MEMORY_MADE_DEMAND, 1}};
	start("ERA_RENAISSANCE", 42);
	const auto memories = [](int who, int about)
	{
		std::vector<int> result;
		for (int i = 0; i < NUM_MEMORY_TYPES; i++)
			result.push_back(player(who).AI_getMemoryCount((PlayerTypes)about, (MemoryTypes)i));
		return result;
	};
	for (const Case& entry : cases)
	{
		const bool rival = entry.event == DIPLOEVENT_JOIN_WAR || entry.event == DIPLOEVENT_STOP_TRADING;
		std::vector<int> ours = memories(1, 0), theirs = memories(2, 1);
		player(1).handleDiploEvent(entry.event, (PlayerTypes)0, rival ? 2 : -1, -1);
		ours[entry.memory] += entry.times;
		if (entry.event == DIPLOEVENT_MADE_DEMAND)
			ours[MEMORY_MADE_DEMAND_RECENT]++;
		if (rival)
			theirs[entry.event == DIPLOEVENT_JOIN_WAR ? MEMORY_HIRED_WAR_ALLY : MEMORY_HIRED_TRADE_EMBARGO]++;
		std::vector<int> oursNow = memories(1, 0), theirsNow = memories(2, 1);
		oursNow[MEMORY_DECLARED_WAR_ON_FRIEND] = ours[MEMORY_DECLARED_WAR_ON_FRIEND]; // if the AI likes the rival
		for (int i = 0; i < NUM_MEMORY_TYPES; i++)
			if (ours[i] != oursNow[i] || theirs[i] != theirsNow[i])
				failTest(__FILE__, __LINE__, "Answer " + std::to_string(entry.event) + ", memory " + std::to_string(i) + ": " + std::to_string(oursNow[i]) + " instead of " + std::to_string(ours[i])
					+ ", rival " + std::to_string(theirsNow[i]) + " instead of " + std::to_string(theirs[i]));
	}
	CHECK(team(0).isAtWar((TeamTypes)2)); // joined the war
}

// Wood from foreign forests is worth less.
TEST(foreign_forests_give_less)
{
	start("ERA_MEDIEVAL", 43);
	CvCity* city = player(1).getCapitalCity();
	const BuildTypes chop = type<BuildTypes>("BUILD_REMOVE_FOREST");
	int checked = 0;
	for (int i = 1; i < NUM_CITY_PLOTS; i++)
	{
		CvPlot* plot = plotCity(city->getX(), city->getY(), i);
		if (!plot || plot->isWater() || plot->isCity())
			continue;
		plot->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
		plot->setOwner((PlayerTypes)1, false, false);
		CvCity* receiver = city;
		const int own = plot->getFeatureProduction(chop, (TeamTypes)1, &receiver);
		plot->setOwner((PlayerTypes)2, false, false);
		receiver = city;
		const int foreign = plot->getFeatureProduction(chop, (TeamTypes)1, &receiver);
		CHECK(own > 0);
		CHECK_EQUAL(own * GC.getDefineINT("DIFFERENT_TEAM_FEATURE_PRODUCTION_PERCENT") / 100, foreign);
		checked++;
	}
	CHECK(checked > 0);
}

struct Production : CvCity { static void check(CvCity& city) { (city.*&Production::doCheckProduction)(); } };

// The last missionary that is allowed arrives from elsewhere: the work on another one turns into gold, once.
TEST(units_that_are_not_allowed_anymore_turn_into_gold_once)
{
	start("ERA_MEDIEVAL", 47);
	const UnitTypes missionary = type<UnitTypes>("UNIT_JEWISH_MISSIONARY");
	const UnitClassTypes kind = (UnitClassTypes)GC.getUnitInfo(missionary).getUnitClassType();
	CvCity* city = player(1).getCapitalCity();
	city->setUnitProduction(missionary, 30);
	const int gold = player(1).getGold();
	while (player(1).getUnitClassCount(kind) < GC.getUnitClassInfo(kind).getMaxPlayerInstances())
	{
		Production::check(*city);
		CHECK_EQUAL(30, city->getUnitProduction(missionary));
		player(1).initUnit(missionary, city->getX(), city->getY());
	}
	CHECK_EQUAL(gold, player(1).getGold());
	for (int i = 0; i < 2; i++)
	{
		Production::check(*city);
		CHECK_EQUAL(0, city->getUnitProduction(missionary));
		CHECK_EQUAL(gold + 30 * GC.getDefineINT("MAXED_UNIT_GOLD_PERCENT") / 100, player(1).getGold());
	}
}

// Somebody else finishes the project first: the work turns into gold, once.
TEST(lost_projects_turn_into_gold_once)
{
	start("ERA_MODERN", 44);
	ProjectTypes project = NO_PROJECT;
	for (int i = 0; i < GC.getNumProjectInfos() && project == NO_PROJECT; i++)
		if (GC.getProjectInfo((ProjectTypes)i).getMaxGlobalInstances() == 1 && GC.getGame().getProjectCreatedCount((ProjectTypes)i) == 0)
			project = (ProjectTypes)i;
	CHECK(project != NO_PROJECT);
	CvCity* city = player(1).getCapitalCity();
	city->setProjectProduction(project, 300);
	const int gold = player(1).getGold();
	Production::check(*city);
	CHECK_EQUAL(300, city->getProjectProduction(project)); // still possible
	CHECK_EQUAL(gold, player(1).getGold());
	team(2).changeProjectCount(project, 1);
	for (int i = 0; i < 2; i++)
	{
		Production::check(*city);
		CHECK_EQUAL(0, city->getProjectProduction(project));
		CHECK_EQUAL(gold + 300 * GC.getDefineINT("MAXED_PROJECT_GOLD_PERCENT") / 100, player(1).getGold());
	}
}

// Two masters form a permanent alliance: their vassals serve both, and a vassal that had capitulated still has.
TEST(vassals_follow_their_master_into_an_alliance)
{
	for (const int first : {0, 1})
	{
		start("ERA_RENAISSANCE", 45);
		team(2).setVassal((TeamTypes)0, true, true);
		team(3).setVassal((TeamTypes)1, true, false);
		team(first).addTeam((TeamTypes)(1 - first));
		CHECK_EQUAL(player(0).getTeam(), player(1).getTeam());
		CHECK(team(2).isVassal(player(0).getTeam()));
		CHECK(team(3).isVassal(player(0).getTeam()));
		CHECK(team(2).isCapitulated());
		CHECK(!team(3).isCapitulated());
		checkTotals("after the alliance");
	}
}

// The Great Lighthouse gives every coastal city another trade route at once, and takes it away again.
TEST(coastal_cities_get_more_trade_routes_at_once)
{
	startGame("ERA_CLASSICAL", 46, ISLANDS);
	playTurns(4);
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).meet((TeamTypes)j, false);
	CvPlayer& owner = player(1);
	CvCity* city = NULL; // on the coast, unlike the capitals
	for (int i = 0; i < GC.getMap().numPlots() && !city; i++)
	{
		const CvPlot* plot = GC.getMap().plotByIndex(i);
		if (plot->area() == owner.getCapitalCity()->area() && plot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && owner.canFound(plot->getX(), plot->getY()))
		{
			owner.found(plot->getX(), plot->getY());
			city = plot->getPlotCity();
		}
	}
	CHECK(city != NULL);
	connectEverybody();
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < i; j++)
			team(i).setOpenBorders((TeamTypes)j, true), team(j).setOpenBorders((TeamTypes)i, true);
	owner.updateTradeRoutes();
	CHECK(city->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()));
	const int inland = owner.getCapitalCity()->getTradeRoutes();
	const auto used = [&]
	{
		int result = 0;
		for (int i = 0; i < city->getTradeRoutes(); i++)
			result += city->getTradeCity(i) != NULL;
		return result;
	};
	const int possible = city->getTradeRoutes(), routes = used(), income = city->getTradeYield(YIELD_COMMERCE);
	owner.changeCoastalTradeRoutes(1);
	CHECK_EQUAL(possible + 1, city->getTradeRoutes());
	CHECK_EQUAL(inland, owner.getCapitalCity()->getTradeRoutes());
	CHECK_USUAL(used() == routes + 1);
	CHECK_USUAL(city->getTradeYield(YIELD_COMMERCE) > income);
	const int incomeWith = city->getTradeYield(YIELD_COMMERCE);
	owner.updateTradeRoutes();
	CHECK_EQUAL(incomeWith, city->getTradeYield(YIELD_COMMERCE));
	owner.changeCoastalTradeRoutes(-1);
	CHECK_EQUAL(income, city->getTradeYield(YIELD_COMMERCE));
}

// Everything a continent knows about its plots, units and cities
static std::vector<std::string> describeArea(const CvArea& area)
{
	std::vector<std::string> values;
	const auto add = [&](const char* name, int who, int what, int value)
	{
		if (value)
			values.push_back(std::string(name) + " " + std::to_string(who) + "/" + std::to_string(what) + ": " + std::to_string(value));
	};
	add("plots", 0, 0, area.getNumTiles());
	add("owned plots", 0, 0, area.getNumOwnedTiles());
	add("rivers", 0, 0, area.getNumRiverEdges());
	add("cities", 0, 0, area.getNumCities());
	add("units", 0, 0, area.getNumUnits());
	add("population", 0, 0, area.getTotalPopulation());
	add("starts", 0, 0, area.getNumStartingPlots());
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		add("resources", 0, i, area.getNumBonuses((BonusTypes)i));
	for (int i = 0; i < GC.getNumImprovementInfos(); i++)
		add("improvements", 0, i, area.getNumImprovements((ImprovementTypes)i));
	for (int i = 0; i < MAX_TEAMS; i++)
	{
		const TeamTypes team = (TeamTypes)i;
		add("revealed", i, 0, area.getNumRevealedTiles(team));
		add("clean power", i, 0, area.getCleanPowerCount(team));
		add("obstacles", i, 0, area.getBorderObstacleCount(team));
	}
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		const PlayerTypes player = (PlayerTypes)i;
		add("units of a player", i, 0, area.getUnitsPerPlayer(player));
		add("animals", i, 0, area.getAnimalsPerPlayer(player));
		add("cities of a player", i, 0, area.getCitiesPerPlayer(player));
		add("population of a player", i, 0, area.getPopulationPerPlayer(player));
		add("health", i, 0, area.getBuildingGoodHealth(player));
		add("sickness", i, 0, area.getBuildingBadHealth(player));
		add("happiness", i, 0, area.getBuildingHappiness(player));
		add("specialists", i, 0, area.getFreeSpecialist(player));
		add("distance costs", i, 0, area.getDistanceMaintenanceModifier(player));
		add("corporation costs", i, 0, area.getCorporationMaintenanceModifier(player));
		add("power", i, 0, area.getPower(player));
		for (int k = 0; k < GC.getNumBuildingInfos(); k++)
			add("free buildings", i, k, area.getFreeBuildingCount(player, (BuildingTypes)k));
		for (int k = 0; k < NUM_YIELD_TYPES; k++)
		{
			add("yields", i, k, area.getYieldRateModifier(player, (YieldTypes)k));
			add("trade", i, k, area.getTradeYieldModifier(player, (YieldTypes)k));
		}
		for (int k = 0; k < NUM_UNITAI_TYPES; k++)
		{
			add("roles", i, k, area.getNumAIUnits(player, (UnitAITypes)k));
			add("roles in production", i, k, area.getNumTrainAIUnits(player, (UnitAITypes)k));
		}
	}
	return values;
}

static void recalculateContinents(const char* era)
{
	start(era, 6);
	CvMap& map = GC.getMap();
	for (int i = 0; i < GC.getNumBuildingInfos(); i++)
	{
		const CvBuildingInfo& building = GC.getBuildingInfo((BuildingTypes)i);
		bool area = building.getAreaHealth() || building.getAreaHappiness() || building.getAreaFreeSpecialist() || building.isAreaCleanPower() || building.isAreaBorderObstacle() || building.getAreaDistanceMaintenanceModifier()
			|| building.getAreaCorporationMaintenanceModifier() || building.getAreaFreeBuildingClass() != NO_BUILDINGCLASS;
		for (int k = 0; k < NUM_YIELD_TYPES; k++)
			area = area || building.getAreaYieldModifier(k) || building.getAreaTradeYieldModifier(k);
		if (area)
			player(i % 4).getCapitalCity()->setNumRealBuilding((BuildingTypes)i, 1);
	}
	std::map<const CvPlot*, std::vector<std::string>> before;
	for (int i = 0; i < map.numPlots(); i++)
		before[map.plotByIndex(i)] = describeArea(*map.plotByIndex(i)->area());
	map.recalculateAreas();
	int different = 0;
	for (int i = 0; i < map.numPlots() && !different; i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		const std::vector<std::string> now = describeArea(*plot->area());
		for (const std::string& value : before[plot])
			if (std::find(now.begin(), now.end(), value) == now.end() && different++ < 10)
				failTest(__FILE__, __LINE__, "lost by the continent: " + value);
		for (const std::string& value : now)
			if (std::find(before[plot].begin(), before[plot].end(), value) == before[plot].end() && different++ < 10)
				failTest(__FILE__, __LINE__, "new on the continent: " + value);
	}
}

TEST(continents_keep_everything_when_they_are_recalculated)
{
	recalculateContinents("ERA_RENAISSANCE");
	recalculateContinents("ERA_MODERN"); // Some buildings are obsolete by then.
}

TEST(everything_that_ends_after_some_turns_counts_down)
{
	start("ERA_RENAISSANCE", 6);
	CvCity* city = player(1).getCapitalCity();
	struct { const char* name; void (CvCity::*change)(int); int (CvCity::*get)() const; } timers[] = {
		{"revolt", &CvCity::changeOccupationTimer, &CvCity::getOccupationTimer},
		{"hurry anger", &CvCity::changeHurryAngerTimer, &CvCity::getHurryAngerTimer},
		{"draft anger", &CvCity::changeConscriptAngerTimer, &CvCity::getConscriptAngerTimer},
		{"defiance anger", &CvCity::changeDefyResolutionAngerTimer, &CvCity::getDefyResolutionAngerTimer},
		{"happiness", &CvCity::changeHappinessTimer, &CvCity::getHappinessTimer},
		{"poisoned water", &CvCity::changeEspionageHealthCounter, &CvCity::getEspionageHealthCounter},
		{"unrest", &CvCity::changeEspionageHappinessCounter, &CvCity::getEspionageHappinessCounter},
	};
	for (const auto& timer : timers)
		(city->*timer.change)(20 - (city->*timer.get)());
	CvPlot* land = GC.getMap().plot(0, 0);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
		if (!GC.getMap().plotByIndex(i)->isOwned())
			land = GC.getMap().plotByIndex(i);
	land->setForceUnownedTimer(3);
	player(1).changeRevolutionTimer(20 - player(1).getRevolutionTimer());
	player(1).changeConversionTimer(20 - player(1).getConversionTimer());
	for (int turn = 1; turn <= 3; turn++)
	{
		playTurns(1);
		for (const auto& timer : timers)
			if ((city->*timer.get)() != 20 - turn)
				failTest(__FILE__, __LINE__, std::string(timer.name) + ": " + std::to_string((city->*timer.get)()) + " after " + std::to_string(turn) + " turns");
		CHECK_EQUAL(3 - turn, land->getForceUnownedTimer());
		CHECK_EQUAL(20 - turn, player(1).getRevolutionTimer());
		CHECK_EQUAL(20 - turn, player(1).getConversionTimer());
	}
}

TEST(a_new_capital_changes_the_commerce_of_both_cities_at_once)
{
	int civics = 0;
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
	{
		const CvCivicInfo& civic = GC.getCivicInfo((CivicTypes)i);
		bool capital = false;
		for (int k = 0; k < NUM_COMMERCE_TYPES; k++)
			capital = capital || civic.getCapitalCommerceModifier(k);
		for (int k = 0; k < NUM_YIELD_TYPES; k++)
			capital = capital || civic.getCapitalYieldModifier(k);
		if (!capital)
			continue;
		civics++;
		start("ERA_RENAISSANCE", 6);
		CvCity* old = player(1).getCapitalCity();
		const CvPlot* place = NULL;
		for (int k = 0; k < GC.getMap().numPlots() && !place; k++)
			if (player(1).canFound(GC.getMap().plotByIndex(k)->getX(), GC.getMap().plotByIndex(k)->getY()))
				place = GC.getMap().plotByIndex(k);
		CHECK(place != NULL);
		player(1).found(place->getX(), place->getY());
		CvCity* next = place->getPlotCity();
		next->setPopulation(8);
		old->setPopulation(8);
		player(1).setCivics((CivicOptionTypes)civic.getCivicOptionType(), (CivicTypes)i);
		player(1).changeExtraHappiness(20); // Absolutism helps capitals with happy people.
		player(1).setCommercePercent(COMMERCE_GOLD, 50);
		const int before = old->getCommerceRateTimes100(COMMERCE_GOLD);
		next->setNumRealBuilding((BuildingTypes)GC.getCivilizationInfo(player(1).getCivilizationType()).getCivilizationBuildings(findType("BUILDINGCLASS_PALACE")), 1);
		CHECK(next->isCapital() && !old->isCapital());
		CHECK_EQUAL(!player(1).isNoCapital(), old->getCommerceRateTimes100(COMMERCE_GOLD) < before);
		for (CvCity* city : {old, next})
		{
			std::vector<int> now, later;
			for (int k = 0; k < NUM_COMMERCE_TYPES; k++)
				now.push_back(city->getCommerceRateTimes100((CommerceTypes)k));
			city->updateCommerce();
			for (int k = 0; k < NUM_COMMERCE_TYPES; k++)
				later.push_back(city->getCommerceRateTimes100((CommerceTypes)k));
			for (int k = 0; k < NUM_COMMERCE_TYPES; k++)
				CHECK_EQUAL(later[k], now[k]);
		}
		checkTotals("after a new capital");
	}
	CHECK(civics > 0);
}

TEST(conquered_cities_keep_their_religions_and_corporations)
{
	start("ERA_MODERN", 6);
	CvCity* city = player(1).getCapitalCity();
	city->setPopulation(12);
	const CvPlot* plot = city->plot();
	const CorporationTypes corporation = (CorporationTypes)0;
	const ReligionTypes religion = (ReligionTypes)2;
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
		city->setHasCorporation((CorporationTypes)i, i == corporation, false);
	city->setHasReligion(religion, true, false);
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	player(0).acquireCity(city, true, false, false);
	city = plot->getPlotCity();
	CHECK_EQUAL(0, city->getOwner());
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
		CHECK_EQUAL(i == corporation, city->isHasCorporation((CorporationTypes)i));
	CHECK(city->isHasReligion(religion));
	checkTotals("after a conquest");
}

TEST(people_forget_wars_faster_in_peace)
{
	start("ERA_RENAISSANCE", 6);
	const int perTurn = -100 * GC.getDefineINT("WW_DECAY_RATE"), rest = GC.getDefineINT("WW_DECAY_PEACE_PERCENT");
	CHECK(perTurn > 0 && rest < 100);
	team(0).declareWar((TeamTypes)1, false, NO_WARPLAN);
	struct Access : CvTeam { static void turn(CvTeam& team) { (team.*&Access::doWarWeariness)(); } };
	team(0).setWarWeariness((TeamTypes)1, 50000);
	team(0).setWarWeariness((TeamTypes)2, 50000); // from an older war
	Access::turn(team(0));
	CHECK_EQUAL(50000 - perTurn, team(0).getWarWeariness((TeamTypes)1));
	CHECK_EQUAL((50000 - perTurn) * rest / 100, team(0).getWarWeariness((TeamTypes)2));
}

TEST(cities_that_change_sides_get_defenders)
{
	start("ERA_RENAISSANCE", 6);
	CvCity* city = player(1).getCapitalCity();
	city->setPopulation(20);
	const CvPlot* plot = city->plot();
	const int expected = GC.getDefineINT("BASE_REVOLT_FREE_UNITS") + 20 * GC.getDefineINT("REVOLT_FREE_UNITS_PERCENT") / 100;
	city->plot()->setOwner((PlayerTypes)2, true, true);
	CHECK_EQUAL(2, plot->getPlotCity()->getOwner());
	int defenders = 0;
	for (int i = 0; i < plot->getNumUnits(); i++)
	{
		const CvUnit& unit = *plot->getUnitByIndex(i);
		CHECK_EQUAL(2, unit.getOwner());
		CHECK_EQUAL(UNITAI_CITY_DEFENSE, unit.AI_getUnitAIType());
		CHECK(unit.canDefend());
		defenders++;
	}
	CHECK_EQUAL(expected, defenders);
}
