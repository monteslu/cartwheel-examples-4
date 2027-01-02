// Intersect the loaded wheel with the same two triangles emitted by
// groundStrip. The smooth centreline alone leaves a visible gap on
// alternating cambers. Work relative to the real tread axis so the
// contact patch shifts uphill on a cross-slope.
static float roadContact(P centre, P axis, P up, P point, P normal, bool wheel) {
  float skew = dot(normal, axis);
  float radius = wheel ? .047f * sqrtf(fmaxf(0, 1 - skew * skew)) + .022f * fabsf(skew) : 0;
  return (dot(t3_vec3_sub(point, centre), normal) + radius) / dot(up, normal);
}
static float contactHeight(P centre, P axis, P up, bool wheel, P *surface) {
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
        if (surface)
          *surface = normal;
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
  if (surface)
    *surface = normal;
  return roadContact(centre, axis, up, PT(centre.x, y, centre.z), normal, wheel);
}
static float tyreHeight(P centre, P axis, P up) { return contactHeight(centre, axis, up, true, NULL); }
static float maxHandGap, maxReach, maxRimGap, maxRoll;
// The glove has its own steering axis. Seat the actual face of the
// nylon pad on the triangle beneath the palm, then distribute only
// the necessary change in reach along the correct sleeve.
static void plantHand(Rig *r, P origin, t3_quat frame, float slide) {
  r->puck = PT(-1200, 0, 0);
  r->puckDown = 0;
  if (slide < .79f)
    return;
  int finger = r->hand[0].point.y < r->hand[1].point.y ? 0 : 1;
  Palm pad = r->hand[finger];
  if (pad.point.y > .091f)
    return;
  float pressure = ease((.091f - pad.point.y) / .088f);
  P centre = add(origin, t3_vec3_apply_quat(pad.point, frame));
  P up = t3_vec3_apply_quat(PT(0, 1, 0), frame), roadNormal = up;
  float lift = contactHeight(centre, PT(0, 0, 0), up, false, &roadNormal);
  // A canted board moves the contact point slightly sideways. One
  // more projection catches the change of slope at a triangle join.
  P landed = add(centre, mul(up, lift));
  lift += contactHeight(landed, PT(0, 0, 0), up, false, &roadNormal);
  lift = pressure * fminf(.039f, fmaxf(-.039f, lift));
  t3_quat undo = {-frame.x, -frame.y, -frame.z, frame.w};
  P surface = t3_vec3_apply_quat(roadNormal, undo);
  P axis = cross(pad.normal, surface);
  t3_quat to = t3_quat_normalize((t3_quat){axis.x, axis.y, axis.z, 1 + dot(pad.normal, surface)});
  t3_quat settle = t3_quat_slerp(t3_quat_identity(), to, pressure);
  P *v = r->positions->array;
  t3_vec4 *n = r->normals->array;
  P anchor = add(pad.point, PT(0, lift, 0));
  for (int k = 0; k < pad.from; k++) {
    if (r->skin[3 * k] != 2 + finger || v[k].y > .5f)
      continue;
    P d = t3_vec3_sub(v[k], pad.point);
    v[k].y += lift * ease((.139f - dot(d, d)) / .113f);
  }
  for (int k = pad.from; k < pad.to; k++) {
    v[k] = add(anchor, t3_vec3_apply_quat(t3_vec3_sub(v[k], pad.point), settle));
    P a = t3_vec3_apply_quat(PT(n[k].x, n[k].y, n[k].z), settle);
    n[k].x = a.x;
    n[k].y = a.y;
    n[k].z = a.z;
  }
  P puck = add(centre, mul(up, lift));
  if (pressure > .64f) {
    r->puck = puck;
    r->puckDown = 1;
  }
  if (slide > .9999f && fabsf(puck.x - road(-puck.z)) < 4.21f) {
    maxHandGap = fmaxf(maxHandGap, fabsf(contactHeight(puck, PT(0, 0, 0), up, false, NULL)));
    maxReach = fmaxf(maxReach, fabsf(lift));
    for (int k = pad.to - 58; k < pad.to - 30; k += 7) {
      P edge = add(origin, t3_vec3_apply_quat(v[k], frame));
      maxRimGap = fmaxf(maxRimGap, fabsf(contactHeight(edge, PT(0, 0, 0), up, false, NULL)));
    }
  }
}
// At launch the trailing sole passes beside the board for a single
// push. Settle its flat central tread on the actual triangle under
// the shoe, even on a cambered start. Keep the heel and cuff rigid.
static float maxPushGap;
static void pushFoot(Rig *r, P origin, t3_quat frame) {
  float pressure = ease((r->push - .177f) / .823f);
  if (pressure <= 0)
    return;
  // The third ring inside the cupsole sits 2 mm above the lugs.
  // Four samples on its axes give the centre and normal of the tread.
  const Shell *rear = &r->shell[2];
  P *v = r->positions->array;
  t3_vec4 *n = r->normals->array;
  P *point = v + rear->first + 2 * 57;
  P normal = unit(cross(t3_vec3_sub(point[0], point[28]), t3_vec3_sub(point[14], point[42])));
  if (normal.y < 0)
    normal = mul(normal, -1);
  P sole = add(mul(add(point[0], point[28]), .5f), mul(normal, -.002f));
  P centre = add(origin, t3_vec3_apply_quat(sole, frame));
  P up = t3_vec3_apply_quat(PT(0, 1, 0), frame), roadNormal = up;
  float lift = contactHeight(centre, PT(0, 0, 0), up, false, &roadNormal);
  lift += contactHeight(add(centre, mul(up, lift)), PT(0, 0, 0), up, false, &roadNormal);
  lift *= pressure;
  t3_quat undo = {-frame.x, -frame.y, -frame.z, frame.w};
  P local = t3_vec3_apply_quat(roadNormal, undo);
  P axis = cross(normal, local);
  t3_quat align = t3_quat_normalize((t3_quat){axis.x, axis.y, axis.z, 1 + dot(local, normal)});
  t3_quat settle = t3_quat_slerp(t3_quat_identity(), align, pressure);
  P anchor = add(sole, PT(0, lift, 0));
  for (unsigned i = 0; i < r->shell[0].first; i++)
    if (r->skin[i * 3] == 5)
      v[i].y += lift * ease((.097f - spanSquared(v[i], sole)) / .075f);
  for (unsigned i = rear->first; i < r->shell[4].end; i++) {
    v[i] = add(anchor, t3_vec3_apply_quat(t3_vec3_sub(v[i], sole), settle));
    P face = t3_vec3_apply_quat(PT(n[i].x, n[i].y, n[i].z), settle);
    n[i].x = face.x;
    n[i].y = face.y;
    n[i].z = face.z;
  }
  if (pressure > .9999f) {
    P loaded = add(origin, t3_vec3_apply_quat(anchor, frame));
    maxPushGap = fmaxf(maxPushGap, fabsf(contactHeight(loaded, PT(0, 0, 0), up, false, NULL)));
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
static void setBoard(Rig *r, float s, float x, float angle, float lean, float slide, float planted,
                     float travel) {
  t3_quat frame = boardFrame(s, x, angle);
  // Carving loads the inside rail. The rider levels the deck as the
  // wheels break free and the slide begins to run across the road.
  float bank = -.128f * lean * (1 - .884f * slide);
  maxRoll = fmaxf(maxRoll, fabsf(bank));
  frame = t3_quat_multiply(frame, t3_quat_from_axis_angle(PT(0, 0, 1), bank));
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
  plantHand(r, origin, frame, planted);
  pushFoot(r, origin, frame);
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
static P truckShadows(Rig *r, bool blue, const PackRider *member) {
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
  return patch;
}
static void roadShadows(const Race *run) {
  P blue = truckShadows(&rigs[0], true, NULL);
  P local = truckShadows(&rigs[1], false, NULL);
  cw_surface_set(seal, "fsseal", "palms", (float[]){local.x, local.z, blue.x, blue.z}, 4);
  if (run->mode != PACK)
    return;
  for (int i = 0; i < PAD_W; i++)
    memset(packFilm->pixels + 4 * (i * PACK_W + MARK_W), 0, 4 * PAD_W);
  for (int i = 1; i < PACK_RIVALS; i++)
    truckShadows(&rigs[i + 1], false, &run->pack.member[i]);
  t3_texture_add_update_rect(packFilm, MARK_W, 0, PAD_W, PAD_W);
  packFilm->version++;
}
