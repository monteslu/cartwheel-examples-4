#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { TITLE, RIDING, WON, BEATEN, SHOULDER, TRAFFIC };
enum { OPEN, PRO, CRUISE, SLALOM, SQUALL, PACK, HIGH_PASS, CLASSES };
enum { FINISH = 1120, CARS = 7, PASS_START = -860, PASS_FINISH = 0 };
enum { NONE, TOW, OVERTAKE, CLOSE, EXIT, SAVED, THROUGH, CENTRE, WIDE };
enum { GATES = 16, MISSED_TICKS = 150, GOLD_TICKS = 43 * 60, SILVER_TICKS = 49 * 60, BRONZE_TICKS = 58 * 60 };
enum { NO_MEDAL, BRONZE, SILVER, GOLD };
typedef struct {
  int station;
  float x, clearance;
} Gate;
extern const Gate gates[GATES];
int medal(int time);
typedef struct {
  int gate, missed, centres, clock, split[GATES];
  float line[GATES];
} TimeTrial;
// The blue rider owns both a line through the next bend and a
// continuous lateral velocity. Keep their stance and wheel distance
// alongside it so a replay seek lands on the same body pose.
typedef struct {
  float line, wake, vx, passing;
  float lean, tuck, brake, slide, hand, rolling, yaw;
} Rival;
enum { PACK_RIVALS = 4, PACK_START = FINISH / 2 };
typedef struct {
  Rival pose;
  float s, x, speed, look, glance, target, tow, reach;
} PackRider;
typedef struct {
  PackRider member[PACK_RIVALS];
  int rank, passes, lead, mask;
  float released, pressure;
} PackRace;
typedef struct {
  Rival blue;
  int phase, ticks, passes, event, notice, mode;
  int drafting, exits, drift, side, lines, combo, streak, points, brushed;
  float s, x, vx, speed, rival, steer, tuck, slide, plant, rolling;
  float rivalX, rivalSpeed, lean, tow, entry, awardAt, peak, penalty;
  bool wasSliding, passed, credited;
  TimeTrial trial;
  PackRace pack;
  float airBrake, glance;
  bool lookBack;
  float scrub, passMargin;
} Race;
enum { HOLD_TUCK = 1, HAND_SLIDE = 2, AIR_BRAKE = 4, LOOK_BACK = 8 };
static inline uint8_t riderKeys(bool tuck, bool slide) {
  return (tuck ? HOLD_TUCK : 0) | (slide ? HAND_SLIDE : 0);
}
void rideKeys(Race *race, float steer, uint8_t keys);
static inline bool solo(const Race *r) { return r->mode == CRUISE || r->mode == SLALOM; }
static inline bool motorRoad(const Race *r) { return !solo(r) && r->mode != PACK && r->mode != HIGH_PASS; }
float road(float s);
float grade(float s);
float passMetres(float s);
float passWind(float s, int tick);
float heading(float s);
float curve(float s);
float runoff(float s, float x);
float wetGrip(const Race *r);
float lane(int car);
float traffic(int car, int tick);
void start(Race *race);
void raceClass(Race *race, int mode);
void ride(Race *race, float steer, bool tuck, bool slide);
int coming(const Race *race, float *metres);
bool canRelease(const Race *race);
void exhibition(Race *race);

// Sprint matches use real approaches from the full descent. Each set
// sends you to three different sectors. Two wins settle the match.
enum { SPRINTS = 6, HEATS = 3, ROLL_IN = 90 };
typedef struct {
  int warm, line;
  float gap[2], pace[2];
} Sector;
extern const Sector sectors[SPRINTS];
typedef struct {
  int card, heat, sector, wins, losses, roll, launch;
  int results[HEATS];
  float start, margin;
} Match;
static inline bool matchOver(const Match *m) { return m->wins == 2 || m->losses == 2; }
void newMatch(Match *m, Race *run, int mode, int card);
void nextHeat(Match *m, Race *run);
void raceHeat(Match *m, Race *run, float steer, uint8_t keys);

