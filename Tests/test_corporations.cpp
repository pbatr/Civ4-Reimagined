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
