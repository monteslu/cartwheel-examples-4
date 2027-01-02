// The upland divides above the first park. The race bends inland, while
// the older limestone spur runs north, then encloses the station district.
// Each survey point gives centre, crest height and half width in metres.
typedef struct {
  float x, z, y, rim;
} Divide;
static const Divide promontory[] = {
    {281, -476, -228, 29},       {276, -539, -194, 51},       {261, -588, -192, 57},       {237, -672, -214, 65},
    {207, -793, -265, 71},       {163, -921, -304, 84},       {126, -1083, -341, 103},     {115, -1241, -359, 136},
    {132, -1498, -391, 185},      {112, -1836, -407, 163},       {-39, -2210, -419, 173},     {-319, -2660, -387, 211},
    {-457, -3348, -342, 236},    {-442, -4334, -306, 267},    {-190, -5412, -307, 223},    {386, -6491, -316, 242},
    {1293, -7146, -325, 263},    {2322, -7520, -341, 297},    {3462, -7581, -386, 345},    {4438, -7390, -485, 266},
    {5499, -6938, -569, 213},    {6313, -6288, -724, 185},    {6920, -5533, -1075, 214},   {7517, -4862, -1610, 148},
};
enum {
  NORTH_DETAIL = 2,
  NORTH_STEPS = 28 * NORTH_DETAIL,
  NORTH_LAST = NORTH_STEPS * (sizeof promontory / sizeof promontory[0] - 1),
  NORTH_SOD = 11 * NORTH_DETAIL,
  NORTH_WALL = NORTH_SOD + 119,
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
// Beds meet along the bisectors of irregularly spaced joints.
// Return one fractured plate, with a bevel on the broken edge.
// Evaluate this in distances on the face, outside either trail.
typedef struct {
  float height, edge;
} Plate;
static Plate splitStone(float u, float v) {
  int x = (int)floorf(u), y = (int)floorf(v);
  float first = 8, second = 8, block = 0;
  for (int j = y - 1; j <= y + 1; j++) {
    for (int i = x - 1; i <= x + 1; i++) {
      float a = u - i - .5f - .42f * tuftValue(i, j);
      float b = v - j - .5f - .41f * tuftValue(i - 633, j + 17);
      float d = a * a + b * b;
      if (d < first) {
        second = first;
        first = d;
        block = tuftValue(i + 51, j + 245) + a * .31f + b * .16f;
      } else if (d < second)
        second = d;
    }
  }
  float edge = 1 - turnProgress(4.35f * (second - first));
  return (Plate){block * (1 - .7f * edge) - .79f * first, edge};
}
static Hillside headlandPoint(Divide at, P right, int j, float arc) {
  int side = j < 0 ? -1 : 1;
  float u = fminf(1, fabsf(j / (float)NORTH_SOD));
  float v = fminf(1, fmaxf(0, (abs(j) - NORTH_SOD) / (float)(NORTH_WALL - NORTH_SOD)));
  float base = fmaxf(0, (abs(j) - NORTH_WALL) / (float)NORTH_FOOT);
  float fold = tuftField(.019f * at.x, .014f * at.z + .53f * side);
  float notch = tuftField(.047f * at.x + .72f * side, .057f * at.z + .49f * fold);
  // A resistant limestone cap carries the pasture around the harbour.
  // Keep the erosion of the talus below independent of that of the lip.
  float eroded = turnProgress((arc - 1280) / 2670);
  float incision = .15f + .85f * turnProgress((arc - 13400) / 4300);
  float rib = (.22f * fold + .118f * notch) * (1 - .55f * eroded);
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
  // The far spur rises into a sequence of fault blocks. Their lips
  // run obliquely across the watershed. The turf thins where a bed
  // breaks at the skyline and deepens again on its sheltered back.
  float flankU = side * u * at.rim;
  float chain = tuftField(.0029f * arc + .0017f * flankU, .014f * flankU + .43f * hollow);
  float tilt = .0144f * arc - .0057f * flankU + .56f * chain;
  float cap = tuftField(tilt, .0172f * flankU + .32f * fold);
  float step = turnProgress(2.77f * (cap + .14f * bed + .22f * chain + .061f));
  float scar = 1 - turnProgress(5.8f * fabsf(cap - .083f - .17f * tor));
  float summit = turnProgress((.76f + .82f * heart) * (.77f + .95f * chain + .3f * tor));
  float crags = fmaxf(0, (step - .14f) * (1 + .7f * tor) + .55f * cap + .75f * heart);
  float stratum = tuftField(.032f * arc - .024f * flankU, .061f * flankU + .48f * cap);
  float plateau = turnProgress((arc - 279) / 1120);
  // Leave the watershed passable. The hardest spurs surface along
  // the side of the uplift, away from the central path.
  float crown = turnProgress((fabsf(flankU) - 15) / 40);
  float uplift = turnProgress((arc - 1785) / 574) * (.28f + .72f * crown);
  float stony = plateau * (.12f + .88f * uplift * incision);
  float exposed = turnProgress(.73f * step + .44f * scar + .38f * stratum + .31f * cap);
  p.y += (1.21f + 4 * stony) * (step + .42f * cap - .55f + .32f * stratum);
  p.y += plateau * 9 * chain + stony * (14 * summit * crags + 2.2f * bed - 3.9f * scar);
  // Three former glacier outlets cut the divide. Incise the saddles
  // across the crest rather than extruding each wall up to a level rim.
  float drainage = tuftField(.00119f * arc + .00083f * flankU, .00199f * flankU + .14f * spur);
  float peak = tuftField(.00265f * arc - .00214f * flankU, .00243f * flankU + .51f * drainage);
  float spurLine = turnProgress(.47f + 1.14f * drainage + .69f * peak);
  float lipRise = 136 * drainage + 78 * peak + 34 * spur + 25 * hollow;
  float saddle = fmaxf(.06f, fminf(1, (at.y - TOWN_Y) / 450.f));
  p.y += eroded * incision * saddle * (lipRise + heart * (51 + 77 * spurLine) - 31);
  float alt = fmaxf(p.y - TOWN_Y, 1);
  float floor = fminf(alt * .46f, 73 + 24 * tuftField(arc * .0045f, side * .45f));
  float drop = v * v * (.314f + .686f * v) * (alt - floor);
  // A notch in the rim should die out into the rock below it. Measure
  // the eroded flanks from a smooth watershed, so variations in the
  // edge height don't propagate vertically down the whole face.
  float watershedY = at.y + incision * saddle * (136 * drainage + 78 * peak - 31);
  float blend = eroded * turnProgress(drop / 166);
  float depth = drop + blend * (watershedY - p.y);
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
  float nose = turnProgress(depth / 79) * (1 - .78f * talus);
  float cut = nose * (21 * pocket + 12 * shear + 9 * block - 6 * joint + 5.6f * fracture);
  float strut = turnProgress(.66f + .67f * flank - .36f * line);
  cut *= .32f + .81f * strut;
  // A long scarp dissolves into individual blocks and fans of scree.
  // Give the basal slopes a gentler angle than the exposed upper beds.
  float weather = 14 * shelf + 11 * bench + 7 * line + 3.9f * gash + 3.6f * ledge;
  float reach =
      6.9f * tanhf(depth * .156f) + .061f * depth + fan + cut + t * (10 + weather + 8 * fault) +
      apron * ((1 - .63f * talus) * (32 * flank + 18 * fault + 14 * spine - 10 * throat) - rib * at.rim);
  // Younger joints cut across the inclined beds. Leave small,
  // sun-facing ledges above the vertical seams and a broader
  // apron where falling debris fills the foot of the wall.
  float crack = tuftField(.033f * arc + .0028f * depth + .46f * fault, .0124f * depth + .41f * line);
  float seam = turnProgress(1 - 5.2f * fabsf(crack + .119f * gash + .085f * shelf));
  float bedding = tuftField(.004f * arc - .0029f * depth, .061f * dip + .31f * ledge);
  float lip = turnProgress(3.39f * (bedding - .14f + .34f * line));
  float rift = turnProgress((depth - 2) / 24) * (1 - talus);
  float plinth = tuftField(.022f * arc + .007f * dip + .39f * pocket, .019f * depth + .55f * spine);
  float crumbling = turnProgress(.51f + .54f * spine + .61f * plinth - .26f * shelf);
  reach +=
      rift * ((2.8f + 4.9f * crumbling) * crack - 4.8f * seam + 4.4f * lip + 3 * bedding + 4.6f * plinth);
  // Older strata run in tall ribs while softer material below
  // them breaks into short horizontal benches. The lower apron
  // leans out into the valley in place of an undercut.
  float cross = arc + 18 * shear + 9 * line + .14f * depth;
  Plate upper = splitStone(.0137f * cross, .0057f * dip + .18f * block);
  Plate lower = splitStone(.0063f * arc - .15f * fault, .024f * dip + .073f * ledge);
  float worn = turnProgress(.44f + 1.1f * flank + .71f * line + .27f * spine);
  float exposure = turnProgress((depth - 6) / 39.f) * (1 - .92f * talus);
  float ridge = (12 * upper.height - 9 * upper.edge) * (.32f + .89f * worn);
  float slab = (7.6f * lower.height - 5.3f * lower.edge) * (1 - .81f * worn);
  reach += exposure * (ridge + slab) + .038f * depth;
  // Spread the final rockfall into a low, wooded slope. Keep this
  // separate from the fault displacement above so each drainage can
  // flatten towards the road and the lower triangles stay in order.
  float debris = tuftField(.0063f * arc + .49f * side, .72f + 1.73f * base);
  float runoff = tuftField(.022f * arc + .34f * debris, 2.36f * base - .49f * side);
  float delta = base * (1 - base);
  float extent = 117 + 38 * flank + 57 * tuftField(arc * .005f, side * .948f);
  reach += base * extent + delta * (12 * debris + 13 * runoff);
  // Across the basin the tilted lava beds break into long terraces
  // above the fans. Their paired scarps remain legible from the high pass.
  float farSide = turnProgress((arc - 1260) / 1995);
  float swell = tuftField(.00183f * along, .00231f * dip + .32f * flank);
  float rill = tuftField(.00622f * along - .00051f * depth, .00152f * depth + .28f * swell);
  float bank = turnProgress(4.87f * (shelf + .26f * fault + .035f));
  // Follow each bed around the escarpment. Lower undulations stay
  // continuous across the narrow fissures left by cross-cutting faults.
  float foldAxis = p.y - depth + 27*swell + 12*fault + 5*line + 91*tuftField(.00036f * along, 2.73f);
  float layer = tuftField(.00043f * along, .0128f*foldAxis);
  float resistant = turnProgress(4.5f*(layer + .17f*rill));
  float terrace = 74*swell + 25*rill + 28*(bank-.5f) + 19*resistant + 32*layer;
  float plain = .192f * depth + terrace * apron + fan * .71f + base * extent;
  reach += farSide * (.68f + .18f * bench) * (plain - reach);
  // The tributaries join obliquely and fan out below the shoulders.
  // A depth-scaled offset on every narrow gully would turn minor
  // differences near the crest into a row of parallel buttresses.
  float divide = tuftField(.00056f * along + .00063f * depth, .00107f * depth - .00025f * along);
  float watershed = along + .19f * depth + 291 * divide + 84 * swell + 74 * drainage;
  float valley = tuftField(.00069f * watershed, .00137f * depth + .32f * divide);
  float fanAxis = .00193f * watershed + .00079f * depth + .47f * valley;
  float ravine = tuftField(fanAxis, .00237f * depth - .00091f * along + .58f * peak);
  float toe = turnProgress(.49f + .76f * valley + .49f * ravine + .21f * swell + .14f * rill);
  float skirt = .417f + .226f * toe + .246f * v + .36f * talus;
  float tributary = 1 - turnProgress(3.27f * fabsf(ravine + .13f * rill + .22f * shelf));
  float runout = .67f * terrace + 84 * ravine + 106 * valley + 35 * swell + 21 * rill;
  runout -= tributary * (.74f + .6f * resistant) * (41 - 36 * talus);
  float slumped = .31f * reach + depth * skirt + runout * apron + base * (1.14f * extent + 71);
  // The river has undercut the outer face. Only the eastern scree
  // can fan out into the plain below the bend.
  float fanOut = turnProgress((depth - 220) / 1250);
  if (side < 0)
    fanOut *= turnProgress((arc - 5150) / 3270);
  float erosion = eroded * (incision + (1 - incision) * fanOut);
  reach += erosion * (slumped - reach) - blend * rib * at.rim;
  p = add(p, mul(right, side * reach));
  p.y -= drop + base * (1.61f - .61f * base) * (floor + 5) - delta * (29 * debris + 14 * runoff);
  float pasture = turnProgress((1 - u) * 6.4f + .63f + .51f * bed - .17f * depth);
  pasture *= 1 - .88f * exposed * stony * summit;
  float scrub = turnProgress((talus + .52f * ledge + .19f * line - .32f) * 1.95f);
  float heath = turnProgress((shelf + .69f * line + .47f * ledge - .51f) * 1.9f) * apron;
  float brush = fmaxf(.71f * scrub, heath * .57f);
  pasture = fmaxf(pasture, brush);
  pasture = fmaxf(pasture, turnProgress(base * (2.67f + 1.97f * debris + 1.04f * runoff)));
  float groves = turnProgress(.29f + .76f * toe + .82f * talus - .34f * gash + .38f * swell + .21f * fault);
  float brushLine = turnProgress(.24f + .68f * groves + .2f * pocket + .28f * shelf + .21f * ledge);
  float mature = eroded * apron;
  pasture = fmaxf(pasture, mature * brushLine);
  Tint grass = {1.27f, 1.12f, .93f};
  grass = blendSun(grass, (Tint){.35f, .61f, .7f}, mature * (.44f + .45f * brushLine));
  Tint rock = {1.08f, 1.12f, 1.16f};
  Tint hue = blendSun(rock, grass, pasture);
  float fissure = tuftField(.008f * along + .35f * line, dip * .027f + .51f * fault);
  float mineral = .79f + .26f * shelf + .28f * line + .19f * ledge + .43f * fissure + .2f * bench;
  mineral = fmaxf(.24f, mineral + (.96f + .114f * bed - mineral) * pasture);
  mineral *= (1 - .27f * throat * apron) * (1 - .21f * heath) * (1 - .51f * talus);
  mineral *= 1 + (.29f * pocket - .23f * joint - .051f) * nose;
  mineral *= 1 - rift * (.34f * seam - .09f * lip - .11f * crack);
  float fractureShadow = (.62f * upper.edge - .37f * upper.height) * worn +
                         (.5f * lower.edge - .29f * lower.height) * (1 - worn);
  mineral *= 1 + exposure * (.28f - fractureShadow);
  mineral *= 1 - base * (.24f + .14f * debris);
  float streak = turnProgress(.44f + .93f * rill + .43f * throat);
  float lightBed = .62f + .44f*resistant + .19f*layer - .26f*streak + .14f*bank;
  mineral += farSide * apron * (1 - talus) * (.74f * lightBed - .77f * mineral);
  mineral *= 1 - farSide * apron * (.09f + .22f * streak - .08f * bank);
  mineral = mineral * (1 - .36f * mature) + mature * (.31f + .24f * ravine + .19f * swell);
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
  // Two livestock tracks part at the saddle and find their own way
  // around the side of the moor. Join the main way at the same
  // survey coordinates, so no end is left hanging over a bluff.
  const Knot rim[] = {{151, -2}, {158, -5}, {172, -7}, {191, -5}, {199, -6}, {213, -4},
                      {228, -7}, {251, -6}, {264, -4}, {278, -5}, {298, 0}};
  const Knot crown[] = {{205, 1}, {215, 5}, {222, 7}, {236, 6}, {241, 7}, {254, 5}, {261, 4}};
  const Knot cut[] = {{213, -4}, {211, -2}, {219, -1}, {226, 1}, {242, 2}};
  const Knot spring[] = {{298, 0}, {304, 4}, {315, 6}, {332, 5}, {349, 6}, {355, 3}, {364, -2}};
#define NORTH_PATH(route, width) northPath(route, sizeof route / sizeof *route, width)
  NORTH_PATH(summit, 2.07f);
  NORTH_PATH(crosswalk, 1.05f);
  NORTH_PATH(loop, .78f);
  NORTH_PATH(descent, 1.22f);
  NORTH_PATH(rim, 1.13f);
  NORTH_PATH(crown, 1.34f);
  NORTH_PATH(cut, .94f);
  NORTH_PATH(spring, 1.02f);
#undef NORTH_PATH
}
static void headlandVertex(Hillside point, int i, int j) {
  Knot atlas = moorAtlas(i / (float)NORTH_DETAIL, (j - NORTH_SIDE) / (float)NORTH_DETAIL);
  if (abs(j - NORTH_SIDE) >= NORTH_WALL)
    atlas = (Knot){-24, -160};
  vertex(point.p, point.light, point.cover, 1);
  trailCoord[n - 1] = (t3_vec4){point.cover, 1, (atlas.s + 24) / 1536.f, .5f + atlas.d / 320.f};
}
// Small clumps of oaks catch the light. A few rise clear of the
// skyline in long views. Plant them in the rendered turf triangles.
static void moorStand(Hillside *prev, Hillside *here, int i, Broadleaf *trees, int *count) {
  float s = i / (float)NORTH_DETAIL;
  float cover = .67f * tuftField(.067f * s, .62f) + .33f * tuftField(.153f * s, -.76f);
  if (s < 27 || s > 518 || cover < -.22f)
    return;
  for (int k = 0; k < 4 && *count < 666; k++) {
    float j = .42f + .49f * (rnd() + rnd());
    float side = tuftField(.038f * s, 7.26f) > 0 ? -1 : 1;
    if (rnd() < .24f)
      side = -side;
    int idx = (int)floorf(NORTH_SIDE + (7.14f * NORTH_DETAIL) * j * side);
    if (idx <= NORTH_SIDE - NORTH_SOD || idx >= NORTH_SIDE + NORTH_SOD - 1)
      continue;
    float u = rnd(), v = rnd();
    if (u + v > 1) {
      u = 1 - u;
      v = 1 - v;
    }
    Knot t = moorAtlas((i - 1 + v) / NORTH_DETAIL, (idx - NORTH_SIDE + u) / NORTH_DETAIL);
    if (onPath(t.s, t.d) || rnd() > (.353f + .57f * cover))
      continue;
    P p = add(mul(prev[idx].p, 1 - u - v), add(mul(prev[idx + 1].p, u), mul(here[idx].p, v)));
    float h = (4.3f + 6.4f * rnd()) * (.84f + .41f * cover);
    float width = h * (.32f + .24f * rnd());
    trees[(*count)++] = (Broadleaf){.foot = p, .size = h, .width = width, .seed = seed};
    parkMark(t.s, t.d, .52f * h, 1, .91f);
    Divide a = divideAt(i - 1), b = divideAt(i);
    P along = unit(PT(b.x - a.x, 0, b.z - a.z));
    P right = PT(-along.z, 0, along.x);
    P shift = mul(day.direction, -.63f * h / day.direction.y);
    float dist = hypotf(b.x - a.x, b.z - a.z);
    Knot shadow = moorAtlas((i - 1 + v + dot(shift, along) / dist) / NORTH_DETAIL,
                            (idx - NORTH_SIDE + u + dot(shift, right) * NORTH_SOD / a.rim) / NORTH_DETAIL);
    parkMark(shadow.s, shadow.d, .69f * h, 1, .91f);
  }
}
static void moorLeaves(Broadleaf *trees, int count) {
  material(PINE);
  for (int i = 0; i < count; i++) {
    Broadleaf t = trees[i];
    if (t.foot.z > -762) {
      hardwood(t, true);
      continue;
    }
    P stem[] = {add(t.foot, PT(0, -.67f, 0)), add(t.foot, PT(0, .68f * t.size, 0))};
    float r[] = {.034f * t.size, .013f * t.size};
    growth(stem, r, 2, 5, .125f, .13f, (t.seed % 113) * .0556f, cloudCover(stem[1]), lit(WHITE, .77f));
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
// Keep the neighbouring crests until all four horizons have been
// traced. Only the final shading and the indexed surface stay resident.
static void northRidge(void) {
  enum { W = NORTH_SIDE * 2 + 1 };
  Hillside(*rows)[W] = cw_alloc((NORTH_LAST + 1) * sizeof *rows, CW_MEM_GAME);
  unsigned saved = seed;
  seed = 0xc6e48279;
  moorPaths();
  Broadleaf trees[666];
  int treeCount = 0;
  TreeLine *slope = cw_alloc((NORTH_LAST + 1) * sizeof *slope, CW_MEM_GAME);
  material(PARK);
  Divide last = divideAt(0);
  float arc = 0;
  for (int i = 0; i <= NORTH_LAST; ++i) {
    Divide a = divideAt(i - .5f), b = divideAt(i + .5f), at = divideAt(i);
    arc += hypotf(at.x - last.x, at.z - last.z);
    last = at;
    P right = unit(PT(a.z - b.z, 0, b.x - a.x));
    for (int j = 0; j < W; j++)
      rows[i][j] = headlandPoint(at, right, j - NORTH_SIDE, arc);
  }
  // Erode overhangs along the wall as well as down the face. For
  // each pass read the previous row before its in-place update.
  for (int pass = 0; pass < 3; ++pass) {
    P previous[W];
    for (int j = 0; j < W; ++j)
      previous[j] = rows[0][j].p;
    for (int i = 1; i < NORTH_LAST; ++i) {
      P left = rows[i][0].p;
      for (int j = 1; j < W - 1; ++j) {
        P point = rows[i][j].p;
        int depth = abs(j - NORTH_SIDE) - NORTH_SOD;
        float wall = turnProgress((depth + 2) / 13.f);
        float along = .21f + .091f * wall;
        float across = .17f - .091f * wall;
        P eroded =
            add(mul(add(previous[j], rows[i + 1][j].p), along), mul(add(left, rows[i][j + 1].p), across));
        rows[i][j].p = add(mul(point, .24f), eroded);
        left = previous[j] = point;
      }
    }
  }
  for (int i = 0; i <= NORTH_LAST; ++i) {
    Hillside *here = rows[i], *prev = rows[i - (i > 0)], *next = rows[i + (i < NORTH_LAST)];
    for (int j = 0; j < W; j++) {
      Hillside *h = here + j;
      P normal =
          bankNormal(here[j - (j > 0)].p, here[j + (j + 1 < W)].p, prev[j].p, next[j].p, PT(0, 1, 0), .97f);
      float blocked = 0;
      for (int sign = -1; sign <= 1; sign += 2) {
        float along = 0, across = 0;
        for (int k = 1; k <= 27; k *= 3) {
          int a = i + sign * k, b = j + sign * k;
          if (a >= 0 && a <= NORTH_LAST)
            along = fmaxf(along, skyAngle(h->p, normal, rows[a][j].p));
          if (b >= 0 && b < W)
            across = fmaxf(across, skyAngle(h->p, normal, here[b].p));
        }
        blocked += along + across;
      }
      h->light = faceLight(h->light, normal, .12f + .88f * cloudCover(h->p), blocked);
    }
    for (int j = 0; j <= NORTH_FOOT; j++) {
      slope[i].foot[0][j] = here[NORTH_FOOT - j].p;
      slope[i].foot[1][j] = here[NORTH_SIDE + NORTH_WALL + j].p;
    }
    if (!i)
      continue;
    if (!(i % NORTH_DETAIL))
      moorStand(prev, here, i, trees, &treeCount);
    if (n + W > GRID_LIMIT)
      flushGrid(W, 1);
    if (!n)
      for (int j = 0; j < W; ++j)
        headlandVertex(prev[j], i - 1, j);
    for (int j = 0; j < W; ++j)
      headlandVertex(here[j], i, j);
    for (int j = 1; j < W; j++) {
      Hillside a = prev[j - 1], b = prev[j], c = here[j - 1], d = here[j];
      townShade(a.p, b.p, c.p, 150);
      townShade(c.p, b.p, d.p, 150);
    }
  }
  flushGrid(W, 1);
  cw_free(rows);
  moorLeaves(trees, treeCount);
  foothills(slope);
  cw_free(slope);
  walkways->version++;
  seed = saved;
}
