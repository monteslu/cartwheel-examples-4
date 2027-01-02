// Blue-green bracken in the hollows and low rosettes at the edge of
// exposed turf. Each plant follows the exact triangle under the root.
// Flex comes from the local distance along the stem, keeping the spine
// and the leaflets attached even as the gust crosses them.
// A pinna has a raised spine, two folded sides and a tapering end.
// The first and last spans are triangles. Two inner spans are quads.
enum {
  PINNA_STEPS = 4,
  PINNA_VERTS = 2 * 3 * (2 * PINNA_STEPS - 2),
  FROND_VERTS = 12 * (6 + 2 * PINNA_VERTS),
  BRUSH_VERTS = 70000
};
_Static_assert(BRUSH_VERTS <= MAXV, "Upload understory from the shared vertex array");
static void pinna(P root, P to, P axis, P up, float width, float length, float flex, Tint tone, float curl,
                  float age) {
  P prev = root, lips[2] = {root, root};
  float last = flex;
  Tint rib = lit(tone, .79f), rim[2] = {rib, rib};
  float open = .75f + .37f * age;
  for (int k = 1; k <= PINNA_STEPS; k++) {
    float t = k / (float)PINNA_STEPS;
    float arch = t * (1 - t);
    float height = .55f * arch - .19f * t * t * (.29f + age);
    P centre = add(root, add(mul(to, t * length), mul(up, height * length)));
    centre = add(centre, mul(axis, 1.33f * arch * width * curl));
    float bend = flex + .41f * t * length;
    Tint vein = lit(tone, .87f + .52f * t);
    for (int i = 0; i < 2; i++) {
      int sign = 2 * i - 1;
      // A different curl on each half keeps a long, bright edge on
      // the side facing the sky and a cooler underside on the other.
      float breadth = width * 4 * arch * (1.22f - .42f * t) * (1 + .2f * sign * curl);
      P edge = add(centre, mul(add(mul(axis, sign * open), mul(up, -.34f + sign * curl * (.37f - .95f * t))),
                               breadth));
      edge = add(edge, mul(to, breadth * (.24f - .35f * age)));
      Tint margin = lit(tone, (i ? .55f : .77f) + .26f * t + .14f * curl * sign);
      if (k > 1) {
        leaf(prev, rib, last);
        leaf(lips[i], rim[i], last);
        leaf(centre, vein, bend);
      }
      if (k < PINNA_STEPS) {
        leaf(lips[i], rim[i], last);
        leaf(edge, margin, bend);
        leaf(centre, vein, bend);
      }
      lips[i] = edge;
      rim[i] = margin;
    }
    prev = centre;
    last = bend;
    rib = vein;
  }
}
static void fern(Footing at, float length, float beam, Tint tips) {
  int fronds = 4 + (int)(4 * rnd());
  float start = rnd() * 6.283185f;
  P up = unit(add(at.normal, PT(0, .71f, 0)));
  for (int i = 0; i < fronds && n <= BRUSH_VERTS - FROND_VERTS; i++) {
    float angle = start + i * 2.399963f + .61f * (rnd() - .5f);
    P out = add(mul(at.across, cosf(angle)), mul(at.uphill, sinf(angle)));
    P side = unit(cross(up, out));
    float size = length * (.61f + .63f * rnd());
    float tilt = .21f + .67f * rnd(), curve = .33f + .52f * rnd(), twist = rnd() - .5f;
    float bent = (rnd() - .5f) * .61f;
    P root = add(at.base, mul(out, .037f)), prev = root;
    float last = 0;
    Tint green = lit(tips, .49f + .57f * rnd());
    int pairs = 7 + (int)(rnd() * 6);
    for (int j = 1; j <= pairs; j++) {
      float t = j / (float)pairs, h = size * t;
      P end = add(root, add(mul(up, h * (1.13f - curve * t)), mul(out, h * (tilt + .44f * t))));
      end = add(end, mul(side, bent * h * t));
      P half = mul(side, .0031f * (1 - .69f * t));
      Tint tone = leafLight(lit(green, .34f + .66f * t), unit(add(up, mul(out, t - .67f))), beam);
      float flex = h * (.28f + .45f * t);
      leaf(add(prev, half), lit(tone, .67f), last);
      leaf(add(end, half), tone, flex);
      leaf(t3_vec3_sub(prev, half), lit(tone, .57f), last);
      leaf(t3_vec3_sub(prev, half), lit(tone, .57f), last);
      leaf(add(end, half), tone, flex);
      leaf(t3_vec3_sub(end, half), tone, flex);
      if (t > .19f) {
        // Paired pinnae grow towards the light, with one face brighter
        // than the other across a slightly raised midrib.
        P axis = unit(t3_vec3_sub(end, prev));
        for (int sign = -1; sign <= 1; sign += 2) {
          float l = size * (.16f + .068f * rnd()) * (1.12f - .93f * t * t);
          float width = l * (.17f + .1f * rnd());
          P to =
              add(mul(side, (float)sign), add(mul(axis, .23f + t * .37f), mul(up, .22f + sign * twist * t)));
          float age = rnd();
          Tint face = lit(tone, .78f + .55f * age);
          pinna(end, to, axis, up, width, l, flex, face, sign * twist + .27f * (age - .5f), age);
        }
      }
      prev = end;
      last = flex;
    }
  }
}
// Young leaves rise nearly upright from the crown. Older ones bend
// over the tussock under their own weight. The margins curl at a
// different rate on each side of the midrib.
enum { DOCK_LEAVES = 11, DOCK_ROWS = 7 };
static void dock(Footing at, float size, float beam, Tint tips) {
  float soil = tuftField(.67f * at.base.x, .39f * at.base.z);
  float stress = turnProgress(.34f + .63f * soil + .49f * (rnd() - .5f));
  float age = turnProgress(.86f * rnd() + .12f);
  float kind = rnd();
  int count = 4 + (int)((DOCK_LEAVES - 4) * (.38f * age + .62f * rnd()));
  float start = rnd() * 6.28f;
  float width = .053f + .082f * kind;
  float lean = .15f + .51f * soil;
  P up = unit(add(at.normal, PT(0, .52f, 0)));
  P push = add(mul(at.across, lean), mul(at.uphill, .41f * (rnd() - .52f)));
  Tint hue = blendSun(tips, t3_color_hex(0x446e38), .36f + .57f * kind);
  for (int j = 0; j < count && n <= BRUSH_VERTS - DOCK_ROWS * 12; j++) {
    float t = (j + rnd()) / count;
    float yaw = start + 2.39f * j + (rnd() - .5f) * 1.53f;
    P axis = add(mul(at.across, cosf(yaw)), mul(at.uphill, sinf(yaw)));
    P side = unit(cross(axis, up));
    P out = add(mul(axis, .13f + .72f * t + .23f * rnd()), mul(push, .22f + .42f * rnd()));
    float reach = size * (.51f + .49f * rnd()) * (.79f + .53f * age) * (.62f + .57f * t);
    float rise = 1.23f - .65f * t + .33f * (rnd() - .5f);
    float droop = .34f + .42f * t + .38f * rnd();
    float w = reach * width * (.63f + .77f * rnd());
    float bend = reach * (rnd() - .5f) * .59f;
    float twist = (rnd() - .5f) * 2.73f;
    float ripple = rnd() * 6.28f;
    float lobes = rnd() * (2.14f + 4 * kind);
    float dry = turnProgress((t + .72f * stress + .32f * rnd() - 1.16f) * 2.91f);
    Tint blade = blendSun(hue, t3_color_hex(0x9d692b), dry);
    Tint colour = lit(blade, .33f + .42f * rnd());
    P last = add(at.base, mul(up, -.022f));
    P margin[2] = {last, last};
    Tint rib = lit(colour, .091f), rim[2] = {rib, rib};
    float flex = 0;
    for (int k = 1; k <= DOCK_ROWS; k++) {
      float u = (float)k / DOCK_ROWS;
      float shape = sinf(3.14159f * u);
      P spine = add(add(at.base, mul(out, reach * u)), mul(up, reach * (rise * u - droop * u * u)));
      spine = add(spine, mul(side, bend * u * u));
      P normal = unit(add(up, mul(axis, u * droop * 2 - rise)));
      float broad = w * sqrtf(fmaxf(0, shape)) * (.67f + .52f * u);
      float nextFlex = reach * u * .41f;
      Tint litLeaf = leafLight(lit(colour, .34f + .72f * u), normal, beam);
      Tint vein = lit(litLeaf, 1.18f + .22f * (1 - dry));
      for (int l = 0; l < 2; l++) {
        float sign = l ? 1 : -1;
        float wave = sinf(ripple + lobes * u * 4.1f + sign * .54f);
        float roll = twist * u + wave * .154f;
        float spread = sign * broad * (1 + .21f * wave) * (.81f + .29f * rnd());
        P edge =
            add(spine, add(mul(side, spread * cosf(roll)), mul(normal, spread * sinf(roll) - .19f * broad)));
        Tint surface = lit(litLeaf, .71f + .18f * wave - .19f * sign * sinf(roll) + .17f * rnd());
        leaf(last, rib, flex);
        leaf(margin[l], rim[l], flex);
        leaf(spine, vein, nextFlex);
        leaf(spine, vein, nextFlex);
        leaf(margin[l], rim[l], flex);
        leaf(edge, surface, nextFlex);
        margin[l] = edge;
        rim[l] = surface;
      }
      rib = vein;
      last = spine;
      flex = nextFlex;
    }
  }
}
// The impression and grass passes repeat the same list of sites.
static void undergrowth(int id, bool draw) {
  if (route != CROWNLINE)
    return;
  unsigned saved = seed;
  int budget = 0;
  for (int i = 0; i < 68; i++) {
    seed = 0xf7df081bu ^ (unsigned)id * 0x70f6549bu ^ (unsigned)i * 0xff7615fu;
    float along = rnd() * METRES, s = id * METRES + along;
    int side = rnd() < .414f ? -1 : 1;
    float rim = shoulder(s, side), bank = margin(s, side);
    float x = bank + .26f + (rim - bank - .28f) * rnd();
    if (x >= rim || washout(s))
      continue;
    x *= side;
    if (openSlope && ridgeMeadow(s) > 0 ? meadowGap(meadowTrail(s), x) < .31f
                                       : fabsf(x - wornLine(s)) < branchWidth(s) + .21f)
      continue;
    float damp = tuftField(.141f * s, .49f * x + .31f) + .37f * tuftField(.71f * s, 1.66f * x);
    float habitat = tuftField(s * .324f + x * .16f, x * .92f - .088f * s);
    if (habitat + .21f * damp < .26f || rnd() > .76f)
      continue;
    Footing at = footing(along, x);
    if (at.normal.y < .41f)
      continue;
    bool shade = damp + habitat * .47f > .32f && fabsf(x) > bank + .38f && rnd() < .37f;
    float size = shade ? .38f + .43f * rnd() : .17f + .28f * rnd();
    // Reserve the same worst case for the soil impression and the
    // leaf mesh so we never cast a shadow for a plant we cannot draw.
    budget += shade ? 7 * FROND_VERTS : DOCK_LEAVES * DOCK_ROWS * 12;
    if (budget > BRUSH_VERTS)
      break;
    float beam = cloudCover(at.base);
    if (!draw) {
      imprint(along, x, at, size * .41f, size * .51f, beam);
      continue;
    }
    Tint tips = blendSun(t3_color_hex(0x857922), t3_color_hex(shade ? 0x4b8e29 : 0x699522),
                         turnProgress(.69f + damp * .61f));
    if (shade)
      fern(at, size, beam, tips);
    else
      dock(at, size, beam, tips);
  }
  seed = saved;
}
