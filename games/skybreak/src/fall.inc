// Cut to a tracking shot at the instant a wheel leaves the playable
// line. Slow the last fraction of a second into a still photograph.
// Keep g at the impact frame for rewind, scores and the ghost.
static float fallTime(void) {
  float remaining = 1 - g.fallTicks / 72.f;
  return 1 - remaining * remaining;
}
// Measure distance over the same six strips that join the grass verge
// to the cliff. The neighbouring wall can be nearly vertical, or it can
// be a rolling pasture. Continuing ground() past the edge misses both.
static P fallSurface(float s, float reach) {
  int side = -mountainSide();
  P p = flank(s, side, 0);
  for (int j = 1; j <= 6; ++j) {
    P q = flank(s, side, j);
    P d = difference(q, p);
    float span = hypotf(hypotf(d.x, d.z), d.y);
    if (reach < span)
      return add(p, mul(d, reach / span));
    reach -= span;
    p = q;
  }
  return p;
}
static float fallTravel(void) {
  float d = fminf(4.22f, 1.31f + .19f * g.speed);
  if (g.missedGap) {
    int i = (int)floorf(g.s / 45 + .5f);
    float toWall = wheelDistance(45 * i + gap(route, i)) - wheelDistance(g.s);
    d = fminf(d, fmaxf(0, .46f * toWall));
  }
  return d * fallTime();
}
// Retain the little piece of the render mesh around the exit. The
// outside edge follows a different axis from the centreline, so a
// nearest-station estimate can put the cyclist inside a folded bank.
enum { REGION = 32, COLUMNS = 23 };
typedef struct {
  P a, b, c, d;
  float left, right, nearZ, farZ;
} Facet;
static Facet verge[REGION * 2 * COLUMNS * 2];
static int facets;
static void mapFall(void) {
  static int mapped = -1, frame;
  int here = (int)floorf(g.s * 4);
  if (mapped == route && here == frame)
    return;
  mapped = route;
  frame = here;
  int left = cuts(-1) + 10, right = cuts(1) + 10;
  P row[2][COLUMNS * 2 + 1];
  facets = 0;
  for (int f = here - REGION; f <= here + REGION; f++) {
    float s = f * .25f;
    if (s < -5 || s > length(route) + 60)
      continue;
    P *now = row[f & 1] + COLUMNS, *previous = row[1 - (f & 1)] + COLUMNS;
    for (int j = -left; j <= right; j++)
      now[j] = cutPoint(s, j);
    if (f == here - REGION || s <= -5 || washout(s - .125f))
      continue;
    for (int j = -left; j < right; j++) {
      P a = previous[j], b = previous[j + 1], c = now[j], d = now[j + 1];
      float x1 = fminf(fminf(a.x, b.x), fminf(c.x, d.x)), x2 = fmaxf(fmaxf(a.x, b.x), fmaxf(c.x, d.x));
      float z1 = fminf(fminf(a.z, b.z), fminf(c.z, d.z)), z2 = fmaxf(fmaxf(a.z, b.z), fmaxf(c.z, d.z));
      verge[facets++] = (Facet){a, b, c, d, x1, x2, z1, z2};
    }
  }
}
static float faceHeight(P a, P b, P c, P p) {
  P q = difference(p, a), u = difference(b, a), v = difference(c, a);
  float det = u.x * v.z - v.x * u.z;
  if (fabsf(det) < .000001f)
    return -1e6f;
  float x = (q.x * v.z - q.z * v.x) / det, y = (u.x * q.z - u.z * q.x) / det;
  if (x < -.0001f || y < -.0001f || x + y > 1.0001f)
    return -1e6f;
  return a.y + x * u.y + y * v.y;
}
static float terrainClearance(P p) {
  float floor = -1e6f;
  for (int i = 0; i < facets; i++) {
    const Facet *f = &verge[i];
    if (p.x < f->left || p.x > f->right || p.z < f->nearZ || p.z > f->farZ)
      continue;
    floor = fmaxf(floor, faceHeight(f->a, f->b, f->c, p));
    floor = fmaxf(floor, faceHeight(f->d, f->b, f->c, p));
  }
  return p.y - floor;
}
// When the rear steps out on a bench, the uphill tyre can hit the
// bank while the fork is already hanging over empty space. Check both
// treads, including the leading arc, against the inclined surface.
static float tyreRoom(P p, float z) {
  float closest = 100;
  for (int i = -3; i <= 3; i++) {
    float a = i * .51f;
    P rubber = PT(0, .372f * (1 - cosf(a)), z + .372f * sinf(a));
    P worldPoint = add(p, t3_vec3_apply_quat(rubber, player->quaternion));
    closest = fminf(closest, terrainClearance(worldPoint));
  }
  return closest;
}
static void loseGrip(void) {
  mapFall();
  float t = fallTime();
  float stride = fmaxf(1, wheelDistance(g.s + .5f) - wheelDistance(g.s - .5f));
  float s = g.s + fallTravel() / stride;
  float slope = incline(s);
  float angle = bearing(s);
  float out = -mountainSide();
  float slip = (.84f + .19f * fabsf(g.slide)) * t;
  P p;
  float tip, bank;
  if (g.missedGap) {
    // Stay between the lips, even when a short jump comes down just
    // shy of the far edge. The fork drops before the back wheel.
    p = ground(s, g.x + .18f * g.slide * t);
    float room = fallTravel() / fmaxf(.001f, t);
    float drop = turnProgress(room / 1.8f);
    p.y -= drop * (.11f * t + 1.46f * t * t);
    tip = (.44f + .48f * drop) * t;
    bank = .4f * t * out;
  } else {
    p = fallSurface(s, slip);
    float edge = ground(s, out * (g.trail ? trailEdge(route, s) : downhillEdge(route, s))).y;
    // Suspended wheels follow their tangent over a sudden break in
    // the terrain. On a shelf, contact supports the bike instead.
    p.y = fmaxf(p.y, edge - .46f * slip - .88f * t * t);
    tip = .22f * t;
    bank = .83f * t * out;
  }
  float lift = fmaxf(0, g.height * (g.trail ? 1 : 1.65f) + .22f * g.lift * t - .73f * t * t);
  p = add(p, mul(uphillNormal(s, slope), lift + .08f * t));
  float yaw = .08f * g.slide + (g.missedGap ? .16f : .53f) * out * t;
  for (int pass = 0; pass < 3; pass++) {
    pose(player, slope + tip - .16f * lift, -angle, -yaw / 6.2831853f,
         .62f * g.bankRoll - .25f * g.lean - bankAngle(s) - bank);
    if (g.missedGap)
      break;
    float front = tyreRoom(p, -.799f), rear = tyreRoom(p, .433f);
    if (pass == 2) {
      P head = add(p, t3_vec3_apply_quat(PT(0, 1.56f, -.58f), player->quaternion));
      float depth = fminf(fminf(front, rear), terrainClearance(head) - .51f);
      p.y += fminf(2.25f, fmaxf(0, .027f - depth));
    } else if (fminf(front, rear) < 0)
      tip += .21f * tanhf(1.83f * (front - rear));
    else
      break;
  }
  t3_object_set_position(player, p.x, p.y, p.z);
}
static float fallZoom(void) {
  return finishShot == 2 ? 1.93f : finishShot == 1 ? 1.51f : 1.27f + .31f * fallTime();
}
static float raiseLens(P focus, P camera) {
  float lift = 0;
  P ray = difference(camera, focus);
  for (int i = 3; i <= 10; i++) {
    float u = i * .1f;
    float gap = terrainClearance(add(focus, mul(ray, u)));
    float clearance = .85f + .36f * u;
    lift = fmaxf(lift, (clearance - gap) / u);
  }
  return fminf(lift, 4.7f);
}
static P fallCamera(float *facing, float *pitch) {
  float t = fallTime();
  float s = g.s, angle = bearing(s), slope = incline(s);
  P up = uphillNormal(s, slope);
  P down = add(along(angle, cosf(slope)), PT(0, -sinf(slope), 0));
  float swing = finishShot == 2 ? -.78f : finishShot == 1 ? 2.33f : .59f + .63f * t;
  float reach = finishShot == 1 ? 4.65f : 3.98f;
  float high = finishShot == 1 ? 2.36f : 1.44f + .39f * (1 - t);
  P arm = add(mul(down, -cosf(swing)), lateral(angle, mountainSide() * sinf(swing)));
  P target = flipCentre(player);
  P camera = add(target, add(mul(arm, reach), mul(up, high)));
  if (!g.missedGap || finishShot)
    camera.y += raiseLens(target, camera);
  P ray = difference(target, camera);
  float horiz = hypotf(ray.x, ray.z);
  float frame = finishHidden ? 0 : turnProgress((g.fallTicks - 22) / 41.f);
  float offset = atan2f(frame * .46f * hypotf(horiz, ray.y), horiz * fallZoom());
  *facing = atan2f(ray.x, -ray.z) + offset;
  *pitch = atan2f(-ray.y, horiz * cosf(offset));
  return camera;
}
