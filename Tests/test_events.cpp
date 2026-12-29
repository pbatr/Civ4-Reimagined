#include "engine/WholeGame.h"
#include "CvGameTextMgr.h"

// Lets every random event that is possible at the moment happen to every player, and then plays on.
static void letAllEventsHappen(const char* era, int turns, int seed)
{
	startGame(era, seed);
	playTurns(turns);
	std::set<int> happened;
	for (int i = 0; i < 4; i++)
	{
		CvPlayerAI& player = GET_PLAYER((PlayerTypes)i);
		for (int trigger = 0; trigger < GC.getNumEventTriggerInfos(); trigger++)
		{
			const CvEventTriggerInfo& info = GC.getEventTriggerInfo((EventTriggerTypes)trigger);
			for (int j = 0; j < info.getNumEvents() && player.isAlive(); j++)
			{
				const EventTypes event = (EventTypes)info.getEvent(j);
				EventTriggeredData* data = player.initTriggeredData((EventTriggerTypes)trigger);
				if (!data)
					break;
				const int id = data->getID();
				player.AI_chooseEvent(id);
				CvWStringBuffer text;
				GAMETEXT.setEventHelp(text, event, id, player.getID());
				if (player.canDoEvent(event, *data))
				{
					player.applyEvent(event, id);
					happened.insert(event);
				}
				player.deleteEventTriggered(id);
			}
		}
	}
	if (getenv("SHOW_TURNS"))
		printf("%d of %d events happened\n", (int)happened.size(), GC.getNumEventInfos());
	CHECK((int)happened.size() > GC.getNumEventInfos() / 10);
	for (const std::string& problem : TestEngine::textProblems())
		failTest(__FILE__, __LINE__, problem);
	playTurns(5);
}

TEST(events_of_an_ancient_game) { letAllEventsHappen("ERA_ANCIENT", 40, 1); }
TEST(events_of_a_renaissance_game) { letAllEventsHappen("ERA_RENAISSANCE", 10, 4); }
TEST(events_of_a_modern_game) { letAllEventsHappen("ERA_MODERN", 6, 6); }
