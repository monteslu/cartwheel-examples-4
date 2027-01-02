// Search the six seconds we actually have. A score arrives after the
// wheels settle. Place the tripod at the apex or waterline, and leave
// enough room in the shot to see the approach and follow-through.
typedef struct {
  int tick, rank;
  const char *name;
} Cut;
static const Ride *reelFrame(int t) { return t == liveBike.tick ? &liveBike : &history[t % HISTORY].bike; }
static Cut bestMoment(void) {
  int end = replayEnd();
  Cut best = {end - 48 > oldest ? end - 48 : oldest, 0, "RIDE"};
  int crest = oldest, water = -1, transfer = -1, air = 0;
  float rise = 0;
  int spread = -1, lastSpread = -1;
  for (int t = oldest; t <= end; t++) {
    const Ride *r = reelFrame(t);
    if (r->height > 0) {
      if (!air || r->height > rise) {
        rise = r->height;
        crest = t;
      }
      air++;
      if (r->hands.reach == 1) {
        if (spread < 0)
          spread = t;
        lastSpread = t;
      }
    }
    if (r->skim.wet && water < 0)
      water = t;
    if (r->transfer.flight && transfer < 0)
      transfer = t;
    if (t == oldest)
      continue;
    const Ride *last = reelFrame(t - 1);
    if (r->skim.state == FORD_SCORED && last->skim.state != FORD_SCORED && best.rank <= 8) {
      int hit = water < 0 ? t : water + r->skim.wet / 2;
      best = (Cut){hit < t ? hit : t, 8, "STREAM SKIM"};
    }
    if (r->transfer.runs > last->transfer.runs && best.rank <= 7) {
      int touch = transfer < 0 ? t : (transfer + t - last->transfer.roll) / 2;
      best = (Cut){touch < oldest ? t : touch, 7, "TRANSFER"};
    }
    if (!r->transfer.flight && !r->transfer.roll)
      transfer = -1;
    if (r->gap.runs > last->gap.runs && best.rank <= 7)
      best = (Cut){crest, 7, "CLIFF GAP"};
    if (r->rim.runs > last->rim.runs && best.rank <= 6)
      best = (Cut){t - 9 > oldest ? t - 9 : t, 6, "EDGE RUN"};
    if (r->berm.pumps > last->berm.pumps && best.rank <= 4)
      best = (Cut){t - 10 > oldest ? t - 10 : t, 4, "BERM"};
    if ((r->passes > last->passes || r->duel.passing > last->duel.passing) && best.rank <= 3)
      best = (Cut){t, 3, "PASS"};
    if (r->manuals > last->manuals && best.rank <= 3)
      best = (Cut){t - 17 > oldest ? t - 17 : t, 3, "MANUAL"};
    if (air && (r->height <= 0 || t == end)) {
      if (r->flips > last->flips && best.rank <= 8)
        best = (Cut){crest, 8, "BACKFLIP"};
      // A late extension can happen well after the crest. Frame the
      // actual pose and require the catch to have survived touchdown.
      else if (spread >= 0 && r->hands.landed > last->hands.landed && best.rank <= 8)
        best = (Cut){spread + (lastSpread - spread) / 2, 8, "NO HANDER"};
      else if ((r->whips > last->whips || r->tricks > last->tricks) && best.rank <= 6)
        best = (Cut){crest, 6, "TRICK"};
      else if (air > 12 && rise > .26f && best.rank <= 2)
        best = (Cut){crest, 2, "AIR"};
      spread = lastSpread = -1;
      air = 0;
    }
  }
  return best;
}
