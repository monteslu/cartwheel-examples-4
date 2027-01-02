// Bank into the approaching bend. Evaluate over several wheel lengths
// so steering corrections do not jerk the horizon. Keep the head more
// upright than the frame, particularly while the bike is airborne.
static float headBank(float s) {
  float sweep = bearing(s + 7) - bearing(s - 3);
  float speed = turnProgress(((g.trail ? g.bike.speed : g.speed) - 5) / 12);
  float tilt = -.185f * tanhf(1.33f * sweep) - .052f * g.lean;
  return (.21f * g.bankRoll + tilt * speed) * (1 - .6f * fminf(g.height, 1));
}

// On a drop the wheels can clear the first metre in a tenth of a
// second. Pan around the rider on a clock instead. Ease out again
// before the predicted contact. A high line can bring the hillside
// up earlier, so keep a second limit close to the ground.
static float airborneOrbit(void) {
  const Wheels *w = &g.bike;
  float strength = turnProgress((w->span - 30) / 45.f);
  float depart = turnProgress(w->airTicks / 31.f);
  float arrive = turnProgress((w->span - w->airTicks - 4) / 34.f);
  return strength * depart * arrive * turnProgress(g.height / .52f);
}

// The handlebars follow the fork while the eye follows the exit.
static void cockpit(float angle, float facing, float pitch, float slope) {
  float barTurn, barLift, barRoll;
  if (g.trail)
    slope -= g.bike.pitch;
  float turn = facing - angle;
  float rise = g.trail ? fminf(.92f, g.height) : g.height;
  float whip = g.spin * sinf(3.141593f * turnProgress((g.tick - g.spinStart) / 21.f));
  whip += g.kick - .34f * g.drift;
  barTurn = -.105f * tanhf(2.6f * turn) + .066f * g.lean + .23f * whip;
  barRoll = -.31f * g.bankRoll + .095f * tanhf(2.5f * turn) + .09f * g.lean + .29f * whip;
  barLift =
      52 * g.tuck + 67 * tanhf(2.2f * (pitch - slope)) + 58 * rise + 144 * g.frontLift - 268 * g.compression;
  if (g.phase == RACING) {
    // The fork follows the switchback before the rider's shoulders.
    // Use tyre travel and the sprung fork, including on replayed inputs.
    float running = turnProgress(((g.trail ? g.bike.speed : g.speed) - 4) / 10);
    float grip = running * (1 - turnProgress(g.height / .65f));
    float stride = wheelDistance(g.s);
    float bump = tuftField(stride * .91f, g.x * .81f) + .42f * tuftField(stride * 2.9f, g.x * 1.4f);
    float flick = tuftField(stride * .43f + 10, g.x * .34f + 9);
    float out = tanhf(.4f * g.slide);
    barTurn += .048f * out + .013f * grip * flick;
    barRoll -= .52f * g.shoulders.across.shift;
    barTurn += .16f * g.shoulders.across.shift;
    barRoll += .061f * out + .017f * grip * bump + .021f * g.lean;
    barLift += grip * (9 * bump + 6 * flick) + 6 * tanhf(g.forkVelocity);
    float flight = turnProgress(g.height / .69f);
    barLift -= flight * (33 - 12 * tanhf(g.lift));
  } else
    barTurn = barRoll = barLift = 0;
  // The fork drops away under the rider on steep ground. Looking up
  // over the lip reveals the tread again before the fork unloads.
  float dip = -.049f + .034f * g.frontLift + .034f * rise + .027f * tanhf(2 * (pitch - slope));
  if (g.trail) {
    // Pull up on takeoff. Push the front down as the guide drops over
    // the far side. Keep the downslope in view under the guide's tyres.
    float loft = turnProgress(g.height / 1.3f);
    float extension = turnProgress((g.lift + 3) / 3.f);
    float drop = turnProgress((slope + .13f) / .64f) * turnProgress((g.s - 84) / 15);
    // On rear contact the hips move behind the saddle. The angle to
    // the fork crown changes less than the angle to the tread.
    dip += .056f * g.frontLift;
    barLift -= 24 * g.frontLift;
    dip += loft * (.039f * extension - .032f * drop);
    dip -= .021f * drop * turnProgress((g.height + .25f) / .76f);
  }
  // The brake tips the wheel away first. Let the hands follow it
  // before the helmet settles toward the landing.
  barLift -= 193 * g.tap.pitch;
  dip -= .19f * g.tap.pitch;
  pullLevers(barTurn, barRoll, barLift);
  // Roll about the fork crown. As the frame leans, the bottom of
  // the fork swings out beneath the stem. The tyre and handlebar
  // then turn through the same steering angle.
  float axle = .386f * barTurn - .225f * sinf(barRoll);
  P hub = PT(axle, -.574f + 1.88f * dip + .00086f * barLift, -.791f);
  hub = add(eye->base.position, t3_vec3_apply_quat(add(hub, gripOffset()), eye->base.quaternion));
  t3_object_set_position(helmetWheel, hub.x, hub.y, hub.z);
  t3_quat q = t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), -barRoll));
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 1, 0), -.58f * barTurn));
  t3_object_set_quaternion(helmetWheel, t3_quat_multiply(q, rigs[1].front->quaternion));
}

