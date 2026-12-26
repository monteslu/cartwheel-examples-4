// Linear colour. The sun is fixed in the world, even through a switchback.
// Diffuse skylight survives in shadow and the grass supplies a small
// amount of green bounce to downward-facing surfaces.
typedef struct {
  P direction;
  Tint beam, sky;
} Daylight;
static const Daylight weather[ROUTES] = {
    {{.7f, .735f, 0}, {1.69f, 1.47f, 1.05f}, {.182f, .261f, .384f}},
    {{.79f, .52f, -.32f}, {1.8f, .88f, .43f}, {.31f, .31f, .47f}},
    {{-.53f, .83f, -.17f}, {1.08f, 1.06f, 1.02f}, {.36f, .44f, .55f}},
    {{-.57f, .81f, .13f}, {1.26f, 1.15f, .94f}, {.28f, .43f, .55f}},
    {{-.82f, .52f, -.24f}, {1.73f, .98f, .56f}, {.37f, .35f, .43f}},
    {{-.86f, .48f, -.17f}, {1.77f, .97f, .73f}, {.36f, .48f, .68f}},
};
static Daylight day;
// Cloudspire's sun crosses the ridge from the east. Project the silhouette
// along each section into y - x * tan(altitude). This coordinate stays
// constant on a light ray, including when a bike leaves the ground.
enum { SUN_SAMPLES = 12288 };
typedef struct {
  float height, caster;
} Skyline;
static Skyline horizon[SUN_SAMPLES];
static float ridgeLight(P p) {
  float u = 2 * (32 - p.z);
  if (route != CLOUDSPIRE || u < 0 || u >= SUN_SAMPLES - 1)
    return 1;
  int i = (int)u;
  Skyline a = horizon[i], b = horizon[i + 1];
  float t = u - i;
  float distance = a.caster + t * (b.caster - a.caster) - p.x;
  if (distance <= 0)
    return 1;
  float gap = p.y - p.x * day.direction.y / day.direction.x - (a.height + t * (b.height - a.height));
  // Penumbra broadens with separation between receiver and ridge.
  float k = fminf(1, fmaxf(0, .53f + gap / (1.3f + distance * .026f)));
  return k * k * (3 - 2 * k);
}
// On Cloudspire sunlight travels along X at constant Z. Bucket the
// near-field silhouettes by metre of Z, then trace the same rays for
// the fixed ground, streaming grass and moving bikes.
enum { SHADE_ROWS = 6144, SHADE_LINKS = 32768 };
typedef struct {
  P foot;
  float radius, height;
  int next;
} Caster;
static int covers[SHADE_ROWS], links;
static Caster occluder[SHADE_LINKS];
static void intercept(P base, float radius, float height) {
  if (route != CLOUDSPIRE)
    return;
  int a = (int)(32 - base.z - radius), b = (int)(32 - base.z + radius);
  for (int i = a; i <= b; i++) {
    if ((unsigned)i >= SHADE_ROWS)
      continue;
    if (links >= SHADE_LINKS - 1)
      CW_FATAL("Skybreak shade capacity exceeded");
    occluder[++links] = (Caster){base, radius, height, covers[i]};
    covers[i] = links;
  }
}
static float localLight(P p) {
  int row = (int)(32 - p.z);
  if ((unsigned)row >= SHADE_ROWS)
    return 1;
  float visibility = 1;
  for (int i = covers[row]; i; i = occluder[i].next) {
    Caster c = occluder[i];
    float dx = c.foot.x - p.x;
    if (dx <= 0 || dx > 36)
      continue;
    float y = p.y + dx * day.direction.y / day.direction.x - c.foot.y;
    float z = fabsf(c.foot.z - p.z);
    if (c.height > 0) {
      float h = y / c.height;
      if (h < 0 || h > 1 || z > c.radius)
        continue;
      // Crown narrows towards the tip. Broken branch edges soften
      // into the penumbra with increasing distance from the tree.
      float edge =
          c.radius * (.97f - .86f * h) * (.87f + .11f * sinf(7 * y + c.foot.z) + .09f * cosf(13 * y - z));
      float soft = .12f + .018f * dx;
      float shade = fminf(1, fmaxf(0, .5f + (edge - z) / soft));
      visibility *= 1 - shade * (.67f + .16f * cosf(6 * y + 4 * z));
    } else {
      float d = z * z + .48f * y * y;
      visibility *= 1 - .85f * fmaxf(0, 1 - d / (c.radius * c.radius));
    }
  }
  return visibility;
}
static float cloudCover(P p) {
  // Project the same broken cloud layer onto rock, plants and both riders.
  float x = p.x - p.y * day.direction.x / day.direction.y;
  float z = p.z - p.y * day.direction.z / day.direction.y;
  float field = sinf(.051f * x + .037f * z) + .58f * cosf(.079f * z - .104f * x) +
                .23f * sinf(.171f * z + .13f * x + .9f * sinf(.31f * x));
  float open = fminf(1, fmaxf(0, .97f + field));
  float beam = open * open * (3 - 2 * open);
  if (route == CLOUDSPIRE)
    return localLight(p) * ridgeLight(p) * (.49f + .51f * beam);
  return .12f + .88f * beam;
}
static inline float dot(P a, P b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Tint irradiance(Tint c, float direct, float height) {
  float sky = .54f + .46f * height;
  float bounce = 1 - sky;
  return (Tint){c.r * (direct * day.beam.r + sky * day.sky.r + .15f * bounce),
                c.g * (direct * day.beam.g + sky * day.sky.g + .17f * bounce),
                c.b * (direct * day.beam.b + sky * day.sky.b + .11f * bounce)};
}
static Tint daylight(Tint c, P normal, float transmission) {
  return irradiance(c, transmission * fmaxf(0, dot(normal, day.direction)), normal.y);
}
// Thin blades transmit light when their back faces the sun.
// The warm edge fades along with the direct beam under the canopy.
static Tint leafLight(Tint base, P normal, float beam) {
  Tint c = daylight(base, normal, beam);
  float rim = beam * fmaxf(0, .52f - dot(normal, day.direction));
  c.r += base.r * rim * .72f;
  c.g += base.g * rim * .59f;
  c.b += base.b * rim * .17f;
  return c;
}
// Adjacent triangles share the average normal of their patch. Use its
// actual cut face on rock and a smoother bank normal across the dirt.
static void shadePatch(P smooth, float blend) {
  P *v = xyz + n - 6;
  P across = add(t3_vec3_sub(v[1], v[0]), t3_vec3_sub(v[5], v[2]));
  P down = add(t3_vec3_sub(v[2], v[0]), t3_vec3_sub(v[5], v[1]));
  P face = t3_vec3_normalize(cross(across, down));
  P normal = t3_vec3_normalize(add(mul(face, blend), mul(smooth, 1 - blend)));
  for (int i = 0; i < 6; ++i) {
    Tint *c = rgb + n - 6 + i;
    *c = daylight(*c, normal, cloudCover(v[i]));
  }
}
