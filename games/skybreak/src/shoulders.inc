// Body displacement in metres relative to the riding position. The
// elbows absorb a landing after the fork. Evolve the springs on the
// simulation clock so replays and camera changes get the same pose.
static void shoulderStep(RiderAxis *a, float target, float stiffness, float damper, float limit) {
  a->rate += ((target - a->shift) * stiffness - a->rate * damper) / 60;
  a->shift = fminf(limit, fmaxf(-limit, a->shift + a->rate / 60));
}
static void settleRider(Ride *r, Gradient slope, float impact) {
  Shoulders *body = &r->shoulders;
  const Wheels *w = &r->bike;
  float planted = 1 - ease(r->height, 0, .48f);
  float rolling = ease(w->speed, .55f, 5);
  float load = planted * rolling;
  float carve = cornerLoad(r, slope) / 13.5f;
  float legs = cosf(r->crank) * (1 - ease(w->speed, 12, 18)) * load;
  float across = load * (.052f * carve + .018f * r->lean - .04f * r->bankRoll) + .02f * legs;
  float steep = ease(slope.down, .08f, .78f);
  float forward = load * (.044f * r->tuck - .084f * steep - .079f * r->brakePull);
  forward -= .045f * r->frontLift + .084f * w->pitch;
  forward += .24f * r->tap.pitch;
  float down = .027f * legs * legs + .046f * r->tuck - .025f * load * steep;
  down += .27f * r->compression - .043f * (1 - planted) + .063f * r->tap.pitch;
  if (impact > 0) {
    float strike = fminf(1, impact / 9) * (r->pumped == 48 ? .64f : 1);
    body->down.rate += 1.37f * strike;
    body->forward.rate += .65f * strike;
  }
  shoulderStep(&body->across, across, 172, 19, .094f);
  shoulderStep(&body->forward, forward, 202, 21, .16f);
  shoulderStep(&body->down, down, 286, 20, .103f);
}
