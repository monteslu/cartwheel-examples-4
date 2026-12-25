#pragma once
#include <stdbool.h>

enum { TITLE, RIDING, WON, BEATEN, SHOULDER, TRAFFIC };
enum { FINISH = 1120, CARS = 7 };
typedef struct {
  int phase, ticks, passes;
  float s, x, vx, speed, rival, steer, tuck, slide;
} Race;
float road(float s);
float grade(float s);
float heading(float s);
float curve(float s);
float lane(int car);
float traffic(int car, int tick);
void start(Race *race);
void ride(Race *race, int steer, bool tuck, bool slide);
