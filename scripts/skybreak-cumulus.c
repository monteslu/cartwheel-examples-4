// Integrate a sunlit cloud layer for the distant sky in Crownline.
// cc -std=c11 -O3 -fopenmp -fno-math-errno scripts/skybreak-cumulus.c -lm -lpng -o /tmp/cumulus
// OMP_NUM_THREADS=6 /tmp/cumulus games/skybreak/assets/cumulus.png
// The channels store the line integrals of density, direct sunlight
// and skylight. The shader supplies extinction and the scattering colours.
#include "../games/skybreak/src/crownlight.h"
#include <math.h>
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { W = 8192, H = 1280, N = 128, MASK = N - 1 };
static const float tau = 6.28318530718f;
static float lattice[N][N][N];
static uint8_t result[H][W][4];
static uint32_t state = 0xb393c273u;
static float pick(void) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return (state >> 8) / 16777216.f;
}
static float mix(float a, float b, float t) { return a + t * (b - a); }
static float smooth(float t) { return t * t * (3 - 2 * t); }
static float saturate(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static float sampleXY(int z, int j, int i, float v, float u) {
  const float *a = lattice[z & MASK][j & MASK];
  const float *b = lattice[z & MASK][(j + 1) & MASK];
  return mix(mix(a[i & MASK], a[(i + 1) & MASK], u), mix(b[i & MASK], b[(i + 1) & MASK], u), v);
}
static float field(float x, float y, float z) {
  int i = floorf(x), j = floorf(y), k = floorf(z);
  float u = smooth(x - i), v = smooth(y - j), w = smooth(z - k);
  return mix(sampleXY(k, j, i, v, u), sampleXY(k + 1, j, i, v, u), w);
}
// A single three-dimensional cloud field over the valley. One unit
// is the height of the cloud base above the summit. A moist band
// arrives from the west, with clearings and higher towers where the
// air is rising. Small-scale turbulence moves with the same flow.

#ifdef SKYBREAK_LOW_SUN
// A second air mass with a more broken base and steeper turrets.
static const float eastShift = 1.385462f, southShift = -.285670f;
#else
static const float eastShift = 1.098f, southShift = -.482f;
#endif
static float water(float x, float y, float z, int octaves) {
  float u = .784f * x - .257f * z, v = .824f * z + .284f * x;
  float swell = field(u * .48f, 4.68f, v * .23f);
  float air = field(u * 2.37f + swell, 11.24f, v * 1.78f - swell);
  float roll = field(5.72f * u, 23.17f, 4.35f * v);
  float lift = .87f * air + .42f * roll + .71f * swell;
  float base = y - .983f - .017f * roll - .034f * swell;
  // Below the lifted condensation level only a few scuds survive.
  float shelf = fmaxf(0, -base);
#ifdef SKYBREAK_LOW_SUN
  float a = lift - .782f - 2.49f * base - 32.1f * shelf;
#else
  float a = lift - .687f - 2.736f * base - 23.7f * shelf;
#endif
  if (a < -.56f)
    return 0;
  // Curl and stretch the edges of each rising cell. Use the same
  // silhouette for illumination, integrating out the finer octaves.
  float s = 6.02f * (x - .42f * base) + .44f * roll;
  float t = 7.24f * y + .51f * swell;
  float r = 5.63f * (z + .17f * base) + .66f * air;
#ifdef SKYBREAK_LOW_SUN
  s += .28f*field(s*.82f,t*.96f,r);
  r += .39f*field(t*.83f,r+3,s-.25f);
  t += .23f*field(r,s,t);
#endif
  float bulk = field(s, t, r);
  a += .465f * bulk;
  if (a < -.37f)
    return 0;
  float curl = field(t + 4.7f, r + .7f, s);
  float k = .36f;
  for (int i = 0; i < octaves; ++i) {
    float w = s;
    s = t * 2.134f + .31f * curl;
    t = r * 2.057f - .45f * bulk;
    r = w * 2.118f + .3f * curl;
    float f = field(s, t, r);
    a += k * (.275f - fabsf(f));
    curl += k * f;
    k *= .62f;
  }
  return smooth(saturate((a + .041f) * 3.83f)) * saturate((base + .026f) * 42);
}

// Follow the light into the updraft with a short, expanding cone.
// The fine steps shape the silver edges. The broad final ones pick
// up shadows from neighbouring towers and the bluish light below.
static void illumination(float x, float y, float z, float *direct, float *ambient) {
  float dx = CROWN_SUN_X / CROWN_SUN_Y, dz = CROWN_SUN_Z / CROWN_SUN_Y;
  float beam = 0, sky = 0, step = .009f, h = 0;
  for (int k = 0; k < 8; ++k) {
    float d = h + .5f * step;
    if (d + y > 2)
      break;
    beam += step * water(x + dx * d, y + d, z + dz * d, k < 4 ? 3 : 1);
    if (k & 1)
      sky += step * water(x, y + d, z, 1);
    h += step;
    step *= 1.69f;
  }
  // A broader lobe approximates multiple scattering on the dark
  // side of the terminator.
#ifdef SKYBREAK_LOW_SUN
  // At this angle the light travels about three times as far across
  // the cloud as it climbs vertically through its base.
  *direct = .762f*expf(-89*beam)+.238f*expf(-9.2f*beam);
#else
  *direct = .79f * expf(-49 * beam) + .21f * expf(-7.1f * beam);
#endif
  *ambient = .26f + .74f * expf(-12.7f * sky);
}

static void weather(void) {
#pragma omp parallel for schedule(dynamic)
  for (int j = 0; j < H; j++) {
    float angle = tau * (H - j - .5f) / W;
    if (angle < .016f)
      continue;
    float slope = 1 / tanf(angle), path = 1 / sinf(angle);
    int n = (int)fminf(544, 188 + 74 * path);
    float stride = .792f / n;
    float step = stride * path;
    float fade = smooth(saturate((angle - .016f) * 19)) * smooth(saturate((.968f - angle) * 3.7f));
    int octaves = angle > .18f ? 5 : angle > .075f ? 4 : 2;
    for (int i = 0; i < W; ++i) {
      float a = tau * ((i + .5f) / W - .5f);
      float x = slope * sinf(a), z = -slope * cosf(a);
      float light = 0, sky = 0, trans = 1;
      for (int k = 0; k < n && trans > .003f; ++k) {
        float h = .925f + (k + .5f) * stride;
        // Offset this weather system relative to the summit.
        float east = x * h + eastShift, south = z * h + southShift;
        float f = water(east, h, south, octaves);
        if (f == 0)
          continue;
        float sun, blue;
        illumination(east, h, south, &sun, &blue);
        float opacity = 1 - expf(-f * step * 43);
        light += trans * opacity * sun;
        sky += trans * opacity * blue;
        trans *= 1 - opacity;
      }
      uint8_t *p = result[j][i];
      float alpha = (1 - trans) * fade;
      p[0] = (uint8_t)roundf(255 * alpha + (1 - alpha) * p[0]);
      p[1] = (uint8_t)roundf(255 * light * fade + (1 - alpha) * p[1]);
      p[2] = (uint8_t)roundf(255 * sky * fade + (1 - alpha) * p[2]);
    }
  }
}

// Thin streaks of ice on a higher plane. Project through a layer
// of wind shear so the fibres curve and spread towards the observer.
static void cirrus(void) {
#pragma omp parallel for
  for (int j = 0; j < H - 1; j++) {
    float angle = tau * (H - j) / W;
    float d = 1 / tanf(angle);
    float coverage = .119f * smooth(saturate((angle - .046f) * 6)) * smooth(saturate((.97f - angle) * 5));
    for (int i = 0; i < W; ++i) {
      float a = tau * (i / (float)W - .5f), x = d * sinf(a), z = d * cosf(a);
      float c = field(.45f * x, .43f * z, 9.2f);
      float curl = field(x * 1.26f + c, z * 1.15f, 2.4f);
      float y = 1.69f * (z + .38f * x + .55f * c + .22f * curl);
      float f = field(x * .92f, y, 3.4f);
      float streak = field(x * 2.73f, y * 3.12f + f * 1.44f, 16.3f);
      float vapour = field(x * 4.31f, y * 11 + streak + f, 44);
      float high = field(.94f * x - 3.4f, 1.81f * z + .21f * streak, 7.47f);
      float h = saturate(.074f + c * .29f + .32f * f + .21f * streak + .24f * vapour + .37f * high);
      float alpha = 255 * coverage * h * h;
      result[j][i][0] = (uint8_t)roundf(alpha);
      result[j][i][1] = (uint8_t)roundf(alpha * .78f);
      result[j][i][2] = (uint8_t)roundf(alpha * .91f);
    }
  }
}
// A small albedo map for the daytime moon fits in the unused alpha
// channel. Keep light and phase out of the bake. A fractured boundary
// separates the highlands from the darker lava plains.
static void lunarTerrain(void) {
  static const float sea[][3] = {
      {-.37f, .49f, .36f},  {-.64f, .15f, .31f}, {-.48f, -.29f, .187f},
      {-.17f, -.14f, .21f}, {.15f, .37f, .221f}, {.34f, .157f, .225f},
      {.6f, .014f, .16f},   {.71f, .3f, .126f},  {.375f, -.19f, .166f},
  };
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      result[y][x][3] = 255;
  for (int j = -128; j < 128; j++)
    for (int i = -128; i < 128; i++) {
      float x = (i + .5f) / 120.f, y = (j + .5f) / 120.f;
      float z = sqrtf(fmaxf(0, 1 - x * x - y * y));
      float plate = field(x * 11, y * 11, 17 + z * 11);
      float rock = field(z * 37, x * 34, 11 + y * 35);
      float dust = field(x * 71, y * 73, 3 + z * 76);
      float scatter = .35f * plate + .23f * rock + .17f * dust;
      float dark = 0;
      for (unsigned n = 0; n < sizeof sea / sizeof *sea; ++n) {
        float dx = x - sea[n][0], dy = y - sea[n][1];
        float dist = hypotf(dx, dy) / sea[n][2];
        dark = fmaxf(dark, smooth(saturate(3.9f * (1.05f - dist + 1.18f * scatter))));
      }
      // Impact ejecta spread across the rim of the highlands.
      float a = x + .089f, b = y + .626f;
      float radius = hypotf(a, b), angle = atan2f(b, a);
      float ray = field(32 * cosf(angle), 32 * sinf(angle), 41 + radius * 2.63f);
      float ejecta = expf(-radius * 6) * (.1f + .72f * fmaxf(0, ray + .19f));
      float albedo = .874f - .46f * dark + .43f * scatter + ejecta;
      result[H / 2 - j - 1][W / 2 + i][3] = (uint8_t)roundf(255 * saturate(albedo));
    }
}
#ifdef SKYBREAK_LOW_SUN
// Parallel rays run through exactly the field used for the sky. The
// reference plane is at the top of the descent, in world metres.
// Each pixel subtends 9 m. Filter the visibility, not the optical
// depth, to model the finite disc of the sun across a distant edge.
static float shadow[SHADOW_GRID][SHADOW_GRID];
static float smoothSun[SHADOW_GRID][SHADOW_GRID];
static uint8_t lightGrid[SHADOW_GRID][SHADOW_GRID];
static float directBeam(float x, float z) {
  const float u = LOW_SUN_X / LOW_SUN_Y;
  const float v = LOW_SUN_Z / LOW_SUN_Y;
  const float delta = .0044f;
  const float travel = sqrtf(1 + u * u + v * v) * delta;
  float mass = 0;
  for (int i = 0; i < 169 && mass < .171f; i++) {
    float h = .942f + (i + .5f) * delta;
    mass += travel * water(x / CLOUD_BASE + u * h + eastShift, h, z / CLOUD_BASE + v * h + southShift, 3);
  }
  return expf(-43 * mass);
}
static int bakeSun(const char *path) {
  const float step = SHADOW_METRES / SHADOW_GRID;
#pragma omp parallel for schedule(dynamic, 8)
  for (int y = 0; y < SHADOW_GRID; y++)
    for (int x = 0; x < SHADOW_GRID; x++)
      shadow[y][x] = directBeam(SHADOW_CENTRE_X + step * (x + .5f - SHADOW_GRID / 2),
                                SHADOW_CENTRE_Z + step * (y + .5f - SHADOW_GRID / 2));
  enum { radius = 10 };
  float k[radius + 1], total = 0;
  for (int i = 0; i <= radius; i++) {
    k[i] = expf(-.5f * i * i / (2.94f * 2.94f));
    total += k[i] * (i ? 2 : 1);
  }
#pragma omp parallel for
  for (int y = 0; y < SHADOW_GRID; y++)
    for (int x = 0; x < SHADOW_GRID; x++) {
      float sum = 0;
      for (int d = -radius; d <= radius; d++) {
        int cx = x + d;
        sum += (cx < 0 || cx >= SHADOW_GRID ? 1 : shadow[y][cx]) * k[abs(d)];
      }
      smoothSun[y][x] = sum / total;
    }
#pragma omp parallel for
  for (int y = 0; y < SHADOW_GRID; y++)
    for (int x = 0; x < SHADOW_GRID; x++) {
      float sum = 0;
      for (int d = -radius; d <= radius; d++) {
        int cy = y + d;
        sum += (cy < 0 || cy >= SHADOW_GRID ? 1 : smoothSun[cy][x]) * k[abs(d)];
      }
      lightGrid[y][x] = (uint8_t)roundf(255 * saturate(sum / total));
    }
  FILE *out = fopen(path, "wb");
  if (!out)
    return 1;
  int ok = fwrite(lightGrid, 1, sizeof lightGrid, out) == sizeof lightGrid;
  return fclose(out) != 0 || !ok;
}
#endif
int main(int argc, char **argv) {
#ifdef SKYBREAK_LOW_SUN
  if (argc != 3)
#else
  if (argc != 2)
#endif
    return 2;
  for (int z = 0; z < N; z++)
    for (int y = 0; y < N; y++)
      for (int x = 0; x < N; x++)
        lattice[z][y][x] = 2 * pick() - 1;
#ifdef SKYBREAK_LOW_SUN
  if (bakeSun(argv[2]))
    return 1;
#endif
  cirrus();
  weather();
  lunarTerrain();
  png_image image = {.version = PNG_IMAGE_VERSION, .width = W, .height = H, .format = PNG_FORMAT_RGBA};
  if (!png_image_write_to_file(&image, argv[1], 0, result, 0, NULL)) {
    fprintf(stderr, "%s\n", image.message);
    return 1;
  }
  return 0;
}
