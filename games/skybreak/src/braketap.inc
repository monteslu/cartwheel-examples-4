// On a long jump the brake slows the rear wheel and tips the frame
// forward. The wheel only has so much spin to give. Preserve the
// ballistic trajectory and let the rider change the touchdown attitude.
bool canBrakeTap(const Ride *r) {
  const Wheels *w = &r->bike;
  return r->river.open && r->phase == RACING && !r->scope && r->tap.stage == TIP_FREE &&
         !r->flip && !r->hands.stage && !r->rear && !r->holdJump && !r->transfer.flight && r->peakKick < .1f &&
         w->span >= 76 && w->airTicks >= 9 && w->span - w->airTicks >= 40 && r->height > .43f;
}

static void rotateDown(Ride *r, bool brake, bool pedal, float steer) {
  BrakeTap *a = &r->tap;
  const Wheels *w = &r->bike;
  bool down = brake && !a->held;
  a->held = brake;
  if (down && fabsf(steer) < .22f && canBrakeTap(r))
    a->stage = TIP_SQUEEZE;
  if (!a->stage)
    return;
  if ((brake && fabsf(steer) > .42f) || (a->stage == TIP_SETTLE && down) || r->flip ||
      r->holdJump || r->peakKick >= .32f)
    a->stage = TIP_CANCEL;
  if (a->stage == TIP_SQUEEZE) {
    if (brake) {
      // The disc spins down in about a tenth of a second. The ratio
      // of wheel to loaded bike inertia limits the pitch rate. Brace
      // against the bars at high wheel speeds.
      a->lock = fminf(1, a->lock + 3.72f / fmaxf(8, w->speed));
      float omega = fminf(.57f, .0094f * w->speed / .372f);
      a->rotation = fminf(.323f, a->rotation + omega * a->lock / 60);
      if (a->rotation > TIP_END)
        a->stage = TIP_LATE;
    } else {
      a->stage = a->rotation < TIP_START ? TIP_EARLY :
                 w->span - w->airTicks < 7 ? TIP_LATE : TIP_SETTLE;
    }
  }
  // The rider brings the rear wheel back around under pedal pressure.
  // Ease out before contact even when the landing is uphill of the line.
  if (!brake && pedal)
    a->lock = fmaxf(0, a->lock - .067f);
  float angle = a->stage == TIP_SQUEEZE || (a->stage == TIP_LATE && brake)
                    ? a->rotation : a->stage == TIP_SETTLE ? .069f : 0;
  a->pitch += .22f * (angle - a->pitch);
}

static void catchTap(Ride *r, float impact, bool clean, bool brake) {
  BrakeTap *a = &r->tap;
  if (a->stage == TIP_SQUEEZE)
    a->stage = TIP_LATE;
  if (a->stage == TIP_SETTLE) {
    if (clean && !brake && fabsf(r->slide) < 2.6f && impact > 0) {
      // With both tyres tracking the slope, recover a fraction of the
      // normal kinetic energy that would go into the fork and rider.
      float v = r->bike.speed;
      r->bike.speed = fminf(v + 1.08f, sqrtf(v * v + .43f * impact * impact));
      a->stage = TIP_DONE;
      ++a->landed;
    } else
      a->stage = TIP_CANCEL;
  }
  a->pitch = a->lock = 0;
}
