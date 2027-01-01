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
    // The lower bells of a violet spike open first.
    for (int i = 0; i < 14; ++i) {
      float t = i / 14.f;
      float angle = start + 2.4f * i;
      P ray = add(mul(side, cosf(angle)), mul(left, sinf(angle)));
      P a = add(tip, mul(axis, height * .42f * (t - 1)));
      P b = add(a, mul(ray, .029f - .015f * t));
      P lateral = mul(cross(axis, ray), .013f - .006f * t);
      Tint color = leafLight(t3_color_hex(t > .7f ? 0xc39eea : 0x8e5bc1), axis, beam);
      leaf(a, lit(color, .82f), height * (.58f + .42f * t));
      leaf(add(b, lateral), color, height * (.62f + .38f * t));
      leaf(add(add(b, mul(lateral, -.9f)), mul(axis, .029f)), lit(color, 1.56f), height * (.65f + .35f * t));
    }
    return;
  }
  int petals = species ? 9 + (int)(3 * rnd()) : 5 + (int)(2 * rnd());
  float radius = (.019f + .014f * rnd()) * (species ? 1.18f : .87f);
  Tint corolla = leafLight(t3_color_hex(species ? 0xfffcf3 : 0xffcc22), axis, beam);
  Tint pollen = leafLight(t3_color_hex(0xff9827), axis, beam);
  for (int i = 0; i < petals; ++i) {
    float angle = start + i * 6.283185f / petals;
    P ray = add(mul(side, cosf(angle)), mul(left, sinf(angle)));
    P rim = add(add(tip, mul(ray, radius * (.85f + .27f * rnd()))),
                mul(axis, radius * (rnd() * .33f + (species ? -.29f : .21f))));
    P half = mul(cross(axis, ray), radius * (species ? .21f : .51f));
    leaf(tip, pollen, height);
    leaf(add(rim, half), corolla, height);
    leaf(t3_vec3_sub(rim, half), lit(corolla, .78f + rnd() * .44f), height);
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
    for (int j = 0; j < stems && n <= MAXV - 48; ++j) {
      float t = along + (rnd() - .5f) * .43f;
      float at = id * METRES + t;
      float offset = x + (rnd() - .5f) * .37f;
      if (t < 0 || t >= METRES || washout(at) || offset < margin(at, side) ||
          offset > fminf(edge(route, at), shoulder(at, side)))
        continue;
      Footing p = footing(t, offset * side);
      if (p.normal.y < .31f || dot(p.normal, uphillNormal(at, incline(at))) < .57f)
        continue;
      flower(add(p.base, mul(p.normal, -.014f)), p.normal, p.across, size * (.72f + .64f * rnd()), species);
    }
  }
}
