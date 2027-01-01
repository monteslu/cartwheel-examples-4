// Intersect the rendered road with the plane through both wheels.
// Slip, lean and suspension travel can put the two tyres on opposite
// sides of a bank. Pitch and heave in this plane without changing yaw.
typedef struct {
  float t, y, across, road;
} ProfilePoint;
typedef struct {
  ProfilePoint a, b;
} ProfileEdge;
typedef struct {
  int count;
  ProfileEdge edge[2 * ROWS * MAX_COLS];
} WheelPath;
typedef struct {
  float x, y, z, across, road;
} SectionVertex;
static ProfilePoint axleCut(SectionVertex a, SectionVertex b) {
  float f = a.x / (a.x - b.x);
  return (ProfilePoint){a.z + f * (b.z - a.z), a.y + f * (b.y - a.y), a.across + f * (b.across - a.across),
                        a.road + f * (b.road - a.road)};
}
static void sectionCut(WheelPath *path, SectionVertex a, SectionVertex b, SectionVertex c) {
  bool ab = (a.x < 0) != (b.x < 0), ac = (a.x < 0) != (c.x < 0);
  if (!ab && !ac)
    return;
  ProfilePoint l = ab ? axleCut(a, b) : axleCut(b, c);
  ProfilePoint r = ac ? axleCut(a, c) : axleCut(b, c);
  if (fminf(l.t, r.t) > 1.7f || fmaxf(l.t, r.t) < -1.38f)
    return;
  path->edge[path->count++] = (ProfileEdge){l, r};
}
static void cutTrail(WheelPath *path, P origin, P x, P up, P forward, float s) {
  SectionVertex lines[2][MAX_COLS + 1];
  int first = (int)floorf(4 * s) - ROWS / 2, cols = contactCols();
  path->count = 0;
  for (int j = 0; j <= ROWS; j++) {
    const Receiver *row = receiverAt(first + j, cols);
    float road = wheelDistance(.25f * (first + j));
    SectionVertex *here = lines[j & 1], *prev = lines[1 - (j & 1)];
    for (int i = 0; i <= cols; i++) {
      P p = difference(row->points[i], origin);
      p.y -= .009f; // Undo the shadow receiver bias.
      here[i] = (SectionVertex){dot(p, x), dot(p, up), dot(p, forward), row->across[i], road};
      if (i && j && row->open) {
        sectionCut(path, prev[i - 1], prev[i], here[i - 1]);
        sectionCut(path, here[i], prev[i], here[i - 1]);
      }
    }
  }
}
typedef struct {
  float height, t, across, road;
  bool supported;
} Touch;
static Touch tyreSupport(const WheelPath *path, float axle) {
  const float radius = .371f;
  Touch best = {.height = -10};
  for (int i = 0; i < path->count; i++) {
    ProfilePoint a = path->edge[i].a, b = path->edge[i].b;
    float lo = fminf(a.t, b.t) - axle, hi = fmaxf(a.t, b.t) - axle;
    if (lo > radius || hi < -radius)
      continue;
    // On the segment, maximise road height plus the lower half
    // of the rolling circle. The maximum is either a tangency or
    // an endpoint, including an edge shared by two triangles.
    float span = b.t - a.t, rise = b.y - a.y;
    float t = lo, y = fmaxf(a.y, b.y), fraction = rise > 0 ? 1 : 0;
    if (fabsf(span) > .00001f) {
      t = radius * rise * copysignf(1.f, span) / sqrtf(span * span + rise * rise);
      t = fmaxf(lo, fminf(hi, t));
      fraction = (axle + t - a.t) / span;
      y = a.y + rise * fraction;
    }
    float h = y + sqrtf(fmaxf(0, radius * radius - t * t));
    if (h > best.height)
      best = (Touch){h, t + axle, a.across + fraction * (b.across - a.across),
                     a.road + fraction * (b.road - a.road), true};
  }
  return best;
}
// Trail coordinates at the two contact points. Interpolating on the
// same triangle as the material keeps occlusion under the actual tyre.
static Touch frontTouch, rearTouch;
static float treadGap, seatedGap;
static void settleTyres(t3_object *frame, float s) {
  frontTouch.supported = rearTouch.supported = false;
  treadGap = seatedGap = 0;
  if (!g.trail || g.phase == FALL || g.height >= .36f || g.kick)
    return;
  P origin = frame->position;
  // Solve on the trail beneath a hopping bike. Flight height belongs
  // to the simulated trajectory even in the first few centimetres.
  origin.y -= g.height;
  t3_quat q = frame->quaternion;
  P up = t3_vec3_apply_quat(PT(0, 1, 0), q);
  P axle = t3_vec3_apply_quat(PT(1, 0, 0), q);
  P forward = t3_vec3_apply_quat(PT(0, 0, -1), q);
  WheelPath path;
  cutTrail(&path, origin, axle, up, forward, s);
  float swing = 0, offset = 0;
  for (int round = 0; round <= 4; round++) {
    float sn = sinf(swing), cs = cosf(swing);
    float fork = .372f + g.compression;
    Touch a = tyreSupport(&path, .799f * cs - fork * sn);
    Touch b = tyreSupport(&path, -.433f * cs - .372f * sn);
    if (!a.supported || !b.supported)
      return;
    float front = a.height - (.799f * sn + fork * cs);
    float back = b.height - (-.433f * sn + .372f * cs);
    float error = fmaxf(fabsf(front - offset), fabsf(back - offset));
    if (!round)
      treadGap = error;
    seatedGap = error;
    if (error < .0008f || round == 4) {
      frontTouch = a;
      rearTouch = b;
      break;
    }
    // Rotate around the axle line, then translate the frame by the
    // height still missing at the point between the contact patches.
    float pitch = (front - back) / fmaxf(.76f, a.t - b.t);
    swing = fmaxf(-.61f, fminf(.61f, swing + pitch));
    offset = fmaxf(-.58f, fminf(.58f, back - b.t * pitch));
  }
  float weight = 1 - turnProgress(g.height / .36f);
  P seat = add(frame->position, mul(up, offset * weight));
  t3_object_set_position(frame, seat.x, seat.y, seat.z);
  t3_object_set_quaternion(frame, t3_quat_multiply(q, t3_quat_from_axis_angle(PT(1, 0, 0), swing * weight)));
}
