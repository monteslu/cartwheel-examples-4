// A wheel's track is a curve on the terrain. Store its lateral position
// every 1/64 m along the odometer. No dependence on how wide the bank is,
// or on which three metre blocks of grass are resident this frame.
// Half a kilometre covers the six-second replay plus a camera look back.
enum { RUT_RATE = 64, RUT_WINDOW = 4096, RUT_RING = 512 * RUT_RATE };
typedef struct {
  uint8_t hi, lo, load, scrub;
} TreadPoint;
_Static_assert(sizeof(TreadPoint) == 4, "wheel positions and contact must fit one RGBA texel");
typedef struct {
  int first, stop;
  TreadPoint data[RUT_RING];
} WheelTrack;

static float contactLine(TreadPoint p) { return (p.hi * 256 + p.lo - 32768) / 1024.f; }
static int rutLimit(float distance) { return (int)ceilf(distance * RUT_RATE - .5f); }
static void layTrack(WheelTrack *w, float start, float end, float x0, float x1, float load0,
                     float load1, float slip0, float slip1) {
  int from = rutLimit(start), to = rutLimit(end);
  // Only consecutive physics samples can share a segment. A restart,
  // warp or a new branch from rewind must not join across the intervening gap.
  if (end - start > 3 || to < w->first || from > w->stop) {
    w->first = w->stop = to < from ? to : from;
    if (end - start > 3)
      return;
  }
  w->stop = to;
  if (w->first < to - RUT_RING)
    w->first = to - RUT_RING;
  if (to <= from)
    return;
  float speed = 1.f / ((end - start) * RUT_RATE);
  for (int k = from; k < to; ++k) {
    float f = (k + .5f - start * RUT_RATE) * speed;
    float x = x0 + (x1 - x0) * f;
    TreadPoint r = {0};
    if (load0 > 0 && load1 > 0 && fabsf(x) < 32) {
      unsigned q = (unsigned)fminf(65535, 32768.5f + x * 1024);
      float weight = load0 + (load1 - load0) * f;
      float skid = fmaxf(0, slip0 + (slip1 - slip0) * f);
      r = (TreadPoint){q >> 8, q & 255, fminf(255, weight * 127.f + .5f), fminf(255, skid * 255.f + .5f)};
    }
    w->data[(unsigned)k % RUT_RING] = r;
  }
}
// Read only up to the current rear contact. Scrubbing a replay must
// neither reveal the future nor destroy what was recorded there.
static void readTrack(const WheelTrack *w, TreadPoint *row, int origin, float distance) {
  int from = w->first > origin ? w->first : origin;
  int to = rutLimit(distance);
  if (to > w->stop)
    to = w->stop;
  if (to > origin + RUT_WINDOW)
    to = origin + RUT_WINDOW;
  while (from < to) {
    int offset = (unsigned)from % RUT_RING;
    int count = RUT_RING - offset;
    if (count > to - from)
      count = to - from;
    memcpy(row + (from - origin), w->data + offset, count * sizeof *row);
    from += count;
  }
}
