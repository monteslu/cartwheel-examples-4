#include "race.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static void run(bool tuck, bool replay) {
  Race r;
  start(&r);
  while (r.phase == RIDING && r.ticks < 5000) {
    float target = 1.45f;
    for (int j = 0; j < CARS; j++) {
      float d = traffic(j, r.ticks) - r.s;
      if (d > -7 && d < 85 && lane(j) > 0)
        target = -1.6f;
    }
    float bend = curve(r.s + r.speed * .09f) * r.speed * r.speed;
    float correction = bend + 6 * (target - r.x) - 2.2f * r.vx;
    int dir = correction > 2 ? 1 : correction < -2 ? -1 : 0;
    int slide = fabsf(bend) > 10.6f && r.speed > 24;
    if (replay)
      printf("%d %d\n", dir, slide);
    for (int j = 0; j < 6 && r.phase == RIDING; j++)
      ride(&r, dir, tuck, slide);
  }
  assert(r.phase == (tuck ? WON : BEATEN));
  fprintf(stderr, "%d ticks phase %d at %.2f x %.2f rival %.2f\n", r.ticks, r.phase, r.s, r.x, r.rival);
}
int main(int argc, char **argv) {
  (void)argv;
  Race r;
  start(&r);
  while (r.phase == RIDING && r.ticks < 600)
    ride(&r, 1, true, false);
  assert(r.phase == SHOULDER);
  start(&r);
  assert(r.phase == RIDING && r.ticks == 0);
  r.s = 143;
  r.x = lane(0);
  ride(&r, 0, false, false);
  assert(r.phase == TRAFFIC);
  run(true, argc > 1);
  run(false, false);
}
