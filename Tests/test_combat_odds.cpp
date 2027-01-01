#include "engine/WholeGame.h"
#include "engine/HumanPlayer.h"
#include "CvGameTextMgr.h"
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
		if (info.getDomainType() != domain || info.getCombat() == 0 || (attacker && (info.isOnlyDefensive() || info.isAnimal())))
			continue;
		CvUnit* unit = GET_PLAYER((PlayerTypes)player).initUnit(type, plot->getX(), plot->getY());
		for (int i = 0; i < 6; i++)
		{
			const PromotionTypes promotion = (PromotionTypes)random.get(GC.getNumPromotionInfos());
			if (unit->canAcquirePromotion(promotion))
				unit->setHasPromotion(promotion, true);
		}
		if (domain == DOMAIN_SEA && random.get(3) == 0) // which units only get from a building
			unit->setHasPromotion(::type<PromotionTypes>("PROMOTION_GREEK_FIRE"), true);
		unit->setDamage(random.get(2) ? 10 * random.get(8) : 0, NO_PLAYER);
		return unit;
	}
}

// What the player sees when one of their units could attack
static std::wstring combatHelp(CvUnit* attacker, CvPlot* to)
{
	TestEngine::userInterface().unit = attacker;
	CvWStringBuffer buffer;
	GAMETEXT.setCombatPlotHelp(buffer, to);
	TestEngine::userInterface().unit = NULL;
	to->setCenterUnit(NULL); // without graphics, the plot would remember its defender after the fight
	return buffer.getCString();
}

// The numbers with a decimal point that follow a text, without the codes for colors
static std::vector<double> numbersAfter(const std::wstring& text, const char* key, size_t count)
{
	std::vector<double> numbers;
	size_t i = text.find(gDLL->getText(key).GetCString());
	while (i != std::wstring::npos && numbers.size() < count && (i = text.find(L'.', i + 1)) != std::wstring::npos)
		if (std::iswdigit(text[i - 1]) && i + 1 < text.size() && std::iswdigit(text[i + 1]))
		{
			size_t begin = i;
			while (std::iswdigit(text[begin - 1]))
				begin--;
			numbers.push_back(std::stod(text.substr(begin)));
		}
	return numbers;
}

struct Average
{
	double sum = 0, squares = 0;
	int count = 0;
	void add(double value) { sum += value; squares += value * value; count++; }
	bool fits(double expected) const
	{
		const double mean = sum / count, rare = std::min(100.0, std::max(1.0, expected * (100 - expected))); // for what may never happen in these fights
		const double variance = std::max(rare, squares / count - mean * mean);
		return std::fabs(mean - expected) < 5 * std::sqrt(variance / count) + 0.1;
	}
};

