// The cut bank and the water side both meet the same crown as the
// asphalt. Finer steps at the shoulder leave room for the gravel drain.
static float rand2(int x, int y) {
  uint32_t w = (uint32_t)x * 0x82a92b9dU + (uint32_t)y * 0x19ee359dU;
  w = (w ^ (w >> 16)) * 0x7feb352dU;
  w = (w ^ (w >> 15)) * 0x846ca68bU;
  return (w ^ (w >> 16)) / 2147483648.f - 1;
}
static float terrain(float x, float y) {
  int i = (int)floorf(x), j = (int)floorf(y);
  float a = ease(x - i), b = ease(y - j);
  float m = rand2(i, j) * (1 - a) + rand2(i + 1, j) * a;
  float n = rand2(i, j + 1) * (1 - a) + rand2(i + 1, j + 1) * a;
  return m * (1 - b) + n * b;
}

// Two sheltered saddles hold pockets of deeper soil on the seaward
// flank. Leave a clear view of the water at the bridge and the cape.
static float woodland(float s) {
  return ease((s + 911) / 65) * ease((-681 - s) / 52) + ease((s + 421) / 37) * ease((-272 - s) / 47);
}
static float height(float s, float x) {
  float d = fmaxf(0, fabsf(x) - 4.3f);
  float base = surfaceHeight(s, x);
  float drain = -.038f * ease(d / .286f);
  float broad = terrain(s * .018f + 11, x * .061f);
  float scar = terrain(.153f * s + d * .41f, x * .286f - s * .079f);
  float gravel = .059f * terrain(.71f * s + x * .281f, x * 1.16f) + .028f * terrain(s * 2.567f, x * 2.71f);
  float slope = ease((d - .176f) / 1.412f);
  float ridge = terrain(s * .042f + d * .11f, x * .38f);
  if (x < 0) {
    float shoulder = 1.328f + .78f * terrain(.056f * s, .5f);
    float bench = terrain(s * .011f, .89f);
    float ledge = ease((d - shoulder) / 3.754f);
    float walls = ledge * (4.4f + 4 * bench + 3.7f * broad + .78f * scar);
    float slump = terrain(d * .024f - s * .008f, s * .021f) * .36f;
    float high = (.617f + .286f * broad + slump + .087f * ridge) * (1 - .734f * ease((d - 23) / 128));
    float near = drain + gravel * ease(d / .32f) + slope * (.31f * scar + .81f * ridge + high * d) + walls;
    if (d <= 23)
      return base + near;
    // Long folds run obliquely across the cape. Break their skyline
    // with tilted strata, narrow gullies and wind-cut crags at several
    // scales. Do not stretch the shoulder profile out over the summits.
    float along = s + 11.31f * terrain(s * .012f - 15, d * .018f);
    float shift = d + 5.28f * terrain(.027f * s, d * .041f + 9);
    float mass = terrain(along * .0092f, shift * .0166f);
    float axis = along * .0183f - shift * .0279f;
    float bed = terrain(axis, along * .0053f + shift * .019f);
    float gully = terrain(axis * 2.39f - .08f * bed, shift * .025f);
    float ridges = (.757f + .33f * mass + .163f * bed - .124f * fabsf(gully)) * d;
    float spine = 1 - .897f * ease((d - 33) / 134);
    float crags = terrain(along * .166f + shift * .037f, shift * .174f);
    float fault = terrain(s * .317f - d * .173f, .129f * shift);
    float cap = ridges * spine + 3.51f * crags + 1.83f * fault + .93f * scar + .51f * ridge;
    return base + near + (cap - near) * ease((d - 23) / 22);
  }
  // The last headland opens onto a level harbour. A cove and a rocky
  // spur break up the shoreline below the exposed sections.
  float cove = ease((s - 857) / 180);
  float spur = ease((s - 175) / 69) * ease((382 - s) / 55) + ease((s - 521) / 77) * ease((666 - s) / 61);
  float pitch = .085f + 2.21f * ease((d - 2) / 6) * (1 - .285f * cove - .71f * spur);
  float ridgeHeight = terrain(s * .0121f + 2, d * .048f) * (.82f + fminf(8, d * .39f));
  float fall = -d * (pitch + .211f * (1 + ridge)) - .28f * scar + ridgeHeight;
  float y = base + drain + gravel * ease(d / .318f) + slope * fall;
  if (s < -272) {
    float rock = woodland(s) * ease(d / 3.06f) * ease((104 - d) / 74);
    float shelf =
        base + drain + gravel + slope * (.427f * scar + 1.326f * ridge + (.153f + .291f * broad) * d);
    y += rock * (shelf - y);
  }
  // Retain a short submerged skirt so the sea cuts through triangles
  // instead of following the nearest rows of vertices down the cliff.
  if (s < -160 && d > 18) {
    float apron = ease((d - 18) / 31) * ease((-160 - s) / 27);
    apron *= 1 - .879f * woodland(s) * ease((82 - d) / 38);
    float vein = terrain(.061f * s - .079f * d, .047f * d);
    float chute = terrain(.014f * s + .0191f * d, .013f * d);
    float crown = terrain(s * .217f - d * .036f, .216f * d);
    float fault = terrain(.123f * s - .154f * d, .076f * d - .038f * s);
    y += apron * (11.2f * vein + 26.4f * chute + 4.7f * crown + 8.3f * fault);
  }
  return fmaxf(-156.f, y);
}

