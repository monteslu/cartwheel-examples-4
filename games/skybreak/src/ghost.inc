// A race leaves one sample every five metres. Each gate and the finish
// fall exactly on a sample. Keep the original time, points and Flow
// records at the start of the save so earlier carts can be upgraded.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
enum { STEP_M = 5, LONGEST_LINE = 2700 / STEP_M, ALL_LINES = 12150 / STEP_M, TRICK_BYTES = 16 };
// A flip starts at a gate. They are numbered 1 to 60. Earlier
// carts left 0 and 61 zero, and 0.41 records manuals in 62 and 63.
// Keep slides in 0 and 61 so the save stays at 6144 bytes. Only
// gate slots move between the timing row and the ghost.
enum { FLIP_STAMPS = 61, MANUAL_SLOT = 62 };
_Static_assert(LONGEST_LINE *STEP_M / 45 < FLIP_STAMPS, "Reserve the Trail records");
typedef struct {
  int best[ROUTES * MODES];
  uint16_t time[ROUTES], lines[ALL_LINES];
  // Gates through 60 occupy the low two bits of byte 15 and
  // the previous bytes. Its upper six bits hold the two sweeps.
  uint8_t tricks[ROUTES][TRICK_BYTES];
  unsigned cup[ROUTES];
  uint16_t sprints[ROUTES][SPRINTS];
  // One start offset from the gate and one duration per jump.
  uint16_t flips[ROUTES][64];
  // High byte counts matches, low byte breaks ties with pumps.
  uint16_t copy[ROUTES];
  int trail[ROUTES];
  uint16_t trailStreak[ROUTES];
  // Upper 12 bits for the best streak, lower 20 for the time in ticks.
  // Leave the two assisted tables in place for older saves.
  uint32_t direct[ROUTES];
  // Two bits per mountain for the assisted jersey, then two for
  // Direct. Showdown helmet ranks use the final two pairs.
  uint32_t jerseys;
} RecordBook;
_Static_assert(offsetof(RecordBook, jerseys) == 6140, "Save prefix must match v0.36");
_Static_assert(4 * ROUTES <= 32, "One pair of jersey ranks per route");
_Static_assert(offsetof(RecordBook, direct) == 6112, "Save prefix must match v0.35");
_Static_assert(offsetof(RecordBook, trailStreak) == 6096, "Save prefix must match v0.33");
_Static_assert(offsetof(RecordBook, trail) == 6068, "Save prefix must match v0.31");
_Static_assert(offsetof(RecordBook, copy) == 6052, "Keep v0.27 flip timings");
_Static_assert(offsetof(RecordBook, flips) == 5156, "Keep v0.25 sprint times");
_Static_assert(offsetof(RecordBook, sprints) == 5100, "Preserve earlier races and Cup rounds");
_Static_assert(offsetof(RecordBook, cup) == 5072, "Save prefix must match v0.23");

