// Finds out how much siege an army needs. Run it with Tests/stack_lab.py, which explains the results.
// All fights use the DLL's own combat code. Only the plan of the attack is made here, so that the AI's mistakes don't distort the result.
#include "Testing.h"
#include "CvCityAI.h"
#include "CvSelectionGroupAI.h"
#include <cmath>

struct Era
{
	const char* name;
	const char* line;    // The unit that has to win
	const char* siege;   // The unit that weakens the enemies
	const char* mounted;
	std::vector<std::pair<const char*, int>> garrison; // Repeated until there are enough defenders
	bool castle;         // Whether cities can have walls and a castle
	const char* tech;    // The newest tech that players have
};

static const Era ERAS[] = {
	{"ancient", "UNIT_AXEMAN", "UNIT_ARCHER", "UNIT_CHARIOT", {{"UNIT_ARCHER", 2}, {"UNIT_SPEARMAN", 1}}, false, "TECH_BRONZE_WORKING"},
	{"classical", "UNIT_SWORDSMAN", "UNIT_ARCHER", "UNIT_HORSE_ARCHER", {{"UNIT_ARCHER", 2}, {"UNIT_SPEARMAN", 1}}, false, "TECH_IRON_WORKING"},
	{"elephants", "UNIT_SWORDSMAN", "UNIT_WAR_ELEPHANT", "UNIT_HORSE_ARCHER", {{"UNIT_ARCHER", 2}, {"UNIT_SPEARMAN", 1}}, false, "TECH_CONSTRUCTION"},
	{"medieval", "UNIT_MACEMAN", "UNIT_CROSSBOWMAN", "UNIT_KNIGHT", {{"UNIT_LONGBOWMAN", 2}, {"UNIT_PIKEMAN", 1}}, true, "TECH_ENGINEERING"},
	{"early_cannons", "UNIT_MACEMAN", "UNIT_CANNON", "UNIT_KNIGHT", {{"UNIT_LONGBOWMAN", 2}, {"UNIT_PIKEMAN", 1}}, true, "TECH_CHEMISTRY"},
	{"renaissance", "UNIT_MUSKETMAN", "UNIT_CANNON", "UNIT_CUIRASSIER", {{"UNIT_MUSKETMAN", 2}, {"UNIT_LONGBOWMAN", 1}}, true, "TECH_CHEMISTRY"},
	{"industrial", "UNIT_RIFLEMAN", "UNIT_CANNON", "UNIT_CAVALRY", {{"UNIT_RIFLEMAN", 1}}, false, "TECH_RIFLING"},
	{"world_war", "UNIT_INFANTRY", "UNIT_ARTILLERY", "UNIT_TANK", {{"UNIT_INFANTRY", 3}, {"UNIT_MACHINE_GUN", 1}}, false, "TECH_ARTILLERY"},
	{"tanks", "UNIT_TANK", "UNIT_ARTILLERY", "UNIT_TANK", {{"UNIT_INFANTRY", 3}, {"UNIT_AT_INFANTRY", 1}}, false, "TECH_INDUSTRIALISM"},
	{"modern", "UNIT_MODERN_ARMOR", "UNIT_MOBILE_ARTILLERY", "UNIT_GUNSHIP", {{"UNIT_MECHANIZED_INFANTRY", 1}}, false, "TECH_COMPOSITES"},
};

static double setting(const char* name, double standard) { return getenv(name) ? atof(getenv(name)) : standard; }
static CvPlayerAI& player(int id) { return GET_PLAYER((PlayerTypes)id); }
static const CvUnitInfo& info(const char* unit) { return GC.getUnitInfo(type<UnitTypes>(unit)); }

struct Soldier { IDInfo id; int cost; bool siege; };
typedef std::vector<Soldier> Army;

static CvUnit* alive(const Soldier& soldier)
{
	CvUnit* unit = ::getUnit(soldier.id);
	return unit && !unit->isDead() ? unit : NULL;
}

static int count(const Army& army, bool withSiege = true)
{
	int result = 0;
	for (const Soldier& soldier : army)
		result += (withSiege || !soldier.siege) && alive(soldier);
	return result;
}

