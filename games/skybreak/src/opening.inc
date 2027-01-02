// A slow pan around a real jump over the first headwall. Keep the two
// physics samples private to the title. No steering, clock or score carries
// over to the player's first ride. Navigation delays the demo without
// rewinding the pan, the suspension or the wind.
static Ride openingA, openingB;
static void openingTick(void) {
  openingA = openingB;
  int t = openingB.tick;
  bool whip = t >= 139 && t < 187;
  advance(&openingB, whip ? -.77f : 0, true, whip, t == 102);
}
static void firstJump(void) {
  startRain(&openingB);
  openingB.river = (RiverRun){0};
  openingB.duel = (Duel){0};
  for (int i = 0; i < 88; ++i)
    openingTick();
}
static float blendPose(float a, float b, float t) { return a + (b - a) * t; }
static void openingPose(Ride *actor, int frame) {
  // Follow takeoff at normal speed. Ease to quarter speed for the
  // whip, then accelerate into the landing. Give the suspension time
  // to settle if navigation prolongs the shot beyond the idle timer.
  float u = fminf(1, frame / 300.f);
  float coast = fminf(1, fmaxf(0, (frame - 300) / 60.f));
  float time = 87 + 202 * (u + .095f * sinf(6.2831853f * u)) + 32 * coast * (2 - coast);
  for (int i = openingB.tick; i < time; ++i)
    openingTick();
  float t = fminf(1, time - openingA.tick);
  const Ride *a = &openingA, *b = &openingB;
  actor->s = blendPose(a->s, b->s, t);
  actor->x = blendPose(a->x, b->x, t);
  actor->height = blendPose(a->height, b->height, t);
  actor->crank = blendPose(a->crank, b->crank, t);
  actor->kick = blendPose(a->kick, b->kick, t);
  actor->lean = blendPose(a->lean, b->lean, t);
  actor->compression = blendPose(a->compression, b->compression, t);
  actor->speed = blendPose(a->speed, b->speed, t);
  actor->bike = a->bike;
  actor->bike.pitch = blendPose(a->bike.pitch, b->bike.pitch, t);
}
