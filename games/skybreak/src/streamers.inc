// The flags stand outside the tread. Leave the span open for riders
// airborne at the timing line. Sample the same wind phase on a replay.
enum { FLAG_ROWS = 32, FLAG_COLS = 12, FLAG_VERTS = 6 * FLAG_ROWS * FLAG_COLS };
typedef struct {
  P top, axis, out, wind;
  float phase, light;
  int start, split;
} TimingPole;
static TimingPole timing[RACE_COURSES][2];
static t3_mesh *riverGate[RACE_COURSES];
static t3_mesh *speedPosts[TRAPS];
// Each tapered pole has an aluminium sleeve and two reflective cuffs.
// Retain its unbent section so a scrub through replay is reversible.
enum { POLE_POINTS = (8 + 9 + 8 + 8) * 12 };
typedef struct {
  P foot, base[POLE_POINTS];
} Spring;
static Spring shafts[TRAPS][2 * TRAP_BEAMS];
static TimingPole slalom[TRAPS][2 * TRAP_BEAMS];

static void billow(TimingPole p, int tick, P *position, Tint *colour) {
  float t = tick / 60.f, tension = 1;
  if (g.river.pursuit) {
    t = windSeconds();
    tension = windStrength();
    // Both flags stream with the same front that crosses the sward.
    // Resolve it across the pole, keeping the sewn edge attached.
    P direction = PT(.778f, .113f, .61f);
    p.wind = unit(cross(p.axis, direction));
    p.out = unit(cross(p.wind, p.axis));
  }
  P cloth[FLAG_ROWS + 1][FLAG_COLS + 1];
  // Integrate along a row of the fly instead of pushing every vertex
  // sideways. The length of the fabric stays fixed as a fold passes.
  for (int y = 0; y <= FLAG_ROWS; y++) {
    float v = (float)y / FLAG_ROWS;
    P knot = add(p.top, mul(p.axis, -.162f - (p.split ? 1.74f : 2.416f) * v));
    cloth[y][0] = knot;
    float gust = .31f + .17f * sinf(3.77f * t + p.phase - v);
    for (int x = 1; x <= FLAG_COLS; x++) {
      float u = (float)x / FLAG_COLS;
      float wave = sinf(7.36f * u - t * 10.3f + v * 3.8f + p.phase);
      float fold = sinf(14.5f * u - t * 13.1f - v * 2.2f - p.phase);
      float yaw = gust + .71f * wave * u + .18f * fold;
      float sag = -.236f * u / tension + .084f * fold;
      P seam = add(add(p.out, mul(p.wind, yaw)), mul(p.axis, sag));
      knot = add(knot, mul(unit(seam), (p.split ? .493f : .637f) / FLAG_COLS));
      cloth[y][x] = knot;
    }
  }
  if (p.split) {
    // Bend the actual courses of cloth along the white chevrons.
    // Both dyes use the very same edge even at arm's length.
    for (int y = 0; y <= FLAG_ROWS; y++) {
      float crease = fminf(1, fminf(y / 9.f, (FLAG_ROWS - y) / 10.f));
      for (int x = 0; x <= FLAG_COLS; x++) {
        float rise = .169f * crease * (1 - fabsf(2.f * x / FLAG_COLS - 1));
        cloth[y][x] = add(cloth[y][x], mul(p.axis, rise));
      }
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
      if (p.split) {
        dye = (y >= 12 && y < 15) || (y >= 19 && y < 22) ? 0xfffbeb
              : y < 2 || y >= FLAG_ROWS - 2              ? 0x111d29
              : x == 0 || x == FLAG_COLS - 1             ? p.split == 2 ? 0x07505d : 0xb73417
                                                         : p.split == 2 ? 0x07bea8 : 0xfc4a19;
      }
      // Diffuse transmission through the weave lights the reverse side.
      float thread = 1 + .025f * sinf(x * 11.4f + y * 7.6f) + .018f * cosf(3.56f * y);
      Tint col = irradiance(t3_color_hex(dye), (.12f + .61f * shine) * p.light, .29f);
      col = lit(col, thread);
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
    float x = side * (wire >= OPEN_RIDGE ? shoulder(station, side) - .055f : edge(route, station) + .19f);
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
        (TimingPole){tip, axis, out, unit(cross(axis, out)), i ? 1.2f : 5.34f, cloudCover(tip), n, 0};
    billow(timing[wire][i], 0, xyz + n, rgb + n);
    n += FLAG_VERTS;
  }
  riverGate[wire] = (t3_mesh *)flush();
}
static void speedFlags(int index) {
  const Drop *run = &speedTraps[index];
  for (int j = 0; j < TRAP_BEAMS; ++j) {
    Beam gate = run->beams[j];
    bool split = j + 1 < TRAP_BEAMS;
    float angle = bearing(gate.s);
    P up = uphillNormal(gate.s, incline(gate.s));
    for (int step = 0; step < 2; step++) {
      int side = step * 2 - 1;
      P foot = ground(gate.s, gate.line + side * (gate.radius + .052f));
      P out = lateral(angle, side);
      P axis = unit(add(up, mul(out, .155f)));
      P tip = add(foot, mul(axis, split ? 2.83f : 3.64f));
      int start = n;
      rod(add(foot, mul(axis, -.35f)), tip, .051f, .028f, 0x16252c, 8);
      rod(add(foot, mul(axis, -.12f)), add(foot, mul(axis, .31f)), .071f, .06f, 0xfa5816, 9);
      rod(add(foot, mul(axis, .32f)), add(foot, mul(axis, .41f)), .052f, .049f, 0xfbf4e2, 8);
      rod(add(tip, mul(axis, -.13f)), tip, .038f, .037f, 0xff5c13, 8);
      if (n + FLAG_VERTS > MAXV)
        CW_FATAL("Speed Trap flags exceed course batch");
      Spring *pole = &shafts[index][j * 2 + step];
      if (n - start != POLE_POINTS)
        CW_FATAL("Speed Trap shaft geometry changed");
      pole->foot = foot;
      memcpy(pole->base, xyz + start, sizeof pole->base);
      TimingPole *flag = &slalom[index][j * 2 + step];
      *flag = (TimingPole){
          tip, axis, out, unit(cross(axis, out)), .19f * gate.s + side * 1.38f, cloudCover(tip), n, split};
      billow(*flag, 0, xyz + n, rgb + n);
      n += FLAG_VERTS;
    }
  }
  speedPosts[index] = (t3_mesh *)flush();
}
static void riverFinish(void) {
  for (int i = 0; i < RACE_COURSES; ++i)
    riverGate[i] = NULL;
  if (route != CROWNLINE || !uncut)
    return;
  raceFlags(RIVER_RUN, RIVER_FINISH);
  raceFlags(HIGH_WIRE, WIRE_FINISH);
  raceFlags(AFTER_RAIN, RAIN_FINISH);
  raceFlags(OPEN_RIDGE, RIDGE_FINISH);
  raceFlags(SUN_BOWL, SUN_BOWL_FINISH);
  raceFlags(ENDURO, ENDURO_FINISH);
  for (int i = 0; i < TRAPS; ++i)
    speedFlags(i);
}
// A slalom post hinges at the base when the bar comes past. The
// wake travels with the wheel, then dies out behind it. Evaluate at
// replay distance so pause and rewind do not add energy to the spring.
static void deflectPost(TimingPole *p, int index, P *positions) {
  int id = g.trap.id - 1;
  Spring *shaft = &shafts[id][index];
  Beam gate = speedTraps[id].beams[index / 2];
  float side = index % 2 ? 1 : -1;
  float d = wheelDistance(g.s) - wheelDistance(gate.s);
  float gap = gate.radius - (g.x - gate.line) * side;
  float caught = turnProgress((.41f - gap) / .43f) * turnProgress((gap + .62f) / .54f);
  float age = fmaxf(0, d + .16f) / fmaxf(4, g.bike.speed);
  float flutter = age > .9f ? 0 : cosf(age * 19) * expf(-age * 6.3f);
  float load = turnProgress((d + 1.65f) / 1.41f) * flutter * (.035f + .56f * caught);
  P *first = positions + p->start - POLE_POINTS;
  if (fabsf(load) < .0003f) {
    memcpy(first, shaft->base, sizeof shaft->base);
    return;
  }
  P turn = unit(add(p->out, mul(p->wind, -.43f * side)));
  P axis = unit(add(p->axis, mul(turn, load)));
  P shift = t3_vec3_sub(axis, p->axis);
  for (int k = 0; k < POLE_POINTS; k++) {
    P vertex = shaft->base[k];
    first[k] = add(vertex, mul(shift, dot(t3_vec3_sub(vertex, shaft->foot), p->axis)));
  }
  p->top = add(p->top, mul(shift, p->split ? 2.83f : 3.64f));
  p->axis = axis;
  p->out = unit(add(p->out, mul(axis, -dot(axis, p->out))));
}
static void timeRiver(void) {
  if (!riverGate[0])
    return;
  int id = duelID(&g);
  for (int i = 0; i < RACE_COURSES; ++i)
    riverGate[i]->base.visible = g.river.active && i == id && !(resultView && finishShot == PHOTO);
  if (wholeRidge(&g) && !(resultView && finishShot == PHOTO)) {
    // The short courses end on three of the long race's timing lines.
    // Reuse the same masts and animate only the flags in sight.
    static const int post[ENDURO_CHECKS] = {HIGH_WIRE, AFTER_RAIN, OPEN_RIDGE};
    for (int j = 0; j < ENDURO_CHECKS; ++j) {
      float ahead = enduroLine[j] - g.s;
      if (ahead < -38 || ahead > 156)
        continue;
      t3_mesh *arch = riverGate[post[j]];
      arch->base.visible = 1;
      t3_attribute *pos = arch->geometry->attributes[T3_ATTR_POSITION];
      t3_attribute *colour = arch->geometry->attributes[T3_ATTR_COLOR];
      for (int k = 0; k < 2; ++k) {
        TimingPole flag = timing[post[j]][k];
        flag.split = 2;
        billow(flag, g.tick, (P *)pos->array + flag.start, (Tint *)colour->array + flag.start);
      }
      pos->version++;
      colour->version++;
    }
  }
  t3_mesh *gate = riverGate[id];
  for (int i = 0; i < TRAPS; ++i)
    speedPosts[i]->base.visible = i + 1 == g.trap.id;
  TimingPole *poles = timing[id];
  int count = 2;
  if (g.trap.id) {
    gate = speedPosts[g.trap.id - 1];
    poles = slalom[g.trap.id - 1];
    count = 2 * TRAP_BEAMS;
  } else if (!g.river.active || g.s < raceLine(&g) - 96)
    return;
  t3_attribute *pos = gate->geometry->attributes[T3_ATTR_POSITION];
  t3_attribute *color = gate->geometry->attributes[T3_ATTR_COLOR];
  for (int i = 0; i < count; i++) {
    TimingPole p = poles[i];
    if (g.trap.id)
      deflectPost(&p, i, (P *)pos->array);
    billow(p, g.tick, (P *)pos->array + p.start, (Tint *)color->array + p.start);
  }
  pos->version++;
  color->version++;
}
