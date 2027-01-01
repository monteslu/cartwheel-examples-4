#pragma once
#include <stdbool.h>

enum { TITLE, RIDING, WON, BEATEN, SHOULDER, TRAFFIC };
enum { OPEN, PRO, CRUISE, CLASSES };
enum { FINISH = 1120, CARS = 7 };
enum { NONE, TOW, OVERTAKE, CLOSE, EXIT, SAVED };
typedef struct {
  int phase, ticks, passes, event, notice, mode;
  int drafting, exits, drift, side, lines, combo, streak, points, brushed;
  float s, x, vx, speed, rival, steer, tuck, slide;
  float rivalX, rivalSpeed, lean, tow, entry, awardAt, peak, penalty;
  bool wasSliding, passed, credited;
} Race;
float road(float s);
float grade(float s);
float heading(float s);
float curve(float s);
float lane(int car);
float traffic(int car, int tick);
void start(Race *race);
void raceClass(Race *race, int mode);
void ride(Race *race, float steer, bool tuck, bool slide);
int coming(const Race *race, float *metres);
bool canRelease(const Race *race);
void exhibition(Race *race);
