// The upland divides above the first park. The race bends inland, while
// the older limestone spur runs north, then encloses the station district.
// Each survey point gives centre, crest height and half width in metres.
typedef struct {
  float x, z, y, rim;
} Divide;
static const Divide promontory[] = {
    {281, -476, -228, 29},    {276, -539, -194, 51},     {261, -588, -192, 57},     {235, -672, -201, 61},
    {192, -793, -217, 57},    {135, -921, -243, 50},     {101, -1083, -258, 61},    {70, -1241, -277, 52},
    {66, -1432, -286, 54},    {78, -1647, -303, 57},     {128, -1846, -319, 74},    {217, -2066, -343, 65},
    {356, -2260, -388, 112},  {527, -2444, -419, 134},   {730, -2582, -365, 89},    {981, -2692, -341, 113},
    {1287, -2798, -385, 78},  {1650, -2840, -473, 121},  {2047, -2819, -487, 115},  {2375, -2750, -568, 109},
    {2727, -2776, -731, 125}, {3156, -3003, -1036, 137}, {3658, -3284, -1267, 124}, {4305, -3371, -1603, 154},
};
enum {
  NORTH_STEPS = 28,
  NORTH_LAST = NORTH_STEPS * (sizeof promontory / sizeof promontory[0] - 1),
  NORTH_SOD = 11,
  NORTH_WALL = NORTH_SOD + 84,
  NORTH_FOOT = 8,
  NORTH_SIDE = NORTH_WALL + NORTH_FOOT
};
static Divide divideAt(float sample) {
  sample = fmaxf(0, fminf(sample, NORTH_LAST - .001f));
  int i = (int)(sample / NORTH_STEPS);
  float f = sample / NORTH_STEPS - i;
  Divide a = promontory[i - (i > 0)], b = promontory[i], c = promontory[i + 1],
         d = promontory[i + 1 + ((i + 1) * NORTH_STEPS < NORTH_LAST)];
  return (Divide){laneCurve(a.x, b.x, c.x, d.x, f), laneCurve(a.z, b.z, c.z, d.z, f),
                  laneCurve(a.y, b.y, c.y, d.y, f), laneCurve(a.rim, b.rim, c.rim, d.rim, f)};
}
static Hillside headlandPoint(Divide at, P right, int j, float arc) {
  int side = j < 0 ? -1 : 1;
  float u = fminf(1, fabsf(j / (float)NORTH_SOD));
  float v = fminf(1, fmaxf(0, (abs(j) - NORTH_SOD) / (float)(NORTH_WALL - NORTH_SOD)));
  float base = fmaxf(0, (abs(j) - NORTH_WALL) / (float)NORTH_FOOT);
  float fold = tuftField(.019f * at.x, .014f * at.z + .53f * side);
  float notch = tuftField(.047f * at.x + .72f * side, .057f * at.z + .49f * fold);
  float rib = .22f * fold + .118f * notch;
  float rim = (1 + rib) * at.rim;
  P p = add(PT(at.x, at.y, at.z), mul(right, side * rim * u));
  float tor = tuftField(.031f * p.x + .38f * notch, .028f * p.z);
  float bed = tuftField(.076f * p.x, .061f * p.z);
  float heart = 1 - u * u;
  // Let the older ridge open into a broad moor as it turns back
  // above the town. Expose a chain of sunlit bluffs below the crest.
  float back = turnProgress((-at.z - 782) / 1160);
  float spur = tuftField(.0047f * p.x + .37f * fold, .0061f * p.z);
  float hollow = tuftField(.012f * p.x - .003f * p.z, .017f * p.z + .64f * spur);
  p.y += back * (17 * spur + 8 * hollow + 4.1f * tor + 10 * heart);

  p.y += 4.1f * tor + 1.66f * bed + 1.9f * fold + 2.7f * heart - 6.4f * u * u * u * u;
  float alt = fmaxf(p.y - TOWN_Y, 1);
  float floor = fminf(alt * .46f, 73 + 24 * tuftField(arc * .0045f, side * .45f));
  float depth = v * v * (.314f + .686f * v) * (alt - floor);
  // The summit plan drives only the uppermost drainage. Measure
  // bedding along the entire curved divide, then deform its dip and
  // thickness independently of the vertical cracks through the rock.
  float along = arc + 317 * side;
  float apron = turnProgress(depth / 125);
  float t = turnProgress(depth / 27);
  float flank = tuftField(.00216f * along + .00072f * depth, .00346f * depth);
  float fault = tuftField(.0049f * along - .0018f * depth, .0051f * depth + .51f * flank);
  float dip = depth - .154f * along + 48 * flank + 17 * fault;
  float shelf = tuftField(.00342f * along + .00154f * depth, .016f * dip);
  float line = tuftField(.0113f * along + .0037f * depth + .28f * fault, .019f * dip);
  float gash = tuftField(.029f * along - .006f * depth + .67f * line, .014f * dip + .27f * fault);
  float ledge = tuftField(.0088f * along + .0041f * depth, .039f * dip + .13f * line);
  float bench = turnProgress(1.8f * (shelf + .31f + .19f * line));
  float chute = tuftField(.0097f * along + .0025f * depth + .29f * fault, .0039f * depth + .0017f * along);
  float throat = turnProgress(1.2f - 3.4f * fabsf(chute + .17f * gash));
  float spine = tuftField(.0062f * along + .34f * fault, .009f * depth - .0023f * along);
  float talus = turnProgress((v - .76f + .052f * flank) / .229f);
  float fan = (42 + 23 * fault + 41 * flank + 12 * shelf) * talus;
  // Shear the pillars as the exposed rock drops into the basin.
  // A block can project for a few hundred metres, then fracture and
  // disappear into the recesses on either side of its foundation.
  float shear = tuftField(arc * .0045f - depth * .0011f, .00585f * depth + .4f * flank);
  float block = tuftField(arc * .0102f + .0023f * depth + .41f * shear, .00231f * depth - .00137f * arc);
  float fracture = tuftField(arc * .0173f - depth * .0051f + .51f * block, dip * .0076f + .42f * shear);
  float pocket = turnProgress(2.51f * (block + .23f * fracture + .28f * shear + .067f));
  float joint = turnProgress(1.04f - 4.27f * fabsf(fracture - .124f + .104f * line));
  float nose = turnProgress(depth / 59) * (1 - .78f * talus);
  float cut = nose * (33 * pocket + 19 * shear + 12 * block - 9 * joint + 5.9f * fracture);
  float strut = turnProgress(.66f + .67f * flank - .36f * line);
  cut *= .32f + .81f * strut;
  // A long scarp dissolves into individual blocks and fans of scree.
  // Give the basal slopes a gentler angle than the exposed upper beds.
  float weather = 14 * shelf + 11 * bench + 7 * line + 3.9f * gash + 3.6f * ledge;
  float reach =
      6.9f * tanhf(depth * .156f) + .061f * depth + fan + cut + t * (10 + weather + 8 * fault) +
      apron * ((1 - .63f * talus) * (43 * flank + 24 * fault + 17 * spine - 13 * throat) - rib * at.rim);
  // Spread the final rockfall into a low, wooded slope. Keep this
  // separate from the fault displacement above so each drainage can
  // flatten towards the road and the lower triangles stay in order.
  float debris = tuftField(.0063f * arc + .49f * side, .72f + 1.73f * base);
  float runoff = tuftField(.022f * arc + .34f * debris, 2.36f * base - .49f * side);
  float delta = base * (1 - base);
  float extent = 117 + 38 * flank + 57 * tuftField(arc * .005f, side * .948f);
  reach += base * extent + delta * (12 * debris + 13 * runoff);
  p = add(p, mul(right, side * reach));
  p.y -= depth + base * (1.61f - .61f * base) * (floor + 5) - delta * (29 * debris + 14 * runoff);
  float pasture = turnProgress((1 - u) * 6.4f + .63f + .51f * bed - .17f * depth);
  float scrub = turnProgress((talus + .52f * ledge + .19f * line - .32f) * 1.95f);
  float heath = turnProgress((shelf + .69f * line + .47f * ledge - .51f) * 1.9f) * apron;
  float brush = fmaxf(.71f * scrub, heath * .57f);
  pasture = fmaxf(pasture, brush);
  pasture = fmaxf(pasture, turnProgress(base * (2.67f + 1.97f * debris + 1.04f * runoff)));
  Tint grass = {1.27f, 1.12f, .93f};
  Tint rock = {1.08f, 1.12f, 1.16f};
  Tint hue = blendSun(rock, grass, pasture);
  float fissure = tuftField(.008f * along + .35f * line, dip * .027f + .51f * fault);
  float mineral = .79f + .26f * shelf + .28f * line + .19f * ledge + .43f * fissure + .2f * bench;
  mineral = fmaxf(.24f, mineral + (.96f + .114f * bed - mineral) * pasture);
  mineral *= (1 - .27f * throat * apron) * (1 - .21f * heath) * (1 - .51f * talus);
  mineral *= 1 + (.29f * pocket - .23f * joint - .051f) * nose;
  mineral *= 1 - base * (.24f + .14f * debris);
  return (Hillside){p, lit(hue, mineral), pasture};
}
// Keep the spur in the unused strip west of the climbing route on
// the path atlas. These coordinates stay on the same crest vertices
// at every distance, including across the two turnoffs.
static Knot moorAtlas(float i, float j) { return (Knot){2.23f * i, -87.f + 5 * j}; }
static void northPath(const Knot *crest, int count, float width) {
  Knot uv[48];
  for (int i = 0; i < count; ++i)
    uv[i] = moorAtlas(crest[i].s, crest[i].d);
  footpath(uv, count, width, false);
}
static void moorPaths(void) {
  const Knot summit[] = {{23, 5},   {35, 6},   {39, 4},   {42, 1},   {49, -2}, {57, -1},  {67, -4},
                         {76, -3},  {88, -5},  {107, -4}, {118, 1},  {132, 0}, {151, -2}, {161, -1},
                         {176, -3}, {189, -2}, {205, 1},  {242, 2},  {261, 4}, {298, 0},  {364, -2},
                         {393, 1},  {451, -2}, {469, -5}, {485, -3}, {501, 5}, {538, 1},  {571, -3}};
  const Knot crosswalk[] = {{42, 1}, {62, 4}, {71, 7}, {89, 7}, {94, 6}, {98, 2}, {118, 1}};
  const Knot loop[] = {{57, -1}, {64, 0}, {77, 1}, {92, 0}, {98, 2}};
  const Knot descent[] = {{132, 0}, {147, 5}, {158, 6}, {169, 4}, {178, 5}, {197, 4}, {205, 1}};
#define NORTH_PATH(route, width) northPath(route, sizeof route / sizeof *route, width)
  NORTH_PATH(summit, 1.64f);
  NORTH_PATH(crosswalk, 1.05f);
  NORTH_PATH(loop, .78f);
  NORTH_PATH(descent, .88f);
#undef NORTH_PATH
}
static void headlandVertex(Hillside point, int i, int j) {
  Knot atlas = moorAtlas(i, j - NORTH_SIDE);
  if (abs(j - NORTH_SIDE) >= NORTH_WALL)
    atlas = (Knot){-24, -160};
  vertex(point.p, point.light, point.cover, 1);
  trailCoord[n - 1] = (t3_vec4){point.cover, 1, (atlas.s + 24) / 1536.f, .5f + atlas.d / 320.f};
}
// Small clumps of oaks catch the light. A few rise clear of the
// skyline in long views. Plant them in the rendered turf triangles.
static void moorStand(Hillside *prev, Hillside *here, int i, Broadleaf *trees, int *count) {
  float cover = .67f * tuftField(.067f * i, .62f) + .33f * tuftField(.153f * i, -.76f);
  if (i < 27 || i > 518 || cover < -.22f)
    return;
  for (int k = 0; k < 4 && *count < 666; k++) {
    float j = .42f + .49f * (rnd() + rnd());
    float side = tuftField(.038f * i, 7.26f) > 0 ? -1 : 1;
    if (rnd() < .24f)
      side = -side;
    int idx = (int)floorf(NORTH_SIDE + 7.14f * j * side);
    if (idx <= NORTH_SIDE - NORTH_SOD || idx >= NORTH_SIDE + NORTH_SOD - 1)
      continue;
    float u = rnd(), v = rnd();
    if (u + v > 1) {
      u = 1 - u;
      v = 1 - v;
    }
    Knot t = moorAtlas(i - 1 + v, idx - NORTH_SIDE + u);
    if (onPath(t.s, t.d) || rnd() > (.353f + .57f * cover))
      continue;
    P p = add(mul(prev[idx].p, 1 - u - v), add(mul(prev[idx + 1].p, u), mul(here[idx].p, v)));
    float h = (4.3f + 6.4f * rnd()) * (.84f + .41f * cover);
    trees[(*count)++] = (Broadleaf){p, h, h * (.32f + .24f * rnd()), seed};
    parkMark(t.s, t.d, .52f * h, 1, .91f);
    Divide a = divideAt(i - 1), b = divideAt(i);
    P along = unit(PT(b.x - a.x, 0, b.z - a.z));
    P right = PT(-along.z, 0, along.x);
    P shift = mul(day.direction, -.63f * h / day.direction.y);
    float dist = hypotf(b.x - a.x, b.z - a.z);
    Knot shadow = moorAtlas(i - 1 + v + dot(shift, along) / dist,
                            idx - NORTH_SIDE + u + dot(shift, right) * NORTH_SOD / a.rim);
    parkMark(shadow.s, shadow.d, .69f * h, 1, .91f);
  }
}
static void moorLeaves(Broadleaf *trees, int count) {
  material(PLAIN);
  for (int i = 0; i < count; i++) {
    Broadleaf t = trees[i];
    if (t.foot.z > -762) {
      hardwood(t, true);
      continue;
    }
    rod(add(t.foot, PT(0, -.67f, 0)), add(t.foot, PT(0, .68f * t.size, 0)), .034f * t.size, .026f * t.size,
        0x3b312b, 4);
  }
  material(PINE);
  for (int i = 0; i < count; i++) {
    if (trees[i].foot.z > -762) {
      hardwood(trees[i], false);
      continue;
    }
    Broadleaf t = trees[i];
    seed = t.seed;
    float phase = 6.28f * rnd(), w = t.width;
    P top = add(t.foot, PT(0, t.size * .63f, 0));
    float warm = rnd(), sun = cloudCover(top);
    Tint hue = {.72f + .51f * warm, .75f + .23f * warm, .63f + .41f * rnd()};
    for (int k = 0; k < 22; k++) {
      float r = w * (.32f + .46f * rnd());
      float angle = phase + 2.39f * k;
      P axis = lateral(angle, .41f * w), mid = add(top, add(axis, PT(0, (rnd() - .5f) * w, 0)));
      P side = along(angle, r), up = add(mul(axis, .36f), PT(0, r, 0));
      Tint glow = leafLight(hue, unit(add(PT(0, 1.4f, 0), axis)), sun);
      deciduousSpray(mid, side, up, rnd() < .54f ? .125f : (rnd() < .75f ? .625f : .875f), lit(glow, .22f),
                     glow);
    }
  }
  flush();
}
// Use the outer rows of the actual slope to seat the tree crowns.
// Two stands can touch across a row boundary. A single moisture field
// places their breaks and changes the height and colour of the foliage.
typedef struct {
  P foot[2][NORTH_FOOT + 1];
} TreeLine;
static void foothills(TreeLine *slope) {
  material(METRO);
  seed = 0x470cb6u;
  for (int i = 1; i <= NORTH_LAST; i++)
    for (int side = 0; side < 2; side++) {
      P *near = slope[i - 1].foot[side], *far = slope[i].foot[side];
      for (int j = 1; j <= NORTH_FOOT; j++) {
        P a = near[j - 1], b = near[j], c = far[j - 1], d = far[j];
        float w = hypotf(b.x - a.x, b.z - a.z), span = hypotf(c.x - a.x, c.z - a.z);
        int count = (int)fminf(11, w * span / 31.f + rnd());
        for (int k = 0; k < count; k++) {
          float u = rnd(), v = rnd();
          P p = u + v < 1 ? add(mul(a, 1 - u - v), add(mul(b, u), mul(c, v)))
                          : add(mul(d, u + v - 1), add(mul(b, 1 - v), mul(c, 1 - u)));
          if (p.y < TOWN_Y + .5f || p.y > TOWN_Y + 109)
            continue;
          float grove = tuftField(.011f * p.x + .006f * p.z, .018f * p.z - .005f * p.x);
          float group = tuftField(p.x * .053f, p.z * .064f);
          float damp = turnProgress(.48f + .71f * grove + .43f * group + .15f * j / NORTH_FOOT);
          if (rnd() > .775f * damp)
            continue;
          float size = (.64f + .58f * rnd()) * (3.1f + 3.3f * damp);
          float height = size * (1.16f + 1.71f * rnd());
          Tint tint = blendSun((Tint){.108f, .143f, .023f}, (Tint){.031f, .076f, .027f},
                               turnProgress(damp - .47f * group));
          // Keep the canopy below the exposed rock ledges.
          estateTree(p, size, rnd() * 6.28f, lit(tint, .56f + .54f * rnd()), height);
        }
      }
    }
  flush();
}
// Use a rolling window to keep memory independent of ridge length.
// The same triangles cast the long afternoon shadow on the suburbs.
static void northRidge(void) {
  enum { W = NORTH_SIDE * 2 + 1 };
  Hillside rows[3][W], prev[W];
  unsigned saved = seed;
  seed = 0xc6e48279;
  moorPaths();
  Broadleaf trees[666];
  int treeCount = 0;
  TreeLine *slope = cw_alloc((NORTH_LAST + 1) * sizeof *slope, CW_MEM_GAME);
  material(PARK);
  Divide last = divideAt(0);
  float arc = 0;
  for (int i = -1; i <= NORTH_LAST + 1; ++i) {
    float line = fmaxf(0, fminf(i, NORTH_LAST));
    Divide a = divideAt(line - .5f), b = divideAt(line + .5f), at = divideAt(line);
    arc += hypotf(at.x - last.x, at.z - last.z);
    last = at;
    P right = unit(PT(a.z - b.z, 0, b.x - a.x));
    Hillside *next = rows[(i + 1) % 3], *here = rows[(i + 3) % 3], *before = rows[(i + 2) % 3];
    for (int j = 0; j < W; j++)
      next[j] = headlandPoint(at, right, j - NORTH_SIDE, arc);
    if (i < 1)
      continue;
    for (int j = 0; j < W; j++) {
      Hillside *h = here + j;
      P normal =
          bankNormal(here[j - (j > 0)].p, here[j + (j + 1 < W)].p, before[j].p, next[j].p, PT(0, 1, 0), .97f);
      h->light = daylight(h->light, normal, .29f + .71f * cloudCover(h->p));
    }
    for (int j = 0; j <= NORTH_FOOT; j++) {
      slope[i - 1].foot[0][j] = here[NORTH_FOOT - j].p;
      slope[i - 1].foot[1][j] = here[NORTH_SIDE + NORTH_WALL + j].p;
    }
    if (i > 1) {
      moorStand(prev, here, i - 1, trees, &treeCount);
      for (int j = 1; j < W; j++) {
        Hillside a = prev[j - 1], b = prev[j], c = here[j - 1], d = here[j];
        headlandVertex(a, i - 2, j - 1);
        headlandVertex(b, i - 2, j);
        headlandVertex(c, i - 1, j - 1);
        headlandVertex(c, i - 1, j - 1);
        headlandVertex(b, i - 2, j);
        headlandVertex(d, i - 1, j);
        townShade(a.p, b.p, c.p, 150);
        townShade(c.p, b.p, d.p, 150);
      }
    }
    if (i % (MAXV / (6 * (W - 1))) == 0)
      flush();
    memcpy(prev, here, sizeof prev);
  }
  flush();
  moorLeaves(trees, treeCount);
  foothills(slope);
  cw_free(slope);
  walkways->version++;
  seed = saved;
}
