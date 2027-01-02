// Adapt USGS 3DEP elevation to the fictional setting on Crownline.
// Run scripts/skybreak-survey.sh to rebuild the terrain and lighting.
#include <tiffio.h>
#include "../games/skybreak/src/crownlight.h"
#include "../games/skybreak/src/divide.h"
#include <math.h>
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { N = 5120, COUNT = N * N, RES = 512, W = DIVIDE_X * DIVIDE_RAYS, H = DIVIDE_Y * DIVIDE_ROWS };
static const float cell = 29.f, tau = 6.28318530718f;
static float field[RES][RES], bed[COUNT];
static uint8_t atlas[H][W][4];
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
// USGS tiles have six gutter samples on each side. Mosaic in geographic
// coordinates before projecting so the 48 N and 121 W joins are seamless.
enum { ARC = 3600, PAIR = ARC * 2, BORDER = 6, TILE = 512 };
static float mosaic[PAIR][PAIR];
// Register GeoTIFF and GDAL fields before reading the first directory.
// Check tile position and spacing, including the six-sample margin.
static void registerGeo(TIFF *t) {
  static const TIFFFieldInfo fields[] = {
      {33550, -1, -1, TIFF_DOUBLE, FIELD_CUSTOM, 1, 1, "ModelPixelScale"},
      {33922, -1, -1, TIFF_DOUBLE, FIELD_CUSTOM, 1, 1, "ModelTiepoint"},
      {34735, -1, -1, TIFF_SHORT, FIELD_CUSTOM, 1, 1, "GeoKeyDirectory"},
      {34736, -1, -1, TIFF_DOUBLE, FIELD_CUSTOM, 1, 1, "GeoDoubleParams"},
      {34737, -1, -1, TIFF_ASCII, FIELD_CUSTOM, 1, 0, "GeoAsciiParams"},
      {42112, -1, -1, TIFF_ASCII, FIELD_CUSTOM, 1, 0, "GDALMetadata"},
      {42113, -1, -1, TIFF_ASCII, FIELD_CUSTOM, 1, 0, "GDALNoData"},
  };
  TIFFMergeFieldInfo(t, fields, sizeof fields / sizeof fields[0]);
}
static int importDEM(const char *directory, int lat, int lon) {
  char name[4096];
  snprintf(name, sizeof name, "%s/USGS_1_n%dw%d.tif", directory, lat, lon);
  TIFF *t = TIFFOpen(name, "r");
  if (!t)
    return 0;
  uint32_t w = 0, h = 0, tw = 0, th = 0;
  uint16_t format = 0, bits = 0, samples = 0;
  TIFFGetField(t, TIFFTAG_IMAGEWIDTH, &w);
  TIFFGetField(t, TIFFTAG_IMAGELENGTH, &h);
  TIFFGetField(t, TIFFTAG_SAMPLEFORMAT, &format);
  TIFFGetField(t, TIFFTAG_BITSPERSAMPLE, &bits);
  TIFFGetField(t, TIFFTAG_SAMPLESPERPIXEL, &samples);
  TIFFGetField(t, TIFFTAG_TILEWIDTH, &tw);
  TIFFGetField(t, TIFFTAG_TILELENGTH, &th);
  double *pixel = NULL, *tie = NULL;
  uint16_t scales = 0, points = 0;
  if (!TIFFGetField(t, 33550, &scales, &pixel) || scales < 2 || !TIFFGetField(t, 33922, &points, &tie) ||
      points < 6 || fabs(pixel[0] * ARC - 1) > .00001 || fabs(pixel[1] * ARC - 1) > .00001 ||
      fabs((tie[3] + lon) * ARC + BORDER - tie[0]) > .001 ||
      fabs((tie[4] - lat) * ARC - BORDER + tie[1]) > .001) {
    fprintf(stderr, "Unexpected survey bounds in %s\n", name);
    TIFFClose(t);
    return 0;
  }
  if (w != ARC + 2 * BORDER || h != w || format != SAMPLEFORMAT_IEEEFP || bits != 32 || samples != 1 ||
      tw != TILE || th != TILE) {
    fprintf(stderr, "Unexpected tile format in %s\n", name);
    TIFFClose(t);
    return 0;
  }
  static float block[TILE][TILE];
  for (int ty = 0; ty < (int)h; ty += TILE) {
    for (int tx = 0; tx < (int)w; tx += TILE) {
      if (TIFFReadTile(t, block, tx, ty, 0, 0) != (tmsize_t)sizeof block) {
        TIFFClose(t);
        return 0;
      }
      for (int y = 0; y < TILE; y++) {
        int j = y + ty - BORDER;
        if (j < 0 || j >= ARC)
          continue;
        for (int x = 0; x < TILE; x++) {
          int i = x + tx - BORDER;
          if (i < 0 || i >= ARC)
            continue;
          float p = block[y][x];
          if (!isfinite(p) || p < -20 || p > 4800) {
            TIFFClose(t);
            return 0;
          }
          mosaic[(49 - lat) * ARC + j][(122 - lon) * ARC + i] = p;
        }
      }
    }
  }
  TIFFClose(t);
  return 1;
}
static float bilinear(float u, float v) {
  if (u < 0 || v < 0 || u >= PAIR - 1 || v >= PAIR - 1)
    return 0;
  int x = (int)u, y = (int)v;
  float a = mix(mosaic[y][x], mosaic[y][x + 1], u - x);
  float b = mix(mosaic[y + 1][x], mosaic[y + 1][x + 1], u - x);
  return mix(a, b, v - y);
}
// Aim the descent between two glaciated spurs. Rotate the *whole*
// mosaic together to preserve the valleys across all four tile joins.
static float inland(float x, float z) {
  float east = .91354546f * x + .40673664f * z;
  float north = .91354546f * z - .40673664f * x;
  float latitude = 48.345f + north / 111187.f;
  float u = ARC * (1 + east / (111510.f * cosf(latitude * tau / 360.f))) - .5f;
  float v = ARC * (.655f - north / 111187.f) - .5f;
  float h = bilinear(u, v);
  // Preserve flat reservoirs and water on the contour map. Derive
  // coverage at the survey resolution, before the coarser mesh.
  float variation = 0;
  if (h < 1600) {
    float east = bilinear(u + 1.19f, v), west = bilinear(u - 1.19f, v);
    float north = bilinear(u, v - 1.09f), south = bilinear(u, v + 1.09f);
    variation = fabsf(east - h) + fabsf(west - h) + fabsf(north - h) + fabsf(south - h);
  }
  float lake = h < .35f || (h < 1600 && variation < .003f);
  float d = hypotf(x, z);
  float bank = value(.000064f * x, .000074f * z);
  float channel = floodplain(x, z);
  float weight = range(8200 + 1240 * bank, 16000 + 1360 * bank, d);
  float river = 1 - range(13600, 23500, d);
  float bend = mix(1, range(118, 1490, channel), river);
  // The city lies in a fictional glacial basin. Keep foothills at
  // survey scale and lift the high country behind them. Use the same
  // relief for silhouettes, ice, solar occlusion and the two sun paths.
  float rise = range(14500 + 2200 * bank, 33100 + 3100 * bank, d);
  float relief = mix(1.012f, 1.723f, rise);
  float land = fmaxf(0, h) * weight * bend * relief;
  // Encode lakes below zero for classification. Their surface height
  // remains positive when reconstructing slopes, horizons and normals.
  return lake && weight > .97f && bend > .96f ? -land - .01f : land;
}
static float at(float x, float z) {
  float u = x / cell + N * .5f, v = z / cell + N * .5f;
  int i = (int)u, j = (int)v;
  if (i < 0 || j < 0 || i >= N - 1 || j >= N - 1)
    return 0;
  float *s = bed + i + j * N;
  return mix(mix(s[0], s[1], u - i), mix(s[N], s[N + 1], u - i), v - j);
}
static uint8_t wet[COUNT];
static float coverage(float x, float z) {
  float u = x / cell + N * .5f, v = z / cell + N * .5f;
  int i = (int)u, j = (int)v;
  if (i < 0 || j < 0 || i >= N - 1 || j >= N - 1)
    return 0;
  uint8_t *p = wet + i + j * N;
  return mix(mix(p[0], p[1], u - i), mix(p[N], p[N + 1], u - i), v - j);
}
static float exposure(float x, float z, float h, float dx, float dz, float up, float sx, float sy, float sz) {
  float cosine = (sx * dx + sy + sz * dz) * up / sqrtf(sx * sx + sy * sy + sz * sz);
  if (cosine <= 0)
    return 0;
  // A solar radius of 0.27 degrees gives progressively softer edges
  // as the casting ridge recedes from the hillside receiving its shadow.
  float lit = 1;
  for (float k = 43; k < 15500; k = 1.095f * k + 19) {
    float diff = h + sy * k - at(x + sx * k, z + sz * k);
    lit = fminf(lit, range(-.009f, .014f, diff / k));
    if (lit == 0)
      break;
  }
  return lit * cosine;
}
// The two sun paths, sky visibility and vegetation share one linear
// texture. Material tint, air and cloud shadows are applied on the GPU.
static uint8_t channel(float v) { return (uint8_t)roundf(255 * sat(v)); }
static void paint(float x, float z, float h, uint8_t *rgba) {
  float dx = (at(x - cell, z) - at(x + cell, z)) / (2 * cell);
  float dz = (at(x, z - cell) - at(x, z + cell)) / (2 * cell);
  float up = 1 / sqrtf(1 + dx * dx + dz * dz);
  float noon = exposure(x, z, h, dx, dz, up, CROWN_SUN_X, CROWN_SUN_Y, CROWN_SUN_Z);
  float late = exposure(x, z, h, dx, dz, up, LOW_SUN_X, LOW_SUN_Y, LOW_SUN_Z);
  float bowl = 0;
  for (int i = 0; i < 8; i++) {
    float angle = i * tau / 8;
    float u = cosf(angle), v = sinf(angle), horizon = 0;
    for (float t = 72; t < 6500; t *= 2.12f)
      horizon = fmaxf(horizon, (at(x + u * t, z + v * t) - h) / t);
    bowl += horizon / sqrtf(1 + horizon * horizon);
  }
  float sky = sat(.68f + .32f * up - .088f * bowl);
  float broad = value(.00044f * x, .00053f * z);
  float stone = .69f * value(.00371f * x, .00288f * z) + .31f * value(.00991f * x, .01019f * z);
  float needles = value(.000151f * x, .00021f * z);
  float open = range(-.09f, .59f, broad + .41f * stone + .26f * needles);
  float meadow = open * range(.73f, .956f, up);
  float tree = range(1580, 2350, h + 1424 * (1 - up) + 253 * stone + 304 * needles);
  // Snowline is independent of the time of day. Deep cut faces and
  // southerly exposures shed much more than glacial accumulation bowls.
  float snow = range(2480, 3110, h + 320 * needles + 247 * stone + 251 * dz * up - 1980 * (1 - up));
  snow *= range(.34f, .72f, up + .17f * stone);
  float biome = .218f + .083f * stone + .045f * needles + .234f * meadow;
  biome = mix(biome, .674f + .044f * stone, tree);
  biome = mix(biome, .985f, snow);
  float d = hypotf(x, z);
  float meanders = range(9160, 9520, fabsf(z)) * (1 - range(13800, 21000, d));
  float river = meanders * (1 - range(87, 154, floodplain(x, z) + 16 * stone));
  float water = fmaxf(coverage(x, z), river);
  rgba[0] = channel(noon);
  rgba[1] = channel(late);
  rgba[2] = channel(sky);
  rgba[3] = channel(mix(fmaxf(.135f, biome), .017f, water));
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
  if (argc != 4)
    return 1;
  TIFFSetTagExtender(registerGeo);
  for (int north = 48; north <= 49; north++)
    for (int west = 121; west <= 122; west++)
      if (!importDEM(argv[3], north, west))
        return 1;
  init();
#pragma omp parallel for schedule(static)
  for (int i = 0; i < COUNT; i++) {
    float x = (i % N - N / 2) * cell, z = (i / N - N / 2) * cell;
    if (x * x + z * z > 73120.f * 73120.f)
      continue;
    float raw = inland(x, z);
    wet[i] = raw < 0;
    bed[i] = raw < 0 ? -raw - .01f : raw;
  }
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
  png_image image = {.version = PNG_IMAGE_VERSION, .width = W, .height = H, .format = PNG_FORMAT_RGBA};
  if (!png_image_write_to_file(&image, argv[2], 0, atlas, 0, NULL)) {
    fprintf(stderr, "%s\n", image.message);
    return 1;
  }
  printf("%d heights, %d x %d sunlight, %.2f m summit\n", DIVIDE_ROWS * DIVIDE_RAYS, W, H,
         top / (float)DIVIDE_STEP);
  return 0;
}
