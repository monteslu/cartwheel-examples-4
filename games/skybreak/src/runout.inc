// The timing beam freezes the competitive state. Move a copy through
// the runout for the finish cameras. The rider can still retry on the
// first frame or go straight back into the original input history.
static void coastThrough(void) {
  if (g.s < length(g.route) && !g.sprint && !g.trap.id)
    return; // The other rider reached the line first.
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
static float finishZoom(void) { return finishShot == 1 ? 1.51f : finishShot == 2 ? 1.83f : 1.72f; }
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
