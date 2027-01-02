// Continue the near bank out into talus, ribs and peaks. The first row
// shares its vertices with flank(). Keep the distant faces in the same
// sunlight and cloud shadow as the trail.
// Rasterize the upper envelope of the same longitudinal edges that
// form the mountain mesh. One lookup then shades every moving receiver.
static void castEdge(P a, P b, bool sizeOnly) {
  float u = 2 * rowOf(a), v = 2 * rowOf(b);
  float near = runOf(a), far = runOf(b);
  if (fabsf(v - u) < .0001f)
    return;
  for (int i = (int)ceilf(fminf(u, v)); i <= fmaxf(u, v) && i < SUN_SAMPLES; i++) {
    if (i < 0)
      continue;
    float t = (i - u) / (v - u);
    float x = near + (far - near) * t;
    Skyline *sample = &horizon[i];
    if (route == CROWNLINE) {
      int col = sunColumn(x);
      SlopeStrip *strip = &rimStrip[i];
      if (sizeOnly) {
        if (col < strip->start)
          strip->start = col;
        if (col >= strip->stop)
          strip->stop = col + 1;
        continue;
      }
      sample = &rimLight[strip->index + col - strip->start];
    }
    float h = a.y + (b.y - a.y) * t - x * risePerMetre;
    if (h > sample->height)
      *sample = (Skyline){h, x};
  }
}
static void castFace(int side, int end, bool sizeOnly) {
  for (int s = -19; s <= end; s++) {
    const P *a = section(side, s - 1), *b = section(side, s);
    for (unsigned j = 0; j < RANGE_COLS && rangeSpan[j] <= 164; j++) {
      castEdge(a[j], b[j], sizeOnly);
      if (j && route == CROWNLINE)
        castEdge(b[j - 1], b[j], sizeOnly);
    }
  }
}
static void castRidge(int end) {
  cw_free(rimLight);
  rimLight = NULL;
  Skyline clear = {-1e6f, 0};
  if (route != CROWNLINE) {
    for (int i = 0; i < SUN_SAMPLES; i++)
      horizon[i] = clear;
    castFace(sunward.x > 0 ? 1 : -1, end, false);
    return;
  }

  // Size each strip independently. Large empty regions beyond the cliff
  // need no storage. Transverse edges cast even in bends parallel to the sun.
  for (int i = 0; i < SUN_SAMPLES; i++)
    rimStrip[i] = (SlopeStrip){100000, -100000, 0};
  castFace(1, end, true);
  castFace(-1, end, true);
  int count = 0;
  for (int i = 0; i < SUN_SAMPLES; i++) {
    SlopeStrip *s = &rimStrip[i];
    if (s->stop <= s->start)
      continue;
    s->index = count;
    count += s->stop - s->start;
  }
  rimLight = cw_alloc(sizeof(Skyline) * count, CW_MEM_GAME);
  for (int i = 0; i < count; i++)
    rimLight[i] = clear;
  castFace(1, end, false);
  castFace(-1, end, false);
  for (int i = 0; i < SUN_SAMPLES; i++) {
    SlopeStrip s = rimStrip[i];
    Skyline peak = clear;
    for (int j = s.stop - s.start; j-- > 0;) {
      Skyline *edge = &rimLight[s.index + j];
      if (edge->height > peak.height)
        peak = *edge;
      else
        *edge = peak;
    }
  }
}
// Both meshes sample the same folded surface. Use the tangents across
// adjacent cells so the normal belongs to the corner, not a triangle.
// Preserve the steeper shoulders where a buttress breaks out of the sod.
typedef struct {
  P p;
  Tint light;
  float cover;
} Hillside;
static Hillside shoulderSeam[2][MAX_STATIONS];
static Tint vergeLight[2][4 * MAX_STATIONS];