static int costOfDead(const Army& army)
{
	int cost = 0;
	for (const Soldier& soldier : army)
		cost += alive(soldier) ? 0 : soldier.cost;
	return cost;
}

enum Role { FIELD, CITY_ATTACK, CITY_DEFENSE };

static void recruit(Army& army, int owner, CvPlot* plot, const char* kind, int number, Role role)
{
	const bool isSiege = info(kind).getCombatLimit() < 100 || std::string(kind) == "UNIT_WAR_ELEPHANT";
	std::vector<const char*> promotions = {"PROMOTION_COMBAT1", "PROMOTION_COMBAT2", "PROMOTION_COMBAT3"};
	if (info(kind).getCombatLimit() < 100)
		promotions = {"PROMOTION_BARRAGE1", "PROMOTION_DRILL1", "PROMOTION_BARRAGE2"};
	else if (role == CITY_ATTACK)
		promotions = {"PROMOTION_CITY_RAIDER1", "PROMOTION_COMBAT1", "PROMOTION_CITY_RAIDER2", "PROMOTION_COMBAT2"};
	else if (role == CITY_DEFENSE)
		promotions = {"PROMOTION_CITY_GARRISON1", "PROMOTION_COMBAT1", "PROMOTION_DRILL1", "PROMOTION_CITY_GARRISON2"};
	for (int i = 0; i < number; i++)
	{
		CvUnit* unit = player(owner).initUnit(type<UnitTypes>(kind), plot->getX(), plot->getY(), role == CITY_DEFENSE ? UNITAI_CITY_DEFENSE : UNITAI_ATTACK_CITY);
		int open = (int)setting("PROMOTIONS", 1);
		for (const char* promotion : promotions)
			if (open > 0 && ::isPromotionValid(type<PromotionTypes>(promotion), unit->getUnitType(), false))
			{
				unit->setHasPromotion(type<PromotionTypes>(promotion), true);
				open--;
			}
		const Soldier soldier = { unit->getIDInfo(), info(kind).getProductionCost(), isSiege };
		army.push_back(soldier);
	}
}

// Heals and lets everyone move again
static void startTurn(const Army& army)
{
	for (const Soldier& soldier : army)
		if (CvUnit* unit = alive(soldier))
			unit->doTurn();
}

static bool isReady(const CvUnit* unit) { return unit && !unit->isMadeAttack() && unit->canMove() && unit->canAttack(); }

static int odds(const CvUnit* unit, const CvPlot* target)
{
	const CvUnit* defender = target->getBestDefender(NO_PLAYER, unit->getOwner(), unit, true);
	return defender ? getCombatOdds(unit, defender) / 10 : 100;
}

// Whether an attack by siege still weakens anyone
static bool canWeaken(const CvPlot* target, const CvUnit* siege)
{
	const CvUnit* defender = target->getBestDefender(NO_PLAYER, siege->getOwner(), siege, true);
	if (!defender || defender->getDamage() < 10)
		return defender;
	for (int i = 0; i < target->getNumUnits(); i++)
	{
		const CvUnit* unit = target->getUnitByIndex(i);
		if (unit->getTeam() != siege->getTeam() && unit->canDefend() && unit->getDamage() < 7)
			return true;
	}
	return false;
}

// One turn of attacks: first siege, then whoever has the best odds, as long as they are at least minOdds. Returns whether anyone attacked.
static bool assault(const Army& army, CvPlot* target, int minOdds, const std::function<bool()>& isOver)
{
	bool attacked = false;
	for (const Soldier& soldier : army)
	{
		CvUnit* unit = alive(soldier);
		if (!soldier.siege || !isReady(unit) || isOver())
			continue;
		if (unit->combatLimit() < 100 ? canWeaken(target, unit) && odds(unit, target) >= 30 : odds(unit, target) >= minOdds)
		{
			unit->attack(target, true);
			attacked = true;
		}
	}
	while (!isOver())
	{
		CvUnit* best = NULL;
		int bestOdds = minOdds - 1;
		for (const Soldier& soldier : army)
		{
			CvUnit* unit = alive(soldier);
			if (!soldier.siege && isReady(unit) && odds(unit, target) > bestOdds)
			{
				best = unit;
				bestOdds = odds(unit, target);
			}
		}
		if (!best)
			break;
		best->attack(target, true);
		attacked = true;
	}
	return attacked;
}

