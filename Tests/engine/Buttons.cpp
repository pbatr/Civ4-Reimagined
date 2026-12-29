#include "Buttons.h"

namespace
{
	std::vector<CvWidgetDataStruct> buttons;

	// The first number of a button goes from 0 to count1 - 1, the second one from 0 to count2 - 1.
	void add(WidgetTypes button, int count1 = 1, int count2 = 1)
	{
		for (int i = 0; i < count1; i++)
			for (int j = 0; j < count2; j++)
				for (bool option : {false, true})
					buttons.push_back({ i, j, option, button });
	}

	void addAll()
	{
		const int techs = GC.getNumTechInfos();
		// Buttons that need no number, or the number of a tech
		for (int i = WIDGET_HELP_TECH_ENTRY; i <= WIDGET_HELP_WATER_WORK; i++)
			if (i != WIDGET_HELP_OBSOLETE_BONUS && i != WIDGET_HELP_OBSOLETE_SPECIAL && i != WIDGET_HELP_FREE_UNIT)
				add((WidgetTypes)i, techs);
		for (int i = WIDGET_HELP_FINANCE_NUM_UNITS; i <= WIDGET_HELP_FINANCE_GOLD_RESERVE; i++)
			add((WidgetTypes)i, 4, 2);
		for (int i : {WIDGET_LIBERATE_CITY, WIDGET_CITY_NAME, WIDGET_CONSCRIPT, WIDGET_AUTOMATE_CITIZENS, WIDGET_AUTOMATE_PRODUCTION, WIDGET_FLAG,
				WIDGET_HELP_MAINTENANCE, WIDGET_HELP_BONUS_RATIO, WIDGET_HELP_BONUS_SUM, WIDGET_HELP_NATIONALITY, WIDGET_HELP_DEFENSE, WIDGET_HELP_HEALTH,
				WIDGET_HELP_HAPPINESS, WIDGET_HELP_POPULATION, WIDGET_HELP_PRODUCTION, WIDGET_HELP_CULTURE, WIDGET_HELP_GREAT_PEOPLE,
				WIDGET_HELP_GREAT_GENERAL, WIDGET_HELP_SLAVERY_BAR, WIDGET_HELP_SELECTED, WIDGET_PRODUCTION_MOD_HELP, WIDGET_ANGRY_CITIZEN,
				WIDGET_HELP_POLLUTION_OFFSETS, WIDGET_HELP_SEA_PLOT_YIELD})
			add((WidgetTypes)i);

		add(WIDGET_TRAIN, GC.getNumUnitClassInfos());
		add(WIDGET_CONSTRUCT, GC.getNumBuildingClassInfos());
		add(WIDGET_CREATE, GC.getNumProjectInfos());
		add(WIDGET_MAINTAIN, GC.getNumProcessInfos());
		add(WIDGET_HURRY, GC.getNumHurryInfos());
		add(WIDGET_CITIZEN, GC.getNumSpecialistInfos(), 2);
		add(WIDGET_FREE_CITIZEN, GC.getNumSpecialistInfos(), 2);
		add(WIDGET_DISABLED_CITIZEN, GC.getNumSpecialistInfos());
		add(WIDGET_CHANGE_SPECIALIST, GC.getNumSpecialistInfos(), 2);
		add(WIDGET_RESEARCH, techs);
		add(WIDGET_TECH_TREE, techs);
		add(WIDGET_CHANGE_PERCENT, NUM_COMMERCE_TYPES, 2);
		add(WIDGET_CONTACT_CIV, 4);
		add(WIDGET_SCORE_BREAKDOWN, 4);
		add(WIDGET_CONVERT, GC.getNumReligionInfos(), 2);
		add(WIDGET_EMPHASIZE, GC.getNumEmphasizeInfos());
		add(WIDGET_HELP_RELIGION_CITY, GC.getNumReligionInfos());
		add(WIDGET_HELP_CORPORATION_CITY, GC.getNumCorporationInfos());
		add(WIDGET_HELP_OBSOLETE_BONUS, GC.getNumBonusInfos());
		add(WIDGET_HELP_OBSOLETE_SPECIAL, GC.getNumSpecialBuildingInfos());
		add(WIDGET_HELP_FREE_UNIT, 1, techs);
		add(WIDGET_HELP_IMPROVEMENT, techs, GC.getNumBuildInfos());
		add(WIDGET_HELP_DOMAIN_EXTRA_MOVES, techs, NUM_DOMAIN_TYPES);
		add(WIDGET_HELP_ADJUST, techs, NUM_COMMERCE_TYPES);
		add(WIDGET_HELP_TERRAIN_TRADE, techs, GC.getNumTerrainInfos());
		add(WIDGET_HELP_SPECIAL_BUILDING, techs, GC.getNumSpecialBuildingInfos());
		add(WIDGET_HELP_YIELD_CHANGE, techs, GC.getNumImprovementInfos());
		add(WIDGET_HELP_BONUS_REVEAL, techs, GC.getNumBonusInfos());
		add(WIDGET_HELP_CIVIC_REVEAL, techs, GC.getNumCivicInfos());
		add(WIDGET_HELP_PROCESS_INFO, techs, GC.getNumProcessInfos());
		add(WIDGET_HELP_FOUND_RELIGION, techs, GC.getNumReligionInfos());
		add(WIDGET_HELP_FOUND_CORPORATION, techs, GC.getNumCorporationInfos());
		add(WIDGET_PEDIA_JUMP_TO_UNIT, GC.getNumUnitInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_BUILDING, GC.getNumBuildingInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_BONUS, GC.getNumBonusInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_IMPROVEMENT, GC.getNumImprovementInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_CIVIC, GC.getNumCivicInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_CIV, GC.getNumCivilizationInfos(), 2);
		add(WIDGET_LEADERHEAD, 4, 4);
		add(WIDGET_LEADER_LINE, 4, 4);
		add(WIDGET_COMMERCE_MOD_HELP, NUM_COMMERCE_TYPES);

		for (int i : {WIDGET_PLOT_LIST_SHIFT, WIDGET_CITY_SCROLL, WIDGET_UNIT_NAME, WIDGET_CREATE_GROUP, WIDGET_DELETE_GROUP, WIDGET_MENU_ICON,
				WIDGET_ZOOM_CITY, WIDGET_END_TURN, WIDGET_UNIT_MODEL, WIDGET_PEDIA_BACK, WIDGET_PEDIA_FORWARD, WIDGET_PEDIA_MAIN, WIDGET_FOREIGN_ADVISOR,
				WIDGET_REVOLUTION, WIDGET_CLOSE_SCREEN, WIDGET_MINIMAP_HIGHLIGHT, WIDGET_HELP_SUSTAINABILITY_THRESHOLD,
				WIDGET_HELP_GW_RELATIVE_CONTRIBUTION, WIDGET_HELP_GW_INDEX, WIDGET_HELP_GW_UNHAPPY})
			add((WidgetTypes)i, 2);
		add(WIDGET_PLOT_LIST, 3);
		add(WIDGET_CITY_TAB, NUM_CITYTAB_TYPES);
		add(WIDGET_LAUNCH_VICTORY, GC.getNumVictoryInfos());
		add(WIDGET_HELP_RELIGION, GC.getNumReligionInfos(), 2);
		add(WIDGET_HELP_BUILDING, GC.getNumBuildingInfos(), 2);
		add(WIDGET_HELP_TRADE_ROUTE_CITY, 3, 2);
		add(WIDGET_HELP_ESPIONAGE_COST, GC.getNumEspionageMissionInfos());
		add(WIDGET_HELP_ENABLE_IDEOLOGIES, techs);
		add(WIDGET_HELP_POLLUTION_SOURCE, 16);
		add(WIDGET_HELP_PROMOTION, GC.getNumPromotionInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_PROMOTION, GC.getNumPromotionInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_TECH, techs);
		add(WIDGET_PEDIA_JUMP_TO_REQUIRED_TECH, techs);
		add(WIDGET_PEDIA_JUMP_TO_DERIVED_TECH, techs);
		add(WIDGET_PEDIA_JUMP_TO_UNIT_COMBAT, GC.getNumUnitCombatInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_LEADER, GC.getNumLeaderHeadInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_SPECIALIST, GC.getNumSpecialistInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_PROJECT, GC.getNumProjectInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_RELIGION, GC.getNumReligionInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_CORPORATION, GC.getNumCorporationInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_TERRAIN, GC.getNumTerrainInfos(), 2);
		add(WIDGET_PEDIA_JUMP_TO_FEATURE, GC.getNumFeatureInfos(), 2);
		add(WIDGET_TURN_EVENT, 5, 5);
		add(WIDGET_PEDIA_DESCRIPTION, CIVILOPEDIA_PAGE_CONCEPT, 3); // without the pages about concepts, they are in a file of the base game
		add(WIDGET_PEDIA_DESCRIPTION_NO_HELP, CIVILOPEDIA_PAGE_CONCEPT, 3);
	}
}

const std::vector<CvWidgetDataStruct>& allButtons()
{
	if (buttons.empty())
		addAll();
	return buttons;
}
