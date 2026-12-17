#pragma once
#include "match.h"
bool arena_init(void *user);
void arena_frame(const Match *g, int time, bool title, int art);
Pt screen_at(Pt p, float height);
float wall_top(int j);
Pt prop_point(const Orb *a);