static void startWar(int seed)
{
	TestEngine::newGame({"CIVILIZATION_GERMANY", "CIVILIZATION_FRANCE", "CIVILIZATION_ENGLAND"}, "ERA_ANCIENT", 10, seed);
	GET_TEAM((TeamTypes)1).meet((TeamTypes)2, false);
	GET_TEAM((TeamTypes)1).declareWar((TeamTypes)2, false, WARPLAN_TOTAL);
}

// Rounds up or down so that the average over many games is exact
static int randomRound(double number, int seed) { return (int)floor(number + fmod(seed * 0.6180339887, 1.0)); }

// Player 1 attacks player 2's city for up to 20 turns
static void attackCity(const Era& era, double budget, int share, bool bombard, int minOdds)
{
	const int games = (int)setting("GAMES", 100), garrison = (int)setting("DEFENDERS", 5), reinforcements = (int)setting("REINFORCE", 0);
	double won = 0, lost = 0, duration = 0;
	for (int game = 0; game < games; game++)
	{
		const int seed = (int)setting("SEED", 1) + game;
		startWar(seed);
		CvPlot* target = GC.getMap().plot(6, 6);
		CvPlot* camp = GC.getMap().plot(7, 6);
		CvCity* city = player(2).initCity(6, 6, true, true);
		city->setPopulation(8);
		city->setCultureLevel((CultureLevelTypes)(2 + (int)setting("CULTURE", 0) / 5), false); // Levels 3 to 6 give 5, 10, 15 and 20% defense
		if (setting("WALLS", 0))
		{
			city->setNumRealBuilding(type<BuildingTypes>("BUILDING_WALLS"), 1);
			if (era.castle)
				city->setNumRealBuilding(type<BuildingTypes>("BUILDING_CASTLE"), 1);
		}
		Army attackers, defenders;
		while ((int)defenders.size() < garrison)
			for (const auto& kind : era.garrison)
				recruit(defenders, 2, target, kind.first, std::min(kind.second, garrison - (int)defenders.size()), CITY_DEFENSE);
		for (const Soldier& soldier : defenders)
			alive(soldier)->setFortifyTurns(5);
		recruit(attackers, 1, camp, era.siege, randomRound(budget * share / 100 / info(era.siege).getProductionCost(), seed), CITY_ATTACK);
		recruit(attackers, 1, camp, era.line, randomRound(budget * (100 - share) / 100 / info(era.line).getProductionCost(), seed), CITY_ATTACK);
		target->changeAdjacentSight((TeamTypes)1, 3, true, NULL, true);
		camp->changeAdjacentSight((TeamTypes)2, 3, true, NULL, true);

		const auto isOver = [&] { return target->getOwner() == 1 || target->getNumDefenders((PlayerTypes)2) == 0; };
		const auto isWalled = [&] { return city->getBuildingDefense() > city->getNaturalDefense(); };
		int turn = 1, idle = 0;
		for (; turn <= 20 && idle < 6; turn++)
		{
			bool bombarded = false;
			for (const Soldier& soldier : attackers)
			{
				CvUnit* unit = alive(soldier);
				if (bombard && isReady(unit) && isWalled() && unit->canBombard(camp))
					bombarded |= unit->bombard();
			}
			if (!bombarded || !isWalled())
				idle = assault(attackers, target, minOdds, isOver) ? 0 : idle + 1;
			if (isOver() || (count(attackers, false) == 0 && info(era.siege).getCombatLimit() < 100) || count(attackers) == 0)
				break;

			startTurn(defenders);
			if (reinforcements && turn % reinforcements == 0)
				recruit(defenders, 2, target, era.garrison[0].first, 1, CITY_DEFENSE);
			for (const Soldier& soldier : defenders)
			{
				CvUnit* unit = alive(soldier);
				if (isReady(unit) && !unit->isOnlyDefensive() && odds(unit, camp) >= setting("SORTIE", 70))
					unit->attack(camp, true);
			}
			startTurn(attackers);
		}
		won += isOver();
		lost += costOfDead(attackers) / budget;
		duration += turn;
	}
	printf("city,%s,%d,%d,%d,%.4f,%.4f,%.2f\n", era.name, share, bombard, minOdds, won / games, lost / games, duration / games);
}