static void compareOdds(DomainTypes domain, int pairs, int fights, int seed)
{
	startGame("ERA_RENAISSANCE", seed);
	HumanPlayer human(seed);
	TestEngine::userInterface().bugOptions = 3;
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
	int shown = 0;
	for (int pair = 0; pair < pairs; pair++)
	{
		CvUnit* attacker = randomUnit(0, from, domain, true, random);
		CvUnit* defender = randomUnit(1, to, domain, false, random);
		if (defender->getDamage() >= attacker->combatLimit())
			defender->setDamage(0, NO_PLAYER); // otherwise, the attack isn't allowed
		const int attackerDamage = attacker->getDamage(), defenderDamage = defender->getDamage();
		const int odds = getCombatOdds(attacker, defender);
		const std::wstring help = combatHelp(attacker, to);
		Average health[2], unharmed[2], withdrawal, retreat;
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
			const bool limit = !attacker->isDead() && !defender->isDead() && attacker->combatLimit() < 100 && defender->getDamage() >= attacker->combatLimit();
			withdrawal.add(limit ? 100 : 0);
			retreat.add(!limit && !attacker->isDead() && !defender->isDead() ? 100 : 0);
			health[0].add(attacker->isDead() ? 0 : attacker->currHitPoints());
			health[1].add(defender->isDead() ? 0 : defender->currHitPoints());
			unharmed[0].add(attacker->getDamage() == attackerDamage ? 100 : 0);
			unharmed[1].add(defender->getDamage() == defenderDamage ? 100 : 0);
			attacker->setCombatUnit(NULL);
			defender->setCombatUnit(NULL);
			attacker->setDamage(attackerDamage, NO_PLAYER);
			defender->setDamage(defenderDamage, NO_PLAYER);
		}
		const double expected = odds / 1000.0, actual = (double)wins / fights;
		const double deviation = (actual - expected) / std::sqrt(std::max(0.01, expected * (1 - expected)) / fights);
		surprise = std::max(surprise, std::fabs(deviation));
		const auto compare = [&](const char* key, const Average* actual, size_t count)
		{
			const std::vector<double> numbers = numbersAfter(help, key, count);
			CHECK_EQUAL(count, numbers.size());
			for (size_t i = 0; i < numbers.size(); i++)
				if (!actual[i].fits(numbers[i]))
					failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo(attacker->getUnitType()).getType()) + " (damage " + std::to_string(attackerDamage) + ") attacks " + GC.getUnitInfo(defender->getUnitType()).getType() + " (damage " + std::to_string(defenderDamage) + "): "
						+ key + " " + std::to_string(i) + " is " + std::to_string(actual[i].sum / actual[i].count) + " instead of " + std::to_string(numbers[i]));
		};
		if (!help.empty())
		{
			shown++;
			compare("TXT_ACO_AverageHP", health, 2);
			compare("TXT_ACO_Unharmed", unharmed, 2);
			if (attacker->combatLimit() < 100)
				compare("TXT_ACO_Withdraw", &withdrawal, 1);
			if (attacker->withdrawalProbability() > 0)
				compare("TXT_ACO_Retreat", &retreat, 1);
		}
		if (std::fabs(deviation) > 5)
			failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo(attacker->getUnitType()).getType()) + " (damage " + std::to_string(attackerDamage) + ", limit " + std::to_string(attacker->combatLimit()) + ", first strikes " + std::to_string(attacker->firstStrikes()) + "+" + std::to_string(attacker->chanceFirstStrikes())
				+ ", withdrawal " + std::to_string(attacker->withdrawalProbability()) + ") attacks " + GC.getUnitInfo(defender->getUnitType()).getType() + " (damage " + std::to_string(defenderDamage) + ", first strikes " + std::to_string(defender->firstStrikes()) + "+" + std::to_string(defender->chanceFirstStrikes())
				+ "): odds " + std::to_string(odds) + ", wins " + std::to_string(wins * 1000 / fights) + ", withdrawals " + std::to_string(withdrawals * 1000 / fights));
		attacker->kill(false);
		defender->kill(false);
	}
	if (getenv("SHOW_TURNS"))
		printf("largest deviation: %.1f, shown: %d\n", surprise, shown);
	CHECK(shown > pairs / 2);
}

TEST(combat_odds_on_land) { compareOdds(DOMAIN_LAND, 60, 1000, 4); }
TEST(combat_odds_at_sea) { compareOdds(DOMAIN_SEA, 40, 1000, 5); }

static int addPercentages(const std::wstring& text)
{
	int sum = 0;
	for (size_t i = text.find(L'%'); i != std::wstring::npos; i = text.find(L'%', i + 1))
	{
		size_t number = i;
		while (number > 0 && std::iswdigit(text[number - 1]))
			number--;
		if (number > 0 && number < i)
			sum += std::stoi(text.substr(number, i - number)) * (text[number - 1] == L'-' ? -1 : 1);
	}
	return sum;
}

// What the combat log lists (combatDetailMessageBuilder in CvUtil.py)
static int addLogged(const CombatDetails& d)
{
	return d.iExtraCombatPercent + d.iExtraCombatPercentAgainstWoodenShips
		+ d.iAnimalCombatModifierTA + d.iAIAnimalCombatModifierTA + d.iAnimalCombatModifierAA + d.iAIAnimalCombatModifierAA
		+ d.iBarbarianCombatModifierTB + d.iAIBarbarianCombatModifierTB + d.iBarbarianCombatModifierAB + d.iAIBarbarianCombatModifierAB
		+ d.iPlotDefenseModifier + d.iFortifyModifier + d.iCityDefenseModifier + d.iFaithModifier + d.iHomeAreaOwnBordersModifier + d.iAgainstInjuredModifier + d.iRangedCombatModifier
		+ d.iHillsAttackModifier + d.iHillsDefenseModifier + d.iFeatureAttackModifier + d.iFeatureDefenseModifier + d.iTerrainAttackModifier + d.iTerrainDefenseModifier
		+ d.iCityAttackModifier + d.iDomainDefenseModifier + d.iCityBarbarianDefenseModifier + d.iClassDefenseModifier + d.iClassAttackModifier
		+ d.iCombatModifierT + d.iCombatModifierA + d.iDomainModifierA + d.iDomainModifierT + d.iAnimalCombatModifierA + d.iAnimalCombatModifierT
		+ d.iRiverAttackModifier + d.iAmphibAttackModifier + d.iKamikazeModifier;
}

