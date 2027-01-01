// Each knot is a course station and signed distance from the trail.
// Paint on the actual relief triangles, with no additional coplanar mesh.
// The green channel holds local contact shade at the foot of the trees.
enum { WALK_W = 3072, WALK_H = 640 };
static t3_texture *walkways;
typedef struct {
  float s, d;
} Knot;
static bool onPath(float s, float d) {
  int row = (int)(320 + 2 * d), col = (int)(48 + 2 * s);
  if (col < 2 || col >= WALK_W - 2 || row < 2 || row >= WALK_H - 2)
    return false;
  const uint8_t *pixels = walkways->pixels;
  for (int i = -2; i <= 2; i += 2)
    for (int j = -2; j <= 2; j += 2)
      if (pixels[4 * ((row + i) * WALK_W + col + j)] > 48)
        return true;
  return false;
}
static void parkMark(float s, float d, float radius, int channel, float alpha) {
  int row = (int)(320 + 2 * d), col = (int)(48 + 2 * s), extent = (int)(2 * radius + 2);
  float x = 48 + 2 * s - .5f, y = 320 + 2 * d - .5f;
  uint8_t *pixels = walkways->pixels;
  for (int i = row - extent; i <= row + extent; i++)
    for (int j = col - extent; j <= col + extent; j++) {
      if ((unsigned)i >= WALK_H || (unsigned)j >= WALK_W)
        continue;
      float r = hypotf(.91f * (j - x), .5f * (i - y));
      float w = channel ? turnProgress(1 - r / radius) : turnProgress(.6f + (radius - r) * 1.4f);
      uint8_t *p = pixels + 4 * (i * WALK_W + j) + channel;
      uint8_t tone = (uint8_t)(w * alpha * 255);
      if (tone > *p)
        *p = tone;
    }
}
static float laneCurve(float a, float b, float c, float d, float t) {
  return b + .5f * t * ((c - a) + t * ((2 * a - 5 * b + 4 * c - d) + t * (3 * (b - c) + d - a)));
}
static void footpath(const Knot *line, int count, float width) {
  for (int i = 1; i < count; i++) {
    Knot a = line[i > 1 ? i - 2 : 0], b = line[i - 1], c = line[i], d = line[i + 1 < count ? i + 1 : i];
    int steps = (int)(1 + 3.5f * hypotf(1.86f * (c.s - b.s), c.d - b.d));
    for (int k = 0; k < steps; k++) {
      float t = k / (float)steps;
      float s = laneCurve(a.s, b.s, c.s, d.s, t), u = laneCurve(a.d, b.d, c.d, d.d, t);
      float fade = turnProgress((crownWidth(s, u > 0 ? 1 : -1) - fabsf(u) - 1.2f) * .5f);
      float spread = .86f + .26f * tuftField(.11f * s, .19f * u) + .13f * tuftField(.32f * s, .39f * u);
      parkMark(s, u, width * .64f * spread, 0, fade * .91f);
    }
  }
}
static void makePark(void) {
  if (!parkMaterial) {
    walkways = t3_data_texture_new(WALK_W, WALK_H, NULL);
    if (!walkways->pixels)
      walkways->pixels = t3_malloc((size_t)WALK_W * WALK_H * 4);
    walkways->generate_mipmaps = true;
    walkways->min_filter = T3_LINEAR_MIPMAP_LINEAR;
    walkways->mag_filter = T3_LINEAR;
    walkways->wrap_s = walkways->wrap_t = T3_CLAMP_TO_EDGE;
    memset(walkways->pixels, 0, WALK_W * WALK_H * 4);
    // Start at a saddle beside the first gap. One path leads up to
    // the headland, the other skirts the brow past two overlooks.
    static const Knot lookoutWalk[] = {{-12, 37}, {-3, 26}, {11, 18}, {18, 23}, {23, 28}, {31, 22},
                                       {36, 25},  {38, 36}, {46, 38}, {55, 28}, {65, 21}};
    static const Knot ridgeFork[] = {{23, 28}, {31, 37}, {34, 48}, {45, 51}, {48, 46}, {46, 38}};
    static const Knot rim[] = {{65, 21},  {89, 38},  {102, 33}, {113, 26}, {128, 32}, {141, 25}, {152, 28},
                               {174, 18}, {189, 23}, {205, 29}, {213, 24}, {226, 23}, {248, 16}, {255, 19},
                               {262, 31}, {279, 33}, {298, 21}, {338, 19}, {359, 31}, {367, 24}, {393, 19},
                               {408, 31}, {431, 36}, {452, 23}, {472, 26}, {518, 22}, {526, 30}};
    static const Knot summit[] = {{102, 33}, {103, 47}, {115, 70}, {133, 82}, {150, 77}, {167, 96},
                                  {182, 87}, {199, 61}, {223, 47}, {241, 43}, {252, 39}, {262, 31}};
    static const Knot stairs[] = {{152, 28}, {154, 44}, {151, 49}, {136, 52}, {135, 60}, {150, 77}};
    static const Knot spur[] = {{189, 23}, {191, 41}, {185, 52}, {172, 51}, {169, 61}, {182, 87}};
    static const Knot lookout[] = {{226, 23}, {223, 47}, {232, 68}, {249, 66}, {255, 47}, {252, 39}};
    static const Knot ridgeWalk[] = {{298, 21}, {310, 31}, {324, 48}, {336, 53}, {354, 47}, {359, 31}};
    static const Knot loop[] = {{393, 19}, {384, 40}, {389, 53}, {418, 66}, {431, 58}, {431, 36}};
    static const Knot pond[] = {{446, 29}, {458, 42}, {459, 53}, {483, 50}, {508, 33}, {518, 22}};
    static const Knot picnic[] = {{843, 18}, {871, 28}, {896, 25}, {913, 34},
                                  {919, 58}, {902, 63}, {875, 48}, {871, 28}};
#define WALK(p, w) footpath(p, sizeof(p) / sizeof(p[0]), w)
    WALK(lookoutWalk, .88f);
    WALK(ridgeFork, .77f);
    WALK(rim, 1.12f);
    WALK(summit, .88f);
    WALK(stairs, .87f);
    WALK(spur, .71f);
    WALK(lookout, .62f);
    WALK(ridgeWalk, .74f);
    WALK(loop, 1.02f);
    WALK(pond, .83f);
    WALK(picnic, .85f);
#undef WALK
    parkMaterial = landMaterial("sbcrown", ROCK, soilNoise, walkways);
    walkways->version++;
  }
  lightLand("sbcrown");
}
