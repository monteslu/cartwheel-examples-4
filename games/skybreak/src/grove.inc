// Interpolate on the exact diagonal used by mountainRange. A hiker
// standing on a steep shoulder must touch the actual grass at both feet.
static P parkPoint(float s, float d) {
  int j = 0, i = floorf(s), side = d < 0 ? -1 : 1;
  float r = fabsf(d);
  while (rangeSpan[j + 1] < r)
    j++;
  int l = j + (side < 0), h = j + (side > 0);
  float u = (r - rangeSpan[l]) / (rangeSpan[h] - rangeSpan[l]), v = s - i;
  if (u + v > 1) {
    i++;
    u = 1 - u;
    v = 1 - v;
    int k = h;
    h = l;
    l = k;
    return add(mul(section(side, i)[l], 1 - u - v),
               add(mul(section(side, i)[h], u), mul(section(side, i - 1)[l], v)));
  }
  return add(mul(section(side, i)[l], 1 - u - v),
             add(mul(section(side, i)[h], u), mul(section(side, i + 1)[l], v)));
}
static void parkShade(float s, float d, float h, float radius) {
  float axis = crownAxis(s);
  P shift = mul(day.direction, -.65f * h / day.direction.y);
  float a = s + dot(shift, along(axis, 1)) / 1.86f;
  float b = d + dot(shift, lateral(axis, 1));
  parkMark(s, d, radius * .75f, 1, .64f);
  parkMark(a, b, radius, 1, .95f);
  parkMark(.5f * (s + a), .5f * (d + b), radius * .92f, 1, .65f);
}
#include "heath.inc"
// Individually angled sprays of broad leaves from the top row of
// the same atlas as the firs. No billboards turn to follow the lens.
static void deciduousSpray(P p, P axis, P up, float u, Tint lower, Tint upper) {
  float du = rnd() < .5f ? -.122f : .122f;
  P a = add(p, mul(up, -1)), b = add(p, up);
  vertex(add(a, axis), lower, u - du, .247f);
  vertex(add(a, mul(axis, -1)), lower, u + du, .247f);
  vertex(add(b, axis), upper, u - du, .003f);
  vertex(add(b, axis), upper, u - du, .003f);
  vertex(add(a, mul(axis, -1)), lower, u + du, .247f);
  vertex(add(b, mul(axis, -1)), upper, u + du, .003f);
}
#include "tailoring.inc"
#include "wood.inc"
typedef struct {
  P foot;
  float size, width;
  unsigned seed;
  struct {
    float s, d;
  } park;
} Broadleaf;
// Trees in a sheltered hollow can spread in every direction. The
// wind shears the crowns on open ground and leaves a rough, low
// fan of foliage downwind. Bark and leaves replay the same forks.
static void hardwood(Broadleaf tree, bool bark) {
  seed = tree.seed;
  P foot = tree.foot;
  float h = tree.size, w = tree.width;
  float windward = tuftField(foot.x * .031f + 2.01f, foot.z * .029f);
  float gale = turnProgress(.36f + .34f * rnd() + .72f * windward);
  float kind = rnd();
  float upright = turnProgress(4.4f * (kind - .67f));
  float broad = turnProgress(3.1f * (.46f - kind));
  float open = .21f + .27f * rnd() + .11f * upright;
  w *= 1 + .14f * broad - .36f * upright;
  float angle = 6.28f * rnd();
  P wind = mul(lateral(.46f + .66f * windward, .22f * h), gale);
  P bend = add(lateral(angle, h * (.018f + .081f * rnd())), mul(wind, .53f));
  P fork = add(add(foot, bend), PT(0, open * h, 0));
  P knee = add(add(foot, mul(bend, .38f)), PT(0, .4f * open * h, 0));
  float warmth = rnd(), exposure = cloudCover(add(fork, PT(0, .37f * h, 0)));
  float grain = kind > .76f ? .375f : kind < .35f ? .625f : .125f;
  Tint wood = {.61f + .52f * warmth, .72f + .22f * kind, .81f - .18f * warmth};
  P crown = add(add(fork, mul(wind, .67f)), PT(0, h * (.83f - open), 0));
  if (bark)
    hardwoodFoot(foot, knee, fork, crown, tree.park.s, tree.park.d, h, grain, angle, exposure, wood);
  Tint hue = {.57f + .62f * warmth + .24f * upright, .67f + .29f * warmth + .22f * upright,
              .63f + .49f * rnd() - .22f * warmth};
  int arms = 8 + (int)(7 * rnd());
  for (int i = 0; i < arms; i++) {
    float layer = (i + .5f) / arms;
    angle += 1.69f + 1.31f * rnd();
    float spread = w * (.5f + .74f * rnd()) * sqrtf(1 - layer * layer);
    float height = h * (.115f + (.862f - open) * layer) + w * (.42f * rnd() - .19f);
    P out = lateral(angle, spread);
    P end = add(add(fork, out), add(mul(wind, layer), PT(0, height, 0)));
    P elbow = add(mul(add(fork, end), .5f),
                  add(lateral(angle + 1.41f, w * (rnd() - .5f) * .43f), PT(0, h * (.23f * rnd() - .09f), 0)));
    P curl = add(mul(end, .76f), mul(elbow, .24f));
    float radius = w * (.388f + .231f * rnd()) * (1 + .27f * upright);
    float tilt = .88f - .21f * broad - .13f * gale + .32f * upright;
    float phase = rnd() * 6.28f;
    if (bark) {
      // Stagger the collars up the trunk. A small elbow below the
      // canopy catches light without lifting the ends out of the leaves.
      P start = betweenPoints(fork, crown, .81f * layer * layer);
      P elbow2 = betweenPoints(elbow, start, .14f * layer);
      P first = add(betweenPoints(start, elbow2, .47f), PT(0, -.027f * h, 0));
      P limb[] = {start, first, elbow2, curl, end};
      float taper = h * (1.12f - .51f * layer);
      float r[] = {taper * .0115f, taper * .0082f, taper * .0067f, taper * .0036f, taper * .0003f};
      growth(limb, r, 5, 6, grain, .082f, angle, exposure, wood);
    }
    for (int k = 0; k < 4; k++) {
      float t = phase + 2.4f * k + .49f * rnd();
      P dir = unit(add(lateral(t, 1), PT(0, 1.37f * rnd() - .54f, 0)));
      float arm = radius * (.36f + .56f * rnd());
      P tip = add(end, add(mul(dir, arm), mul(wind, .22f * rnd())));
      float density = .36f + .29f * rnd();
      if (bark) {
        P twig[] = {curl, tip};
        float radii[] = {h * .0032f, 0};
        growth(twig, radii, 2, 3, grain, .049f, t, exposure * .82f, wood);
        continue;
      }
      unsigned next = seed;
      float light = exposure * (.41f + .71f * layer) * (.72f + .54f * rnd());
      Tint spray = lit(hue, .67f + .6f * rnd());
      for (int f = 0; f < 7; f++) {
        float yaw = t + f * 2.4f + .66f * rnd(), y = 2 * (f + rnd()) / 7 - 1;
        P n = add(lateral(yaw, sqrtf(fmaxf(0, 1 - y * y))), PT(0, y * tilt, 0));
        P pos = add(tip, mul(n, radius * (.14f + .37f * rnd())));
        float size = radius * density * (.53f + .58f * rnd());
        P axis = along(yaw, size);
        P up = mul(add(cross(n, along(yaw, 1)), PT(0, .15f + .43f * rnd(), 0)), size);
        P normal = unit(add(add(n, mul(dir, .72f)), lateral(angle, .42f)));
        Tint glow = leafLight(spray, normal, light);
        float u = kind < .35f ? .125f : kind > .67f ? .625f : .875f;
        if (rnd() < .24f)
          u = rnd() < .5f ? .125f : .625f;
        deciduousSpray(pos, axis, up, u, lit(glow, .48f), lit(glow, 1.36f));
      }
      seed = next;
    }
  }
}
#include "scrub.inc"
#include "hikers.inc"
// People on the far paths supply a scale cue even on a HUD-free run.
// Each stance samples both feet, so a steep face tilts the knees and hips.
static void walkers(void) {
  static const float groups[][3] = {
      {84, 35, 4},   {105, 47, 3},  {118, 34, 6},  {137, 52, 2},  {146, 27, 5},  {154, 45, 2},  {171, 53, 3},
      {191, 38, 4},  {208, 28, 3},  {226, 44, 2},  {248, 65, 3},  {267, 32, 6},  {333, 52, 2},  {360, 32, 5},
      {404, 30, 4},  {453, 39, 3},  {495, 44, 3},  {881, 26, 3},  {914, 59, 4},  {21, 26, 2},   {33, 22, 4},
      {42, 38, 3},   {40, 50, 2},   {580, 42, 2},  {625, 52, 3},  {783, 36, 4},  {1008, 18, 2}, {1043, 28, 5},
      {1151, 33, 3}, {1231, 15, 4}, {1271, 45, 2}, {1313, 38, 3}, {1337, 20, 7}, {1340, 60, 3}, {1394, 54, 2},
      {1402, 17, 5}, {1411, 24, 4}, {1431, 32, 4}};
  const unsigned jackets[] = {0xea3e23, 0xefb22c, 0x254962, 0x4c96d1, 0xf9e6c8,
                              0x8655a8, 0x262e39, 0x3d726d, 0xb72c45};
  const unsigned skin[] = {0xa15c45, 0xe1aa83, 0xbd7843, 0x693f2e};
  material(PLAIN);
  seed = 0x2d143839;
  hikerCount = 0;
  for (unsigned i = 0; i < sizeof groups / sizeof groups[0]; i++) {
    int firstCoat = (int)(9 * rnd()), stride = rnd() < .5f ? 4 : 5;
    for (int k = 0; k < groups[i][2]; k++) {
      float s = groups[i][0] + .92f * k + .32f * rnd(), d = groups[i][1] + 7 * (rnd() - .5f);
      if (d + 2 > crownWidth(s, 1))
        continue;
      if (n > SEAMS - 800)
        finishSewing();
      float scale = .87f + .24f * rnd(), yaw = crownAxis(s) - 1.6f + (rnd() - .5f) * 1.27f;
      P up = PT(0, scale, 0), f = along(yaw, scale), right = lateral(yaw, scale);
      P pt = parkPoint(s, d), hip = add(pt, mul(up, .894f)),
        shoulder = add(add(hip, mul(up, .55f)), mul(f, .044f));
      P head = add(shoulder, add(mul(up, .202f), mul(f, .031f)));
      int coat = jackets[(firstCoat + k * stride) % 9], boots = 0x362c28,
          denim = rnd() < .64f ? 0x282839 : 0x5d5348;
      int face = skin[(int)(rnd() * 4)];
      float build = .78f + .33f * rnd();
      P waist = add(hip, mul(up, .144f)), chest = add(shoulder, mul(up, -.137f));
      float gusset = build * .177f;
      SEW(right, f, 11, coat, {add(hip, mul(up, -.062f)), 0, 0, .26f},
          {add(hip, mul(up, -.042f)), gusset, .115f, .69f},
          {add(hip, mul(up, -.018f)), gusset * 1.05f, .123f, .96f},
          {add(hip, mul(up, .015f)), gusset * 1.034f, .119f, .68f},
          {add(hip, mul(up, .054f)), gusset * 1.093f, .128f, 1.16f}, {waist, gusset * .95f, .116f, .81f},
          {betweenPoints(waist, chest, .72f), gusset * 1.06f, .129f, 1.04f},
          {chest, gusset * 1.078f, .137f, .92f}, {add(shoulder, mul(up, -.036f)), .205f, .115f, .99f},
          {shoulder, .191f, .097f, 1.14f}, {add(shoulder, mul(up, .044f)), .103f, .084f, .76f},
          {add(shoulder, mul(up, .049f)), 0, 0, .51f});
      P collar = add(shoulder, mul(up, .045f));
      SEW(right, f, 9, coat, {add(collar, mul(up, -.034f)), .107f, .095f, .53f},
          {add(collar, mul(up, .017f)), .115f, .112f, 1.39f},
          {add(collar, mul(up, .046f)), .087f, .088f, .82f}, {add(collar, mul(up, .047f)), 0, 0, .47f});
      SEW(right, f, 4, 0x25242a, {add(hip, mul(f, .123f)), .004f, .004f, .74f},
          {add(waist, mul(f, .118f)), .004f, .004f, .81f}, {add(chest, mul(f, .137f)), .004f, .004f, .89f},
          {add(collar, mul(f, .111f)), .004f, .004f, .87f});
      if (rnd() < .57f) {
        int pack = rnd() < .5f ? 0x3a4748 : 0x854a28;
        P low = add(waist, mul(f, -.169f)), high = add(shoulder, mul(f, -.172f));
        SEW(right, f, 9, pack, {add(low, mul(up, -.079f)), 0, 0, .56f}, {low, .153f, .094f, .87f},
            {betweenPoints(low, high, .32f), .171f, .118f, .87f},
            {betweenPoints(low, high, .74f), .152f, .108f, 1.09f}, {high, .142f, .083f, 1.2f},
            {add(high, mul(up, .072f)), 0, 0, .81f});
        for (int side = -1; side <= 1; side += 2) {
          P strap = mul(right, .117f * side);
          SEW(right, f, 5, denim, {add(waist, strap), .018f, .016f, .65f},
              {add(add(waist, strap), mul(f, .091f)), .024f, .016f, 1.06f},
              {add(add(chest, strap), mul(f, .112f)), .025f, .016f, 1.19f},
              {add(add(shoulder, strap), mul(f, .09f)), .027f, .018f, .96f},
              {add(add(shoulder, strap), mul(up, .051f)), .027f, .018f, .94f},
              {add(high, strap), .024f, .017f, .54f});
        }
      }
      if (hikerCount >= (int)(sizeof hiker / sizeof hiker[0]))
        CW_FATAL("Skybreak hillside crowd overflow");
      hiker[hikerCount++] = (Hiker){.s = s,
                                    .scale = scale,
                                    .offset = 6.28f * rnd(),
                                    .rate = 4.41f + 3.17f * rnd(),
                                    .head = head,
                                    .look = along(yaw, 1),
                                    .across = lateral(yaw, 1),
                                    .face = face,
                                    .jacket = coat,
                                    .pose = (int)(rnd() * 5),
                                    .active = true};
      float step = .36f * (rnd() - .5f);
      for (int side = -1; side <= 1; side += 2) {
        P offset = add(mul(right, .162f * side), mul(f, step * side));
        P foot = parkPoint(s + dot(offset, along(crownAxis(s), 1)) / 1.86f,
                           d + dot(offset, lateral(crownAxis(s), 1)));
        P ankle = add(foot, mul(up, .068f)), socket = add(hip, mul(right, side * .089f));
        P knee = add(mul(add(socket, ankle), .5f), mul(f, .08f + step * side * .31f));
        SEW(right, f, 8, denim, {socket, .105f, .103f, .37f},
            {betweenPoints(socket, knee, .16f), .104f, .102f, .86f},
            {betweenPoints(socket, knee, .78f), .076f, .07f, .91f},
            {betweenPoints(socket, knee, .94f), .077f, .081f, 1.24f}, {knee, .071f, .078f, .79f},
            {betweenPoints(knee, ankle, .13f), .064f, .064f, .67f},
            {betweenPoints(knee, ankle, .34f), .072f, .074f, 1.04f},
            {betweenPoints(knee, ankle, .82f), .047f, .049f, .76f},
            {betweenPoints(knee, ankle, .91f), .058f, .057f, 1.06f}, {ankle, .051f, .054f, .63f});
        P sole = add(foot, mul(f, .057f));
        SEW(right, f, 8, boots, {add(sole, mul(up, -.021f)), 0, 0, .39f}, {sole, .066f, .141f, .81f},
            {add(sole, mul(up, .03f)), .069f, .149f, 1.32f}, {add(sole, mul(up, .062f)), .065f, .143f, .94f},
            {add(ankle, mul(up, .036f)), .057f, .068f, 1.1f}, {add(ankle, mul(up, .067f)), 0, 0, .69f});
      }
      parkShade(s, d, 1.75f * scale, .91f);
    }
  }
  finishSewing();
  crowdMesh();
}
#undef SEW
static void parkGrove(void) {
  static const float patches[][4] = {
      {17, 35, 8, 9},     {39, 67, 16, 11},  {64, 78, 7, 6},     {81, 57, 9, 7},    {89, 103, 13, 8},
      {107, 93, 12, 10},  {119, 53, 4, 6},   {129, 112, 11, 9},  {149, 87, 8, 8},   {167, 38, 4, 5},
      {185, 69, 5, 7},    {201, 50, 4, 6},   {231, 36, 3, 7},    {245, 55, 5, 4},   {263, 48, 8, 8},
      {303, 45, 4, 5},    {350, 66, 12, 8},  {372, 31, 4, 6},    {430, 69, 7, 7},   {495, 48, 9, 8},
      {606, 34, 6, 6},    {705, 38, 4, 7},   {869, 38, 4, 8},    {914, 41, 7, 11},  {1061, 47, 13, 11},
      {1183, 31, 7, 8},   {1354, 62, 6, 6},  {1410, 41, 9, 7},   {553, 43, 7, 5},   {619, 37, 4, 6},
      {691, 47, 7, 10},   {736, 24, 3, 5},   {792, 48, 11, 7},   {854, 27, 3, 5},   {979, 38, 8, 6},
      {1037, 23, 5, 7},   {1095, 50, 7, 8},  {1157, 28, 4, 5},   {1203, 58, 7, 11}, {1241, 33, 3, 4},
      {1268, 34, 5, 5},   {1284, 56, 12, 8}, {1302, 24, 4, 5},   {1325, 45, 5, 7},  {1365, 56, 6, 7},
      {1386, 30, 2, 5},   {1423, 49, 9, 6},  {1182, 89, 9, 8},   {1210, 71, 12, 7}, {1236, 52, 6, 5},
      {1252, 49, 8, 10},  {1259, 80, 7, 7},  {1289, 106, 11, 9}, {1299, 92, 6, 12}, {1319, 79, 7, 8},
      {1360, 108, 6, 10}, {1384, 88, 6, 9},  {1419, 68, 6, 9},   {1434, 82, 10, 8}, {1458, 41, 6, 7},
      {1477, 62, 9, 9},   {1492, 28, 5, 9},
  };
  Broadleaf trees[512];
  int count = 0;
  seed = 0x9ea7832;
  for (unsigned i = 0; i < sizeof patches / sizeof patches[0]; i++) {
    const float *plot = patches[i];
    for (int j = 0; j < plot[2] && count < (int)(sizeof trees / sizeof trees[0]); j++) {
      float s = plot[0] + (rnd() - .5f) * plot[2] * 2, d = plot[1] + (rnd() - .5f) * (12 + plot[2]);
      if (d > crownWidth(s, 1) - 4 || d < 13 || onPath(s, d))
        continue;
      P base = parkPoint(s, d);
      float height = plot[3] * (.58f + .87f * rnd()), width = height * (.242f + .24f * rnd());
      trees[count++] =
          (Broadleaf){.foot = base, .size = height, .width = width, .seed = seed, .park = {s, d}};
      intercept(base, width * 1.16f, height);
      parkShade(s, d, height, width * 1.6f);
    }
  }
  for (int k = 0; k < 2; k++) {
    material(PINE);
    for (int i = 0; i < count; i++)
      hardwood(trees[i], k == 0);
  }
  heathStone(length(route));
  scrubLine(length(route));
  walkers();
  walkways->version++;
}
