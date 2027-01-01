#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// What the texts say about a corporation in a city has to be what the city gets from it.

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static std::string helpText(CvCity& city, CorporationTypes corporation, bool forecast)
{
	CvWStringBuffer buffer;
	GAMETEXT.setCorporationHelpCity(buffer, corporation, &city, false, forecast);
	const std::wstring text = buffer.getCString();
	std::string result;
	for (const wchar_t c : text)
		result += c < 128 ? std::string(1, (char)c) : "{" + std::to_string((int)c) + "}";
	return result;
}

// "+3{food}, +2{hammers}" and the commerce, as the game writes it
static std::string outputOf(CvCity& city, CorporationTypes corporation)
{
	std::string list;
	for (int kind = 0; kind < 2; kind++)
		for (int i = 0; i < (kind == 0 ? (int)NUM_YIELD_TYPES : (int)NUM_COMMERCE_TYPES); i++)
		{
			const int value = kind == 0 ? city.getCorporationYieldByCorporation((YieldTypes)i, corporation) : city.getCorporationCommerceByCorporation((CommerceTypes)i, corporation);
			const int symbol = kind == 0 ? GC.getYieldInfo((YieldTypes)i).getChar() : GC.getCommerceInfo((CommerceTypes)i).getChar();
			if (value != 0)
				list += (list.empty() ? "+" : ", +") + std::to_string(value) + (symbol < 128 ? std::string(1, (char)symbol) : "{" + std::to_string(symbol) + "}");
		}
	return list;
}

static void checkCorporations(int techs)
{
	startGame("ERA_MODERN", 31);
	playTurns(3);
	const CivicTypes civic = type<CivicTypes>("CIVIC_FREE_MARKET"); // the first civics forbid corporations
	for (int i = 0; i < 2; i++)
	{
		player(i).setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
		player(i).changeAnarchyTurns(-player(i).getAnarchyTurns());
		player(i).changeTechValue(player(i).getTotalPopulation() * techs - player(i).getTechValue());
		player(i).updateBonusRatio(true);
		CHECK(techs < 100 ? player(i).getBonusRatio() < 60 : player(i).getBonusRatio() == 100); // some civilizations have a modifier
	}
	int active = 0;
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
	{
		const CorporationTypes corporation = (CorporationTypes)i;
		const std::string name = GC.getCorporationInfo(corporation).getType();
		for (int owner = 0; owner < 2; owner++)
		{
			CvCity& city = *player(owner).getCapitalCity();
			for (int j = 0; j < GC.getNumCorporationInfos(); j++)
				city.setHasCorporation((CorporationTypes)j, false, false, false);
			if (owner == 0) // the first player gets the headquarters
				GC.getGame().setHeadquarters(corporation, &city, false);
			city.setHasCorporation(corporation, false, false, false);
			for (int resources = 0; resources < 6; resources += 1 + resources)
			{
				const BonusTypes bonus = (BonusTypes)GC.getCorporationInfo(corporation).getPrereqBonus(0);
				city.changeFreeBonus(bonus, resources - city.getFreeBonus(bonus));
				const std::string forecast = helpText(city, corporation, true);
				city.setHasCorporation(corporation, true, false, false);
				const std::string now = helpText(city, corporation, false), output = outputOf(city, corporation);
				active += !output.empty();
				const std::string where = name + (owner == 0 ? " with" : " without") + " headquarters, " + std::to_string(resources) + " resources: ";
				if (now.compare(0, output.size(), output) != 0)
					failTest(__FILE__, __LINE__, where + "the city gets " + output + ", but the text says " + now);
				if (forecast.compare(0, output.size(), output) != 0)
					failTest(__FILE__, __LINE__, where + "the city gets " + output + ", but the forecast said " + forecast);
				city.setHasCorporation(corporation, false, false, false);
			}
		}
	}
	CHECK(active > 20);
}

TEST(texts_about_corporations_in_a_small_empire) { checkCorporations(100); }
TEST(texts_about_corporations_in_a_large_empire) { checkCorporations(40); }

