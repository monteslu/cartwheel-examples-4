#include "spring.h"
// Project a contact into the spring's frame. Use the same piecewise
// linear centreline and quarter-station headings as the renderer, but
// integrate only the few segments between here and the crossing.
static float fordHeading(float s) {
  float a = floorf(s * 4) * .25f;
  float start = courseHeading(CROWNLINE, a);
  return start + 4 * (s - a) * (courseHeading(CROWNLINE, a + .25f) - start);
}
typedef struct {
  float along, width;
} Gauge;
static Gauge fordGauge(float s, float x) {
  float axis = fordHeading(springStation);
  float yaw = fordHeading(s) - axis;
  float across = x * cosf(yaw), z = -x * sinf(yaw);
  int first = (int)fminf(s, springStation), last = (int)fmaxf(s, springStation);
  for (int i = first; i <= last; ++i) {
    float d = courseRun(CROWNLINE, i + 1) - courseRun(CROWNLINE, i);
    float l = fminf(1, fmaxf(0, s - i)) - fminf(1, fmaxf(0, springStation - i));
    float t = courseHeading(CROWNLINE, i + .5f) - axis;
    across += l * d * sinf(t);
    z += l * d * cosf(t);
  }
  return (Gauge){z - runnel(across), fordWidth(across)};
}
float ticksToFord(const Ride *r) {
  if (!r->trail || r->route != CROWNLINE || r->jump.id || r->skim.state != FORD_DRY || r->s < 79 ||
      r->s > springStation + 3 || r->bike.speed < 6.5f)
    return 0;
  float left = courseRun(CROWNLINE, springStation) - courseRun(CROWNLINE, r->s);
  left += runnel(r->x) - fordWidth(r->x) - .799f;
  return 60 * left / r->bike.speed;
}
static void loseSkim(Skim *skim) {
  if (skim->state == FORD_MANUAL || skim->state == FORD_EXIT)
    skim->notice = SKIM_MISS;
  skim->state = FORD_OFF;
}
// Start balancing on dry ground. Carry the front axle over the entire
// ford, then set it down on the far bank. Speed is taken at the instant
// of rear exit, before either bonus. A jump across cannot count as a skim.
static void skimFord(Ride *r, bool brake) {
  Skim *t = &r->skim;
  if (t->notice)
    --t->notice;
  if (r->route != CROWNLINE || r->jump.id || t->state >= FORD_SCORED || r->s < 98)
    return;
  if (t->state == FORD_EXIT) {
    if (r->setDown == MANUAL_NOTICE && !r->overBalance && !brake && r->phase == RACING) {
      t->state = FORD_SCORED;
      t->notice = SKIM_REPORT;
      t->gain = fminf(1.65f, .068f * t->speed);
      r->bike.speed += t->gain;
    } else if (!r->rear || r->overBalance || brake || r->phase != RACING)
      loseSkim(t);
    return;
  }
  if (r->s > 108) {
    loseSkim(t);
    return;
  }
  float yaw = atanf(r->slide / fmaxf(9, r->bike.speed));
  float fork = .799f * cosf(yaw), bar = .799f * sinf(yaw);
  float stride = trailSlope(CROWNLINE, r->s).metres;
  Gauge front = fordGauge(r->s + fork / stride, r->x + bar);
  if (t->state == FORD_DRY && front.along < -front.width)
    return;
  if (!r->rear || r->overBalance || brake || r->bike.airTicks || r->phase != RACING || r->frontLift < .18f) {
    loseSkim(t);
    return;
  }
  t->state = FORD_MANUAL;
  float rear = yaw + .61f * r->drift;
  Gauge back = fordGauge(r->s + (fork - 1.232f * cosf(rear)) / stride, r->x + bar - 1.232f * sinf(rear));
  if (fabsf(back.along) <= back.width)
    ++t->wet;
  if (back.along > back.width) {
    if (t->wet < 2 || front.along < front.width) {
      loseSkim(t);
      return;
    }
    t->speed = r->bike.speed;
    t->state = FORD_EXIT;
  }
}
