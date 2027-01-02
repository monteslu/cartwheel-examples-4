// Flatten distance along the ground onto a small strip. The horizontal
// displacement of each station is measured against the current heading.
// The orange side is the actual edge, even when a second line opens up.
static float stripX(float metres) { return 205 + 132 * tanhf(metres / 9.4f); }
static float marginAtWheel(void) { return dropRim(&g, g.s) + bankSide(g.route) * g.x; }
static void directMap(void) {
  enum { N = 26 };
  cw_vertex2d v[2 * (N + 1)];
  uint32_t idx[6 * N];
  cw_vec2 centre[N + 1], drop[N + 1], fork[N + 1];
  float start = wheelDistance(g.s);
  int k = g.route, side = bankSide(k);
  float left = wheelDistance(length(k)) - start;
  float range = fminf(left, 26);
  P pivot = centerline(g.s), right = lateral(bearing(g.s), 1);
  float s = floorf(g.s);
  for (int j = 0; j <= N; j++) {
    float t = (float)j / N;
    float distance = start + t * range;
    while (s + 1 < length(k) && wheelDistance(s + 1) < distance)
      ++s;
    float a = wheelDistance(s), b = wheelDistance(s + 1);
    float at = s + fminf(1, fmaxf(0, (distance - a) / fmaxf(.001f, b - a)));
    float x = dot(difference(centerline(at), pivot), right), y = 239 - t * 137;
    float scale = .72f + .28f * cosf(bearing(at) - bearing(g.s));
    centre[j] = V(stripX(x), y);
    drop[j] = V(stripX(x - side * dropRim(&g, at) * scale), y);
    fork[j] = V(stripX(x + (g.river.open ? ridgeApex(at) : outsideLine(k, at)) * scale), y);
    cw_vec2 bank = V(stripX(x + side * (g.river.open ? ridgeLimit(at, 1) : edge(k, at)) * scale), y);
    v[2 * j] = (cw_vertex2d){drop[j], V(0, 0), C(0xd67a502c)};
    v[2 * j + 1] = (cw_vertex2d){bank, V(0, 0), C(0x8feedd99)};
    if (j) {
      uint32_t n = 2 * j;
      uint32_t cell[] = {n - 2, n - 1, n, n, n - 1, n + 1};
      memcpy(idx + 6 * (j - 1), cell, sizeof cell);
    }
  }
  bool warning = marginAtWheel() < .61f;
  box(205, 154, 304, 214, INK);
  railTitle(heavy, "DIRECT", 73, 74, 24, 1.3f, CW_WHITE);
  char str[16];
  snprintf(str, sizeof str, "%d m", (int)ceilf(range));
  label(heavy, warning ? "EDGE" : str, 299, 75, 23, .5f, warning ? APRICOT : AQUA);
  cw_r2d_triangles((cw_texture){0}, v, 2 * (N + 1), idx, 6 * N);
  cw_r2d_polyline(drop, N + 1, warning ? 5 : 3.6f, false, warning ? C(0xff442bff) : APRICOT);
  cw_r2d_polyline(fork, N + 1, 2.3f, false, C(0xa5d3c0ca));
  cw_r2d_polyline(centre, N + 1, 3, false, CW_WHITE);
  float x = stripX(g.x), aim = x + 10 * tanhf(.3f * g.slide);
  cw_vec2 tip = V(aim, 221);
  cw_r2d_arc(V(x, 239), 0, 11, 0, 6.2831853f, 20, C(0x081523ff));
  cw_r2d_line(V(x, 239), tip, 8, C(0x081523ff));
  cw_r2d_line(V(x, 239), tip, 4, AQUA);
  cw_r2d_arc(V(x, 239), 0, 7, 0, 6.2831853f, 20, AQUA);
}
