#pragma once
// Loads the headlines of ZEIT ONLINE every 15 minutes, but not during music.
#include "News.h"

// Call from the loop task only.
void newsLoop();
// Number of recent headlines. Safe from any task.
int newsCount();
// Copies the headlines, false if there are none
bool newsGet(News& out);
