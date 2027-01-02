// Project the roof survey onto the actual street frontage. The grid
// only has to find addresses within walking distance of a given road.
enum { BLOCK_LIMIT = 2048, ROADS_PER_TOWN = 32768, POST_GRID = 64, POST_SPAN = 100 };
typedef struct {
  P origin, tangent;
  float span, width, start, end;
} Street;
typedef struct {
  uint16_t street, next;
} Post;
static Street addressBook[BLOCK_LIMIT];
static Post posts[ROADS_PER_TOWN];
static uint16_t postGrid[POST_GRID][POST_GRID];
static int streetsTotal, postCount, mainStreets;
static int districtCell(float v) { return (int)floorf(v / POST_SPAN); }
static void markFront(P a, P b, float width) {
  P run = t3_vec3_sub(b, a);
  float span = sqrtf(dot(run, run));
  if (streetsTotal == BLOCK_LIMIT || span < 1)
    CW_FATAL("Invalid street plan");
  addressBook[streetsTotal] = (Street){a, mul(run, 1 / span), span, width, 0, 0};
  int z0 = districtCell(fminf(a.z, b.z) - 45), z1 = districtCell(fmaxf(a.z, b.z) + 45);
  int x0 = districtCell(fminf(a.x, b.x) - 45), x1 = districtCell(fmaxf(a.x, b.x) + 45);
  for (int j = z0; j <= z1; j++)
    for (int i = x0; i <= x1; i++) {
      if (postCount + 1 == ROADS_PER_TOWN)
        CW_FATAL("Too many frontage links");
      uint16_t *head = &postGrid[j & (POST_GRID - 1)][i & (POST_GRID - 1)];
      posts[++postCount] = (Post){(uint16_t)streetsTotal, *head};
      *head = (uint16_t)postCount;
    }
  streetsTotal++;
}
static float surveyCoord(const uint8_t *p) { return (int16_t)(p[0] + 256 * p[1]) / 7.f; }
static void serviceRoads(void) {
  streetsTotal = postCount = 0;
  memset(postGrid, 0, sizeof postGrid);
  for (int i = 0; i < AVENUES; i++) {
    const Avenue *r = avenues + i;
    for (int j = 0; j < turns(r); j++)
      if (j != r->deck)
        markFront(junction(r, j), junction(r, j + 1), r->width);
  }
  mainStreets = streetsTotal;
  cw_res file = cw_res_load("courts.bin", CW_RES_BINARY);
  const cw_blob *lines = cw_res_blob(file);
  if (!lines || !lines->len || lines->len % 12)
    CW_FATAL("Missing courtyard plan");
  P zero = quayside(0, 0);
  for (size_t i = 0; i < lines->len; i += 12) {
    const uint8_t *p = lines->data + i;
    P a = add(zero, PT(surveyCoord(p), 0, surveyCoord(p + 2)));
    P b = add(zero, PT(surveyCoord(p + 4), 0, surveyCoord(p + 6)));
    float w = (p[8] + 256 * p[9]) * .01f;
    markFront(a, b, w);
    addressBook[streetsTotal - 1].start = p[10] * .1f;
    addressBook[streetsTotal - 1].end = p[11] * .1f;
    pave(a, b, w, (int)(i / 12), 0);
  }
  cw_res_release(file);
}
static const Street *frontage(P p, float *offset) {
  uint16_t start = postGrid[districtCell(p.z) & (POST_GRID - 1)][districtCell(p.x) & (POST_GRID - 1)];
  const Street *front = NULL;
  float best = 32;
  for (int i = start; i; i = posts[i].next) {
    const Street *road = &addressBook[posts[i].street];
    P difference = t3_vec3_sub(p, road->origin);
    float along = dot(difference, road->tangent);
    if (along < 2 || along > road->span - 2)
      continue;
    float across = road->tangent.x * difference.z - road->tangent.z * difference.x;
    float d = fabsf(across) - road->width;
    if (d < best) {
      best = d;
      front = road;
      *offset = across;
    }
  }
  return front;
}
