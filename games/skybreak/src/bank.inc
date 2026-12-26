// Populate the turf triangles outside the rideable rim. The downhill shelf
// may be several metres wider than the path, or vanish at a sheer face.
static t3_mesh *meadow[PATCHES];
// Interpolate independent ground samples so clumps have ragged edges
// without forming parallel bands along the hillside.
static float tuftValue(int x, int y) {
  unsigned k = (unsigned)x * 0x781e2537u + (unsigned)y * 0x9e3779b9u;
  k = (k ^ (k >> 16)) * 0x7feb352du;
  k = (k ^ (k >> 15)) * 0x846ca68bu;
  return (k >> 8) * (1.f / 8388608.f) - 1;
}
static float tuftField(float x, float y) {
  int a = floorf(x), b = floorf(y);
  float u = turnProgress(x - a), v = turnProgress(y - b);
  float lo = (1 - u) * tuftValue(a, b) + u * tuftValue(a + 1, b);
  float hi = (1 - u) * tuftValue(a, b + 1) + u * tuftValue(a + 1, b + 1);
  return lo + v * (hi - lo);
}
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
        P tangent = unit(cross(normal, across));
        // Budget for both sides at the widest turf section. Even before
        // thinning, 24 rows x 165 tufts x 6 blades fit in the strip.
        int tufts = 30 - j;
        for (int i = 0; i < tufts && n <= MAXV - 30; i++) {
          float u = rnd(), v = rnd();
          P base = u + v < 1 ? add(a, add(mul(dx, u), mul(ds, v)))
                             : add(d, add(mul(t3_vec3_sub(c, d), 1 - u), mul(t3_vec3_sub(b, d), 1 - v)));
          float patch = .86f * tuftField(.81f * base.x + .47f * base.z, .78f * base.z - .57f * base.x) +
                        .44f * tuftField(3.4f * base.x, 2.9f * base.z - .31f * base.y);
          if (patch < -.28f && rnd() < .54f)
            continue;
          float height = (.072f + .175f * rnd()) * (1 + .53f * patch) * (1 + .12f * j);
          float wind = .36f * sinf(1.4f * s + base.x) + .53f * patch;
          Tint top = t3_color_hex(route == NARROWS ? 0xf5af47 : patch > .22f ? 0xb0b759 : 0x739442);
          Tint sun = leafLight(lit(top, (.71f + .48f * rnd()) / (1 + .14f * j)), normal, cloudCover(base));
          Tint root = lit(sun, .093f);
          base = add(base, mul(normal, -.021f));
          for (int k = 0; k < 6; k++) {
            float lean = rnd() - .5f;
            P foot = add(base, mul(across, lean * (.15f + .055f * j)));
            P tip = add(foot, mul(add(normal, add(mul(across, lean + wind), along(bearing(s), rnd() - .5f))),
                                  height * (.48f + .81f * rnd())));
            // Fans stay visible even looking straight along a contour.
            float twist = (rnd() - .5f) * 3.14f;
            P widthDir = add(mul(across, cosf(twist)), mul(tangent, sinf(twist)));
            P half = mul(widthDir, (.0045f + .009f * rnd()) * (1 + .15f * j));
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
