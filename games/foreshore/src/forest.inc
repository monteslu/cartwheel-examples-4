// The coast pines carry radial whorls of green shoots and a ragged skirt
// of bare old branches. Near the shoulder every bole has a curved centre
// line and real taper. A shared cutout controls both sunlight and colour.
static void spray(P a, P b, P c, P d, int sprite, Tint root, Tint tip, bool upright) {
  float u = (sprite % 4) * .25f, v = (sprite / 4) * .25f;
  float x = u + .25f, y = v + .25f;
  if (upright) {
    vertex(a, root, u, y);
    vertex(b, root, x, y);
    vertex(c, tip, x, v);
    vertex(a, root, u, y);
    vertex(c, tip, x, v);
    vertex(d, tip, u, v);
  } else {
    vertex(a, root, u, v);
    vertex(b, root, u, y);
    vertex(c, tip, x, y);
    vertex(a, root, u, v);
    vertex(c, tip, x, y);
    vertex(d, tip, x, v);
  }
}

static void bough(P a, P b, P normal, float wide, int slot, float light, float warmth) {
  // Match the off-centre midrib of a hanging spray.
  P top = mul(normal, wide * (slot >= 3 && slot <= 5 ? .332f : .5f)),
    base = t3_vec3_sub(top, mul(normal, wide));
  P tip = add(b, mul(normal, wide * (rnd() - .5f) * .192f));
  Tint inner = {light * .392f, .157f * light, warmth};
  Tint outer = {light * 1.18f, .528f * light, warmth};
  spray(add(a, top), add(a, base), add(tip, base), add(tip, top), slot, inner, outer, false);
}

static void bole(P a, P b, float r, float t, int count, float shine) {
  P along = unit(t3_vec3_sub(b, a));
  P U = unit(cross(along, fabsf(along.y) > .82f ? PT(1, 0, 0) : PT(0, 1, 0))), V = cross(U, along);
  P u = U;
  for (int i = 0; i < count; i++) {
    float phi = 6.283185f * (i + 1) / count;
    P v = add(mul(U, cosf(phi)), mul(V, sinf(phi)));
    P w = add(a, mul(u, r)), x = add(a, mul(v, r)), y = add(b, mul(v, t)), z = add(b, mul(u, t));
    Tint l = {shine, shine * fmaxf(0, dot(u, sun)), 1.031f};
    Tint m = {shine, shine * fmaxf(0, dot(v, sun)), 1.031f};
    float q = 2.f + (float)i / count, e = q + 1.f / count;
    vertex(w, l, q, w.y);
    vertex(x, m, e, x.y);
    vertex(y, m, e, y.y);
    vertex(w, l, q, w.y);
    vertex(y, m, e, y.y);
    vertex(z, l, q, z.y);
    u = v;
  }
}