// Cloudspire has 24 gates, Tidefall has 30. Older versions zeroed
// the tail of each ghost row. A new lap only replaces real gates.
// Words 33..60 now hold height and medal separately for both steering
// settings. Slots 0 and 61..63 still belong to slides and manuals.
enum { BIG_AIR_FIRST = FLIP_STAMPS - TAKEOFFS, HEIGHT_MASK = 0x3fff };
_Static_assert(BIG_AIR_FIRST == 33, "Big Air storage must not move");
static int jumpRecord(const RecordBook *book, bool direct, int spot) {
  int old = book->flips[direct ? TIDEFALL : CLOUDSPIRE][BIG_AIR_FIRST + spot];
  // Keep the gold and height readable in 0.48 carts. Crownline ends
  // at gate 32, leaving a word per takeoff for the two diamond flags.
  unsigned bits = book->flips[CROWNLINE][BIG_AIR_FIRST + spot];
  return (old >> 14) == 3 && (bits & (1u << direct)) ? (old & HEIGHT_MASK) | (4 << 14) : old;
}
// The Cloudspire ghost ends at gate 24. Pack two two-bit counts per
// jump into words 25..31. Keep both controls, all the heights and the
// original Diamond bits independently readable by the earlier carts.
enum { TUCK_WORD = 25, VOLT_GOAL = 3 };
_Static_assert(TUCK_WORD + (TAKEOFFS + 3) / 4 <= BIG_AIR_FIRST, "Keep the height records");
static int turnShift(bool direct, int spot) { return (spot % 4) * 4 + 2 * direct; }
static int extraRecord(const RecordBook *book, bool direct, int spot) {
  if ((jumpRecord(book, direct, spot) >> 14) != 4)
    return 0;
  unsigned row = book->flips[CLOUDSPIRE][TUCK_WORD + spot / 4];
  int extra = (row >> turnShift(direct, spot)) & 3;
  return extra <= 2 ? extra : 0;
}
static int multiCount(const RecordBook *book, bool direct) {
  int count = 0;
  for (int i = 0; i < TAKEOFFS; i++)
    count += extraRecord(book, direct, i) > 0;
  return count;
}
static bool storeJump(RecordBook *book, const Ride *r) {
  const BigAir *j = &r->jump;
  if (!j->id || j->id > TAKEOFFS || j->rank < 1 || j->rank > 4 ||
      (j->rank == 4 && (!j->pump || j->trick < 1 || j->trick > 6)) || j->rolled < ROLLOUT ||
      r->phase != RACING || !r->trail || r->route != takeoffs[j->id - 1].route)
    return false;
  int slot = j->id - 1;
  int previous = jumpRecord(book, r->direct, slot);
  int height = previous & HEIGHT_MASK, rank = previous >> 14;
  if (j->peak > height)
    height = j->peak < HEIGHT_MASK ? j->peak : HEIGHT_MASK;
  if (j->rank > rank)
    rank = j->rank;
  int combined = height | (rank << 14);
  int extra = j->rank == 4 ? (j->trick - 1) / 2 : 0;
  if (extra > extraRecord(book, r->direct, slot)) {
    uint16_t *row = &book->flips[CLOUDSPIRE][TUCK_WORD + slot / 4];
    int shift = turnShift(r->direct, slot);
    *row = (*row & ~(3u << shift)) | (extra << shift);
  } else if (combined == previous)
    return false;
  if (rank == 4)
    book->flips[CROWNLINE][BIG_AIR_FIRST + slot] |= 1u << !!r->direct;
  book->flips[r->direct ? TIDEFALL : CLOUDSPIRE][BIG_AIR_FIRST + slot] =
      (uint16_t)(height | ((rank == 4 ? 3 : rank) << 14));
  return true;
}

typedef struct {
  int count, last;
  uint16_t sample[LONGEST_LINE];
  uint8_t tricks[TRICK_BYTES];
  uint16_t flips[64];
} Recording;

typedef struct {
  float x, y;
  int tick;
} Crossing;

typedef struct {
  Crossing marks[LONGEST_LINE + 1];
  uint8_t tricks[TRICK_BYTES];
  uint16_t flips[64];
  int count, finish;
} GhostLap;

typedef struct {
  float s, x, height, slide, spin, flip;
} GhostPose;

static int firstSample(int course) {
  int offset = 0;
  for (int i = 0; i < course; i++)
    offset += length(i) / STEP_M;
  return offset;
}

// Place the finest spacing around the racing line, with a longer
// range on the cliff side to include Crownline's six outside gates.
static int quantizeLine(float x) {
  float q = fabsf(x) <= 2 ? x * 8 : copysignf(fabsf(x) * 4 + 8, x);
  return (int)fminf(63, fmaxf(0, floorf(q + 34.5f)));
}
static float decodeLine(int bits) {
  int q = bits - 34;
  return abs(q) <= 16 ? q * .125f : copysignf((abs(q) - 8) * .25f, q);
}

static void recordCrossing(Recording *r, const Ride *bike) {
  if (bike->trail || bike->sprint || bike->cup || bike->practice || bike->freeride || bike->flow ||
      r->count < 0)
    return;
  int gateNo = (int)((bike->s + 22.5f) / 45);
  if (bike->flip && gateNo > 0 && gateNo < FLIP_STAMPS && gateNo == bike->marker - 1) {
    // Wait for the split. Takeoff can precede it by several frames.
    int offset = bike->flipStart - bike->splitTick + 128;
    if (offset >= 0 && offset < 256)
      r->flips[gateNo] = (uint16_t)((bike->flip << 8) | offset);
  }
  if (gateNo < FLIP_STAMPS && (bike->spin || fabsf(bike->kick) > .56f)) {
    unsigned trick = bike->spin ? (bike->spin < 0 ? 1 : 2) : 3;
    int shift = 2 * (gateNo % 4);
    r->tricks[gateNo / 4] = (r->tricks[gateNo / 4] & ~(3u << shift)) | (trick << shift);
  }
  if (bike->s < STEP_M * (r->count + 1))
    return;
  int dt = bike->tick - r->last;
  if (r->count >= LONGEST_LINE || dt <= 0 || dt > 127) {
    r->count = -1;
    return;
  }
  int side = quantizeLine(bike->x * bankSide(bike->route));
  int air = (int)fminf(7, floorf(bike->height * 8 + .5f));
  r->sample[r->count++] = dt | (side << 7) | (air << 13);
  r->last = bike->tick;
}

