#include "Testing.h"

// Units get what the texts of their promotions promise.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }
static CvTeamAI& team(int i) { return GET_TEAM((TeamTypes)i); }

// Flat land without anything on it. The land from x = 10 on belongs to the second player, and further north to nobody.
static void start(bool war, const char* speed = "GAMESPEED_NORMAL")
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	GC.getInitCore().setGameSpeed(type<GameSpeedTypes>(speed));
	player(0).found(3, 3);
	player(1).found(16, 3);
	team(0).meet((TeamTypes)1, false);
	if (war)
		team(0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	for (int i = 0; i < GC.getMap().numPlots(); i++)
	{
		CvPlot* plot = GC.getMap().plotByIndex(i);
		if (!plot->isCity())
			plot->setOwner(plot->getY() > 10 ? NO_PLAYER : (PlayerTypes)(plot->getX() >= 10), false, false);
		plot->setRevealed((TeamTypes)0, true, false, NO_TEAM, false);
	}
}

static CvPlot* plotAt(int x, int y) { return GC.getMap().plot(x, y); }

static CvUnit* create(int owner, const char* unit, int x, int y, const std::vector<const char*>& promotions = {})
{
	CvUnit* created = player(owner).initUnit(type<UnitTypes>(unit), x, y);
	for (const char* promotion : promotions)
		created->setHasPromotion(type<PromotionTypes>((std::string("PROMOTION_") + promotion).c_str()), true);
	return created;
}

// How much a unit heals in one turn
static int healed(CvUnit* unit, bool moved = false)
{
	unit->setDamage(80, NO_PLAYER);
	unit->setMoves(moved ? GC.getMOVE_DENOMINATOR() : 0);
	unit->doTurn();
	return 80 - unit->getDamage();
}

TEST(units_heal_faster_where_their_promotions_say_so)
{
	start(true);
	enum { OURS, NEUTRAL, ENEMY };
	const struct { int x, y, usual; } lands[] = {{6, 6, 15}, {6, 14, 10}, {12, 6, 5}};
	const struct { const char* name; int land; } promotions[] = {{"WOODSMAN1", OURS}, {"WOODSMAN2", NEUTRAL}, {"COMBAT4", NEUTRAL}, {"WOODSMAN3", ENEMY}, {"COMBAT5", ENEMY}};
	for (int land = OURS; land <= ENEMY; land++)
	{
		const auto &place = lands[land];
		CvUnit* usual = create(0, "UNIT_AXEMAN", place.x, place.y);
		CHECK_EQUAL(place.usual, healed(usual));
		CHECK_EQUAL(0, healed(usual, true));
		usual->kill(false);
		for (const auto &promotion : promotions)
		{
			CvUnit* unit = create(0, "UNIT_AXEMAN", place.x, place.y, {promotion.name});
			CHECK_EQUAL(place.usual + (promotion.land == land ? 10 : 0), healed(unit));
			unit->kill(false);
		}
		// March: heals in spite of moving
		CvUnit* marching = create(0, "UNIT_AXEMAN", place.x, place.y, {"MARCH"});
		CHECK_EQUAL(place.usual, healed(marching));
		CHECK_EQUAL(place.usual, healed(marching, true));
		marching->kill(false);
	}
}

TEST(only_the_best_medic_heals_the_units_next_to_him)
{
	start(true);
	CvUnit* patient = create(0, "UNIT_AXEMAN", 6, 6);
	CvUnit* first = create(0, "UNIT_AXEMAN", 6, 6, {"MEDIC1"});
	CHECK_EQUAL(20, healed(patient));
	CHECK_EQUAL(20, healed(first));
	CvUnit* second = create(0, "UNIT_AXEMAN", 6, 6, {"MEDIC1", "MEDIC2", "MEDIC3"});
	CHECK_EQUAL(35, healed(patient));
	CHECK_EQUAL(35, healed(first));
	create(1, "UNIT_AXEMAN", 12, 6, {"MEDIC1"});
	second->setXY(7, 6);
	CHECK_EQUAL(20, healed(patient));
}

