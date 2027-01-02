// Compact saloons have a recessed boot, the two estates have an upright
// rear window. The return folds around the chassis at each rear corner.
static P aft(int side, float x, float y, float out) {
  float bend = fmaxf(0, x - .54f);
  return PT(side * x, y, -2.106f - out + .03f * x * x + 1.746f * bend * bend);
}
static void rearPanel(const Car *car, int side) {
  // Black undertray, crease below the reversing lights, shadowed number
  // plate recess, and a folded upper lip beneath the rear glass.
  static const float profile[][2] = {
      {.156f, .032f}, {.169f, .073f}, {.243f, .092f}, {.259f, .097f}, {.293f, .089f}, {.313f, .083f},
      {.331f, .102f}, {.386f, .109f}, {.417f, .098f}, {.428f, .068f}, {.434f, .032f}, {.443f, .028f},
      {.581f, .027f}, {.601f, .041f}, {.607f, .069f}, {.625f, .074f}, {.649f, .048f}, {.781f, .035f},
      {.813f, .066f}, {.848f, .055f}, {.866f, -.019f}};
  float lift = .02f * car->style;
  for (int i = 0; i < 22; ++i) {
    float x = i * .039f, w = x + .039f;
    float p[2] = {x, w};
    P last[2];
    for (int j = 0; j < (int)(sizeof profile / sizeof profile[0]); j++) {
      P next[2];
      for (int d = 0; d < 2; d++) {
        float shoulder = ease((p[d] - .227f) / .11f);
        float y = profile[j][0] + (j >= 16 ? lift : 0);
        float whorl = ease((p[d] - .455f) / .38f);
        float width = p[d] - (j > 10 ? .08f * (j > 16 ? 1 : .762f) * whorl : 0);
        float recess = j >= 10 && j <= 13 ? .036f * shoulder : 0;
        next[d] = aft(side, width, y + (j >= 15 ? .019f : -.024f) * whorl, profile[j][1] + recess);
      }
      if (j) {
        bool tray = j <= 4, gap = j == 10 || j == 14, strip = j == 8;
        coating = gap || tray ? TYRE : strip ? CHROME : METALLIC;
        unsigned paint = tray    ? (j == 3 ? 0x39333a : 0x14151a)
                         : gap   ? 0x0c0b0f
                         : strip ? 0x76736f
                                 : car->paint;
        panel(last[0], last[1], next[1], next[0], lit(t3_color_hex(paint), j == 11 || j == 12 ? .51f : 1));
      }
      memcpy(last, next, sizeof last);
    }
  }
  coating = TYRE;
  for (int fin = 0; fin < 3; fin++) {
    float x = (.083f + .134f * fin) * side;
    block(x, .191f, -2.164f, .008f, .056f, .048f, 0x141417);
  }
  if (side < 0 || car->style == 0 || car->style == 2) {
    // The bore sits behind a rolled stainless lip.
    P port = PT(side * .556f, .212f, -2.227f);
    coating = CHROME;
    rod(add(port, PT(0, 0, .102f)), port, .059f, .055f, 0xa7a29a, 16);
    coating = TYRE;
    rod(port, add(port, PT(0, 0, -.002f)), .048f, .047f, 0x07070a, 16);
  }
  P left = aft(side, .564f, .332f, .111f), right = aft(side, .746f, .306f, .119f);
  coating = TYRE;
  rod(left, right, .021f, .017f, 0x141117, 6);
  coating = LAMP;
  rod(add(left, PT(0, 0, -.013f)), add(right, PT(0, 0, -.013f)), .014f, .009f, 0x4c0906, 6);
  coating = TYRE;
  P a = aft(side, .453f, .428f, .079f), b = aft(side, .478f, .58f, .076f),
    c = aft(side, .529f, .837f + lift, .062f);
  rod(a, b, .004f, .0045f, 0x181318, 5);
  rod(b, c, .0045f, .004f, 0x181318, 5);
  rod(c, PT(side * .573f, .892f + lift, -1.792f), .004f, .003f, 0x181318, 5);
  coating = CHROME;
  P mid = aft(side, 0, .675f + lift, .066f), tip = aft(side, .048f, .722f + lift, .066f);
  rod(mid, tip, .012f, .01f, 0xf5d0aa, 7);
  rod(tip, aft(side, .079f, .718f + lift, .066f), .01f, .002f, 0xdbb384, 6);
  coating = TYRE;
  block(.137f * side, .598f, -2.156f, .029f, .006f, .009f, 0x161416);
  coating = LAMP;
  block(.137f * side, .593f, -2.16f, .017f, .002f, .006f, 0x827358);
}