static int slideSlot(const Ride *r) { return r->direct ? FLIP_STAMPS : 0; }
// The last mountain has at most 60 gates. Preserve the last two
// trick bits through both record writes, including an old unplayed lap.
enum { SWEEP_ROW = TRICK_BYTES - 1, SWEEP_SHIFT = 2 };
_Static_assert(LONGEST_LINE *STEP_M / 45 == 4 * SWEEP_ROW, "Last race gate moved");
_Static_assert(SWEEP_MOVES < 8, "A sweep record needs three bits");
static int sweepRecord(const RecordBook *book, const Ride *r) {
  int n = (book->tricks[r->route][SWEEP_ROW] >> (r->direct ? 5 : SWEEP_SHIFT)) & 7;
  return n <= SWEEP_MOVES ? n : 0;
}
static bool storeSweep(RecordBook *book, const Ride *r) {
  if (!r->trail || r->practice || (r->phase != RACING && r->phase != FIRST) ||
      r->sweep.count <= sweepRecord(book, r) || r->sweep.count > SWEEP_MOVES)
    return false;
  uint8_t *slot = &book->tricks[r->route][SWEEP_ROW];
  int shift = r->direct ? 5 : SWEEP_SHIFT;
  *slot = (*slot & ~(7u << shift)) | (r->sweep.count << shift);
  return true;
}
static int slideRecord(const RecordBook *book, const Ride *r) { return book->flips[r->route][slideSlot(r)]; }
static bool storeSlide(RecordBook *book, const Ride *r) {
  if (!r->trail || r->practice || r->driftBoost != SLIDE_REPORT || (r->phase != RACING && r->phase != FIRST))
    return false;
  int decimetres = (int)fminf(UINT16_MAX, roundf(10 * r->skidChain));
  if (decimetres <= slideRecord(book, r))
    return false;
  book->flips[r->route][slideSlot(r)] = decimetres;
  return true;
}
// Narrows ends at gate 40. Its ghost only writes words 1..40. Use
// centimetres so timing the same jump a frame later can set a new best.
enum { TRANSFER_FIRST = 41 };
_Static_assert(TRANSFER_FIRST + 2 * ROUTES <= FLIP_STAMPS, "Keep the slide slot clear");
static int transferSlot(const Ride *r) { return TRANSFER_FIRST + 2 * r->route + !!r->direct; }
static int transferRecord(const RecordBook *book, const Ride *r) {
  return book->flips[NARROWS][transferSlot(r)];
}
static bool storeTransfer(RecordBook *book, const Ride *r) {
  const Transfer *t = &r->transfer;
  if (!r->trail || r->practice || r->jump.id || r->phase != RACING || t->notice != TRANSFER_REPORT ||
      !t->runs || !(t->last >= TRANSFER_MIN))
    return false;
  int width = (int)fminf(65535, roundf(t->last * 100));
  if (width <= transferRecord(book, r))
    return false;
  book->flips[NARROWS][transferSlot(r)] = width;
  return true;
}
// Two words beyond the last transfer. Store tenths of a kilometre
// per hour at rear-wheel exit, separately for each steering mode.
enum { SKIM_FIRST = TRANSFER_FIRST + 2 * ROUTES };
_Static_assert(SKIM_FIRST + 2 <= FLIP_STAMPS, "Reserve the slide and manual slots");
// Winning times in thousandths. The unassisted event has its own mark.
// Red crosses well inside a minute even with the longer approach.
enum { RIVER_FIRST = SKIM_FIRST + 2 };
_Static_assert(RIVER_FIRST + 4 <= FLIP_STAMPS, "Keep both head-to-heads outside the race recording");
// Cathedral ends at gate 36. A speed reading in hundredths of km/h
// fits in one unoccupied timing word per descent and steering option.
enum { TRAP_FIRST = 55 };
_Static_assert(TRAP_FIRST > 1620 / 45 && TRAP_FIRST + TRAPS * 2 <= FLIP_STAMPS,
               "Speed Trap overlaps another record");