static const float profile[] = {
    0,      .146f,  .341f,   .589f,  .856f,  1.133f, 1.459f, 1.907f, 2.28f,  2.673f, 3.10f,
    3.68f,  4.39f,  5.16f,   6.01f,  6.87f,  7.91f,  9.2f,   10.61f, 12.7f,  15.2f,  17.4f,
    19.4f,  21.87f, 24.3f,   26.79f, 29.6f,  31.73f, 34.17f, 36.3f,  38.4f,  40.32f, 42.66f,
    45,     47.17f, 49.8f,   52.24f, 54.61f, 56.72f, 59.34f, 62.2f,  64.83f, 67.48f, 70.12f,
    72.66f, 75.39f, 78.2f,   80.61f, 83.46f, 86.1f,  89.35f, 92.3f,  95.8f,  99.1f,  102.01f,
    105.6f, 109.4f, 113.36f, 118.1f, 123,    129.1f, 136.4f, 145,    156,    168,    181};
enum { ROWS = SECTION * 2, COLS = sizeof profile / sizeof *profile };
static P shelf[ROWS + 1][COLS];
// Jointed rock juts into the breakers in long, uneven fingers. Each
// joint follows the same tilted bed down through the tidal line, even
// where the road bends away. Preserve the masonry at the bridge toes,
// the sheltered woodland floor, and the quay wall below the finish.
static float promontory(float s, float d, float y) {
  if (s >= 942 || s <= -942 || d < 1.554f)
    return 0;
  float taper = ease((942 - fabsf(s)) / 56);
  float span = ease((s - NEAR_BANK + 29) / 29) * ease((FAR_BANK + 33 - s) / 33);
  float plunge = grade(s) - y;
  float exposed = ease((plunge + .43f) / 8) * ease((d - 1.554f) / 5.864f);
  float shelf = ease((d - 2.16f) / 17.1f);
  float tall = ease((d - 13) / 39);
  float fault = terrain(s * .041f + .379f, y * .031f);
  float strike = s + .093f * y + fault * 1.34f;
  float head = terrain(.0214f * strike + 1.37f, .0083f * y);
  float groove = terrain(.0817f * strike - .0058f * y, .0131f * y);
  float spine = terrain(.194f * strike, .0219f * y);
  float seam = terrain(.416f * strike + .184f * fault, .057f * y);
  float grain = terrain(.873f * strike, .181f * y);
  float tooth = copysignf(sqrtf(fabsf(spine)), spine);
  float wash = ease((.543f + head + .517f * groove) * .813f);
  float erode = .283f * tooth + .159f * seam + .069f * grain;
  float ledge = (.739f * wash + .155f * groove + erode) * (3.839f + 9.416f * shelf);
  float cape = (16.38f * wash + 7.79f * groove + 3.29f * fault + 2.229f * spine) * tall;
  return taper * (1 - span) * exposed * (ledge + cape);
}
// Carve the shoulder out of folded stone. A tilted bed crosses the road
// at each gully. Shear on the cut face breaks its silhouette, while the
// first metre of the verge stays walkable and the asphalt seam stays put.
static P bankVertex(float station, int side, int j) {
  float d = profile[j], x = side * (4.3f + d);
  P p = at(station, x, 0);
  if (!j && station != floorf(station))
    return mul(add(at(station - .5f, x, 0), at(station + .5f, x, 0)), .5f);
  p.y = height(station, x);
  if (side > 0)
    p.x += promontory(station, d, p.y);
  if (d < .669f || d > 45 || p.y <= -138)
    return p;
  float bed = p.y * .421f - station * .064f + terrain(station * .034f, d * .073f);
  float bank = ease((d - .669f) / 3.41f);
  float tilt = terrain(station * .116f + bed * .168f, bed * .592f);
  float chisel = terrain(station * .761f, bed * 2.05f);
  float plate = terrain(station * .225f + bed * .493f, bed * 1.398f);
  float soft = 1 - .59f * ease((d - 6) / 32);
  float scale = bank * soft;
  float crack = copysignf(sqrtf(fabsf(plate)), plate);
  p.x += side * scale * (tilt * 1.02f + crack * .427f + chisel * .149f);
  p.y += scale * (tilt * .39f - crack * .194f + chisel * .288f);
  return p;
}
// Keep identical tangent and light samples on both copies of a sector
// boundary. A little ambient occlusion anchors the stone in deep gullies.
static P halo[2][COLS], slopeNormals[ROWS + 1][COLS];
static float skylight[ROWS + 1][COLS];
static void sampleNormal(int i, int j) {
  P a = shelf[i][j], b = shelf[i][j < COLS - 1 ? j + 1 : j], c = shelf[i][j ? j - 1 : j];
  P d = i ? shelf[i - 1][j] : halo[0][j], e = i < ROWS ? shelf[i + 1][j] : halo[1][j];
  P normal = unit(cross(t3_vec3_sub(b, c), t3_vec3_sub(e, d)));
  if (normal.y < 0)
    normal = mul(normal, -1);
  slopeNormals[i][j] = normal;
  P ridge = add(unit(t3_vec3_sub(d, a)), unit(t3_vec3_sub(e, a)));
  if (j && j < COLS - 1)
    ridge = add(ridge, add(unit(t3_vec3_sub(b, a)), unit(t3_vec3_sub(c, a))));
  skylight[i][j] = 1 - .483f * ease(dot(ridge, normal) * .745f);
}
// The same solid surface is used for shadows and for planting. Share
// every corner across the original triangles, including both sides
// of the diagonal, to make room for the upper course.
static void drawBank(const uint32_t *indices, int count);
static void banks(int first, int side) {
  for (int j = 0; j < COLS; j++) {
    halo[0][j] = bankVertex(first - .5f, side, j);
    halo[1][j] = bankVertex(first + SECTION + .5f, side, j);
    for (int i = 0; i <= ROWS; i++)
      shelf[i][j] = bankVertex(first + i * .5f, side, j);
  }
  for (int i = 0; i <= ROWS; i++)
    for (int j = 0; j < COLS; j++)
      sampleNormal(i, j);
  static uint32_t indices[ROWS * (COLS - 1) * 6];
  int count = 0;
  for (int i = 0; i < ROWS; i++)
    for (int j = 0; j < COLS - 1; j++) {
      if (shelf[i][j].y <= -138 && shelf[i + 1][j].y <= -138 && shelf[i][j + 1].y <= -138 &&
          shelf[i + 1][j + 1].y <= -138)
        continue;
      int a = i * COLS + j;
      const uint32_t corners[] = {a, a + 1, a + COLS + 1, a + COLS + 1, a + COLS, a};
      memcpy(indices + count, corners, sizeof corners);
      count += 6;
    }
  if (side > 0)
    for (int k = 0; k < count; k += 3) {
      P a = shelf[indices[k] / COLS][indices[k] % COLS];
      P b = shelf[indices[k + 1] / COLS][indices[k + 1] % COLS];
      P c = shelf[indices[k + 2] / COLS][indices[k + 2] % COLS];
      contour(a, b, c, true);
    }
  drawBank(indices, count);
}
// Follow the actual triangle under each root, including the diagonal.
static P footing(float station, float distance) {
  float u = fminf(ROWS - .0001f, fmaxf(0, station * 2));
  int i = (int)u, j = 0;
  u -= i;
  while (j + 2 < COLS && profile[j + 1] < distance)
    j++;
  float v = (distance - profile[j]) / (profile[j + 1] - profile[j]);
  P a = shelf[i][j], c = shelf[i + 1][j + 1];
  if (u > v)
    return add(add(mul(a, 1 - u), mul(c, v)), mul(shelf[i + 1][j], u - v));
  return add(add(mul(a, 1 - v), mul(c, u)), mul(shelf[i][j + 1], v - u));
}
static P slopeAcross(float t, float d, float radius) {
  P u = t3_vec3_sub(footing(t, d + radius), footing(t, fmaxf(.01f, d - radius)));
  P v = t3_vec3_sub(footing(t + radius, d), footing(t - radius, d));
  P N = unit(cross(u, v));
  return N.y < 0 ? mul(N, -1) : N;
}
static P groundNormal(float t, float d) { return slopeAcross(t, d, .368f); }
static void facet(P a, P b, P c, P centre, float d, float light) {
  P N = unit(cross(t3_vec3_sub(b, a), t3_vec3_sub(c, a)));
  if (dot(N, t3_vec3_sub(a, centre)) < 0)
    N = mul(N, -1);
  Tint m = {N.x, N.y, N.z};
  vertex(a, m, d, light);
  vertex(b, m, d, light);
  vertex(c, m, d, light);
}

