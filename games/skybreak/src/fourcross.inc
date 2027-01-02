// Four Cross shares the two broad meadow descents with the duels.
// Riders are timed separately. Even after a loss the player can race
// for the remaining places all the way to the flags.
float gapAlong(float a, float b) {
  return copysignf(hypotf(courseRun(CROWNLINE, b) - courseRun(CROWNLINE, a),
                          elevation(CROWNLINE, b) - elevation(CROWNLINE, a)), b - a);
}
static float draftAir(float gap, float dx) {
  return ease(gap, 1.12f, 2.5f) * (1 - ease(gap, 7, 14)) * (1 - ease(fabsf(dx), .32f, 1.26f));
}
// Give the race camera and spray one nearby target.
static void followWheel(Ride *r) {
  FourCross *f = &r->four;
  Challenger *c = &f->rider[f->nearest];
  r->guide = c->bike;
  r->rival = c->s;
  r->rivalSpeed = c->speed;
  r->rivalCrank = c->crank;
  r->duel.line = c->line;
  r->duel.rate = c->rate;
  r->duel.bank = c->bank;
  r->river.redPump = c->pump;
}
void startFourCross(Ride *r, bool upper) {
  startMeadow(r, upper);
  FourCross *f = &r->four;
  *f = (FourCross){.active = 1, .nearest = 2, .leader = 0, .place = FIELD, .wheel = -1};
  // Rolling start in a stagger. There is room to jump straight onto
  // Red's wheel or carry speed round the high side of the first turn.
  const float stagger[] = {6.87f, 4.6f, 3.11f};
  const float line[] = {.19f, -1.68f, 1.91f};
  for (int i = 0; i < OPPONENTS; ++i) {
    Challenger *c = &f->rider[i];
    c->line = line[i];
    c->prior = c->s = r->s + stagger[i] / trailSlope(CROWNLINE, r->s).metres;
    c->bike.speed = r->bike.speed;
    c->speed = c->bike.speed / lineSlope(CROWNLINE, c->s, c->line).metres;
    c->crank = i * 3.64f;
  }
  r->place = FIELD;
  f->gap = gapAlong(r->s, f->rider[0].s);
  r->river.margin = -f->gap;
  followWheel(r);
}
#include "joker.inc"
static float slipstream(Ride *r, float drive, bool brake) {
  FourCross *f = &r->four;
  float best = 0, slow = 0;
  int wheel = -1;
  for (int i = 0; i < OPPONENTS; ++i) {
    Challenger *c = &f->rider[i];
    float lead = gapAlong(r->s, c->s);
    float dx = fabsf(c->line - r->x);
    float saving = draftAir(lead, dx);
    if (saving > best) {
      best = saving;
      wheel = i;
    }
    // Brake only for an occupied line. Do not add several braking
    // forces together when riding behind a train of other bikes.
    if (lead > 0 && !r->bike.airTicks) {
      float need = 2.58f + .43f * fmaxf(0, r->bike.speed - c->bike.speed);
      slow = fmaxf(slow, (1 - ease(dx, .32f, .81f)) * fminf(13, 9 * (need - lead)));
    }
  }
  f->wheel = wheel;
  r->draft += .113f * ((brake || r->bike.airTicks ? 0 : best) - r->draft);
  r->duel.blocked = slow > 2 ? 15 : (r->duel.blocked ? r->duel.blocked - 1 : 0);
  return drive + r->draft * wakeSaving(r) * r->bike.speed * r->bike.speed - slow;
}


