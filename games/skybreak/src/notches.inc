// On the high road the rock has broken away on the outside of seven
// crests. The singletrack stays open on the inside of every cut.
const Notch notches[NOTCHES] = {{18, 643.2f, 648.71f, 1.12f},   {20, 178.6f, 184.76f, 1.04f},
                                {22, 449.1f, 456.92f, 1.08f},   {23, 760.2f, 768.9f, 1.14f},
                                {25, 1205.6f, 1215.2f, 1.19f},  {26, 1319.53f, 1327.68f, .91f},
                                {27, 1392.18f, 1400.93f, 1.03f}};
int crossingAt(float s) {
  for (int i = 0; i < NOTCHES; i++)
    if (s >= notches[i].start - 13 && s <= notches[i].end + 14)
      return i;
  return -1;
}
int notchFor(int spot) {
  for (int i = 0; i < NOTCHES; i++)
    if (spot == notches[i].spot)
      return i;
  return -1;
}
float trailEdge(int k, float s) {
  float rim = downhillEdge(k, s);
  if (k != CROWNLINE)
    return rim;
  int i = crossingAt(s);
  if (i < 0)
    return rim;
  const Notch *g = &notches[i];
  float x = s - g->start, y = g->end - s;
  float l = g->end - g->start;
  float entry = ease(x, -.18f, .33f * l), exit = ease(y, -.29f, .37f * l);
  float side = g->width + .082f * sinf(1.507f * s) + .047f * sinf(.621f * s - .15f);
  return rim + (fminf(rim, side) - rim) * entry * exit;
}
// Integrate only the part of this tick where the tyres are beyond the
// lip. The distance travelled downhill is horizontal, so the depth of
// the ravine cannot increase the score.
static float exposedPart(float a, float b) {
  if (a < 0 && b < 0)
    return 1;
  if (a >= 0 && b >= 0)
    return 0;
  return fminf(a, b) / (fminf(a, b) - fmaxf(a, b));
}
static void crossNotch(Ride *r, float s, float x, bool air, bool clean) {
  CliffGap *gap = &r->gap;
  if (gap->notice)
    --gap->notice;
  if (r->route != CROWNLINE)
    return;
  // Crossing the lip is not enough. Give the rider the full rollout
  // to hold the line before scoring, in both Trail and Big Air.
  if (gap->pending) {
    if (r->phase != RACING || (r->jump.id && !r->jump.rank)) {
      gap->pending = gap->rollout = 0;
      gap->width = gap->metres = 0;
      return;
    }
    if (--gap->rollout == 0) {
      gap->notice = CLIFF_REPORT;
      gap->last = gap->metres;
      gap->site = gap->pending;
      gap->pending = 0;
      ++gap->runs;
    }
    return;
  }
  if (!air) {
    gap->flight = 0;
    gap->width = gap->metres = 0;
    if (!r->bike.airTicks)
      return;
    int i = crossingAt(s);
    if (i < 0 || s > notches[i].start + 1 || (r->jump.id && r->jump.id != notches[i].spot + 1))
      return;
    gap->flight = i + 1;
  }
  if (!gap->flight)
    return;
  int i = gap->flight - 1;
  float a = trailEdge(CROWNLINE, s) + x;
  float b = trailEdge(CROWNLINE, r->s) + r->x;
  float distance = courseRun(CROWNLINE, r->s) - courseRun(CROWNLINE, s);
  gap->metres += distance * exposedPart(a, b);
  gap->width = fmaxf(gap->width, -b);
  if (r->bike.airTicks)
    return;
  gap->flight = 0;
  if (!clean || r->phase != RACING || gap->metres < CLIFF_MIN || gap->width < .26f ||
      r->s < .5f * (notches[i].end + notches[i].start))
    return;
  gap->pending = i + 1;
  gap->rollout = ROLLOUT;
}
