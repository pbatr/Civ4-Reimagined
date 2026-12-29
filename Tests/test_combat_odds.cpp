#include "engine/WholeGame.h"
#include <cmath>

// The odds that the player sees before an attack, compared with what happens in many fights.

struct Access : CvUnit
{
	static void fight(CvUnit& attacker, CvUnit& defender) { (attacker.*&Access::resolveCombat)(&defender, defender.plot(), false); }
};

static CvUnit* randomUnit(int player, CvPlot* plot, DomainTypes domain, bool attacker, CvRandom& random)
{
	for (;;)
	{
		const UnitTypes type = (UnitTypes)random.get(GC.getNumUnitInfos());
		const CvUnitInfo& info = GC.getUnitInfo(type);
		if (info.getDomainType() != domain || info.getCombat() == 0 || (attacker && info.isOnlyDefensive()))
			continue;
		CvUnit* unit = GET_PLAYER((PlayerTypes)player).initUnit(type, plot->getX(), plot->getY());
		for (int i = 0; i < 6; i++)
		{
			const PromotionTypes promotion = (PromotionTypes)random.get(GC.getNumPromotionInfos());
			if (unit->canAcquirePromotion(promotion))
				unit->setHasPromotion(promotion, true);
		}
		unit->setDamage(random.get(2) ? 10 * random.get(8) : 0, NO_PLAYER);
		return unit;
	}
}

static void compareOdds(DomainTypes domain, int pairs, int fights, int seed)
{
	startGame("ERA_RENAISSANCE", seed);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	CvPlot *from = NULL, *to = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && !to; i++)
	{
		from = GC.getMap().plotByIndex(i);
		CvPlot* next = plotXY(from->getX(), from->getY(), 1, 0);
		if (next && from->getNumUnits() + next->getNumUnits() == 0 && from->isWater() == (domain == DOMAIN_SEA) && next->isWater() == from->isWater() && !from->isImpassable() && !next->isImpassable())
			to = next;
	}
	CvRandom random;
	random.init(seed);
	double surprise = 0;
	for (int pair = 0; pair < pairs; pair++)
	{
		CvUnit* attacker = randomUnit(0, from, domain, true, random);
		CvUnit* defender = randomUnit(1, to, domain, false, random);
		if (defender->getDamage() >= attacker->combatLimit())
			defender->setDamage(0, NO_PLAYER); // otherwise, the attack isn't allowed
		const int attackerDamage = attacker->getDamage(), defenderDamage = defender->getDamage();
		const int odds = getCombatOdds(attacker, defender);
		int wins = 0, withdrawals = 0;
		for (int i = 0; i < fights; i++)
		{
			attacker->setCombatUnit(defender, true);
			defender->setCombatUnit(attacker, false);
			Access::fight(*attacker, *defender);
			if (defender->isDead() || (!attacker->isDead() && attacker->combatLimit() < 100 && defender->getDamage() >= attacker->combatLimit()))
				wins++;
			else if (!attacker->isDead())
				withdrawals++;
			attacker->setCombatUnit(NULL);
			defender->setCombatUnit(NULL);
			attacker->setDamage(attackerDamage, NO_PLAYER);
			defender->setDamage(defenderDamage, NO_PLAYER);
		}
		const double expected = odds / 1000.0, actual = (double)wins / fights;
		const double deviation = (actual - expected) / std::sqrt(std::max(0.01, expected * (1 - expected)) / fights);
		surprise = std::max(surprise, std::fabs(deviation));
		if (std::fabs(deviation) > 5)
			failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo(attacker->getUnitType()).getType()) + " (damage " + std::to_string(attackerDamage) + ", limit " + std::to_string(attacker->combatLimit()) + ", first strikes " + std::to_string(attacker->firstStrikes()) + "+" + std::to_string(attacker->chanceFirstStrikes())
				+ ", withdrawal " + std::to_string(attacker->withdrawalProbability()) + ") attacks " + GC.getUnitInfo(defender->getUnitType()).getType() + " (damage " + std::to_string(defenderDamage) + ", first strikes " + std::to_string(defender->firstStrikes()) + "+" + std::to_string(defender->chanceFirstStrikes())
				+ "): odds " + std::to_string(odds) + ", wins " + std::to_string(wins * 1000 / fights) + ", withdrawals " + std::to_string(withdrawals * 1000 / fights));
		attacker->kill(false);
		defender->kill(false);
	}
	if (getenv("SHOW_TURNS"))
		printf("largest deviation: %.1f\n", surprise);
}

TEST(combat_odds_on_land) { compareOdds(DOMAIN_LAND, 60, 1000, 4); }
TEST(combat_odds_at_sea) { compareOdds(DOMAIN_SEA, 40, 1000, 5); }
