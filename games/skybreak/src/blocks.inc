// Replace the broad city blocks with individual houses along the river.
// In the final bend the drop to the rooftops shrinks to 260 metres.
static void estateTree(P root, float size, float angle, Tint leaf, float height) {
  // A rounded clump and a dark crown base. Keep the sides irregular
  // and let the tree cast a shadow along the same ray as the buildings.
  float foot = .27f * height;
  P top = add(root, add(lateral(angle, size * .36f), PT(0, height, 0)));
  P bottom = add(root, PT(0, foot, 0));
  P ring[5];
  float aspect = .57f + rnd() * .51f;
  for (int j = 0; j < 5; j++) {
    float a = j * 1.2566371f + rnd() * .41f;
    P axis = add(lateral(angle, size * cosf(a)), along(angle, size * aspect * sinf(a)));
    ring[j] = add(add(root, mul(axis, .71f + .53f * rnd())), PT(0, (.48f + .27f * rnd()) * height, 0));
  }
  for (int j = 0; j < 5; j++) {
    P a = ring[j], b = ring[(j + 1) % 5];
    townShade(a, b, top, 168);
    townShade(a, b, bottom, 177);
    Tint colour = lit(leaf, .82f + .41f * rnd());
    vertex(a, colour, 0, -2);
    vertex(b, colour, 0, -2);
    vertex(top, lit(colour, 1.29f), 0, -2);
    vertex(b, leaf, 0, -2);
    vertex(a, leaf, 0, -2);
    vertex(bottom, lit(leaf, .24f), 0, -2);
  }
}
static void neighbourhoods(void) {
  const cw_blob *plan = cw_res_blob(streets);
  if (!plan || !plan->len || plan->len % 12)
    CW_FATAL("Missing riverfront plan");
  int last = -1;
  for (size_t i = 0; i < plan->len; i += 12) {
    const uint8_t *e = plan->data + i;
    int cell = (e[1] >> 5) + 8 * (e[3] >> 5);
    if (cell != last) {
      flush();
      last = cell;
    }
    float u = (e[0] + e[1] * 256) / 65535.f - .5f, v = (e[2] + e[3] * 256) / 65535.f - .5f;
    P root = PT(TOWN_X + u * TOWN_SPAN, TOWN_Y, TOWN_Z + v * TOWN_SPAN);
    if (inPlaza(root) || underCliff(root, 16))
      continue;
    float a = e[4] / 255.f * 3.14159265f;
    seed = 0x75d019ad ^ (unsigned)(i + e[11]) * 0xc7101u;
    float x = e[5] * .1f, z = e[6] * .1f;
    if (inStreet(root, e[10] ? 1.6f : sqrtf(x * x + z * z) + .62f))
      continue;
    if (e[10]) {
      float sun = .61f + .51f * rnd();
      Tint base = {sun * (.024f + .045f * rnd()), sun * (.054f + .083f * rnd()),
                   sun * (.013f + .018f * rnd())};
      estateTree(root, x * 1.26f, a, base, 2.71f + z * (.94f + 1.86f * rnd()));
      continue;
    }
    // Clay and lead roofs carry separate pitches. The underlying image
    // supplies a local palette for a block of adjoined masonry houses.
    float zone = tuftField(root.x * .0082f, root.z * .0064f);
    float floors = fmaxf(1, roundf(2.62f + 1.38f * zone + 3.2f * rnd()));
    Tint roof = t3_color_hex((e[7] << 16) + (e[8] << 8) + e[9]);
    bool tile = e[7] > e[8] + 22;
    float pitch = tile ? z * (.39f + .48f * rnd()) : rnd() > .76f ? .32f * z : 0;
    float height = .78f + floors * 3.24f;
    float warm = .7f + .3f * rnd();
    unsigned colour = rnd() < .28f ? 0xa7907a : rnd() < .47f ? 0xc3b69f : 0xe3dfca;
    Tint wall = lit(t3_color_hex(colour), .38f + .36f * rnd());
    roof = lit(roof, (tile ? .8f : .55f) * warm);
    P d = lateral(a, x), l = along(a, z);
    building(root, d, l, height, wall, 2.35f + rnd(), 3.3f, pitch, roof);
    if (rnd() < .46f) {
      P chimney = add(root, add(mul(d, rnd() * 1.4f - .7f), mul(l, .21f)));
      chimney.y += height + .37f * pitch;
      float w = pitch > 0 ? .84f : z * .41f;
      block(chimney, lateral(a, w * 1.19f), along(a, w * .76f), 1.39f + .64f * pitch, lit(wall, .65f), 4, 4);
    }
  }
  flush();
}
// Avenues planted at different dates. Short runs of plane trees line
// broad pavements. Leave space at side streets, on the quays, and on
// both sides of the bridge ramps.
static void streetTrees(void) {
  seed = 0xc36a7d1u;
  for (int row = 0; row < AVENUES; ++row) {
    const Avenue *ave = &avenues[row];
    float height = (10 + 8 * rnd()) * (ave->width / 16 + .5f);
    float planted = .32f + .55f * rnd();
    for (int j = 0; j < turns(ave); ++j) {
      if (j == ave->deck || rnd() > planted)
        continue;
      P a = junction(ave, j), ab = t3_vec3_sub(junction(ave, j + 1), a);
      float len = sqrtf(dot(ab, ab));
      P f = mul(ab, 1 / len), side = PT(-f.z, 0, f.x);
      for (int e = -1; e <= 1; e += 2) {
        float h = height * (.78f + .27f * rnd());
        for (float s = 17 + 8 * rnd(); s < len - 16; s += h * (.72f + .76f * rnd())) {
          if (rnd() < .14f)
            continue;
          float w = .33f * h * (.86f + .42f * rnd());
          P p = add(a, add(mul(f, s), mul(side, e * (ave->width + 3.82f + rnd()))));
          float u = ((p.x - TOWN_X) / TOWN_SPAN + .5f) * 660;
          float v = ((p.z - TOWN_Z) / TOWN_SPAN + .5f) * 660;
          if (u < 33 || u > 628 || v < 32 || v > 625 || fabsf(u - riverX(v)) < 38 || inPlaza(p) ||
              underCliff(p, w) || inStreet(p, 2.55f))
            continue;
          float t = rnd();
          Tint foliage = {.029f + .037f * t, .067f + .071f * t, .014f + .019f * t};
          estateTree(p, w, 3.14f * rnd(), foliage, h * (.78f + .45f * rnd()));
        }
      }
    }
  }
  flush();
}