// Rivals need the same resources. They can drive each other out of a city, but not out of the headquarters.
TEST(corporations_drive_out_their_rivals)
{
	startGame("ERA_MODERN", 3);
	playTurns(1);
	CvGame& game = GC.getGame();
	CvPlayerAI& p = GET_PLAYER((PlayerTypes)1);
	CvPlayerAI& other = GET_PLAYER((PlayerTypes)2);
	CvCity* city = p.getCapitalCity();
	CvCity* foreign = other.getCapitalCity();
	int pairs = 0, takeovers = 0;
	for (int i = 0; i < GC.getNumCorporationInfos(); i++)
		for (int j = 0; j < GC.getNumCorporationInfos(); j++)
		{
			const CorporationTypes first = (CorporationTypes)i, second = (CorporationTypes)j;
			CHECK_EQUAL(game.isCompetingCorporation(first, second), game.isCompetingCorporation(second, first));
			if (!game.isCompetingCorporation(first, second))
				continue;
			pairs++;
			game.setHeadquarters(second, foreign, false);
			game.setHeadquarters(first, city, false);
			CHECK(city->isHasCorporation(first));
			CHECK(!city->spreadCorporation(second, foreign, 5000));
			CHECK(city->isHasCorporation(first) && !city->isHasCorporation(second));

			game.setHeadquarters(first, NULL, false);
			city->setHasCorporation(first, true, false);
			// Weak ones and those from far away may have no chance, but their executives can still do it.
			const bool success = city->spreadCorporation(second, foreign, 5000);
			takeovers += success;
			CHECK_EQUAL(success, city->isHasCorporation(second));
			CHECK_EQUAL(!success, city->isHasCorporation(first));
			checkTotals("after the takeover");

			city->setHasCorporation(first, false, false);
			city->setHasCorporation(second, false, false);
			game.setHeadquarters(second, NULL, false);
			foreign->setHasCorporation(second, false, false);
		}
	CHECK(pairs > 0);
	CHECK(takeovers > pairs / 2);
}