static int trapSlot(const Ride *r) { return TRAP_FIRST + 2 * (r->trap.id - 1) + !!r->direct; }
static int trapRecord(const RecordBook *book, const Ride *r) {
  return r->trap.id >= 1 && r->trap.id <= TRAPS ? book->flips[CATHEDRAL][trapSlot(r)] : 0;
}
static bool storeTrap(RecordBook *book, const Ride *r) {
  if (!cleanTrap(r) || r->trap.id > TRAPS || r->trap.id < 1 || r->phase != FIRST || r->practice ||
      r->trap.exitSpeed > UINT16_MAX || r->trap.exitSpeed <= trapRecord(book, r))
    return false;
  book->flips[CATHEDRAL][trapSlot(r)] = (uint16_t)r->trap.exitSpeed;
  return true;
}
static int riverRecord(const RecordBook *book, int direct) {
  return book->flips[NARROWS][RIVER_FIRST + !!direct];
}
// Keep the original two sets of results in their existing slots.
// Cathedral has unused words immediately before the speed records.
enum { RAIN_FIRST = TRAP_FIRST - 2, RIDGE_FIRST = RAIN_FIRST - 2, SUN_BOWL_FIRST = RIDGE_FIRST - 2 };
_Static_assert(RAIN_FIRST > 1620 / 45, "Keep wet times out of the Cathedral replay");
_Static_assert(SUN_BOWL_FIRST > 1620 / 45, "Keep ridge times out of the Cathedral replay");
// Ten untouched words between the last Cathedral jump and Pursuit.
// Three gate ticks and a millisecond finish in each steering mode.
// Address words separately so the old 6144-byte book stays aligned.
enum { ENDURO_WORDS = ENDURO_CHECKS + 2, ENDURO_FIRST = SUN_BOWL_FIRST - 2 - 2 * ENDURO_WORDS };
_Static_assert(ENDURO_FIRST > 1620 / 45, "Keep Enduro times outside the Cathedral replay");
static int enduroSlot(int direct) { return ENDURO_FIRST + !!direct * ENDURO_WORDS; }
static int enduroBest(const RecordBook *book, int direct) {
  const uint16_t *row = book->flips[CATHEDRAL] + enduroSlot(direct);
  unsigned elapsed = row[0] | ((unsigned)row[1] << 16);
  return elapsed <= 65535u * 1000 / 60 ? (int)elapsed : 0;
}
static int enduroSplit(const RecordBook *book, int direct, int gate) {
  return book->flips[CATHEDRAL][enduroSlot(direct) + 2 + gate];
}
static int duelRecord(const RecordBook *book, int direct, int id) {
  if (id == ENDURO)
    return enduroBest(book, direct);
  if (id == SUN_BOWL || id == OPEN_RIDGE)
    return book->flips[CATHEDRAL][(id == SUN_BOWL ? SUN_BOWL_FIRST : RIDGE_FIRST) + !!direct];
  if (id == AFTER_RAIN)
    return book->flips[CATHEDRAL][RAIN_FIRST + !!direct];
  return id == HIGH_WIRE ? book->flips[NARROWS][RIVER_FIRST + 2 + !!direct] : riverRecord(book, direct);
}
// The Icefall ghost occupies words 1..48. Store three independent
// words per Four Cross start after it without extending the save.
enum { CROSS_FIRST = 49, CROSS_WORDS = 3 };
_Static_assert(CROSS_FIRST > 2160 / 45 && CROSS_FIRST + CROSS_WORDS * 4 <= FLIP_STAMPS,
               "Four Cross must not overwrite the Icefall replay or the slide record");
