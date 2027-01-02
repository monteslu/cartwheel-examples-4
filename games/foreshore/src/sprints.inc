// Warm-up station, finish, stagger and initial speed adjustment. Open
// has steering assistance. Pro has no assistance and a faster blue rider.
// At the cut above the port Blue starts behind with speed in hand.
const Sector sectors[SPRINTS] = {
    {116, 337, {7.5f, 14.1f}, {0, .49f}},      {234, 435, {11.f, 16.4f}, {.28f, .79f}},
    {404, 647, {9.5f, 9.7f}, {.23f, .19f}},    {521, 741, {6.6f, 12.66f}, {.53f, .71f}},
    {738, 930, {-6.7f, 14.f}, {-1.06f, .84f}}, {892, FINISH, {12.72f, 17.1f}, {.46f, .87f}},
};
// Each sector appears once in each slot over six cards, so even a
// player who sweeps every match eventually sees every finish.
static const int cards[SPRINTS][HEATS] = {{0, 3, 5}, {2, 4, 1}, {5, 1, 3}, {4, 0, 2}, {1, 5, 0}, {3, 2, 4}};
static void setupSector(Match *m, Race *r, int index, float stagger) {
  m->heat++;
  m->sector = index;
  const Sector *sector = sectors + index;
  m->roll = ROLL_IN;
  m->launch = 0;
  m->start = m->margin = 0;
  raceClass(r, r->mode);
  while (r->s < sector->warm && r->phase == RIDING)
    exhibition(r);
  // Set the grid before the lead-in starts. During the visible approach
  // both boards then read every bend and car through ordinary ride().
  r->blue.rolling += r->s + (sector->gap[r->mode] + stagger) - r->rival;
  r->rival = r->s + (sector->gap[r->mode] + stagger);
  r->rivalSpeed += sector->pace[r->mode];
  r->blue.passing = 0;
  r->passed = r->rival < r->s;
  r->tow = 0;
  r->drafting = 0;
}
void nextHeat(Match *m, Race *r) {
  if (matchOver(m) || m->heat >= HEATS || (m->heat && r->phase == RIDING))
    return;
  setupSector(m, r, cards[m->card][m->heat], 0);
}
void pursuitStart(Match *m, Race *r, const Cup *cup) {
  *m = (Match){0};
  r->mode = OPEN;
  // Every point brings the starting mark sixty centimetres closer.
  // The rolling start and sprint then use the normal physics.
  setupSector(m, r, SPRINTS - 1, .8f - .6f * cupPoints(cup));
}
void newMatch(Match *m, Race *r, int mode, int card) {
  *m = (Match){.card = card >= 0 ? card % SPRINTS : 0};
  r->mode = mode == PRO ? PRO : OPEN;
  nextHeat(m, r);
}
void raceHeat(Match *m, Race *r, float steer, uint8_t keys) {
  if (!m->heat || r->phase != RIDING)
    return;
  if (m->roll) {
    exhibition(r);
    if (--m->roll == 0) {
      m->launch = r->ticks;
      m->start = r->s;
      r->points = r->lines = r->combo = r->streak = r->exits = r->passes = 0;
      r->passed = r->rival < r->s;
      r->credited = false;
      r->drafting = 0;
      r->event = r->notice = 0;
    }
    return;
  }
  float first = r->s, second = r->rival, line = sectors[m->sector].line;
  rideKeys(r, steer, keys);
  if (r->phase != TRAFFIC && r->phase != SHOULDER) {
    if (r->s < line && r->rival < line)
      return;
    // If both reach the line on the same tick, decide at the first
    // crossing. A faster second rider can lead at the end of the tick.
    float a = r->s - first, b = r->rival - second;
    float fraction = fminf((line - first) / a, (line - second) / b);
    m->margin = (first - second) + (a - b) * fraction;
    r->phase = m->margin >= 0 ? WON : BEATEN;
  }
  if (r->phase == WON)
    m->wins++;
  else
    m->losses++;
  m->results[m->heat - 1] = r->phase;
}
