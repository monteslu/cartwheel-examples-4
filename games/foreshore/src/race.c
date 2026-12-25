#include "race.h"
#include <math.h>

// A coastal descent with long sweepers and tighter, linked bends.
float road(float s) {
  return 18 * sinf(.017f * s + .38f) + 7.8f * sinf(.041f * s - 1.8f) + 5 * sinf(.029f * s + 1);
}
float grade(float s) { return -.102f * s + 1.65f * cosf(.033f * s); }
float heading(float s) { return atanf(.5f * (road(s + 1) - road(s - 1))); }
float curve(float s) { return (heading(s + 3) - heading(s - 3)) / 6; }
float lane(int i) { return ((i == 2 || i == 5) ? 1 : -1) * 1.93f; }
float traffic(int i, int tick) {
  const float launch[CARS] = {144, 378, 615, 827, 1090, 1392, 1617};
  return launch[i] - tick * (12 + i % 3) / 60.f;
}
void start(Race *r) { *r = (Race){.phase = RIDING, .speed = 13, .rival = 9, .x = .94f}; }
void ride(Race *r, int steer, bool tuck, bool slide) {
  if (r->phase != RIDING)
    return;
  r->ticks++;
  r->steer += (steer - r->steer) * .19f;
  r->tuck += ((tuck && !slide) - r->tuck) * .16f;
  r->slide += (slide - r->slide) * .20f;
  float v = r->speed;
  float gravity = 1.45f + 5 * (grade(r->s) - grade(r->s + 1));
  float drag = v * v * (.0053f - .0034f * r->tuck);
  r->speed = fmaxf(7, v + (gravity - drag - 8 * r->slide) / 60);
  float bend = curve(r->s) * v * v;
  r->vx += (r->steer * (12 + 8 * r->slide) - bend - 2.85f * r->vx) / 60;
  r->x += r->vx / 60;
  r->s += r->speed / 60;
  r->rival += (20.6f - 85 * fabsf(curve(r->rival))) / 60;
  if (fabsf(r->x) > 3.96f)
    r->phase = SHOULDER;
  for (int i = 0; i < CARS; i++) {
    float d = traffic(i, r->ticks) - r->s;
    float gap = fabsf(lane(i) - r->x);
    if (fabsf(d) < 2.38f && gap < 1.31f)
      r->phase = TRAFFIC;
    if (d < -2.38f && d + (r->speed + 12 + i % 3) / 60 >= -2.38f && gap < 2.2f)
      r->passes++;
  }
  if (r->phase == RIDING && (r->s >= FINISH || r->rival >= FINISH))
    r->phase = r->s >= r->rival ? WON : BEATEN;
}
