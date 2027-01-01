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
typedef struct {
  P foot;
  float size, width;
  unsigned seed;
} Broadleaf;
static void hardwood(Broadleaf tree, bool bark) {
  seed = tree.seed;
  float h = tree.size, w = tree.width;
  float open = .27f + .21f * rnd(), angle = 6.28f * rnd();
  P bend = lateral(angle, h * (.032f + .145f * rnd())), foot = tree.foot;
  P fork = add(add(foot, bend), PT(0, open * h, 0));
  if (bark)
    rod(add(foot, PT(0, -.17f * h, 0)), fork, .033f * h, .021f * h, 0x513c29, 6);
  float warmth = rnd(), exposure = cloudCover(add(fork, PT(0, .36f * h, 0)));
  Tint hue = {.62f + .62f * warmth, .68f + .24f * warmth, .53f + .38f * rnd()};
  int arms = 7 + (int)(7 * rnd());
  for (int i = 0; i < arms; i++) {
    float layer = (i + .5f) / arms;
    angle += 1.93f + rnd();
    float spread = w * (.61f + .67f * rnd()) * sqrtf(1 - layer * layer);
    P end = add(add(fork, lateral(angle, spread)),
                PT(0, h * (.14f + (.82f - open) * layer) + w * (.32f * rnd() - .16f), 0));
    P elbow = add(mul(add(fork, end), .5f), PT(0, h * (.14f * rnd() - .055f), 0));
    if (bark) {
      rod(fork, elbow, h * .012f, h * .006f, 0x604737, 4);
      rod(elbow, end, h * .006f, 0, 0x766148, 3);
      continue;
    }
    // Keep the branching pattern identical in the wood and leaf passes.
    unsigned next = seed;
    float radius = w * (.39f + .25f * rnd()), phase = rnd() * 6.28f;
    for (int k = 0; k < 19; k++) {
      float t = phase + 2.4f * k + .37f * rnd(), y = (k + rnd()) / 9.5f - 1;
      float x = sqrtf(1 - y * y);
      P n = add(lateral(t, x), PT(0, y, 0));
      P dir = unit(add(n, lateral(angle, .58f)));
      P pos = add(end, mul(n, radius * (.51f + .46f * rnd())));
      float size = radius * (.37f + .42f * rnd());
      P side = along(t, size), up = mul(add(cross(n, along(t, 1)), PT(0, .42f, 0)), size);
      float sun = exposure * (.59f + .7f * layer) * (.62f + .4f * rnd());
      Tint light = leafLight(hue, dir, sun);
      float u = rnd() < .63f ? .125f : (rnd() < .5f ? .625f : .875f);
      deciduousSpray(pos, side, up, u, lit(light, .55f), lit(light, 1.34f));
    }
    seed = next;
  }
}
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
  for (unsigned i = 0; i < sizeof groups / sizeof groups[0]; i++) {
    for (int k = 0; k < groups[i][2]; k++) {
      float s = groups[i][0] + .92f * k + .32f * rnd(), d = groups[i][1] + 7 * (rnd() - .5f);
      if (d + 2 > crownWidth(s, 1))
        continue;
      float scale = .87f + .24f * rnd(), yaw = crownAxis(s) - 1.6f + (rnd() - .5f) * 2.3f;
      P up = PT(0, scale, 0), f = along(yaw, scale), right = lateral(yaw, scale);
      P pt = parkPoint(s, d), hip = add(pt, mul(up, .894f)),
        shoulder = add(add(hip, mul(up, .55f)), mul(f, .044f));
      P head = add(shoulder, mul(up, .167f));
      int coat = jackets[(int)(rnd() * 9)], boots = 0x362c28, denim = rnd() < .64f ? 0x282839 : 0x5d5348;
      int face = skin[(int)(rnd() * 4)];
      rod(hip, shoulder, .166f * scale, .208f * scale, coat, 6);
      rod(add(shoulder, mul(up, .054f)), head, .088f * scale, .111f * scale, face, 6);
      rod(head, add(head, mul(up, .13f)), .113f * scale, .087f * scale, rnd() < .73f ? 0x3b251d : 0xd1aa72,
          6);
      if (rnd() < .54f)
        rod(add(hip, add(mul(up, .151f), mul(f, -.2f))), add(shoulder, mul(f, -.17f)), .143f * scale,
            .128f * scale, denim, 5);
      int pose = (int)(rnd() * 4);
      float step = .36f * (rnd() - .5f);
      for (int side = -1; side <= 1; side += 2) {
        P offset = add(mul(right, .162f * side), mul(f, step * side));
        P foot = parkPoint(s + dot(offset, along(crownAxis(s), 1)) / 1.86f,
                           d + dot(offset, lateral(crownAxis(s), 1)));
        P ankle = add(foot, mul(up, .068f)), socket = add(hip, mul(right, side * .089f));
        P knee = add(mul(add(socket, ankle), .5f), mul(f, .08f + step * side * .31f));
        rod(socket, knee, .095f * scale, .076f * scale, denim, 5);
        rod(knee, ankle, .078f * scale, .044f * scale, denim, 5);
        rod(ankle, add(ankle, mul(f, .174f)), .078f * scale, .061f * scale, boots, 4);
        bool high = pose == 1 || (pose == 2 && side == 1), photo = pose == 0;
        P joint = add(shoulder, mul(right, .16f * side));
        P elbow =
            add(joint, add(mul(right, side * (high ? .22f : .09f)), add(mul(up, high    ? .168f
                                                                                : photo ? -.161f
                                                                                        : -.288f),
                                                                        mul(f, photo ? .252f : .061f))));
        P hand =
            add(elbow, add(mul(up, high    ? .262f
                                   : photo ? .269f
                                           : -.211f),
                           add(mul(right, side * (photo ? -.215f : .026f)), mul(f, photo ? .044f : .141f))));
        rod(joint, elbow, .074f * scale, .056f * scale, coat, 5);
        rod(elbow, hand, .06f * scale, .047f * scale, face, 4);
        if (photo && side == 1)
          rod(hand, add(hand, mul(right, -.141f)), .058f * scale, .062f * scale, 0x212124, 4);
      }
      parkShade(s, d, 1.75f * scale, .91f);
    }
  }
}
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
      trees[count++] = (Broadleaf){base, height, width, seed};
      intercept(base, width * 1.16f, height);
      parkShade(s, d, height, width * 1.6f);
    }
  }
  for (int k = 0; k < 2; k++) {
    material(k == 0 ? PLAIN : PINE);
    for (int i = 0; i < count; i++)
      hardwood(trees[i], k == 0);
  }
  walkers();
  walkways->version++;
}
