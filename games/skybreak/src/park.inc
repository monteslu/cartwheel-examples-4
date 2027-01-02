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
static void footpath(const Knot *line, int count, float width, bool clip) {
  for (int i = 1; i < count; i++) {
    Knot a = line[i > 1 ? i - 2 : 0], b = line[i - 1], c = line[i], d = line[i + 1 < count ? i + 1 : i];
    int steps = (int)(1 + 3.5f * hypotf(1.86f * (c.s - b.s), c.d - b.d));
    for (int k = 0; k < steps; k++) {
      float t = k / (float)steps;
      float s = laneCurve(a.s, b.s, c.s, d.s, t), u = laneCurve(a.d, b.d, c.d, d.d, t);
      float fade = clip ? turnProgress((crownWidth(s, u > 0 ? 1 : -1) - fabsf(u) - 1.2f) * .5f) : 1;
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
    // The saddle links to the park over a long switchback across the
    // open face. On the far side a farm track skirts the shorter path.
    static const Knot ramble[] = {{45, 51}, {51, 62}, {63, 58}, {67, 49},
                                  {74, 39}, {79, 41}, {78, 57}, {83, 68},
                                  {94, 79}, {101, 78}, {108, 67}, {115, 70}};
    static const Knot lane[] = {{133, 82}, {145, 110}, {165, 120}, {184, 114},
                                {195, 94}, {213, 88}, {216, 100}, {230, 106},
                                {243, 92}, {247, 73}, {241, 43}};
    static const Knot stairs[] = {{152, 28}, {154, 44}, {151, 49}, {136, 52}, {135, 60}, {150, 77}};
    static const Knot spur[] = {{189, 23}, {191, 41}, {185, 52}, {172, 51}, {169, 61}, {182, 87}};
    static const Knot lookout[] = {{226, 23}, {223, 47}, {232, 68}, {249, 66}, {255, 47}, {252, 39}};
    static const Knot ridgeWalk[] = {{298, 21}, {310, 31}, {324, 48}, {336, 53}, {354, 47}, {359, 31}};
    static const Knot loop[] = {{393, 19}, {384, 40}, {389, 53}, {418, 66}, {431, 58}, {431, 36}};
    static const Knot pond[] = {{446, 29}, {458, 42}, {459, 53}, {483, 50}, {508, 33}, {518, 22}};
    static const Knot picnic[] = {{843, 18}, {871, 28}, {896, 25}, {913, 34},
                                  {919, 58}, {902, 63}, {875, 48}, {871, 28}};
    // Below the rail yard the walkers' path winds out of sight into
    // a wooded ravine and returns above the last two headwalls.
    static const Knot highfield[] = {{526, 30}, {543, 22}, {565, 26}, {578, 42}, {600, 33},
                                     {623, 24}, {647, 38}, {673, 28}, {681, 30}, {696, 39}};
    static const Knot orchard[] = {{600, 33}, {610, 45}, {625, 53}, {638, 45}, {647, 38}};
    static const Knot glen[] = {{696, 39}, {731, 32}, {739, 20}, {758, 17}, {772, 25},
                                {785, 37}, {801, 29}, {817, 34}, {822, 26}, {843, 18}};
    static const Knot pass[] = {{913, 34},  {932, 36},  {955, 25},  {977, 20},  {985, 25},
                                {1007, 17}, {1031, 24}, {1044, 28}, {1053, 38}, {1071, 29},
                                {1112, 45}, {1131, 34}, {1147, 31}, {1163, 43}, {1186, 23}};
    static const Knot copse[] = {{1044, 28}, {1038, 43}, {1047, 59}, {1064, 50}, {1071, 29}};
    static const Knot bluff[] = {{1186, 23}, {1208, 28}, {1231, 15}, {1246, 21}, {1255, 22}, {1281, 34},
                                 {1296, 27}, {1310, 32}, {1338, 20}, {1354, 25}, {1368, 30}, {1386, 19},
                                 {1402, 17}, {1416, 26}, {1433, 33}, {1460, 27}};
    static const Knot spring[] = {{1255, 22}, {1259, 33}, {1270, 46}, {1287, 51},
                                  {1301, 59}, {1320, 54}, {1342, 42}, {1354, 25}};
    static const Knot zigzag[] = {{1296, 27}, {1299, 40}, {1313, 39}, {1320, 54}};
    static const Knot spurEnd[] = {{1320, 54}, {1340, 60}, {1342, 71}, {1369, 78},
                                   {1395, 54}, {1403, 39}, {1416, 26}};
    static const Knot clearing[] = {{1231, 15}, {1229, 24}, {1242, 44}, {1237, 54}, {1246, 67}, {1262, 68},
                                    {1284, 77}, {1287, 92}, {1307, 91}, {1320, 99}, {1339, 92}, {1342, 71}};
    static const Knot belvedere[] = {{1369, 78}, {1371, 96}, {1395, 108}, {1406, 93},
                                     {1410, 81}, {1428, 74}, {1449, 54},  {1460, 27}};
    static const Knot gardens[] = {{1262, 68}, {1260, 59}, {1270, 46}};
    // Old footpaths on the isolated outcrops. Follow the contours,
    // loop back from the viewpoints and let the upper ends disappear
    // into the taller verge. The erosion mask cuts out the bare cliff.
    static const Knot orchardWalk[] = {{313, -12}, {318, -17}, {327, -20}, {338, -18},
                                       {345, -22}, {340, -28}, {329, -27}, {322, -34},
                                       {324, -45}, {331, -43}, {337, -36}, {340, -28}};
    static const Knot point[] = {{324, -45}, {323, -52}, {320, -54}, {318, -48}, {322, -34}};
    static const Knot hanging[] = {{628, -12}, {621, -19}, {612, -17}, {606, -23}, {598, -27},
                                   {595, -38}, {600, -45}, {598, -53}, {593, -56}, {592, -63},
                                   {595, -71}, {592, -82}, {592, -95}, {589, -99}, {587, -84},
                                   {589, -74}, {592, -63}};
    static const Knot saddle[] = {{598, -53}, {607, -47}, {609, -55}, {607, -61},
                                  {614, -68}, {618, -64}, {620, -49}, {615, -40},
                                  {616, -31}, {612, -17}};
    static const Knot headwall[] = {{606, -23}, {610, -33}, {606, -37}, {600, -45}};
    static const Knot lower[] = {{704, -14}, {711, -18}, {716, -26}, {723, -21}, {729, -22},
                                 {725, -34}, {724, -41}, {717, -49}, {712, -46}, {710, -38},
                                 {715, -34}, {716, -26}};
#define WALK(p, w) footpath(p, sizeof(p) / sizeof(p[0]), w, true)
    WALK(lookoutWalk, .88f);
    WALK(ridgeFork, .77f);
    WALK(rim, 1.12f);
    WALK(summit, .88f);
    WALK(stairs, .87f);
    WALK(ramble, .97f);
    WALK(lane, 1.13f);
    WALK(spur, .71f);
    WALK(lookout, .62f);
    WALK(ridgeWalk, .74f);
    WALK(loop, 1.02f);
    WALK(pond, .83f);
    WALK(picnic, .85f);
    WALK(highfield, .76f);
    WALK(orchard, .59f);
    WALK(glen, .76f);
    WALK(pass, .71f);
    WALK(copse, .63f);
    WALK(bluff, .93f);
    WALK(spring, .69f);
    WALK(zigzag, .65f);
    WALK(spurEnd, .72f);
    WALK(clearing, .81f);
    WALK(belvedere, .68f);
    WALK(gardens, .61f);
    WALK(orchardWalk, .73f);
    WALK(point, .53f);
    WALK(hanging, 1.16f);
    WALK(saddle, .88f);
    WALK(headwall, .57f);
    WALK(lower, .91f);
#undef WALK
    walkways->anisotropy = 8;
    parkMaterial = landMaterial("sbcrown", ROCK, soilNoise, walkways);
    cw_surface_set(parkMaterial, "sbcrown", "mapBox", (float[]){TOWN_X, TOWN_Z, TOWN_Y, TOWN_SPAN}, 4);
    walkways->version++;
  }
  // A daylight change keeps the trails but replaces the solar map.
  // Rebind even when the material and the path network were cached.
  cw_surface_set_texture(parkMaterial, "sbcrown", "shade", cityShade);
  cw_surface_set_texture(parkMaterial, "sbcrown", "air", valleyAir);
  lightLand("sbcrown");
}
