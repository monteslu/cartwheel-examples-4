// Only the earned finishes persist. Keep the live card out of the
// rewind buffer so replaying a finish cannot score another round.
enum { ECLIPSE_MS = 66500, SHELL_SHIFT = ROUTES * 4 };
_Static_assert(DUELS == 3 && SHELL_SHIFT + 4 == 32, "Three rounds, two shell ranks per save");

typedef struct {
  int round, first, direct;
  int time[DUELS]; // Positive for a player win, negative for Red.
  int wins, total, award, upgrade;
} Showdown;

static int shellRank(const RecordBook *book, int direct) {
  return (book->jerseys >> (SHELL_SHIFT + 2 * !!direct)) & 3;
}
static int showdownRace(const Showdown *card, int round) { return (card->first + round - 1) % DUELS; }
static void openShowdown(Showdown *card, int opener, int direct) {
  *card = (Showdown){.round = 1, .first = opener, .direct = direct};
}
static bool advanceShowdown(Showdown *card) {
  if (!card->round || !card->time[card->round - 1])
    return false;
  if (card->round == DUELS)
    openShowdown(card, card->first, card->direct);
  else
    ++card->round;
  return true;
}
static bool scoreShowdown(Showdown *card, RecordBook *book, const Ride *r) {
  if (!card->round || card->time[card->round - 1] || !r->river.active || r->practice ||
      r->direct != card->direct || duelID(r) != showdownRace(card, card->round) ||
      (r->phase != FIRST && r->phase != SECOND) || r->river.time < 1 || r->river.time > UINT16_MAX)
    return false;
  bool win = r->phase == FIRST;
  card->time[card->round - 1] = win ? r->river.time : -r->river.time;
  card->wins += win;
  if (win)
    card->total += r->river.time;
  if (card->round == DUELS && card->wins >= 2) {
    card->award = card->wins < DUELS ? 1 : card->total > ECLIPSE_MS ? 2 : 3;
    if (card->award > shellRank(book, card->direct)) {
      int shift = SHELL_SHIFT + 2 * card->direct;
      book->jerseys = (book->jerseys & ~(3u << shift)) | ((uint32_t)card->award << shift);
      card->upgrade = 1;
    }
  }
  return true;
}
