// Project the camera arm onto the real hillside. Each crossing gives
// the minimum height at which the lens can still see the rider.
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
  if (!bareRock()) {
    float distance2 = t * t * (view.ray.x * view.ray.x + view.ray.z * view.ray.z);
    // Bracken grows to knee height on Crownline. Leave more headroom
    // at the camera end of the arm so stems can't sweep across the lens.
    float verge = route == CROWNLINE ? .58f : .295f;
    rise += verge * turnProgress(distance2 / 2.25f);
  }
  return fmaxf(level, view.from.y + (local.y + u * edge.y + rise) / t);
}

// The live trick camera can cross several metres of rock on the inside
// of a bend. Check both the trail and the folded apron above it. Extend
// the test past the lens so we can start to clear an approaching ridge
// even when the camera is between two mesh edges.
static P clearBoom(float s, P target, P lens) {
  const float reach = 1.27f;
  Sightline eye = {target, mul(difference(lens, target), reach)};
  int side = mountainSide();
  float minY = target.y + (lens.y - target.y) * reach;
  const float start = minY;
  P rows[2][11];
  int first = (int)s - 13;
  for (int i = 0; i <= 23; ++i) {
    int k = first + i;
    P *row = rows[i & 1], *prev = rows[1 - (i & 1)];
    row[0] = ground(k, 0);
    row[1] = ground(k, side * margin(k, side));
    row[2] = flank(k, side, 0);
    for (int j = 1; j <= 5; j++)
      row[2 + j] = flank(k, side, j);
    for (int j = 0; j < 3; j++)
      row[8 + j] = section(side, k)[j];
    for (int j = 0; j < 11; ++j) {
      if (j)
        minY = clearEdge(eye, row[j - 1], row[j], minY);
      if (i)
        minY = clearEdge(eye, prev[j], row[j], minY);
    }
  }
  if (minY > start)
    lens.y = target.y + (minY - target.y) / reach;
  return lens;
}
