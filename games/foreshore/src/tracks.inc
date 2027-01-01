// A slide leaves a faint film of urethane on the stones. Work in the
// road's own (cross-section, station) coordinates so the marks follow
// the crown and receive the same lighting as the asphalt. One row is
// 1/32 m. Clear the rows ahead of the board as the 16 m window moves.
enum { MARK_W = 640, MARK_H = 512, MARK_STRIDE = 4 * MARK_W };
typedef struct {
  float x, s, pressure;
} Contact;
static struct {
  const Race *run;
  int tick, marked, active;
  float station, last;
  Contact wheel[4];
} trace;
static void wipeMarks(void) {
  if (tracks && trace.active) {
    memset(tracks->pixels, 0, MARK_H * MARK_STRIDE);
    t3_texture_clear_update_ranges(tracks);
    t3_texture_add_update_rect(tracks, 0, 0, MARK_W, MARK_H);
    tracks->version++;
  }
  grit.count = 0;
  memset(&trace, 0, sizeof trace);
}
static t3_texture *newTracks(void) {
  t3_texture *film = t3_data_texture_new(MARK_W, MARK_H, NULL);
  memset(film->pixels, 0, MARK_H * MARK_STRIDE);
  film->min_filter = film->mag_filter = T3_LINEAR;
  film->wrap_t = film->wrap_s = T3_REPEAT;
  return film;
}
// Pressure is per wheel. Leave the low side of each truck heavier
// and taper the ends during breakaway and recovery.
static void stroke(Contact a, Contact b) {
  float dx = b.x - a.x, ds = b.s - a.s;
  float scale = 1 / fmaxf(.000001f, dx * dx + ds * ds);
  int u0 = (int)floorf(64 * (fminf(a.x, b.x) + 5 - .051f));
  int u1 = (int)ceilf(64 * (fmaxf(a.x, b.x) + 5 + .051f));
  int v0 = (int)floorf(32 * (fminf(a.s, b.s) - .051f));
  int v1 = (int)ceilf(32 * (fmaxf(a.s, b.s) + .051f));
  for (int row = v0; row < v1; row++) {
    uint8_t *strip = tracks->pixels + (row & (MARK_H - 1)) * MARK_STRIDE;
    float y = (row + .5f) / 32 - a.s;
    for (int u = u0; u < u1; u++) {
      if (u < 0 || u >= MARK_W)
        continue;
      float x = (u + .5f) / 64 - 5 - a.x;
      float t = fmaxf(0, fminf(1, (x * dx + y * ds) * scale));
      float h = x - t * dx, w = y - t * ds;
      float contact = 1 - ease((h * h + w * w - .00023f) / .00151f);
      float load = a.pressure + (b.pressure - a.pressure) * t;
      strip[u * 4] = (uint8_t)fmaxf(strip[u * 4], 255 * (load * contact));
    }
  }
}
static void skateTrace(const Race *run) {
  // One sample per physics tick, including slow motion and attract.
  if (!tracks)
    return;
  if (trace.run != run || run->ticks != trace.tick + 1 || run->s < trace.station ||
      run->s - trace.station > .7f)
    wipeMarks();
  float pressure = ease((run->slide - .315f) / .591f) * ease((run->speed - 5) / 13);
  if (trace.active && run->s - trace.last > 13)
    wipeMarks();
  bool connect = trace.run == run && trace.tick + 1 == run->ticks;
  trace.run = run;
  trace.tick = run->ticks;
  if (!connect)
    trace.station = run->s;
  int begin = (int)floorf(32 * (trace.station - .58f));
  int clear = (int)floorf(32 * (trace.station + .99f));
  int end = (int)floorf(32 * (run->s + .99f));
  trace.station = run->s;
  if (pressure > 0) {
    trace.marked++;
    trace.active = 1;
    trace.last = run->s;
  }
  advanceGrit();
  if (trace.active)
    for (int i = clear; i < end; i++)
      memset(tracks->pixels + (i & (MARK_H - 1)) * MARK_STRIDE, 0, MARK_STRIDE);
  if (run->penalty > .037f || pressure > 0 || trace.wheel[0].pressure > 0) {
    float slide = ease(run->slide / .891f);
    float lean = run->lean + (run->side - run->lean) * slide;
    t3_quat frame = boardFrame(run->s, run->x, slipAngle(lean, slide));
    for (int k = 0; k < 4; k++) {
      float side = (k & 1) ? 1 : -1, axle = k < 2 ? 1 : -1;
      float turn = axleTurn(axle, lean, slide);
      P corner = t3_vec3_apply_quat(
          PT(.123f * side * cosf(turn), 0, .344f * axle - .123f * side * sinf(turn)), frame);
      scatter(run, add(at(run->s, run->x, 0), corner), k, pressure);
      float s = run->s - corner.z;
      float centre = floorf(s);
      float roadX = road(centre) + (road(centre + 1) - road(centre)) * (s - centre);
      float x = road(run->s) + run->x + corner.x - roadX;
      float force = pressure * (.777f + .093f * axle - .127f * side * run->side);
      Contact here = {x, s, force};
      if (connect && trace.wheel[k].pressure > 0)
        stroke(trace.wheel[k], here);
      trace.wheel[k] = here;
    }
  }
  if (!trace.active)
    return;
  int first = begin & (MARK_H - 1), span = end - begin;
  int count = span > MARK_H - first ? MARK_H - first : span;
  t3_texture_add_update_rect(tracks, 0, first, MARK_W, count);
  if (span > count)
    t3_texture_add_update_rect(tracks, 0, 0, MARK_W, span - count);
  tracks->version++;
}