static void fir(P foot, float height, bool pine) {
  bool upper = foot.z > 160;
  int tiers = (pine ? 7 : 11) + (int)(4 * rnd());
  float bearing = rnd() * 6.283185f, spread = (.153f + .092f * rnd()) * height;
  float bare = (pine ? .293f : .045f) + .277f * rnd();
  float light = (.694f + .386f * rnd()) * (pine ? 1.21f : 1);
  float warmth = .812f + .491f * rnd() + (pine ? .192f : .0f);
  float radius = (.014f + .009f * rnd()) * height;
  float tilt = .233f * rnd() - .097f;
  float aspect = .42f + .69f * rnd();
  P drift = PT((rnd() - .149f) * height * (pine ? .192f : .084f), 0, (rnd() - .5f) * height * .129f);
  P bow = PT((rnd() - .5f) * height * .101f, 0, (rnd() - .5f) * height * .132f);
  P lower = add(foot, PT(0, -.164f * height, 0));
  float previous = radius * 1.64f;
  if (upper) {
    // Fluted root buttresses disappear into the soil. Vary their
    // exposure with each tree, even within a single shaded grove.
    int count = 4 + (int)(3 * rnd());
    for (int j = 0; j < count; j++) {
      float phi = bearing + 6.283185f * (j + .431f * rnd()) / count;
      float dx = cosf(phi), dz = sinf(phi), span = radius * (2.1f + 1.88f * rnd());
      P top = add(foot, PT(radius * dx * .539f, radius * (1.88f + 1.43f * rnd()), radius * dz * .539f));
      P knee = add(foot, PT(span * .739f * dx, radius * (.549f * rnd() - .174f), span * .739f * dz));
      P base = add(foot, PT(span * dx, -.559f, span * dz));
      bole(top, knee, radius * .76f, radius * .51f, 6, light * .38f);
      bole(knee, base, radius * .51f, .018f, 5, light * .31f);
    }
  }
  for (int i = -3; i < tiers; i++) {
    float f = i < 0 ? bare * (i + 3) / 3 : bare + (1 - bare) * (i + .681f * rnd()) / tiers;
    P axis = add(foot, add(mul(drift, f), mul(bow, sinf(3.1415927f * f))));
    P at = add(axis, PT(0, height * f, 0));
    float r = radius * powf(1 - f, .726f);
    bole(lower, at, previous, r, 8, light * (.476f + .393f * f));
    lower = at;
    previous = r;
    bearing += 2.39996f + 1.041f * rnd();
    if (i < 0) {
      if (i == -3 || rnd() < .32f)
        continue;
      P nub = PT(cosf(bearing), -.052f - rnd() * .286f, sinf(bearing));
      P twig = add(at, mul(nub, spread * (.22f + .271f * rnd())));
      bole(at, twig, .283f * r, .006f, 4, light * .81f);
      continue;
    }
    float reach = (1 - f) / (1 - bare);
    int limbs = (pine ? 3 : 4) + (int)(3 * rnd()) + (upper ? 1 : 0);
    float crown = spread * (.096f + .924f * powf(reach, pine ? .413f : .621f));
    for (int k = 0; k < limbs; k++) {
      float a = bearing + 6.283185f * (k + .392f * rnd()) / limbs;
      float len = crown * (.631f + .582f * rnd());
      P u = PT(cosf(a), 0, sinf(a)), v = PT(-u.z, 0, u.x);
      float up = (pine ? .24f : -.056f) + tilt + .628f * (f - rnd());
      P from = add(at, PT(0, (rnd() - .5f) * height * .038f, 0));
      P tip = add(from, mul(add(u, PT(.041f, up, 0)), len));
      float broad = len * (.628f + .651f * rnd()) * (upper ? .711f : 1);
      float shade = light * (.682f + .348f * f + .146f * dot(u, sun)) * (.773f + .418f * rnd());
      int type = pine ? 6 + (int)(2 * rnd()) : (int)(3 * rnd());
      P fan = unit(add(v, PT(0, (rnd() - .5f) * 1.24f, 0)));
      bough(from, tip, fan, broad, type, shade, warmth);
      P over = unit(add(PT(0, 1, 0), mul(v, (rnd() - .5f) * 1.237f)));
      bough(from, tip, over, broad * (pine ? .892f : 1.092f), pine ? type : 3 + (int)(3 * rnd()),
            shade * .873f, warmth);
      if (upper && len > .461f) {
        // Smaller sprays attach to a fork, each with its own attitude,
        // edge lighting and span. Older exposed branches sag further.
        P stem = t3_vec3_sub(tip, from);
        P fork = add(from, mul(stem, .46f + .273f * rnd()));
        if (len > .891f && k % 2 == 0)
          bole(at, fork, fminf(.037f, .26f * r), .007f, 4, shade * .471f);
        int sprays = 1 + (int)(3 * rnd());
        for (int j = 0; j < sprays; j++) {
          float side = (j + k) % 2 ? 1 : -1;
          P start = add(from, mul(stem, .29f + .512f * rnd()));
          P twig = add(mul(v, side * (.22f + .316f * rnd())), mul(u, .164f + .236f * rnd()));
          twig.y = (pine ? .127f : -.431f) + .673f * rnd() - .154f * (1 - f);
          P end = add(start, mul(twig, len));
          P plane = unit(add(mul(u, rnd() - .5f), add(mul(v, rnd() - .5f), PT(0, .397f, 0))));
          int slot = pine ? 6 + (int)(2 * rnd()) : (int)(6 * rnd());
          bough(start, end, plane, broad * (.349f + .364f * rnd()), slot, shade * (.669f + .464f * rnd()),
                warmth);
        }
      }
      // Sprays hang independently on the two sides of heavy older limbs.
      if (len > .47f && (i + k) % 4 != 1) {
        float turn = (k & 1 ? 1 : -1);
        float spring = (pine ? .296f : -.587f) * aspect + .462f * (rnd() - .5f);
        P start = add(from, mul(t3_vec3_sub(tip, from), .27f + .39f * rnd()));
        P end = add(start, mul(add(add(mul(v, turn * .387f), mul(u, .269f)), PT(0, spring, 0)), len));
        bough(start, end, over, broad * .587f, pine ? type : 3 + (int)(3 * rnd()), shade * .912f, warmth);
      }
    }
  }
  P top = add(add(foot, drift), PT(0, height, 0));
  bole(lower, top, previous, .003f, 5, light);
  bough(lower, top, PT(1, 0, 0), .039f * height, 2, light, warmth);
  bough(lower, top, PT(0, 0, 1), .031f * height, 1, light, warmth);
}

