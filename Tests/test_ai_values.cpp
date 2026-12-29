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

TEST(another_resource_of_the_same_kind_is_worth_less)
{
	startGame("ERA_RENAISSANCE", 4);
	playTurns(3);
	CvPlayerAI& rater = player(0);
	int differences = 0;
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
	{
		const BonusTypes bonus = (BonusTypes)i;
		rater.AI_updateBonusValue(bonus);
		const int first = rater.AI_baseBonusVal(bonus, false);
		const int another = rater.AI_baseBonusVal(bonus, true);
		CHECK(another <= first);
		differences += another < first;

		// The value of another one was the full value if someone had asked for the first one before.
		rater.AI_updateBonusValue(bonus);
		CHECK_EQUAL(another, rater.AI_baseBonusVal(bonus, true));
		CHECK_EQUAL(first, rater.AI_baseBonusVal(bonus, false));
	}
	CHECK(differences > 10);
}
