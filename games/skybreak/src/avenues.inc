// The old town grew around five crossings. Keep the street plan, where
// houses can stand, and the routes of the vehicles on a single survey.
// Widths are in metres from the centreline to the gutter. Positions are
// in the same coordinates as the harbour soundings.
static P quayside(float u, float v);
typedef struct {
  float width;
  int deck, style;
  int16_t corner[20][2];
} Avenue;
enum { CROSSINGS = 5 };
static const Avenue avenues[] = {
    {6.9f,
     1,
     0,
     {{-9, 124},
      {28, 105},
      {104, 70},
      {137, 54},
      {198, 28},
      {233, 15},
      {288, 11},
      {339, 14},
      {386, 25},
      {455, 22},
      {533, 23},
      {610, 21},
      {682, 25}}},
    {12,
     1,
     2,
     {{-13, 266},
      {104, 208},
      {207, 157},
      {238, 158},
      {273, 161},
      {315, 188},
      {342, 196},
      {380, 212},
      {412, 198}}},
    {8.7f,
     2,
     1,
     {{-5, 254},
      {62, 258},
      {123, 262},
      {221, 294},
      {238, 312},
      {289, 323},
      {311, 331},
      {362, 352},
      {401, 382},
      {438, 403},
      {483, 448},
      {524, 501},
      {580, 560},
      {642, 604},
      {682, 605}}},
    {6.9f,
     1,
     0,
     {{-9, 403},
      {27, 405},
      {118, 419},
      {216, 423},
      {265, 408},
      {329, 397},
      {410, 378},
      {457, 399},
      {544, 383},
      {579, 383},
      {683, 384}}},
    {8.7f,
     1,
     1,
     {{-14, 589},
      {61, 566},
      {185, 530},
      {251, 509},
      {274, 490},
      {329, 397},
      {364, 354},
      {390, 329},
      {449, 326},
      {578, 341},
      {686, 351}}},
    // Embankments. Leave gaps at the piers where the deck has risen.
    {6, -1, 0, {{35, 1},    {76, 44},   {104, 70},  {135, 105}, {168, 139}, {195, 177}, {216, 213},
                {224, 243}, {219, 275}, {202, 314}, {174, 341}, {154, 362}, {125, 383}, {108, 411},
                {111, 447}, {136, 491}, {185, 530}, {220, 577}, {235, 626}, {236, 683}}},
    {5,
     -1,
     0,
     {{-8, 65},
      {28, 105},
      {57, 139},
      {66, 163},
      {91, 182},
      {116, 212},
      {126, 245},
      {123, 262},
      {107, 296},
      {85, 313},
      {48, 330},
      {30, 366},
      {27, 405},
      {30, 459},
      {50, 508},
      {89, 550},
      {112, 598},
      {134, 628},
      {141, 680}}},
    // The hill road, market streets, ring and station square.
    {8,
     -1,
     0,
     {{100, -4},
      {130, 48},
      {157, 93},
      {182, 95},
      {238, 121},
      {274, 123},
      {286, 190},
      {297, 259},
      {285, 289},
      {275, 320},
      {312, 375},
      {329, 397},
      {356, 453},
      {393, 494},
      {478, 623},
      {496, 667}}},
    {6,
     -1,
     0,
     {{233, -8}, {247, 52}, {256, 112}, {238, 121}, {232, 175}, {238, 224}, {222, 236}, {224, 243}}},
    {7,
     -1,
     0,
     {{392, -2},
      {406, 63},
      {413, 103},
      {415, 121},
      {385, 152},
      {381, 193},
      {390, 213},
      {388, 274},
      {390, 329},
      {410, 378},
      {455, 430},
      {510, 480},
      {545, 508},
      {615, 522},
      {681, 533}}},
    {6,
     -1,
     0,
     {{156, 363}, {200, 391}, {217, 422}, {219, 473}, {237, 513}, {265, 538}, {289, 591}, {306, 680}}},
    {8,
     -1,
     0,
     {{198, 160},
      {207, 157},
      {232, 175},
      {286, 190},
      {342, 196},
      {373, 218},
      {348, 239},
      {334, 267},
      {318, 294},
      {305, 326},
      {265, 408},
      {274, 490}}},
    {10, -1, 0, {{270, 123}, {319, 117}, {375, 106}, {413, 103}, {455, 93}, {524, 66}, {598, 54}, {666, 31}}},
    {6,
     -1,
     0,
     {{64, 1}, {104, 26}, {137, 54}, {175, 65}, {219, 48}, {247, 52}, {282, 49}, {333, 12}, {369, 0}}},
    {7, -1, 0, {{137, 54}, {122, 83}, {135, 105}, {168, 139}, {198, 160}}},
    {5,
     -1,
     0,
     {{169, 139},
      {200, 157},
      {216, 207},
      {224, 243},
      {238, 224},
      {286, 190},
      {313, 185},
      {347, 163},
      {381, 153}}},
    {5,
     -1,
     0,
     {{221, 294},
      {237, 255},
      {297, 259},
      {334, 267},
      {388, 274},
      {459, 264},
      {472, 254},
      {502, 216},
      {583, 204},
      {626, 215},
      {681, 200}}},
    {5, -1, 0, {{289, 323}, {318, 294}, {390, 278}, {411, 275}, {416, 327}, {410, 378}}},
    {7, -1, 0, {{61, 1}, {110, 17}, {190, 6}, {233, 15}}},
    {5, -1, 0, {{202, 314}, {215, 335}, {238, 340}, {265, 334}, {275, 320}}},
    {6, -1, 0, {{274, 490}, {302, 517}, {352, 539}, {398, 550}, {455, 532}, {520, 500}}},
    {7, -1, 0, {{15, 91}, {18, 153}, {21, 207}, {7, 258}, {52, 280}, {66, 295}, {85, 313}}},
    {6, -1, 0, {{2, 362}, {30, 366}, {48, 330}, {31, 291}, {62, 258}, {88, 220}, {91, 182}}},
    {6, -1, 0, {{-2, 483}, {30, 459}, {89, 550}, {118, 656}}},
    {8, -1, 0, {{263, 531}, {333, 558}, {362, 603}, {396, 654}, {416, 676}}},
    {7,
     -1,
     0,
     {{465, 327}, {502, 305}, {521, 320}, {554, 325}, {584, 307}, {602, 248}, {583, 204}, {582, 121}}},
    {7, -1, 0, {{547, 669}, {537, 605}, {524, 501}, {566, 409}, {578, 341}, {584, 307}}},
    {6, -1, 0, {{455, 22}, {455, 93}, {503, 82}, {543, 57}, {587, 43}, {668, 31}}},
    {5,
     -1,
     0,
     {{238, 340}, {217, 422}, {206, 459}, {177, 509}, {170, 536}, {202, 570}, {217, 633}, {214, 681}}},
    // West of the wall the ring follows the railway towards the farms.
    {8, -1, 0, {{-208, 238}, {-155, 193}, {-135, 104}, {-96, 70}, {-72, 59}, {-9, 124}}},
    {7, -1, 0, {{-183, 81}, {-164, 18}, {-117, -26}, {-46, 1}, {-14, 38}, {35, 65}, {100, 44}}},
    {8,
     -1,
     0,
     {{-93, 301},
      {-121, 223},
      {-110, 123},
      {-72, 59},
      {-46, 1},
      {-77, -40},
      {-89, -82},
      {-104, -133},
      {-119, -135},
      {-166, -130},
      {-197, -121}}},
    {6, -1, 0, {{-67, -326}, {-87, -248}, {-64, -200}, {-107, -164}, {-107, -121}, {-124, -76}, {-200, -59}}},
    {8,
     -1,
     0,
     {{-209, -91},
      {-179, -124},
      {-116, -145},
      {-58, -149},
      {-20, -158},
      {-9, -182},
      {-28, -208},
      {-73, -239},
      {-142, -261}}},
    {5,
     -1,
     0,
     {{137, 54}, {83, -25}, {45, -51}, {28, -101}, {59, -129}, {133, -163}, {175, -184}, {233, -243}}},
    {8,
     -1,
     0,
     {{274, 123},
      {275, 72},
      {242, 4},
      {240, -52},
      {216, -119},
      {185, -165},
      {133, -163},
      {116, -207},
      {110, -239},
      {64, -273},
      {72, -313}}},
    {7,
     -1,
     0,
     {{-12, -305},
      {14, -250},
      {57, -214},
      {72, -193},
      {72, -149},
      {59, -129},
      {28, -101},
      {2, -84},
      {5, -56},
      {32, -4},
      {76, 44}}},
    {6, -1, 0, {{-240, 329}, {-123, 310}, {-13, 266}}},
    {6, -1, 0, {{-210, 453}, {-112, 436}, {-52, 409}, {-9, 403}}},
    {6, -1, 0, {{-95, 22}, {-36, 94}, {-22, 156}, {-5, 254}}},
    {7, -1, 0, {{-143, 528}, {-98, 553}, {-14, 589}}},
    {6,
     -1,
     0,
     {{-97, 70}, {-110, 37}, {-158, 16}, {-161, -44}, {-124, -76}, {-78, -82}, {-58, -110}, {-42, -150}}},
};
// Three half-widths of the old plan keep the same texel density
// through the northern reach and the houses beyond the west quay.
enum { PORT_SIZE = 3072, PORT_WEST = 264, PORT_NORTH = 330, PORT_SPAN = 990 };
enum { AVENUES = sizeof avenues / sizeof *avenues, KERB = 204 };
static t3_texture *boulevards;
static P junction(const Avenue *a, int j) { return quayside(a->corner[j][0], a->corner[j][1]); }
static int turns(const Avenue *a) {
  int i = 1;
  while (i < (int)(sizeof a->corner / sizeof a->corner[0]) && (a->corner[i][0] || a->corner[i][1]))
    i++;
  return i - 1;
}
// Rasterise once, independently of the view. Store premultiplied stone,
// river mask, coverage and distance to the kerb. The fourth channel
// is also the land-use test for the hundreds of thousands of addresses.
static void pave(P a, P b, float width, int road, float chain) {
  const float metres = (TOWN_SPAN * (PORT_SPAN / 660.f)) / PORT_SIZE;
  const float border = width + 33;
  P dir = t3_vec3_sub(b, a);
  float len = sqrtf(dot(dir, dir));
  dir = mul(dir, 1 / len);
  P origin = quayside(-PORT_WEST, -PORT_NORTH);
  int i0 = fmaxf(0, (fminf(a.x, b.x) - origin.x - border) / metres);
  int i1 = fminf(PORT_SIZE, 1 + (fmaxf(a.x, b.x) - origin.x + border) / metres);
  int j0 = fmaxf(0, (fminf(a.z, b.z) - origin.z - border) / metres);
  int j1 = fminf(PORT_SIZE, 1 + (fmaxf(a.z, b.z) - origin.z + border) / metres);
  for (int j = j0; j < j1; ++j) {
    float z = origin.z + (j + .5f) * metres - a.z;
    for (int i = i0; i < i1; ++i) {
      float x = origin.x + (i + .5f) * metres - a.x;
      float s = fminf(len, fmaxf(0, x * dir.x + z * dir.z));
      float dx = x - dir.x * s, dz = z - dir.z * s;
      float d2 = dx * dx + dz * dz;
      if (d2 >= border * border)
        continue;
      float d = sqrtf(d2);
      float inside = width - d;
      uint8_t *texel = (uint8_t *)boulevards->pixels + (j * PORT_SIZE + i) * 4;
      float score = KERB + 6 * inside;
      if (score <= texel[3])
        continue;
      if (inside > -6.5f) {
        float cover = turnProgress((inside + 6.5f) / 4.2f);
        float walk = 1 - turnProgress(.5f + inside / metres);
        float coping = turnProgress(1 - fabsf(inside + .67f) / 1.83f);
        float separation = turnProgress(1 - fabsf(d - 4.25f) / 1.22f);
        float dash = turnProgress((5 - fabsf(fmodf(chain + s, 13.f) - 6.5f)) * .55f);
        float open = turnProgress(fminf(s, len - s) / 31);
        float median = width > 9 ? turnProgress(1.33f - d * .43f) * open : 0;
        float seam = width > 9 ? separation * dash : turnProgress(1 - d * .66f);
        float tone = 52 + (road * 13 % 19) + 98 * walk + 63 * coping + open * 73 * seam - 23 * median;
        texel[0] = (uint8_t)(cover * tone + .5f);
        texel[2] = (uint8_t)(cover * 255 + .5f);
      }
      texel[3] = (uint8_t)fminf(255, score + .5f);
    }
  }
}
// A single, continuous water surface even in the shadow of a bridge.
// Interpolate the width separately so the west bend can open out by
// the piers without changing any of the ferry routes.
static float riverX(float v);
static float laneCurve(float a, float b, float c, float d, float t);
static float riverWidth(float v) {
  static const float width[] = {15, 15, 14, 15, 16, 14, 20, 23, 16, 16, 17, 19, 22, 14, 15, 17, 19,
                                21, 21, 22, 22, 22, 23, 23, 22, 23, 22, 21, 20, 21, 22, 21, 21, 25,
                                26, 23, 18, 16, 15, 15, 17, 19, 21, 23, 24, 26, 27, 26, 23, 21, 21};
  v += 340;
  int i = (int)fmaxf(1, fminf((sizeof width / sizeof *width) - 3, floorf(v / 20)));
  return laneCurve(width[i - 1], width[i], width[i + 1], width[i + 2], fminf(1, fmaxf(0, v / 20 - i)));
}
static void soundings(void) {
  for (int j = 0; j < PORT_SIZE; ++j) {
    float v = (j + .5f) * ((float)PORT_SPAN / PORT_SIZE) - PORT_NORTH;
    float mid = riverX(v), span = riverWidth(v);
    float slope = (riverX(v + 1) - riverX(v - 1)) * .5f;
    float toMetres = (TOWN_SPAN / 660.f) / sqrtf(1 + slope * slope);
    for (int i = 0; i < PORT_SIZE && i < (mid + span + PORT_WEST + 21) * (PORT_SIZE / (float)PORT_SPAN);
         ++i) {
      float u = (i + .5f) * ((float)PORT_SPAN / PORT_SIZE) - PORT_WEST;
      float dry = (fabsf(u - mid) - span) * toMetres;
      if (dry > 56)
        continue;
      uint8_t *p = (uint8_t *)boulevards->pixels + (j * PORT_SIZE + i) * 4;
      p[1] = (uint8_t)(255 * turnProgress(.5f - dry * .48f) + .5f);
      if (dry < 16 && p[3] < KERB) {
        float walkway = 1 - turnProgress((dry - 7.4f) * .12f);
        float value = 129 + 53 * turnProgress(1 - fabsf(dry - 2) * .35f);
        p[0] = (uint8_t)(p[0] + (value - p[0]) * walkway + .5f);
        p[2] = (uint8_t)(p[2] + (255 - p[2]) * walkway + .5f);
      }
      // Also keep the promenade free of intruding facades.
      p[3] = (uint8_t)fmaxf(p[3], fminf(255, KERB + 6 * (10 - dry)));
    }
  }
}
#include "courts.inc"
static void paveStreets(void) {
  boulevards = t3_data_texture_new(PORT_SIZE, PORT_SIZE, NULL);
  memset(boulevards->pixels, 0, PORT_SIZE * PORT_SIZE * 4);
  boulevards->generate_mipmaps = true;
  boulevards->min_filter = T3_LINEAR_MIPMAP_LINEAR;
  boulevards->mag_filter = T3_LINEAR;
  boulevards->wrap_s = boulevards->wrap_t = T3_CLAMP_TO_EDGE;
  for (int i = 0; i < AVENUES; ++i) {
    const Avenue *road = &avenues[i];
    float chain = 0;
    int end = turns(road);
    for (int j = 0; j < end; ++j) {
      P a = junction(road, j), b = junction(road, j + 1);
      pave(a, b, road->width, i, chain);
      P v = t3_vec3_sub(b, a);
      chain += sqrtf(dot(v, v));
    }
  }
  serviceRoads();
  soundings();
  cw_surface_set_texture(citySky, "sbsky", "boulevards", boulevards);
}
static bool inStreet(P base, float radius) {
  float x = (((base.x - TOWN_X) / TOWN_SPAN + .5f) * 660 + PORT_WEST) * (PORT_SIZE / (float)PORT_SPAN);
  float y = (((base.z - TOWN_Z) / TOWN_SPAN + .5f) * 660 + PORT_NORTH) * (PORT_SIZE / (float)PORT_SPAN);
  if (x < 0 || x >= PORT_SIZE || y < 0 || y >= PORT_SIZE)
    return false;
  const uint8_t *px = (const uint8_t *)boulevards->pixels + ((int)y * PORT_SIZE + (int)x) * 4;
  return px[3] >= KERB - 6 * radius;
}
