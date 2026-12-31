#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// The texts of the finance advisor explain every cost. The parts have to add up to the total, and the totals to what the player really pays.

static CvRandom dice;
static int upTo(int end) { return dice.get((unsigned short)end); }

static std::vector<int> numbers(void (CvGameTextMgr::*build)(CvWStringBuffer&, PlayerTypes), PlayerTypes player)
{
	CvWStringBuffer text;
	(GAMETEXT.*build)(text, player);
	std::vector<int> result;
	std::wistringstream stream(text.getCString());
	for (int number; stream >> number;)
		result.push_back(number);
	return result;
}

static void changeSomething(CvPlayerAI& player)
{
	for (int i = 0; i < GC.getNumCivicInfos(); i++)
		if (upTo(4) == 0)
			player.setCivics((CivicOptionTypes)GC.getCivicInfo((CivicTypes)i).getCivicOptionType(), (CivicTypes)i);
	player.changeExtraUnitCost(upTo(20) - player.getExtraUnitCost());
	player.changeGoldPerMilitaryUnit(upTo(2) * 50 - player.getGoldPerMilitaryUnit());
	int loop;
	for (CvCity* city = player.firstCity(&loop); city; city = player.nextCity(&loop))
	{
		city->setPopulation(1 + upTo(15));
		city->setHasCorporation((CorporationTypes)upTo(GC.getNumCorporationInfos()), true, false, false);
		city->changeFreeBonus((BonusTypes)upTo(GC.getNumBonusInfos()), 1);
		for (int i = 0; i < 3; i++)
			player.initUnit(type<UnitTypes>("UNIT_WARRIOR"), city->getX(), city->getY());
	}
	// Some units leave the country.
	CvMap& map = GC.getMap();
	for (int i = 0, away = upTo(8); i < map.numPlots() && away > 0; i++)
	{
		const CvPlot* plot = map.plotByIndex(i);
		if (plot->isWater() || plot->isPeak() || plot->isOwned() || plot->getNumUnits() > 0)
			continue;
		player.initUnit(type<UnitTypes>("UNIT_WARRIOR"), plot->getX(), plot->getY());
		away--;
	}
	player.updateMaintenance();
}

static void checkFinances(const char* era, int turns, int seed)
{
	seed += getenv("SEED") ? atoi(getenv("SEED")) : 0;
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_UNIT_COST", L"%d3", L"", L"");
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_UNIT_COST_2", L" %d3", L"", L"");
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_UNIT_COST_3", L" %d1", L"", L"");
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_UNIT_COST_4", L" %d1", L"", L"");
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_SUPPLY_COST", L"%d3 %d5", L"", L"");
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_CITY_MAINT_COST", L"%d1 %d2 %d3 %d4 %d5", L"", L"");
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_CIVIC_UPKEEP_COST", L"%d2", L"", L"");
	gDLL->addText("TXT_KEY_FINANCE_ADVISOR_INFLATION", L"%d1 %d2 %d5", L"", L"");
	startGame(era, seed, ISLANDS);
	playTurns(turns);
	dice.init(seed);
	int inflated = 0, supplied = 0;
	for (int round = 0; round < 25; round++)
		for (int i = 0; i < 4; i++)
		{
			const PlayerTypes id = (PlayerTypes)i;
			CvPlayerAI& player = GET_PLAYER(id);
			if (!player.isAlive())
				continue;
			if (round > 0)
				changeSomething(player);
			player.updateInflationRate();
			int total = 0;
			std::vector<int> list;
			const auto check = [&](const char* name, int tolerance)
			{
				int sum = 0;
				for (size_t j = 0; j + 1 < list.size(); j++)
				{
					sum += list[j];
					if (list[j] < 0)
						failTest(__FILE__, __LINE__, std::string(name) + " has a negative part: " + std::to_string(list[j]));
				}
				if (list.empty() || abs(sum - list.back()) > tolerance)
					failTest(__FILE__, __LINE__, std::string(name) + ": the parts are " + std::to_string(sum) + ", the total is " + (list.empty() ? "missing" : std::to_string(list.back())));
				else
					total += list.back();
			};
			list = numbers(&CvGameTextMgr::buildFinanceUnitCostString, id);
			check("units", 1);
			// Only people read this. The AI pays less for supply.
			const SlotStatus status = GC.getInitCore().getSlotStatus(id);
			const bool disabled = player.isHumanDisabled();
			player.setHumanDisabled(false);
			GC.getInitCore().setSlotStatus(id, SS_TAKEN);
			CHECK(player.isHuman());
			list = numbers(&CvGameTextMgr::buildFinanceAwaySupplyString, id);
			const int forPeople = total;
			check("supply", 0);
			supplied += total > forPeople;
			total = forPeople;
			GC.getInitCore().setSlotStatus(id, status);
			player.setHumanDisabled(disabled);
			total += player.calculateUnitSupply() * (100 + player.getInflationRate()) / 100;
			list = numbers(&CvGameTextMgr::buildFinanceCityMaintString, id);
			CHECK_EQUAL(5, (int)list.size());
			check("cities", 0);
			list = numbers(&CvGameTextMgr::buildFinanceCivicUpkeepString, id);
			CHECK_EQUAL(1, (int)list.size());
			total += list.empty() ? 0 : list[0];
			if (abs(total - player.calculateInflatedCosts()) > 3)
				failTest(__FILE__, __LINE__, "The totals are " + std::to_string(total) + ", the costs are " + std::to_string(player.calculateInflatedCosts()));
			list = numbers(&CvGameTextMgr::buildFinanceInflationString, id);
			CHECK_EQUAL(3, (int)list.size());
			CHECK_EQUAL(player.calculateInflatedCosts(), list[0] + list[2]);
			inflated += list[1] > 0;
		}
	CHECK(inflated > 0);
	CHECK_USUAL(supplied > 0);
}

TEST(finances_of_a_classical_game) { checkFinances("ERA_CLASSICAL", 40, 3); }
TEST(finances_of_an_industrial_game) { checkFinances("ERA_INDUSTRIAL", 10, 5); }
TEST(finances_of_a_modern_game) { checkFinances("ERA_MODERN", 5, 9); }

// Python decides about the gold, and the Celts get more of it.
TEST(captured_cities_bring_gold)
{
	for (const bool celts : {false, true})
	{
		startGame("ERA_CLASSICAL", 3);
		playTurns(1);
		CvPlayer& winner = GET_PLAYER((PlayerTypes)0);
		CvPlayer& loser = GET_PLAYER((PlayerTypes)1);
		winner.changeLootCityModifier((celts ? 100 : 0) - winner.getLootCityModifier());
		CvCity* city = loser.getCapitalCity();
		city->setPopulation(6);
		GC.getGame().setGameTurn(GC.getGame().getGameTurn() + 25); // half of the gold, because the city is young
		GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, NO_WARPLAN);
		const int gold = winner.getGold();
		winner.acquireCity(city, true, false, true);
		const int least = (20 + 6 * 10) / 2, most = least + 50, factor = celts ? 2 : 1;
		CHECK(winner.getGold() - gold >= least * factor);
		CHECK(winner.getGold() - gold <= (most + 2) * factor);
	}
}