// All percentages that the player sees below "Defense modifiers" have to add up to the modifier that the fight really uses.
static void compareModifiers(DomainTypes domain, int seed, bool advanced)
{
	startGame("ERA_INDUSTRIAL", seed);
	playTurns(12);
	HumanPlayer human(seed);
	CvPlayer &player = GET_PLAYER((PlayerTypes)0), &enemy = GET_PLAYER((PlayerTypes)1);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	CvRandom random;
	random.init(seed);
	TestEngine::UserInterface& user = TestEngine::userInterface();
	user.bugOptions = advanced ? 3 : 0;
	const std::wstring label = gDLL->getText("TXT_ACO_DefenseModifiers").GetCString(), total = gDLL->getText("TXT_ACO_TotalDefenseModifier").GetCString();
	int compared = 0, inCities = 0, inForts = 0;
	std::set<std::string> seen;
	for (int round = 0; round < 100000 && compared < 1500; round++)
	{
		CvPlot* to = GC.getMap().plotByIndex(random.get(GC.getMap().numPlots()));
		if (random.get(3) == 0)
		{
			int loop;
			CvCity* city = enemy.firstCity(&loop);
			for (int i = random.get(enemy.getNumCities()); i > 0; i--)
				city = enemy.nextCity(&loop);
			to = city->plot();
		}
		CvPlot* from = plotDirection(to->getX(), to->getY(), (DirectionTypes)random.get(NUM_DIRECTION_TYPES));
		if (!from || from->isImpassable() || to->isImpassable() || from->isCity() || (to->isCity() && to->getPlotCity()->getOwner() != 1) || from->getNumUnits() > 0 || (to->getNumUnits() > 0 && !to->isCity())
			|| to->isWater() != (domain == DOMAIN_SEA) || (domain == DOMAIN_SEA && !from->isWater()))
			continue;
		if (domain == DOMAIN_LAND && !to->isCity() && random.get(4) == 0)
		{
			to->setOwner((PlayerTypes)1, false, false);
			to->setImprovementType(type<ImprovementTypes>("IMPROVEMENT_FORT"));
			inForts++;
		}
		// Things that only some civilizations have
		player.changeCombatBonusOnHomeArea(random.get(2) ? 10 - player.getCombatBonusOnHomeArea() : -player.getCombatBonusOnHomeArea());
		enemy.changeCombatBonusOnHomeArea(random.get(2) ? 10 - enemy.getCombatBonusOnHomeArea() : -enemy.getCombatBonusOnHomeArea());
		player.setFaithConquest(random.get(2) == 0);
		player.setLastStateReligion((ReligionTypes)random.get(2));
		enemy.setLastStateReligion((ReligionTypes)random.get(2));
		std::vector<CvUnit*> others;
		if (to->isCity())
		{
			while (to->getNumUnits() > 0)
				to->getUnitByIndex(0)->kill(false);
			to->getPlotCity()->changeDefenseDamage(random.get(3) == 0 ? random.get(60) : -to->getPlotCity()->getDefenseDamage());
		}
		const bool barbarian = !to->isCity() && random.get(5) == 0;
		CvUnit* attacker = randomUnit(0, from, domain, true, random);
		CvUnit* defender = randomUnit(barbarian ? BARBARIAN_PLAYER : 1, to, domain, false, random);
		user.unit = attacker;
		CvWStringBuffer buffer, help;
		if (GAMETEXT.setCombatPlotHelp(buffer, to))
		{
			const std::wstring text = buffer.getCString();
			size_t begin, end, attack = std::wstring::npos;
			if (advanced)
			{
				GAMETEXT.setUnitHelp(help, defender, true, true);
				begin = text.rfind(help.getCString()) + std::wcslen(help.getCString());
				end = text.find(total, begin);
			}
			else // first a list for the attacker, then one for the defender
			{
				end = text.rfind(L"TXT_KEY_COLOR_REVERT");
				begin = text.rfind(L"TXT_KEY_COLOR_NEGATIVE", end);
				attack = text.rfind(L"TXT_KEY_COLOR_POSITIVE", begin);
			}
			CHECK(end != std::wstring::npos);
			if (!advanced || text.find(label) != std::wstring::npos)
			{
				std::wstring list = text.substr(begin, end - begin);
				int shown = addPercentages(list);
				if (!advanced)
				{
					const std::wstring attackList = text.substr(attack, begin - attack);
					shown -= addPercentages(attackList) - attacker->getExtraCombatPercent(); // which only changes the strength of the attacker
					list = attackList + L" ... " + list;
				}
				CombatDetails details;
				defender->maxCombatStr(to, attacker, &details);
				if (addLogged(details) != details.iModifierTotal && seen.size() < 12 && seen.insert("log").second)
					failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo(attacker->getUnitType()).getType()) + " attacks " + GC.getUnitInfo(defender->getUnitType()).getType() + ": the combat log adds up to " + std::to_string(addLogged(details)) + "%, but it's " + std::to_string(details.iModifierTotal) + "%");
				if (advanced)
				{
					size_t number = text.find(L'%', end);
					while (std::iswdigit(text[number - 1]) || text[number - 1] == L'-')
						number--;
					const int shownTotal = std::stoi(text.substr(number));
					if (shownTotal != details.iModifierTotal && seen.size() < 12 && seen.insert("total").second)
						failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo(attacker->getUnitType()).getType()) + " attacks " + GC.getUnitInfo(defender->getUnitType()).getType() + ": the total says " + std::to_string(shownTotal) + "%, but it's " + std::to_string(details.iModifierTotal) + "%");
				}
				compared++;
				inCities += to->isCity();
				if (shown != details.iModifierTotal && seen.size() < 12)
				{
					std::string plain;
					for (wchar_t c : list)
						plain += c == L'\n' ? '/' : c > 126 ? '?' : (char)c;
					if (seen.insert(plain).second)
						failTest(__FILE__, __LINE__, std::string(GC.getUnitInfo(attacker->getUnitType()).getType()) + " attacks " + GC.getUnitInfo(defender->getUnitType()).getType() + (to->isCity() ? " in a city" : "") + ": the texts add up to " + std::to_string(shown) + "%, but it's " + std::to_string(details.iModifierTotal) + "%: " + plain);
				}
			}
		}
		user.unit = NULL;
		to->setCenterUnit(NULL); // which the text sets, and which the map only updates with graphics
		attacker->kill(false);
		defender->kill(false);
	}
	user.bugOptions = 0;
	if (getenv("SHOW_TURNS"))
		printf("compared: %d, in cities: %d, in forts: %d\n", compared, inCities, inForts);
	CHECK(compared > 200);
}