// Choose one event in each of two rounds. Points move Blue's
// physical starting spot in the final pursuit. They never change
// either board's speed or grip.
enum { CUP_TRACKS = 4, CUP_FINAL = 2, CUP_QUALIFY = 3 };
enum { CUP_OFF, CUP_SELECT, CUP_RIDE, CUP_RESULT };
typedef struct {
  uint8_t round, route, credit[2], retryUsed;
} Ticket;
typedef struct {
  uint16_t titles[CUP_TRACKS], fastest[CUP_TRACKS];
  Ticket saved;
} CupBook;
typedef struct {
  Ticket entry;
  int state, origin, earned, leaving, champion, newBest;
} Cup;
int cupMode(const Cup *cup);
int cupPoints(const Cup *cup);
bool cupResume(const CupBook *history);
void enterCup(Cup *cup, const CupBook *history, int origin);
void switchTrack(Cup *cup);
bool startStage(Cup *cup, CupBook *history);
bool judgeStage(Cup *cup, CupBook *history, const Race *r, const Match *match);
bool canRetry(const Cup *cup);
bool cupRetry(Cup *cup);
bool canAdvance(const Cup *cup);
bool cupAdvance(Cup *cup, CupBook *history);
void pursuitStart(Match *match, Race *r, const Cup *cup);

// The slowest legal speed is 7 m/s. Keep one unrounded analogue input
// per tick and a complete physics checkpoint every two seconds. This
// recording is transient and never consumes the Slalom save slot.
enum { REPLAY_LIMIT = FINISH * 60 / 7 + 60, CHECKPOINT = 120 };
typedef struct {
  int length;
  uint8_t blocked[3];
  Race state[1 + REPLAY_LIMIT / CHECKPOINT];
  float steer[REPLAY_LIMIT];
  uint8_t buttons[REPLAY_LIMIT], event[REPLAY_LIMIT];
} Recording;
void recordRide(Recording *tape, Race *r, float steer, uint8_t keys);
void seekRide(const Recording *tape, Race *copy, int target, void (*trace)(const Race *));
bool playRide(const Recording *tape, Race *copy);
float railLead(const Recording *tape, float station);

// A practice attempt forks a replay. Only its own copy of the rider
// moves after the countdown. The original race, tape and records survive.
enum { OWN_RUN, LEFT_PASS, FINAL_BEND };
enum { NO_DRILL, COUNTDOWN, IN_CONTROL, COMPLETED, TRY_AGAIN };
enum { COUNT_IN = 90, FIRST_EXIT = 906 };
typedef struct {
  Race run;
  int state, guide, mark, countdown, tries;
  bool passedLeft;
} Drill;
int recordGuide(Recording *tape, int guide);
void startDrill(Drill *d, const Recording *tape, int guide, int mark, void (*trace)(const Race *));
bool drillStep(Drill *d, const Recording *tape, float steer, uint8_t keys);

// One key every 1.6 m keeps the complete line and four pose channels
// in a single Cartwheel save slot. The timing splits keep full precision.
enum { LINE_STEPS = 700 };
typedef struct {
  uint16_t quarterTick, rolling;
  int8_t x, lean, slide;
  uint8_t tuck;
} LineKey;
typedef struct {
  uint16_t count, ticks, missMask;
  LineKey key[LINE_STEPS + 1];
} RunLine;
typedef struct {
  float s, x, lean, tuck, slide, rolling;
  float airBrake, glance;
} Ghost;
// Two postures per byte. Keep the original line and its timing
// data at the same offsets in the save file.
typedef struct {
  uint8_t samples[(LINE_STEPS + 2) / 2];
} Posture;
void recordPosture(Posture *p, const RunLine *line, const Race *before, const Race *after);
void followPosture(const Posture *p, Ghost *rider);
void startLine(RunLine *line, const Race *start);
void recordLine(RunLine *line, const Race *before, const Race *after);
bool validLine(const RunLine *line, int best);
int lineDelta(const RunLine *line, const Race *run);
Ghost followLine(const RunLine *line, int tick);

// Practice runs use a fresh Open state at each checkpoint. They never
// generate a finish time or write to the player's records.
enum { FREE_RIDE, LESSON_DRAFT, LESSON_CAR, LESSON_SLIDE };
enum { WAITING, TRYING, PASSED, RESETTING, READY_TO_RACE };
enum { NO_FAULT, OUTSIDE, TOO_SOON, TOO_LATE, MISSED_TUCK, HIT_CAR, LOST_WAKE };
typedef struct {
  int lesson, state, elapsed, delay, fault, retries;
  bool neutral;
} Practice;
void practiceStart(Practice *p, Race *r);
bool practiceStep(Practice *p, Race *r, float steer, bool tuck, bool slide);
