#pragma once
#include <stdbool.h>
enum { SELECT, RACING, FIRST, SECOND, FALL };
typedef struct {
  int route, phase, tick, gates, chain, notice, result, marker, fallTicks;
  float s, speed, rival, x, slide, lean, height, lift;
} Ride;
int length(int route);
float path(int route, float s);
float elevation(int route, float s);
float edge(int route, float s);
float gate(int route, int i);
void reset(Ride *r, int route, bool racing);
void advance(Ride *r, int steer, bool pedal, bool brake, bool jump);