static int crossSlot(const Ride *r) {
  return CROSS_FIRST + CROSS_WORDS * (2 * (r->river.open == LOWER_RIDGE) + !!r->direct);
}
// Cloudspire has 24 trick gates. Its older ghosts padded bytes 7..14
// with zeros. Use that space for four independent winning times without
// moving a byte of the save. Byte 15 still belongs to the Sweep awards.
enum { JOKER_START = 7 };
_Static_assert(JOKER_START > 1080 / 45 / 4 && JOKER_START + 8 == SWEEP_ROW, "Joker overlaps a ghost");
static int jokerSlot(const Ride *r) {
  return JOKER_START + 4 * (r->river.open == LOWER_RIDGE) + 2 * !!r->direct;
}
static int crossBest(const RecordBook *book, const Ride *r) {
  if (r->four.joker.active) {
    const uint8_t *time = book->tricks[CLOUDSPIRE] + jokerSlot(r);
    return time[0] | time[1] << 8;
  }
  return book->flips[ICEFALL][crossSlot(r)];
}
static bool storeCross(RecordBook *book, const Ride *r) {
  if (!r->four.active || r->practice || (r->phase != FIRST && r->phase != SECOND) || r->river.time <= 0)
    return false;
  if (r->four.joker.active) {
    int old = crossBest(book, r);
    if (r->phase != FIRST || !r->four.joker.clear[OPPONENTS] || r->river.time > UINT16_MAX ||
        (old && old <= r->river.time))
      return false;
    uint8_t *time = book->tricks[CLOUDSPIRE] + jokerSlot(r);
    time[0] = (uint8_t)r->river.time;
    time[1] = (uint8_t)(r->river.time >> 8);
    return true;
  }
  uint16_t *row = book->flips[ICEFALL] + crossSlot(r);
  if (row[1] == 0 || r->four.place < row[1])
    row[1] = r->four.place;
  if (r->phase != FIRST)
    return false;
  if (row[2] < UINT16_MAX)
    row[2]++;
  if (r->river.time > UINT16_MAX || (row[0] && row[0] <= r->river.time))
    return false;
  row[0] = (uint16_t)r->river.time;
  return true;
}
static bool storeRiver(RecordBook *book, const Ride *bike) {
  if (bike->four.active)
    return storeCross(book, bike);
  if (!bike->river.active || bike->river.pursuit || bike->phase != FIRST || bike->practice || bike->river.time <= 0)
    return false;
  if (wholeRidge(bike)) {
    int best = enduroBest(book, bike->direct);
    int ms = bike->river.time;
    if ((best && best <= ms) || bike->tick > UINT16_MAX || bike->river.sector != ENDURO_CHECKS)
      return false;
    uint16_t *row = book->flips[CATHEDRAL] + enduroSlot(bike->direct);
    row[0] = (uint16_t)ms;
    row[1] = (uint16_t)(ms >> 16);
    for (int i = 0; i < ENDURO_CHECKS; ++i)
      row[i + 2] = (uint16_t)bike->river.split[i];
    return true;
  }
  if (bike->river.time > UINT16_MAX)
    return false;
  uint16_t *best = bike->river.open
                       ? &book->flips[CATHEDRAL][(bike->river.open == UPPER_RIDGE ? SUN_BOWL_FIRST : RIDGE_FIRST) + !!bike->direct]
                       : bike->river.rain
                       ? &book->flips[CATHEDRAL][RAIN_FIRST + !!bike->direct]
                       : &book->flips[NARROWS][RIVER_FIRST + 2 * !!bike->river.wire + !!bike->direct];
  if (*best && *best <= bike->river.time)
    return false;
  *best = (uint16_t)bike->river.time;
  return true;
}
static int skimRecord(const RecordBook *book, const Ride *r) {
  return r->route == CROWNLINE ? book->flips[NARROWS][SKIM_FIRST + !!r->direct] : 0;
}
static bool storeSkim(RecordBook *book, const Ride *r) {
  if (!r->trail || r->route != CROWNLINE || r->practice || r->jump.id || r->phase != RACING ||
      r->skim.notice != SKIM_REPORT || r->skim.state != FORD_SCORED || !(r->skim.speed > 0))
    return false;
  int speed = (int)fminf(65535, roundf(36 * r->skim.speed));
  if (speed <= skimRecord(book, r))
    return false;
  book->flips[NARROWS][SKIM_FIRST + !!r->direct] = speed;
  return true;
}
// Each Crownline word has two Diamond flags at the bottom. Keep the
// longest edge run per route and steering setting in the upper 14 bits.
// Older carts OR in a flag and leave those bits alone.
_Static_assert(2 * ROUTES <= TAKEOFFS, "Leave both Diamond flags in every word");
static int edgeSlot(const Ride *r) { return BIG_AIR_FIRST + 2 * r->route + !!r->direct; }
static int edgeRecord(const RecordBook *book, const Ride *r) {
  return book->flips[CROWNLINE][edgeSlot(r)] >> 2;
}
static bool storeEdge(RecordBook *book, const Ride *r) {
  if (!r->trail || r->practice || r->jump.id || r->phase != RACING || r->rim.notice != EDGE_REPORT)
    return false;
  int decimetres = (int)fminf(0x3fff, roundf(10 * r->rim.last));
  if (decimetres <= edgeRecord(book, r))
    return false;
  uint16_t *word = &book->flips[CROWNLINE][edgeSlot(r)];
  *word = (*word & 3) | (decimetres << 2);
  return true;
}
// The remaining fourteen Crownline words hold a distance at each cut
// for assisted and direct steering. Preserve the two medal flags.
enum { NOTCH_FIRST = BIG_AIR_FIRST + 2 * ROUTES };
_Static_assert(NOTCH_FIRST + 2 * NOTCHES <= FLIP_STAMPS, "Keep gap records inside the unused ghost tail");
static int notchRecord(const RecordBook *book, bool direct, int i) {
  if (i < 0 || i >= NOTCHES)
    return 0;
  return book->flips[CROWNLINE][NOTCH_FIRST + 2 * i + direct] >> 2;
}
static int gapCount(const RecordBook *book, bool direct) {
  int total = 0;
  for (int i = 0; i < NOTCHES; ++i)
    total += notchRecord(book, direct, i) > 0;
  return total;
}
static bool storeNotch(RecordBook *book, const Ride *r) {
  const CliffGap *cut = &r->gap;
  int i = cut->site - 1;
  if (!r->trail || r->route != CROWNLINE || i < 0 || i >= NOTCHES || r->phase != RACING || !cut->runs ||
      !(cut->last >= CLIFF_MIN))
    return false;
  if (r->jump.id) {
    // Big Air only commits after a successful rollout at this crest.
    if (r->jump.id != notches[i].spot + 1 || !r->jump.rank || r->jump.rolled < ROLLOUT)
      return false;
  } else if (r->practice || cut->notice != CLIFF_REPORT)
    return false;
  int d = (int)fminf(0x3fff, roundf(cut->last * 10));
  if (d <= notchRecord(book, r->direct, i))
    return false;
  uint16_t *word = &book->flips[CROWNLINE][NOTCH_FIRST + 2 * i + !!r->direct];
  *word = (*word & 3) | (d << 2);
  return true;
}
static int manualRecord(const RecordBook *book, const Ride *r) {
  return book->flips[r->route][MANUAL_SLOT + !!r->direct];
}
static bool storeManual(RecordBook *book, const Ride *r) {
  if (!r->trail || r->practice || r->setDown != MANUAL_NOTICE || (r->phase != RACING && r->phase != FIRST))
    return false;
  int decimetres = (int)fminf(UINT16_MAX, roundf(10 * r->lastManual));
  if (decimetres <= manualRecord(book, r))
    return false;
  book->flips[r->route][MANUAL_SLOT + !!r->direct] = decimetres;
  return true;
}
static bool storeCopy(RecordBook *book, const Ride *bike) {
  if (!bike->copycat || bike->practice || bike->phase != FIRST)
    return false;
  uint16_t score = 256 * bike->matches + bike->doubles;
  if (score <= book->copy[bike->route])
    return false;
  book->copy[bike->route] = score;
  return true;
}
static bool storeSprint(RecordBook *book, const Ride *bike) {
  if (!bike->sprint || bike->practice || bike->phase != FIRST)
    return false;
  int time = sprintTime(bike);
  uint16_t *best = &book->sprints[bike->route][bike->sprint - 1];
  if (time < 1 || time > 65535 || (*best && time >= *best))
    return false;
  *best = (uint16_t)time;
  return true;
}
static bool storeRound(RecordBook *book, const Ride *bike) {
  if (!bike->cup || bike->practice || (bike->phase != FIRST && bike->phase != SECOND))
    return false;
  unsigned *time = &book->cup[bike->route];
  if (*time && *time <= (unsigned)bike->tick)
    return false;
  *time = bike->tick;
  return true;
}