static P bankNormal(P left, P right, P high, P low, P smooth, float shape) {
  P across = t3_vec3_sub(right, left), down = t3_vec3_sub(low, high);
  P face = t3_vec3_normalize(cross(across, down));
  return t3_vec3_normalize(add(mul(face, shape), mul(smooth, 1 - shape)));
}
// Measure the visible sky around a fold from the real terrain samples.
// Each spoke keeps its highest obstruction above the tangent plane.
// The finite radius leaves broad valleys open while darkening a rock
// cleft, the base of a buttress or the sheltered side of a grassy rib.
static float skyAngle(P p, P normal, P q) {
  P r = t3_vec3_sub(q, p);
  float d = sqrtf(dot(r, r) + .01f);
  return fmaxf(0, dot(r, normal) / d - .056f) / (1 + d * .0068f);
}
static Tint faceLight(Tint pigment, P normal, float sun, float blocked) {
  float openness = fmaxf(.18f, 1 - blocked * .408f);
  float incidence = sun * fmaxf(0, dot(normal, day.direction));
  Tint litFace = irradiance(pigment, incidence, normal.y);
  Tint bounced = irradiance(pigment, 0, normal.y);
  float shade = 1 - openness;
  return (Tint){litFace.r - bounced.r * shade, litFace.g - bounced.g * shade * .98f,
                litFace.b - bounced.b * shade * .87f};
}
static float rangeShelter(int side, int s, int j, int end, P normal) {
  P *row = section(side, s);
  P p = row[j];
  float blocked = 0;
  for (int sign = -1; sign <= 1; sign += 2) {
    float along = 0, across = 0;
    for (int k = 1; k <= 16; k *= 4) {
      int a = s + sign * k, b = j + sign * k;
      if (a >= -20 && a <= end)
        along = fmaxf(along, skyAngle(p, normal, section(side, a)[j]));
      if (b >= 0 && b < RANGE_COLS)
        across = fmaxf(across, skyAngle(p, normal, row[b]));
    }
    blocked += along + across;
  }
  return blocked;
}
// Skylight also falls off where a stand meets the slope. Accumulate
// on the terrain vertices around the actual trunk, including directly
// uphill. Evaluate 3D distance to avoid staining the far side of a cut.
static uint8_t needleBed[2][MAX_STATIONS][RANGE_COLS];
static void groundShade(int side, int s, int col, P foot, float height) {
  float reach = 1.39f + .276f * height;
  for (int row = s - 4; row <= s + 4; ++row) {
    P *strip = section(side, row);
    for (int j = col < 3 ? 0 : col - 3; j < RANGE_COLS && j <= col + 3; ++j) {
      P v = t3_vec3_sub(strip[j], foot);
      float r2 = dot(v, v);
      float occlusion = turnProgress(1 - r2 / (reach * reach));
      uint8_t *bed = &needleBed[side > 0][row + LEAD_IN][j];
      *bed += (uint8_t)((255 - *bed) * .79f * occlusion);
    }
  }
}
static Hillside stoneAt(int side, int s, int j, int end, float field, P smooth) {
  P *row = section(side, s);
  P p = row[j];
  float d = rangeSpan[j];
  P inner = j > 0 ? row[j - 1] : flank(s, side, 5), outer = row[j + (j + 1 < RANGE_COLS)];
  P high = section(side, s - (s > -20))[j], low = section(side, s + (s < end))[j];
  float roll = .51f + .26f * sinf(.084f * p.y - .035f * p.z + .068f * p.x) +
               .17f * cosf(.26f * p.z + .12f * p.x) + .09f * sinf(.93f * p.y + .35f * p.z);
  if (route == CROWNLINE) {
    // Fold pale exposed bedding into cooler, stained walls. Sample
    // geology in metres so large faces do not acquire a regular pulse.
    float u = p.x * .055f + p.z * .031f, v = p.y * .043f + p.z * .026f;
    float fault = tuftField(.46f * u, .29f * v);
    float layer = tuftField(1.12f * u - .29f * v, 3.3f * v + .64f * fault);
    float flake = tuftField(6.1f * u + layer, 2.7f * v + fault);
    roll = .57f + .41f * fault + .21f * layer + .13f * flake;
  }
  float width = (side > 0 ? 31 : 10) * field;
  float sod = field * fminf(1, fmaxf(0, 1 - (d - 9) / (1 + width) + .53f * roll));
  if (route == CROWNLINE)
    sod = crownSod(s, side, d);
  if (side < 0 && d < 38)
    sod *= 1 - wetStone(s, p);
  Tint c = route == CATHEDRAL ? (Tint){1.28f, .38f, .16f}
           : route == ICEFALL ? (Tint){.85f, 1.43f, 1.98f}
                              : (Tint){.74f, .81f, .85f};
  P nrm = bankNormal(side > 0 ? inner : outer, side > 0 ? outer : inner, high, low, smooth,
                     route == CROWNLINE ? .937f : .8f);
  if (route == CROWNLINE) {
    if (side > 0) {
      float seam = tuftField(.11f * p.x - .092f * p.z, .14f * p.y + .02f * p.z);
      float hold = turnProgress((nrm.y - .42f + .18f * seam) * 3.34f);
      sod *= .043f + .957f * hold;
    }
    float oxide = tuftField(.042f * p.x - .021f * p.z, .038f * p.y);
    c = blendSun((Tint){1.32f + .28f * oxide, 1.28f + .18f * oxide, 1.19f - .11f * oxide}, c, sod);
  }
  if (route == CROWNLINE && side < 0) {
    // Dissolved joints stay cool in the shade. Open, upturned faces
    // collect turf on the windward edge and progressively less at depth.
    float water = tuftField(.0171f * p.x - .031f * p.z, .0123f * p.y);
    float flat = turnProgress((nrm.y - .42f + .18f * water) * 2.85f);
    float lichen = flat * turnProgress((117 - d) / 91) * turnProgress(.38f + water + .21f * roll);
    float lime = .42f + .19f * roll + .148f * water;
    c = blendSun(c, (Tint){lime * 1.12f, lime * 1.29f, lime * 1.52f}, (1 - sod) * .87f);
    c = blendSun(c, (Tint){.425f, .648f, .431f}, (1 - sod) * lichen * .71f);
  }
  Tint color = lit(c, .55f + .78f * roll + .23f * sod);
  if (route == CROWNLINE)
    return (Hillside){p, faceLight(color, nrm, cloudCover(p), rangeShelter(side, s, j, end, nrm)), sod};
  float shade = needleBed[side > 0][s + LEAD_IN][j] / 255.f;
  color = lit(color, 1 - .69f * shade);
  return (Hillside){p, daylight(color, nrm, cloudCover(p)), sod};
}
static void ridgeCorner(Hillside a, int side, int s, int j) {
  vertex(a.p, a.light, a.cover, 1);
  if (route == CROWNLINE)
    trailCoord[n - 1] = (t3_vec4){a.cover, 1, (s + 24) / 1536.f, .5f + side * rangeSpan[j] / 320.f};
}
static void treeLine(int end) {
  memset(needleBed, 0, sizeof needleBed);
  // On the wooded routes, let small stands take root on the less
  // exposed facets. Sample actual triangles to keep trunks on the slope.
  if (route < TIDEFALL || route == CROWNLINE) {
    material(PINE);
    seed = 81421 + route * 193;
    for (int side = -1; side <= 1; side += 2)
      for (int s = 0; s < end; s++) {
        for (int j = 1; rangeSpan[j] < 104; j++) {
          // A denser mesh should not create a denser forest.
          if (j > 4 && rnd() > 2.35f / (2.4f + .093f * rangeSpan[j]))
            continue;
          float d = rangeSpan[j];
          if (route == CROWNLINE &&
              (d > crownWidth(s, side) - 5 || d < 17 || onPath(s, side * d) || rnd() > .134f))
            continue;
          float stand = .48f * sinf(.164f * s + .21f * d + side) + .34f * cosf(.076f * s - .15f * d) +
                        .18f * cosf(.48f * s + .72f * d);
          if (route != CROWNLINE) {
            float hill = tuftField(.061f * s, .053f * d * side + route * 4);
            float gully = tuftField(.148f * s - .69f * hill, .193f * d * side + .27f * hill);
            stand = .71f * hill + .47f * gully + .13f * tuftField(.55f * s, .419f * d);
          }
          if (stand < .19f || rnd() > .14f + stand * .5f)
            continue;
          int l = j + (side < 0), r = j + (side > 0);
          P a = section(side, s)[l], b = section(side, s)[r], c = section(side, s + 1)[l];
          P across = t3_vec3_sub(b, a), down = t3_vec3_sub(c, a);
          if (t3_vec3_normalize(cross(across, down)).y < (route == CROWNLINE ? .48f : .54f))
            continue;
          float t = rnd();
          float v = (1 - t) * rnd();
          P root = add(a, add(mul(across, t), mul(down, v)));
          float h = (2.6f + 5.8f * rnd()) * (.8f + .57f * stand);
          if (route == CROWNLINE)
            parkShade(s + v, side * (rangeSpan[l] + (rangeSpan[r] - rangeSpan[l]) * t), h, h * .247f);
          else
            groundShade(side, s, j, root, h);
          pine(add(root, PT(0, -.14f * h, 0)), h, d < 16 ? SLOPE_FIR : WOOD_FIR);
        }
      }
  }
}
static void mountainRange(int end) {
  material(route == CROWNLINE ? PARK : ROCK);
  Hillside stripe[2][RANGE_COLS];
  for (int side = -1; side <= 1; side += 2) {
    for (int s = -20; s <= end; s++) {
      Hillside *a = stripe[(s + 19) & 1], *b = stripe[(s + 20) & 1];
      P broad = route == CROWNLINE ? unit(add(PT(0, 1, 0), lateral(crownAxis(s), -.26f * side)))
                                   : PT(-mountainSide() * .68f, .54f, -.48f);
      float field = pasture(s, side);
      for (int j = 0; j < RANGE_COLS; j++)
        b[j] = stoneAt(side, s, j, end, field, broad);
      shoulderSeam[side > 0][s + LEAD_IN] = b[0];
      if (s == -20)
        continue;
      if (n + RANGE_COLS > GRID_LIMIT)
        flushGrid(RANGE_COLS, side);
      if (!n)
        for (int j = 0; j < RANGE_COLS; j++)
          ridgeCorner(a[j], side, s - 1, j);
      for (int j = 0; j < RANGE_COLS; j++)
        ridgeCorner(b[j], side, s, j);
    }
    flushGrid(RANGE_COLS, side);
  }
}
// The bank has four rows per coarse station. Interpolate light and
// coverage on its outer edge exactly as the big triangles do. Three
// rows of geometry suffice for centred differences on the other rings.
static void bankVertex(Hillside h) { vertex(h.p, h.light, h.cover, 1); }
static void bankStrip(int end) {
  material(ROCK);
  for (int side = -1; side <= 1; side += 2) {
    P rows[3][7];
    Hillside strip[2][7];
    for (int f = -21; f <= end * 4 + 1; f++) {
      float s = .25f * f;
      P *next = rows[(f + 21) % 3];
      for (int k = 0; k < 7; k++)
        next[k] = flank(s, side, k);
      if (f < -19)
        continue;
      s -= .25f;
      P *here = rows[(f + 20) % 3], *before = rows[(f + 19) % 3];
      Hillside *a = strip[(f + 20) & 1], *b = strip[(f + 21) & 1];
      int i = floorf(s);
      Hillside *edge = shoulderSeam[side > 0] + i + LEAD_IN;
      float t = s - i;
      b[6] = edge[0];
      if (t > 0) {
        b[6].p = here[6];
        b[6].cover += (edge[1].cover - edge[0].cover) * t;
        b[6].light = blendSun(edge[0].light, edge[1].light, t);
      }
      P smooth = unit(add(uphillNormal(s, incline(s)), lateral(bearing(s), bankAngle(s))));
      float grass = 6 * turfLimit(s, side);
      for (int k = 0; k < 6; k++) {
        P p = here[k], outer = here[k + 1], inner = here[k - (k > 0)];
        float sod = bareRock() ? 0 : fminf(1, fmaxf(0, .45f + .41f * (grass - k)));
        if (route == CROWNLINE && side < 0) {
          float steep = turnProgress((here[0].y - here[6].y - 2.9f) * .105f);
          float drop = turnProgress((here[0].y - p.y - .11f) * .93f);
          sod *= 1 - .98f * steep * drop;
        }
        if (k > 3)
          sod += (b[6].cover - sod) * turnProgress((k - 3) / 3.f);
        sod *= 1 - wetStone(s, p);
        P normal = bankNormal(side > 0 ? inner : outer, side > 0 ? outer : inner, before[k], next[k], smooth,
                              k ? .89f : .64f);
        if (route == CROWNLINE && side > 0 && k) {
          float bed = tuftField(.11f * p.x - .092f * p.z, .14f * p.y + .02f * p.z);
          float scarp = turnProgress((.756f - normal.y - .18f * bed) * 3.31f);
          sod *= 1 - .96f * scarp * turnProgress(.58f * k);
        }
        float wear = .92f + .12f * sinf(.82f * s + p.y * .067f) + .08f * cosf(1.18f * p.x - p.z * .38f);
        Tint base = route == CATHEDRAL ? (Tint){1.52f, .49f, .24f}
                    : route == ICEFALL ? (Tint){1.12f, 1.98f, 3.1f}
                                       : (Tint){.81f, .88f, .92f};
        float open = cloudCover(p);
        Tint color = daylight(lit(base, wear + .21f * sod), normal, open);
        if (route == CROWNLINE && k) {
          // A tuft at the foot of a wall sees less sky. Keep the
          // reflected light in the shadow, deepening narrow seams.
          float pocket = skyAngle(p, normal, here[0]) + skyAngle(p, normal, here[6]);
          pocket += .6f * (skyAngle(p, normal, outer) + skyAngle(p, normal, inner));
          color = faceLight(lit(base, wear + .21f * sod), normal, open, pocket);
        }
        if (!k && !bareRock()) {
          // The two surfaces meet along the same quarter-station
          // edge. Light the crease once from both neighbouring slopes.
          float u = shoulder(s, side);
          P in = ground(s, side * (u - .19f));
          P axis = bankNormal(side > 0 ? in : outer, side > 0 ? outer : in, before[k], next[k], smooth, .74f);
          color = daylight(WHITE, axis, cloudCover(p));
          vergeLight[side > 0][f - 1 + 4 * LEAD_IN] = color;
          sod = 1;
        }
        b[k] = (Hillside){p, color, sod};
      }
      if (f == -19 || washout(s - .125f)) {
        flushGrid(7, side);
        continue;
      }
      if (n + 7 > GRID_LIMIT)
        flushGrid(7, side);
      if (!n)
        for (int k = 0; k < 7; k++)
          bankVertex(a[k]);
      for (int k = 0; k < 7; k++)
        bankVertex(b[k]);
    }
    flushGrid(7, side);
  }
}
#include "cut.inc"
// A washout erodes the bench down into a ravine. Both lips and the margins
// meet the same vertices as the trail. The upper bank continues across it.
static void chute(float s, int col, float t) {
  int side = col < 0 ? -1 : 1, k = abs(col);
  int last = 4 + cuts(side);
  float width = margin(s, side);
  float x = k <= 4 ? k * width * .25f : side * shoulderX(s, side, k - 4, width);
  P p = k > last ? flank(s, side, k - last) : ground(s, side * x);
  float w = k <= last ? 1 : 1 - (k - last) / 6.f;
  float wall = fmaxf(0, 1 - t * t);
  float flute = .73f * sinf(4.36f * p.x + .51f * s) + .27f * cosf(3.58f * p.z + .88f * p.x);
  float depth = 34 * sqrtf(wall) * w * (1 + .15f * flute);
  if (route == CLOUDSPIRE || (route == VERTIGO && s < 150)) {
    // Soften the turf at the rim before dropping onto jointed stone.
    // Vary the shelf depth across the section, keeping both endpoints
    // and the outer seam fixed. Never extend the playable trail.
    float bed = .61f * sinf(1.56f * p.x - .73f * p.z) + .39f * cosf(.93f * p.x + .36f * p.z);
    float shelf = wall * (1 + (.34f * bed + .15f * flute) * (1 - wall));
    depth = 34 * w * shelf * shelf * (1 + .1f * bed + .047f * flute);
    float fracture = .36f * bed + .16f * flute + .11f * sinf(2.3f * depth + bed);
    p.z += w * fminf(depth, 1) * fracture;
  }
  p.y -= depth;
  vertex(p,
         lit(t3_color_hex(route == CATHEDRAL ? 0xda7343
                          : route == ICEFALL ? 0xb1deff
                                             : 0xaea59a),
             (.87f + .21f * flute) / (1 + .064f * depth)),
         (!bareRock() && k >= 4 && k < 14) ? fmaxf(0, 1 - depth * 1.35f) : 0, 1);
}
static void gullies(int end) {
  material(ROCK);
  for (int i = 45; i < end - 60; i += 45) {
    float half = gap(route, i / 45);
    if (!half)
      continue;
    if (route == CROWNLINE) {
      brokenLip(i, half);
      continue;
    }
    bool softLip = route == CLOUDSPIRE || (route == VERTIGO && i < 150);
    float step = softLip ? .0625f : .25f;
    for (float s = i - half; s < i + half; s += step)
      for (int k = -10 - cuts(-1); k < 10 + cuts(1); k++) {
        float u = (s - i) / half, v = (s + step - i) / half;
        chute(s, k, u);
        chute(s, k + 1, u);
        chute(s + step, k, v);
        chute(s + step, k, v);
        chute(s, k + 1, u);
        chute(s + step, k + 1, v);
        shadePatch(PT(0, 1, 0), .87f);
      }
  }
}
