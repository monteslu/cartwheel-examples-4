#include "ride.h"
#include <math.h>
int length(int route) { return 1080 + 630 * route + 90 * route * route; }
float path(int route, float s) {
  float t = s * (1 + .13f * route) + route * 89;
  return 5 * sinf(t * .037f) + 1.65f * sinf(t * .083f) + .59f * sinf(t * .164f);
}
float elevation(int route, float s) {
  // Integrate long pitches with different wavelengths and a rounded summit.
  // Subtract the linear endpoint error to anchor the finish exactly.
  const float drop[] = {2700, 5400, 10800};
  float end = length(route), grade = drop[route] / end;
  float f = .045f + .003f * route, h = .113f - .005f * route;
  float waves = .47f * sinf(f * s) / f + .27f * sinf(h * s) / h + .22f * sinf(.018f * s) / .018f;
  float tail = .47f * sinf(f * end) / f + .27f * sinf(h * end) / h + .22f * sinf(.018f * end) / .018f;
  return grade * (waves - s * (1 + tail / end));
}
float edge(int route, float s) {
  return 2.79f - .12f * route + .29f * cosf(s * .143f) + .22f * sinf(s * .38f);
}
float gate(int route, int i) {
  return (sinf(5.1f * i + route * 2) + .2f * cosf(i * 2.73f)) * (.85f + .32f * route);
}
void reset(Ride *r, int route, bool racing) {
  *r = (Ride){.route = route, .phase = racing ? RACING : SELECT, .rival = 6.5f, .speed = 8, .marker = 1};
}
void advance(Ride *r, int steer, bool pedal, bool brake, bool jump) {
  if (r->phase != RACING)
    return;
  r->tick++;
  float s = r->s;
  int k = r->route;
  float curve = (path(k, s + 4) + path(k, s - 4) - 2 * path(k, s)) / 16;
  float grade = (elevation(k, s - 2) - elevation(k, s + 2)) * .25f;
  r->lean += (steer - r->lean) * .12f;
  if (jump && r->height == 0)
    r->lift = 5;
  bool air = r->lift > 0 || r->height > 0;
  // The bike follows the tangent. Banking cancels only part of centrifugal drift.
  float force = steer * 19 - curve * r->speed * r->speed * .57f;
  r->slide += ((air ? .38f : 1) * force - r->slide * (air ? 1.6f : brake ? 6 : 3.6f)) / 60;
  r->x += r->slide / 60;
  if (air) {
    r->lift -= 14.f / 60;
    r->height += r->lift / 60;
    if (r->height < 0)
      r->height = r->lift = 0;
  } else {
    float rough = fminf(1, fmaxf(0, (fabsf(r->x) - .87f) * 1.15f));
    float target = 9.05f + fminf(6, grade * 1.3f) + (pedal ? 6 : 0) - rough * 9;
    r->speed = fmaxf(3, r->speed + (brake ? -17 : (target - r->speed) * .97f) / 60);
  }
  r->s += r->speed / 60;
  r->rival += (15.3f + 1.2f * k + 1.5f * sinf(r->tick * .011f)) / 60;
  if (r->notice)
    r->notice--;
  if (r->s >= 45 * r->marker && 45 * r->marker < length(k)) {
    float dx = fabsf(r->x - gate(k, r->marker++));
    if (dx < 1.05f) {
      r->chain++;
      r->gates++;
      r->result = air ? 2 : 1;
      r->speed = fminf(26, r->speed + 2 + r->result + fminf(2, r->chain * .5f));
    } else {
      r->chain = 0;
      r->result = 0;
      r->speed *= .86f;
    }
    r->notice = 52;
  }
  if (fabsf(r->x) > edge(k, r->s))
    r->phase = FALL;
  else if (r->s >= length(k))
    r->phase = r->s > r->rival ? FIRST : SECOND;
  else if (r->rival >= length(k))
    r->phase = SECOND;
}
