// Emperor difficulty in games that only the AI plays, such as the ones of Tests/civic_lab.py. As in the real game, AI players keep the
// costs of AI_HANDICAP and get the bonuses that the difficulty of the game has for them. Most penalties are only for people.
#include "engine/WholeGame.h"

struct Costs
{
	int units, techs, warrior, growth, civicChange, crisisThreshold, freeTechs, startUnits, gold;
};

static std::vector<Costs> costs(const char* handicap)
{
	TestEngine::GameRules rules;
	rules.handicap = handicap;
	rules.aiHandicap = "HANDICAP_NOBLE";
	startGame("ERA_ANCIENT", 3, ONE_CONTINENT, rules);
	CHECK_EQUAL(type<HandicapTypes>(handicap), GC.getGame().getHandicapType());
	std::vector<Costs> all;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& p = GET_PLAYER((PlayerTypes)i);
		CvTeamAI& team = GET_TEAM(p.getTeam());
		CHECK(!p.isHuman());
		CHECK_EQUAL(type<HandicapTypes>("HANDICAP_NOBLE"), p.getHandicapType());
		Costs c = {};
		c.units = p.getUnitCostMultiplier();
		c.techs = team.getResearchCost(type<TechTypes>("TECH_MONARCHY"));
		c.warrior = p.getProductionNeeded(type<UnitTypes>("UNIT_AXEMAN"));
		c.growth = p.getGrowthThreshold(5);
		c.civicChange = p.calculateCivicChangeGold(1000);
		c.crisisThreshold = p.getInstabilityThreshold();
		for (int tech = 0; tech < GC.getNumTechInfos(); tech++)
			c.freeTechs += team.isHasTech((TechTypes)tech);
		c.startUnits = p.getNumUnits();
		c.gold = p.getGold();
		all.push_back(c);
	}
	return all;
}

TEST(emperor_helps_every_ai_player)
{
	const std::vector<Costs> noble = costs("HANDICAP_NOBLE"), emperor = costs("HANDICAP_EMPEROR");
	for (int i = 0; i < 4; i++)
	{
		const Costs& n = noble[i];
		const Costs& e = emperor[i];
		if (getenv("SHOW_TURNS"))
			printf("player %d, Noble -> Emperor: units %d -> %d, tech %d -> %d, axeman %d -> %d, growth %d -> %d, civics %d -> %d, crisis at %d -> %d, "
				"technologies %d -> %d, first units %d -> %d, gold %d -> %d\n", i, n.units, e.units, n.techs, e.techs, n.warrior, e.warrior, n.growth, e.growth,
				n.civicChange, e.civicChange, n.crisisThreshold, e.crisisThreshold, n.freeTechs, e.freeTechs, n.startUnits, e.startUnits, n.gold, e.gold);
		CHECK(e.units < n.units);
		CHECK(e.techs > n.techs); // Technologies cost more for everybody, so that the world develops more slowly.
		CHECK(e.warrior < n.warrior);
		CHECK(e.growth < n.growth);
		CHECK(e.civicChange < n.civicChange);
		CHECK(e.crisisThreshold > n.crisisThreshold);
		CHECK(e.freeTechs >= n.freeTechs);
		CHECK(e.startUnits > n.startUnits);
	}
}
