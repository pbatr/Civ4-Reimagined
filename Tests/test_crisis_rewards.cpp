// At the end of a crisis, the player chooses between several rewards.
#include "Testing.h"
#include "engine/MemoryStream.h"

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static int reward(const char* name)
{
	for (int i = 0; i < GC.getNumCrisisRewardInfos(); i++)
		if (strcmp(GC.getCrisisRewardInfo(i).getType(), name) == 0)
			return i;
	throw std::runtime_error(std::string("no reward ") + name);
}

// Player 0 is human, player 1 is an AI. Both have a city.
static void newGame()
{
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	for (int i = 0; i < 2; i++)
	{
		player(i).found(5 + 10 * i, 5);
		player(i).getCapitalCity()->setPopulation(6);
		player(i).setGold(0);
		player(i).resetInstabilityProgress();
	}
}

TEST(there_are_three_choices_after_every_crisis)
{
	newGame();
	CHECK(!player(0).canChooseCrisisReward(0));
	for (int crisis = 0; crisis < NUM_CRISIS_TYPES; crisis++)
	{
		player(0).endCrisis((CrisisTypes)crisis);
		int choices = 0;
		for (int i = 0; i < GC.getNumCrisisRewardInfos(); i++)
			choices += player(0).canChooseCrisisReward(i);
		CHECK_EQUAL(3, choices);
	}
	CHECK(!player(0).canChooseCrisisReward(-1));
	CHECK(!player(0).canChooseCrisisReward(GC.getNumCrisisRewardInfos()));
}

TEST(national_revival_starts_a_golden_age)
{
	newGame();
	player(0).endCrisis(CRISIS_POLITICAL);
	player(0).chooseCrisisReward(reward("CRISIS_REWARD_NATIONAL_REVIVAL"));
	CHECK_EQUAL(player(0).getGoldenAgeLength(), player(0).getGoldenAgeTurns());
	CHECK(!player(0).hasFreeCivicChange());
	CHECK_EQUAL(0, player(0).getGold());
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
}

TEST(reform_gives_a_free_civic_change)
{
	newGame();
	player(0).endCrisis(CRISIS_ECONOMIC);
	player(0).chooseCrisisReward(reward("CRISIS_REWARD_REFORM"));
	CHECK(player(0).hasFreeCivicChange());
	CHECK(!player(0).isGoldenAge());
	CHECK_EQUAL(0, player(0).getGold());
	CHECK_EQUAL(0, player(0).getInstabilityProgress());
}

TEST(reform_gives_research_for_the_current_tech)
{
	newGame();
	CvTeam& team = GET_TEAM(player(0).getTeam());
	player(0).getCapitalCity()->setPopulation(2);
	const int amount = 2 * GC.getCrisisRewardInfo(reward("CRISIS_REWARD_REFORM")).getResearchPerPopulation();
	const TechTypes tech = type<TechTypes>("TECH_MINING");
	CHECK(amount > 0);
	player(0).clearResearchQueue();
	player(0).pushResearch(tech);
	CHECK_EQUAL(tech, player(0).getCurrentResearch());
	CHECK(amount < team.getResearchLeft(tech));
	const int before = team.getResearchProgress(tech);
	player(0).endCrisis(CRISIS_HEALTH);
	player(0).chooseCrisisReward(reward("CRISIS_REWARD_REFORM"));
	CHECK_EQUAL(before + amount, team.getResearchProgress(tech));

	// Kept for the next tech
	player(0).clearResearchQueue();
	const int overflow = player(0).getOverflowResearch();
	player(0).endCrisis(CRISIS_HEALTH);
	player(0).chooseCrisisReward(reward("CRISIS_REWARD_REFORM"));
	CHECK_EQUAL(overflow + amount, player(0).getOverflowResearch());
}