TEST(shown_healing_time_is_right_at_every_speed)
{
	for (const char* speed : {"GAMESPEED_MARATHON", "GAMESPEED_EPIC", "GAMESPEED_NORMAL", "GAMESPEED_QUICK", "GAMESPEED_ONLINE"})
	{
		start(true, speed);
		const int places[][2] = {{6, 6}, {6, 14}, {12, 6}, {3, 3}};
		for (const auto &place : places)
			for (const char* promotion : {"COMBAT4", "COMBAT5", "WOODSMAN1"})
				for (int damage : {1, 33, 99})
				{
					CvUnit* unit = create(0, "UNIT_AXEMAN", place[0], place[1], {promotion});
					unit->setDamage(damage, NO_PLAYER);
					const int shown = unit->healTurns(unit->plot());
					int turns = 0;
					for (; unit->getDamage() > 0 && turns < 200; turns++)
						unit->doTurn();
					CHECK_EQUAL(turns, shown);
					unit->kill(false);
				}
	}
}

// All bonuses of the defender minus those of the attacker, in percent
static int defence(const CvUnit* defender, const CvUnit* attacker)
{
	CombatDetails details;
	defender->maxCombatStr(defender->plot(), attacker, &details);
	return details.iModifierTotal;
}

TEST(hills_and_forests_help_units_with_the_right_promotions)
{
	const struct { const char* promotion; const char* place; int attack, defence; } promises[] = {
		{"GUERILLA1", "HILLS", 10, 10}, {"GUERILLA2", "HILLS", 10, 10}, {"GUERILLA3", "HILLS", 10, 10}, {"CITY_RAIDER2", "HILLS", 25, 0},
		{"WOODSMAN1", "FEATURE_FOREST", 10, 10}, {"WOODSMAN2", "FEATURE_JUNGLE", 10, 10}, {"WOODSMAN3", "FEATURE_FOREST", 10, 10}};
	for (const auto &promise : promises)
		for (const char* place : {"HILLS", "FEATURE_FOREST", "FEATURE_JUNGLE", "NOTHING"})
		{
			start(true);
			CvPlot* plot = plotAt(6, 14);
			const std::string name = place;
			if (name == "HILLS")
				plot->setPlotType(PLOT_HILLS, false, false);
			else if (name != "NOTHING")
				plot->setFeatureType(type<FeatureTypes>(place));
			const bool wood = std::string(promise.place) != "HILLS";
			const bool right = wood ? name.compare(0, 7, "FEATURE") == 0 : name == "HILLS";
			CvUnit* defender = create(1, "UNIT_AXEMAN", 6, 14);
			const CvUnit* attacker = create(0, "UNIT_AXEMAN", 5, 14);
			const int usual = defence(defender, attacker);
			const CvUnit* trained = create(0, "UNIT_AXEMAN", 5, 14, {promise.promotion});
			CHECK_EQUAL(usual - (right ? promise.attack : 0), defence(defender, trained));
			CHECK_EQUAL(attacker->maxCombatStr(NULL, NULL), trained->maxCombatStr(NULL, NULL));
			defender->setHasPromotion(type<PromotionTypes>((std::string("PROMOTION_") + promise.promotion).c_str()), true);
			CHECK_EQUAL(usual + (right ? promise.defence : 0), defence(defender, attacker));
		}
}