// Choose targets from one snapshot so a rider's colour cannot
// determine who reacts first. Bias the three lines towards different
// parts of a corner. The fastest line depends on the following bend.
static void planCross(Ride *r, int id, float *aim, float *force) {
  FourCross *f = &r->four;
  Challenger *c = &f->rider[id];
  float s = c->s, v = c->bike.speed;
  const float anticipation[] = {1.8f, 4.2f, 2.9f};
  const float width[] = {.68f, .43f, .57f};
  float curve = ridgeApex(s + anticipation[id]);
  float wanted = width[id] * curve + .31f * sinf(.18f * s + id * 2.34f);
  float commit = 0;
  if (f->joker.active)
    wanted = jokerAim(r, id, wanted, &commit);
  float target = wanted, pace = 0, wake = 0;
  float low = .83f - raceRim(s, -1), high = raceRim(s, 1) - .83f;
  for (int j = 0; j < FIELD; j++) {
    if (j == id)
      continue;
    bool player = j == OPPONENTS;
    Challenger *other = player ? 0 : &f->rider[j];
    float x = player ? r->x : other->line;
    float dx = x - c->line;
    float gap = gapAlong(s, player ? r->s : other->s);
    float change = v - (player ? r->bike.speed : other->bike.speed);
    float room = fabsf(gap) - fminf(6, .53f * fmaxf(0, copysignf(1, gap) * change));
    float open = ease(room, 2.9f, 6.16f);
    float side = dx == 0 ? (id < j ? -1 : 1) : -copysignf(1, dx);
    float predict = x + .16f * (player ? r->slide : other->rate);
    float avoid = predict + side * 1.29f;
    if (side > 0)
      low = fmaxf(low, avoid + open * (low - avoid));
    else
      high = fminf(high, avoid + open * (high - avoid));
    float draft = draftAir(gap, dx);
    if (draft > wake) {
      wake = draft;
      // Stay on a wheel until the closing speed demands a pass.
      target = wanted + .71f * draft * open * (1 - commit) * (x - wanted);
    }
    if (commit > .51f && gap > 0 && gap < 4.22f) {
      // Surrender a little speed if the pass would squeeze us out of
      // the marked line. Set up to follow the leader through instead.
      float blocked = 1 - ease(fabsf(wanted - predict), .64f, 1.57f);
      float queue = c->speed > 0 ? fmaxf(0, change + 3.8f - gap) : 0;
      pace = fmaxf(pace, fminf(6.7f, queue * 4.3f) * blocked * commit);
    }
    if (gap > 0)
      pace = fmaxf(pace, (1 - ease(fabsf(dx), .26f, .93f)) *
                              fminf(12, 9 * (2.57f + .46f * change - gap)));
  }
  float lane = low <= high ? fmaxf(low, fminf(high, target)) : (low + high) * .5f;
  *aim = fminf(raceRim(s, 1) - .65f, fmaxf(.65f - raceRim(s, -1), lane));
  float tuck = ridgeTuck(r, s);
  // Teal stands up to pick the next line. Amber rides low through
  // the bend and sets up for a later exit. Red attacks the apex.
  if (id == 1)
    tuck *= .955f - .13f * ease(fabsf(curve), .9f, 2.8f);
  if (id == 2)
    tuck *= .975f - .14f * ease(fabsf(c->rate), 1.4f, 3.2f);
  c->tuck = tuck;
  Ride bike = {.s = s, .x = c->line, .slide = c->rate, .bike = c->bike, .tuck = tuck};
  if (c->time) {
    // Roll out past the flags. Another rider may still be climbing
    // the approach. Keep a line while braking and let the pedals rest.
    c->tuck = fmaxf(0, 1 - gapAlong(raceLine(r), s) * .083f);
    *aim = c->line;
    *force = 0;
  } else
    *force = ridgeDrive(&bike, lineSlope(CROWNLINE, s, c->line), true, false) +
             wake * wakeSaving(r) * v * v - pace;
}
static void moveCross(Ride *r, int i, float aim, float thrust) {
  Challenger *c = &r->four.rider[i];
  Wheels *w = &c->bike;
  c->prior = c->s;
  bool upper = inBowl(r, c->s);
  Gradient slope = lineSlope(CROWNLINE, c->s, c->line);
  float hop = 0;
  if (upper && w->speed > 7.2f && c->s >= 42.5f && c->s - c->speed / 60 < 42.5f)
    hop = (6.6f - .56f * i) * slope.forward * (1 - .65f * ease(w->speed, 14.5f, 18.5f));
  bool press = w->airTicks > 23 && w->span - w->airTicks <= 8 && fabsf(c->rate) < (i == 2 ? 2.53f : 1.34f);
  float impact = 0;
  if (c->time && !w->airTicks)
    followGround(w, &c->s, slope, -7.7f - .013f * w->speed * w->speed - 9.81f * slope.down);
  else
    impact = rollTrail(w, CROWNLINE, &c->s, slope, thrust, hop, upper, c->rate);
  if (c->pump)
    c->pump--;
  if (impact > 0 && press) {
    w->speed += pumpLanding(impact);
    c->pump = 18;
  }
  c->speed = (c->s - c->prior) * 60;
  if (c->time || w->speed > 12.4f || w->airTicks) {
    float level = 3.14159265f * floorf(c->crank / 3.14159265f + .5f);
    c->crank += .107f * (level - c->crank);
  } else
    c->crank += fminf(.153f, .013f * w->speed) * (1 - ease(slope.down, .024f, .43f));
  float desired = fminf(3.62f, fmaxf(-3.62f, 8.5f * (aim - c->line)));
  float accel = w->airTicks ? .037f : .285f;
  float change = fminf(accel, fmaxf(-accel, .39f * (desired - c->rate)));
  c->rate += change;
  c->bank += .12f * (-.34f * tanhf(change * 5.2f) - c->bank);
  c->line += c->rate / 60;
}