static P jewel(const Car *car, int sign, float x, float y, float depth) {
  float t = ease((x - .323f) / .458f);
  float slope = car->style == 1 ? .014f : car->style == 2 ? -.038f : .051f;
  float center = .69f + .021f * car->style + slope * t;
  float h = (.059f + .021f * t) * (car->style == 1 ? 1.371f : .931f);
  return aft(sign, x, center + y * h, .076f + depth - .008f * y * y);
}
static void tailLens(const Car *car, int side, bool glass) {
  // Wraparound smoked shell over separately lit C strips, indicators
  // and reversing reflectors. Each model has a different diode count.
  int bulbs = car->style == 1 ? 7 : car->style == 2 ? 10 : 13;
  for (int k = 0; k < bulbs; k++) {
    float u = .339f + .46f * k / bulbs, v = .339f + .46f * (k + 1) / bulbs;
    float x = u + .0023f, w = v - .0023f;
    coating = glass ? GLASS : TYRE;
    float depth = glass ? .046f : .006f;
    panel(jewel(car, side, u, -1, depth), jewel(car, side, u, 1, depth), jewel(car, side, v, 1, depth),
          jewel(car, side, v, -1, depth), t3_color_hex(glass ? 0x641218 : 0x220914));
    if (glass)
      continue;
    for (int edge = -1; edge <= 1; edge += 2) {
      P a = jewel(car, side, u, edge, .005f), b = jewel(car, side, v, edge, .005f);
      panel(a, b, add(b, PT(0, 0, .066f)), add(a, PT(0, 0, .066f)), t3_color_hex(0x210d15));
      coating = LAMP;
      bool corner = k == bulbs - 2;
      float y = corner ? 0 : edge < 0 ? .48f : .59f;
      unsigned colour = k == bulbs - 1 ? 0x65300b : edge > 0 ? 0xab100a : 0x790606;
      panel(jewel(car, side, x, y * edge, .022f), jewel(car, side, w, y * edge, .022f),
            jewel(car, side, w, .842f * edge, .021f), jewel(car, side, x, .842f * edge, .021f),
            t3_color_hex(colour));
      coating = TYRE;
    }
    if (k < bulbs - 2) {
      coating = k < 3 ? CHROME : METALLIC;
      panel(jewel(car, side, x, -.29f, .016f), jewel(car, side, x, .19f, .016f),
            jewel(car, side, w, .19f, .017f), jewel(car, side, w, -.29f, .017f),
            t3_color_hex(k < 3 ? 0xacaab0 : 0x5c1410));
    }
  }
}

static void rearLight(const Car *car, int side) {
  // Heater filaments run along the glass and a dark gasket tucks under
  // the painted roof edge. Follow the exact tessellation of the cabin.
  const float step = (car->nose + .74f + 1.84f) / 48.f;
  int start = 1, end = 1;
  while (-1.84f + start * step < car->cabin - .74f)
    ++start;
  while (-1.84f + end * step < car->cabin - .04f)
    ++end;
  coating = TYRE;
  for (int i = start - 1; i < end; i++) {
    bool edge = i == start - 1 || i == end - 1;
    float z = -1.84f + i * step;
    P offset = PT(0, .001f, -.001f);
    for (int j = 0; j < 9; j++) {
      float x = .1f * j;
      P a = add(roofPoint(car, side, z, x), offset), b = add(roofPoint(car, side, z, x + .1f), offset);
      if (edge)
        rod(a, b, .009f, .009f, 0x17151b, 5);
      else {
        P u = PT(0, .00122f, .00108f);
        panel(a, b, add(b, u), add(a, u), t3_color_hex(0x673e31));
      }
    }
  }
  P latch = add(roofPoint(car, side, -1.84f + (end - 1) * step, 0), PT(0, .006f, -.009f));
  rod(latch, add(latch, PT(side * .178f, -.004f, .002f)), .017f, .011f, 0x0e0f15, 6);
  coating = LAMP;
  latch.z -= .016f;
  rod(latch, add(latch, PT(side * .147f, -.004f, .002f)), .008f, .006f, 0x4c0605, 6);
  if (car->style == 1 && side > 0) {
    coating = TYRE;
    P a = add(roofPoint(car, side, -1.84f, 0), PT(0, .027f, -.024f));
    P b = add(roofPoint(car, side, -1.84f + step, .328f), PT(0, -.041f, -.054f));
    rod(a, b, .016f, .012f, 0x16161c, 6);
    rod(add(b, PT(-.133f, -.009f, 0)), add(b, PT(.329f, .024f, 0)), .012f, .008f, 0x18151a, 6);
  }
}