// Both triangles sharing an edge see the same chipped mid-point.
static P flake(P a, P b, P centre) {
  P p = mul(add(a, b), .5f);
  float edge = terrain(p.x * 3.06f + p.y * 1.981f, p.z * 2.513f - p.y * 1.318f);
  return add(p, mul(t3_vec3_sub(p, centre), .147f * edge));
}
static void face(P a, P b, P c, P centre, float d, float light, bool slab) {
  if (!slab) {
    facet(a, b, c, centre, d, light);
    return;
  }
  P ab = flake(a, b, centre), bc = flake(b, c, centre), ca = flake(c, a, centre);
  facet(a, ab, ca, centre, d, light);
  facet(ab, b, bc, centre, d, light);
  facet(ca, bc, c, centre, d, light);
  facet(ab, bc, ca, centre, d, light);
}

// Fresh fractures run along bedding. Each exposed block has a broken
// front edge, chipped lip and an eroded crown. Smaller stones get fewer
// facets so the drain can carry a continuous wash of loose scree.
static void rock(P p, float size, float d) {
  bool chip = size < .084f, slab = size > .55f;
  int sides = chip ? 4 + (int)(rnd() * 3) : 7 + (int)(rnd() * 5);
  float phi = rnd() * 6.283f;
  float crush = (chip ? .47f : .64f) + rnd() * (slab ? .994f : .51f);
  float rise = (chip ? .27f : .412f) + rnd() * (slab ? .73f : .56f);
  float grade = .21f * terrain(p.z * .042f, p.x * .03f);
  float roll = .137f + .223f * terrain(p.x * .011f, p.z * .024f);
  float skew = .339f * (rnd() - .5f), shear = .251f * (rnd() - .5f);
  float stain = .814f + .192f * rnd(), broad = slab ? .668f : .729f;
  int count = chip ? 2 : 4;
  P rings[4][11];
  // Seat each slab in the bank across its entire width. This keeps
  // a small notch on a steep face from tipping a whole ledge upright.
  P N = chip ? PT(0, 1, 0) : groundNormal(shelf[0][0].z - p.z, d);
  if (slab) {
    P broad = slopeAcross(shelf[0][0].z - p.z, d, size * 1.163f);
    N = unit(add(mul(N, .251f), broad));
  }
  N = unit(add(N, PT(0, .109f, 0)));
  P U = unit(cross(N, PT(0, 0, 1))), V = cross(U, N);
  float narrow = 1;
  if (slab) {
    // A weathered overhang exposes only the outer cap. Leave a short
    // contact flange so overlapping beds merge into the same face.
    p = add(p, mul(N, -size * (.061f + .221f * (1 - N.y))));
    rise *= .729f + .271f * N.y;
    float strike = .294f + .489f * terrain(p.z * .063f, p.y * .098f);
    U = add(mul(U, cosf(strike)), mul(V, sinf(strike)));
    V = cross(U, N);
    narrow = .483f + .438f * N.y;
    roll *= .56f;
  }
  rise *= .319f + .626f * N.y;
  crush *= 1.492f - .458f * N.y;
  P centre = add(p, mul(N, size * rise * .21f));
  float lip = .091f + .239f * rnd();
  for (int k = 0; k < sides; k++) {
    float a = phi + (k + .353f * rnd()) * 6.283185f / sides;
    float x = cosf(a), z = sinf(a);
    float run = .679f + .319f * rnd();
    x = copysignf(powf(fabsf(x), broad), x) * run;
    z = copysignf(powf(fabsf(z), broad), z) * crush * run;
    float cut = rnd() * .349f;
    for (int j = 0; j < count; j++) {
      float r = !j ? .926f : chip ? .637f : j == 1 ? 1.013f : j == 2 ? .772f : .641f - lip;
      float h = !j ? -1.137f : chip ? .62f : j == 1 ? -.015f : j == 2 ? .781f : 1;
      h += rnd() * (j < 2 ? .147f : .067f) - cut;
      float u = narrow * x * (r + rnd() * .087f) + h * skew;
      float v = z * (r + rnd() * .083f) + h * shear;
      float y = h * rise + grade * u + roll * v;
      if (!j)
        y -= .427f * (1 - N.y);
      rings[j][k] = add(p, mul(add(add(mul(U, u), mul(N, y)), mul(V, v)), size));
    }
  }
  P peak = add(p, mul(add(add(mul(U, skew), mul(N, rise * .97f)), mul(V, shear)), size));
  for (int k = 0; k < sides; k++) {
    int next = (k + 1) % sides;
    for (int j = 1; j < count; j++) {
      float light = stain * (chip || j > 2 ? 1.f : j == 1 ? .683f : .894f);
      P a = rings[j - 1][k], b = rings[j - 1][next], c = rings[j][k], e = rings[j][next];
      face(a, b, c, centre, d, light, slab);
      face(b, c, e, centre, d, light, slab);
    }
    face(rings[count - 1][k], rings[count - 1][next], peak, centre, d, stain, slab);
  }
}

