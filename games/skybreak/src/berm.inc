// Press into a bank, then extend the legs as the tyres run back
// into the rut. Pressing on level ground is still an ordinary tuck.
static void clearBerm(Berm *b) {
  b->load = b->ready = b->exit = 0;
  b->peak = 0;
}
static void pumpBerm(Ride *r, float rise, float inward, bool blocked) {
  Berm *b = &r->berm;
  if (b->notice)
    --b->notice;
  if (b->cooldown)
    --b->cooldown;
  if (blocked || r->bike.speed < 4.2f || b->cooldown) {
    clearBerm(b);
    return;
  }
  float falling = -r->slide * bankSide(r->route);
  // Re-entering the bank after reaching the flat starts a fresh
  // compression, even when the previous one was too short to arm.
  if (b->exit && rise >= .093f)
    clearBerm(b);
  if (rise >= .093f && r->crouch) {
    b->peak = fmaxf(b->peak, rise);
    if (b->load < BERM_PRESS)
      ++b->load;
  }
  if (!b->load)
    return;
  if (rise < .038f && ++b->exit > 7) {
    clearBerm(b);
    return;
  }
  bool armed = b->peak >= .227f && b->load >= BERM_PRESS;
  if (armed && inward < .48f && falling > .84f && rise < b->peak - .012f)
    b->ready = 1;
  // A second climb cancels the release window. Do not let a rider
  // carry a charge through a stop or reverse back up the slope.
  if (b->ready && (falling < -.13f || inward > .56f)) {
    clearBerm(b);
    return;
  }
  if (r->crouch)
    return;
  if (b->ready) {
    // Work per unit mass depends on both the drop and the timing.
    // Keep the same energy budget at speed. A well-timed extension
    // adds most to a slower run. It never changes the flight solver.
    float depth = ease(b->peak, .23f, .64f);
    float timed = 1 - ease(fabsf(rise - .082f), .067f, .28f);
    float work = (5.4f + 6.9f * depth) * (.57f + .43f * timed) * (1 - .072f * b->exit);
    float speed = r->bike.speed;
    b->gain = fminf(1.53f, sqrtf(speed * speed + 2 * work) - speed);
    r->bike.speed += b->gain;
    r->forkVelocity += .74f * timed + .45f;
    b->notice = BERM_REPORT;
    b->cooldown = 82;
    ++b->pumps;
  }
  clearBerm(b);
}
