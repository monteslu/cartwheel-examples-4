// Seed clusters in the meadow, then grow individual stems on the exact
// triangle below each seed. Stem and petals move with the neighbouring
// blades. The flower head is visible from above and edge-on in a jump.
static void flower(P root, P up, P across, float height, int species) {
  P axis = unit(add(add(up, PT(0, 1, 0)), mul(across, rnd() - .5f)));
  P tip = add(root, mul(axis, height));
  P side = unit(cross(axis, across));
  P left = cross(side, axis);
  float beam = cloudCover(tip);
  Tint stem = leafLight(t3_color_hex(0x82903e), axis, beam);
  vertex(add(root, mul(across, .004f)), lit(stem, .22f), 0, 0);
  vertex(add(root, mul(across, -.004f)), lit(stem, .22f), 0, 0);
  leaf(tip, stem, height);
  vertex(add(root, mul(side, .003f)), lit(stem, .22f), 0, 0);
  vertex(add(root, mul(side, -.003f)), lit(stem, .22f), 0, 0);
  leaf(tip, stem, height);
  float start = 6.283185f * rnd();
  if (species == 2) {
    // An opening spire of violet bells. Each flower wraps round
    // a dark throat. Leave one side longer, forming the lower lip.
    unsigned state = seed;
    int bells = 10 + (int)(rnd() * 6);
    float size = .71f + .41f * rnd(), phase = .27f * rnd();
    Tint purple = blendSun(t3_color_hex(0x493e9d), t3_color_hex(0xad66bc), rnd());
    for (int i = 0; i < bells; i++) {
      float t = (float)i / bells, leafHeight = height * (.60f + .40f * t);
      float angle = start + 2.4f * i + phase * rnd();
      P ray = add(mul(side, cosf(angle)), mul(left, sinf(angle)));
      P centre = add(root, mul(axis, leafHeight));
      P tangent = cross(axis, ray);
      float length = (.019f - .009f * t) * size * (.79f + .36f * rnd());
      P shoot = unit(add(ray, mul(axis, .32f + .94f * t)));
      P lip = unit(cross(shoot, tangent));
      P cup = add(centre, mul(shoot, length));
      Tint bell = blendSun(purple, t3_color_hex(0xe8ceed), .46f * t * t);
      Tint tone = leafLight(bell, unit(add(axis, ray)), beam);
      Tint eye = lit(tone, .345f);
      P throat = add(cup, mul(shoot, -length * .18f));
      P rim[5];
      for (int j = 0; j < 5; j++) {
        float a = j * 1.25663706f;
        P radial = add(mul(tangent, sinf(a) * .42f), mul(lip, cosf(a) * .51f));
        rim[j] = add(cup, mul(add(radial, mul(shoot, (j == 2 || j == 3 ? .37f : 0) + .12f * rnd())), length));
      }
      // Use the same wind displacement at each shared petal edge.
      float flex = leafHeight + length * .29f;
      for (int j = 0; j < 5; j++) {
        P e = rim[j], f = rim[(j + 1) % 5];
        Tint edge = lit(tone, j == 0 || j == 4 ? 1.32f : 1.03f);
        leaf(centre, lit(tone, .48f), leafHeight);
        leaf(e, edge, flex);
        leaf(f, tone, flex);
        leaf(e, lit(tone, .92f), flex);
        leaf(f, edge, flex);
        leaf(throat, eye, flex);
      }
    }
    seed = state;
    return;
  }
  // Narrow rays begin beneath a raised disc of pollen. In younger
  // heads they still cup up, in older ones they sag unevenly.
  int petals = species ? 9 + (int)(6 * rnd()) : 5 + (int)(3 * rnd());
  float radius = (.0135f + .014f * rnd()) * (species ? 1.13f : .87f);
  float cup = rnd() * .88f - .52f;
  float lean = (rnd() - .5f) * .92f;
  P pole = unit(add(axis, mul(left, lean)));
  P tangent = unit(cross(pole, side));
  Tint corolla = leafLight(t3_color_hex(species ? 0xfffcf3 : 0xffcc22), pole, beam);
  Tint pollen = leafLight(t3_color_hex(species ? 0xf9a42d : 0xbc570f), pole, beam);
  P heart = add(tip, mul(pole, radius * .19f));
  float spread = 6.283185f / petals;
  for (int i = 0; i < petals; ++i) {
    float angle = start + spread * i;
    P ray = add(mul(side, cosf(angle)), mul(tangent, sinf(angle)));
    P width = cross(pole, ray);
    P root = add(tip, mul(ray, .25f * radius));
    float len = radius * (.77f + .31f * rnd());
    P fold = add(add(tip, mul(ray, len * .71f)), mul(pole, radius * (cup * .58f + .11f)));
    P rim = add(add(tip, mul(ray, len)), mul(pole, radius * (cup + .28f * (rnd() - .5f))));
    P edge = mul(width, radius * spread * (.22f + .17f * rnd()));
    P e = add(fold, edge), f = t3_vec3_sub(fold, edge);
    Tint shade = lit(corolla, .63f + .27f * rnd());
    leaf(root, shade, height);
    leaf(e, corolla, height);
    leaf(f, shade, height);
    leaf(e, corolla, height);
    leaf(f, shade, height);
    leaf(rim, lit(corolla, .88f + .37f * rnd()), height);
    P lip = mul(width, radius * .18f * spread);
    leaf(add(root, lip), lit(pollen, .72f), height);
    leaf(t3_vec3_sub(root, lip), pollen, height);
    leaf(heart, lit(pollen, 1.4f), height);
  }
}
static void wildflowers(int id) {
  seed = (unsigned)id * 102271u ^ 0x491b3fdu ^ route;
  for (int i = 0; i < 27; ++i) {
    int side = rnd() < .5f ? -1 : 1;
    float along = rnd() * METRES;
    float s = id * METRES + along;
    float x = margin(s, side) + .13f + 2.45f * rnd();
    float field = tuftField(.35f * s, side * x * .78f) + .71f * tuftField(1.68f * s, side * x * 3.1f);
    if (field < .18f || washout(s) || x > fminf(edge(route, s), shoulder(s, side)))
      continue;
    int species = (int)(3 * rnd());
    float size = (.16f + .14f * rnd()) * (species == 2 ? 1.49f : 1);
    int stems = 1 + (int)(rnd() * (4 + 7 * field));
    for (int j = 0; j < stems && n <= MAXV - 456; ++j) {
      float t = along + (rnd() - .5f) * .43f;
      float at = id * METRES + t;
      float offset = x + (rnd() - .5f) * .37f;
      if (t < 0 || t >= METRES || washout(at) || offset < margin(at, side) ||
          offset > fminf(edge(route, at), shoulder(at, side)))
        continue;
      float fork = outsideLine(route, at);
      if (fork < -.12f && fabsf(side * offset - fork) < branchWidth(at) + .045f)
        continue;
      Footing p = footing(t, offset * side);
      if (p.normal.y < .31f || dot(p.normal, uphillNormal(at, incline(at))) < .57f)
        continue;
      flower(add(p.base, mul(p.normal, -.014f)), p.normal, p.across, size * (.72f + .64f * rnd()), species);
    }
  }
}