// Central Planning closes the branches of foreign corporations. Their headquarters abroad notices that at once.
TEST(headquarters_lose_the_income_from_forbidden_branches)
{
	TestEngine::newGame({"CIVILIZATION_ETHIOPIA", "CIVILIZATION_FRANCE"}, "ERA_MODERN");
	player(0).found(5, 5);
	player(1).found(14, 5);
	CvCity* home = player(0).getCapitalCity();
	const CorporationTypes corporation = (CorporationTypes)0;
	const BuildingTypes building = type<BuildingTypes>("BUILDING_CORPORATION_1");
	CHECK_EQUAL((int)corporation, GC.getBuildingInfo(building).getGlobalCorporationCommerce());
	GC.getGame().setHeadquarters(corporation, home, false);
	home->setNumRealBuilding(building, 1);
	const int without = home->getBuildingCommerce(COMMERCE_GOLD);
	player(1).getCapitalCity()->setHasCorporation(corporation, true, false);
	const int with = home->getBuildingCommerce(COMMERCE_GOLD);
	CHECK(with > without);
	const CivicTypes civic = type<CivicTypes>("CIVIC_CENTRAL_PLANNING");
	const CivicOptionTypes option = (CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType();
	const CivicTypes old = player(1).getCivics(option);
	player(1).setCivics(option, civic);
	CHECK_EQUAL(without, home->getBuildingCommerce(COMMERCE_GOLD));
	player(1).setCivics(option, old);
	CHECK_EQUAL(with, home->getBuildingCommerce(COMMERCE_GOLD));
}

// The AI decides with this value which corporations it founds and spreads. In a city, it's 100 times the real income minus the real costs.
static void checkValuesForTheAI(const char* era, int techs)
{
	startGame(era, 31);
	playTurns(3);
	const CivicTypes civic = type<CivicTypes>("CIVIC_FREE_MARKET");
	int good = 0, bad = 0, compared = 0;
	for (int i = 0; i < 2; i++)
	{
		CvPlayerAI& owner = player(i);
		owner.setCivics((CivicOptionTypes)GC.getCivicInfo(civic).getCivicOptionType(), civic);
		owner.changeAnarchyTurns(-owner.getAnarchyTurns());
		owner.changeTechValue(owner.getTotalPopulation() * techs - owner.getTechValue());
		owner.updateBonusRatio(true);
		CvCity& city = *owner.getCapitalCity();
		for (int j = 0; j < GC.getNumCorporationInfos(); j++)
		{
			const CorporationTypes corporation = (CorporationTypes)j;
			const CvCorporationInfo& info = GC.getCorporationInfo(corporation);
			for (int k = 0; k < GC.getNumCorporationInfos(); k++)
				city.setHasCorporation((CorporationTypes)k, false, false, false);
			if (i == 0) // the first player gets the headquarters
				GC.getGame().setHeadquarters(corporation, &city, false);
			bool revealed = true; // The AI expects something from resources that it can't see yet.
			for (int k = 0; k < GC.getNUM_CORPORATION_PREREQ_BONUSES(); k++)
				revealed &= info.getPrereqBonus(k) == NO_BONUS || GET_TEAM(owner.getTeam()).isBonusRevealed((BonusTypes)info.getPrereqBonus(k));
			if (!revealed || (info.isSlaves() && owner.hasSlavery()))
				continue;
			const BonusTypes bonus = (BonusTypes)info.getPrereqBonus(0);
			for (int resources = 0; resources < 8; resources += 1 + resources)
			{
				city.changeFreeBonus(bonus, resources - city.getFreeBonus(bonus));
				city.setHasCorporation(corporation, true, false, false);
				double income = 0;
				for (int c = 0; c < NUM_COMMERCE_TYPES; c++)
					income += city.getCorporationCommerceByCorporation((CommerceTypes)c, corporation) * city.getTotalCommerceRateModifier((CommerceTypes)c) * owner.AI_commerceWeight((CommerceTypes)c, &city) / 100.0;
				for (int y = 0; y < NUM_YIELD_TYPES; y++)
					income += city.getCorporationYieldByCorporation((YieldTypes)y, corporation) * city.getBaseYieldRateModifier((YieldTypes)y) * owner.AI_yieldWeight((YieldTypes)y) / 100.0;
				income *= 1 + owner.getCorporationTraderouteModifier() / 100.0; // America likes corporations more.
				const double costs = city.calculateCorporationMaintenanceTimes100(corporation) * (100 + city.getMaintenanceModifier()) / 100.0 * (100 + owner.getInflationRate()) / 100.0 * owner.AI_commerceWeight(COMMERCE_GOLD) / 100.0;
				const int value = owner.AI_corporationValue(corporation, &city);
				if (std::abs(income - costs - value) > 10) // rounding
					failTest(__FILE__, __LINE__, std::string(info.getType()) + " of player " + std::to_string(i) + " with " + std::to_string(resources) + " resources: " + std::to_string(value) + " instead of " + std::to_string(income - costs));
				(value > 0 ? good : bad)++;
				compared++;
			}
		}
	}
	CHECK(compared > 15);
	CHECK(good > 0 && bad > 0);
}

TEST(the_ai_knows_what_corporations_earn_in_a_small_empire) { checkValuesForTheAI("ERA_MODERN", 100); }
TEST(the_ai_knows_what_corporations_earn_in_a_large_empire) { checkValuesForTheAI("ERA_MODERN", 40); }
TEST(the_ai_knows_what_corporations_earn_in_the_classical_era) { checkValuesForTheAI("ERA_CLASSICAL", 100); }

// For the whole empire, the AI takes the average costs of its cities.
TEST(courthouses_make_corporations_more_attractive)
{
	startGame("ERA_MODERN", 31);
	playTurns(3);
	CvPlayerAI& owner = player(0);
	owner.setCommercePercent(COMMERCE_GOLD, 50); // Only then, the AI values gold the same whether it gains or loses money.
	const CorporationTypes corporation = type<CorporationTypes>("CORPORATION_7");
	std::vector<CvCity*> cities;
	int loop;
	for (CvCity* city = owner.firstCity(&loop); city; city = owner.nextCity(&loop))
		cities.push_back(city);
	CHECK_USUAL(cities.size() > 1);
	if (cities.size() < 2)
		return;
	for (CvCity* city : cities)
		city->changeMaintenanceModifier(-city->getMaintenanceModifier());
	const int expensive = owner.AI_corporationValue(corporation);
	cities[0]->changeMaintenanceModifier(-50);
	const int cheaper = owner.AI_corporationValue(corporation);
	for (CvCity* city : cities)
		city->changeMaintenanceModifier(-50 - city->getMaintenanceModifier());
	const int cheap = owner.AI_corporationValue(corporation);
	CHECK(expensive < cheaper && cheaper < cheap);
	double costs = 0;
	for (const CvCity* city : cities)
		costs += city->calculateCorporationMaintenanceTimes100(corporation) * (100 + owner.getInflationRate()) / 100.0 * owner.AI_commerceWeight(COMMERCE_GOLD) / 100.0 / cities.size();
	if (std::abs(cheap - expensive - costs / 2) > 10) // rounding
		failTest(__FILE__, __LINE__, std::to_string(cheap - expensive) + " instead of " + std::to_string(costs / 2));
}
