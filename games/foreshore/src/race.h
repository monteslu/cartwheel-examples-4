#pragma once
#include <stdbool.h>

enum { TITLE, RIDING, WON, BEATEN, SHOULDER, TRAFFIC };
enum { OPEN, PRO, CRUISE, SLALOM, CLASSES };
enum { FINISH = 1120, CARS = 7 };
enum { NONE, TOW, OVERTAKE, CLOSE, EXIT, SAVED, THROUGH, CENTRE, WIDE };
enum { GATES = 16, MISSED_TICKS = 150, GOLD_TICKS = 43 * 60, SILVER_TICKS = 49 * 60, BRONZE_TICKS = 58 * 60 };
enum { NO_MEDAL, BRONZE, SILVER, GOLD };
typedef struct {
  int station;
  float x, clearance;
} Gate;
extern const Gate gates[GATES];
int medal(int time);
typedef struct {
  int gate, missed, centres, clock, split[GATES];
  float line[GATES];
} TimeTrial;
typedef struct {
  int phase, ticks, passes, event, notice, mode;
  int drafting, exits, drift, side, lines, combo, streak, points, brushed;
  float s, x, vx, speed, rival, steer, tuck, slide;
  float rivalX, rivalSpeed, lean, tow, entry, awardAt, peak, penalty;
  bool wasSliding, passed, credited;
  TimeTrial trial;
} Race;
static inline bool solo(const Race *r) { return r->mode == CRUISE || r->mode == SLALOM; }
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

// Practice runs use a fresh Open state at each checkpoint. They never
// generate a finish time or write to the player's records.
enum { FREE_RIDE, LESSON_DRAFT, LESSON_CAR, LESSON_SLIDE };
enum { WAITING, TRYING, PASSED, RESETTING, READY_TO_RACE };
enum { NO_FAULT, OUTSIDE, TOO_SOON, TOO_LATE, MISSED_TUCK, HIT_CAR, LOST_WAKE };
typedef struct {
  int lesson, state, elapsed, delay, fault, retries;
  bool neutral;
} Practice;
void practiceStart(Practice *p, Race *r);
bool practiceStep(Practice *p, Race *r, float steer, bool tuck, bool slide);
