// On the last metres of a jump, shift weight to the rear axle. Do
// not change the ballistic path or allow steering to add airtime.
// After rear contact, pitch responds to the hips and the gradient.
// Release a little at a time to stay below the balance point.
static void trailManual(Ride *r, Gradient road, bool brake, bool landed, float metres) {
  Wheels *w = &r->bike;
  if (r->setDown)
    r->setDown--;
  if (!r->rear && !r->frontLift)
    r->overBalance = 0;
  if (r->washout)
    r->washout--;
  float old = r->frontLift;
  if (w->airTicks) {
    if (r->rear) {
      // The rear tyre has also left the ground. Settle the same way
      // as on a normal jump and start the next landing uncredited.
      r->rear = r->manualTicks = 0;
      r->manualDistance = 0;
    }
    float ready = ease(w->airTicks, 4, 14) * (1 - ease(w->span - w->airTicks, 2, 20));
    bool load = !brake && r->holdJump && w->span > 15 && fabsf(r->kick) < .37f;
    r->frontLift += .27f * ((load ? .323f * ready : 0) - old);
    if (r->frontLift < .001f)
      r->frontLift = 0;
    return;
  }
  if (landed && r->holdJump && !brake && old > .177f && w->speed > 4.65f && !r->sideways &&
      r->bankHeight < .4f) {
    r->rear = 1;
    r->manualTicks = r->overBalance = r->setDown = r->washout = 0;
    r->manualDistance = 0;
    r->pitchRate = .55f;
  }
  if (!r->rear) {
    r->frontLift = fmaxf(0, old - .069f);
    return;
  }
  bool unstable = brake || w->speed < 2.83f || r->bankHeight > .61f || fabsf(r->slide) > 3.54f;
  if (unstable)
    r->overBalance = 1;
  float rate = r->holdJump && !r->overBalance ? .64f + .71f * old - .23f * road.down
               : r->overBalance               ? -3.65f
                                              : -1.95f;
  r->pitchRate += (rate - r->pitchRate) * .244f;
  r->frontLift = fmaxf(0, old + r->pitchRate / 60);
  if (r->frontLift >= 1) {
    r->frontLift = 1;
    r->overBalance = 1;
    r->pitchRate = -.19f;
    r->washout = 71;
    w->speed *= .87f;
  }
  if (r->frontLift > .18f && !r->overBalance) {
    ++r->manualTicks;
    r->manualDistance += metres;
  }
  if (r->frontLift == 0) {
    r->forkVelocity += r->overBalance ? 1.62f : .69f;
    if (!r->overBalance && r->manualDistance >= 4 && r->manualTicks >= 18) {
      ++r->manuals;
      r->setDown = MANUAL_NOTICE;
      r->lastManual = r->manualDistance;
      r->bestManual = fmaxf(r->bestManual, r->lastManual);
      // Carry some of the front wheel's energy into the run-out.
      w->speed += fminf(.83f, .042f * r->lastManual);
    }
    r->rear = r->manualTicks = 0;
    r->manualDistance = r->pitchRate = 0;
  }
}