// On the open hillside the riders can take different lines off a lip.
// With Red just ahead on the inside, the ordinary outside orbit can
// project both bikes on top of one another. Dampen that arc and look
// through the opening between them. Filter fixed-tick wheel positions
// so a replay, a dropped frame and a live pass use the same lens.
static float pairView(void) {
  float sum = 0, weight = 0;
  for (int age = 0; age < 24 && age < g.tick; ++age) {
    int i = (g.tick - age) % TRAIL_TICKS;
    ContactSample red = track[0][i], me = track[1][i];
    float inside = (red.x - me.x) * mountainSide();
    float ahead = wheelDistance(red.s) - wheelDistance(me.s);
    float window = turnProgress((ahead - .41f) / 1.94f) * turnProgress((10 - ahead) / 4);
    float w = 1 + age * (24 - age);
    sum += w * window * turnProgress((inside - .29f) / 1.45f);
    weight += w;
  }
  return weight ? sum / weight : 0;
}
// Pivot a trailing camera around the rider in the plane of the
// hillside. Lifting the arm over the uphill shoulder avoids clipping
// the ground while looking from the bank across the trail.
static P lookAcross(P origin, float s, float angle, float *facing, float *pitch) {
  float slope = incline(s);
  P normal = uphillNormal(s, slope);
  P waist = add(player->position, mul(normal, .91f));
  P offset = difference(origin, waist);
  P alongSlope = add(along(angle, cosf(slope)), PT(0, -sinf(slope), 0));
  P right = lateral(angle, 1);
  float back = -dot(offset, alongSlope), side = dot(offset, right);
  float yaw = -1.32f * g.lookX;
  float x = side * cosf(yaw) + back * sinf(yaw);
  float distance = back * cosf(yaw) - side * sinf(yaw);
  float high = fmaxf(0, x * mountainSide());
  float height = dot(normal, offset);
  float arm = height + .86f * g.lookY + .122f * high * high;
  P point = add(waist, add(mul(normal, fmaxf(.17f, arm)), add(mul(right, x), mul(alongSlope, -distance))));
  P ray = difference(waist, point);
  float angleToRider = atan2f(ray.x, -ray.z);
  float delta = angleToRider - *facing;
  float weight = turnProgress(1.8f * hypotf(g.lookX, g.lookY));
  *facing += weight * atan2f(sinf(delta), cosf(delta));
  *pitch += weight * (atan2f(-ray.y, hypotf(ray.x, ray.z)) - *pitch);
  return add(origin, mul(difference(point, origin), weight));
}
// Reconstruct the valley from a projection at the start line. The far
// snow line stays at the outer radius. The foothills on the right sit
// in front of the river, with a second rock face to the left of town.
// Bake a static mesh so travel across a switchback changes the sightline
// to each feature without moving individual vertices.
static void valleyPoint(int col, int row) {
  float u = col / 128.f, v = row / 88.f;
  float water = .43f - .55f * fmaxf(0, v - .49f);
  float nearBank = turnProgress((u - water) / .29f);
  float farBank = turnProgress((water - u) / .28f);
  float flank = turnProgress((v - .34f) / .53f);
  float valley = turnProgress((v - .39f) / .71f);
  float depth = 5500 - 2110 * valley - flank * (1580 * nearBank + 1040 * farBank);
  float x = (u - .5f) * 9360 * .778f - 48;
  float y = (.5f - v) * 5280 * .778f;
  vertex(PT(x * depth / 2000, y * depth / 2000, -depth), WHITE, u, v);
}
static void valleyMesh(void) {
  for (int row = 0; row < 88; row++)
    for (int col = 0; col < 128; col++) {
      valleyPoint(col, row);
      valleyPoint(col + 1, row);
      valleyPoint(col + 1, row + 1);
      valleyPoint(col + 1, row + 1);
      valleyPoint(col, row + 1);
      valleyPoint(col, row);
    }
}
// Put the projection centre at the rider's gaze. A shift of the lens
// affects every depth equally, whereas travelling changes the angle
// to close hills more than to the peaks. Limit transverse movement
// inside the view cone so the mesh covers even a rolled viewport.
static void valleyView(P origin, P right, P up, float pitch, float facing, float bank) {
  float c = cosf(bank), d = fabsf(sinf(bank));
  float mx = 4680 * .778f - (2460 * c + 1390 * d) - 55;
  float my = 2640 * .778f - (1390 * c + 2460 * d);
  float pan = fminf(mx, fmaxf(-mx, -790 * facing)) / 2000;
  float rise = fminf(my, fmaxf(-my, 650 * tanhf(2.55f * (pitch - .44f)))) / 2000;
  float travel = fminf(480, fmaxf(0, -origin.z * .19f));
  float dx = fminf(travel, fmaxf(-travel, -.42f * origin.x));
  float dy = fminf(.60f * travel, fmaxf(0, -.096f * origin.y));
  P back = cross(right, up);
  P axis = add(back, add(mul(right, -pan), mul(up, -rise)));
  P pos = add(origin, add(mul(axis, travel), add(mul(right, dx), mul(up, dy))));
  double matrix[16] = {right.x, right.y, right.z, 0, up.x,  up.y,  up.z,  0,
                       axis.x,  axis.y,  axis.z,  0, pos.x, pos.y, pos.z, 1};
  t3_object_set_matrix_d(sky, matrix);
}
// The near river basin drops out of view as the rider looks up the
// takeoff. Blend it into the distant mountain horizon through a band of
// haze. Both projections stay level in world space as the bike rolls.
static t3_object *basin;
static void highPanorama(void) {
  sky = mount((t3_object *)world, 0, 0, 0);
  parent = sky;
  material(DAWN);
  panel(PT(-5020, 2820, -2150), PT(5020, 2820, -2150), PT(5020, -2820, -2150), PT(-5020, -2820, -2150),
        WHITE);
  flush();
  basin = mount(sky, 0, 0, 0);
  parent = basin;
  material(VISTA);
  for (int i = 0; i <= 32; i++) {
    float a = .21f * i / 32, b = i == 32 ? 1 : .21f * (i + 1) / 32;
    opacity = turnProgress((i + .5f) / 32);
    for (int k = 0; k < 6; k++) {
      float u = (k == 1 || k == 2 || k == 3), v = (k >= 2 && k <= 4) ? b : a;
      vertex(PT((u - .5f) * 9360, -v * 5280, -2000), WHITE, u, v);
    }
    flush();
  }
  opacity = 1;
  parent = (t3_object *)world;
}
// Leave the skyline level in world space. Reserve enough of the panorama
// for the rotated viewport's corners even at maximum lean.
static void vista(P origin, P right, P up, float pitch, float facing, float bank, float descent) {
  if (route == VERTIGO) {
    float shift = fmaxf(1840, 1970 + 1440 * tanhf(1.52f * pitch));
    float pan = -1280 * tanhf(.79f * facing);
    P pos = add(origin, add(mul(right, pan), mul(up, shift - 2820)));
    t3_object_set_position(sky, pos.x, pos.y, pos.z);
    float lift = fminf(3080, -690 + 2670 * pitch);
    t3_object_set_position(basin, -800 * tanhf(.00024f * origin.x) - .11f * pan, lift - shift + 2820, 0);
    return;
  }
  float zoom = .945f + .43f * descent * descent;
  float panX = -900 * facing, panY = 0;
  if (route == CLOUDSPIRE) {
    valleyView(origin, right, up, pitch, facing, bank);
    return;
  }
  float c = cosf(bank), d = fabsf(sinf(bank));
  float marginX = 4680 * zoom - (2460 * c + 1390 * d);
  float marginY = 2640 * zoom - (1390 * c + 2460 * d);
  panX = fmaxf(-marginX, fminf(marginX, panX));
  panY = fmaxf(-marginY, fminf(marginY, panY));
  t3_object_set_scale(sky, zoom, zoom, 1);
  P pos = add(origin, add(mul(right, panX), mul(up, panY)));
  t3_object_set_position(sky, pos.x, pos.y, pos.z);
}
