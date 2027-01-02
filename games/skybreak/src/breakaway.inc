// Take the red jersey by riding clear for two seconds within a
// twenty-second chase. Separation follows the hill in world metres.
static float separation(const Ride *r) {
  float run = courseRun(r->route, r->rival) - courseRun(r->route, r->s);
  float rise = elevation(r->route, r->rival) - elevation(r->route, r->s);
  return copysignf(hypotf(run, rise), r->rival - r->s);
}
bool canChallenge(const Ride *r) {
  if (!r->trail || r->trap.id || r->river.active || r->phase != RACING || r->duel.time || r->duel.notice ||
      r->bike.speed < 4 || r->bike.airTicks)
    return false;
  float lead = separation(r);
  return lead > 3 && lead < 17 && r->s + 32 < length(r->route);
}
bool challenge(Ride *r) {
  if (!canChallenge(r)) {
    if (r->phase == RACING && r->trail && !r->duel.time && !r->duel.notice)
      r->duel.refused = 78;
    return false;
  }
  float lead = separation(r);
  r->duel = (Duel){.time = CHASE_LIMIT,
                   .line = riderLine(r, r->rival, r->s),
                   .rate = r->duel.rate,
                   .bank = r->duel.bank,
                   .distance = lead,
                   .gap = lead,
                   .attempts = r->duel.attempts + 1,
                   .wins = r->duel.wins};
  return true;
}
// A crosswind on the last leg of Pursuit strips most of the sheltered
// air away from both riders. Following still pays on a straight.
static float wakeSaving(const Ride *r) { return .00135f * shelter(r); }
// Keep the shoulders and the drag calculation on the same line.
float ridgeTuck(const Ride *r, float s) {
  // Sit up before the blind first lip and across the flat
  // saddle. Commit to the last plunge all the way to the flags.
  float lip = ease(s, 917, 937) * (1 - ease(s, 976, 990));
  float saddle = ease(s, 1026, 1044) * (1 - ease(s, 1062, 1081));
  float tuck = 1 - .18f * lip - .21f * saddle;
  if (r->river.pursuit)
    tuck = 1 - .8f * (.18f * lip + .21f * saddle);
  if (inBowl(r, s)) {
    // Sit tall to read the landing, then fold into the straight.
    float sight = ease(s, 60, 71) * (1 - ease(s, 91, 106));
    float bank = ease(s, 106, 113) * (1 - ease(s, 118, 134));
    tuck = 1 - .08f * sight - .05f * bank;
  }
  return tuck;
}
// The leader has the same rolling resistance and crest speed limit
// as the player. Accelerate independently of the rider in pursuit.
static float chasePace(const Ride *r, Gradient slope) {
  Ride red = {.route = r->route, .s = r->rival, .bike = r->guide, .speed = r->rivalSpeed};
  float begin = ease(CHASE_LIMIT - r->duel.time, 0, 80);
  red.tuck = begin * (.31f + .26f * sinf(.081f * r->rival + .42f * r->route));
  // Get low on the run to the water. If the player gets by, red
  // can use the same slipstream, at the same range and lateral offset.
  if (r->river.active) {
    if (r->river.open) {
      red.river.open = r->river.open;
      red.tuck = ridgeTuck(r, r->rival);
      red.x = r->duel.line;
      red.slide = r->duel.rate;
    } else if (r->river.rain) {
      red.river.rain = 1;
      // Red sits up before each slick crossing to keep the tyre biting.
      red.tuck = rainTuck(r->rival);
      red.x = r->duel.line;
    } else if (r->river.wire) {
      // Red opens up over the central rolls, then tucks to the line.
      // There is no elastic catch-up when the other rider gets clear.
      red.tuck = 1 - .131f * ease(r->rival, 225, 258) * (1 - ease(r->rival, 316, 335));
    } else {
      float low = ease(r->rival, 46, 61) * (1 - ease(r->rival, 84, 102));
      red.tuck += (1 - red.tuck) * low * .77f;
    }
    float lead = -separation(r), offset = fabsf(r->duel.line - r->x);
    float wake = (1 - ease(offset, .32f, 1.24f)) * ease(lead, .68f, 2.5f) * (1 - ease(lead, 7, 14));
    float drag = wake * wakeSaving(r) * red.bike.speed * red.bike.speed;
    return trailDrive(&red, slope, true, false, 0) + drag;
  }
  return trailDrive(&red, slope, true, false, 0);
}
static float pursue(Ride *r, float drive, bool brake) {
  Duel *d = &r->duel;
  float lead = separation(r), v = r->bike.speed;
  float dx = r->x - riderLine(r, r->rival, r->s);
  float inLine = (1 - ease(fabsf(dx), .32f, 1.24f));
  float wake = inLine * ease(lead, .68f, 2.5f) * (1 - ease(lead, 7, 14));
  r->draft += .113f * ((brake || r->bike.airTicks ? 0 : wake) - r->draft);
  drive += r->draft * wakeSaving(r) * v * v;
  // Follow a wheel until there is space to pass. Both riders can
  // change line without costing the descent or ending a streak.
  if (lead > 0 && !r->bike.airTicks) {
    float closing = v - r->guide.speed;
    float need = 2.92f + .53f * fmaxf(0, closing);
    // A deliberate move out of the rut opens a passing lane.
    // Emergency avoidance alone leaves us following the wheel.
    if (lead < 5.3f && fabsf(r->x) > .47f)
      d->passing = 1;
    if (lead > 5.7f)
      d->passing = 0;
    // On High Wire red comes past on a separate line. Do not brake
    // the player when the bars are already safely side by side.
    float press = 1 - ease(fabsf(d->passing || r->river.wire || r->river.open ? dx : r->x), .28f, .68f);
    float avoid = fmaxf(0, need - lead);
    drive -= press * fminf(13, 11 * avoid);
    if (lead < 3.6f && press > .5f)
      d->blocked = 26;
  }
  return drive;
}
// Give the passing bike room until both rear wheels are clear. Keep
// the gap cue responsive at low speed or on a steep cross slope.
static void chaseLine(Ride *r) {
  Duel *d = &r->duel;
  if (d->refused)
    --d->refused;
  if (!d->attempts)
    return;
  float lead = separation(r);
  // Look ahead by the closing speed. Pick a side before the front
  // wheels overlap and stay there until the bars have cleared.
  // At takeoff tyre speed no longer measures closing velocity.
  float towards = 60 * (d->distance - fabsf(lead));
  d->distance = fabsf(lead);
  float range = fabsf(lead) - fminf(7, .51f * fmaxf(0, towards));
  float position = r->x + .16f * r->slide;
  if (r->river.open) {
    if (range > 3.4f || !d->side)
      d->side = copysignf(1, d->line - position);
  } else {
    if (range > 5.46f)
      d->side = 0;
    if (range < 5.25f && (!d->side || (range > 3.4f && position * d->side > .5f))) {
      if (fabsf(position) > .41f || range < 2.83f)
        d->side = fabsf(position) < .1f ? copysignf(1, d->line - position) : copysignf(1, -position);
    }
  }
  float u = guideTrack(r, r->rival);
  float room = fminf(1.14f, edge(r->route, r->rival) - .078f);
  float clear = d->side ? 1 - ease(range, 3.38f, 5.61f) : 0;
  float aim = u + clear * (room * d->side - u);
  // Accelerate across the tread like the player. A direct blend of
  // lane positions gives a sharp lateral kick in a narrow switchback.
  if (r->river.open) {
    // Red yields just the width needed for a pass. A wide turn must
    // not pull the other rider back into the usual central channel.
    float safe = position + 1.27f * d->side;
    float avoid = fmaxf(0, d->side * (safe - u));
    aim = u + clear * d->side * avoid;
    float high = raceRim(r->rival, 1), low = raceRim(r->rival, -1);
    if (wholeRidge(r)) {
      // Begin moving back inside before the trail undercuts the
      // outside line. The rear tyre must clear each gravel lip too.
      for (int i = 1; i <= 4; ++i) {
        float station = r->rival + i * (.55f + .118f * r->rivalSpeed);
        high = fminf(high, raceRim(station, 1));
        low = fminf(low, raceRim(station, -1));
      }
    }
    aim = fminf(high - .72f, fmaxf(.72f - low, aim));
  }
  float desired = fminf(3.45f, fmaxf(-3.45f, 9.6f * (aim - d->line)));
  float change = fminf(.32f, fmaxf(-.32f, .33f * (desired - d->rate)));
  d->rate += change;
  // Lean into the acceleration, then straighten as the line settles.
  float roll = -.31f * tanhf(change * 6.12f);
  d->bank += .125f * (roll - d->bank);
  if (r->river.open) {
    float rise = raceRise(r->rival, d->line + d->rate / 60.f) - raceRise(r->rival, d->line);
    if (r->guide.airTicks)
      r->guide.height = fmaxf(.001f, r->guide.height - rise);
    else
      r->guide.speed = sqrtf(fmaxf(0, r->guide.speed * r->guide.speed - 19.62f * rise));
  }
  d->line += d->rate / 60.f;
  // Ease off steering into the next bike. At full overlap leave the
  // other bar a hand's width of clearance.
  if (fabsf(lead) < 2.85f && d->side && r->phase == RACING) {
    float weight = 1 - ease(fabsf(lead), 1.75f, 2.85f);
    float limit = d->side * d->line - (r->river.open ? .88f : .727f);
    float overlap = d->side * r->x - limit;
    if (overlap > 0) {
      r->x -= fminf(.057f, weight * overlap) * d->side;
      r->slide -= weight * fmaxf(0, d->side * r->slide) * d->side;
      r->bankHeight = r->river.open ? raceRise(r->s, r->x) : bankRise(r->s, bankSide(r->route) * r->x);
    }
  }
  if (d->blocked)
    --d->blocked;
  if (d->notice)
    --d->notice;
  if (!d->time)
    return;
  d->gap = lead;
  if (lead < -.65f)
    d->ahead++;
  else
    d->ahead = 0;
  ++d->elapsed;
  --d->time;
  bool over = fmaxf(r->s, r->rival) >= length(r->route);
  if (r->phase == FALL || !d->time || over || d->ahead >= HOLD_LEAD || lead > 39) {
    d->won = r->phase != FALL && (d->ahead >= HOLD_LEAD || (over && lead < 0));
    d->time = d->blocked = 0;
    d->notice = CHASE_NOTICE;
    d->wins += d->won;
    r->draft = 0;
  }
}
