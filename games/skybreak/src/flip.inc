// Angular momentum belongs to the whole rig. Place the pivot between
// the bottom bracket and the rider's hips, then recover the world-space
// frame origin. Rotating around the rear tyre here would throw the rider
// through the trail when the bike turns upside down.
static P flipCentre(t3_object *bike) {
  return add(bike->position, t3_vec3_apply_quat(PT(0, .97f, -.153f), bike->quaternion));
}
// Preserve the actual world rotation of the player's rig. It includes
// the grade, lean and the off-axis tilt set at takeoff.
static t3_quat pilotTurn;
static bool helmetLocked(void) {
  return route == CROWNLINE && g.trail && helmetFlips && cameraMode == HELMET && !demo && !replay &&
         g.phase == RACING;
}
static void somersault(t3_object *bike, float fraction, int spot) {
  P pivot = flipCentre(bike);
  float pitch = 6.2831853f * fraction;
  // Extending too soon arrests the tuck. Holding through the last
  // quarter drives the front down. Resolve at contact with the fork.
  if (bike == player && g.trail && g.turns > 1)
    fraction /= g.turns;
  if (spot == -1)
    pitch -= .396f * sinf(3.141593f * turnProgress((fraction - .38f) / .62f));
  if (spot == -2)
    pitch += .27f * sinf(3.141593f * turnProgress((fraction - .92f) / .08f));
  if (bike == player && g.trail) {
    // An airborne bike cannot change its angular momentum by steering.
    // Choose the axis once, relative to the takeoff and gravity. The
    // changing grade and lean under the flight must not tip it again.
    float a = bearing(g.flipStation);
    P axis = lateral(a, 1);
    if (g.offAxis)
      axis = unit(add(axis, add(PT(0, .495f * g.offAxis, 0), along(a, -.217f * g.offAxis))));
    pilotTurn = t3_quat_from_axis_angle(axis, pitch);
    t3_object_set_quaternion(bike, t3_quat_multiply(pilotTurn, bike->quaternion));
  } else {
    t3_quat turn = t3_quat_from_axis_angle(PT(1, 0, 0), pitch);
    t3_object_set_quaternion(bike, t3_quat_multiply(bike->quaternion, turn));
  }
  P at = add(bike->position, difference(pivot, flipCentre(bike)));
  t3_object_set_position(bike, at.x, at.y, at.z);
}
// A side view holds the horizon steady through inversion. Track the
// rider's hips, leaving enough room to see the landing as they unfold.
// Replays have their own lens and never interrupt the orbit.
static bool flipView(void) {
  return g.phase == RACING && !replay && !demo && !helmetLocked() && (g.flip || g.flipNotice > 42);
}
static P flipCamera(float s, float angle, float *facing, float *pitch) {
  float u = g.flip ? (g.tick - g.flipStart) / (float)g.flip : 1 + (54 - g.flipNotice) / 36.f;
  float slope = incline(s);
  P down = add(along(angle, cosf(slope)), PT(0, -sinf(slope), 0));
  P up = uphillNormal(s, slope);
  P target = flipCentre(player);
  float wrap = 1.32f - .59f * turnProgress((u - .33f) / 1.1f);
  // Look along the inclined axis as the bike turns over. From above
  // the tyres overlap and hide the rider on an outward rotation.
  float bank = g.trail && g.offAxis * mountainSide() < 0 ? sinf(3.141593f * fminf(u, 1)) : 0;
  wrap += .48f * bank;
  // Start moving behind the rear wheel before entering a rock cut.
  if (route != CROWNLINE)
    wrap -= .51f * turnProgress((u - .57f) / .39f);
  float reach = 3.93f + .84f * u;
  float lift = 1.52f + .63f * u - 2.11f * bank;
  if (route == CROWNLINE && g.trail) {
    float arch = sinf(3.14159265f * fminf(1, u));
    float bend = tuftField(.0073f * s, .15f);
    float catch = turnProgress((u - .47f) / .65f);
    if (airLens == CHASE) {
      // A wide reverse angle, outside the ridge. The unbroken trail
      // and the patch of ground the tyres must reach stay in frame.
      wrap = -.76f - .41f * arch + .49f * catch + .28f * bend;
      reach = 5.74f + 1.55f * arch - .67f * catch;
      lift = 2.18f + 1.65f * arch + .49f * bend;
    } else if (airLens == SHOULDER) {
      // Track the uphill bar end, dropping to axle height at the top
      // of the arc. Reveal the next bend as the rider extends.
      wrap = 1.04f + .49f * arch - .56f * catch + .21f * bend;
      reach = 3.97f + .26f * arch + .49f * catch;
      lift = 1.48f - 1.85f * arch + .48f * catch - .42f * bend;
    } else {
      wrap += .29f * bend;
      lift += .61f * bend * arch;
    }
  }
  P pivot = add(target, mul(up, lift));
  P arm = add(mul(down, -cosf(wrap)), lateral(angle, mountainSide() * sinf(wrap)));
  P lens = add(pivot, mul(arm, reach));
  P eyePoint = clearBoom(s, target, lens);
  // A wall can demand so much vertical clearance that the rider shrinks
  // to a dot. Move around the rider toward the open trail, then test
  // that sightline too. The same turn is reproducible after a seek.
  float clearance = eyePoint.y - lens.y;
  if (clearance > 1.18f) {
    float angleBack = wrap * (1 - .81f * turnProgress((clearance - 1.18f) * .238f));
    P back = add(mul(down, -cosf(angleBack)), lateral(angle, mountainSide() * sinf(angleBack)));
    eyePoint = clearBoom(s, target, add(pivot, mul(back, reach)));
  }
  P aim = add(target, mul(down, .47f + .45f * u));
  P ray = difference(aim, eyePoint);
  *facing = atan2f(ray.x, -ray.z);
  *pitch = atan2f(-ray.y, hypotf(ray.x, ray.z));
  return eyePoint;
}