enum { DIRECT_BITS = 20, DIRECT_TIME = (1u << DIRECT_BITS) - 1, DIRECT_STREAK = UINT32_MAX >> DIRECT_BITS };
static unsigned jerseyBit(int k, bool direct) { return 2 * (k + ROUTES * direct); }
static int jerseyRank(const RecordBook *book, int k, bool direct) {
  return (book->jerseys >> jerseyBit(k, direct)) & 3;
}
static bool awardJersey(RecordBook *book, const Ride *r) {
  if (!r->trail || r->practice || !r->duel.won || r->duel.notice != CHASE_NOTICE ||
      (r->phase != RACING && r->phase != FIRST))
    return false;
  unsigned shift = jerseyBit(r->route, r->direct);
  int rank = 1 + (r->duel.elapsed <= GOLD_CHASE);
  if (rank <= jerseyRank(book, r->route, r->direct))
    return false;
  book->jerseys = (book->jerseys & ~(3u << shift)) | ((uint32_t)rank << shift);
  return true;
}
static int trailTime(const RecordBook *book, const Ride *bike) {
  int k = bike->route;
  return bike->direct ? (int)(book->direct[k] & DIRECT_TIME) : book->trail[k];
}
static int trailRecord(const RecordBook *book, const Ride *bike) {
  int k = bike->route;
  return bike->direct ? (int)(book->direct[k] >> DIRECT_BITS) : book->trailStreak[k];
}
static bool storeTrail(RecordBook *book, const Ride *bike) {
  if (bike->trap.id || bike->river.active)
    return false;
  if (!bike->trail || bike->practice || bike->phase != FIRST || bike->tick <= 0)
    return false;
  int k = bike->route, best = trailTime(book, bike);
  if (best && best <= bike->tick)
    return false;
  if (bike->direct) {
    if (bike->tick > DIRECT_TIME)
      return false;
    book->direct[k] = (book->direct[k] & ~DIRECT_TIME) | (unsigned)bike->tick;
  } else
    book->trail[k] = bike->tick;
  return true;
}
static bool storeTrailStreak(RecordBook *book, const Ride *bike) {
  if (bike->trap.id || bike->river.active || !bike->trail || bike->practice || bike->phase != FIRST ||
      bike->tick <= 0)
    return false;
  int k = bike->route;
  if (bike->longest <= trailRecord(book, bike))
    return false;
  if (bike->direct) {
    if (bike->longest > DIRECT_STREAK)
      return false;
    book->direct[k] = (book->direct[k] & DIRECT_TIME) | ((uint32_t)bike->longest << DIRECT_BITS);
  } else
    book->trailStreak[k] = bike->longest;
  return true;
}
static bool storeRace(RecordBook *book, const Recording *r, const Ride *bike) {
  if (bike->phase != FIRST || bike->trail || bike->sprint || bike->cup || bike->flow || bike->freeride ||
      bike->practice)
    return false;
  int k = bike->route, at = recordIndex(k, RACE_MODE);
  if (book->best[at] && (bike->tick > book->best[at] || (bike->tick == book->best[at] && book->time[k])))
    return false;
  book->best[at] = bike->tick;
  book->time[k] = 0;
  int offset = firstSample(k);
  if (r->last == bike->tick && r->count == length(k) / STEP_M && offset + r->count <= ALL_LINES) {
    memcpy(book->lines + offset, r->sample, r->count * sizeof(uint16_t));
    memcpy(book->tricks[k], r->tricks, k == CLOUDSPIRE ? JOKER_START : SWEEP_ROW);
    book->tricks[k][SWEEP_ROW] = (book->tricks[k][SWEEP_ROW] & ~3u) | (r->tricks[SWEEP_ROW] & 3u);
    memcpy(book->flips[k] + 1, r->flips + 1, (length(k) / 45) * sizeof r->flips[0]);
    book->time[k] = bike->tick;
  }
  return true;
}

