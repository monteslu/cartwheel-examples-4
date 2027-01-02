// Spur ridges follow the fracture direction of the bedrock. Build these
// from the water up, so no ledge can become an island in mid-air.
typedef struct {
  float x, station, crest, across, along, lean, bearing;
} Spur;
static const Spur ribs[] = {{-89, -582, 51, 21, 14, 7, .44f},    {-78, -590, 68, 9, 12, 1, -.67f},
                            {-68, -594, 62, 11, 17, 2, .5f},     {-58, -586, 42, 14, 12, -8, .7f},
                            {-49, -569, 26, 8, 11, -9, .53f},    {-53, -553, -15, 12, 9, 13, .12f},
                            {-35, -569, -9, 7, 14, -7, -.31f},   {-19, -585, -33, 11, 19, 17, -.265f},
                            {-8, -533, -43, 6, 14, -9, .14f},    {-1, -530, -51, 6, 7, -8, .5f},
                            {-32, -451, 55, 14, 19, 3, -.33f},   {-16, -450, 52, 10, 16, 4, -.11f},
                            {-9, -464, 39, 8, 15, -6, .51f},     {-6, -485, 4, 7, 6, 9, .52f},
                            {1, -453, 36, 19, 12, 16, .26f},     {4, -475, 13, 7, 19, 14, .28f},
                            {15, -467, 29, 9, 10, -3, -.3f},     {25, -462, 14, 11, 12, -6, .47f},
                            {28, -479, -12, 9, 18, -3, .29f},    {41, -493, -49, 6, 11, 5, -.196f},
                            {36, -426, 21, 15, 23, 8, -.575f},   {52, -422, 8, 6, 4, -4, .15f},
                            {70, -401, -9, 17, 27, 8, -.38f},    {93, -344, -37, 12, 23, 6, .37f},
                            {-145, -521, 91, 48, 38, 11, .089f}, {-117, -481, 62, 20, 39, 3, .542f},
                            {-102, -529, 38, 26, 29, 7, -.11f},  {-71, -548, 21, 15, 23, 3, .4f}};
static void fjord(void) {
  enum { SIDES = 43, BEDS = 38, LEDGES = 288 };
  static P column[BEDS][SIDES], plant[LEDGES];
  int trees = 0;
  unsigned save = seed;
  seed = 0xb9d553c8u;
  material(GRASS);
  for (unsigned k = 0; k < sizeof ribs / sizeof *ribs; k++) {
    const Spur *r = ribs + k;
    float angle = r->bearing;
    float co = cosf(angle), si = sinf(angle);
    float start = 6.28f * rnd();
    float rounded = .542f + .374f * rnd();
    float tilt = rnd() * .236f - .143f;
    float taper = .187f + .267f * rnd();
    float frost = .31f + .59f * rnd();
    float notch = .22f + .55f * rnd();
    for (int b = 0; b < BEDS; b++) {
      float t = (BEDS - 1 - b) / (float)(BEDS - 1);
      float y = r->crest - (r->crest + 144) * powf(t, 1.297f);
      float toe = 1 + .821f * ease((t - .683f) / .273f);
      float terrace = .513f * ease(t / .081f) + .349f * ease((t - .105f) / .209f) +
                      .265f * ease((t - notch + .07f) / .13f);
      float shift = r->lean * t * (1 + .271f * sinf(5.17f * t));
      for (int j = 0; j < SIDES; j++) {
        float a = start + 6.2831853f * (j + .116f * rand2(j, k)) / SIDES;
        float v = cosf(a), w = sinf(a);
        float facet = terrain(v * 1.69f + k, w * 1.83f);
        float vein = terrain(v * 5.72f + t * 2.38f, w * 4.92f - k * 2.57f + t * 2.17f);
        float scale =
            toe * (taper + terrace) * (.918f + .289f * facet + .196f * vein + .035f * rand2(j + k * 111, b));
        float u = copysignf(powf(fabsf(v), rounded), v) * scale * r->across;
        float z = copysignf(powf(fabsf(w), rounded), w) * scale * r->along;
        float fracture = .564f * rand2(b, k * 100 + j) + .733f * facet + frost * vein;
        float h = tilt * u - .121f * z + fracture * 1.129f;
        column[b][j] = PT(r->x + u * co - z * si + shift, y + h, -r->station + u * si + z * co);
      }
    }
    for (int b = 1; b < BEDS; b++) {
      float t = (BEDS - b - .5f) / BEDS;
      P centre = PT(r->x + r->lean * t, r->crest - (r->crest + 144) * powf(t, 1.297f), -r->station);
      for (int j = 0; j < SIDES; j++) {
        int n = (j + 1) % SIDES;
        P a = column[b - 1][j], c = column[b - 1][n], e = column[b][j], f = column[b][n];
        float exposure = .718f + .314f * terrain(a.x * .083f + a.y * .031f, a.z * .051f);
        float deep = exposure * (.72f + .286f * ease(dot(t3_vec3_sub(e, a), PT(0, 1, 0)) * .247f));
        face(a, c, e, centre, 211, deep, false);
        face(c, e, f, centre, 211, deep, false);
        if (b == BEDS - 1) {
          P top = PT(r->x, r->crest + .219f, -r->station);
          P sunken = add(top, PT(0, -1.473f, 0));
          face(e, f, top, sunken, 211, .886f + .083f * rand2(j, k), false);
          if (trees < LEDGES && rnd() > .623f && top.y > -36 && top.x < 58) {
            P root = add(mul(top, .29f), add(mul(e, .31f), mul(f, .4f)));
            if (fabsf(root.x - road(-root.z)) > 13.1f)
              plant[trees++] = root;
          }
        }
      }
    }
  }
  material(FLORA);
  for (int k = 0; k < trees; k++) {
    P root = plant[k];
    float slump = ease((root.y + 36) / 91);
    float size = (2.273f + 4.07f * rnd()) * (.574f + .88f * slump);
    ridgeFir(root, size, false);
  }
  flush();
  seed = save;
}
