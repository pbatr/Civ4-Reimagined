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
