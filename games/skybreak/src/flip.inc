// Angular momentum belongs to the whole rig. Place the pivot between
// the bottom bracket and the rider's hips, then recover the world-space
// frame origin. Rotating around the rear tyre here would throw the rider
// through the trail when the bike turns upside down.
static P flipCentre(t3_object *bike) {
  return add(bike->position, t3_vec3_apply_quat(PT(0, .97f, -.153f), bike->quaternion));
}
static void somersault(t3_object *bike, float fraction, int spot) {
  P pivot = flipCentre(bike);
  float pitch = 6.2831853f * fraction;
  // Extending too soon arrests the tuck. Holding through the last
  // quarter drives the front down. Resolve at contact with the fork.
  if (spot == -1)
    pitch -= .396f * sinf(3.141593f * turnProgress((fraction - .38f) / .62f));
  if (spot == -2)
    pitch += .27f * sinf(3.141593f * turnProgress((fraction - .92f) / .08f));
  // Lean at takeoff to set an inclined angular momentum axis.
  // Keep it fixed in the local flight frame for the full revolution.
  // The rider, pedals and controls turn together around the same pivot.
  P axis = PT(1, 0, 0);
  if (bike == player && g.trail && g.offAxis)
    axis = unit(PT(1, .581f * g.offAxis, .228f * g.offAxis));
  t3_quat turn = t3_quat_from_axis_angle(axis, pitch);
  t3_object_set_quaternion(bike, t3_quat_multiply(bike->quaternion, turn));
  P at = add(bike->position, difference(pivot, flipCentre(bike)));
  t3_object_set_position(bike, at.x, at.y, at.z);
}
// A side view holds the horizon steady through inversion. Track the
// rider's hips, leaving enough room to see the landing as they unfold.
// Replays have their own lens and never interrupt the orbit.
static bool flipView(void) { return g.phase == RACING && !replay && !demo && (g.flip || g.flipNotice > 42); }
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
  P pivot = add(target, mul(up, 1.52f + .63f * u - 2.11f * bank));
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
