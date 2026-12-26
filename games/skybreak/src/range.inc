// Continue the near bank out into talus, ribs and peaks. The first row
// shares its vertices with flank(). Keep the distant faces in the same
// sunlight and cloud shadow as the trail.
static void rangeVertex(P p) {
  float fold = .63f + .21f * sinf(.11f * p.y - .042f * p.z + .074f * p.x) +
               .15f * cosf(.31f * p.z + .14f * p.x) + .08f * sinf(1.1f * p.y + .33f * p.z);
  Tint c = t3_color_hex(route == CATHEDRAL ? 0xff8753 : route == ICEFALL ? 0xbfeaff : 0xc8c7bc);

  vertex(p, lit(c, fold + .28f), 0, 0);
}
// Project onto the two axes with the most area. This keeps the scale of
// the stone consistent even where a gully turns almost vertical.
static void rockUV(void) {
  for (int i = n - 6; i < n; i += 3) {
    P normal = cross(t3_vec3_sub(xyz[i + 1], xyz[i]), t3_vec3_sub(xyz[i + 2], xyz[i]));
    float x = fabsf(normal.x), y = fabsf(normal.y), z = fabsf(normal.z);
    for (int j = i; j < i + 3; j++) {
      P p = xyz[j];
      float u = x >= y && x >= z ? p.z : p.x;
      float v = y > x && y >= z ? p.z : p.y;
      uv[j] = (t3_vec2){u * .106f + v * .037f + .19f * sinf(.115f * v),
                        v * .107f - u * .032f + .23f * cosf(.18f * u)};
    }
  }
}
static void mountainRange(int end) {
  const float span[] = {9,  10.3f, 12,  14,  16.5f, 20,  24,  29,  35,  43,  53,
                        66, 83,    104, 131, 164,   204, 256, 320, 410, 540, 720};
  enum { N = sizeof span / sizeof span[0] };
  // On the wooded routes, let small stands take root on the less
  // exposed facets. Sample actual triangles to keep trunks on the slope.
  if (route < TIDEFALL) {
    material(PINE);
    seed = 81421 + route * 193;
    for (int side = -1; side <= 1; side += 2)
      for (int s = 0; s < end; s++) {
        for (int j = 1; j < 14; j++) {
          float d = span[j];
          float stand = .48f * sinf(.164f * s + .21f * d + side) + .34f * cosf(.076f * s - .15f * d) +
                        .18f * cosf(.48f * s + .72f * d);
          if (stand < .19f || rnd() > .14f + stand * .5f)
            continue;
          int l = j + (side < 0), r = j + (side > 0);
          P a = outcrop(s, side, span[l]), b = outcrop(s, side, span[r]), c = outcrop(s + 1, side, span[l]);
          P across = t3_vec3_sub(b, a), down = t3_vec3_sub(c, a);
          if (t3_vec3_normalize(cross(across, down)).y < .48f)
            continue;
          float t = rnd();
          P root = add(a, add(mul(across, t), mul(down, (1 - t) * rnd())));
          float h = (2.6f + 5.8f * rnd()) * (.8f + .57f * stand);
          pine(add(root, PT(0, -.14f * h, 0)), h);
        }
      }
  }
  material(ROCK);
  for (int side = -1; side <= 1; side += 2) {
    P rows[2][N];
    for (int s = -20; s <= end; s++) {
      P *a = rows[(s + 21) % 2], *b = rows[(s + 20) % 2];
      b[0] = seam[side > 0][s + LEAD_IN];
      for (int j = 1; j < N; j++)
        b[j] = outcrop(s, side, span[j]);
      if (s == -20)
        continue;
      for (int j = 0; j < N - 1; j++) {
        int l = j + (side < 0), r = j + (side > 0);
        P face = t3_vec3_normalize(cross(t3_vec3_sub(a[r], a[l]), t3_vec3_sub(b[l], a[l])));
        float moss =
            route >= CATHEDRAL ? 0 : fminf(1, fmaxf(0, (face.y - .45f) * 1.85f + .24f * cosf(.17f * a[l].z)));
        rangeVertex(a[l]);
        rangeVertex(a[r]);
        rangeVertex(b[l]);
        rangeVertex(b[l]);
        rangeVertex(a[r]);
        rangeVertex(b[r]);
        rockUV();
        shadePatch(PT(-mountainSide() * .68f, .54f, -.48f), .77f);
        for (int k = n - 6; k < n; k++) {
          rgb[k].r *= 1 - .29f * moss;
          rgb[k].g *= 1 + .12f * moss;
          rgb[k].b *= 1 - .58f * moss;
          float haze = .32f * span[j] / (span[j] + 165.f);
          rgb[k].r += .39f * haze;
          rgb[k].g += .51f * haze;
          rgb[k].b += .75f * haze;
        }
      }
    }
  }
}
// A washout erodes the bench down into a ravine. Both lips and the margins
// meet the same vertices as the trail. The upper bank continues across it.
static void chute(float s, int col, float t) {
  int side = col < 0 ? -1 : 1, k = abs(col);
  float rim = edge(route, s), width = margin(s, side);
  float x = k <= 4 ? k * width * .25f : width + (rim - width) * (k - 4) * .2f;
  P p = k > 9 ? flank(s, side, k - 9) : ground(s, side * x);
  float w = k <= 9 ? 1 : 1 - (k - 9) / 6.f;
  float wall = fmaxf(0, 1 - t * t);
  float flute = .73f * sinf(4.36f * p.x + .51f * s) + .27f * cosf(3.58f * p.z + .88f * p.x);
  float depth = 34 * sqrtf(wall) * w * (1 + .15f * flute);
  p.y -= depth;
  vertex(p,
         lit(t3_color_hex(route == CATHEDRAL ? 0xda7343
                          : route == ICEFALL ? 0xb1deff
                                             : 0xaea59a),
             (.87f + .21f * flute) / (1 + .064f * depth)),
         .12f * p.x + .065f * p.z, .105f * p.y - .031f * p.z);
}
static void gullies(int end) {
  material(ROCK);
  for (int i = 45; i < end - 60; i += 45) {
    float half = gap(route, i / 45);
    if (!half)
      continue;
    for (float s = i - half; s < i + half; s += .25f)
      for (int k = -15; k < 15; k++) {
        float u = (s - i) / half, v = (s + .25f - i) / half;
        chute(s, k, u);
        chute(s, k + 1, u);
        chute(s + .25f, k, v);
        chute(s + .25f, k, v);
        chute(s, k + 1, u);
        chute(s + .25f, k + 1, v);
        rockUV();
        shadePatch(PT(0, 1, 0), .87f);
      }
  }
}
