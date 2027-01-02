// Exercise the plant mesh and the same contact deformation as the cart, with
// no GPU. A bent flower shouldn't float away or drag a second blade with it.
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  float x, y, z;
} P;
typedef P Tint;
static struct {
  P direction;
} day = {{.6f, .8f, 0}};
static P add(P p, P q) { return (P){p.x + q.x, p.y + q.y, p.z + q.z}; }
static P mul(P p, float s) { return (P){p.x * s, p.y * s, p.z * s}; }
static float dot(P p, P q) { return p.x * q.x + p.y * q.y + p.z * q.z; }
static P cross(P p, P q) { return (P){p.y * q.z - p.z * q.y, p.z * q.x - p.x * q.z, p.x * q.y - p.y * q.x}; }
static P unit(P p) { return mul(p, 1 / sqrtf(dot(p, p))); }
static float dist(P a, P b) {
  P d = add(a, mul(b, -1));
  return sqrtf(dot(d, d));
}
static float turnProgress(float t) {
  t = fminf(1, fmaxf(t, 0));
  return t * t * (3 - 2 * t);
}
static Tint t3_color_hex(unsigned c) {
  return (Tint){(c >> 16) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f};
}
static Tint blendSun(Tint a, Tint b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
static Tint lit(Tint p, float k) { return mul(p, k); }
static Tint daylight(Tint p, P normal, float f) {
  return lit(p, .3f + f * fmaxf(.1f, dot(normal, day.direction)));
}
static Tint leafLight(Tint p, P normal, float f) { return daylight(p, normal, f); }
static unsigned seed;
static float rnd(void) {
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return (seed >> 8) / 16777216.f;
}
enum { ROOT = 3, CAP = ROOT + 222 };
static P xyz[CAP];
static float bend[CAP];
static int n;
static void leaf(P p, Tint c, float flex) {
  assert(n < CAP);
  assert(isfinite(dot(p, p)));
  assert(dot(c, c) > 0 && isfinite(dot(c, c)));
  xyz[n] = p;
  bend[n++] = flex;
}
#include "../games/skybreak/src/field.inc"
#include "../games/skybreak/src/stems.inc"
#include "../games/skybreak/src/flowers.inc"

static const P up = {0, 1, 0}, ahead = {0, 0, -1};
typedef struct {
  float x, y, z, w;
} t3_vec4;
#define PT(x, y, z) ((P){x, y, z})
#include "../games/skybreak/src/rosette.inc"

// Test the template before the per-root orientation and per-leaf wind.
// Duplicate corners must agree on phase or a folded leaf tears apart.
static void testRosettes(void) {
  P blade[ROSETTE], normal[ROSETTE], copy[ROSETTE];
  t3_vec4 data[ROSETTE], other[ROSETTE];
  unsigned saved = seed;
  for (unsigned slot = 0; slot < 14; slot++) {
    unsigned start = 0xf3748ae9u ^ slot * 0x650553b3u;
    seed = start;
    crownLeaves(blade, normal, data);
    if (slot)
      assert(memcmp(copy, blade, sizeof blade) != 0);
    seed = start;
    crownLeaves(copy, normal, other);
    assert(!memcmp(copy, blade, sizeof blade) && !memcmp(data, other, sizeof data));
    for (int j = 0; j < ROSETTE; j += 3) {
      P a = add(blade[j + 1], mul(blade[j], -1)), b = add(blade[j + 2], mul(blade[j], -1));
      P face = cross(a, b);
      assert(dot(face, face) > .000001f);
      for (int k = j; k < j + 3; ++k) {
        assert(normal[k].y == 1 && data[k].w == data[j].w);
        assert(data[k].y >= 0 && data[k].y <= 1);
        if (!data[k].y)
          assert(!blade[k].y && !data[k].z);
        if (data[k].y == 1) {
          assert(data[k].z == blade[k].y);
          P low = add(blade[k], mul(tyreStroke(up, ahead), data[k].z));
          assert(low.y >= 0 && low.y < .15f * blade[k].y);
          assert(low.z < blade[k].z - .77f * blade[k].y);
        }
      }
    }
    for (int j = SMALL_BLADES * 3; j < ROSETTE; j += 9) {
      int a[] = {1, 2, 2, 5}, b[] = {4, 3, 8, 6};
      for (int k = 0; k < 4; k++) {
        assert(!memcmp(&blade[j + a[k]], &blade[j + b[k]], sizeof *blade));
        assert(!memcmp(&data[j + a[k]], &data[j + b[k]], sizeof *data));
      }
    }
  }
  seed = saved;
}
static void press(void) {
  GrassStem stem = {.first = ROOT,
                    .h = .086f,
                    .stalk = .32f,
                    .normal = up,
                    .down = ahead,
                    .longLeaves = 4,
                    .shoots = 6,
                    .blossom = DAISY};
  n = ROOT + 54;
  xyz[ROOT + 8] = mul(up, stem.stalk);
  xyz[ROOT + 17] = xyz[n - 1] = mul(up, stem.h);
  bend[ROOT + 8] = .32f;
  corolla(&stem, DAISY, up, ahead, .8f);
  P rest[CAP];
  memcpy(rest, xyz, sizeof xyz);
  for (int j = 0; j < 8; ++j) {
    assert(bendTuft(&stem, xyz, rest, 1) == n);
    assert(xyz[ROOT + 8].y > 0 && xyz[ROOT + 8].y < .024f);
    assert(fabsf(xyz[ROOT + 17].y - .14f * stem.h) < 1e-6f);
    assert(fabsf(xyz[ROOT + 53].y - .14f * stem.h) < 1e-6f);
    assert(!memcmp(xyz, rest, (ROOT + 2) * sizeof(P)));
    for (int i = ROOT + 54; i < n; i++) {
      assert(fabsf(dist(xyz[ROOT + 8], xyz[i]) - dist(rest[ROOT + 8], rest[i])) < 1e-6f);
    }
    bendTuft(&stem, xyz, rest, .71f);
    bendTuft(&stem, xyz, rest, .03f);
    bendTuft(&stem, xyz, rest, 0);
    assert(!memcmp(xyz, rest, n * sizeof(P)));
  }
  Petals clip = {0};
  clipFlower(&clip, &stem, .119f, 2);
  clipFlower(&clip, &stem, 0, .12f);
  assert(!clip.kind);
  clipFlower(&clip, &stem, .03f, .77f);
  assert(clip.kind == DAISY && clip.height == stem.stalk);
  stem.blossom = GENTIAN;
  clipFlower(&clip, &stem, .05f, .42f);
  assert(clip.kind == DAISY);
  clipFlower(&clip, &stem, .001f, 1.1f);
  assert(clip.kind == GENTIAN);
  stem.blossom = NONE_OPEN;
  clipFlower(&clip, &stem, 0, 2.f);
  assert(clip.kind == GENTIAN);
}
int main(void) {
  _Static_assert(BLOOM_BUDGET == CAP - ROOT, "Match the largest tuft");
  int species[4] = {0}, rays[15] = {0};
  for (int j = 1; j <= 240000; ++j) {
    float s = j * .0083f, x = tuftValue(j, 2) * 1.6f;
    float edge = fabsf(x) - .57f, dry = .5f + .5f * tuftValue(173, j), mass = tuftField(x, s),
          chance = tuftValue(j + 217, j);
    enum Blossom kind = flowerAt(s, x, edge, dry, mass, chance);
    species[kind]++;
    if (!kind)
      continue;
    assert(edge >= -.023f);
    seed = j;
    GrassStem stem = {.first = ROOT};
    n = ROOT + 54;
    xyz[ROOT + 8] = mul(up, .23f);
    bend[ROOT + 8] = .23f;
    corolla(&stem, kind, up, ahead, .8f);
    assert(seed == (unsigned)j);
    assert(n == ROOT + 54 + stem.headVertices);
    assert(stem.headVertices % 12 == 0);
    int petals = stem.headVertices / 12;
    if (kind == DAISY)
      assert(petals >= 9 && petals <= 14);
    else
      assert(petals == 5);
    rays[petals]++;
    for (int i = ROOT + 54; i < n; i++) {
      assert(bend[i] == bend[ROOT + 8]);
      assert(dist(xyz[i], xyz[ROOT + 8]) < .072f);
    }
  }
  assert(species[DAISY] > 200 && species[BUTTERCUP] > 200 && species[GENTIAN] > 200);
  for (int i = 9; i <= 14; ++i)
    assert(rays[i] > 10);
  testRosettes();
  press();
  printf(
      "Wheel margin: %d oxeyes, %d buttercups, %d gentians. Full stroke, spring back and clipping passed.\n",
      species[DAISY], species[BUTTERCUP], species[GENTIAN]);
}
