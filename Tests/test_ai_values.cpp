#include "engine/WholeGame.h"

// How the AI rates resources, and how much a technology improves the supply with resources

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

struct TeamAccess : CvTeam
{
	static void learn(CvTeam& team, TechTypes tech) { (team.*&TeamAccess::processTech)(tech, 1); }
};

// The technologies of an era together supply the population that the setting of this era names.
TEST(the_techs_of_an_era_supply_its_target_population)
{
	startGame("ERA_ANCIENT", 4);
	const char* settings[] = {"ANCIENT", "CLASSICAL", "MEDIEVAL", "RENAISSANCE", "INDUSTRIAL", "MODERN", "FUTURE"};
	for (int era = 0; era < 7; era++)
	{
		const int target = 100 * GC.getDefineINT((std::string("TARGET_POPULATION_") + settings[era]).c_str());
		const int before = player(0).getTechValue();
		int techs = 0;
		for (int i = 0; i < GC.getNumTechInfos(); i++)
		{
			if (GC.getTechInfo((TechTypes)i).getEra() == era)
			{
				TeamAccess::learn(GET_TEAM((TeamTypes)0), (TechTypes)i);
				techs++;
			}
		}
		const int supplied = player(0).getTechValue() - before;
		CHECK(supplied <= target);
		CHECK(supplied > target - techs); // rounded down for every technology
	}
}

// In multiplayer, a text on the screen of one player may be the first to ask for the value of a resource.
TEST(asking_for_the_value_of_a_resource_changes_nothing)
{
	startGame("ERA_RENAISSANCE", 4);
	playTurns(3);
	SavedGame before, after;
	saveGame(before);
	for (int i = 0; i < 4; i++)
		for (int bonus = 0; bonus < GC.getNumBonusInfos(); bonus++)
			for (int change = -1; change <= 1; change++)
				player(i).AI_bonusVal((BonusTypes)bonus, change);
	saveGame(after);
	checkEqual(before, after, "after asking");
}

TEST(values_of_resources_do_not_depend_on_who_asks_first)
{
	startGame("ERA_RENAISSANCE", 4);
	playTurns(3);
	CvPlayerAI& rater = player(0);
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
	{
		const BonusTypes bonus = (BonusTypes)i;
		rater.AI_updateBonusValue(bonus);
		const int first = rater.AI_baseBonusVal(bonus, false);
		const int another = rater.AI_baseBonusVal(bonus, true);
		CHECK(another <= first);

		// The value of another one used to depend on whether someone had asked for the first one before.
		rater.AI_updateBonusValue(bonus);
		CHECK_EQUAL(another, rater.AI_baseBonusVal(bonus, true));
		CHECK_EQUAL(first, rater.AI_baseBonusVal(bonus, false));
	}
}

// Losing a resource costs as much as getting it back is worth. Otherwise, somebody could trade the same resource to and fro and
// earn something every time. The AI needs a certain number of each resource, and sometimes only a part of the last one.
TEST(losing_a_resource_costs_as_much_as_getting_it_back)
{
	startGame("ERA_RENAISSANCE", 5, ONE_CONTINENT);
	playTurns(5);
	int enough = 0, partly = 0, scarce = 0;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		CvCity* city = player.getCapitalCity();
		if (!city)
			continue;
		for (int wanted = 65; wanted < 700; wanted += 140) // hundredths of a resource
		{
			player.changeTechValue(player.getTotalPopulation() * 10000 / wanted - player.getTechValue());
			const int needed = player.getRealNumBonusNeededTimes100();
			for (int j = 0; j < GC.getNumBonusInfos(); j++)
			{
				const BonusTypes bonus = (BonusTypes)j;
				if (GET_TEAM(player.getTeam()).isBonusObsolete(bonus))
					continue;
				const int original = city->getFreeBonus(bonus);
				city->changeFreeBonus(bonus, 1);
				for (int count = player.getNumAvailableBonuses(bonus); count < 7; count++)
				{
					const int before = player.AI_baseBonusVal(bonus, true), gain = player.AI_bonusVal(bonus, 1, true);
					city->changeFreeBonus(bonus, 1);
					CHECK_EQUAL(count + 1, player.getNumAvailableBonuses(bonus));
					if (player.AI_baseBonusVal(bonus, true) != before)
						continue; // With one more, the cities need less happiness or health.
					const int loss = player.AI_bonusVal(bonus, -1, true), surplus = (count + 1) * 100 - needed;
					(surplus <= 0 ? scarce : surplus < 100 ? partly : enough)++;
					const int least = std::max(player.AI_baseBonusVal(bonus, false) / 5, 2) + player.AI_corporationBonusVal(bonus); // never for free
					if (loss < gain || loss > std::max(gain, least))
						failTest(__FILE__, __LINE__, std::string(GC.getBonusInfo(bonus).getType()) + ": has " + std::to_string(count) + ", needs " + std::to_string(needed)
							+ " hundredths, another one is worth " + std::to_string(gain) + ", losing it again costs " + std::to_string(loss));
				}
				city->changeFreeBonus(bonus, original - city->getFreeBonus(bonus));
			}
		}
	}
	CHECK_USUAL(enough > 100 && partly > 100 && scarce > 100);
}
