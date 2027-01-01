// Bake a set of sunlit volumes for the distant sky in Crownline.
// cc -O3 -fopenmp scripts/skybreak-cumulus.c -lm -lpng -o /tmp/cumulus
// OMP_NUM_THREADS=6 /tmp/cumulus games/skybreak/assets/cumulus.png
// The channels store the line integrals of density, direct sunlight
// and skylight. The shader supplies extinction and the scattering colours.
#include "../games/skybreak/src/crownlight.h"
#include <math.h>
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { W = 6144, H = 640, N = 128, MASK = N - 1 };
static const float tau = 6.28318530718f;
static float lattice[N][N][N];
static uint8_t result[H][W][4];
static uint32_t state = 0xb393c273u;
#pragma omp threadprivate(state)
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
typedef struct {
  float x, y, z, radius;
} Updraft;
typedef struct {
  int x, y, width, height;
  float *light;
} Cloud;
static float lightAt(const float *grid, int nx, int nz, float x, float z) {
  int i = floorf(x), k = floorf(z);
  if (i < 0 || i + 1 >= nx || k < 0 || k + 1 >= nz)
    return 1;
  const float *a = grid + k * nx + i;
  return mix(mix(a[0], a[1], x - i), mix(a[nx], a[nx + 1], x - i), z - k);
}
static void cloud(Cloud *out, float heading, int foot, int size) {
  const int nx = 5 * size, ny = 3 * size, nz = 3 * size;
  const int plane = nx * nz;
  float *sky = malloc(4 * plane * sizeof(float));
  float *light = calloc(nx * ny * 3, sizeof(float));
  if (!sky || !light)
    abort();
  float *beam = sky + plane, *next = beam + plane, *smoke = next + plane;
  *out = (Cloud){roundf(W * (.5f + heading / tau)) - nx / 2, foot - size / 2, nx, ny, light};
  for (int i = 0; i < plane; i++)
    sky[i] = beam[i] = 1;
  // Each tower boils up from a shared condensation level. Shear
  // stretches the tops while breaking the smaller cells away.
  float rise = .33f + pick() * 1.39f;
  float spread = .94f + pick() * 2.8f;
  float lean = (pick() - .44f) * .87f;
  float a = pick() * 47, b = pick() * 78, c = pick() * 32;
  Updraft cell[15];
  int count = 4 + (int)(pick() * 11);
  for (int i = 0; i < count; i++) {
    float x = (pick() - .5f) * spread, z = (pick() - .5f) * 1.13f;
    float energy = 1 - .96f * fabsf(x) / spread;
    float r = (.42f + .49f * pick()) * energy;
    cell[i] = (Updraft){x, (pick() - .23f) * r * rise, z, r};
  }
  // Sun in the local frame of this cloud. Propagate both skylight
  // and oblique sunlight down through the volume one slab at a time.
  float du = (CROWN_SUN_X * cosf(heading) + CROWN_SUN_Z * sinf(heading)) / CROWN_SUN_Y;
  float dv = (CROWN_SUN_X * sinf(heading) - CROWN_SUN_Z * cosf(heading)) / CROWN_SUN_Y;
  float density = (3.7f + pick() * 7.8f) / size;
  // Small tufts peel away downwind. Lower plumes leave ragged
  // ribbons of translucent cloud below the denser rising towers.
  float shear = .14f + .37f * pick();
  float ceil = .45f + .61f * pick();
  float inv = 1.f / size;
  for (int j = ny - 1; j >= 0; --j) {
    float y = (j - size / 2) * inv;
    for (int k = 0; k < nz; ++k)
      for (int i = 0; i < nx; ++i) {
        int at = k * nx + i;
        float x = (i - nx / 2) * inv - lean * y, z = (k - nz / 2) * inv;
        float d = -100;
        for (int n = 0; n < count; n++) {
          Updraft p = cell[n];
          float dx = x - p.x, dy = (y - p.y) * 1.12f, dz = z - p.z;
          float f = p.radius * p.radius - (dx * dx + dy * dy + dz * dz);
          d = f > d ? f : d;
        }
        if (d < -.51f || y < -.32f) {
          smoke[at] = 0;
          continue;
        }
        // Use unrelated frequencies and rotate between octaves. Ripples
        // of denser vapour collect along the edges of the larger plumes.
        float u = x * 2.14f + a, v = y * 2.03f + b, w = z * 2.11f + c;
        float base = field(u, v * .6f, w);
        float curl = field(v + 17, w * .9f, u);
        float f = .28f * base + .19f * curl;
        float h = .19f;
        for (int m = 0; m < 6; m++) {
          float t = u;
          u = (v + .31f * curl) * 2.13f;
          v = (w - .19f * base) * 2.15f;
          w = (t + f) * 2.07f;
          f += h * field(u, v, w);
          h *= .635f;
        }
        float top = d + f * (.93f + .11f * base);
        float ripped = field(u * .006f + .87f * z, y * 6.8f, v * .013f - .18f * x);
        float thinning = smooth(saturate((.27f - y) * 2.7f));
        top += shear * thinning * (ripped - .22f);
        float floor = y + .037f + .143f * base + .09f * f;
        float water = smooth(saturate((top + .015f) * 5)) * smooth(saturate((floor + .046f) * 9));
        float volume = saturate(.63f + .44f * ceil + .41f * f + .21f * base);
        smoke[at] = density * water * volume * (1 - .42f * thinning);
      }
    for (int k = 0; k < nz; ++k)
      for (int i = 0; i < nx; ++i) {
        int at = k * nx + i;
        float incoming = lightAt(beam, nx, nz, i + du, k + dv);
        float extinction = expf(-smoke[at] * 1.844f);
        next[at] = incoming * extinction;
      }
    for (int i = 0; i < nx; ++i) {
      float transparency = 1, direct = 0, ambient = 0;
      for (int k = 0; k < nz; ++k) {
        int at = k * nx + i;
        float depth = smoke[at];
        if (depth <= 0)
          continue;
        float t = expf(-depth), albedo = transparency * (1 - t);
        float sun = lightAt(beam, nx, nz, i + du, k + dv);
        direct += albedo * (.63f * sun + .37f * sqrtf(sun));
        ambient += albedo * (.72f * sqrtf(sky[at]) + .28f * saturate(1 + y));
        sky[at] *= t;
        transparency *= t;
      }
      float *target = light + 3 * (j * nx + i);
      target[0] = 1 - transparency;
      target[1] = direct;
      target[2] = ambient;
    }
    float *t = beam;
    beam = next;
    next = t;
  }
  free(sky);
}
static void composite(Cloud p) {
  for (int j = 0; j < p.height; j++) {
    int y = H - 1 - p.y - j;
    if (y < 0 || y >= H)
      continue;
    for (int i = 0; i < p.width; i++) {
      uint8_t *d = result[y][(p.x + i + W) % W];
      const float *s = p.light + 3 * (j * p.width + i);
      for (int k = 0; k < 3; k++)
        d[k] = (uint8_t)roundf(255 * saturate(s[k] + (1 - s[0]) * d[k] / 255.f));
    }
  }
  free(p.light);
}
// Thin streaks of ice on a higher plane. Project through a layer
// of wind shear so the fibres curve and spread towards the observer.
static void cirrus(void) {
#pragma omp parallel for
  for (int j = 0; j < H - 1; j++) {
    float angle = tau * (H - j) / W;
    float d = 1 / tanf(angle);
    float coverage = .069f * smooth(saturate((angle - .046f) * 6)) * smooth(saturate((.638f - angle) * 5));
    for (int i = 0; i < W; ++i) {
      float a = tau * (i / (float)W - .5f), x = d * sinf(a), z = d * cosf(a);
      float c = field(.45f * x, .43f * z, 9.2f);
      float curl = field(x * 1.26f + c, z * 1.15f, 2.4f);
      float y = 1.69f * (z + .38f * x + 1.24f * c + .39f * curl);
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
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  for (int z = 0; z < N; z++)
    for (int y = 0; y < N; y++)
      for (int x = 0; x < N; x++)
        lattice[z][y][x] = 2 * pick() - 1;
  cirrus();
  // Scatter the clusters by their apparent distance, with wide
  // breaks in the direction of the incoming front.
  // A far bank is seen almost edge on across the plain. Keep the
  // small updrafts clustered around a few regions of rising air.
  enum { COUNT = 171, DISTANT = 227 };
  Cloud bank[DISTANT];
  uint32_t far = state;
#pragma omp parallel for schedule(dynamic)
  for (int i = 0; i < DISTANT; i++) {
    state = far ^ ((i + 67u) * 0xc96c331du);
    float az = tau * (pick() - .5f);
    float front = field(4.73f * cosf(az), 4.19f * sinf(az), 14) + .28f;
    float column = smooth(saturate(.44f + front * .86f));
    float rise = 16 + 27 * column + pick() * (21 + column * 76);
    float shear = .19f * field(3.6f * sinf(az), 3.91f * cosf(az), 2);
    int size = 3 + (int)(rise * (.046f + .217f * pick()) * (.44f + column));
    cloud(&bank[i], az + shear, (int)rise, size);
  }
  for (int i = 0; i < DISTANT; i++)
    composite(bank[i]);
  state = far;
  Cloud clouds[COUNT];
  uint32_t next = state;
#pragma omp parallel for schedule(dynamic)
  for (int i = 0; i < COUNT; i++) {
    state = next ^ ((i + 19673u) * 0x51633e2du);
    float az = tau * (pick() - .5f) - .216f;
    float current = field(sinf(az) * 3.1f, cosf(az) * 2.4f, 1.3f);
    float t = (i + .45f) / COUNT;
    float height = 20 + 412 * t * t * t;
    // Let the weather front gather individual cells at different
    // elevations. Keep wide breaks between successive groups.
    az += .29f * field(2.43f * sinf(az) + t, 2.87f * cosf(az) + .83f * t, 4.72f);
    float energy = .78f + .59f * current;
    // Limit widely scattered fragments to the high cloud base.
    float scale = .077f + .51f * pick();
    int size = 4 + (int)(113 * tanhf(scale * height * energy / 113));
    if (height > 227 && current < .28f)
      size = (int)(size * (.47f + .58f * smooth(saturate(current + .45f))));
    float y = height + size * (.35f * pick() - .11f);
    if (height > 169)
      size = (int)(size * (.71f + .29f * smooth(saturate((y - 169) * .008f))));
    cloud(&clouds[i], az, (int)y, size);
  }
  for (int i = 0; i < COUNT; i++)
    composite(clouds[i]);
  // Sun-warmed slopes lift the cloud base in three places along
  // the ridge. Small gusts break ahead of the deeper banks.
  static const struct {
    float az;
    int foot, size;
  } ridge[] = {{.045f, 252, 59}, {-.068f, 262, 24}, {.39f, 382, 53}, {.677f, 214, 28},
               {.923f, 270, 42}, {1.485f, 385, 84}, {-.51f, 198, 48}};
  state = 0xa9d78043u;
  for (unsigned i = 0; i < sizeof ridge / sizeof ridge[0]; i++) {
    Cloud plume;
    cloud(&plume, ridge[i].az, ridge[i].foot, ridge[i].size);
    composite(plume);
  }
  // Keep the pole clear where the elevation coordinate stops.
  for (int y = 0; y < 89; ++y)
    for (int x = 0; x < W; ++x)
      for (int k = 0; k < 3; ++k)
        result[y][x][k] = (uint8_t)roundf(result[y][x][k] * smooth(saturate((y - 6) / 83.f)));
  lunarTerrain();
  png_image image = {.version = PNG_IMAGE_VERSION, .width = W, .height = H, .format = PNG_FORMAT_RGBA};
  if (!png_image_write_to_file(&image, argv[1], 0, result, 0, NULL)) {
    fprintf(stderr, "%s\n", image.message);
    return 1;
  }
  return 0;
}