// Keep large outcrops away from the rolling line. The entire chain
// shares a metamorphic strike but the exposed strata fracture independently.
static void outcrops(int first) {
  unsigned before = seed;
  seed = 0xcc763739u + (unsigned)first * 138101u;
  for (int g = 0; g < 12; g++) {
    float t = SECTION * rnd(), d = 1.82f + 5.963f * rnd();
    float cut = footing(t, d + .529f).y - footing(t, d - .529f).y;
    if (cut < .684f && rnd() < .71f)
      continue;
    float size = .716f + 1.868f * rnd();
    int blocks = 2 + (int)(rnd() * 3);
    for (int i = 0; i < blocks; i++) {
      float x = d + .287f * size * (rnd() - .5f);
      float s = t + (i - (blocks - 1) * .5f) * size * (.51f + rnd() * .3f);
      if (s < 0 || s >= SECTION)
        continue;
      P a = footing(s, x);
      float room = road(-a.z) - a.x - 4.313f;
      float width = fminf(.5f * room, size * (.691f + .481f * rnd()));
      if (width > .318f)
        rock(a, width, x);
    }
  }
  seed = before;
}
// More resistant sheets break up the seaward face into overlapping
// ledges. Use the deformed surface for every contact, including the
// submerged toe. The same bedding also catches small falls of scree.
static void cliffs(int first) {
  unsigned before = seed;
  seed = 0xde363fc5u + (unsigned)first * 652367u;
  for (int g = 0; g < 24; g++) {
    float t = rnd() * SECTION;
    float d = 3.714f + 39.6f * rnd() * rnd();
    P p = footing(t, d);
    if (p.y < -139.f || p.y > grade(first + t) - 1.139f)
      continue;
    float mass = terrain(p.z * .071f, p.y * .079f) + .416f * terrain(p.y * .267f, p.x * .221f);
    if (mass < -.389f)
      continue;
    float size = (.373f + 1.624f * rnd()) * (1 + ease(d / 12) * 2.446f);
    int count = 2 + (int)(5 * rnd());
    float rake = .218f + .316f * terrain(p.z * .073f, p.x * .041f);
    for (int k = 0; k < count; k++) {
      float dz = (rnd() - .5f) * size * 3.754f;
      float f = t + dz;
      float offset = d + dz * rake + .927f * size * (rnd() - .5f);
      if (offset < 2.91f || f < 0 || f >= SECTION)
        continue;
      P root = footing(f, offset);
      float free = fminf(root.x - road(-root.z) - 4.37f, grade(-root.z) - root.y + .56f);
      float scale = fminf(free * .435f, size * (k ? .213f + .732f * rnd() : 1));
      if (scale > .27f && root.y > -142.f)
        rock(root, scale, offset);
    }
  }
  seed = before;
}
#include "forest.inc"
static void crag(int first, int side) {
  material(GRASS);
  banks(first, side);
  if (side < 0)
    outcrops(first);
  else
    cliffs(first);
  int groups = side < 0 ? 11 : 5;
  for (int g = 0; g < groups; g++) {
    float t = rnd() * SECTION, d = .814f + 4.55f * rnd() * rnd();
    float size = (.113f + 1.165f * rnd()) * ease((d - .451f) / 1.95f);
    if (size < .026f)
      continue;
    int count = 3 + (int)(9 * rnd());
    for (int k = 0; k < count; k++) {
      float dist = fmaxf(.484f, d + (rnd() - .5f) * size * 2.52f);
      P p = footing(t + size * 3.1f * (rnd() - .5f), dist);
      float r = fminf(.573f * dist, size * (k ? .077f + .515f * rnd() : 1));
      if (r > .016f)
        rock(p, r, dist);
    }
  }
  for (int i = 0; i < 78; i++) {
    float s = SECTION * rnd(), d = .049f + .54f * rnd();
    float size = .009f + .043f * rnd() * rnd();
    rock(footing(s, d), size, d + .72f);
  }
  forest(first, side);
  material(FLORA);
  for (int i = 0; i < (side < 0 ? 37 : 19); i++) {
    float t = SECTION * rnd(), d = 11.92f + 31 * rnd() * rnd();
    if (side > 0)
      d += 6;
    P p = footing(t, d);
    float growth = terrain((first + t) * .036f, d * .113f) + .43f * terrain((first + t) * .084f, d * .39f);
    if (groundNormal(t, d).y < .327f || growth < -.23f || p.y < -126 ||
        (side > 0 && p.y < grade(first + t) - 8))
      continue;
    float size = (4.6f + 11.7f * rnd()) * (.876f + .36f * growth);
    if (side > 0)
      size *= .71f;
    ridgeFir(p, size, d < 27);
  }
  if (side > 0)
    return;
  // Small, irregular stands reach up the gullies. Exposed stone
  // buttresses split the treeline instead of following a flat band.
  unsigned previous = seed;
  seed = 0x179ae43fu + (unsigned)first * 98021u;
  for (int i = 0; i < 149; i++) {
    float t = rnd() * SECTION, d = 29.7f + 78.3f * rnd();
    P p = footing(t, d);
    float altitude = p.y - grade(first + t);
    float stand = terrain(p.x * .032f, p.z * .039f) + .63f * terrain(p.x * .121f, p.z * .133f);
    float wind = ease((altitude - 38.f - 11.76f * stand) / 21);
    if (stand < -.36f || rnd() < .814f * wind || groundNormal(t, d).y < .29f)
      continue;
    float size = (3.2f + 8.7f * rnd()) * (1 - .464f * wind) * (.97f + .19f * stand);
    ridgeFir(p, size, false);
  }
  seed = previous;
}
