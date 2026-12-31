#include "engine/WholeGame.h"

// How many units of a kind a player can have

static CvPlayerAI& player(int i) { return GET_PLAYER((PlayerTypes)i); }

static int trainAsManyAsPossible(const char* civilization)
{
	TestEngine::newGame({civilization, "CIVILIZATION_FRANCE"}, "ERA_MEDIEVAL");
	player(0).found(5, 5);
	CvCity* city = player(0).getCapitalCity();
	const UnitTypes elephant = (UnitTypes)GC.getCivilizationInfo(player(0).getCivilizationType()).getCivilizationUnits(type<UnitClassTypes>("UNITCLASS_WAR_ELEPHANT"));
	for (int i = 0; i < GC.getNumTechInfos(); i++)
		if (GC.getTechInfo((TechTypes)i).getEra() <= type<EraTypes>("ERA_MEDIEVAL"))
			GET_TEAM((TeamTypes)0).setHasTech((TechTypes)i, true, (PlayerTypes)0, false, false);
	for (int i = 0; i < GC.getNumBonusInfos(); i++)
		city->changeFreeBonus((BonusTypes)i, 1);
	int trained = 0;
	while (trained < 8 && city->canTrain(elephant))
	{
		player(0).initUnit(elephant, 5, 5);
		trained++;
	}
	CHECK_EQUAL(trained, player(0).getUnitClassCount(type<UnitClassTypes>("UNITCLASS_WAR_ELEPHANT")));
	return trained;
}

TEST(only_india_can_have_more_than_three_war_elephants)
{
	CHECK_EQUAL(3, trainAsManyAsPossible("CIVILIZATION_CHINA"));
	CHECK_EQUAL(8, trainAsManyAsPossible("CIVILIZATION_INDIA"));
}
