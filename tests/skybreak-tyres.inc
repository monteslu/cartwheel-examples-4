#include <stdint.h>
#include "../games/skybreak/src/wheeltrack.inc"

static void checkTyres(void) {
  static WheelTrack w;
  TreadPoint row[RUT_WINDOW] = {{0}};
  // Put the wheel across the ring seam, out on a wide bank. Verify
  // the same lateral precision at both edges and across a byte carry.
  const int base = 3 * RUT_RING;
  const float m = (float)base / RUT_RATE;
  layTrack(&w, m - .5f, m + .5f, -8.6f, -7.4f, .43f, 1.7f, 0, 1);
  readTrack(&w, row, base - 32, m + .5f);
  for (int i = 0; i < 64; ++i) {
    float f = (i + .5f) / 64;
    assert(fabsf(contactLine(row[i]) - (-8.6f + 1.2f * f)) < .0005f);
    assert(fabsf(row[i].load - 127 * (.43f + 1.27f * f)) < .51f);
    assert(fabsf(row[i].scrub - 255 * f) < .51f);
  }
  // Replay hides the future, then restores it on returning to live.
  TreadPoint last = row[63];
  memset(row, 0, sizeof row);
  readTrack(&w, row, base - 32, m);
  assert(row[31].load && !row[32].load && !row[63].load);
  readTrack(&w, row, base - 32, m + .5f);
  assert(!memcmp(&row[63], &last, sizeof last));
  // Branch in mid-air. Resuming on another line cannot leave a section
  // of old tread, or a stripe connecting the take-off and landing.
  layTrack(&w, m, m + .125f, -8, -8, 1, 0, 0, 0);
  layTrack(&w, m + .125f, m + .375f, -8, 1, 0, 1.6f, 0, 0);
  layTrack(&w, m + .375f, m + .5f, 1, 1, 2.7f, 2.7f, 1.8f, 1.8f);
  memset(row, 0, sizeof row);
  readTrack(&w, row, base - 32, m + .5f);
  assert(row[31].load);
  for (int i = 32; i < 56; ++i)
    assert(!row[i].load);
  for (int i = 56; i < 64; ++i)
    assert(contactLine(row[i]) == 1 && row[i].load == 255 && row[i].scrub == 255);
  // Large discontinuities are restarts, even with weight
  // on the rear wheel. Test one full wrap and a trailing empty window.
  layTrack(&w, m + .5f, m + 212, 1, 2, 1, 1, 0, 0);
  assert(w.first == w.stop);
  for (int i = 0; i < 775; ++i)
    layTrack(&w, m + 212 + i, m + 213 + i, .5f, .5f, 1, 1, 0, 0);
  assert(w.stop - w.first == RUT_RING);
  memset(row, 0, sizeof row);
  readTrack(&w, row, w.first - RUT_WINDOW, m + 987);
  for (int i = 0; i < RUT_WINDOW; ++i)
    assert(!row[i].load);
  readTrack(&w, row, w.stop - RUT_WINDOW, m + 987);
  for (int i = 0; i < RUT_WINDOW; ++i)
    assert(contactLine(row[i]) == .5f && row[i].load == 127);
}
