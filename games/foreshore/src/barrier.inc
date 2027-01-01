// Roadside steel beams follow a W section. The timber blocks hold the
// rail away from the galvanized posts. A separate red lens faces the
// rider at the outside of a bend.
static P rail(float s, float x, float h) { return at(s, 4.256f + x, h); }
static void crashBeam(int step) {
  static const struct {
    float x, h;
    unsigned paint;
  } fold[] = {{.037, .404, 0x514149},  {-.033, .418, 0x685658}, {-.056, .446, 0x9b7362},
              {-.056, .474, 0x746064}, {.012, .539, 0x594a51},  {.014, .563, 0x8c7371},
              {-.054, .624, 0x635460}, {-.054, .669, 0xb28d78}, {-.028, .697, 0xdeb08a},
              {.039, .706, 0xffd18e},  {.045, .689, 0x946b62}};
  float s = step;
  float patina = .762f + .216f * terrain(s * .109f, .289f) + .124f * terrain(s * .41f, .57f);
  if ((step % 4) == 0) {
    rod(rail(s, .161f, -.181f), rail(s, .161f, .714f), .076f, .076f, 0x877570, 4);
    rod(rail(s, .02f, .552f), rail(s, .125f, .552f), .097f, .097f, 0x885637, 4);
    rod(rail(s, -.015f, .552f), rail(s, .028f, .552f), .02f, .02f, 0xb8a99e, 7);
    rod(rail(s, -.021f, .552f), rail(s, -.013f, .552f), .012f, .012f, 0x51444d, 6);
    if (step % 16 == 0 || (curve(s) < -.008f && step % 8 == 0)) {
      P a = rail(s, .041f, .723f), b = rail(s, .041f, .839f);
      rod(rail(s, .075f, .681f), b, .019f, .016f, 0x292032, 5);
      rod(a, add(a, PT(0, 0, .028f)), .064f, .063f, 0x2a2231, 8);
      a = add(a, PT(0, 0, .031f));
      rod(a, add(a, PT(0, 0, .009f)), .051f, .046f, 0xff4519, 8);
      rod(add(a, PT(-.011f, .018f, .01f)), add(a, PT(-.011f, .018f, .012f)), .023f, .018f, 0xffca72, 8);
    }
  }
  for (int k = 1; k < (int)(sizeof fold / sizeof *fold); k++) {
    Tint t = lit(t3_color_hex(fold[k].paint), k == 9 ? 1.193f : patina);
    panel(rail(s, fold[k - 1].x, fold[k - 1].h), rail(s, fold[k].x, fold[k].h),
          rail(s + 1, fold[k].x, fold[k].h), rail(s + 1, fold[k - 1].x, fold[k - 1].h), t);
  }
}
static void marker(int step) {
  // Reflector posts delineate expensive open sections at the shoreline.
  P a = rail(step, .33f, 0), b = rail(step, .33f, .892f);
  a.y = height(step, 4.586f) - .125f;
  rod(a, b, .047f, .044f, 0xcda97c, 6);
  rod(rail(step, .33f, .668f), rail(step, .33f, .82f), .05f, .05f, 0x242132, 6);
  rod(rail(step, .33f, .739f), rail(step, .33f, .758f), .051f, .051f, 0xff521b, 7);
}
static bool fenced(int step) {
  // Open the barrier at turnouts where the pull-off has solid ground.
  return (step < 208 || step >= 256) && (step < 512 || step >= 576) && step < 924;
}
static bool hasStud(int station) {
  return station % 12 == 0 && doubleLine(station) && terrain(station * .71f, .287f) > -.731f;
}
static void amberStud(float s) {
  // Chipped amber lenses sit low between the two stripes.
  P p[4], q[4];
  for (int j = 0; j < 4; j++) {
    int l = j == 0 || j == 3 ? -1 : 1, t = j < 2 ? -1 : 1;
    p[j] = at(s + t * .053f, l * .053f, .002f);
    q[j] = at(s + t * .026f, l * .039f, .016f);
  }
  for (int k = 0; k < 4; k++) {
    int j = (k + 1) % 4;
    panel(p[k], p[j], q[j], q[k], t3_color_hex(k % 2 ? 0x392d28 : 0x9f4f18));
  }
  panel(q[0], q[1], q[2], q[3], t3_color_hex(0x674831));
  float sun = .64f + .514f * terrain(.45f, s * .571f);
  panel(at(s - .049f, -.036f, .006f), at(s - .049f, .036f, .006f), at(s - .031f, .033f, .0155f),
        at(s - .031f, -.033f, .0155f), lit(t3_color_hex(0xffb726), sun));
}
static void verge(int step) {
  if (hasStud(step))
    amberStud(step);
  if (fenced(step))
    crashBeam(step);
  else if (step % 9 == 0)
    marker(step);
  if (step % 16 == 0) {
    float s = step;
    rod(at(s, -4.58f, -.12f), at(s, -4.58f, .88f), .052f, .045f, 0xbb9675, 6);
    rod(at(s, -4.58f, .648f), at(s, -4.58f, .82f), .055f, .054f, 0x1b1d2b, 6);
    rod(at(s, -4.58f, .69f), at(s, -4.58f, .759f), .055f, .056f, 0xffdb8f, 7);
  }
}

