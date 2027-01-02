// Intersect the loaded wheel with the same two triangles emitted by
// groundStrip. The smooth centreline alone leaves a visible gap on
// alternating cambers. Work relative to the real tread axis so the
// contact patch shifts uphill on a cross-slope.
static float roadContact(P centre, P axis, P up, P point, P normal, bool wheel) {
  float skew = dot(normal, axis);
  float radius = wheel ? .047f * sqrtf(fmaxf(0, 1 - skew * skew)) + .022f * fabsf(skew) : 0;
  return (dot(t3_vec3_sub(point, centre), normal) + radius) / dot(up, normal);
}
static float contactHeight(P centre, P axis, P up, bool wheel) {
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
        return roadContact(centre, axis, up, a, normal, wheel);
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
  return roadContact(centre, axis, up, PT(centre.x, y, centre.z), normal, wheel);
}
static float tyreHeight(P centre, P axis, P up) { return contactHeight(centre, axis, up, true); }
static float maxHandGap, maxReach;
// A planted glove is nearly a metre from the centre of the board.
// Settle the nylon puck on its own road triangle. Distribute the small
// correction across the forearm, then project the contact shadow there.
static void plantHand(Rig *r, P origin, t3_quat frame, float slide) {
  r->puck = PT(-1200, 0, 0);
  if (slide < .88f)
    return;
  P *points = r->positions->array;
  float bottom = .037f;
  for (int k = 0; k < r->count; k++)
    bottom = fminf(bottom, points[k].y);
  if (bottom >= .037f)
    return;
  P pad = PT(0, 0, 0);
  int count = 0;
  for (int k = 0; k < r->count; k++)
    if (points[k].y <= bottom + .00051f) {
      pad = add(pad, points[k]);
      count++;
    }
  pad = mul(pad, 1.f / count);
  P centre = add(origin, t3_vec3_apply_quat(pad, frame));
  P up = t3_vec3_apply_quat(PT(0, 1, 0), frame);
  float gap = contactHeight(centre, PT(0, 0, 0), up, false);
  float lift = ease((.037f - bottom) / .036f) * fminf(.039f, fmaxf(-.039f, gap));
  for (int k = 0; k < r->count; k++) {
    if (points[k].y > .4f)
      continue;
    P d = t3_vec3_sub(points[k], pad);
    float radius = dot(d, d);
    if (radius < .139f)
      points[k].y += lift * ease((.139f - radius) / .124f);
  }
  r->puck = add(centre, mul(up, lift));
  float edge = fabsf(centre.x - road(-centre.z));
  if (slide > .9999f && edge < 4.21f && bottom < .00061f) {
    maxHandGap = fmaxf(maxHandGap, fabsf(contactHeight(r->puck, PT(0, 0, 0), up, false)));
    maxReach = fmaxf(maxReach, fabsf(lift));
  }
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
  plantHand(r, origin, frame, slide);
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
// The extra riders share a sliding road texture. The right margin
// carries one small mask per rider for the wheel and glove shadows,
// rasterised from the actual transforms of their trucks and pucks.
static void packContact(int channel, const PackRider *m, P point, bool glove) {
  float station = -point.z;
  float v = station - m->s;
  if (fabsf(v) > 1.22f)
    return;
  float row = floorf(station);
  float centre = road(row) + (road(row + 1) - road(row)) * (station - row);
  float x = point.x - centre - m->x;
  if (fabsf(x) > 1.22f)
    return;
  float a = PAD_W * .5f + 64 * x, b = PAD_W * .5f + 64 * v;
  int radius = glove ? 10 : 8;
  for (int j = (int)b - radius; j <= (int)b + radius; j++) {
    if (j < 0 || j >= PAD_W)
      continue;
    uint8_t *strip = packFilm->pixels + 4 * (j * PACK_W + MARK_W) + channel;
    for (int k = (int)a - radius; k <= (int)a + radius; k++) {
      if (k < 0 || k >= PAD_W)
        continue;
      float dz = (b - j - .5f) / 64;
      float dx = (k + .5f - a) / 64 + dz * (road(row + 1) - road(row));
      float d = sqrtf(dx * dx + dz * dz);
      float shade = glove ? 1 - ease((d - .03f) / .112f)
                          : .59f * (1 - ease((d - .016f) / .031f)) + .36f * (1 - ease((d - .018f) / .089f));
      strip[k * 4] = (uint8_t)fmaxf(strip[k * 4], shade * 255);
    }
  }
}
static void truckShadows(Rig *r, bool blue, const PackRider *member) {
  int channel = (int)(r - rigs) - 2;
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
        if (member)
          packContact(channel, member, point, false);
        patch[j * 2] = point.x;
        patch[j * 2 + 1] = point.z;
      }
    }
    if (!member)
      cw_surface_set(seal, "fsseal",
                     blue ? k ? "blueRear" : "blueFront"
                     : k  ? "backPair"
                          : "frontPair",
                     patch, 4);
  }
  P patch = active ? r->puck : PT(-1200, 0, 0);
  if (member)
    packContact(channel, member, patch, true);
  else
    cw_surface_set(seal, "fsseal", blue ? "bluePalm" : "palm", (float[]){patch.x, patch.z}, 2);
}
static void roadShadows(const Race *run) {
  truckShadows(&rigs[0], true, NULL);
  truckShadows(&rigs[1], false, NULL);
  if (run->mode != PACK)
    return;
  for (int i = 0; i < PAD_W; i++)
    memset(packFilm->pixels + 4 * (i * PACK_W + MARK_W), 0, 4 * PAD_W);
  for (int i = 1; i < PACK_RIVALS; i++)
    truckShadows(&rigs[i + 1], false, &run->pack.member[i]);
  t3_texture_add_update_rect(packFilm, MARK_W, 0, PAD_W, PAD_W);
  packFilm->version++;
}
