// The flags stand outside the tread. Leave the span open for riders
// airborne at the timing line. Sample the same wind phase on a replay.
enum { FLAG_ROWS = 32, FLAG_COLS = 12, FLAG_VERTS = 6 * FLAG_ROWS * FLAG_COLS };
typedef struct {
  P top, axis, out, wind;
  float phase, light;
  int start;
} TimingPole;
static TimingPole timing[2][2];
static t3_mesh *riverGate[2];

static void billow(TimingPole p, int tick, P *position, Tint *colour) {
  float t = tick / 60.f;
  P cloth[FLAG_ROWS + 1][FLAG_COLS + 1];
  // Integrate along a row of the fly instead of pushing every vertex
  // sideways. The length of the fabric stays fixed as a fold passes.
  for (int y = 0; y <= FLAG_ROWS; y++) {
    float v = (float)y / FLAG_ROWS;
    P knot = add(p.top, mul(p.axis, -.162f - 2.416f * v));
    cloth[y][0] = knot;
    float gust = .31f + .17f * sinf(3.77f * t + p.phase - v);
    for (int x = 1; x <= FLAG_COLS; x++) {
      float u = (float)x / FLAG_COLS;
      float wave = sinf(7.36f * u - t * 10.3f + v * 3.8f + p.phase);
      float fold = sinf(14.5f * u - t * 13.1f - v * 2.2f - p.phase);
      float yaw = gust + .71f * wave * u + .18f * fold;
      float sag = -.236f * u + .084f * fold;
      P seam = add(add(p.out, mul(p.wind, yaw)), mul(p.axis, sag));
      knot = add(knot, mul(unit(seam), .637f / FLAG_COLS));
      cloth[y][x] = knot;
    }
  }
  for (int y = 0; y < FLAG_ROWS; y++) {
    for (int x = 0; x < FLAG_COLS; x++) {
      P a = cloth[y][x], b = cloth[y + 1][x], c = cloth[y + 1][x + 1], d = cloth[y][x + 1];
      P normal = unit(cross(t3_vec3_sub(c, a), t3_vec3_sub(d, b)));
      float shine = fabsf(dot(normal, day.direction));
      unsigned dye = x == 0 || x == FLAG_COLS - 1  ? 0xea5114
                     : ((y / 4 + (x - 1) / 5) & 1) ? 0xf5f3ec
                                                   : 0x101725;
      // Diffuse transmission through the weave lights the reverse side.
      Tint col = irradiance(t3_color_hex(dye), (.12f + .61f * shine) * p.light, .29f);
      const P face[] = {a, b, c, c, d, a};
      for (int i = 0; i < 6; i++) {
        *position++ = face[i];
        *colour++ = col;
      }
    }
  }
}
static void raceFlags(int wire, float station) {
  P up = uphillNormal(station, incline(station));
  float angle = bearing(station);
  for (int i = 0; i < 2; i++) {
    int side = 2 * i - 1;
    float x = side * (edge(route, station) + .19f);
    P foot = ground(station, x);
    P out = lateral(angle, side);
    P axis = unit(add(up, mul(out, .092f)));
    P tip = add(foot, mul(axis, 4.6f));
    rod(add(foot, mul(axis, -.56f)), tip, .045f, .033f, 0x1c2428, 9);
    rod(add(foot, mul(axis, -.28f)), add(foot, mul(axis, .51f)), .078f, .06f, 0xe75813, 10);
    for (int j = 0; j < 5; j++) {
      P clip = add(tip, mul(axis, -.156f - .604f * j));
      rod(clip, add(clip, mul(axis, -.043f)), .046f, .046f, 0xa5a9a6, 9);
    }
    rod(add(tip, mul(axis, -.153f)), tip, .049f, .051f, 0xff631f, 9);
    if (n + FLAG_VERTS > MAXV)
      CW_FATAL("Timing poles exceed the course batch");
    timing[wire][i] =
        (TimingPole){tip, axis, out, unit(cross(axis, out)), i ? 1.2f : 5.34f, cloudCover(tip), n};
    billow(timing[wire][i], 0, xyz + n, rgb + n);
    n += FLAG_VERTS;
  }
  riverGate[wire] = (t3_mesh *)flush();
}
static void riverFinish(void) {
  riverGate[0] = riverGate[1] = NULL;
  if (route != CROWNLINE || !uncut)
    return;
  raceFlags(0, RIVER_FINISH);
  raceFlags(1, WIRE_FINISH);
}
static void timeRiver(void) {
  if (!riverGate[0])
    return;
  int wire = !!g.river.wire;
  riverGate[!wire]->base.visible = false;
  t3_mesh *gate = riverGate[wire];
  gate->base.visible = g.river.active;
  if (!g.river.active || g.s < raceLine(&g) - 96)
    return;
  t3_attribute *pos = gate->geometry->attributes[T3_ATTR_POSITION];
  t3_attribute *color = gate->geometry->attributes[T3_ATTR_COLOR];
  for (int i = 0; i < 2; i++) {
    TimingPole p = timing[wire][i];
    billow(p, g.tick, (P *)pos->array + p.start, (Tint *)color->array + p.start);
  }
  pos->version++;
  color->version++;
}
