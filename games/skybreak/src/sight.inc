// Bank into the approaching bend. Evaluate over several wheel lengths
// so steering corrections do not jerk the horizon. Keep the head more
// upright than the frame, particularly while the bike is airborne.
static float headBank(float s) {
  float sweep = bearing(s + 7) - bearing(s - 3);
  float speed = turnProgress((g.speed - 5) / 12);
  float tilt = -.185f * tanhf(1.33f * sweep) - .052f * g.lean;
  return tilt * speed * (1 - .6f * g.height) * turnProgress(1 - g.fallTicks / 20.f);
}

// The handlebars follow the fork while the eye follows the exit.
static float barTurn, barLift, barRoll;
static void cockpit(float angle, float facing, float pitch, float slope) {
  float turn = facing - angle;
  float whip = g.spin * sinf(3.141593f * turnProgress((g.tick - g.spinStart) / 21.f));
  barTurn = -.105f * tanhf(2.6f * turn) + .066f * g.lean + .23f * whip;
  barRoll = .095f * tanhf(2.5f * turn) + .09f * g.lean + .29f * whip;
  barLift = 67 * tanhf(2.2f * (pitch - slope)) + 58 * g.height - 268 * g.compression;
  if (g.phase != RACING && g.phase != FALL)
    barTurn = barRoll = barLift = 0;
  float fall = bankCrash() ? 0 : g.fallTicks / 60.f;
  P hub = PT(.23f * barTurn, -.315f + .00046f * barLift - .24f * fall, -.385f);
  hub = add(eye->base.position, t3_vec3_apply_quat(hub, eye->base.quaternion));
  t3_object_set_position(helmetWheel, hub.x, hub.y, hub.z);
  t3_quat q = t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), -barRoll));
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 1, 0), -barTurn));
  t3_object_set_quaternion(helmetWheel, t3_quat_multiply(q, rigs[1].front->quaternion));
}

// Leave the skyline level in world space. Reserve enough of the panorama
// for the rotated viewport's corners even at maximum lean.
static void vista(P origin, P right, P up, float pitch, float facing, float bank, float descent) {
  float zoom = (route == VERTIGO ? 1 : .945f) + .43f * descent * descent;
  float panX = -900 * facing, panY = 0;
  if (route == CLOUDSPIRE) {
    zoom = .778f + .15f * descent;
    panY = 650 * tanhf(2.55f * (pitch - .44f));
    panX = -48 - 604 * facing;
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
