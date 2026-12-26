// Populate the turf triangles outside the rideable rim. The downhill shelf
// may be several metres wider than the path, or vanish at a sheer face.
static t3_mesh *meadow[PATCHES];
static void growBank(int id, int slot) {
  if (route >= CATHEDRAL)
    return;
  seed = 0x9f76c137u ^ (unsigned)id * 0x3a8a45dfu ^ (unsigned)route * 8971;
  material(PLAIN);
  for (int side = -1; side <= 1; side += 2)
    for (int f = 0; f < STRIP_ROWS; f++) {
      float s = id * METRES + f * .25f;
      if (voidAt(route, s + .125f))
        continue;
      int width = turfRows(s, side);
      for (int j = 0; j < width; j++) {
        P a = flank(s, side, j), b = flank(s, side, j + 1);
        P c = flank(s + .25f, side, j), d = flank(s + .25f, side, j + 1);
        if (side < 0) {
          P t = a;
          a = b;
          b = t;
          t = c;
          c = d;
          d = t;
        }
        P dx = t3_vec3_sub(b, a), ds = t3_vec3_sub(c, a);
        P normal = unit(add(unit(cross(dx, ds)), uphillNormal(s, incline(s))));
        P across = unit(dx);
        // Budget for both sides at the widest turf section. Even before
        // thinning, 24 rows x 150 tufts x 6 blades fit in the strip.
        int tufts = 35 - 4 * j;
        for (int i = 0; i < tufts && n <= MAXV - 30; i++) {
          float u = rnd(), v = rnd();
          P base = u + v < 1 ? add(a, add(mul(dx, u), mul(ds, v)))
                             : add(d, add(mul(t3_vec3_sub(c, d), 1 - u), mul(t3_vec3_sub(b, d), 1 - v)));
          float patch = .52f * sinf(.93f * base.x + 2.21f * base.z) +
                        .31f * cosf(5.7f * base.x - .85f * base.z) + .17f * sinf(8 * base.y + base.x);
          if (patch < -.28f && rnd() < .54f)
            continue;
          float height = (.072f + .175f * rnd()) * (1 + .53f * patch) * (1 + .18f * j);
          float wind = .47f * sinf(1.4f * s + base.x) + .38f * patch;
          Tint top = t3_color_hex(route == NARROWS ? 0xf5af47 : patch > .22f ? 0xb0b759 : 0x739442);
          Tint sun = daylight(lit(top, .71f + .48f * rnd()), normal, cloudCover(base));
          Tint root = lit(sun, .093f);
          base = add(base, mul(normal, -.021f));
          for (int k = 0; k < 6; k++) {
            float lean = rnd() - .5f;
            P foot = add(base, mul(across, lean * (.15f + .055f * j)));
            P tip = add(foot, mul(add(normal, add(mul(across, lean + wind), along(bearing(s), rnd() - .5f))),
                                  height * (.48f + .81f * rnd())));
            P half = mul(across, (.007f + .013f * rnd()) * (1 + .28f * j));
            vertex(add(foot, half), root, 0, 0);
            vertex(t3_vec3_sub(foot, half), root, 0, 0);
            vertex(tip, lit(sun, .65f + .75f * rnd()), 0, 0);
          }
        }
      }
    }
  int count = n;
  if (!meadow[slot]) {
    n = MAXV;
    meadow[slot] = (t3_mesh *)flush();
    meadow[slot]->base.frustum_culled = false;
  }
  t3_geometry *geo = meadow[slot]->geometry;
  geo->draw_count = count;
  meadow[slot]->base.visible = count > 0;
  t3_attribute *pos = geo->attributes[T3_ATTR_POSITION], *col = geo->attributes[T3_ATTR_COLOR];
  memcpy(pos->array, xyz, count * sizeof *xyz);
  memcpy(col->array, rgb, count * sizeof *rgb);
  pos->usage = col->usage = T3_DYNAMIC_DRAW;
  pos->version++;
  col->version++;
  n = 0;
}