TEST(sentries_see_one_plot_farther)
{
	start(false);
	int seen[2];
	for (int sentry = 0; sentry < 2; sentry++)
	{
		CvUnit* unit = sentry ? create(0, "UNIT_HORSE_ARCHER", 10, 16, {"SENTRY"}) : create(0, "UNIT_HORSE_ARCHER", 10, 16);
		seen[sentry] = 0;
		for (int i = 0; i < GC.getMap().numPlots(); i++)
		{
			const CvPlot* plot = GC.getMap().plotByIndex(i);
			seen[sentry] += plotDistance(10, 16, plot->getX(), plot->getY()) <= 4 && plot->isVisible((TeamTypes)0, false);
		}
		unit->kill(false);
	}
	CHECK_EQUAL(9, seen[0]);
	CHECK(seen[1] > seen[0]);
	CHECK(!plotAt(12, 16)->isVisible((TeamTypes)0, false));
	// A promotion that comes later, and one that is lost again
	CvUnit* unit = create(0, "UNIT_HORSE_ARCHER", 10, 16);
	unit->setHasPromotion(type<PromotionTypes>("PROMOTION_SENTRY"), true);
	CHECK(plotAt(12, 16)->isVisible((TeamTypes)0, false));
	unit->setHasPromotion(type<PromotionTypes>("PROMOTION_SENTRY"), false);
	CHECK(!plotAt(12, 16)->isVisible((TeamTypes)0, false));
	CHECK(plotAt(11, 16)->isVisible((TeamTypes)0, false));
}

TEST(mobility_and_commandos)
{
	start(true);
	const int one = GC.getMOVE_DENOMINATOR();
	CvPlot *flat = plotAt(12, 14), *forest = plotAt(13, 14), *hill = plotAt(12, 15), *both = plotAt(13, 15);
	forest->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
	both->setFeatureType(type<FeatureTypes>("FEATURE_FOREST"));
	hill->setPlotType(PLOT_HILLS, false, false);
	both->setPlotType(PLOT_HILLS, false, false);
	const CvUnit *usual = create(0, "UNIT_CAVALRY", 12, 14), *mobile = create(0, "UNIT_CAVALRY", 12, 14, {"MOBILITY"});
	CHECK_EQUAL(2, usual->baseMoves());
	CHECK_EQUAL(2 * one, forest->movementCost(usual, flat));
	CHECK_EQUAL(one, forest->movementCost(mobile, flat));
	CHECK_EQUAL(2 * one, hill->movementCost(usual, flat));
	CHECK_EQUAL(one, hill->movementCost(mobile, flat));
	CHECK_EQUAL(2 * one, both->movementCost(mobile, flat)); // 3 becomes 2
	CHECK_EQUAL(one, plotAt(11, 14)->movementCost(mobile, flat)); // never less than 1

	// Roads of the enemy
	CvPlot *from = plotAt(12, 6), *to = plotAt(13, 6);
	from->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	to->setRouteType(type<RouteTypes>("ROUTE_ROAD"), true);
	const CvUnit *stranger = create(0, "UNIT_CAVALRY", 12, 6), *commando = create(0, "UNIT_CAVALRY", 12, 6, {"COMMANDO"}), *owner = create(1, "UNIT_CAVALRY", 12, 8);
	CHECK_EQUAL(one, to->movementCost(stranger, from));
	CHECK(to->movementCost(commando, from) < one);
	CHECK_EQUAL(to->movementCost(owner, from), to->movementCost(commando, from));
}

TEST(blitz_allows_several_attacks_in_one_turn)
{
	for (const bool blitz : {false, true})
	{
		start(true);
		CvUnit* attacker = blitz ? create(0, "UNIT_MODERN_ARMOR", 6, 14, {"BLITZ"}) : create(0, "UNIT_MODERN_ARMOR", 6, 14);
		attacker->setMadeAttack(false);
		CvUnit* enemy = create(1, "UNIT_WARRIOR", 7, 14);
		CHECK(attacker->canMoveInto(enemy->plot(), true));
		attacker->setMadeAttack(true);
		CHECK_EQUAL(blitz || GC.getUnitInfo(attacker->getUnitType()).getFreePromotions(type<PromotionTypes>("PROMOTION_BLITZ")), attacker->canMoveInto(enemy->plot(), true));
		CvUnit* horses = blitz ? create(0, "UNIT_CAVALRY", 6, 13, {"BLITZ"}) : create(0, "UNIT_CAVALRY", 6, 13);
		horses->setMadeAttack(true);
		CHECK_EQUAL(blitz, horses->canMoveInto(enemy->plot(), true));
	}
}