// Trees uphill of the cut and across the inlet need a real silhouette
// even when both sides are visible in a single shot. Each crown grows
// from its own bent trunk. Coastal spruce keep long lee-side limbs,
// while an exposed or damaged leader can leave a sparse forked crown.
static void ridgeFir(P root, float size, bool close) {
  float kind = rnd(), bearing = rnd() * 6.283185f;
  float spread = (.149f + .122f * rnd()) * size;
  float light = .669f + .48f * rnd();
  float tint = .806f + .572f * rnd();
  float peak = .79f + .162f * rnd();
  unsigned previous = seed;
  if (size <= .54f)
    return;
  float tall = size * peak;
  bool pine = kind > .674f;
  float bare = (pine ? .291f : .097f) + .214f * rnd();
  float wind = .293f + .707f * terrain(.047f * root.x, .051f * root.z);
  float angle = .228f + 1.85f * wind;
  P lean = mul(PT(cosf(angle), 0, sinf(angle)), tall * (.037f + .081f * rnd()) * wind);
  P fork = PT(spread * (rnd() - .5f) * .539f, tall * .521f, spread * (rnd() - .5f) * .617f);
  P middle = add(root, add(fork, mul(lean, .413f)));
  P crown = add(add(root, lean), PT(0, tall, 0));
  float radius = size * (.014f + .014f * rnd());
  P stump = add(root, PT(0, -.178f * size, 0));
  if (close) {
    bole(stump, middle, radius, radius * .613f, 6, light * .724f);
    bole(middle, crown, radius * .613f, .003f, 4, light * .813f);
  } else
    bole(stump, crown, radius, .002f, 3, light * .674f);
  bool split = kind > .513f && kind < .645f;
  int count = close ? 20 + (int)(12 * rnd()) : 9 + (int)(7 * rnd());
  if (size < 4.281f)
    count -= 3;
  for (int i = 0; i < count; i++) {
    float k = (i + .711f * rnd()) / count;
    float f = bare + (1 - bare) * k;
    P from = add(root, add(mul(lean, f), PT(0, tall * f, 0)));
    if (close)
      from = add(from, mul(PT(fork.x, 0, fork.z), 1 - fabsf(2 * f - 1)));
    bearing += 2.39996f + .534f * (rnd() - .5f);
    P reach = PT(cosf(bearing), 0, sinf(bearing));
    P along = PT(-reach.z, 0, reach.x);
    float wide = (.24f + .924f * powf(1 - k, pine ? .375f : .716f)) * spread * (.68f + .548f * rnd());
    wide *= 1 + .336f * wind * cosf(bearing - angle);
    float rise = (pine ? .27f : -.113f) + .736f * k + .419f * (rnd() - .5f);
    if (split && k > .678f)
      rise += .56f;
    P end = add(from, mul(add(reach, PT(0, rise, 0)), wide));
    P blade = unit(add(PT(0, 1, 0), mul(along, (rnd() - .5f) * 1.542f)));
    float shade = light * (.679f + .237f * k + .131f * dot(reach, sun)) * (.71f + .483f * rnd());
    int type = pine ? 6 + (int)(2 * rnd()) : 3 + (int)(3 * rnd());
    float breadth = spread * (.893f + .527f * rnd()) * (1 - .46f * k);
    bough(from, end, blade, breadth, type, shade, tint);
    if (close || (i % 4 == 1 && size > 6)) {
      P crosscut = unit(add(along, PT(0, (rnd() - .5f) * .97f, 0)));
      bough(from, end, crosscut, wide * 1.03f, (int)(3 * rnd()), shade * .839f, tint);
    }
  }
  seed = previous;
}

