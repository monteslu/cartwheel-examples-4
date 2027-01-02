// A rider looks over the lip, then down to the patch where both
// wheels will meet the hill. Work in world space: on the outside
// of a bend the landing can be several bike lengths off the tangent.
// Following a fixed frame count keeps the motion identical on replay.
static void helmetLine(const Ride *r, P eyePos, float *facing, float *pitch, float *bank) {
  const Wheels *w = &r->bike;
  if (!r->river.open || r->phase != RACING || r->scope || !w->airTicks || r->flip)
    return;
  float left = w->span - w->airTicks;
  float lift = turnProgress(w->airTicks / 26.f);
  float settle = turnProgress(left / 35);
  float follow = lift * settle * turnProgress((w->span - 50) / 80.f);
  if (follow <= 0)
    return;
  // Lift the gaze while the front wheel is still rising. Let the
  // horizon enter under the rider's pedals, then spot the landing.
  float age = (float)w->airTicks / w->span;
  float spot = turnProgress((age - .30f) / .45f);
  P landing = ground(w->touchdown, .66f * r->x + .34f * ridgeApex(w->touchdown));
  landing.y += .6f;
  P v = t3_vec3_sub(landing, eyePos);
  P ahead = along(*facing, 1), right = lateral(*facing, 1);
  float horizontal = fmaxf(3, dot(ahead,v));
  float target = atan2f(-v.y, hypotf(horizontal, dot(right,v)));
  float yaw = atan2f(dot(right, v), horizontal);
  float rise = .066f * (1 - spot);
  float dive = .46f * spot * (target - *pitch);
  float pan = .24f * yaw * spot;
  if (!r->four.active) {
    // A guide on the neighbouring line pulls the eye with him.
    // Stop tracking before drawing level. Don't look behind.
    P leader = ground(r->rival, riderLine(r, r->rival, r->s));
    leader.y += 1.03f + r->guide.height;
    P ray = t3_vec3_sub(leader, eyePos);
    float front = dot(ahead, ray), across = dot(right, ray);
    float sight = turnProgress((front - 1.21f) / 3.5f) * turnProgress((25 - front) / 11);
    float jersey = atan2f(-ray.y, hypotf(front, across));
    pan += .62f * sight * atan2f(across, fmaxf(3, front));
    dive += .57f * sight * (jersey - *pitch);
  }
  float turn = follow * .29f * tanhf(pan / .29f);
  *pitch += follow * (.21f * tanhf(dive / .21f) - rise);
  *facing += turn;
  *bank -= .29f * turn;
}

// Bank into the approaching bend. Evaluate over several wheel lengths
// so steering corrections do not jerk the horizon. Keep the head more
// upright than the frame, particularly while the bike is airborne.
static float headBank(const Ride *r, float s) {
  float sweep = bearing(s + 7) - bearing(s - 3);
  float speed = turnProgress(((r->trail ? r->bike.speed : r->speed) - 5) / 12);
  float tilt = -.185f * tanhf(1.33f * sweep) - .052f * r->lean;
  return (.21f * r->bankRoll + tilt * speed) * (1 - .6f * fminf(r->height, 1));
}

