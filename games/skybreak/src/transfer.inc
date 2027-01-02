// A loaded berm gives two exits. Stand up for the regular pump or
// push off the face while pointing back across the singletrack.
bool canTransfer(const Ride *r) {
  return r->trail && !r->jump.id && r->phase == RACING && !r->bike.airTicks && !r->rear && !r->washout &&
         !r->transfer.roll && r->bike.speed >= 5.4f && r->berm.load >= BERM_PRESS && r->berm.peak >= .32f &&
         r->bankHeight >= .22f && !r->berm.cooldown;
}
// Resolve the impulse along the bank normal. Keep the height gained
// climbing the berm as well as the sideways velocity at the takeoff.
// A late jump with the bike already moving across the face carries
// much further out than rolling straight off the top.
static float transferOff(Ride *r, float rise, float slope) {
  Transfer *t = &r->transfer;
  int side = bankSide(r->route);
  float push = 3.54f + .61f * ease(rise, .22f, .9f);
  float up = push / hypotf(1, slope);
  float lateral = up * slope;
  r->slide = -side * fminf(6.1f, lateral + .815f * fmaxf(-.45f, -side * r->slide));
  // The meadow solver already includes the elevation at the takeoff
  // point. A conventional transfer measures from the rut instead.
  r->bike.height = r->river.open ? 0 : rise;
  t->from = side * r->x;
  t->flight = 1;
  t->across = t->last = 0;
  t->roll = t->notice = t->turned = 0;
  r->berm.cooldown = 82;
  return up;
}
// Land outside the rut, then turn back into the hill. The wheels
// have to stay down through the turn. Letting assist coast back in,
// jumping again immediately or just crossing the line in air won't score.
static void rideOut(Ride *r, float inward, bool brake, bool caught) {
  Transfer *t = &r->transfer;
  if (t->notice)
    --t->notice;
  if (!t->flight && !t->roll)
    return;
  int side = bankSide(r->route);
  if (t->flight) {
    t->across = t->from - side * r->x;
    if (r->bike.airTicks)
      return;
    t->flight = 0;
    if (!caught || t->across < TRANSFER_MIN || side * r->x > -.32f || r->phase != RACING) {
      t->notice = TRANSFER_MISS;
      return;
    }
    t->roll = 1;
  } else
    ++t->roll;
  if (brake || r->bike.airTicks || r->rear || r->phase != RACING || t->roll > TRANSFER_CATCH) {
    t->roll = 0;
    t->notice = TRANSFER_MISS;
    return;
  }
  if (inward > .31f)
    ++t->turned;
  if (t->roll < 10 || t->turned < 4 || side * r->slide < .18f)
    return;
  float speed = r->bike.speed, work = 8.6f + 13.5f * ease(t->across, TRANSFER_MIN, 4.7f);
  t->gain = fminf(2.35f, sqrtf(speed * speed + 2 * work) - speed);
  r->bike.speed += t->gain;
  t->last = t->across;
  ++t->runs;
  t->roll = 0;
  t->notice = TRANSFER_REPORT;
  r->forkVelocity += .44f;
}
