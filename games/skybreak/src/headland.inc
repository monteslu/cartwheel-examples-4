// The upland divides above the first park. The race bends inland, while
// the older limestone spur runs north, then encloses the station district.
// Each survey point gives centre, crest height and half width in metres.
typedef struct {
  float x, z, y, rim;
} Divide;
static const Divide promontory[] = {
    {281, -476, -228, 29},    {276, -539, -194, 51},    {261, -588, -192, 57},    {242, -672, -199, 54},
    {208, -793, -229, 48},    {170, -897, -248, 47},    {141, -1043, -270, 48},   {125, -1213, -289, 39},
    {126, -1432, -324, 31},   {142, -1647, -381, 35},   {179, -1904, -432, 39},   {249, -2350, -504, 38},
    {364, -2647, -559, 44},   {509, -2870, -642, 43},   {720, -3091, -721, 36},   {903, -3222, -814, 38},
    {1244, -3456, -975, 46},  {1479, -3532, -1016, 61}, {1882, -3581, -1119, 72}, {2161, -3550, -1240, 75},
    {2483, -3537, -1293, 69}, {2968, -3611, -1404, 77}, {3444, -3753, -1443, 94}, {3904, -3921, -1577, 85},
};
enum {
  NORTH_STEPS = 28,
  NORTH_LAST = NORTH_STEPS * (sizeof promontory / sizeof promontory[0] - 1),
  NORTH_SOD = 11,
  NORTH_SIDE = NORTH_SOD + 19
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
static Hillside headlandPoint(Divide at, P right, int j) {
  int side = j < 0 ? -1 : 1;
  float u = fminf(1, fabsf(j / (float)NORTH_SOD));
  float v = fmaxf(0, (abs(j) - NORTH_SOD) / (float)(NORTH_SIDE - NORTH_SOD));
  float fold = tuftField(.019f * at.x, .014f * at.z + .53f * side);
  float notch = tuftField(.047f * at.x + .72f * side, .057f * at.z + .49f * fold);
  float rib = .22f * fold + .118f * notch;
  float rim = (1 + rib) * at.rim;
  P p = add(PT(at.x, at.y, at.z), mul(right, side * rim * u));
  float tor = tuftField(.031f * p.x + .38f * notch, .028f * p.z);
  float bed = tuftField(.076f * p.x, .061f * p.z);
  float heart = 1 - u * u;
  p.y += 4.1f * tor + 1.66f * bed + 1.9f * fold + 2.7f * heart - 6.4f * u * u * u * u;
  float alt = fmaxf(p.y - TOWN_Y, 1);
  float depth = v * v * (.314f + .686f * v) * (alt + 18);
  float line = tuftField(.039f * at.z + .027f * at.x + .316f * notch, .008f * depth);
  float gash = tuftField(.096f * at.x - .093f * at.z + .53f * line, .018f * depth);
  float ledge = tuftField(.032f * at.x - .047f * at.z, .13f * depth + .17f * gash);
  float t = turnProgress(depth / 24);
  float flare = depth * (.047f + .035f * fold) + 34 * turnProgress((v - .68f) / .32f);
  float relief = .56f * line + .28f * gash + .16f * ledge;
  float reach = 7.3f * tanhf(depth * .156f) + t * (10.1f + 21 * relief) + flare;
  p = add(p, mul(right, side * reach));
  p.y -= depth;
  float pasture = turnProgress((1 - u) * 6.4f + .63f + .51f * bed - .17f * depth);
  Tint grass = {1.27f, 1.12f, .93f};
  Tint rock = {1.08f, 1.12f, 1.16f};
  Tint hue = blendSun(rock, grass, pasture);
  float fissure = tuftField(at.x * .011f + at.z * .0177f + .47f * line, p.y * .041f);
  float mineral = .82f + .45f * relief + .29f * ledge + .13f * notch + .42f * fissure;
  mineral = fmaxf(.22f, mineral + (.96f + .114f * bed - mineral) * pasture);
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
  material(PARK);
  for (int i = -1; i <= NORTH_LAST + 1; ++i) {
    float line = fmaxf(0, fminf(i, NORTH_LAST));
    Divide a = divideAt(line - .5f), b = divideAt(line + .5f), at = divideAt(line);
    P right = unit(PT(a.z - b.z, 0, b.x - a.x));
    Hillside *next = rows[(i + 1) % 3], *here = rows[(i + 3) % 3], *before = rows[(i + 2) % 3];
    for (int j = 0; j < W; j++)
      next[j] = headlandPoint(at, right, j - NORTH_SIDE);
    if (i < 1)
      continue;
    for (int j = 0; j < W; j++) {
      Hillside *h = here + j;
      P normal =
          bankNormal(here[j - (j > 0)].p, here[j + (j + 1 < W)].p, before[j].p, next[j].p, PT(0, 1, 0), .97f);
      h->light = daylight(h->light, normal, .29f + .71f * cloudCover(h->p));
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
    if (i % 72 == 0)
      flush();
    memcpy(prev, here, sizeof prev);
  }
  flush();
  moorLeaves(trees, treeCount);
  walkways->version++;
  seed = saved;
}
