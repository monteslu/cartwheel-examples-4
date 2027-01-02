// Wind scatters the seeds in pockets. Sample soil and moisture in trail
// coordinates so a plant keeps its neighbours across strip boundaries.
// Four bent leaves and six straight ones, then at most 14 petals
// of four triangles each. headVertices belongs to an 8-bit field.
enum { MAX_RAYS = 14, BLOOM_BUDGET = 4 * 9 + 6 * 3 + MAX_RAYS * 12 };
_Static_assert(MAX_RAYS * 12 < 256, "Store the moving blossom with the stem");
static enum Blossom flowerAt(float s, float x, float edge, float dry, float clump, float sample) {
  if (sample < .69f || edge < -.023f)
    return NONE_OPEN;
  float soil = tuftField(s * .177f + x * .11f + 281.f, x * .41f - s * .085f + 7.8f);
  float lee = tuftField(s * .84f - x * .35f + .63f * soil, 1.23f * x + .31f * s + 19.8f);
  float pool = turnProgress(.28f + .55f * soil + .61f * lee + .27f * clump - .39f * dry);
  float chance = (.0048f + .259f * pool * pool) * turnProgress(.32f + edge * 3.5f);
  if (sample < 1 - chance)
    return NONE_OPEN;
  float cool = tuftField(x * .53f + s * .236f, s * .093f + 217.3f + .42f * lee);
  return cool + .25f * clump < -.326f ? GENTIAN : cool + dry * .39f > .357f ? BUTTERCUP : DAISY;
}

static P spoke(P u, P v, float angle) { return add(mul(u, cosf(angle)), mul(v, sinf(angle))); }

// A shallow dish on an oxeye, a deeper cup on a buttercup and a blue
// trumpet on a gentian. The oldest petals open first and curl over.
static void corolla(GrassStem *stem, enum Blossom kind, P normal, P forward, float transmission) {
  unsigned saved = seed;
  int from = n;
  P centre = xyz[stem->first + 8];
  float flex = bend[stem->first + 8];
  float pitch = .13f + .62f * rnd();
  P dir = unit(add(add(normal, mul(day.direction, .21f)),
                   mul(spoke(forward, cross(normal, forward), 6.283185f * rnd()), pitch)));
  P u = unit(cross(dir, forward)), v = cross(dir, u);
  float age = rnd(), size = (.018f + .011f * rnd()) * (.82f + .28f * age);
  int count = kind == DAISY ? 9 + (int)(rnd() * 6) : 5;
  float rise = size * (kind == DAISY ? .16f : kind == BUTTERCUP ? .59f : 1.22f);
  float tilt = 6.283185f * rnd();
  Tint petal = kind == DAISY       ? blendSun(t3_color_hex(0xfff5df), t3_color_hex(0xf3f6ff), rnd())
               : kind == BUTTERCUP ? blendSun(t3_color_hex(0xe89e18), t3_color_hex(0xffdf40), rnd())
                                   : blendSun(t3_color_hex(0x5447da), t3_color_hex(0x82a7ff), rnd());
  Tint base = lit(leafLight(petal, normal, transmission), kind == DAISY ? .52f : .34f);
  Tint pollen = daylight(t3_color_hex(kind == GENTIAN ? 0xd3dcfe : 0xffbb18), dir, transmission);
  float disk = size * (kind == DAISY ? .307f : .24f);
  float arc = 6.283185f / count;
  P eye = add(centre, mul(dir, .175f * size));
  for (int i = 0; i < count; i++) {
    float angle = tilt + i * arc;
    P outward = spoke(u, v, angle), tangent = cross(dir, outward);
    P left = add(centre, mul(spoke(u, v, angle - .5f * arc), disk));
    P right = add(centre, mul(spoke(u, v, angle + .5f * arc), disk));
    leaf(left, lit(pollen, .61f), flex);
    leaf(right, lit(pollen, .83f), flex);
    leaf(eye, lit(pollen, 1.18f), flex);
    float lift = rise + size * (.24f * rnd() - .29f * age + .17f);
    float r = size * (.72f + .23f * rnd() + .28f * age);
    P ridge = add(add(centre, mul(outward, r * .81f)), mul(dir, lift));
    float spread = r * (.36f + .17f * rnd()) * arc;
    P a = add(ridge, mul(tangent, -spread)), b = add(ridge, mul(tangent, spread));
    P crown = add(add(ridge, mul(outward, .24f * r)), mul(dir, r * (.21f - .47f * age)));
    P face = unit(add(dir, mul(outward, -lift / r)));
    Tint sun = leafLight(lit(petal, .86f + .25f * rnd()), face, transmission);
    leaf(left, base, flex);
    leaf(a, lit(sun, .87f), flex);
    leaf(right, base, flex);
    leaf(right, base, flex);
    leaf(a, lit(sun, .87f), flex);
    leaf(b, sun, flex);
    leaf(a, lit(sun, .87f), flex);
    leaf(crown, lit(sun, 1.13f), flex);
    leaf(b, sun, flex);
  }
  stem->headVertices = (uint8_t)(n - from);
  seed = saved;
}
