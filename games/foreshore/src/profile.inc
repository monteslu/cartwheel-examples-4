// The high road flows into the original coast before the first bend.
// Knots prescribe direction and downhill grade. Integrating a cosine
// change of slope gives each turn a continuous approach and exit.
static float coastalRoad(float s) {
  return 18 * sinf(.017f * s + .38f) + 7.8f * sinf(.041f * s - 1.8f) + 5 * sinf(.029f * s + 1);
}
static float coastalGrade(float s) { return -.102f * s + 1.65f * cosf(.033f * s); }
typedef struct {
  float s, direction, downhill, x, y;
} Profile;
static Profile pass[] = {
    {-164, 0, 0, 0, 0},          {-221, -.314f, .111f, 0, 0}, {-308, .725f, .204f, 0, 0},
    {-391, -.379f, .169f, 0, 0}, {-456, .318f, .054f, 0, 0},  {-594, .318f, .054f, 0, 0},
    {-674, -.574f, .164f, 0, 0}, {-734, .257f, .186f, 0, 0},  {-802, -.445f, .074f, 0, 0},
    {-881, .655f, .195f, 0, 0},  {-946, -.164f, .112f, 0, 0}, {-1017, -.456f, .162f, 0, 0},
    {-1260, .474f, .136f, 0, 0},
};
enum { KNOTS = sizeof pass / sizeof *pass };
static void survey(void) {
  Profile *a = pass;
  float at = a->s;
  a->x = coastalRoad(at);
  a->y = coastalGrade(at);
  a->direction = .5f * (coastalRoad(at + 1) - coastalRoad(at - 1));
  a->downhill = .5f * (coastalGrade(at - 1) - coastalGrade(at + 1));
  for (int k = 1; k < KNOTS; k++) {
    Profile *b = pass + k;
    float d = (a->s - b->s) * .5f;
    b->x = a->x - d * (a->direction + b->direction);
    b->y = a->y + d * (a->downhill + b->downhill);
    a = b;
  }
}
static float gradePass(float s, bool elevation) {
  if (!pass[0].downhill)
    survey();
  int j = 1;
  while (j + 1 < KNOTS && pass[j].s > s)
    j++;
  const Profile *a = pass + j - 1, *b = a + 1;
  float d = a->s - s, length = a->s - b->s;
  float angle = 3.14159265f * d / length;
  float bend = .5f * d - .15915494f * length * sinf(angle);
  return elevation ? a->y + d * a->downhill + bend * (b->downhill - a->downhill)
                   : a->x - d * a->direction - bend * (b->direction - a->direction);
}
float road(float s) { return s < pass[0].s ? gradePass(s, false) : coastalRoad(s); }
float grade(float s) { return s < pass[0].s ? gradePass(s, true) : coastalGrade(s); }
// Convert forward speed into distance along this curving descent.
// The centre-line distance drives the timer and the finish approach.
static float metres[1 + PASS_FINISH - PASS_START];
static float scale[1 + PASS_FINISH - PASS_START];
static void measurePass(void) {
  float here = PASS_START;
  float x = road(here), y = grade(here);
  for (int i = 1; i <= PASS_FINISH - PASS_START; i++) {
    float next = here + i;
    float u = road(next), v = grade(next);
    float length = hypotf(1.f, hypotf(u - x, v - y));
    metres[i] = metres[i - 1] + length;
    scale[i - 1] = 1 / length;
    x = u;
    y = v;
  }
  scale[PASS_FINISH - PASS_START] = scale[PASS_FINISH - PASS_START - 1];
}
static float chain(const float *table, float s) {
  if (!metres[1])
    measurePass();
  if (s <= PASS_START)
    return table[0];
  if (s >= PASS_FINISH)
    return table[PASS_FINISH - PASS_START];
  int i = (int)(s - PASS_START);
  if (i >= PASS_FINISH - PASS_START)
    return table[PASS_FINISH - PASS_START];
  return table[i] + (table[i + 1] - table[i]) * (s - (i + PASS_START));
}
float passMetres(float s) { return chain(metres, s); }
static float descent(float s) { return chain(scale, s); }
// Wind builds between the two bridge towers. Use the moving air at
// the local station, so both riders feel the same gust at a given tick.
float passWind(float s, int tick) {
  if (s < -604 || s > -446)
    return 0;
  float left = fminf(1, (s + 604) / 34.f);
  float right = fminf(1, (-446 - s) / 28.f);
  float a = left * right;
  float t = tick / 60.f;
  float breeze = 2.97f + 1.35f * sinf(2.13f * t - .062f * s) + .68f * sinf(.61f * t + .147f * s);
  return a * a * (3 - 2 * a) * breeze;
}
