// Take one of the detours once. The centre of the bike at the timing
// loop counts, even on a jump. In the drawing the poles sit just
// outside this interval. Both pairs have to be on the same trail.
static const JokerLine hollowLines[] = {
    {24, -2.04f, 33, -.46f, .96f},
    {91, 1.03f, 108, 1.43f, 1.28f},
    {153, .07f, 161, -1.32f, 1.08f},
};
static const JokerLine ridgeLines[] = {
    {938, -.04f, 950, 1.01f, .89f},
    {984, -1.52f, 996, -1.62f, 1.18f},
    {1089, .97f, 1101, 1.13f, 1.03f},
    {1147, -.29f, 1158, -1.64f, .94f},
};
int jokerCount(const Ride *r) {
  return r->river.open == UPPER_RIDGE ? sizeof hollowLines / sizeof *hollowLines
                                     : sizeof ridgeLines / sizeof *ridgeLines;
}
const JokerLine *jokerLine(const Ride *r, int index) {
  if (index < 0 || index >= jokerCount(r))
    return 0;
  return (r->river.open == UPPER_RIDGE ? hollowLines : ridgeLines) + index;
}
void startJoker(Ride *r, bool upper) {
  startFourCross(r, upper);
  // Red and Teal follow each other through the hollow on the upper
  // meadow. Amber aims for the high line. On the lower meadow those
  // two approaches swap as the first branch bends the other way.
  r->four.joker = (Joker){.active = 1, .choice = {!upper, !upper, upper, 0}};
}
bool missedJoker(const Ride *r, int rider) {
  const Joker *j = &r->four.joker;
  return j->active && !j->clear[rider] && j->choice[rider] >= jokerCount(r);
}
static bool betweenPoles(float start, float end, float x, float to, float gate, float centre, float radius) {
  float offset = x + (to - x) * (gate - start) / (end - start);
  return fabsf(offset - centre) <= radius;
}
void passJoker(Ride *r, int id, float start, float end, float x, float to) {
  Joker *j = &r->four.joker;
  if (!j->active || j->clear[id] || end <= start)
    return;
  // A forced pass through a different line also counts. A missed
  // entry releases the rider to prepare for the next fork at once.
  for (int i = 0; i < jokerCount(r); ++i) {
    const JokerLine *p = jokerLine(r, i);
    if (start < p->entry && end >= p->entry) {
      if (betweenPoles(start, end, x, to, p->entry, p->first, p->halfWidth)) {
        j->entry[id] = i + 1;
        j->choice[id] = i;
        if (id == OPPONENTS) {
          j->notice = 32;
          j->missed = 0;
        }
      } else if (i == j->choice[id]) {
        j->choice[id]++;
        if (id == OPPONENTS) {
          j->notice = 46;
          j->missed = i + 1;
        }
      }
    }
    if (j->entry[id] == i + 1 && start < p->exit && end >= p->exit) {
      bool stamp = betweenPoles(start, end, x, to, p->exit, p->last, p->halfWidth);
      j->entry[id] = 0;
      if (stamp)
        j->clear[id] = i + 1;
      else
        j->choice[id]++;
      if (id == OPPONENTS) {
        j->notice = stamp ? 103 : 61;
        j->missed = stamp ? 0 : i + 1;
      }
      return;
    }
  }
}
// Look ahead to the entry, then steer along the line to the exit.
// The pack still has priority. If a rival cuts off the approach the
// same timing logic sends us to the next branch without a teleport.
static float jokerAim(const Ride *r, int id, float wanted, float *commit) {
  const Joker *j = &r->four.joker;
  const Challenger *c = &r->four.rider[id];
  const JokerLine *p = jokerLine(r, j->choice[id]);
  if (!p || j->clear[id])
    return wanted;
  float look = .29f * c->speed;
  float u = ease(c->s + look, p->entry, p->exit);
  float metres = gapAlong(c->s, p->entry);
  float horizon = 16.4f + c->bike.speed * (1.43f + .24f * fabsf(c->line - p->first));
  *commit = 1 - ease(metres, .53f * horizon, horizon);
  float line = p->first + u * (p->last - p->first);
  return wanted + *commit * (line - wanted);
}
