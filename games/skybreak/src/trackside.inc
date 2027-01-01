// Find a fixed vantage that clears the entire replay, including corners
// that are well behind the live camera. Project each silhouette edge into
// XZ. Its intersection with a sightline gives the minimum lens height
// by similar triangles. The columns include the shoulder and the folds
// below the dirt, since the wide turn can put both in front of the rider.
typedef struct {
  P from, ray;
} Sightline;
static float sightCross(P a, P b) { return a.x * b.z - a.z * b.x; }
static float clearEdge(Sightline view, P a, P b, float level) {
  P edge = t3_vec3_sub(b, a);
  float det = sightCross(view.ray, edge);
  if (fabsf(det) < .00001f)
    return level;
  P local = t3_vec3_sub(a, view.from);
  float t = sightCross(local, edge) / det;
  if (t <= .002f || t >= 1)
    return level;
  float u = sightCross(local, view.ray) / det;
  if (u < 0 || u > 1)
    return level;
  // On the narrow benches the tall verge can cover the bike from
  // the cranks down. Let the ray clear that grass beyond the rut.
  float rise = .174f;
  if (route != CROWNLINE && !bareRock()) {
    float distance2 = t * t * (view.ray.x * view.ray.x + view.ray.z * view.ray.z);
    rise += .295f * turnProgress(distance2 / 2.25f);
  }
  return fmaxf(level, view.from.y + (local.y + u * edge.y + rise) / t);
}
static P sightBike(const Ride *r) {
  P at = ground(r->s, r->x);
  float jump = r->trail ? 0 : r->height * 1.65f;
  float slope = incline(r->s);
  at.y += (r->trail ? r->height : 0) + jump * cosf(slope);
  // Clear the bottom of the frame, below the waist. Aim higher when
  // the bike is on the steepest grade to keep a ground-level view.
  return add(add(at, along(bearing(r->s), jump * sinf(slope))), mul(uphillNormal(r->s, slope), .65f));
}
enum { SIGHT_SAMPLES = HISTORY / 9 + 3, SIGHT_POSTS = 29 };
static void sightRow(P *row, int k) {
  row[0] = ground(k, 0);
  for (int sign = -1; sign <= 1; sign += 2) {
    int col = sign > 0 ? 15 : 1;
    row[col++] = ground(k, sign * margin(k, sign));
    row[col++] = flank(k, sign, 0);
    row[col++] = flank(k, sign, 2);
    row[col++] = flank(k, sign, 4);
    P *slope = section(sign, k);
    for (int j = 0; j < 10; j++)
      row[col++] = slope[j];
  }
}
static P chooseTripod(float mark) {
  P point[SIGHT_SAMPLES];
  int count = 0;
  for (int tick = oldest; tick < replayEnd(); tick += 9)
    point[count++] = sightBike(&history[tick % HISTORY].bike);
  point[count++] = sightBike(liveBike.phase == FALL ? &history[latest % HISTORY].bike : &liveBike);
  int start = (int)history[oldest % HISTORY].bike.s - 4;
  int end = (int)fminf(length(route), liveBike.s + 6);
  int side = -mountainSide();
  float reach = 9.3f + .56f * shoulder(mark, side);
  P base = ground(mark, 0);
  base.y += 1.84f;
  P best = base;
  float cost = 1e9f;
  // Try a wider angle out over the drop before raising the lens. This
  // is only evaluated on placement, never while playing back a shot.
  for (int attempt = 0; attempt < 3; attempt++) {
    float distance = reach * (1 + attempt * .86f);
    P lens = add(base, lateral(bearing(mark), side * distance));
    float score = .42f * (distance - reach);
    if (score >= cost)
      break;
    P rows[2][SIGHT_POSTS];
    sightRow(rows[0], start);
    for (int k = start + 1; k <= end && score + lens.y - base.y < cost; k++) {
      P *row = rows[(k - start) & 1], *before = rows[1 - ((k - start) & 1)];
      sightRow(row, k);
      for (int i = 0; i < count; i++) {
        Sightline ray = {point[i], t3_vec3_sub(lens, point[i])};
        for (int j = 0; j < SIGHT_POSTS; j++) {
          lens.y = clearEdge(ray, before[j], row[j], lens.y);
          if (j)
            lens.y = clearEdge(ray, row[j == 15 ? 0 : j - 1], row[j], lens.y);
        }
      }
    }
    score += lens.y - base.y;
    if (score < cost) {
      best = lens;
      cost = score;
    }
  }
  return best;
}