TEST(planes_with_promotions_fly_farther_and_catch_more)
{
	start(true);
	const CvUnit *usual = create(0, "UNIT_FIGHTER", 3, 3), *trained = create(0, "UNIT_FIGHTER", 3, 3, {"RANGE1", "RANGE2", "INTERCEPTION1", "INTERCEPTION2", "ACE"});
	CHECK_EQUAL(usual->airRange() + 2, trained->airRange());
	CHECK_EQUAL(usual->maxInterceptionProbability() + 30, trained->maxInterceptionProbability());
	CHECK_EQUAL(usual->evasionProbability() + 25, trained->evasionProbability());
}

// Withdrawal, interception and evasion have limits. A knight can go over the limit by an upgrade, but still learns everything else.
TEST(units_over_a_limit_still_get_other_promotions)
{
	start(false);
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		team(0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
	CvUnit* knight = create(0, "UNIT_KNIGHT", 5, 5, {"FLANKING1", "FLANKING2", "TACTICS"});
	CvUnit* cavalry = create(0, "UNIT_CAVALRY", 5, 5);
	cavalry->convert(knight);
	const int limit = GC.getDefineINT("MAX_WITHDRAWAL_PROBABILITY");
	CHECK(GC.getUnitInfo(cavalry->getUnitType()).getWithdrawalProbability() + cavalry->getExtraWithdrawal() > limit);
	CHECK(cavalry->canAcquirePromotion(type<PromotionTypes>("PROMOTION_COMBAT1")));

	// Whatever a new unit can learn, except what goes over a limit, the others can learn, too.
	const CvUnit* fresh = create(0, "UNIT_CAVALRY", 5, 5, {"COMBAT1", "COMBAT2", "COMBAT3"});
	for (const char* promotion : {"PROMOTION_COMBAT1", "PROMOTION_COMBAT2", "PROMOTION_COMBAT3"})
		cavalry->setHasPromotion(type<PromotionTypes>(promotion), true);
	int allowed = 0;
	for (int i = 0; i < GC.getNumPromotionInfos(); i++)
	{
		const CvPromotionInfo& info = GC.getPromotionInfo((PromotionTypes)i);
		if (cavalry->isHasPromotion((PromotionTypes)i) || !fresh->canAcquirePromotion((PromotionTypes)i))
			continue;
		CHECK_EQUAL(info.getWithdrawalChange() <= 0, cavalry->canAcquirePromotion((PromotionTypes)i));
		allowed += cavalry->canAcquirePromotion((PromotionTypes)i);
	}
	CHECK(allowed >= 3);

	// The limits themselves stay: 40% + 30% + 20% are just possible, but nothing on top.
	CvUnit* numidian = create(0, "UNIT_CARTHAGE_NUMIDIAN_CAVALRY", 5, 5, {"FLANKING1"});
	CHECK(numidian->isPromotionValid(type<PromotionTypes>("PROMOTION_FLANKING2")));
	numidian->setHasPromotion(type<PromotionTypes>("PROMOTION_FLANKING2"), true);
	CHECK(!numidian->isPromotionValid(type<PromotionTypes>("PROMOTION_TACTICS")));
	CvUnit* stealth = create(0, "UNIT_STEALTH_BOMBER", 3, 3);
	CHECK(stealth->isPromotionValid(type<PromotionTypes>("PROMOTION_ACE")));
	stealth->changeExtraEvasion(20);
	CHECK(!stealth->isPromotionValid(type<PromotionTypes>("PROMOTION_ACE")));
	stealth->changeExtraEvasion(30);
	CHECK(stealth->isPromotionValid(type<PromotionTypes>("PROMOTION_COMBAT1")));
	CvUnit* sam = create(0, "UNIT_MOBILE_SAM", 5, 5);
	sam->changeExtraIntercept(50);
	CHECK(!sam->isPromotionValid(type<PromotionTypes>("PROMOTION_INTERCEPTION1")));
	sam->changeExtraIntercept(10);
	CHECK(sam->isPromotionValid(type<PromotionTypes>("PROMOTION_DRILL1")) || sam->isPromotionValid(type<PromotionTypes>("PROMOTION_COMBAT1")));
}
