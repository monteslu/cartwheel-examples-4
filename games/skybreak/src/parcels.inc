// The town is assembled from surveys at three different scales. Keep
// their ground plans from running through one another at the seams.
// Store each oriented plot in the square containing its centre. All
// existing plans are small enough to check just the eight neighbours.
typedef struct Parcel {
  P centre, east, north;
  float radius;
  unsigned next;
} Parcel;
enum { CITY_GRID = 128, LOT_METRES = 96, MAX_PARCELS = 48000 };
static unsigned neighbours[CITY_GRID][CITY_GRID], parcelCount;
static Parcel parcel[MAX_PARCELS];
static void clearParcels(void) {
  memset(neighbours, 0, sizeof neighbours);
  parcelCount = 0;
}
static bool clearWall(P diff, P axis, const Parcel *b) {
  return fabsf(dot(diff, axis)) >= dot(axis, axis) + fabsf(dot(b->east, axis)) + fabsf(dot(b->north, axis));
}
static bool fitsSite(P centre, P u, P v, bool reserve) {
  float radius = sqrtf(dot(u, u) + dot(v, v));
  if (radius > LOT_METRES * .5f)
    CW_FATAL("Plot exceeds survey cell");
  Parcel site = {centre, u, v, radius, 0};
  int x = (int)floorf(centre.x / LOT_METRES), z = (int)floorf(centre.z / LOT_METRES);
  for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) {
      unsigned k = neighbours[(z + j) & (CITY_GRID - 1)][(x + i) & (CITY_GRID - 1)];
      while (k) {
        const Parcel *p = parcel + k;
        P diff = t3_vec3_sub(centre, p->centre);
        float reach = p->radius + radius;
        if (dot(diff, diff) < reach * reach && !clearWall(diff, u, p) && !clearWall(diff, v, p) &&
            !clearWall(diff, p->east, &site) && !clearWall(diff, p->north, &site))
          return false;
        k = p->next;
      }
    }
  if (reserve) {
    if (parcelCount + 1 >= MAX_PARCELS)
      CW_FATAL("Too many city plots");
    unsigned *cell = &neighbours[z & (CITY_GRID - 1)][x & (CITY_GRID - 1)];
    site.next = *cell;
    parcel[++parcelCount] = site;
    *cell = parcelCount;
  }
  return true;
}