struct Plan { int share, minOdds; };

// Two armies of the same cost on neighbouring plots attack each other for up to 12 turns each
static void fightInField(const Era& era, double budget, const Plan& first, const Plan& second)
{
	const int games = (int)setting("GAMES", 100);
	const double mounted = setting("MOUNTED", 0) / 100;
	double score = 0, squares = 0;
	for (int game = 0; game < games; game++)
	{
		const int seed = (int)setting("SEED", 1) + game;
		startWar(seed);
		const Plan plans[] = { first, second };
		CvPlot* camps[] = { GC.getMap().plot(7, 6), GC.getMap().plot(6, 6) };
		Army armies[2];
		for (int i = 0; i < 2; i++)
		{
			if (setting("HILLS", 0))
				camps[i]->setPlotType(PLOT_HILLS);
			const double rest = budget * (1 - mounted);
			recruit(armies[i], i + 1, camps[i], era.siege, randomRound(rest * plans[i].share / 100 / info(era.siege).getProductionCost(), seed / 2), FIELD);
			recruit(armies[i], i + 1, camps[i], era.line, randomRound(rest * (100 - plans[i].share) / 100 / info(era.line).getProductionCost(), seed / 2), FIELD);
			if (mounted > 0)
				recruit(armies[i], i + 1, camps[i], era.mounted, randomRound(budget * mounted / info(era.mounted).getProductionCost(), seed / 2), FIELD);
			camps[i]->changeAdjacentSight((TeamTypes)(2 - i), 3, true, NULL, true);
		}
		for (int turn = 0; turn < 24 && count(armies[0]) && count(armies[1]); turn++)
		{
			const int me = (turn + seed) % 2, enemy = 1 - me; // Take turns to start
			if (turn > 1)
				startTurn(armies[me]);
			assault(armies[me], camps[enemy], plans[me].minOdds, [&] { return count(armies[enemy]) == 0; });
		}
		const double result = (costOfDead(armies[1]) - costOfDead(armies[0])) / budget;
		score += result / games;
		squares += result * result / games;
	}
	printf("field,%s,%d,%d,%d,%d,%.4f,%.4f\n", era.name, first.share, first.minOdds, second.share, second.minOdds, score, sqrt(std::max(0.0, squares - score * score) / games));
}

// What siege does to 12 enemies in the field, before anyone else attacks
static void fireVolley(const Era& era, int siege)
{
	const int games = (int)setting("GAMES", 100);
	double damage = 0, oddsBefore = 0, oddsAfter = 0;
	for (int game = 0; game < games; game++)
	{
		startWar(game + 1);
		CvPlot* target = GC.getMap().plot(6, 6);
		CvPlot* camp = GC.getMap().plot(7, 6);
		Army guns, others, enemies;
		recruit(guns, 1, camp, era.siege, siege, FIELD);
		recruit(others, 1, camp, era.line, 1, FIELD);
		recruit(enemies, 2, target, era.line, 12, FIELD);
		target->changeAdjacentSight((TeamTypes)1, 3, true, NULL, true);
		oddsBefore += odds(alive(others[0]), target);
		for (const Soldier& gun : guns)
			alive(gun)->attack(target, true);
		oddsAfter += odds(alive(others[0]), target);
		for (const Soldier& enemy : enemies)
			damage += alive(enemy) ? alive(enemy)->getDamage() : 100;
	}
	printf("volley,%s,%d,%.1f,%.1f,%.1f\n", era.name, siege, damage / games / 12, oddsBefore / games, oddsAfter / games);
}

