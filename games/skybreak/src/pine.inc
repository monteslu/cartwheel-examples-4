// Groundswell's CC0 leaf atlas. Each bough grows from the broad, woody
// end of one of two photographed spruce sprays, with its own radial
// orientation. Lean, density, shape and sun exposure vary per tree.
typedef enum { FAR_FIR, WOOD_FIR, SLOPE_FIR, NEAR_FIR } FirScale;
static void sprayFace(P a, P b, P ra, P rb, float u, Tint root, Tint tip) {
  const float bottom = .497f, top = .252f;
  float half = rnd() < .5f ? -.123f : .123f;
  vertex(add(a, ra), root, u - half, bottom);
  vertex(add(a, mul(ra, -1)), root, u + half, bottom);
  vertex(add(b, rb), tip, u - half, top);
  vertex(add(b, rb), tip, u - half, top);
  vertex(add(a, mul(ra, -1)), root, u + half, bottom);
  vertex(add(b, mul(rb, -1)), tip, u + half, top);
}
static P stemAt(P root, P bend, float height, float t) {
  return add(add(root, PT(0, height * t, 0)), mul(bend, t * (.38f + t * .62f)));
}
#include "spruce.inc"
static void pine(P base, float size, FirScale scale) {
  // Keep the stand placement independent of the number of branches.
  float chance = rnd(), angle = rnd() * 6.283185f;
  float spread = size * (.158f + .12f * rnd());
  float light = .87f + .49f * rnd();
  float bare = .093f + .18f * rnd(), lean = rnd() - .5f;
  unsigned next = seed;
  if (scale == NEAR_FIR || route == CROWNLINE) {
    mountainSpruce(base, size, spread, angle, bare, lean, light, chance);
    seed = next;
    return;
  }
  intercept(base, spread, size);
  float transmission = cloudCover(add(base, PT(0, .68f * size, 0)));
  bool distant = scale == FAR_FIR;
  bool close = scale == SLOPE_FIR;
  bool old = chance < (distant ? .23f : .16f);
  float stand = tuftField(.063f * base.x, .049f * base.z);
  if (!distant) {
    bare *= .83f;
    spread *= 1.15f + .18f * stand;
    light *= 1.13f + .26f * stand;
  }
  if (old)
    bare += .19f;
  P bend = along(angle, size * lean * (old ? .39f : .186f));
  Tint tint = t3_color_hex(old ? 0xffc388 : chance > .66f ? 0xc1dfff : 0xffddaa);
  if (route == NARROWS && chance + .27f * stand > .61f) {
    // Late in the season, gold larch and waxy firs share a gully.
    float gold = turnProgress(.53f + stand + .62f * (chance - .67f));
    tint = blendSun(tint, (Tint){2.72f, .91f, .22f}, gold);
  }
  Tint skyTint = lit(t3_color_hex(0xc3d8de), .56f);
  float girth = size * (old ? .023f : .014f) * (.78f + .53f * rnd());
  int sides = close ? 6 : distant ? 2 : 4;
  int sections = close ? 4 : distant ? 1 : 2;
  for (int j = 0; j < sections; ++j) {
    float f = j / (float)sections, g = (j + 1.f) / sections;
    P a = stemAt(base, bend, size, f), b = stemAt(base, bend, size, g);
    for (int side = 0; side < sides; ++side) {
      float yaw = side * 6.283185f / sides;
      P n0 = lateral(yaw, 1), n1 = lateral(yaw + 6.283185f / sides, 1);
      if (distant) {
        n0 = lateral(angle + side * 1.570796f, 1);
        n1 = mul(n0, -1);
      }
      Tint bark = daylight(lit(WHITE, .72f + .27f * rnd()), n0, transmission);
      P near = add(a, mul(n0, girth * (1 - f)));
      P far = add(b, mul(n0, girth * (1 - g)));
      P left = add(a, mul(n1, girth * (1 - f)));
      P right = add(b, mul(n1, girth * (1 - g)));
      if (!distant) {
        float shade = .49f + .61f * turnProgress(f * 2.72f);
        bark = lit(bark, shade);
      }
      float u = .505f + .019f * side;
      vertex(near, bark, u, .994f);
      vertex(left, bark, u + .075f, .994f);
      vertex(far, bark, u, .757f);
      vertex(far, bark, u, .757f);
      vertex(left, bark, u + .075f, .994f);
      vertex(right, bark, u + .075f, .757f);
    }
  }
  float wind = rnd() * 6.283185f;
  if (!distant)
    wind = .82f + .91f * stand + .17f * sinf(wind);
  float shape = .25f + .74f * rnd();
  float skirt = .28f + .4f * rnd();
  int boughs = close     ? (old ? 70 : 97) + (int)(rnd() * 26)
               : distant ? (old ? 32 : 48)
                         : (old ? 39 : 55) + (int)(rnd() * 10);
  for (int i = 0; i < boughs; ++i) {
    float v = (i + rnd()) / boughs;
    float level = bare + (.992f - bare) * v;
    angle += 2.4f + .77f * (rnd() - .5f);
    P alongBranch = lateral(angle, 1);
    P across = along(angle, 1);
    float out = spread * (.72f + .57f * rnd()) * (1 + .225f * cosf(angle - wind));
    float crown = 1.f - v * ((1 - shape) * v + shape);
    out *= .086f + crown * (old ? .73f + .57f * v : .97f);
    float drop = (skirt * (1 - v) - .38f * v + .4f * (rnd() - .5f)) * out;
    P root = stemAt(base, bend, size, level);
    P tip = add(root, add(mul(alongBranch, out), PT(0, -drop, 0)));
    float width = (.33f + .26f * rnd()) * out + size * (close ? .012f : .028f);
    float sun = transmission * (.63f + 1.48f * fmaxf(0, dot(alongBranch, day.direction)));
    Tint needles = lit(tint, light * (.71f + .83f * v) * (.52f + sun) * (.85f + .42f * rnd()));
    Tint inner = lit(skyTint, light * (.5f + .88f * v));
    float u = rnd() < .5f ? .125f : .375f;
    P a = add(root, mul(alongBranch, -.085f * out));
    P face = add(PT(0, 1, 0), mul(across, 1.14f * (rnd() - .5f)));
    sprayFace(a, tip, mul(face, width), mul(face, width * .64f), u, inner, needles);
    if (close || (!distant && i % 4 == 1)) {
      P flare = mul(add(across, PT(0, rnd() - .5f, 0)), width * 1.22f);
      sprayFace(a, tip, flare, mul(flare, .92f), .5f - u, inner, lit(needles, 1.23f));
    }
  }
  seed = next;
}
