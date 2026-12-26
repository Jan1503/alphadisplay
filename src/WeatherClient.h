#pragma once
// Loads the weather from open-meteo.com every 15 minutes, but not during music.
#include "Weather.h"

// Call from the loop task only.
void weatherLoop();
// False if there is no recent weather. Safe from any task.
bool weatherGet(Weather& out);
