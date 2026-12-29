#pragma once
#include "TestEngine.h"
#include "CvDLLWidgetData.h"

// Every button and every other thing on the screen that has a help text or can be clicked, with every number that it can have.
// Leaves out the buttons for the orders of units, see canClick in HumanPlayer.h.
const std::vector<CvWidgetDataStruct>& allButtons();