TEST(all_modifiers_of_a_fight_on_land_are_shown) { compareModifiers(DOMAIN_LAND, 6, true); }
TEST(all_modifiers_of_a_fight_at_sea_are_shown) { compareModifiers(DOMAIN_SEA, 7, true); }
TEST(all_modifiers_of_a_fight_are_shown_without_advanced_odds) { compareModifiers(DOMAIN_LAND, 8, false); }

// A bonus for attacks on the ocean must also help when it isn't known yet who defends there.
TEST(terrain_bonuses_help_against_unknown_defenders)
{
	TestEngine::newGame({"CIVILIZATION_CHINA", "CIVILIZATION_FRANCE"});
	CvPlot* plot = GC.getMap().plot(8, 8);
	plot->setPlotType(PLOT_OCEAN, true, true);
	CvUnit* submarine = GET_PLAYER((PlayerTypes)0).initUnit(type<UnitTypes>("UNIT_SUBMARINE"), 8, 8);
	int tested = 0;
	for (int i = 0; i < GC.getNumTerrainInfos(); i++)
	{
		const TerrainTypes terrain = (TerrainTypes)i;
		if (!GC.getTerrainInfo(terrain).isWater())
			continue;
		plot->setTerrainType(terrain, true, true);
		const int bonus = submarine->terrainAttackModifier(terrain);
		CHECK_EQUAL(submarine->maxCombatStr(plot, submarine), submarine->baseCombatStr() * (100 + submarine->getExtraCombatPercent() + bonus));
		tested += bonus > 0;
	}
	CHECK(tested > 0);
}

