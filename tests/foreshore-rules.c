#include "race.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// Choose the approach at 10 Hz, hold each decision for six fixed ticks.
// Keep traffic, drafting and the rebound out of a slide in the replay.
static Race run(int mode, bool tuck, bool record) {
  Race r;
  raceClass(&r, mode);
  float target = mode == PRO ? 1.1f : 1.4f;
  int streak = 0;
  bool wake = false, hook = false, cross = false;
  while (r.phase == RIDING && r.ticks < 4800) {
    float aim = target;
    for (int j = 0; j < CARS; j++) {
      float d = traffic(j, r.ticks) - r.s;
      if (d > -9 && d < 50 && lane(j) > 0)
        aim = -target;
      if (d > -9 && d < 31)
        aim = -.23f * lane(j);
    }
    float bend = curve(r.s + r.speed * .09f) * r.speed * r.speed;
    float correction = bend * (mode == PRO ? 1 : .745f) + 6 * (aim - r.x) - 2.2f * r.vx;
    int dir = correction > 2 ? 1 : correction < -2 ? -1 : 0;
    int slide = fabsf(bend) > (mode == PRO ? 13 : 9) && r.speed > 23;
    if (record)
      printf("%d %d\n", dir, slide);
    for (int j = 0; j < 6 && r.phase == RIDING; j++) {
      ride(&r, dir, tuck, slide);
      assert(isfinite(r.speed) && r.speed >= 7 && r.speed <= 34);
      assert(r.points >= streak);
      assert(fabsf(r.rivalX) < 3.7f);
      assert(r.tow >= 0 && r.tow <= 1);
      if (r.notice == 75 && r.event == EXIT) {
        assert(r.speed <= r.entry + .06f && r.drift == 0);
        hook = true;
      }
      if (r.event == TOW)
        wake = true;
      if (r.event == OVERTAKE)
        cross = true;
      streak = r.points;
    }
  }
  fprintf(stderr, "mode %d phase %d ticks %d margin %.2f score %d exits %d passes %d streak %d\n", mode,
          r.phase, r.ticks, r.s - r.rival, r.points, r.exits, r.passes, r.streak);
  if (tuck) {
    assert(r.phase == WON && hook && cross);
    if (mode == OPEN)
      assert(wake);
    assert(r.passes >= 4 && r.exits >= 3 && r.streak >= 5);
    assert(r.s - r.rival > 0 && r.s - r.rival < 6);
  } else
    assert(r.phase == BEATEN);
  return r;
}

// Put the board on either side of a car's collision envelope.
// Test the front on impact and the rear bumper crossing once clear.
static void encounter(int car, float gap, bool collision, bool close) {
  Race r;
  start(&r);
  while (traffic(car, r.ticks) > 810)
    r.ticks++;
  r.s = traffic(car, r.ticks) + (collision ? -.3f : 2.21f);
  r.rival = r.s + 18;
  r.x = lane(car) - copysignf(gap, lane(car));
  ride(&r, 0, true, false);
  assert(r.phase == (collision ? TRAFFIC : RIDING));
  for (int i = 0; i < 8; i++)
    ride(&r, 0, true, false);
  assert(r.passes == (int)close);
  assert(r.points == (close ? 225 : 0));
}

int main(int argc, char **argv) {
  for (int i = 0; i < CARS; i++) {
    encounter(i, 1.28f, true, false);
    encounter(i, 1.37f, false, true);
    encounter(i, 2.39f, false, false);
  }
  Race r;
  start(&r);
  while (r.phase == RIDING && r.ticks < 600)
    ride(&r, 1, true, false);
  assert(r.phase == SHOULDER);
  int ticks = r.ticks;
  ride(&r, 0, true, false);
  assert(r.ticks == ticks);
  start(&r);
  assert(r.phase == RIDING && r.ticks == 0 && !r.notice && !r.passes && !r.points);
  r.s = 143;
  r.x = lane(0);
  ride(&r, 0, false, false);
  assert(r.phase == TRAFFIC);

  raceClass(&r, CRUISE);
  float gap;
  assert(coming(&r, &gap) < 0);
  for (int i = 0; i < 300; i++)
    ride(&r, 1, false, false);
  assert(r.phase == RIDING && fabsf(r.x) <= 4.018f);
  r.s = FINISH - .01f;
  ride(&r, 0, true, false);
  assert(r.phase == WON);

  start(&r);
  int sign = curve(3) > 0 ? 1 : -1;
  for (int i = 0; i < 5; i++)
    ride(&r, sign, false, true);
  ride(&r, 0, true, false);
  assert(r.exits == 0);
  r.drift = 46;
  r.wasSliding = true;
  r.entry = 24;
  ride(&r, 0, true, false);
  assert(r.exits == 0);
  r.drift = 23;
  r.wasSliding = true;
  ride(&r, 0, false, false);
  assert(r.exits == 0);
  r.drift = 23;
  r.wasSliding = true;
  r.awardAt = r.s + 5;
  ride(&r, 0, true, false);
  assert(r.exits == 0);
  start(&r);
  while (r.phase == RIDING && r.ticks < 4200)
    exhibition(&r);
  assert(r.phase == WON && r.exits > 3 && r.passed);
  bool print = argc > 1 && !strcmp(argv[1], "replay");
  Race race = run(OPEN, true, print);
  Race repeat = run(OPEN, true, false);
  assert(race.ticks == repeat.ticks && race.points == repeat.points);
  run(PRO, true, false);
  run(OPEN, false, false);
}