// Reconstruct the view from the ride at a simulation tick. The
// shutter can then see both ends of the exposure even if no frame
// was drawn at the preceding tick.
typedef struct {
  P position;
  float facing, pitch, bank, climb, rise, settle, sway;
} RideView;
static RideView rideView(const Ride *r, P p, float idle) {
  float s = r->s;
  float look = route == VERTIGO && s < 120 ? 5 + 7 * turnProgress((s - 75) / 45)
               : route == CROWNLINE        ? 5.5f + 3 * turnProgress((s - 39) / 13)
               : route == CLOUDSPIRE       ? 5 + 4 * turnProgress((s - 43) / 5)
                                           : 12;
  float grade = (elevation(route, s) - elevation(route, s + look)) / (run(s + look) - run(s));
  // In Trail, station speed is compressed on the long descents.
  // Use metres per second on both axes for the approach to a berm.
  float pace = fmaxf(5, r->trail ? r->bike.speed : r->speed);
  float climb = atanf(fabsf(r->bankRoll) * r->slide * mountainSide() / pace);
  float rise = r->trail ? fminf(r->height, .88f) : r->height;
  float pitch = fminf(1.505f, .115f + atanf(.85f * grade) + .058f * rise);
  if (route == CROWNLINE) {
    // Look up with the other rider over the first lip, then pick
    // up the landing again as the trail rolls off the edge.
    float lip = turnProgress((s - 32) / 8) * turnProgress((49 - s) / 8);
    pitch -= .21f * lip;
    pitch += .048f * (1 - turnProgress(s / 29));
    // The head stays up as the front wheel leaves the crest.
    // Take in the skyline over the river before picking up the runout.
    float crest = turnProgress((s - 42) / 10) * turnProgress((71 - s) / 16);
    pitch -= crest * (.173f + .061f * rise);
    if (r->trail) {
      // Look along the arc rather than pitching down with the grass
      // under it. The eyes move to the landing as the guide unwinds.
      float takeoff = turnProgress((s - 34) / 7) * turnProgress((53 - s) / 9);
      float separation = fmaxf(3, run(r->rival) - run(s));
      float delta = elevation(route, s) - elevation(route, r->rival) + r->height - r->guide.height;
      float gaze = atan2f(delta + .35f, separation);
      // Look down the runout once abreast. Never pull the viewpoint
      // back towards the red jersey after a pass.
      float chase = r->duel.attempts ? turnProgress((run(r->rival) - run(s) - .75f) / 3.05f) : 1;
      takeoff *= chase;
      pitch += .58f * takeoff * (gaze + .098f - pitch);
      if (s > 94) {
        // Pitch the head toward the guide as the lip comes into view.
        // In flight the eye follows the bike, independent of the dip
        // underneath it. Shift sight to the runout on descent.
        float u = turnProgress((s - 94) / 10);
        float loft = turnProgress(r->guide.height / 1.6f);
        float horizon = atanf((grade + r->height / (run(s + look) - run(s))) * .85f) + .112f;
        float early = 1 - turnProgress((r->bike.airTicks - 12) / 28.f);
        float focus = r->trap.id ? 0 : chase * (.35f + loft * early * .27f);
        float target = horizon + focus * fminf(.61f, fmaxf(-.61f, gaze + .083f - horizon));
        pitch += u * (target - pitch);
      }
    }
  }
  if (route == VERTIGO) {
    float reveal = turnProgress((s - 29) / 9) * turnProgress((53 - s) / 11);
    pitch -= reveal * .085f;
  }
  if (route == CLOUDSPIRE) {
    float lip = turnProgress((s - 30) / 7) * turnProgress((47 - s) / 7);
    pitch -= lip * .14f;
    // Let the head lag the fork over the first crest. Follow the broad
    // slope through the transition, keeping the landing in sight.
    if (s > 32 && s < 54) {
      float weight = turnProgress((s - 32) / 8) * turnProgress((54 - s) / 9);
      float broad =
          (elevation(route, s - 4) - elevation(route, s + look + 2)) / (run(s + look + 2) - run(s - 4));
      pitch += weight * (.56f * (atanf(.85f * broad) - atanf(.85f * grade)) - .061f);
    }
  }
  float angle = bearing(s);
  float facing = .35f * angle + .65f * bearing(s + 6) + .035f * r->lean;
  P eyePos = add(p, along(angle, .84f * sinf(pitch)));
  // A small weight shift in the helmet and an arc around the bike
  // from outside it. Blend both to the normal riding lens at launch.
  float settle = gridTicks && !replay ? 1 - turnProgress(r->tick / 36.f) : 0;
  float sway = settle * (.69f * sinf(idle * .736f) + .31f * sinf(idle * .391f));
  float breath = settle * sinf(idle * 1.711f);
  float bank = headBank(r, s) * (cameraMode == HELMET ? 1 : .42f);
  if (cameraMode == HELMET) {
    float hips = r->phase == RACING ? .058f * tanhf(.44f * r->slide) + .033f * r->lean : 0;
    hips += r->shoulders.across.shift;
    eyePos = add(eyePos, lateral(angle, -.94f * bank + hips + .063f * sway));
    eyePos = add(eyePos, along(angle, r->shoulders.forward.shift * cosf(pitch)));
    facing += .025f * sway;
    pitch += .009f * breath + .216f * r->tap.pitch;
    bank -= .011f * sway;
  }
  float x = eyePos.x, z = eyePos.z;
  float y = p.y + 1.62f + .43f * grade + r->height;
  if (cameraMode == HELMET)
    y += .023f * breath - r->shoulders.down.shift - r->shoulders.forward.shift * sinf(pitch);
  pitch += .39f * r->compression - .36f * climb;
  y -= .43f * r->compression + .22f * r->tuck;
  if (cameraMode == HELMET)
    helmetLine(r, PT(x, y, z), &facing, &pitch, &bank);
  return (RideView){PT(x, y, z), facing, pitch, bank, climb, rise, settle, sway};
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
