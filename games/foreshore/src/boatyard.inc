// A long, lower headland cups the village round the far side of the inlet.
// The flat apron below it takes the fish sheds and the haul-out crane.
static float coveRidge(float x, float s) {
  float coast = 1277 + 8.63f * terrain(x * .013f, 12.7f);
  float head = ease((s - coast) / 86);
  float island = ease((184 - x + 19 * terrain(.031f * s, 75.2f)) / 77);
  float rear = ease((1594 - s) / 152);
  float apron = ease((s - 1265) / 14) * ease((162 - x) / 12);
  float spur = ease((31 - x) / 63) * ease((s - 1185) / 65);
  float fold = 29 + 15 * terrain(x * .016f, s * .011f) - 11 * terrain(x * .023f, s * .017f);
  float shale = 3.24f * terrain(x * .073f, s * .081f) + 1.78f * terrain(x * .187f, s * .192f);
  return fmaxf(-.3f, head * island * rear * fold * (1 - .291f * ease((x - 51) / 87)) + 18 * spur +
                         1.69f * apron + shale * fminf(1, head * island * 3 + spur)) -
         .29f;
}
static P coveAt(int i, int j) {
  float x = -128 + 3.68f * i + rand2(i + 28, j) * 1.272f;
  float s = 1180 + 4.435f * j + rand2(i, j + 932) * 1.08f;
  return quay(x, coveRidge(x, s), s);
}
// Chipped granite piled around the breakwater and the light itself.
static void riprap(float x, float s, float r, float base) {
  P origin = quay(x, base, s);
  float yaw = 5.17f * rnd();
  P cap = add(origin, PT((rnd() - .5f) * r, r * (.54f + .82f * rnd()), (rnd() - .5f) * r));
  float skew = .628f + .781f * rnd();
  Tint hue = lit(t3_color_hex(rnd() > .38f ? 0x78675c : 0x48434b), .532f + .71f * rnd());
  P rim[6], foot[6];
  coating = BREAKWATER;
  for (int j = 0; j < 6; j++) {
    float angle = yaw + j * 1.04719755f + .304f * rnd();
    float d = r * (.79f + .41f * rnd());
    P toward = PT(d * cosf(angle), 0, d * sinf(angle) * skew);
    foot[j] = add(origin, add(toward, PT(0, -.65f * r, 0)));
    rim[j] = add(add(mul(origin, .44f), mul(cap, .56f)),
                 add(mul(toward, .471f + .372f * rnd()), PT(0, r * (rnd() - .5f) * .316f, 0)));
  }
  for (int j = 0; j < 6; j++) {
    int k = (j + 1) % 6;
    tri(rim[j], rim[k], cap, lit(hue, .973f + .15f * rnd()));
    panel(foot[j], foot[k], rim[k], rim[j], hue);
  }
}
static void cove(void) {
  coating = BREAKWATER;
  P row[91], next[91];
  for (int i = 0; i <= 90; i++)
    row[i] = coveAt(i, 0);
  for (int j = 1; j <= 85; j++) {
    for (int i = 0; i <= 90; i++)
      next[i] = coveAt(i, j);
    for (int i = 0; i < 90; i++) {
      if (fmaxf(fmaxf(row[i].y, row[i + 1].y), fmaxf(next[i].y, next[i + 1].y)) <= -138)
        continue;
      float turf = terrain(row[i].x * .081f, row[i].z * .073f);
      float rock = fabsf(row[i].y - next[i].y) + fabsf(row[i].y - row[i + 1].y);
      unsigned hue = rock > 5 || row[i].y < -136 ? 0x665454 : turf < -.093f ? 0x4d5630 : 0x536840;
      Tint terrainColour = lit(t3_color_hex(hue), .931f + .241f * turf);
      panel(row[i], row[i + 1], next[i + 1], next[i], terrainColour);
    }
    memcpy(row, next, sizeof row);
  }
  // Windbreaks follow the protected slopes and thin out on the tip.
  material(GROVE);
  for (int i = 0; i < 2270; i++) {
    float x = -94 + 247 * rnd(), s = 1288 + 181 * rnd();
    float h = coveRidge(x, s);
    float shelter = terrain(x * .048f, s * .061f);
    if (h < 4.22f || shelter < -.439f)
      continue;
    float crown = terrain(x * .128f + 1.5f, s * .104f);
    float size = 3.179f + 9.956f * rnd() + shelter * 3.542f + crown * 1.63f;
    ridgeFir(quay(x, h, s), size * .87f, false);
    for (int k = 0; k < 2; k++) {
      float dx = x + 5.17f * (rnd() - .5f), dz = s + 6.34f * (rnd() - .5f);
      float patch = 1.773f + 3.662f * rnd();
      ridgeFir(quay(dx, coveRidge(dx, dz), dz), patch * .81f, false);
    }
  }
  material(MARINE);
  for (int i = 0; i < 84; i++) {
    float x = 14 + 155 * rnd();
    riprap(x, 1264 + (.5f - rnd()) * 1.931f, .391f + 1.426f * rnd(), .093f);
  }
}
static void sash(float x, float h, float s, float w, float height, bool litRoom) {
  coating = TIMBER;
  block(x, h - 138, -s, w + .111f, height + .111f, .097f, 0xb5a48a);
  coating = litRoom ? WINDOW_LIGHT : PANE;
  block(x, h - 138, -s + .123f, w, height, .067f, litRoom ? 0xe89947 : 0x253344);
  coating = TIMBER;
  block(x, h - 138, -s + .216f, .047f, height, .028f, 0x6c4a3a);
  block(x, h - 138, -s + .217f, w, .048f, .031f, 0x654737);
  block(x, h - 138 - height - .13f, -s + .153f, w + .195f, .084f, .211f, 0x4c3632);
}
static void boathouse(float x, float z, float w, float h, unsigned wall) {
  unsigned roof = (unsigned[]){0x553942, 0x493c39, 0x334451, 0x8e4427}[(int)(rnd() * 4)];
  float depth = 4.18f + 2.91f * rnd();
  float peak = 1.37f + .334f * w + 1.61f * rnd();
  float top = 1.4f + h;
  float front = z - depth;
  unsigned trim = rnd() > .53f ? 0x311e27 : 0xe0dfc8;
  coating = TIMBER;
  block(x, -136.66f + h * .5f, -z, w, h * .5f, depth, wall);
  P a = quay(x - w - .32f, top, front - .42f), b = quay(x + w + .32f, top, front - .42f);
  P c = quay(x, top + peak, front - .42f), d = PT(0, 0, -2 * depth - .81f);
  tri(a, b, c, t3_color_hex(wall));
  coating = SLATE;
  panel(a, c, add(c, d), add(a, d), t3_color_hex(roof));
  panel(b, c, add(c, d), add(b, d), t3_color_hex(roof));
  coating = IRON;
  rod(a, c, .126f, .133f, trim, 6);
  rod(b, c, .126f, .133f, trim, 6);
  rod(c, add(c, d), .18f, .161f, roof, 7);
  for (int side = -1; side <= 1; side += 2)
    block(x + side * (w - .07f), -136.73f + h * .5f, -front + .053f, .141f, h * .5f, .112f, trim);
  coating = TIMBER;
  block(x, -135.17f, -front + .081f, w * .374f, 1.55f, .128f, 0x212427);
  block(x, -135.11f, -front + .221f, .117f, 1.51f, .042f, trim);
  block(x, -133.47f, -front + .187f, w * .462f, .136f, .227f, trim);
  float awning = rnd();
  if (awning > .551f) {
    P canopy = quay(x - .49f * w, 4.723f, front - .11f);
    P edge = add(canopy, PT(w * .98f, 0, 0)), slab = PT(0, -.48f, 1.242f);
    panel(canopy, edge, add(edge, slab), add(canopy, slab), t3_color_hex(roof));
  }
  if (rnd() > .242f) {
    coating = WHITEWASH;
    float chimneyX = x - w * .547f;
    block(chimneyX, top + peak * .604f - 138, -z, .385f, peak * .484f, .419f, 0x6b5348);
    block(chimneyX, top + peak * 1.091f - 138, -z, .468f, .197f, .486f, 0x292128);
  }
  for (int k = -1; k <= 1; k += 2) {
    sash(x + k * w * .677f, 3.04f, front - .09f, .521f, .765f, rnd() > .64f);
    for (float y = 6.13f; y < top - .42f; y += 2.87f)
      sash(x + k * w * .47f, y, front - .09f, .731f, .821f, rnd() > .724f);
  }
  if (peak > 2.42f)
    sash(x, top + peak * .373f, front - .484f, .561f, .561f, rnd() > .762f);
}
static void boatyard(void) {
  cove();
  const float stalls[][4] = {
      {14, 1274, 6.2f, 6.04f},   {25, 1275, 4.4f, 8.71f},   {39, 1276, 7.61f, 5.34f},
      {53, 1275, 4.29f, 11.1f},  {62, 1276, 4.57f, 9.61f},  {71, 1273, 4.1f, 7.48f},
      {86, 1275, 7.13f, 4.87f},  {101, 1274, 5.71f, 9.36f}, {112, 1275, 4.3f, 8.079f},
      {124, 1276, 4.41f, 7.12f}, {138, 1279, 6.04f, 10.3f}, {151, 1277, 5.33f, 5.46f},
  };
  static const unsigned paint[] = {0x882d1d, 0xebe0b1, 0x445662, 0xab7045, 0x712322, 0x597753,
                                   0xb1ab83, 0xeac392, 0x892714, 0x547671, 0xc5b99d, 0x774735};
  for (unsigned i = 0; i < sizeof stalls / sizeof *stalls; i++)
    boathouse(stalls[i][0], stalls[i][1], stalls[i][2], stalls[i][3], paint[i]);
  coating = IRON;
  P foot = quay(119, 1.33f, 1267), mast = add(foot, PT(0, 13.74f, 0));
  rod(foot, mast, .32f, .212f, 0x603b24, 8);
  rod(foot, add(foot, PT(0, 5, 0)), .947f, .864f, 0x873727, 12);
  P tow = add(mast, PT(-9.212f, 3.92f, 8.931f));
  rod(add(foot, PT(0, 4, 0)), tow, .284f, .18f, 0x81583b, 8);
  rod(mast, tow, .081f, .053f, 0x1f2530, 6);
  rod(tow, add(tow, PT(0, -10, 0)), .047f, .041f, 0x201b20, 5);
  block(tow.x, tow.y - 10, tow.z, .336f, .47f, .33f, 0x9d5232);
}