// Which units the AI builds for an invasion when it has the techs of this era and all resources
static void raiseArmy(const Era& era)
{
	const int games = (int)setting("GAMES", 100), size = (int)setting("ARMY", 20);
	std::map<std::string, int> units;
	double siegeCost = 0, siegeUnits = 0, cost = 0;
	for (int game = 0; game < games; game++)
	{
		startWar((int)setting("SEED", 1) + game);
		const int newest = GC.getTechInfo(type<TechTypes>(era.tech)).getGridX();
		for (int i = 0; i < GC.getNumTechInfos(); i++)
			if (GC.getTechInfo((TechTypes)i).getGridX() <= newest)
				GET_TEAM((TeamTypes)1).setHasTech((TechTypes)i, true, (PlayerTypes)1, false, false);
		player(2).initCity(3, 3, true, true);
		CvCityAI* city = (CvCityAI*)player(1).initCity(6, 6, true, true);
		city->setPopulation(8);
		for (int i = 0; i < GC.getNumBonusInfos(); i++)
			city->changeFreeBonus((BonusTypes)i, 1);
		const auto build = [&](UnitAITypes role)
		{
			const UnitTypes unit = city->AI_bestUnitAI(role);
			if (unit != NO_UNIT)
				player(1).initUnit(unit, 6, 6, role);
			return unit;
		};
		for (int i = 0; i < setting("GARRISON", 6); i++)
			build(UNITAI_CITY_DEFENSE);
		// Older empires still have archers in their cities. They have a combat limit like siege.
		for (int i = 0; i < setting("ARCHERS", 0); i++)
			player(1).initUnit(type<UnitTypes>("UNIT_ARCHER"), 6, 6, UNITAI_CITY_DEFENSE);
		// CvCityAI::AI_chooseProduction wants these roles with weights of 100, 50 and 40
		const UnitAITypes roles[] = { UNITAI_ATTACK_CITY, UNITAI_COUNTER, UNITAI_ATTACK_CITY, UNITAI_ATTACK };
		for (int i = 0; i < size; i++)
		{
			const UnitTypes unit = build(roles[i % 4]);
			if (unit == NO_UNIT)
				continue;
			const CvUnitInfo& kind = GC.getUnitInfo(unit);
			units[kind.getType() + 5]++;
			cost += kind.getProductionCost();
			siegeCost += kind.getCombatLimit() < 100 ? kind.getProductionCost() : 0;
			siegeUnits += kind.getCombatLimit() < 100;
		}
	}
	printf("army,%s,%.4f,%.4f,", era.name, siegeCost / std::max(1.0, cost), siegeUnits / games / size);
	for (const auto& unit : units)
		printf("%s %.1f  ", unit.first.c_str(), (double)unit.second / games);
	printf("\n");
}

TEST(stack_lab)
{
	const std::string mode = getenv("STACK_LAB") ? getenv("STACK_LAB") : "";
	for (const Era& era : ERAS)
	{
		if (mode.empty() || era.name != std::string(getenv("STACK_ERA")))
			continue;
		const double budget = setting("BUDGET", 12) * info(era.line).getProductionCost();
		if (mode == "city")
			for (int share : {0, 5, 10, 15, 20, 25, 30, 40, 50, 60})
				for (int bombard = 0; bombard <= (setting("WALLS", 0) && share && info(era.siege).getBombardRate() > 0); bombard++)
					for (int minOdds : {0, 35, 55})
						attackCity(era, budget, share, bombard, minOdds);
		if (mode == "field")
		{
			std::vector<Plan> plans;
			for (int share : {0, 10, 20, 30, 40, 50, 60, 75})
				for (int minOdds : {45, 60})
					plans.push_back({ share, minOdds });
			for (size_t i = 0; i < plans.size(); i++)
				for (size_t j = i; j < plans.size(); j++)
					fightInField(era, budget, plans[i], plans[j]);
		}
		if (mode == "volley")
			for (int siege : {1, 2, 3, 4, 6, 8, 12})
				fireVolley(era, siege);
		if (mode == "army")
			raiseArmy(era);
	}
}
