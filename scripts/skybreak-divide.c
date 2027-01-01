// Bake the high country beyond the river. Run from the repository root.
// cc -std=c11 -O3 -fopenmp -fno-math-errno scripts/skybreak-divide.c -lm -lpng -o /tmp/divide
// OMP_NUM_THREADS=6 /tmp/divide games/skybreak/assets/divide.bin games/skybreak/assets/divide.png
// Only the last pass works in polar coordinates. Water, rock and light
// all see a single continuous elevation field in metres.
#include "../games/skybreak/src/crownlight.h"
#include "../games/skybreak/src/divide.h"
#include <math.h>
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  N = 3072,
  COUNT = N * N,
  RES = 512,
  BINS = 16384,
  W = DIVIDE_X * DIVIDE_RAYS,
  H = DIVIDE_Y * DIVIDE_ROWS
};
static const float cell = 35.f, tau = 6.28318530718f;
static float field[RES][RES], bed[COUNT], river[COUNT], change[COUNT];
static unsigned order[COUNT], next[COUNT];
static uint8_t atlas[H][W][3];
static uint16_t profile[DIVIDE_ROWS][DIVIDE_RAYS];
static float mix(float a, float b, float k) { return a + (b - a) * k; }
static float sat(float x) { return fminf(1, fmaxf(0, x)); }
static float smooth(float x) { return x * x * (3 - 2 * x); }
static float range(float a, float b, float x) { return smooth(sat((x - a) / (b - a))); }
static void init(void) {
  unsigned r = 0xb7801131u;
  for (int i = 0; i < RES; i++)
    for (int j = 0; j < RES; j++) {
      r ^= r << 13;
      r ^= r >> 17;
      r ^= r << 5;
      field[i][j] = (r >> 8) / 8388608.f - 1;
    }
}
static float value(float x, float z) {
  int i = (int)floorf(x), j = (int)floorf(z), mask = RES - 1;
  float u = smooth(x - i), v = smooth(z - j);
  int a = i & mask, b = (i + 1) & mask, c = j & mask, d = (j + 1) & mask;
  return mix(mix(field[c][a], field[c][b], u), mix(field[d][a], field[d][b], u), v);
}
static float fracture(float x, float z) {
  float sum = 0, amp = .54f, modulation = 1;
  for (int k = 0; k < 8; k++) {
    float ridge = 1 - fabsf(value(x, z));
    sum += amp * ridge * ridge * modulation;
    modulation = fminf(1, .44f + ridge * .82f);
    float u = 1.786f * x + 1.048f * z;
    z = 1.786f * z - 1.048f * x + 54.7f;
    x = u + 11.98f;
    amp *= .531f;
  }
  return sum;
}
// Continue the two channels at the north and south survey boundaries.
// Return distance normal to the channel, so width survives a hairpin.
static float floodplain(float x, float z) {
  float k = z > 0 ? z - 9087 : -z - 9378;
  float t = fmaxf(0, k), bend = z > 0 ? -1 : 1;
  float a = t * .00146f, b = t * .00317f, c = t * .00043f;
  float wander = value(.00021f * t, z > 0 ? 294 : 114);
  float mid = (z > 0 ? 2137 : -2638) + bend * (726 * sinf(a) + 195 * sinf(b) + 1440 * sinf(c) - .183f * t +
                                               (1640 + t * .065f) * range(0, 3610, t) * wander);
  float dx = 726 * .00146f * cosf(a) + 195 * .00317f * cosf(b) + 1440 * .00043f * cosf(c) - .183f;
  return hypotf((x - mid) / sqrtf(1 + dx * dx), fminf(0, k));
}
static float rock(float x, float z) {
  float dist = hypotf(x, z), bank = value(.000062f * x, .000071f * z);
  float north = value(x * .000065f + 93, z * .000102f);
  float cut = value(x * .00012f - 82, z * .00008f + 92);
  // Separate watersheds with broad, folded spurs. Change the strike with
  // the bedrock and break the major divides into gneiss and talus.
  float u = x + 1430 * cut + 380 * value(.000355f * x + 9, .00046f * z) + 79 * value(.00196f * x, .0019f * z);
  float v = z + 1670 * north + 355 * value(.00049f * x + 38, .00061f * z) +
            101 * value(.00154f * x, .00181f * z + 28);
  float rise = range(8200 + 1600 * bank, 18300 + 3400 * north, dist);
  float mass = range(14100 + 3400 * cut, 30500 + 6000 * bank, dist);
  float chains = sat(.52f + .77f * value(.000041f * u + 23, .000034f * v + 78) + .37f * bank);
  float watershed = fracture(.000119f * u + .000049f * v, .00008f * v - .000027f * u);
  float hills = fracture(.00024f * v - .00011f * u + 126, .00019f * u + .000085f * v + 41);
  float riverBed = floodplain(x, z);
  float channel = range(140, 3510, riverBed);
  float plain = range(7740, 10500, dist) * (24 + 64 * hills) * range(147, 1550, riverBed);
  float foothills = rise * (89 + 1350 * hills * hills + 274 * cut) * channel;
  float peak = mass * (.43f + .64f * chains) * (450 + 3820 * watershed * watershed + 834 * watershed);
  float floor = range(27400, 43000, dist) * 730;
  float basin = range(130, 4100, riverBed);
  return fmaxf(0,
               plain + fmaxf(0, foothills) * (.94f - .62f * mass) + (floor + peak) * (.04f + .96f * basin));
}
// Sort by half metres. No channel sends water to a pixel at the same
// level, so a single sweep accumulates discharge for every catchment.
static int band(float h) { return (int)fminf(BINS - 1, 2 * h); }
static void erode(void) {
  unsigned bins[BINS] = {0};
  for (int i = 0; i < COUNT; i++)
    bins[band(bed[i])]++;
  for (int i = 1; i < BINS; i++)
    bins[i] += bins[i - 1];
  for (int i = 0; i < COUNT; i++)
    order[--bins[band(bed[i])]] = i;
  const int dir[] = {1, -1, N, -N, N + 1, N - 1, -N + 1, -N - 1};
#pragma omp parallel for schedule(static)
  for (int i = 0; i < COUNT; i++) {
    river[i] = 1;
    next[i] = i;
    float fall = .001f;
    if (i < N || i >= COUNT - N || i % N == 0 || i % N == N - 1)
      continue;
    for (int k = 0; k < 8; k++) {
      int q = i + dir[k];
      float drop = (bed[i] - bed[q]) * (k < 4 ? 1 : .7071068f);
      if (drop > fall && band(bed[i]) > band(bed[q])) {
        fall = drop;
        next[i] = q;
      }
    }
  }
  for (int k = COUNT - 1; k >= 0; k--) {
    unsigned i = order[k], dest = next[i];
    if (dest != i)
      river[dest] += river[i];
  }
#pragma omp parallel for schedule(static)
  for (int i = N; i < COUNT - N; i++) {
    float h = bed[i];
    float flow = logf(1 + river[i]);
    float slope = (h - bed[next[i]]) / cell;
    float stream = (.36f + .67f * flow) * sqrtf(fmaxf(0, slope));
    float fan = 0;
    for (int k = 0; k < 8; k++) {
      float diff = bed[i + dir[k]] - h;
      float angle = cell * (k >= 4 ? 1.4142f : 1) * (.58f + .35f * range(1250, 3400, h));
      fan += copysignf(fmaxf(0, fabsf(diff) - angle), diff);
    }
    change[i] = fminf(.52f * (h - bed[next[i]]), stream) - fan * .089f;
  }
#pragma omp parallel for schedule(static)
  for (int i = 0; i < COUNT; i++)
    bed[i] = fmaxf(0, bed[i] - change[i]);
}
static float at(float x, float z) {
  float u = x / cell + N * .5f, v = z / cell + N * .5f;
  int i = (int)u, j = (int)v;
  if (i < 0 || j < 0 || i >= N - 1 || j >= N - 1)
    return 0;
  float *s = bed + i + j * N;
  return mix(mix(s[0], s[1], u - i), mix(s[N], s[N + 1], u - i), v - j);
}
// Intersect the sunlight with the sculpted ridges. The sky occupies
// less solid angle at the bottom of a ravine. Snow persists on the
// sheltered side of a ridge and breaks up on its steepest faces.
static void paint(float x, float z, float h, uint8_t *rgb) {
  float dx = (at(x - cell, z) - at(x + cell, z)) / (2 * cell);
  float dz = (at(x, z - cell) - at(x, z + cell)) / (2 * cell);
  float up = 1 / sqrtf(1 + dx * dx + dz * dz);
  float sun = sqrtf(CROWN_SUN_X * CROWN_SUN_X + CROWN_SUN_Y * CROWN_SUN_Y + CROWN_SUN_Z * CROWN_SUN_Z);
  float light = (CROWN_SUN_X * dx + CROWN_SUN_Y + CROWN_SUN_Z * dz) * up / sun;
  float penumbra = 1;
  for (float k = 54; k < 9340; k = 1.143f * k + 18) {
    float d = h + CROWN_SUN_Y * k - at(x + CROWN_SUN_X * k, z + CROWN_SUN_Z * k);
    penumbra = fminf(penumbra, range(-.036f, .048f, d / k));
    if (penumbra == 0)
      break;
  }
  float bowl = 0;
  for (int i = 0; i < 6; i++) {
    float a = i * tau / 6.f;
    float u = cosf(a), v = sinf(a);
    float horizon = 0;
    for (float t = 73; t < 2450; t *= 2.8f)
      horizon = fmaxf(horizon, (at(x + u * t, z + v * t) - h) / t);
    bowl += horizon / sqrtf(1 + horizon * horizon);
  }
  float sky = .77f + .23f * up - .107f * bowl;
  float broad = value(x * .00024f, z * .00027f);
  float rockfall = .68f * value(.0021f * x, .0031f * z) + .32f * value(.0079f * x, .0085f * z);
  float moisture = value(.000071f * x, .00012f * z);
  float meadow = range(-.27f, .43f, broad + .52f * rockfall) * up;
  float rock = range(1180, 1930, h + 384 * moisture + 256 * rockfall + 1160 * (1 - up));
  float snow = range(2170, 2650, h + 435 * moisture + 355 * rockfall - 395 * light - 1720 * (1 - up));
  snow *= range(.44f, .79f, up + .204f * rockfall);
  float storm = range(-.55f, .24f, value(.000126f * x + 31, .000156f * z) + .53f * broad + .12f * rockfall);
  float bounce = range(-.21f, .22f, light) * .05f;
  float beam = (.34f + .66f * storm) * sat(light) * penumbra;
  float strata = .83f + .28f * rockfall + .2f * sin(.0091f * h - .0018f * x + .0029f * z + 1.4f * broad);
  float edge = floodplain(x, z) - 111 - 54 * rockfall - 49 * broad;
  float flood = range(-15, 37, edge) + range(120, 2115, h);
  float water = (1 - sat(flood)) * range(-103, -2, z > 0 ? z - 9087 : -z - 9378);
  float heath = range(71, 297, h) * .37f + .63f;
  static const float waters[] = {.139f, .247f, .324f};
  static const float forest[] = {.058f, .099f, .057f}, fieldColour[] = {.233f, .275f, .113f};
  static const float stone[] = {.257f, .224f, .201f}, ice[] = {.89f, .918f, .96f};
#ifdef SKYBREAK_LOW_SUN
  static const float direct[] = {1.85f, 1.31f, .773f}, fill[] = {.214f, .306f, .482f};
#else
  static const float direct[] = {1.28f, 1.12f, .92f}, fill[] = {.255f, .33f, .47f};
#endif
  for (int l = 0; l < 3; l++) {
    float albedo = mix(forest[l], fieldColour[l], meadow) * (.80f + .15f * heath + .64f * rockfall);
    albedo = mix(albedo, stone[l] * strata, rock);
    albedo = mix(albedo, ice[l], snow);
    float radiance = mix(albedo * (sky * fill[l] + direct[l] * (beam + bounce)), waters[l], water);
    // The runtime decodes these channels as sRGB.
    float linear = sat(radiance * .592f);
    float t = linear > .0031308f ? 1.055f * powf(linear, 1.f / 2.4f) - .055f : linear * 12.92f;
    rgb[l] = (uint8_t)roundf(sat(t) * 255);
  }
}
static void bake(void) {
#pragma omp parallel for schedule(dynamic, 2)
  for (int row = 0; row < H; row++) {
    float f = (row - 1.f) / (DIVIDE_Y * (DIVIDE_ROWS - 1));
    float r = DIVIDE_START * powf(DIVIDE_RATIO, f);
    for (int i = 0; i < W; i++) {
      float theta = tau * (i - 1.f) / W;
      float x = r * sinf(theta), z = -r * cosf(theta);
      float h = at(x, z);
      if (row % DIVIDE_Y == 1 && i % DIVIDE_X == 1)
        profile[row / DIVIDE_Y][i / DIVIDE_X] = (uint16_t)roundf(fminf(65535.f, h * DIVIDE_STEP));
      paint(x, z, h, atlas[row][i]);
    }
  }
}
int main(int argc, char **argv) {
  if (argc != 3)
    return 1;
  init();
#pragma omp parallel for schedule(static)
  for (int i = 0; i < COUNT; i++) {
    float x = (i % N - N / 2) * cell, z = (i / N - N / 2) * cell;
    if (x * x + z * z < 52400.f * 52400.f)
      bed[i] = rock(x, z);
  }
  for (int j = 0; j < 9; j++)
    erode();
  bake();
  int top = 0;
  FILE *file = fopen(argv[1], "wb");
  if (!file)
    return 1;
  for (int row = 0; row < DIVIDE_ROWS; row++)
    for (int j = 0; j < DIVIDE_RAYS; j++) {
      int value = profile[row][j];
      if (value > top)
        top = value;
      fputc(value & 255, file);
      fputc(value >> 8, file);
    }
  if (ferror(file) || fclose(file) != 0)
    return 1;
  png_image image = {.version = PNG_IMAGE_VERSION, .width = W, .height = H, .format = PNG_FORMAT_RGB};
  if (!png_image_write_to_file(&image, argv[2], 0, atlas, 0, NULL)) {
    fprintf(stderr, "%s\n", image.message);
    return 1;
  }
  printf("%d heights, %d x %d sunlight, %.2f m summit\n", DIVIDE_ROWS * DIVIDE_RAYS, W, H,
         top / (float)DIVIDE_STEP);
  return 0;
}