// The first number after the odds of a victory, and what is added to it for promotions, in hundredths
static int shownExperience(const CvUnit* attacker, CvPlot* to)
{
	TestEngine::UserInterface& user = TestEngine::userInterface();
	user.bugOptions = 3;
	user.unit = const_cast<CvUnit*>(attacker);
	CvWStringBuffer buffer;
	CHECK(GAMETEXT.setCombatPlotHelp(buffer, to));
	to->setCenterUnit(NULL); // without graphics, the plot would remember its defender after the fight
	const std::wstring text = buffer.getCString();
	const size_t victory = text.find(gDLL->getText("TXT_ACO_Victory").GetCString());
	CHECK(victory != std::wstring::npos);
	size_t number = text.find(L"% ", victory) + 2;
	CHECK(std::iswdigit(text[number]));
	double sum = std::stod(text.substr(number));
	const size_t end = text.find(L'\n', number), bonus = text.find(L'+', number);
	if (bonus < end)
		sum += std::stod(text.substr(bonus + 1));
	return (int)(100 * sum + 0.5);
}

TEST(experience_shown_before_a_fight_is_what_the_winner_gets)
{
	startGame("ERA_MEDIEVAL", 6);
	playTurns(3);
	HumanPlayer human(6);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, true, WARPLAN_TOTAL);
	CvPlot *from = NULL, *to = NULL;
	for (int i = 0; i < GC.getMap().numPlots() && !to; i++)
	{
		from = GC.getMap().plotByIndex(i);
		CvPlot* next = plotXY(from->getX(), from->getY(), 1, 0);
		if (next && from->getNumUnits() + next->getNumUnits() == 0 && !from->isWater() && !next->isWater() && !from->isImpassable() && !next->isImpassable() && !from->isOwned() && !next->isOwned())
			to = next;
	}
	CHECK(to);
	int compared = 0, fractions = 0;
	for (int wonder = 0; wonder < 2; wonder++) // the Terracotta Army
	{
		player.changeUnlimitedBarbXPCount(wonder);
		for (int bonus = 0; bonus < 8; bonus++) // one of the Native Americans, a promotion, and a civic in our own land
		{
			const int hunting = bonus % 2, leadership = bonus / 2 % 2, militia = bonus / 4;
			player.changeExpInBorderModifier(25 * militia);
			to->setOwner(militia ? (PlayerTypes)0 : NO_PLAYER, false, false);
			player.changeDomainExperienceGainModifier(DOMAIN_LAND, 50 * hunting);
			for (int enemy = 0; enemy < 3; enemy++)
				for (int before : {0, 3, 4, 9, 30})
					for (int attempt = 0; attempt < 20; attempt++)
					{
						CvUnit* attacker = player.initUnit(type<UnitTypes>("UNIT_AXEMAN"), from->getX(), from->getY());
						CvUnit* defender = GET_PLAYER(enemy == 0 ? (PlayerTypes)1 : BARBARIAN_PLAYER).initUnit(type<UnitTypes>(enemy == 2 ? "UNIT_BEAR" : "UNIT_SPEARMAN"), to->getX(), to->getY());
						attacker->setExperience(before);
						attacker->setHasPromotion(type<PromotionTypes>("PROMOTION_LEADERSHIP"), leadership != 0);
						const int shown = shownExperience(attacker, to);
						const int us = attacker->getID(), them = defender->getID();
						const PlayerTypes owner = defender->getOwner();
						Access::fight(*attacker, *defender);
						const bool won = defender->isDead() && !attacker->isDead();
						if (won)
						{
							// A part of a point is a chance to get one more.
							const int got = 100 * (attacker->getExperience() - before);
							fractions += shown % 100 != 0;
							if (got < shown / 100 * 100 || got > (shown + 99) / 100 * 100)
								failTest(__FILE__, __LINE__, "enemy " + std::to_string(enemy) + ", wonder " + std::to_string(wonder) + ", bonus " + std::to_string(bonus) + ", experience " + std::to_string(before)
									+ ": shown " + std::to_string(shown) + ", got " + std::to_string(got));
							compared++;
						}
						player.getUnit(us)->kill(false);
						GET_PLAYER(owner).getUnit(them)->kill(false);
						if (won)
							break;
					}
			player.changeDomainExperienceGainModifier(DOMAIN_LAND, -50 * hunting);
			player.changeExpInBorderModifier(-25 * militia);
		}
		player.changeUnlimitedBarbXPCount(-wonder);
	}
	CHECK(compared > 200);
	CHECK(fractions > 30);
	TestEngine::userInterface().unit = NULL;
}