TEST(iron_fist_gives_gold_and_units_but_causes_instability)
{
	for (bool goldenAge : {false, true})
	{
		newGame();
		const int ironFist = reward("CRISIS_REWARD_IRON_FIST");
		const int units = player(0).getNumUnits();
		if (goldenAge)
			player(0).changeGoldenAgeTurns(5);
		player(0).endCrisis(CRISIS_HEALTH);
		player(0).chooseCrisisReward(ironFist);
		CHECK_EQUAL(6 * GC.getCrisisRewardInfo(ironFist).getGoldPerPopulation(), player(0).getGold());
		CHECK_EQUAL(units + 1, player(0).getNumUnits());
		const int instability = player(0).getInstabilityThreshold() * GC.getCrisisRewardInfo(ironFist).getInstabilityPercent() / 100;
		CHECK(instability > 0);
		CHECK_EQUAL(instability, player(0).getPoliticalInstabilityProgress());
		CHECK_EQUAL(instability, player(0).getInstabilityProgress());
		CHECK(!player(0).hasFreeCivicChange());
	}
}

// For example with a popup that was still open on the next turn
TEST(only_one_reward_can_be_chosen)
{
	newGame();
	player(0).endCrisis(CRISIS_POLITICAL);
	player(0).chooseCrisisReward(-1);
	CHECK(player(0).isChoosingCrisisReward());
	player(0).chooseCrisisReward(reward("CRISIS_REWARD_REFORM"));
	CHECK(!player(0).isChoosingCrisisReward());
	player(0).chooseCrisisReward(reward("CRISIS_REWARD_NATIONAL_REVIVAL"));
	CHECK(!player(0).isGoldenAge());
}

TEST(the_ai_chooses_right_after_the_crisis)
{
	newGame();
	player(1).setGold(10000);
	player(1).changeEconomicInstabilityProgress(1000, "test");
	for (int turn = 0; turn <= GC.getGame().getCrisisLength(); turn++)
	{
		CHECK(!player(1).isChoosingCrisisReward());
		player(1).doTurn();
	}
	CHECK(!player(1).isCrisis());
	CHECK(!player(1).isChoosingCrisisReward());
	CHECK(player(1).isGoldenAge() || player(1).hasFreeCivicChange() || player(1).getPoliticalInstabilityProgress() > 0);
}

TEST(the_ai_golden_age_lasts_as_long_as_the_human_one)
{
	newGame();
	player(1).endCrisis(CRISIS_POLITICAL);
	player(1).chooseCrisisReward(reward("CRISIS_REWARD_NATIONAL_REVIVAL"), true);
	CHECK_EQUAL(player(1).getGoldenAgeLength() + 1, player(1).getGoldenAgeTurns());
}

TEST(a_choice_and_a_reform_survive_saving_and_loading)
{
	// Without cities: they write list sizes with 8 bytes in this 64-bit program, but read 4 as in the game.
	TestEngine::newGame({"CIVILIZATION_ENGLAND", "CIVILIZATION_FRANCE"});
	player(0).setHasFreeCivicChange(true);
	player(0).endCrisis(CRISIS_HEALTH);
	MemoryStream save;
	player(0).write(&save);
	save.Rewind();
	player(0).reset((PlayerTypes)0);
	CHECK(!player(0).isChoosingCrisisReward());
	CHECK(!player(0).hasFreeCivicChange());
	player(0).read(&save);
	CHECK(save.AtEnd());
	CHECK(player(0).isChoosingCrisisReward());
	CHECK(player(0).hasFreeCivicChange());
}

TEST(the_ai_prefers_a_golden_age_in_quiet_times)
{
	newGame();
	player(1).getCapitalCity()->setPopulation(10);
	player(1).setGold(10000);
	CHECK_EQUAL(0, GET_TEAM(player(1).getTeam()).getAnyWarPlanCount(true));
	player(1).endCrisis(CRISIS_POLITICAL);
	CHECK_EQUAL(reward("CRISIS_REWARD_NATIONAL_REVIVAL"), player(1).AI_bestCrisisReward());
}
