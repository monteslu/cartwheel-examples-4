// Carry position across the two open-slope courses. The card lives
// outside Ride, so scrubbing a replay cannot post a second finish.
// Save the widest winning margin on the lower leg, in centimetres.
enum { PURSUIT_FIRST = SUN_BOWL_FIRST - 2 };
_Static_assert(PURSUIT_FIRST > 1620 / 45, "Keep the Cathedral replay");
typedef struct {
  int leg, entry, direct;
  int carry, posted, best, upgrade;
} Pursuit;

static int pursuitRecord(const RecordBook *book, int direct) {
  return book->flips[CATHEDRAL][PURSUIT_FIRST + !!direct];
}
static void openPursuit(Pursuit *card, const RecordBook *book, int entry, int direct) {
  *card = (Pursuit){.leg = 1, .entry = entry, .direct = direct, .best = pursuitRecord(book, direct)};
}
static bool scorePursuit(Pursuit *card, RecordBook *book, const Ride *r) {
  if (!card->leg || card->posted || r->practice || !r->river.active || r->direct != card->direct ||
      (r->phase != FIRST && r->phase != SECOND) || r->river.time <= 0)
    return false;
  if (card->leg == 1) {
    if (duelID(r) != SUN_BOWL)
      return false;
    card->carry = (int)roundf(100 * fminf(PURSUIT_CM * .01f, fmaxf(-PURSUIT_CM * .01f, r->river.margin)));
  } else {
    if (duelID(r) != OPEN_RIDGE || !r->river.pursuit)
      return false;
    int cm = (int)fminf(UINT16_MAX, roundf(100 * r->river.margin));
    if (r->phase == FIRST && cm > card->best) {
      card->best = cm;
      card->upgrade = 1;
      book->flips[CATHEDRAL][PURSUIT_FIRST + !!card->direct] = (uint16_t)cm;
    }
  }
  card->posted = 1;
  return true;
}
static bool advancePursuit(Pursuit *card) {
  if (!card->posted)
    return false;
  card->posted = card->upgrade = 0;
  if (card->leg == 2) {
    card->leg = 1;
    card->carry = 0;
  } else
    card->leg = 2;
  return true;
}
