// Trace the actual rock/water intersection. A texel stores proximity
// to the nearest strand, its seaward direction and whether the rock
// belongs to a streamed cliff section or a permanent offshore island.
// Reuse the chart for the whole run, extending it on opening Kestrel.
enum { SOUND_W = 1024, SOUND_H = 2048, SHOAL = 28 };
static t3_texture *soundings;
static void chart(void) {
  soundings = t3_data_texture_new(SOUND_W, SOUND_H, NULL);
  memset(soundings->pixels, 255, SOUND_W * SOUND_H * 4);
  soundings->flip_y = false;
  soundings->min_filter = soundings->mag_filter = T3_LINEAR;
  soundings->wrap_s = soundings->wrap_t = T3_CLAMP_TO_EDGE;
}
static void strand(P shore, bool cliff) {
  // 1.5 m cells. Leave room for outer skerries on the east side.
  float x = (shore.x + 240) / 1.5f - .5f;
  float y = (shore.z + 1788) / 1.5f - .5f;
  if (x < -SHOAL || x > SOUND_W + SHOAL || y < -SHOAL || y > SOUND_H + SHOAL)
    return;
  uint8_t *map = soundings->pixels;
  for (int j = (int)y - SHOAL; j <= (int)y + SHOAL; ++j) {
    if ((unsigned)j >= SOUND_H)
      continue;
    float dy = j - y;
    for (int i = (int)x - SHOAL; i <= (int)x + SHOAL; ++i) {
      if ((unsigned)i >= SOUND_W)
        continue;
      float dx = i - x;
      float r2 = dx * dx + dy * dy;
      uint8_t *cell = map + (j * SOUND_W + i) * 4;
      float prev = cell[0] * (SHOAL / 255.f);
      if (r2 >= prev * prev)
        continue;
      float d = sqrtf(r2);
      float scale = 126 / fmaxf(1, d);
      cell[0] = (uint8_t)(d * (255.f / SHOAL) + .5f);
      cell[1] = (uint8_t)(127.5f + dx * scale);
      cell[2] = (uint8_t)(127.5f + dy * scale);
      cell[3] = cliff ? 255 : 0;
    }
  }
}
static void contour(P a, P b, P c, bool cliff) {
  bool highA = a.y > -138, highB = b.y > -138, highC = c.y > -138;
  if (highA == highB && highB == highC)
    return;
  // Put the lone vertex on one side of sea level first.
  if (highA == highB) {
    P q = a;
    a = c;
    c = q;
  } else if (highA == highC) {
    P q = a;
    a = b;
    b = q;
  }
  P start = add(a, mul(t3_vec3_sub(b, a), (-138 - a.y) / (b.y - a.y)));
  P end = add(a, mul(t3_vec3_sub(c, a), (-138 - a.y) / (c.y - a.y)));
  P delta = t3_vec3_sub(end, start);
  int n = 1 + (int)(hypotf(delta.x, delta.z) / 1.07f);
  for (int j = 0; j < n; j++)
    strand(add(start, mul(delta, (j + .5f) / n)), cliff);
}
