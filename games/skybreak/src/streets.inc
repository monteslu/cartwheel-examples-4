// The airborne camera can resolve a kerb, even though it only occupies
// a fraction of a sample in the land-use map. Join both edges at the
// bisector of each bend. Keep distance along the same survey as traffic.
static P vergeAt(const Avenue *road, int i) {
  int a = i ? i - 1 : i, b = i == turns(road) ? i - 1 : i;
  P incoming = unit(t3_vec3_sub(junction(road, a + 1), junction(road, a)));
  P outgoing = unit(t3_vec3_sub(junction(road, b + 1), junction(road, b)));
  P tangent = unit(add(incoming, outgoing));
  return mul(PT(-tangent.z, 0, tangent.x), 1 / fmaxf(.55f, dot(tangent, outgoing)));
}
static float roadCross(P a, P b) { return a.x * b.z - a.z * b.x; }
typedef struct {
  float s, clearance;
} CrossStreet;
// Many side roads meet the middle of a longer boulevard. Find these
// intersections in the survey rather than painting lines across them.
static int approaches(CrossStreet *cuts, int cap, const Avenue *route, P origin, P axis, float span) {
  int n = 0;
  for (int i = 0; i < AVENUES; ++i) {
    const Avenue *other = &avenues[i];
    if (other == route)
      continue;
    for (int j = 0; j < turns(other); ++j) {
      if (other->deck == j)
        continue;
      P a = junction(other, j), b = junction(other, j + 1);
      P along = t3_vec3_sub(b, a);
      float den = roadCross(axis, along);
      if (fabsf(den) < .001f)
        continue;
      P diff = t3_vec3_sub(a, origin);
      float s = roadCross(diff, along) / den;
      if (s < -38 || s > span + 38)
        continue;
      float t = roadCross(diff, axis) / den;
      float length = sqrtf(dot(along, along));
      if (t * length < -route->width || (t - 1) * length > route->width)
        continue;
      float clearance = other->width * fminf(1.73f, length / fabsf(den)) + 1.91f;
      if (n >= cap)
        CW_FATAL("Too many crossroads on one span");
      cuts[n++] = (CrossStreet){s, clearance};
    }
  }
  return n;
}
typedef struct {
  P left, right;
  Tint survey;
  float width, chain;
} RoadEdge;
static void roadCorner(RoadEdge edge, bool right) {
  vertex(right ? edge.right : edge.left, edge.survey, right ? edge.width : -edge.width, edge.chain);
}
static void streetSurface(void) {
  for (int i = 0; i < AVENUES; i++) {
    const Avenue *road = &avenues[i];
    float chain = 0;
    for (int j = 0; j < turns(road); ++j) {
      P a = junction(road, j), b = junction(road, j + 1);
      P along = t3_vec3_sub(b, a);
      float span = sqrtf(dot(along, along));
      if (road->deck == j) {
        chain += span;
        continue;
      }
      float width = road->width + (road->width > 7 ? 3.7f : 2.51f);
      P l = mul(vergeAt(road, j), width), r = mul(vergeAt(road, j + 1), width);
      CrossStreet cuts[32];
      int ncuts = approaches(cuts, 32, road, a, mul(along, 1 / span), span);
      int steps = ncuts ? (int)ceilf(span / 4.0f) : 1;
      RoadEdge prev = {0};
      for (int k = 0; k <= steps; k++) {
        float t = (float)k / steps;
        float s = span * t;
        float clearance = 36;
        for (int c = 0; c < ncuts; c++)
          clearance = fminf(clearance, fabsf(s - cuts[c].s) - cuts[c].clearance);
        P centre = add(a, mul(along, t));
        P out = add(mul(l, 1 - t), mul(r, t));
        // Reserve stone.r > 16 for the surveyed pavement. Pack the
        // gutter, distance to the nearest junction and asphalt albedo.
        Tint finish = {16 + road->width, clearance, .074f + .0037f * (i * 11 % 9)};
        RoadEdge edge = {t3_vec3_sub(centre, out), add(centre, out), finish, width, chain + s};
        if (k) {
          roadCorner(prev, false);
          roadCorner(prev, true);
          roadCorner(edge, true);
          roadCorner(edge, true);
          roadCorner(edge, false);
          roadCorner(prev, false);
        }
        prev = edge;
      }
      chain += span;
    }
  }
  // Residential lanes have narrower footways, no centre line and
  // shorter sight lines. Stop short of the gutters at their junctions.
  for (int i = mainStreets; i < streetsTotal; i++) {
    const Street *road = addressBook + i;
    float width = road->width + 1.49f;
    P side = PT(-road->tangent.z * width, 0, road->tangent.x * width);
    float start = fmaxf(0, road->start - 2.48f);
    float end = road->span - fmaxf(0, road->end - 1.5f);
    RoadEdge prev = {0};
    for (int j = 0; j < 4; j++) {
      float distance = j == 0 ? start : j == 1 ? start + 5.21f : j == 2 ? end - 5.21f : end;
      P centre = add(road->origin, mul(road->tangent, distance));
      Tint survey = {16 + road->width, j == 0 || j == 3 ? -2 : 3, -.063f - .006f * (i * 7 % 12)};
      RoadEdge edge = {t3_vec3_sub(centre, side), add(centre, side), survey, width, distance};
      if (j) {
        roadCorner(prev, false);
        roadCorner(prev, true);
        roadCorner(edge, true);
        roadCorner(edge, true);
        roadCorner(edge, false);
        roadCorner(prev, false);
      }
      prev = edge;
    }
    if (road->end == 0 && i % 7 < 2) {
      P centre = add(road->origin, mul(road->tangent, end));
      float radius = width * (1.17f + .069f * (i % 5));
      Tint finish = {16 + radius, 3, -.084f};
      P last = add(centre, PT(radius, 0, 0));
      for (int k = 1; k <= 14; ++k) {
        float a = 6.28318531f * k / 14;
        P edge = add(centre, PT(radius * cosf(a), 0, radius * sinf(a)));
        vertex(centre, finish, 0, 0);
        vertex(last, finish, radius + .97f, 0);
        vertex(edge, finish, radius + .97f, 0);
        last = edge;
      }
    }
  }
}
