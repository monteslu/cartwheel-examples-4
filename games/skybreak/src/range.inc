// Continue the near bank out into talus, ribs and peaks. The first row
// shares its vertices with flank(). Keep the distant faces in the same
// sunlight and cloud shadow as the trail.
// Rasterize the upper envelope of the same longitudinal edges that
// form the mountain mesh. One lookup then shades every moving receiver.
static void castFace(int side, int end) {
  for (unsigned j = 0; j < RANGE_COLS && rangeSpan[j] <= 164; j++) {
    P a = section(side, -20)[j];
    for (int s = -19; s <= end; s++) {
      P b = section(side, s)[j];
      float u = 2 * rowOf(a), v = 2 * rowOf(b);
      float near = runOf(a), far = runOf(b);
      if (fabsf(v - u) < .0001f) {
        a = b;
        continue;
      }
      for (int i = (int)ceilf(fminf(u, v)); i <= fmaxf(u, v) && i < SUN_SAMPLES; i++) {
        if (i < 0)
          continue;
        float t = (i - u) / (v - u);
        float x = near + (far - near) * t;
        float h = a.y + (b.y - a.y) * t - x * risePerMetre;
        if (h > horizon[i].height)
          horizon[i] = (Skyline){h, x};
      }
      a = b;
    }
  }
}
static void castRidge(int end) {
  int side = sunward.x > 0 ? 1 : -1;
  for (int i = 0; i < SUN_SAMPLES; i++)
    horizon[i] = (Skyline){-1e6f, 0};
  castFace(side, end);
  if (route == CROWNLINE)
    castFace(-side, end);
}
// The same pasture value is used for both meshes on the seam at 9 m.
static void rangeVertex(P p, float field, float d, int side, int s) {
  float roll = .51f + .26f * sinf(.084f * p.y - .035f * p.z + .068f * p.x) +
               .17f * cosf(.26f * p.z + .12f * p.x) + .09f * sinf(.93f * p.y + .35f * p.z);
  float width = (side > 0 ? 31 : 10) * field;
  float sod = field * fminf(1, fmaxf(0, 1 - (d - 9) / (1 + width) + .53f * roll));
  if (route == CROWNLINE)
    sod = crownSod(s, side, d);
  Tint c = route == CATHEDRAL ? (Tint){1.28f, .38f, .16f}
           : route == ICEFALL ? (Tint){.85f, 1.43f, 1.98f}
                              : (Tint){.74f, .81f, .85f};
  vertex(p, lit(c, .55f + .78f * roll + .23f * sod), sod, 1);
  if (route == CROWNLINE)
    trailCoord[n - 1] = (t3_vec4){sod, 1, (s + 24) / 1536.f, .5f + side * d / 320.f};
}
static void treeLine(int end) {
  // On the wooded routes, let small stands take root on the less
  // exposed facets. Sample actual triangles to keep trunks on the slope.
  if (route < TIDEFALL || route == CROWNLINE) {
    material(PINE);
    seed = 81421 + route * 193;
    for (int side = -1; side <= 1; side += 2)
      for (int s = 0; s < end; s++) {
        for (int j = 1; rangeSpan[j] < 104; j++) {
          // A denser mesh should not create a denser forest.
          if (j > 4 && rnd() > 2.35f / (2.4f + .093f * rangeSpan[j]))
            continue;
          float d = rangeSpan[j];
          if (route == CROWNLINE &&
              (d > crownWidth(s, side) - 5 || d < 17 || onPath(s, side * d) || rnd() > .134f))
            continue;
          float stand = .48f * sinf(.164f * s + .21f * d + side) + .34f * cosf(.076f * s - .15f * d) +
                        .18f * cosf(.48f * s + .72f * d);
          if (stand < .19f || rnd() > .14f + stand * .5f)
            continue;
          int l = j + (side < 0), r = j + (side > 0);
          P a = section(side, s)[l], b = section(side, s)[r], c = section(side, s + 1)[l];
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
}
static void mountainRange(int end) {
  material(route == CROWNLINE ? PARK : ROCK);
  for (int side = -1; side <= 1; side += 2) {
    for (int s = -19; s <= end; s++) {
      P *a = section(side, s - 1), *b = section(side, s);
      float prev = pasture(s - 1, side), field = pasture(s, side);
      for (int j = 0; j < RANGE_COLS - 1; j++) {
        int l = j + (side < 0), r = j + (side > 0);
        rangeVertex(a[l], prev, rangeSpan[l], side, s - 1);
        rangeVertex(a[r], prev, rangeSpan[r], side, s - 1);
        rangeVertex(b[l], field, rangeSpan[l], side, s);
        rangeVertex(b[l], field, rangeSpan[l], side, s);
        rangeVertex(a[r], prev, rangeSpan[r], side, s - 1);
        rangeVertex(b[r], field, rangeSpan[r], side, s);
        if (route == CROWNLINE) {
          P smooth = unit(add(PT(0, 1, 0), lateral(crownAxis(s), .33f * side)));
          shadePatch(smooth, .85f);
        } else
          shadePatch(PT(-mountainSide() * .68f, .54f, -.48f), .77f);
      }
    }
  }
}
// A washout erodes the bench down into a ravine. Both lips and the margins
// meet the same vertices as the trail. The upper bank continues across it.
static void chute(float s, int col, float t) {
  int side = col < 0 ? -1 : 1, k = abs(col);
  int last = 4 + cuts(side);
  float width = margin(s, side);
  float x = k <= 4 ? k * width * .25f : side * shoulderX(s, side, k - 4, width);
  P p = k > last ? flank(s, side, k - last) : ground(s, side * x);
  float w = k <= last ? 1 : 1 - (k - last) / 6.f;
  float wall = fmaxf(0, 1 - t * t);
  float flute = .73f * sinf(4.36f * p.x + .51f * s) + .27f * cosf(3.58f * p.z + .88f * p.x);
  float depth = 34 * sqrtf(wall) * w * (1 + .15f * flute);
  if (route == CLOUDSPIRE || route == CROWNLINE || (route == VERTIGO && s < 150)) {
    // Soften the turf at the rim before dropping onto jointed stone.
    // Vary the shelf depth across the section, keeping both endpoints
    // and the outer seam fixed. Never extend the playable trail.
    float bed = .61f * sinf(1.56f * p.x - .73f * p.z) + .39f * cosf(.93f * p.x + .36f * p.z);
    float shelf = wall * (1 + (.34f * bed + .15f * flute) * (1 - wall));
    depth = 34 * w * shelf * shelf * (1 + .1f * bed + .047f * flute);
    float fracture = .36f * bed + .16f * flute + .11f * sinf(2.3f * depth + bed);
    p.z += w * fminf(depth, 1) * fracture;
  }
  if (route == CROWNLINE) {
    // This is pale, exposed bedrock. Erode sideways from the grass
    // towards the lip, leaving small fingers of turf between fractures.
    float scallop = tuftField(.66f * p.x, .81f * p.z);
    float fringe = turnProgress((last + 6 - k) * (.16f + .047f * scallop) + .25f * wall * (1 + flute) - .36f);
    if (k > last)
      depth *= fringe * fringe;
    depth *= .65f + .24f * tuftField(.071f * s, k * .09f);
    p.y -= depth;
    float sod = k > 3 ? turnProgress(1 - depth * (.58f + .21f * scallop)) : 0;
    if (k == last + 6)
      sod = pasture(s, side);
    float h = (1.12f + .23f * flute + .19f * scallop) / (1 + .064f * depth);
    Tint tone = {1.89f - .92f * sod, 1.68f - .61f * sod, 1.46f - .41f * sod};
    vertex(p, lit(tone, h), sod, 1);
    return;
  }
  p.y -= depth;
  vertex(p,
         lit(t3_color_hex(route == CATHEDRAL ? 0xda7343
                          : route == ICEFALL ? 0xb1deff
                                             : 0xaea59a),
             (.87f + .21f * flute) / (1 + .064f * depth)),
         (!bareRock() && k >= 4 && k < 14) ? fmaxf(0, 1 - depth * 1.35f) : 0, 1);
}
static void gullies(int end) {
  material(ROCK);
  for (int i = 45; i < end - 60; i += 45) {
    float half = gap(route, i / 45);
    if (!half)
      continue;
    bool softLip = route == CLOUDSPIRE || route == CROWNLINE || (route == VERTIGO && i < 150);
    float step = softLip ? .0625f : .25f;
    for (float s = i - half; s < i + half; s += step)
      for (int k = -10 - cuts(-1); k < 10 + cuts(1); k++) {
        float u = (s - i) / half, v = (s + step - i) / half;
        chute(s, k, u);
        chute(s, k + 1, u);
        chute(s + step, k, v);
        chute(s + step, k, v);
        chute(s, k + 1, u);
        chute(s + step, k + 1, v);
        shadePatch(PT(0, 1, 0), .87f);
      }
  }
}
