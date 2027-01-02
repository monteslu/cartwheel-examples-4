// Exercise the district index without loading a renderer. The reference
// checks every stored footprint, including those across cell boundaries.
#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  float x, y, z;
} P;
static float dot(P a, P b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static P t3_vec3_sub(P a, P b) { return (P){a.x - b.x, a.y - b.y, a.z - b.z}; }
#define CW_FATAL(msg) abort()
#include "../games/skybreak/src/parcels.inc"

static uint32_t state = 637;
static float sample(void) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return (state >> 8) / 16777216.f;
}
typedef struct {
  double x, z;
} Corner;
static void plan(Corner *c, P p, P u, P v) {
  for (int i = 0; i < 4; i++) {
    int side = i == 0 || i == 3 ? -1 : 1;
    int end = i < 2 ? -1 : 1;
    c[i].x = (double)p.x + side * u.x + end * v.x;
    c[i].z = (double)p.z + side * u.z + end * v.z;
  }
}
// A counterclockwise polygon has a separating edge if all four
// corners of the other lot are on its outer side.
static bool separated(const Corner *a, const Corner *b) {
  for (int i = 0; i < 4; i++) {
    Corner p = a[i], q = a[(i + 1) % 4];
    int j = 0;
    for (; j < 4; j++)
      if ((q.x - p.x) * (b[j].z - p.z) > (q.z - p.z) * (b[j].x - p.x))
        break;
    if (j == 4)
      return true;
  }
  return false;
}
int main(void) {
  P east = {10, 0, 0}, north = {0, 0, 4}, origin = {-3, -1520, -1};
  clearParcels();
  assert(fitsSite(origin, east, north, true));
  assert(!fitsSite(origin, east, north, false));
  // Adjoining walls may touch but cannot interpenetrate.
  assert(fitsSite((P){17, -1520, -1}, east, north, false));
  assert(!fitsSite((P){16.95f, -1520, -1}, east, north, false));
  assert(!fitsSite((P){3, -1520, 5}, (P){14, 0, 14}, (P){-2, 0, 2}, true));
  assert(fitsSite((P){CITY_GRID * LOT_METRES - 3, -1520, -1}, east, north, true));
  assert(parcelCount == 2);
  clearParcels();
  assert(fitsSite(origin, east, north, false));
  Corner lots[512][4];
  unsigned used = 0;
  for (int i = 0; i < 5200; i++) {
    P p = {1364 * sample() - 728, -1520, 711 * sample() - 365};
    float angle = sample() * 6.283185f;
    float x = sample() * 22 + 2, z = sample() * 24 + 2;
    P a = {cosf(angle) * x, 0, sinf(angle) * x}, b = {-sinf(angle) * z, 0, cosf(angle) * z};
    Corner test[4];
    plan(test, p, a, b);
    bool free = true;
    for (unsigned j = 0; j < used; j++) {
      if (!separated(test, lots[j]) && !separated(lots[j], test)) {
        free = false;
        break;
      }
    }
    bool save = i % 3 == 0 && used < 512;
    assert(fitsSite(p, a, b, save) == free);
    if (free && save)
      memcpy(lots[used++], test, sizeof test);
    assert(parcelCount == used);
  }
  assert(used > 240);
}
