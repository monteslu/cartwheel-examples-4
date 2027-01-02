// Knockout uses the full coastal road. Time the chase across short
// straights where there is room to move out of a wake before the line.
const int beams[CUTS] = {267, 521, 887, FINISH};

bool cleanKnockout(const Race *r) {
  const Knockout *k = &r->ko;
  if (r->mode != KNOCKOUT || r->phase != WON || r->pack.rank != 1 || !isfinite(r->s) || r->s < FINISH ||
      r->ticks > REPLAY_LIMIT || r->ticks <= 0 || k->cut != CUTS || k->split[CUTS - 1] != r->ticks ||
      k->safe != CUTS)
    return false;
  int riders = 0;
  for (int i = 0; i < CUTS; i++) {
    if (k->place[i] < 1 || k->place[i] > CUTS - i || k->out[i] < 0 || k->out[i] >= PACK_RIVALS ||
        k->split[i] <= (i ? k->decision[i - 1] : 0) || k->decision[i] < k->split[i] ||
        k->decision[i] > r->ticks || !isfinite(k->margin[i]) || k->margin[i] < 0)
      return false;
    riders |= 1 << k->out[i];
  }
  return riders == (1 << PACK_RIVALS) - 1 && riders == k->retired;
}

// A split is decided immediately when the next-to-last board reaches
// the line. Interpolate each crossing in this tick before comparing
// riders. Taking their order at the end of the tick can be wrong by
// several centimetres. Exact ties go to the player.
static void cutField(Race *r, const PackRider *a, const PackRider *b) {
  Knockout *k = &r->ko;
  int cut = k->cut;
  const int field = (1 << (PACK_RIVALS + 1)) - 1;
  while (cut < CUTS) {
    int pending = field & ~(k->retired | k->crossing);
    int board = -1;
    float when = 2;
    for (int i = 0; i <= PACK_RIVALS; i++) {
      if (!(pending & (1 << i)) || b[i].s < beams[cut])
        continue;
      float t = (beams[cut] - a[i].s) / (b[i].s - a[i].s);
      if (t <= when) {
        board = i;
        when = t;
      }
    }
    if (board < 0)
      break;
    int place = 1;
    for (int bits = k->crossing; bits; bits &= bits - 1)
      place++;
    if (board == LOCAL_RIDER) {
      k->place[cut] = place;
      k->split[cut] = r->ticks;
      k->safe++;
    }
    k->crossing |= 1 << board;
    if (place < CUTS - cut)
      continue;
    int last = 0;
    int waiting = pending & ~(1 << board);
    if (!waiting)
      return;
    while (!(waiting & (1 << last)))
      last++;
    int rider = last == LOCAL_RIDER ? board : last;
    float player = blend(a[LOCAL_RIDER].s, b[LOCAL_RIDER].s, when);
    k->margin[cut] = player - blend(a[rider].s, b[rider].s, when);
    k->decision[cut] = r->ticks;
    k->out[cut] = last;
    k->retired |= 1 << last;
    k->crossing = 0;
    k->cut++;
    if (last == LOCAL_RIDER) {
      k->place[cut] = r->pack.rank = place + 1;
      r->phase = BEATEN;
      break;
    }
    // Coast onto the nearer shoulder after losing the place. Pick a
    // side once so the board never cuts back through a following pair.
    k->turnOff[last] = b[last].x > 0 ? 1 : -1;
    if (k->cut == CUTS) {
      r->pack.rank = 1;
      r->phase = WON;
      break;
    }
    cut++;
  }
}
