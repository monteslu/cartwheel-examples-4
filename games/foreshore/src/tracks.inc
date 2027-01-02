// A slide leaves a faint film of urethane on the stones. Work in the
// road's own (cross-section, station) coordinates so the marks follow
// the crown and receive the same lighting as the asphalt. One row is
// 1/32 m. Clear the rows ahead of the board as the 16 m window moves.
enum { MARK_W = 640, MARK_H = 512, MARK_STRIDE = 4 * MARK_W };
typedef struct {
  float x, s, pressure;
} Contact;
typedef struct {
  int marked, active;
  float station, last;
  Contact wheel[4];
} TraceBand;
static struct {
  const Race *run;
  int tick;
  TraceBand line[2];
} trace;
static bool marksPresent(void) { return trace.line[0].active || trace.line[1].active; }
static void wipeMarks(void) {
  if (tracks && marksPresent()) {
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
static void stroke(Contact a, Contact b, int channel) {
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
      int offset = u * 4 + channel;
      strip[offset] = (uint8_t)fmaxf(strip[offset], 255 * (load * contact));
    }
  }
}
// Use independent red and green channels so a rider well ahead of the
// other cannot erase a slide or leave a second copy on a later bend.
static void traceBoard(const Race *run, bool blue, bool connect) {
  int channel = blue ? 1 : 0;
  TraceBand *band = &trace.line[channel];
  float station = blue ? run->rival : run->s;
  float cross = blue ? run->rivalX : run->x;
  float speed = blue ? run->rivalSpeed : run->speed;
  float plant = blue ? run->blue.slide * run->blue.hand : run->plant;
  float pressure = ease((fabsf(plant) - .315f) / .591f) * ease((speed - 5) / 13);
  if (band->active && station - band->last > 13) {
    for (int u = channel; u < MARK_H * MARK_STRIDE; u += 4)
      tracks->pixels[u] = 0;
    t3_texture_clear_update_ranges(tracks);
    t3_texture_add_update_rect(tracks, 0, 0, MARK_W, MARK_H);
    tracks->version++;
    *band = (TraceBand){0};
    connect = false;
  }
  if (!connect)
    band->station = station;
  int begin = (int)floorf(32 * (band->station - .58f));
  int clear = (int)floorf(32 * (band->station + .99f));
  int end = (int)floorf(32 * (station + .99f));
  band->station = station;
  if (pressure > 0) {
    band->marked++;
    band->active = 1;
    band->last = station;
  }
  if (band->active)
    for (int i = clear; i < end; i++) {
      uint8_t *strip = tracks->pixels + (i & (MARK_H - 1)) * MARK_STRIDE;
      for (int u = channel; u < MARK_STRIDE; u += 4)
        strip[u] = 0;
    }
  if ((!blue && run->penalty > .037f) || pressure > 0 || band->wheel[0].pressure > 0) {
    float hand = copysignf(1, plant);
    float slide = ease(fabsf(plant) / .891f);
    float lean = blue ? run->blue.lean : run->lean;
    lean += (hand - lean) * slide;
    t3_quat frame = boardFrame(station, cross, boardYaw(run, blue, lean, slide));
    for (int k = 0; k < 4; k++) {
      float side = (k & 1) ? 1 : -1, axle = k < 2 ? 1 : -1;
      float turn = axleTurn(axle, lean, slide);
      P corner = t3_vec3_apply_quat(
          PT(.123f * side * cosf(turn), 0, .344f * axle - .123f * side * sinf(turn)), frame);
      scatter(run, add(at(station, cross, 0), corner), k, pressure, blue);
      float s = station - corner.z;
      float centre = floorf(s);
      float roadX = road(centre) + (road(centre + 1) - road(centre)) * (s - centre);
      float x = road(station) + cross + corner.x - roadX;
      float force = pressure * (.777f + .093f * axle - .127f * side * hand);
      Contact here = {x, s, force};
      if (connect && band->wheel[k].pressure > 0)
        stroke(band->wheel[k], here, channel);
      band->wheel[k] = here;
    }
  }
  if (!band->active)
    return;
  int first = begin & (MARK_H - 1), span = end - begin;
  int count = span > MARK_H - first ? MARK_H - first : span;
  t3_texture_add_update_rect(tracks, 0, first, MARK_W, count);
  if (span > count)
    t3_texture_add_update_rect(tracks, 0, 0, MARK_W, span - count);
  tracks->version++;
}
static void skateTrace(const Race *run) {
  // One sample per physics tick, including slow motion and attract.
  if (!tracks)
    return;
  bool connect =
      trace.run == run && run->ticks == trace.tick + 1 && run->s >= trace.line[0].station &&
      run->s - trace.line[0].station <= .7f &&
      (solo(run) || (run->rival >= trace.line[1].station && run->rival - trace.line[1].station <= .7f));
  if (!connect)
    wipeMarks();
  trace.run = run;
  trace.tick = run->ticks;
  advanceGrit();
  traceBoard(run, false, connect);
  if (!solo(run))
    traceBoard(run, true, connect);
}