static void tussock(float t, float d, float h, int species, float light, float warmth) {
  P root = footing(t, d);
  float bearing = rnd() * 6.283185f;
  P up = unit(add(mul(groundNormal(t, d), .264f), PT(.163f * (rnd() - .284f), 1, .134f * (rnd() - .5f))));
  root = t3_vec3_sub(root, mul(up, h * .193f));
  P peak = add(root, mul(up, h));
  for (int j = 0; j < 2; j++) {
    P span = PT(cosf(bearing), 0, sinf(bearing));
    float half = h * (.547f + .359f * rnd());
    P a = mul(span, half), b = mul(span, half * (.839f + .351f * rnd()));
    Tint bottom = {.136f * light, .082f * light, warmth}, top = {light, light * .614f, warmth};
    spray(t3_vec3_sub(root, a), add(root, a), add(peak, b), t3_vec3_sub(peak, b),
          j && species >= 13 ? 8 + (int)(3 * rnd()) : species, bottom, top, true);
    bearing += 1.221f + .75f * rnd();
  }
}

static void forest(int first, int side) {
  material(FLORA);
  unsigned before = seed;
  seed = 0x54252411u + (unsigned)first * 313127u + (uint32_t)side * 79013u;
  P trunks[38];
  int count = 0;
  bool wood = side > 0 && woodland(first + SECTION * .5f) > .134f;
  for (int i = 0; i < (side < 0 ? 34 : wood ? 29 : 7); i++) {
    float t = rnd() * SECTION, d = 1.801f + 9.884f * rnd();
    if (side > 0)
      d += wood ? 1.69f : 4.58f;
    P root = footing(t, d);
    float shelter = terrain((t + first) * .048f, d * .121f);
    if (shelter < -.466f || groundNormal(t, d).y < .398f || root.y < -133)
      continue;
    if (side > 0 && root.y < grade(first + t) - 11)
      continue;
    bool free = true;
    for (int j = 0; j < count; j++) {
      P delta = t3_vec3_sub(root, trunks[j]);
      if (dot(delta, delta) < 6.25f)
        free = false;
    }
    if (!free)
      continue;
    trunks[count++] = root;
    float size = (4.369f + 8.51f * rnd()) * (.893f + .316f * shelter);
    if (side > 0)
      size *= .576f + .423f * woodland(first + t);
    if (d < 3.352f)
      size *= .715f;
    uint32_t save = seed;
    fir(root, size, rnd() + .259f * shelter < .34f);
    seed = save;
  }
  // Dense clusters follow seeps in the wall. Wind-stunted dry seed heads
  // and isolated sea thrift replace the taller ferns on exposed shoulders.
  for (int g = 0; g < 137; g++) {
    float t = rnd() * SECTION, d = .293f + rnd() * rnd() * (side < 0 ? 5.89f : 3.65f);
    float water = terrain((t + first) * .28f, d * .69f) + .46f * terrain((t + first) * .067f, d * .161f);
    float damp = water + (side < 0 ? .176f : -.139f);
    if (damp < -.623f)
      continue;
    int leaves = 2 + (int)(5 * rnd());
    float radius = .176f + .513f * rnd();
    float light = .615f + .397f * rnd();
    float warmth = 1.017f - .183f * damp + .29f * rnd();
    int family = rnd() < .056f   ? 13 + (int)(2 * rnd())
                 : damp > .49f   ? 15
                 : damp < -.392f ? 11 + (int)(2 * rnd())
                                 : 8 + (int)(3 * rnd());
    for (int j = 0; j < leaves; j++) {
      float x = t + radius * (rnd() - .5f) * 2.f, y = d + radius * (rnd() - .5f);
      if (x < 0 || x >= SECTION || y < .118f || groundNormal(x, y).y < .249f)
        continue;
      int species = j && rnd() < .74f ? 8 + (int)(3 * rnd()) : family;
      float h = (.137f + .387f * rnd()) * ease(y / .493f) * (.821f + .329f * damp);
      if (species == 15)
        h *= 1.234f;
      if (h > .058f)
        tussock(x, y, h, species, light * (.812f + .318f * rnd()), warmth);
    }
  }
  seed = before;
}