// The gantry is a physical part of the last downhill bend. Shapes on
// the cloth share its bank angle, so the finish is legible from all
// cameras and still leaves the surface of the road clear.
static void pennant(float x, float y, float w, float h, float skew, float depth, unsigned paint) {
  float inset = skew * (y - 4.78f);
  P a = at(FINISH - depth, x + inset, y);
  P b = at(FINISH - depth, x + w + inset, y);
  P c = at(FINISH - depth, x + w + inset + skew * h, y + h);
  P d = at(FINISH - depth, x + inset + skew * h, y + h);
  panel(a, b, c, d, t3_color_hex(paint));
}
static void finishLine(void) {
  const unsigned ink = 0x121523, ivory = 0xfff1d4, flame = 0xff5316;
  for (int col = -9; col < 9; col++)
    for (int row = 0; row < 2; row++) {
      float x = col * .45f, s = FINISH + .45f * row;
      panel(at(s, x, .011f), at(s, x + .45f, .011f), at(s + .45f, x + .45f, .011f), at(s + .45f, x, .011f),
            t3_color_hex((row + col) % 2 ? ink : ivory));
    }
  for (int sign = -1; sign <= 1; sign += 2) {
    float x = 4.22f * sign;
    for (int k = 0; k < 2; k++) {
      float z = FINISH + .32f * k;
      rod(at(z, x, -.2f), at(z, x, 5.62f), .063f, .06f, 0xa39c9d, 7);
      rod(at(z, x, -.13f), at(z, x, .61f), .153f, .151f, ink, 8);
      rod(at(z, x, .55f), at(z, x, .592f), .155f, .154f, flame, 8);
    }
    for (int j = 0; j < 11; j++)
      rod(at(FINISH + .32f * (j % 2), x, .59f + j * .45f),
          at(FINISH + .32f * ((j + 1) % 2), x, 1.04f + j * .45f), .025f, .025f, 0x846f6f, 5);
    for (int k = 0; k < 5; k++)
      rod(at(FINISH, x, 4.13f + .32f * k), at(FINISH, sign * 3.94f, 4.13f + .32f * k), .028f, .028f, ink, 5);
  }
  rod(at(FINISH, -4.22f, 5.53f), at(FINISH, 4.22f, 5.53f), .055f, .055f, 0xb1a79d, 8);
  pennant(-4.13f, 4.08f, 8.26f, 1.38f, 0, 0, ink);
  for (int sign = -1; sign <= 1; sign += 2) {
    pennant(-4.13f, 4.75f + sign * .66f, 8.26f, .041f, 0, .012f, flame);
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 3; c++)
        if ((r + c) % 2)
          pennant(sign * 3.212f + (c - 1.5f) * .274f, 4.23f + r * .274f, .274f, .274f, .19f, .029f, ivory);
    pennant(sign * 2.37f - .106f, 4.23f, .18f, 1.096f, .19f, .029f, flame);
  }
  // Each ink stroke is expressed in tenths of a metre. All except
  // the diagonal stroke in the N use the same forward slant.
  static const float finish[][4] = {
      {-17.3f, -4, 1.68f, 8},      {-16, 2.39f, 4.12f, 1.61f},    {-16, -.67f, 3.45f, 1.46f},
      {-10.7f, -4, 1.68f, 8},      {-7.56f, -4, 1.65f, 8},        {-2.97f, -4, 1.65f, 8},
      {.18f, -4, 1.68f, 8},        {3.39f, 2.46f, 5.71f, 1.54f},  {3.39f, -.65f, 1.61f, 3.42f},
      {3.39f, -.77f, 5.7f, 1.57f}, {7.48f, -2.95f, 1.61f, 3.48f}, {3.39f, -4, 5.7f, 1.54f},
      {10.57f, -4, 1.7f, 8},       {15.32f, -4, 1.7f, 8},         {12.24f, -.68f, 3.32f, 1.56f},
  };
  for (unsigned i = 0; i < sizeof finish / sizeof *finish; i++) {
    const float *f = finish[i];
    pennant(.1f * f[0], 4.78f + .1f * f[1], .1f * f[2], .1f * f[3], .19f, .04f, ivory);
  }
  pennant(-.536f, 4.38f, .178f, .8f, .19f - .573f, .04f, ivory);
}
