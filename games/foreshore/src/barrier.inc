// The W section shadows its own lower lip. Build each new splice on top
// of the adjoining beams, including the lap seam, nuts and spacers.
enum { WAVE, POST, CAP_SCREW, LAP, TIMBER_SPACER, REFLECTOR, FOOTING };
static float guardBase[COUNT * SECTION + 3];
static void guardGeometry(t3_geometry *geo) {
  facets(geo, "alloy", "webNormal");
  // Record height above the sloping verge, independent of the local
  // bank angle. Salt and scuff lines stay attached to each rib.
  for (int i = 0; i < n; i++) {
    float station = -xyz[i].z;
    float sample = station - FIRST + 1;
    int k = (int)sample;
    float h = guardBase[k] + (guardBase[k + 1] - guardBase[k]) * (sample - k);
    uv[i] = (t3_vec2){station, xyz[i].y - h};
  }
  named(geo, "section", uv, n, 2);
}
static P rail(float s, float x, float h) {
  float station = s - FIRST + 1;
  int i = (int)station;
  float base = guardBase[i] + (guardBase[i + 1] - guardBase[i]) * (station - i);
  return PT(road(s) + 4.256f + x, base + h, -s);
}
static void washer(float s, float x, float h, float size, bool central) {
  coating = CAP_SCREW;
  P b = rail(s, x, h);
  float radius = size * (central ? 1.19f : 1);
  P axis = unit(PT(-1, .021f, -tanf(heading(s))));
  P a = add(b, mul(axis, .0023f));
  P c = add(b, mul(axis, .0058f));
  P d = add(b, mul(axis, .017f));
  rod(b, a, radius * 1.22f, radius * 1.17f, 0x282328, 8);
  rod(a, c, radius, radius * .93f, rand2((int)(s * 19), 7) > .477f ? 0x846e5a : 0x8b8f8e, 9);
  rod(c, d, radius * .621f, radius * .574f, 0xc6c6bc, 6);
}
static void railPost(float s) {
  // A rolled web and its pair of flanges are visible between the
  // centre spacer and the ground. The cap hides the open top.
  coating = POST;
  Tint zinc = t3_color_hex(0xa4a09c);
  for (int side = -1; side <= 1; side += 2) {
    float k = s + .067f * side;
    panel(rail(k, .115f, -.191f), rail(k, .223f, -.191f), rail(k, .223f, .722f), rail(k, .115f, .722f), zinc);
    panel(rail(k, .115f, -.191f), rail(k + side * .009f, .115f, -.191f), rail(k + side * .009f, .115f, .722f),
          rail(k, .115f, .722f), zinc);
  }
  panel(rail(s - .067f, .138f, -.19f), rail(s + .067f, .138f, -.19f), rail(s + .067f, .138f, .722f),
        rail(s - .067f, .138f, .722f), zinc);
  panel(rail(s - .075f, .113f, .722f), rail(s + .075f, .113f, .722f), rail(s + .075f, .224f, .722f),
        rail(s - .075f, .224f, .722f), zinc);
  coating = TIMBER_SPACER;
  rod(rail(s, .086f, .552f), rail(s, .151f, .552f), .102f, .104f, 0x926745, 4);
  coating = CAP_SCREW;
  rod(rail(s, .022f, .552f), rail(s, .092f, .552f), .031f, .031f, 0x464348, 6);
  washer(s, .002f, .551f, .027f, true);
  coating = POST;
  rod(rail(s, .138f, .535f), rail(s, .291f, .535f), .016f, .015f, 0x3d3338, 6);
  rod(rail(s, .256f, .535f), rail(s, .289f, .535f), .029f, .026f, 0x928e88, 6);
}
static void roadGlass(int step) {
  float s = step;
  float twist = .032f * rand2(step, 17);
  P a = rail(s, .079f, .821f), b = rail(s, .079f + twist, .832f);
  coating = CAP_SCREW;
  rod(rail(s, .141f, .681f), a, .021f, .016f, 0x393441, 6);
  rod(b, add(b, PT(0, 0, .03f)), .066f, .067f, 0x2a2231, 9);
  rod(add(b, PT(0, 0, .03f)), add(b, PT(0, 0, .038f)), .059f, .06f, 0xbeb6aa, 10);
  a = add(b, PT(0, 0, .038f));
  coating = REFLECTOR;
  rod(a, add(a, PT(0, 0, .009f)), .051f, .046f, 0xff4519, 10);
  rod(add(a, PT(-.011f, .018f, .01f)), add(a, PT(-.011f, .018f, .012f)), .022f, .018f, 0xffcd76, 8);
}
static void crashBeam(int step) {
  static const float fold[][2] = {{.037f, .404f},  {-.033f, .418f}, {-.056f, .446f}, {-.056f, .474f},
                                  {.012f, .539f},  {.014f, .563f},  {-.054f, .624f}, {-.054f, .669f},
                                  {-.028f, .697f}, {.039f, .706f},  {.045f, .689f}};
  float s = step;
  coating = WAVE;
  bool post = step % 4 == 0;
  for (int k = 1; k < 11; k++) {
    float x0 = fold[k - 1][0], y0 = fold[k - 1][1];
    float x1 = fold[k][0], y1 = fold[k][1];
    Tint alloy = t3_color_hex(0xa3a5a7);
    coating = WAVE;
    panel(rail(s, x0, y0), rail(s, x1, y1), rail(s + 1, x1, y1), rail(s + 1, x0, y0), alloy);
    if (post) {
      float shift = -.0048f;
      coating = LAP;
      panel(rail(s - .181f, x0 + shift, y0), rail(s - .181f, x1 + shift, y1), rail(s + .135f, x1 + shift, y1),
            rail(s + .135f, x0 + shift, y0), alloy);
      panel(rail(s - .181f, x0, y0), rail(s - .181f, x1, y1), rail(s - .181f, x1 + shift, y1),
            rail(s - .181f, x0 + shift, y0), t3_color_hex(0x47383c));
    }
  }
  if (post) {
    railPost(s);
    for (int k = -1; k <= 1; k += 2) {
      washer(s + k * .103f - .023f, -.0588f, .647f, .0167f, false);
      washer(s + k * .103f - .023f, -.0608f, .46f, .0167f, false);
    }
    if (step % 16 == 0 || (curve(s) < -.008f && step % 8 == 0))
      roadGlass(step);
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
  if (station >= NEAR_BANK && station < FAR_BANK)
    return false;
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
  if (!fenced(step) && step % 9 == 0)
    // Leave the timing head at the Narrows clear of the road post.
    marker(step == 522 ? 524 : step);
  if (step % 16 == 0) {
    float s = step;
    rod(at(s, -4.58f, -.12f), at(s, -4.58f, .88f), .052f, .045f, 0xbb9675, 6);
    rod(at(s, -4.58f, .648f), at(s, -4.58f, .82f), .055f, .054f, 0x1b1d2b, 6);
    rod(at(s, -4.58f, .69f), at(s, -4.58f, .759f), .055f, .056f, 0xffdb8f, 7);
  }
}

// The gantry is a physical part of the selected finish. Shapes on
// the cloth share its bank angle, so the finish is legible from all
// cameras and still leaves the surface of the road clear.
static void pennant(float line, float x, float y, float w, float h, float skew, float depth, unsigned paint) {
  float inset = skew * (y - 4.78f);
  P a = at(line - depth, x + inset, y);
  P b = at(line - depth, x + w + inset, y);
  P c = at(line - depth, x + w + inset + skew * h, y + h);
  P d = at(line - depth, x + inset + skew * h, y + h);
  panel(a, b, c, d, t3_color_hex(paint));
}
static void finishLine(float line) {
  const unsigned ink = 0x121523, ivory = 0xfff1d4, flame = 0xff5316;
  for (int col = -9; col < 9; col++)
    for (int row = 0; row < 2; row++) {
      float x = col * .45f, s = line + .45f * row;
      panel(at(s, x, .011f), at(s, x + .45f, .011f), at(s + .45f, x + .45f, .011f), at(s + .45f, x, .011f),
            t3_color_hex((row + col) % 2 ? ink : ivory));
    }
  for (int sign = -1; sign <= 1; sign += 2) {
    float x = 4.22f * sign;
    for (int k = 0; k < 2; k++) {
      float z = line + .32f * k;
      rod(at(z, x, -.2f), at(z, x, 5.62f), .063f, .06f, 0xa39c9d, 7);
      rod(at(z, x, -.13f), at(z, x, .61f), .153f, .151f, ink, 8);
      rod(at(z, x, .55f), at(z, x, .592f), .155f, .154f, flame, 8);
    }
    for (int j = 0; j < 11; j++)
      rod(at(line + .32f * (j % 2), x, .59f + j * .45f), at(line + .32f * ((j + 1) % 2), x, 1.04f + j * .45f),
          .025f, .025f, 0x846f6f, 5);
    for (int k = 0; k < 5; k++)
      rod(at(line, x, 4.13f + .32f * k), at(line, sign * 3.94f, 4.13f + .32f * k), .028f, .028f, ink, 5);
  }
  rod(at(line, -4.22f, 5.53f), at(line, 4.22f, 5.53f), .055f, .055f, 0xb1a79d, 8);
  pennant(line, -4.13f, 4.08f, 8.26f, 1.38f, 0, 0, ink);
  for (int sign = -1; sign <= 1; sign += 2) {
    pennant(line, -4.13f, 4.75f + sign * .66f, 8.26f, .041f, 0, .012f, flame);
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 3; c++)
        if ((r + c) % 2)
          pennant(line, sign * 3.212f + (c - 1.5f) * .274f, 4.23f + r * .274f, .274f, .274f, .19f, .029f,
                  ivory);
    pennant(line, sign * 2.37f - .106f, 4.23f, .18f, 1.096f, .19f, .029f, flame);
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
    pennant(line, .1f * f[0], 4.78f + .1f * f[1], .1f * f[2], .1f * f[3], .19f, .04f, ivory);
  }
  pennant(line, -.536f, 4.38f, .178f, .8f, .19f - .573f, .04f, ivory);
}