// Bars need the most room when the front wheels line up. Order all
// four bikes across the trail and reserve the minimum room outwards
// from both edges. A rider can keep a line until someone is boxed in.
static void clearBars(Ride *r, const float before[OPPONENTS]) {
  FourCross *f = &r->four;
  float limit[FIELD][FIELD] = {{0}}, x[FIELD], top[FIELD], bottom[FIELD];
  x[OPPONENTS] = r->x;
  int order[FIELD] = {0, 1, 2, 3};
  top[OPPONENTS] = fmaxf(r->x, raceRim(r->s, 1));
  bottom[OPPONENTS] = fminf(r->x, -raceRim(r->s, -1));
  for (int i = 0; i < OPPONENTS; i++) {
    Challenger *c = &f->rider[i];
    x[i] = c->line;
    top[i] = raceRim(c->s, 1) - .49f;
    bottom[i] = .49f - raceRim(c->s, -1);
    for (int j = i + 1; j < FIELD; j++) {
      float gap = fabsf(gapAlong(c->s, j == OPPONENTS ? r->s : f->rider[j].s));
      limit[i][j] = limit[j][i] = 1.07f * (1 - ease(gap, 1.76f, 3.66f));
    }
  }
  for (int i = 1; i < FIELD; ++i)
    for (int j = i; j > 0 && x[order[j - 1]] > x[order[j]]; --j) {
      int swap = order[j];
      order[j] = order[j - 1];
      order[j - 1] = swap;
    }
  int center = 0;
  for (int a = 0; a < FIELD; ++a) {
    int i = order[a];
    if (i == OPPONENTS)
      center = a;
    for (int b = 0; b < a; ++b) {
      int j = order[b];
      if (limit[i][j] > 0)
        bottom[i] = fmaxf(bottom[i], bottom[j] + limit[i][j]);
    }
  }
  for (int a = FIELD - 1; a >= 0; --a) {
    int i = order[a];
    for (int b = a + 1; b < FIELD; ++b) {
      int j = order[b];
      if (limit[i][j] > 0)
        top[i] = fminf(top[i], top[j] - limit[i][j]);
    }
  }
  for (int a = center; a >= 0; --a) {
    int i = order[a];
    x[i] = fminf(top[i], fmaxf(bottom[i], x[i]));
    for (int b = 0; b < a; ++b) {
      int j = order[b];
      if (limit[i][j] > 0)
        top[j] = fminf(top[j], x[i] - limit[i][j]);
    }
    for (int b = center + 1; b < FIELD; ++b) {
      int j = order[b];
      if (limit[i][j] > 0)
        bottom[j] = fmaxf(bottom[j], x[i] + limit[i][j]);
    }
  }
  for (int a = center + 1; a < FIELD; ++a) {
    int i = order[a];
    x[i] = fminf(top[i], fmaxf(bottom[i], x[i]));
    for (int b = a + 1; b < FIELD; ++b) {
      int j = order[b];
      if (limit[i][j] > 0)
        bottom[j] = fmaxf(bottom[j], x[i] + limit[i][j]);
    }
  }
  if (r->x != x[OPPONENTS] && r->phase == RACING) {
    if ((r->x - x[OPPONENTS]) * r->slide > 0)
      r->slide = 0;
    r->x = x[OPPONENTS];
    r->bankHeight = raceRise(r->s, r->x);
  }
  for (int i = 0; i < OPPONENTS; ++i) {
    Challenger *c = &f->rider[i];
    float rise = raceRise(c->s, x[i]) - raceRise(c->s, before[i]);
    if (c->bike.airTicks)
      c->bike.height = fmaxf(.001f, c->bike.height - rise);
    else if (!c->time)
      c->bike.speed = sqrtf(fmaxf(0, c->bike.speed * c->bike.speed - 19.62f * rise));
    if ((x[i] - c->line) * c->rate < 0)
      c->rate *= .7f;
    c->line = x[i];
  }
}
static int crossTime(int tick, float prior, float current, float line) {
  return (int)roundf((tick - 1 + (line - prior) / (current - prior)) * (1000.f / 60));
}
static void runFourCross(Ride *r, float previous, float entryX) {
  FourCross *f = &r->four;
  float before[OPPONENTS], aim[OPPONENTS], thrust[OPPONENTS];
  for (int i = 0; i < OPPONENTS; ++i) {
    before[i] = f->rider[i].line;
    planCross(r, i, &aim[i], &thrust[i]);
  }
  for (int i = 0; i < OPPONENTS; ++i)
    moveCross(r, i, aim[i], thrust[i]);
  clearBars(r, before);
  if (f->joker.active) {
    if (f->joker.notice)
      --f->joker.notice;
    for (int i = 0; i < OPPONENTS; ++i) {
      Challenger *c = &f->rider[i];
      passJoker(r, i, c->prior, c->s, before[i], c->line);
    }
    passJoker(r, OPPONENTS, previous, r->s, entryX, r->x);
  }
  float line = raceLine(r);
  bool disqualified = missedJoker(r, OPPONENTS);
  bool finish = r->s >= line && r->phase == RACING;
  if (finish)
    r->river.time = crossTime(r->tick, previous, r->s, line);
  float closest = 1e6f;
  int rank = 1, first = 0;
  // Resolve the photograph at the player's wheel crossing. If more
  // than one bike crosses this tick, order the sub-frame times.
  float fraction = finish ? (line - previous) / (r->s - previous) : 1;
  for (int i = 0; i < OPPONENTS; ++i) {
    Challenger *c = &f->rider[i], *leader = &f->rider[first];
    if (!c->time && c->s >= line)
      c->time = crossTime(r->tick, c->prior, c->s, line);
    if (finish) {
      c->s = c->prior + (c->s - c->prior) * fraction;
      if (c->s < line)
        c->time = 0;
    }
    bool ahead = c->time ? (!leader->time || c->time < leader->time) : (!leader->time && c->s > leader->s);
    bool missed = missedJoker(r, i);
    if (missed != missedJoker(r, first) ? !missed : ahead)
      first = i;
    float distance = fabsf(gapAlong(r->s, c->s));
    if (distance < closest) {
      closest = distance;
      f->nearest = i;
    }
    if (missed != disqualified ? !missed : c->s > (finish ? line : r->s))
      ++rank;
  }
  if (finish) {
    r->s = line;
    r->phase = rank == 1 && !disqualified ? FIRST : SECOND;
    f->nearest = first;
  }
  f->leader = first;
  f->gap = gapAlong(r->s, f->rider[first].s);
  r->river.margin = -f->gap;
  r->duel.gap = f->gap;
  r->place = rank;
  if (f->timer)
    --f->timer;
  if (rank != f->place) {
    f->change = f->place - rank;
    f->timer = 66;
    if (f->change > 0)
      f->gains += f->change;
    f->place = rank;
  }
  followWheel(r);
}
