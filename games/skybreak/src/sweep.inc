// Keep the past half minute of distinct Trail moves. Each successful
// move refreshes only its own timer. Two can arrive on the same landing.
static void sweepTrail(Ride *r, unsigned landing) {
  Sweep *s = &r->sweep;
  if (s->award)
    --s->award;
  if (s->notice)
    --s->notice;
  if (r->phase == FALL || r->sideways || r->washout) {
    int best = s->best;
    *s = (Sweep){.best = best};
    return;
  }
  unsigned events = landing;
  if (r->setDown == MANUAL_NOTICE)
    events |= 1u << SWEEP_MANUAL;
  if (r->driftBoost == SLIDE_REPORT)
    events |= 1u << SWEEP_SLIDE;
  if (r->duel.notice == CHASE_NOTICE && r->duel.won)
    events |= 1u << SWEEP_PASS;
  // Ride up through 40 cm and return to the low part of the rut
  // within three seconds. A jump over the bank doesn't count.
  if (r->bike.airTicks || r->bike.speed < 4) {
    s->bank = 0;
  } else if (r->bankHeight >= .40f && !s->bank) {
    s->bank = 1;
  } else if (s->bank) {
    if (r->bankHeight < .035f) {
      if (s->bank <= 180)
        events |= 1u << SWEEP_BANK;
      s->bank = 0;
    } else if (s->bank <= 180)
      ++s->bank;
  }
  int count = 0, mask = 0;
  for (int i = 0; i < SWEEP_MOVES; ++i) {
    if (events & (1u << i))
      s->left[i] = SWEEP_SPAN;
    else if (s->left[i])
      --s->left[i];
    if (s->left[i]) {
      ++count;
      mask |= 1u << i;
    }
  }
  if (count == SWEEP_MOVES && s->count != count)
    s->notice = SWEEP_NOTICE;
  s->count = count;
  s->active = mask;
  if (count > s->best)
    s->best = count;
}
