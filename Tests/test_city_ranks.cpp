#include "engine/WholeGame.h"

// Ranks of cities (for example the third largest city) are stored until something changes them. If something forgets
// to reset them, a computer that has asked for a rank before gets another answer than the others, and a multiplayer
// game runs out of sync.

struct Ranks : CvCity
{
	static bool populationValid(const CvCity& city) { return city.*&Ranks::m_bPopulationRankValid; }
	static bool baseYieldValid(const CvCity& city, int i) { return (city.*&Ranks::m_abBaseYieldRankValid)[i]; }
	static bool yieldValid(const CvCity& city, int i) { return (city.*&Ranks::m_abYieldRankValid)[i]; }
	static bool commerceValid(const CvCity& city, int i) { return (city.*&Ranks::m_abCommerceRankValid)[i]; }
};

typedef std::function<int(const CvCity&)> Value;

static int rank(const CvCity& city, const Value& value)
{
	const CvPlayer& owner = GET_PLAYER(city.getOwner());
	int result = 1, loop;
	for (CvCity* other = owner.firstCity(&loop); other; other = owner.nextCity(&loop))
		result += value(*other) > value(city) || (value(*other) == value(city) && other->getID() < city.getID());
	return result;
}

static void checkRanks(const std::string& when)
{
	const auto check = [&](const CvCity& city, const std::string& what, bool valid, int stored, const Value& value)
	{
		if (valid && stored != rank(city, value))
			failTest(__FILE__, __LINE__, "wrong " + what + " rank " + when + ": " + std::to_string(stored) + " instead of " + std::to_string(rank(city, value)));
	};
	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		int loop;
		for (CvCity* c = GET_PLAYER((PlayerTypes)i).firstCity(&loop); c; c = GET_PLAYER((PlayerTypes)i).nextCity(&loop))
		{
			if (Ranks::populationValid(*c))
				check(*c, "population", true, c->findPopulationRank(), [](const CvCity& city) { return city.getPopulation(); });
			for (int j = 0; j < NUM_YIELD_TYPES; j++)
			{
				const YieldTypes yield = (YieldTypes)j;
				if (Ranks::baseYieldValid(*c, j))
					check(*c, "base yield " + std::to_string(j), true, c->findBaseYieldRateRank(yield), [=](const CvCity& city) { return city.getBaseYieldRate(yield); });
				if (Ranks::yieldValid(*c, j))
					check(*c, "yield " + std::to_string(j), true, c->findYieldRateRank(yield), [=](const CvCity& city) { return city.getYieldRate(yield); });
			}
			for (int j = 0; j < NUM_COMMERCE_TYPES; j++)
			{
				const CommerceTypes commerce = (CommerceTypes)j;
				if (Ranks::commerceValid(*c, j))
					check(*c, "commerce " + std::to_string(j), true, c->findCommerceRateRank(commerce), [=](const CvCity& city) { return city.getCommerceRateTimes100(commerce); });
			}
		}
	}
}

static void ranksInAGame(const char* era, int seed, int turns)
{
	startGame(era, seed);
	for (int turn = 0; turn < turns && GC.getGame().getGameState() == GAMESTATE_ON; turn++)
	{
		calculateCityRanks();
		preventBankruptcy(50);
		playTurns(1);
		checkRanks("after a turn");
	}
}

TEST(ranks_of_cities_in_an_ancient_game) { ranksInAGame("ERA_ANCIENT", 1, 80); }
TEST(ranks_of_cities_in_a_renaissance_game) { ranksInAGame("ERA_RENAISSANCE", 4, 30); }
TEST(ranks_of_cities_in_a_modern_game) { ranksInAGame("ERA_MODERN", 6, 20); }

TEST(ranks_of_cities_that_change_hands)
{
	startGame("ERA_RENAISSANCE", 4);
	playTurns(15);
	GET_TEAM((TeamTypes)0).declareWar((TeamTypes)1, false, WARPLAN_TOTAL);
	for (int from : {1, 2, 0})
	{
		const PlayerTypes to = (PlayerTypes)(from == 0 ? 3 : 0);
		int loop;
		CvCity* city = GET_PLAYER((PlayerTypes)from).firstCity(&loop);
		if (!city)
			continue;
		calculateCityRanks();
		GET_PLAYER(to).acquireCity(city, from == 1, from != 1, false);
		checkRanks("after a city got a new owner");
		calculateCityRanks();
		if (CvCity* mine = GET_PLAYER(to).firstCity(&loop))
			mine->kill(true);
		checkRanks("after a city was destroyed");
	}
}