static bool hasGhost(const RecordBook *book, int k) {
  return book->time[k] && book->time[k] == book->best[recordIndex(k, RACE_MODE)];
}
static bool readLap(GhostLap *lap, const RecordBook *book, int k) {
  lap->finish = lap->count = 0;
  if (!hasGhost(book, k))
    return false;
  int count = length(k) / STEP_M, base = firstSample(k), tick = 0;
  if (count > LONGEST_LINE || base + count > ALL_LINES)
    return false;
  lap->marks[0] = (Crossing){0};
  for (int i = 1; i <= count; i++) {
    unsigned v = book->lines[base + i - 1];
    if (!(v & 127))
      return false;
    tick += v & 127;
    lap->marks[i] = (Crossing){bankSide(k) * decodeLine((v >> 7) & 63), (v >> 13) * .125f, tick};
  }
  if (tick != book->time[k])
    return false;
  memcpy(lap->tricks, book->tricks[k], TRICK_BYTES);
  if (k == CLOUDSPIRE)
    memset(lap->tricks + JOKER_START, 0, SWEEP_ROW - JOKER_START);
  lap->tricks[SWEEP_ROW] &= 3u;
  lap->count = count;
  memset(lap->flips, 0, sizeof lap->flips);
  memcpy(lap->flips + 1, book->flips[k] + 1, (length(k) / 45) * sizeof lap->flips[0]);
  lap->finish = tick;
  return true;
}

