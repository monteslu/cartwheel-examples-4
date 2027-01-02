// A spring cuts the inside of the first hairpin. Work in metres on a
// fixed horizontal plane. Station coordinates would shear and widen the
// flow at the outside of the bend, particularly below the cliff edge.
#include "spring.h"
static P springOrigin, springBank, springRun;
static void locateSpring(void) {
  springBank = lateral(bearing(springStation), 1);
  springRun = along(bearing(springStation), 1);
  springOrigin = centerline(springStation);
  springOrigin.y = elevation(route, springStation);
}
static bool atFord(float s) { return route == CROWNLINE && s > 97 && s < 108; }
static P waterPoint(float x, float z, float level) {
  P q = add(springOrigin, add(mul(springBank, x), mul(springRun, z)));
  q.y += level;
  return q;
}
static float fordStage(float x) {
  // Absolute head along the stream, independent of the crossfall of
  // the trail. Soft steps over sills alternate with shallow runs.
  if (x < -9.6f) {
    // The plume strikes a broken ledge 8.2 m below the trail and
    // then runs down the much steeper face of the lower bluff.
    float u = -9.6f - x;
    return -8.22f - u * 1.57f - 1.12f * turnProgress((u - .64f) / 2.19f) -
           .93f * turnProgress((u - 11.3f) / 3.8f) + .74f * turnProgress((u - 16.8f) / 3.33f);
  }
  if (x < -2.8f) {
    float t = (-2.8f - x) / 7.2f;
    return -.82254f - t * (3.2f + 4.905f * t);
  }
  float y = -.012f + x * .114f + .015f * sinf(2.3f * x);
  y -= .489f * turnProgress((-x - .94f) / 1.86f);
  float lip = turnProgress((-x - 2.08f) / .72f);
  y += lip * .296f * (x + 2.8f);
  y += .174f * turnProgress((x - 1.03f) / .91f);
  y += .736f * turnProgress((x - 1.91f) / .88f);
  y += .372f * turnProgress((x - 2.66f) / 1.16f);
  y += .581f * turnProgress((x - 4.84f) / .89f);
  y += .18f * turnProgress((x - 5.68f) / 1.69f);
  return y;
}
static float fordMargin(P point) {
  P d = t3_vec3_sub(point, springOrigin);
  float x = dot(d, springBank);
  return fabsf(dot(d, springRun) - runnel(x)) - fordWidth(x);
}
static float wetStone(float s, P p) {
  if (!atFord(s))
    return 0;
  P d = t3_vec3_sub(p, springOrigin);
  float x = dot(d, springBank);
  float apron = turnProgress((-x - 2.3f) * .38f);
  float bank = .12f * tuftField(d.x * 2.36f, d.z * 2.56f);
  return turnProgress((.57f + 1.92f * apron - fordMargin(p) + bank) * (1.76f - 1.22f * apron)) *
         turnProgress((8.38f - x) * 1.31f);
}
static P scourFord(float s, P p) {
  if (!atFord(s))
    return p;
  P d = t3_vec3_sub(p, springOrigin);
  float x = dot(d, springBank);
  if (x < -6) {
    if (x < -47 || d.y < -79)
      return p;
    float groove = fordMargin(p);
    float rock = tuftField(.76f * x, .61f * dot(d, springRun));
    float notch = turnProgress((2.28f - groove + .34f * rock) * .60f);
    float strength = turnProgress((-x - 6) * .43f) * turnProgress((x + 47) / 8);
    float channel = fordStage(x) - .67f + .57f * rock;
    p.y += fminf(0, channel - d.y) * notch * strength;
    return p;
  }
  if (x > 8.2f)
    return p;
  float z = dot(d, springRun);
  float w = fordWidth(x), u = fabsf(z - runnel(x));
  float edge = u - w;
  if (edge > .91f)
    return p;
  float bank = turnProgress((edge + .52f) * 1.35f);
  float shelf = turnProgress((x + 6) * .93f) * turnProgress((8.2f - x) * .79f);
  float trough = turnProgress((.91f - edge) * 1.41f);
  float cut = turnProgress((fabsf(x) - 1.57f) * .84f);
  float grain = .71f * tuftField(4.92f * x, 3.1f * z) + .55f * tuftField(1.83f * x + .73f, 1.59f * z);
  float bed = fordStage(x) - .114f - .16f * cut + (.162f + .239f * cut) * bank;
  bed += (.018f + .095f * cut + .044f * bank) * grain;
  // Do not pull the cliff up under the falling water.
  if (x < -2.8f)
    bed = fminf(d.y, bed - .38f * (-x - 2.8f));
  p.y += (bed - d.y) * trough * shelf;
  return p;
}
