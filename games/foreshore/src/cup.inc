// The only restorable states are between rounds, after the player has
// accepted the result. An old, empty or malformed slot starts a new Cup.
bool cupResume(const CupBook *history) {
  const Ticket *t = &history->saved;
  if (t->round < 1 || t->round > CUP_FINAL || t->route >= CUP_TRACKS || t->retryUsed > 1)
    return false;
  if (t->credit[0] > 4 + (t->route & 1) || t->credit[1] > 4 + ((t->route >> 1) & 1))
    return false;
  // Gold pays five. Only Pack can award four for the opening round.
  if ((t->route & 1) && t->credit[0] == 4)
    return false;
  int duel = t->credit[1], bonus = (t->route >> 1) & 1;
  if (duel > 1 && duel != 2 + bonus && duel != 4 + bonus)
    return false;
  if (t->round == 1)
    return t->credit[1] == 0;
  return t->credit[0] + t->credit[1] >= CUP_QUALIFY;
}
void enterCup(Cup *cup, const CupBook *history, int origin) {
  *cup = (Cup){.state = CUP_SELECT, .origin = origin};
  if (cupResume(history))
    cup->entry = history->saved;
}
int cupMode(const Cup *cup) {
  if (cup->entry.round == 0)
    return (cup->entry.route & 1) ? SLALOM : PACK;
  if (cup->entry.round == 1)
    return (cup->entry.route & 2) ? SQUALL : OPEN;
  return OPEN;
}
int cupPoints(const Cup *cup) { return cup->entry.credit[0] + cup->entry.credit[1] + cup->earned; }
void switchTrack(Cup *cup) {
  if (cup->state != CUP_SELECT || cup->entry.round >= CUP_FINAL)
    return;
  cup->entry.route ^= 1 << cup->entry.round;
}
bool startStage(Cup *cup, CupBook *history) {
  if (cup->state != CUP_SELECT)
    return false;
  cup->state = CUP_RIDE;
  cup->earned = cup->leaving = cup->champion = cup->newBest = 0;
  history->saved = (Ticket){0};
  return true;
}
static int credit(const Race *r) {
  if (r->phase != WON && r->phase != BEATEN)
    return 0;
  if (r->mode == PACK)
    return 5 - r->pack.rank;
  if (r->mode == SLALOM) {
    int award = medal(r->trial.clock);
    return award == GOLD ? 5 : award + 1;
  }
  int storm = r->mode == SQUALL;
  return r->phase == WON ? 4 + storm : r->rival - r->s <= 10 ? 2 + storm : 1;
}
bool judgeStage(Cup *cup, CupBook *history, const Race *r, const Match *match) {
  if (cup->state != CUP_RIDE || r->phase <= RIDING || r->mode != cupMode(cup))
    return false;
  cup->state = CUP_RESULT;
  if (cup->entry.round < CUP_FINAL) {
    cup->earned = credit(r);
  } else if (r->phase == WON) {
    cup->champion = 1;
    int path = cup->entry.route;
    int ticks = r->ticks - match->launch;
    if (history->titles[path] < UINT16_MAX)
      history->titles[path]++;
    if (!history->fastest[path] || ticks < history->fastest[path]) {
      history->fastest[path] = ticks;
      cup->newBest = 1;
    }
  }
  return true;
}
bool canRetry(const Cup *cup) {
  if (cup->state != CUP_RESULT || cup->entry.retryUsed)
    return false;
  int round = cup->entry.round;
  if (round == CUP_FINAL)
    return !cup->champion;
  return cup->earned < 4 + ((cup->entry.route >> round) & 1);
}
bool cupRetry(Cup *cup) {
  if (!canRetry(cup))
    return false;
  cup->state = CUP_SELECT;
  cup->entry.retryUsed = 1;
  cup->earned = 0;
  return true;
}
bool canAdvance(const Cup *cup) {
  if (cup->state != CUP_RESULT || cup->entry.round >= CUP_FINAL)
    return false;
  return cup->entry.round == 0 || cupPoints(cup) >= CUP_QUALIFY;
}
bool cupAdvance(Cup *cup, CupBook *history) {
  if (!canAdvance(cup))
    return false;
  cup->entry.credit[cup->entry.round++] = cup->earned;
  cup->earned = 0;
  cup->state = CUP_SELECT;
  history->saved = cup->entry;
  return true;
}