// Distance along the saved run is monotone. Blending the speed at
// either end of a segment keeps the wheels turning through a boost.
static float bridge(float a, float b, float start, float end, float t) {
  return a + (b - a) * t * t * (3 - 2 * t) + t * (1 - t) * ((1 - t) * start - t * end);
}
static GhostPose ghostAt(const GhostLap *lap, int tick) {
  if (!lap->count)
    return (GhostPose){0};
  int lo = 0, hi = lap->count;
  const Crossing *m = lap->marks;
  while (hi - lo > 1) {
    int middle = (lo + hi) / 2;
    if (m[middle].tick <= tick)
      lo = middle;
    else
      hi = middle;
  }
  int prev = lo ? lo - 1 : lo, next = hi < lap->count ? hi + 1 : hi;
  float dt = m[hi].tick - m[lo].tick;
  float t = fminf(1, fmaxf(0, (tick - m[lo].tick) / dt));
  float u = bridge(0, 1, lo ? 2 * dt / (m[hi].tick - m[prev].tick) : 1,
                   hi < lap->count ? 2 * dt / (m[next].tick - m[lo].tick) : 1, t);
  float s = STEP_M * (lo + u);
  float a = .5f * (m[hi].x - m[prev].x), b = .5f * (m[next].x - m[lo].x);
  float x = bridge(m[lo].x, m[hi].x, a, b, u);
  float slide = 60 * (a * (1 - u) + b * u) / dt;
  float y = bridge(m[lo].y, m[hi].y, .5f * (m[hi].y - m[prev].y), .5f * (m[next].y - m[lo].y), t);
  int gateNo = (int)((s + 22.5f) / 45);
  unsigned stunt = (lap->tricks[gateNo / 4] >> (2 * (gateNo % 4))) & 3;
  float spin = 0;
  if (stunt && y > 0) {
    float phase = fminf(1, fmaxf(0, (s - gateNo * 45 + 5) / 11));
    spin =
        stunt == 3 ? .14f * sinf(phase * 3.141593f) : (stunt == 1 ? -1 : 1) * phase * phase * (3 - 2 * phase);
  }
  float flip = 0;
  unsigned stamp = lap->flips[gateNo];
  if (stamp && gateNo * (45 / STEP_M) <= lap->count) {
    int start = lap->marks[gateNo * (45 / STEP_M)].tick + (int)(stamp & 255) - 128;
    int span = stamp >> 8;
    if (tick > start && tick < start + span) {
      flip = flipTurn(tick - start, span);
      spin = 0;
    }
  }
  return (GhostPose){s, x, fminf(.87f, fmaxf(0, y)), slide, spin, flip};
}

// Gate splits compare the two exact crossing ticks. Between them,
// estimate the time at the rider's current station on the trail.
static float raceDelta(const GhostLap *lap, const Ride *bike) {
  if (!lap->count)
    return 0;
  if (bike->phase == FIRST || bike->s >= length(bike->route))
    return (bike->tick - lap->finish) / 60.f;
  int start = (int)(bike->s / STEP_M);
  if (start < 0 || start >= lap->count)
    return 0;
  if (bike->notice && bike->marker > 1) {
    int gateNo = bike->marker - 1;
    return (bike->splitTick - lap->marks[gateNo * (45 / STEP_M)].tick) / 60.f;
  }
  float part = bike->s / STEP_M - start;
  int a = lap->marks[start].tick, b = lap->marks[start + 1].tick;
  // Interpolation is uncertain by one tick. Do not alternate between
  // ahead and behind when the player is exactly on the recorded line.
  float ticks = bike->tick - (a + (b - a) * part);
  return fabsf(ticks) < 1 ? 0 : ticks / 60.f;
}
