// Intersect the loaded wheel with the same two triangles emitted by
// groundStrip. The smooth centreline alone leaves a visible gap on
// alternating cambers. Work relative to the real tread axis so the
// contact patch shifts uphill on a cross-slope.
static float roadContact(P centre, P axis, P up, P point, P normal) {
  float skew = dot(normal, axis);
  float radius = .047f * sqrtf(fmaxf(0, 1 - skew * skew)) + .022f * fabsf(skew);
  return (dot(t3_vec3_sub(point, centre), normal) + radius) / dot(up, normal);
}
static float tyreHeight(P centre, P axis, P up) {
  float s = -centre.z, row = floorf(s), t = s - row;
  float x = road(row), bend = road(row + 1) - x;
  float u = (centre.x - x - t * bend) / .86f;
  // A sideways board on the edge can put just one wheel on the
  // gravel drain. Its triangles use half the pavement's row spacing.
  if (fabsf(u) > 5) {
    int side = u < 0 ? -1 : 1;
    float first = .5f * floorf(s * 2), f = (s - first) * 2;
    P a = bankVertex(first, side, 0), b = bankVertex(first + .5f, side, 0);
    for (int j = 1; j <= 3; j++) {
      P c = bankVertex(first + .5f, side, j), d = bankVertex(first, side, j);
      if (j == 3 || side * (centre.x - d.x - (c.x - d.x) * f) <= 0) {
        P edge = side * (centre.x - a.x - (c.x - a.x) * f) <= 0 ? b : d;
        P normal = unit(cross(t3_vec3_sub(c, a), t3_vec3_sub(edge, a)));
        if (normal.y < 0)
          normal = mul(normal, -1);
        return roadContact(centre, axis, up, a, normal);
      }
      a = d;
      b = c;
    }
  }
  int strip = (int)floorf(u);
  u -= strip;
  float a = .86f * strip, b = .86f * (strip + 1);
  float h = surfaceHeight(row, a), far = surfaceHeight(row + 1, b);
  float lon = t > u ? surfaceHeight(row + 1, a) - h : far - surfaceHeight(row, b);
  float side = (far - h - lon) / .86f;
  float y = h + side * .86f * u + lon * t;
  P normal = unit(PT(-side, 1, lon - side * bend));
  return roadContact(centre, axis, up, PT(centre.x, y, centre.z), normal);
}
static float axleHeight(P centre, t3_quat board, t3_quat steer, int dir, float *tilt) {
  P up = t3_vec3_apply_quat(PT(0, 1, 0), board);
  P origin = add(centre, t3_vec3_apply_quat(PT(0, .047f, dir * .344f), board));
  P axle = t3_vec3_apply_quat(PT(1, 0, 0), t3_quat_multiply(board, steer));
  float left = tyreHeight(add(origin, mul(axle, -.123f)), axle, up);
  float right = tyreHeight(add(origin, mul(axle, .123f)), axle, up);
  *tilt = atanf((right - left) / .246f);
  return .5f * (left + right);
}
static void setBoard(Rig *r, float s, float x, float angle, float lean, float slide, float travel) {
  t3_quat frame = boardFrame(s, x, angle);
  P origin = at(s, x, 0);
  t3_quat steer[2];
  float offset[2], tilt;
  for (int k = 0; k < 2; k++) {
    int dir = 2 * k - 1;
    steer[k] = t3_quat_from_axis_angle(PT(0, 1, 0), axleTurn(dir, lean, slide));
    offset[k] = axleHeight(origin, frame, steer[k], dir, &tilt);
  }
  // First settle the deck on its two trucks, then let each bushing
  // flex independently across the crown under its own pair of wheels.
  origin = add(origin, t3_vec3_apply_quat(PT(0, .5f * (offset[0] + offset[1]), 0), frame));
  float pitch = atanf((offset[0] - offset[1]) / .688f);
  frame = t3_quat_multiply(frame, t3_quat_from_axis_angle(PT(1, 0, 0), pitch));
  t3_object_set_position(r->body, origin.x, origin.y, origin.z);
  t3_object_set_quaternion(r->body, frame);
  for (int k = 0; k < 2; k++) {
    int dir = 2 * k - 1;
    float height = axleHeight(origin, frame, steer[k], dir, &tilt);
    t3_quat turn = t3_quat_multiply(steer[k], t3_quat_from_axis_angle(PT(0, 0, 1), tilt));
    if (fabsf(tilt) > .007f || fabsf(height) > .002f) {
      P corrected = add(origin, t3_vec3_apply_quat(PT(0, height, 0), frame));
      height += axleHeight(corrected, frame, turn, dir, &tilt);
      turn = t3_quat_multiply(turn, t3_quat_from_axis_angle(PT(0, 0, 1), tilt));
    }
    t3_object_set_position(r->axle[k], 0, .047f + height, dir * .344f);
    t3_object_set_quaternion(r->axle[k], turn);
    for (int j = 0; j < 2; j++)
      t3_object_set_rotation(r->roller[k][j], -travel / .047f, 0, 0);
  }
}

// Use the world-space centres of the actual turned tyres. A narrow
// core beneath the tread sits within a softer pool below the truck.
static float maxWheelGap;
static void truckShadows(Rig *r, bool blue) {
  bool active = r->body->visible && !r->paint->transparent;
  for (int k = 0; k < 2; k++) {
    float patch[4] = {-1200, 0, -1200, 0};
    if (active) {
      for (int j = 0; j < 2; j++) {
        const t3_mat4 *wheel = &r->roller[k][j]->matrix_world;
        P centre = t3_vec3_apply_mat4(PT(0, 0, 0), wheel);
        P axis = t3_vec3_transform_direction(PT(1, 0, 0), wheel);
        float gap = tyreHeight(centre, axis, PT(0, 1, 0));
        maxWheelGap = fmaxf(maxWheelGap, fabsf(gap));
        P point = t3_vec3_apply_mat4(PT(j ? .123f : -.123f, -.047f, 0), &r->axle[k]->matrix_world);
        patch[j * 2] = point.x;
        patch[j * 2 + 1] = point.z;
      }
    }
    cw_surface_set(seal, "fsseal",
                   blue ? k ? "blueRear" : "blueFront"
                   : k  ? "backPair"
                        : "frontPair",
                   patch, 4);
  }
  P glove = PT(-1200, .032f, 0);
  P *points = r->positions->array;
  for (int k = 0; active && k < r->count; k++)
    if (points[k].y < glove.y)
      glove = points[k];
  P patch = glove.x < -100 ? glove : t3_vec3_apply_mat4(glove, &r->body->matrix_world);
  cw_surface_set(seal, "fsseal", blue ? "bluePalm" : "palm", (float[]){patch.x, patch.z}, 2);
}