// Most fights give one or two points. The bonuses used to be rounded down after every fight, so 25% more was nothing at all.
TEST(small_fights_also_get_the_bonuses_for_experience)
{
	startGame("ERA_MEDIEVAL", 6);
	playTurns(2);
	CvPlayer& player = GET_PLAYER((PlayerTypes)0);
	const CvPlot* home = player.getCapitalCity()->plot();
	CvUnit* unit = player.initUnit(type<UnitTypes>("UNIT_AXEMAN"), home->getX(), home->getY());
	const int fights = 2000, others = player.getExpInBorderModifier();
	const auto average = [&](int points, bool inBorders, bool general) // in hundredths
	{
		int gained = 0;
		for (int i = 0; i < fights; i++)
		{
			player.setCombatExperience(0); // before enough points bring a general
			unit->setExperience(0);
			unit->changeExperience(points, -1, true, inBorders, general);
			gained += general ? player.getCombatExperience() : unit->getExperience();
		}
		return gained * 100 / fights;
	};
	const auto close = [&](int expected, int real) // five standard deviations
	{
		if (std::abs(expected - real) > 6)
			failTest(__FILE__, __LINE__, "expected " + std::to_string(expected) + ", got " + std::to_string(real));
	};
	CHECK_EQUAL(100, average(1, false, false));
	player.changeExpInBorderModifier(25 - others); // Militia
	CHECK_EQUAL(100, average(1, false, false));
	close(125, average(1, true, false));
	close(250, average(2, true, false));
	CHECK_EQUAL(500, average(4, true, false));
	unit->changeExperiencePercent(50); // Jaguar Warriors
	close(150, average(1, false, false));
	close(187, average(1, true, false));

	player.changeGreatGeneralRateModifier(75 - player.getGreatGeneralRateModifier()); // Warrior Code
	const int domain = player.getDomainGreatGeneralRateModifier(DOMAIN_LAND);
	close(175 + domain, average(1, false, true));
	close(350 + 2 * domain, average(2, false, true));
	player.changeGreatGeneralRateModifier(25);
	CHECK_EQUAL(200 + domain, average(1, false, true)); // Imperialistic
}

// The Olympiastadion: a quarter of the points that other authoritarian civs get for Great Generals
TEST(authoritarian_civs_share_the_experience_of_small_fights)
{
	startGame("ERA_MODERN", 6);
	playTurns(2);
	for (int i = 0; i < 3; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		GET_TEAM(player.getTeam()).setHasTech((TechTypes)GC.getIdeologyInfo(IDEOLOGY_AUTHORITARIANISM).getTechPrereq(), true, (PlayerTypes)i, false, false);
		player.changeIdeologyInfluence(i < 2 ? IDEOLOGY_AUTHORITARIANISM : IDEOLOGY_LIBERALISM, 1000);
		player.updateIdeology();
		CHECK_EQUAL(i < 2, player.getIdeology() == IDEOLOGY_AUTHORITARIANISM);
	}
	CvPlayer& owner = GET_PLAYER((PlayerTypes)0);
	owner.setCivics((CivicOptionTypes)GC.getCivicInfo(type<CivicTypes>("CIVIC_TOTALITARIANISM")).getCivicOptionType(), type<CivicTypes>("CIVIC_TOTALITARIANISM"));
	owner.getCapitalCity()->setNumRealBuilding(type<BuildingTypes>("BUILDING_OLYMPIASTADION"), 1);
	CHECK_EQUAL(0, GC.getGame().getIdeologyCombatExperienceOwner(IDEOLOGY_AUTHORITARIANISM));
	const int fights = 2000;
	for (int i = 1; i < 3; i++)
	{
		CvPlayer& player = GET_PLAYER((PlayerTypes)i);
		const CvPlot* home = player.getCapitalCity()->plot();
		CvUnit* unit = player.initUnit(type<UnitTypes>("UNIT_INFANTRY"), home->getX(), home->getY());
		// One point for each fight, so that half of it is not a whole number
		player.changeGreatGeneralRateModifier(-player.getGreatGeneralRateModifier() - player.getDomainGreatGeneralRateModifier(DOMAIN_LAND));
		int own = 0, shared = 0;
		for (int j = 0; j < fights; j++)
		{
			player.setCombatExperience(0);
			owner.setCombatExperience(0);
			unit->setExperience(0);
			unit->changeExperience(1, -1, true, false, true);
			own += player.getCombatExperience();
			shared += owner.getCombatExperience();
		}
		CHECK_EQUAL(fights, own);
		if (i == 1)
			CHECK(std::abs(100 * shared / own - 25) <= 6);
		else
			CHECK_EQUAL(0, shared); // another ideology
	}
}
