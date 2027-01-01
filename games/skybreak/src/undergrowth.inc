// Blue-green bracken in the hollows and low rosettes at the edge of
// exposed turf. Each plant follows the exact triangle under the root.
// Flex comes from the local distance along the stem, keeping the spine
// and the leaflets attached even as the gust crosses them.
static void fern(Footing at, float length, float beam, Tint tips) {
  int fronds = 4 + (int)(4 * rnd());
  float start = rnd() * 6.283185f;
  P up = unit(add(at.normal, PT(0, .71f, 0)));
  for (int i = 0; i < fronds && n < MAXV - 372; i++) {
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
          P tip = add(end, mul(to, l));
          P mid = add(add(end, mul(to, l * .46f)), mul(up, .17f * l));
          P along = mul(axis, width);
          P left = add(mid, along), right = t3_vec3_sub(mid, along);
          float knee = flex + .22f * l;
          Tint litFace = lit(tone, .78f + .55f * rnd()), gold = lit(litFace, 1.27f);
          leaf(end, tone, flex);
          leaf(left, litFace, knee);
          leaf(right, lit(litFace, .68f), knee);
          leaf(right, lit(litFace, .68f), knee);
          leaf(left, litFace, knee);
          leaf(tip, gold, flex + .38f * l);
        }
      }
      prev = end;
      last = flex;
    }
  }
}
static void dock(Footing at, float size, float beam, Tint tips) {
  int count = 6 + (int)(rnd() * 9);
  float start = rnd() * 6.28f;
  Tint root = lit(tips, .085f);
  for (int j = 0; j < count && n < MAXV - 16; j++) {
    float angle = start + j * 2.4f + .71f * (rnd() - .5f);
    P axis = add(mul(at.across, cosf(angle)), mul(at.uphill, sinf(angle)));
    P side = unit(cross(axis, at.normal));
    float l = size * (.42f + .48f * rnd());
    float w = l * (.097f + .127f * rnd());
    float tipHeight = l * (.14f + .69f * rnd());
    float lean = l * (.69f + .31f * rnd());
    P tip = add(at.base, add(mul(at.normal, tipHeight), mul(axis, lean)));
    P mid = add(add(mul(at.base, .43f), mul(tip, .57f)), mul(at.normal, l * .31f));
    P fold = add(mid, mul(at.normal, .21f * w));
    Tint green = leafLight(lit(tips, .4f + .52f * rnd()), unit(add(at.normal, mul(axis, .49f))), beam);
    for (int k = -1; k <= 1; k += 2) {
      P edge = add(mid, mul(side, w * k * (.77f + .42f * rnd())));
      Tint tone = lit(green, k < 0 ? .61f : 1.22f);
      leaf(at.base, root, 0);
      leaf(fold, green, l * .26f);
      leaf(edge, tone, l * .26f);
      leaf(edge, tone, l * .26f);
      leaf(fold, green, l * .26f);
      leaf(tip, lit(green, 1.35f), l * .31f);
    }
  }
}
// Use separate streams for the sites and plants. The first pass darkens
// the contact map, before the second pass fills the outer grass buffer.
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
    float branch = outsideLine(route, s);
    if (fabsf(x - branch) < branchWidth(s) + .21f)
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
    // At most 12 pairs, two pinnae and a strip of stem per pair.
    budget += shade ? 7 * 12 * 18 : 14 * 12;
    if (budget > 16384)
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
