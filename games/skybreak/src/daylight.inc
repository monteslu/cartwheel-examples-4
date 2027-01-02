#include "crownlight.h"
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
    {{-.83f, .53f, -.31f}, {1.78f, 1.56f, 1.15f}, {.22f, .32f, .46f}},
    {{-.57f, .81f, .13f}, {1.26f, 1.15f, .94f}, {.28f, .43f, .55f}},
    {{-.82f, .52f, -.24f}, {1.73f, .98f, .56f}, {.37f, .35f, .43f}},
    {{-.86f, .48f, -.17f}, {1.77f, .97f, .73f}, {.36f, .48f, .68f}},
    {{CROWN_SUN_X, CROWN_SUN_Y, CROWN_SUN_Z}, {2.38f, 2.14f, 1.51f}, {.179f, .256f, .396f}},
};
static Daylight day;
static const Daylight evening = {
    {LOW_SUN_X, LOW_SUN_Y, LOW_SUN_Z}, {3.58f, 2.65f, 1.46f}, {.198f, .299f, .437f}};
static int lateLight = 1, lowCloud;
static bool builtForSunset;
static cw_res sunlight;
static const uint8_t *beamMap;
static void loadSunlight(void) {
  if (beamMap)
    return;
  sunlight = cw_res_load("sunlight.bin", CW_RES_BINARY);
  const cw_blob *blob = cw_res_blob(sunlight);
  if (!blob || blob->len != SHADOW_GRID * SHADOW_GRID)
    CW_FATAL("Skybreak sunlight map missing");
  beamMap = (const uint8_t *)blob->data;
}
// Trace the same ray back to the horizontal datum used when baking
// the sky. Each position receives the visibility of the solar disc
// from within that particular stand of grass or stretch of river.
static float eveningSun(float x, float z) {
  float step = SHADOW_GRID / SHADOW_METRES;
  float u = (x - SHADOW_CENTRE_X) * step + .5f * (SHADOW_GRID - 1);
  float v = (z - SHADOW_CENTRE_Z) * step + .5f * (SHADOW_GRID - 1);
  if (u < 0 || v < 0 || u >= SHADOW_GRID - 1 || v >= SHADOW_GRID - 1)
    return 1;
  int i = (int)u, j = (int)v;
  const uint8_t *s = beamMap + i + j * SHADOW_GRID;
  float a = s[0] + (u - i) * (s[1] - s[0]);
  float b = s[SHADOW_GRID] + (u - i) * (s[SHADOW_GRID + 1] - s[SHADOW_GRID]);
  return .075f + (.925f / 255) * (a + (v - j) * (b - a));
}
// Work in horizontal coordinates parallel and perpendicular to the
// incoming rays. The same silhouette follows either bike into the air,
// even on a course where the sun is almost behind the camera.
static P sunward;
static float risePerMetre, toValley;
static void setSun(void) {
  float length = hypotf(day.direction.x, day.direction.z);
  sunward = PT(day.direction.x / length, 0, day.direction.z / length);
  risePerMetre = day.direction.y / length;
  toValley = sunward.x > 0 ? 1 : -1;
}
static inline float rowOf(P p) {
  return (route == CROWNLINE ? 3660.f : 512.f) + toValley * (p.x * sunward.z - p.z * sunward.x);
}
static inline float runOf(P p) { return p.x * sunward.x + p.z * sunward.z; }
enum { SHADE_ROWS = 9216, SHADE_LINKS = 65536, SUN_SAMPLES = SHADE_ROWS * 2 };
typedef struct {
  float height, caster;
} Skyline;
static Skyline horizon[SUN_SAMPLES];
// On Crownline a ray can meet both sides of the horseshoe. A single
// highest point on that ray can be behind the rider. Keep the skyline
// looking sunward from each stretch of terrain, including the lower arc.
typedef struct {
  int start, stop, index;
} SlopeStrip;
static SlopeStrip rimStrip[SUN_SAMPLES];
static Skyline *rimLight;
static inline int sunColumn(float x) { return (int)floorf(x * .25f); }
static inline float stripLight(int row, int col, float x, float level) {
  SlopeStrip strip = rimStrip[row];
  col = col < strip.start ? strip.start : col;
  if (col >= strip.stop)
    return 1;
  Skyline edge = rimLight[strip.index + col - strip.start];
  float d = edge.caster - x;
  if (d <= 0)
    return 1;
  // Bias near contact so grass and wheels on the same crest do not
  // shadow themselves. Distant occluders have a wider penumbra.
  return turnProgress(.5f + (level - edge.height + .2f) / (.84f + d * .018f));
}
static float ridgeLight(P p) {
  float u = 2 * rowOf(p);
  if (u < 0 || u >= SUN_SAMPLES - 1)
    return 1;
  int i = (int)u;
  float t = u - i;
  float x = runOf(p);
  if (rimLight) {
    int col = sunColumn(x) + 1;
    float h = p.y - x * risePerMetre;
    float a = stripLight(i, col, x, h), b = stripLight(i + 1, col, x, h);
    return a + t * (b - a);
  }
  Skyline a = horizon[i], b = horizon[i + 1];
  float distance = a.caster + t * (b.caster - a.caster) - x;
  if (distance <= 0)
    return 1;
  float gap = p.y - x * risePerMetre - (a.height + t * (b.height - a.height));
  // Penumbra broadens with separation between receiver and ridge.
  float k = fminf(1, fmaxf(0, .53f + gap / (1.3f + distance * .026f)));
  return k * k * (3 - 2 * k);
}
// Bucket the trunks, boughs and stones by metre across the sun.
// The trail, grass and moving bikes sample the same direct light.
typedef struct {
  P foot;
  float radius, height;
  int next;
} Caster;
static int covers[SHADE_ROWS], links;
static Caster occluder[SHADE_LINKS];
static void intercept(P base, float radius, float height) {
  base = PT(runOf(base), base.y, rowOf(base));
  int a = (int)(base.z - radius), b = (int)(base.z + radius);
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
  p = PT(runOf(p), p.y, rowOf(p));
  int row = (int)p.z;
  if ((unsigned)row >= SHADE_ROWS)
    return 1;
  float visibility = 1;
  for (int i = covers[row]; i; i = occluder[i].next) {
    Caster c = occluder[i];
    float dx = c.foot.x - p.x;
    if (dx <= 0 || dx > 36)
      continue;
    float y = p.y + dx * risePerMetre - c.foot.y;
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
static float tuftField(float x, float y);
static float sunBreak(float x, float z) {
  if (builtForSunset)
    return eveningSun(x, z);
  float bank = tuftField(.0065f * x - .0019f * z, .0054f * z + .0029f * x);
  float mist = tuftField(.0197f * x + .53f * bank, .0142f * z - .45f * bank);
  float wisps = tuftField(.044f * z - .21f * mist, .048f * x - .13f * bank);
  float cover = turnProgress(1.04f + .93f * bank + .46f * mist + .21f * wisps);
  // An opening between two banks of cumulus over the high saddle.
  // Project the same scalloped edge onto either side of the divide.
  float cell = turnProgress(2.2f - .012f * fabsf(x - 12) - .009f * fabsf(z + 19));
  if (cell > 0) {
    float fringe = tuftField(.026f * x + 7.1f, .038f * z - .24f * bank);
    float drift = .59f * mist + .28f * wisps + .22f * fringe;
    float west = (54 - x + .28f * z) / 12 + drift;
    float north = (-z - 46 + .24f * (x - 39)) / 15 + drift;
    float clear = turnProgress(fmaxf(west, north) + .45f);
    cover += cell * (fmaxf(cover * .4f, clear) - cover);
  }
  return .127f + .873f * cover;
}
static float cloudCover(P p) {
  // Project the same broken cloud layer onto rock, plants and both riders.
  float x = p.x - p.y * day.direction.x / day.direction.y;
  float z = p.z - p.y * day.direction.z / day.direction.y;
  if (route == CROWNLINE) {
    // Broken cumulus leaves large pools of direct sun and ragged
    // penumbras at the same coordinates on the rider and the grass.
    return localLight(p) * ridgeLight(p) * sunBreak(x, z);
  }
  float field = sinf(.051f * x + .037f * z) + .58f * cosf(.079f * z - .104f * x) +
                .23f * sinf(.171f * z + .13f * x + .9f * sinf(.31f * x));
  float open = fminf(1, fmaxf(0, .97f + field));
  float beam = open * open * (3 - 2 * open);
  if (route == CLOUDSPIRE)
    return localLight(p) * ridgeLight(p) * (.49f + .51f * beam);
  return localLight(p) * ridgeLight(p) * (.12f + .88f * beam);
}
static inline float dot(P a, P b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Tint irradiance(Tint c, float direct, float height) {
  float sky = .54f + .46f * height;
  float bounce = 1 - sky;
  if (route == CROWNLINE) {
    // Saturated turf returns more green light to downward-facing
    // surfaces. The sky stays blue in the shadow of the headwall.
    return (Tint){c.r * (direct * day.beam.r + sky * day.sky.r + .081f * bounce),
                  c.g * (direct * day.beam.g + sky * day.sky.g + .154f * bounce),
                  c.b * (direct * day.beam.b + sky * day.sky.b + .087f * bounce)};
  }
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

static Tint blendSun(Tint a, Tint b, float t) {
  return (Tint){a.r + t * (b.r - a.r), a.g + t * (b.g - a.g), a.b + t * (b.b - a.b)};
}
