// Angular stone fragments share a local fracture direction. The buried
// skirt seats the stones in the slope while the upper planes catch sun.
static void stoneFace(P a, P b, P c, Tint base, float beam, P outward) {
  P normal = t3_vec3_normalize(cross(t3_vec3_sub(b, a), t3_vec3_sub(c, a)));
  if (dot(normal, outward) < 0)
    normal = mul(normal, -1);
  Tint tint = daylight(base, normal, beam);
  // Finer mineral structure, continuous round each face of the block.
  vertex(a, tint, 0, 4.7f);
  vertex(b, tint, 0, 4.7f);
  vertex(c, tint, 0, 4.7f);
}
// Chips, broken strata and weathering along the joint faces on rocks
// large enough to read from the bike. Light each corner with a blend
// of the local facet and the adjoining planes. The buried skirt is
// darker where small fragments collect and moss takes hold.
typedef struct {
  P point, normal;
  float tone, moss;
} BlockEdge;
static void stoneCorner(BlockEdge p, P face, Tint stone, float beam) {
  P nrm = t3_vec3_normalize(add(mul(p.normal, .64f), mul(face, .36f)));
  Tint color = daylight(lit(stone, p.tone), nrm, beam);
  vertex(p.point, color, p.moss, 4.7f);
}
static void fragmentFace(BlockEdge a, BlockEdge b, BlockEdge c, Tint stone, float beam) {
  P face = t3_vec3_normalize(cross(t3_vec3_sub(b.point, a.point), t3_vec3_sub(c.point, a.point)));
  if (dot(face, add(a.normal, b.normal)) < 0)
    face = mul(face, -1);
  stoneCorner(a, face, stone, beam);
  stoneCorner(b, face, stone, beam);
  stoneCorner(c, face, stone, beam);
}
static void crackedStone(P root, P normal, P u, P v, float width, float height, float r, int count, P *lower,
                         P *upper, Tint hue, float beam, float embedded) {
  enum { CUTS = 4, MAX_ARMS = 24 };
  BlockEdge ring[CUTS + 1][MAX_ARMS];
  int split = r > .3f ? 3 : 2, arms = count * split;
  // Keep nearby seams in the grain roughly parallel across a single
  // piece. Shear each course differently on opposite sides of the fault.
  float pitch = rnd() * .37f - .185f, tilt = .26f * rnd() - .13f;
  float fracture = .64f * rnd() - .32f, sharp = .56f + .27f * rnd();
  float damp = bareRock() ? 0 : .55f * turnProgress(.7f + tuftField(root.x * .3f, root.z * .4f));
  P peak = add(root, mul(normal, r * height));
  P shift = add(mul(u, r * .39f * (rnd() - .5f)), mul(v, r * .35f * width * (rnd() - .5f)));
  for (int i = 0; i < arms; i++) {
    int a = i / split, b = (a + 1) % count;
    float ratio = (i % split) / (float)split;
    P lo = add(mul(lower[a], 1 - ratio), mul(lower[b], ratio));
    P hi = add(mul(upper[a], 1 - ratio), mul(upper[b], ratio));
    P edge = t3_vec3_sub(lo, root);
    edge = t3_vec3_sub(edge, mul(normal, dot(edge, normal)));
    P top = t3_vec3_sub(hi, root);
    float lip = dot(top, normal);
    top = t3_vec3_sub(top, mul(normal, lip));
    float surface = .5f + .5f * lip / (r * height);
    float extent = .53f + .3f * rnd();
    float wind = .52f + .41f * rnd();
    for (int k = 0; k <= CUTS; k++) {
      float t = k * .25f;
      float l = k == 0 ? 1.04f : k == 1 ? .96f : k == 2 ? .43f : k == 3 ? .131f : 0;
      float h = k == 0 ? 0 : k == 1 ? .045f : k == 2 ? .72f : k == 3 ? 1.03f : .54f;
      P delta = add(add(mul(edge, l), mul(top, h)), mul(shift, t * t));
      float across = dot(delta, u) / r, along = dot(delta, v) / r;
      float joint = across + .31f * along - t * .26f - fracture;
      float seam = 1 / (1 + 71 * joint * joint);
      float lift = k == 0   ? -.53f / height
                   : k == 1 ? .11f
                   : k == 2 ? sharp * surface * .72f
                   : k == 3 ? surface * .91f
                            : .9f;
      float chip = (rnd() - .5f) * (.16f - .11f * t) - .11f * seam;
      float rise = lift + t * (pitch * across + tilt * along) + chip * .81f;
      P p = add(root, add(mul(delta, 1 + chip), mul(normal, r * height * rise)));
      if (!k && embedded > 0)
        p = add(p, mul(normal, -embedded));
      float occlusion = turnProgress((rise + .17f) * 1.34f);
      float shade = (.37f + .7f * occlusion) * (1 - .39f * seam) * (.93f + .2f * rnd());
      float moss = damp * turnProgress(1.26f - lift - .4f * wind + .56f * (extent - .5f));
      ring[k][i] = (BlockEdge){p, normal, shade, moss};
    }
  }
  P cap = add(peak, shift);
  for (int k = 0; k <= CUTS; k++) {
    for (int i = 0; i < arms; i++) {
      P p = ring[k][(i + arms - 1) % arms].point, q = ring[k][(i + 1) % arms].point;
      P a = ring[k - (k > 0)][i].point, b = k < CUTS ? ring[k + 1][i].point : cap;
      P out = t3_vec3_normalize(cross(t3_vec3_sub(q, p), t3_vec3_sub(b, a)));
      ring[k][i].normal = out;
    }
  }
  for (int i = 0; i < arms; i++) {
    int j = (i + 1) % arms;
    for (int k = 0; k < CUTS; k++) {
      fragmentFace(ring[k][i], ring[k][j], ring[k + 1][i], hue, beam);
      fragmentFace(ring[k + 1][i], ring[k][j], ring[k + 1][j], hue, beam);
    }
    fragmentFace(ring[CUTS][i], ring[CUTS][j], (BlockEdge){cap, normal, 1.13f, 0}, hue, beam);
  }
}
// Let a fractured sill continue down into the gouged stream bed.
static void rootedBlock(P root, P normal, P across, float r, float angle, float embedded) {
  P along = cross(normal, across);
  P u = add(mul(across, cosf(angle)), mul(along, sinf(angle)));
  P v = cross(normal, u);
  float width = .43f + .51f * rnd(), height = .32f + .64f * rnd();
  P lip = add(root, mul(normal, r * height));
  int count = 5 + (int)(rnd() * 4);
  P lower[8], upper[8];
  float beam = cloudCover(lip);
  intercept(add(root, mul(normal, .34f * r * height)), r, 0);
  Tint hue = t3_color_hex(route == ICEFALL ? 0xb2daee : route == CATHEDRAL ? 0xf89e6c : 0xc9c4b2);
  hue = lit(hue, .74f + .61f * rnd());
  for (int i = 0; i < count; i++) {
    float a = (i + .34f * rnd()) * 6.2831853f / count;
    P radial = add(mul(u, cosf(a)), mul(v, width * sinf(a)));
    lower[i] = add(add(root, mul(radial, r * (.88f + .38f * rnd()))), mul(normal, -.46f * r - embedded));
    upper[i] = add(add(lip, mul(radial, r * (.44f + .38f * rnd()))),
                   mul(normal, -r * height * (.13f + .48f * rnd())));
  }
  if (r > .138f) {
    // Weathering does not move any of the following stones.
    unsigned previous = seed;
    crackedStone(root, normal, u, v, width, height, r, count, lower, upper, hue, beam, embedded);
    seed = previous;
    return;
  }
  for (int i = 0; i < count; i++) {
    int j = (i + 1) % count;
    P radial = t3_vec3_sub(upper[i], lip);
    stoneFace(lower[i], lower[j], upper[i], lit(hue, .56f), beam, radial);
    stoneFace(upper[i], lower[j], upper[j], lit(hue, .81f), beam, radial);
    stoneFace(upper[i], upper[j], lip, hue, beam, normal);
  }
}
static void slab(P root, P normal, P across, float r, float angle) {
  rootedBlock(root, normal, across, r, angle, 0);
}
// Seat each block on a specific triangle of bankStrip. A centre on
// an interpolated contour would float over concave bends in the bank.
static P bankBlock(float t, int side, float row, P *tangent, P *normal) {
  float s = .25f * floorf(4 * t);
  int j = (int)row;
  int l = j + (side < 0), r = j + (side > 0);
  P a = flank(s, side, l), b = flank(s, side, r);
  P c = flank(s + .25f, side, l), d = flank(s + .25f, side, r);
  float u = side * (row - l), v = (t - s) * 4;
  bool lower = u + v <= 1;
  P dx = lower ? t3_vec3_sub(b, a) : t3_vec3_sub(d, c);
  P ds = lower ? t3_vec3_sub(c, a) : t3_vec3_sub(d, b);
  *normal = unit(cross(dx, ds));
  *tangent = unit(dx);
  return add(lower ? a : d, add(mul(dx, lower ? u : u - 1), mul(ds, lower ? v : v - 1)));
}
// The playable shelf runs all the way up the bank. Only small
// fragments remain inside it, where a wheel can roll over them.
static void scree(int end) {
  material(ROCK);
  seed = 0xfa819bc1u + 539 * route;
  for (float s = 1.25f; s < end - 4; s += 1.1f + 4.1f * rnd()) {
    int side = rnd() < .72f ? mountainSide() : -mountainSide();
    float strike = .48f * sinf(s * .13f + side) + .4f * (rnd() - .5f);
    float r = .19f + .67f * rnd() * rnd();
    float offset = .18f + rnd() * .95f;
    int count = 3 + (int)(9 * rnd());
    for (int j = 0; j < count; j++) {
      float f = j / (float)count;
      float t = s + f * (1.1f + 2.7f * rnd());
      if (washout(t) || edge(route, t) < 1.67f)
        continue;
      float radius = r * (1 - .9f * f) * (.64f + .61f * rnd());
      float x = side * (1.25f + radius + offset + .73f * f * (rnd() - .5f));
      if (fabsf(x) < 1.19f + radius)
        continue;
      P root;
      P tangent = lateral(bearing(t), 1);
      P normal = uphillNormal(t, incline(t));
      float reach = shoulder(t, side);
      if (radius > .058f || fabsf(x) > reach) {
        // Larger fractures sit farther into the slope. Clusters fan
        // out across several rings, with the fine end facing the edge.
        float depth = .89f + 1.76f * radius + 1.06f * offset + rnd() * (1.12f + .31f * f);
        root = bankBlock(t, side, fminf(5.94f, depth), &tangent, &normal);
        root = add(root, mul(normal, -.067f * radius));
      } else {
        root = ground(t, x);
        P across = t3_vec3_sub(ground(t, x + .08f), ground(t, x - .08f));
        normal = unit(cross(across, t3_vec3_sub(ground(t + .12f, x), ground(t - .12f, x))));
        tangent = unit(across);
      }
      slab(root, normal, tangent, radius, strike + .37f * (rnd() - .5f));
    }
  }
}
