#pragma once
#include "cartwheel/render3d.h"
#include "match.h"
void champions_init(cw_node root);
void champions_frame(const Match *match, int tick, bool title, int art, float tilt);
