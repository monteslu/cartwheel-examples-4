// The timing beam freezes the competitive state. Move a copy through
// the runout for the finish cameras. The rider can still retry on the
// first frame or go straight back into the original input history.
static void coastThrough(void) {
  // Preserve both stations at the interpolated first crossing for
  // a head-to-head photograph, including a win on a short course.
  if (g.river.active || (g.s < length(g.route) && !g.sprint && !g.trap.id))
    return;
  if (g.height > 0 || g.lift > 0)
    return;
  float t = fminf(1, podiumTime / 307.f);
  float ease = t * (2 - t);
  // Pick up the rider beyond the timing arch. Use distance along the
  // actual slope so the same cut clears the poles on a steep headwall.
  float stride = fmaxf(1, wheelDistance(g.s + .5f) - wheelDistance(g.s - .5f));
  float delta = (4.45f + 6.28f * ease) / stride;
  g.s += delta;
  g.crank += ease * 1.47f;
  g.x *= 1 - .52f * ease;
  g.slide *= 1 - ease;
  g.lean *= 1 - ease;
  g.bankRoll *= 1 - ease;
  g.frontLift *= 1 - ease;
  g.compression *= 1 - ease;
  g.drift *= 1 - ease;
  g.rival += delta;
  g.rivalCrank += ease * 1.63f;
  for (int i = 0; i < OPPONENTS; ++i) {
    g.pack[i].s += delta;
    g.pack[i].crank += ease * (1.31f + .23f * i);
  }
}
static float finishZoom(void) {
  if (finishShot == PHOTO) {
    float spread = fmaxf(0, fabsf(g.duel.line - g.x) - 1.22f);
    float jump = fmaxf(0, fabsf(g.guide.height - g.height) - .45f);
    float scale = 1 + .28f * fabsf(g.river.margin) + .31f * spread + .24f * jump;
    if (g.river.open)
      scale += .146f + .23f * spread;
    return (10.87f + 7.6f * photoZoom) / scale;
  }
  return finishShot == 1 ? 1.51f : finishShot == 2 ? 1.83f : 1.72f;
}
static cw_vec2 photoChip[2];
// Roll the sensor to keep the timing beam vertical throughout the sweep.
// Four Cross measures both bikes at the same station across the entire
// meadow. Its plane is vertical, even if one bike is higher on the bank.
static P photoCamera(float *facing, float *pitch, float *bank) {
  float line = raceLine(&g);
  float heading = bearing(line), slope = g.four.active ? 0 : incline(line);
  P normal = uphillNormal(line, slope);
  // At the ford and the ridge a high wall rises immediately beside
  // the pole. Mount the lens over the open valley at those two gates.
  float side = g.river.rain ? 1 : -1;
  P across = lateral(heading, side);
  P tangent = mul(add(along(heading, cosf(slope)), PT(0, -sinf(slope), 0)), side);
  P ray = add(mul(normal, -cosf(photoTilt)), mul(across, -sinf(photoTilt)));
  *facing = atan2f(ray.x, -ray.z);
  *pitch = atan2f(-ray.y, hypotf(ray.x, ray.z));
  P level = lateral(*facing, 1);
  *bank = atan2f(dot(cross(level, ray), tangent), dot(level, tangent));
  P red = add(ground(g.rival, g.duel.line), PT(0, g.guide.height, 0));
  P midpoint = mul(add(player->position, red), .5f);
  P target = add(midpoint, mul(normal, .824f));
  if (!g.four.active)
    return add(target, mul(ray, -25));
  // Both timing chips are measured at their bike's station, independent
  // of fork travel and any pitch or yaw of the front wheel in the air.
  P beam = centerline(line);
  target = add(target, mul(tangent, dot(difference(beam, target), tangent)));
  P lens = add(target, mul(ray, -25));
  float pixels = 540 * finishZoom() / tanf(eye->fov * .00872664626f);
  P up = cross(tangent, ray);
  for (int i = 0; i < 2; ++i) {
    P base = i ? red : add(ground(g.s, g.x), PT(0, g.height, 0));
    P aim = difference(add(base, PT(0, .58f, 0)), lens);
    float k = pixels / dot(aim, ray);
    photoChip[i] = V(960 + dot(aim, tangent) * k, 540 - dot(aim, up) * k);
  }
  return lens;
}
static P finishCamera(float s, float angle, float *facing, float *pitch) {
  // Rotate in the slope plane, so the wheels stay in frame even on
  // the steepest courses. Bias composition to leave room on the right.
  float u = turnProgress(podiumTime / 297.f);
  float slope = incline(s);
  P down = add(along(angle, cosf(slope)), PT(0, -sinf(slope), 0));
  P normal = uphillNormal(s, slope);
  float sweep = finishShot == 1 ? 2.26f + .39f * u : finishShot == 2 ? .31f + .2f * u : 1.04f + .28f * u;
  float side = mountainSide();
  if (g.river.active && !finishShot) {
    // Shoot back across both flying bikes, with the valley behind them.
    // Leave just enough fore-aft offset to clear the timing pole.
    sweep = g.river.wire ? 2.61f - .24f * u : 2.21f - .37f * u;
    if (g.river.open) {
      // Look down the finish jump across the pair. Choose a
      // direction perpendicular to the actual gap in the air so
      // one rider cannot cover the other as the camera comes around.
      float gap = fminf(2.5f, fmaxf(-2.5f, g.river.margin));
      float x = g.duel.line - g.x;
      float turn = atan2f(copysignf(1, x) * gap, fabsf(x) + .02f);
      sweep = 3.141593f + turn + .31f * (u - .5f);
    }
    side = -side;
  }
  P arm = add(mul(down, cosf(sweep)), lateral(angle, -side * sinf(sweep)));
  float distance = finishShot == 1 ? 4.95f : finishShot == 2 ? 2.82f : 3.96f - .26f * u;
  float rise = finishShot == 1 ? 2.94f - .65f * u : finishShot == 2 ? 1.46f : 1.34f - .34f * u;
  P aim = add(player->position, mul(normal, finishShot == 2 ? 1.09f : .88f));
  P axis = player->position;
  if (g.river.active) {
    // For a close finish, frame the two wheelbases together. The red
    // rider can still be climbing the jump as the player descends.
    float gap = fabsf(g.river.margin);
    float pair = 1 - turnProgress((gap - 1.83f) / 3.35f);
    P red = add(ground(g.rival, g.duel.line), PT(0, g.guide.height, 0));
    P offset = mul(difference(red, player->position), .5f * pair);
    aim = add(aim, offset);
    axis = add(axis, offset);
    distance += ((finishShot == 2 ? 2.41f : .84f) + .68f * gap) * pair;
    rise += (.37f + .22f * gap) * pair;
    if (g.river.open) {
      float span = fabsf(g.duel.line - g.x);
      distance += fmaxf(0, span - 1.52f) * 1.32f * pair;
      rise += .88f;
    }
    // The bank at High Wire's timing beam rises to eye level.
    if (g.river.wire && !finishShot)
      rise += 1.67f;
  }
  P lens = add(axis, add(mul(normal, rise), mul(arm, distance)));
  P ray = difference(aim, lens);
  float horizontal = hypotf(ray.x, ray.z);
  float turn =
      finishHidden ? 0 : atanf(.456f / finishZoom() * hypotf(horizontal, ray.y) / fmaxf(.5f, horizontal));
  *facing = atan2f(ray.x, -ray.z) + turn;
  *pitch = atan2f(-ray.y, horizontal * cosf(turn));
  return lens;
}
