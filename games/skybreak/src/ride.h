#pragma once
#include <stdbool.h>
enum { CLOUDSPIRE, NARROWS, VERTIGO, TIDEFALL, CATHEDRAL, ICEFALL, CROWNLINE, ROUTES };
enum { RACE_MODE, FREERIDE_MODE, FLOW_MODE, MODES };
// Race, Freeride and Flow keep their original save indices. The Cup
// has a separate table of finish times after the v0.23 ghost records.
enum { CUP_MODE = MODES, SPRINT_MODE, TRAIL_MODE, RIDE_MODES, OPPONENTS = 3, FIELD = 1 + OPPONENTS };
enum { SPRINTS = 4, SPRINT_GATES = 5, SPRINT_LENGTH = SPRINT_GATES * 45 };
typedef struct {
  int next, side, space, pocket;
  float s, x, crank;
} Competitor;
typedef struct {
  int rounds, points[FIELD], wins[FIELD], seconds[FIELD], order[FIELD];
} Standings;
enum { SELECT, RACING, FIRST, SECOND, FALL };
enum { CARVE, AIR, SPIN, PUMP, GATE, SPIN_PUMP, MANUAL, WHIP, WHIP_PUMP, DRIFT, OUTSIDE, FLIP, FLIP_PUMP };
// Trail rides use SI units for tyre speed and the airborne trajectory.
// The race clock and station coordinates retain their original units.
#define MANUAL_WARNING .615f
enum { SLIDE_LOAD = 12, SLIDE_CATCH = 19, SLIDE_REPORT = 42, SLIDE_LINK = 120 };
enum { TRICK_FLIGHT = 33, MANUAL_NOTICE = 87 };
typedef struct {
  float speed, horizontal, vertical, height, pitch, takeoff, touchdown;
  int airTicks, span;
} Wheels;
// All three starting lanes use the same wheel, pump and flight model.
typedef struct {
  Wheels bike;
  float s, rate, line, speed, prior, bank, crank, tuck;
  int pump, time;
} Challenger;
// A joker line earns its stamp by crossing both pairs of poles on
// one fork. Rider indices 0..2 are the opponents, 3 is the player.
typedef struct {
  float entry, first, exit, last, halfWidth;
} JokerLine;
typedef struct {
  int active, choice[FIELD], entry[FIELD], clear[FIELD], notice, missed;
} Joker;
typedef struct {
  Joker joker;
  Challenger rider[OPPONENTS];
  int active, leader, wheel, nearest, gains, change, timer, place;
  float gap;
} FourCross;
enum { CHASE_LIMIT = 20 * 60, HOLD_LEAD = 2 * 60, CHASE_NOTICE = 190, GOLD_CHASE = 10 * 60 };
typedef struct {
  int time, ahead, blocked, notice, won, elapsed, refused, attempts, wins, passing;
  float line, gap, side, rate, distance, bank;
} Duel;
enum {
  SWEEP_WHIP,
  SWEEP_PUMP,
  SWEEP_MANUAL,
  SWEEP_BANK,
  SWEEP_SLIDE,
  SWEEP_PASS,
  SWEEP_MOVES,
  SWEEP_SPAN = 30 * 60,
  SWEEP_NOTICE = 3 * 60
};
typedef struct {
  int left[SWEEP_MOVES], active, count, best, bank, notice, award;
} Sweep;
enum { BERM_PRESS = 10, BERM_REPORT = 53 };
typedef struct {
  int load, ready, exit, cooldown, notice, pumps;
  float peak, gain;
} Berm;
enum { TRANSFER_CATCH = 24, TRANSFER_REPORT = 98, TRANSFER_MISS = 44 };
#define TRANSFER_MIN 2.25f
typedef struct {
  int flight, roll, turned, runs, notice;
  float from, across, last, gain;
} Transfer;
enum { FORD_DRY, FORD_MANUAL, FORD_EXIT, FORD_SCORED, FORD_OFF };
enum { SKIM_REPORT = 104, SKIM_MISS = 42, SKIM_EARLY = 48, SKIM_LATE = 23 };
typedef struct {
  int state, wet, notice;
  float speed, gain;
} Skim;
enum { EDGE_LENGTH = 3, EDGE_REPORT = 81 };
#define EDGE_WIDTH .91f
typedef struct {
  int ready, turn, released, notice, cooldown, runs;
  float metres, last, nearest, gain, best;
} EdgeRun;
enum { CLIFF_REPORT = 104 };
#define CLIFF_MIN 2.5f
typedef struct {
  int flight, site, runs, notice, pending, rollout;
  float width, metres, last;
} CliffGap;
enum { TAKEOFFS = 28, ROLLOUT = 42 };
typedef struct {
  int route;
  const char *name;
  float run, lip;
  int target;      // tyre clearance in centimetres
  int early, late; // safe takeoff window in ticks around the lip
} Takeoff;
extern const Takeoff takeoffs[TAKEOFFS];
typedef struct {
  int id, launch, apex, landing, rolled, peak, pump, whip, rank, missed, trick;
  float station, offset;
} BigAir;
// Short head-to-head races on different sections of Crownline.
enum { RIVER_RUN, HIGH_WIRE, AFTER_RAIN, OPEN_RIDGE, SUN_BOWL, ENDURO, RACE_COURSES };
enum { ON_TRAIL, LOWER_RIDGE, UPPER_RIDGE, WHOLE_RIDGE };
enum { PURSUIT_CM = 600 };
enum { DUELS = 3 }; // Showdown still scores the original three descents.
enum { BURSTS = 14, BEAD_LIFE = 96 };
typedef struct {
  int tick;
  float side, weight;
} Splash;
#define RIVER_FINISH 122.f
#define RAIN_START 506.f
#define RAIN_FINISH 721.f
#define WIRE_START 202.f
#define WIRE_FINISH 381.f
#define SUN_BOWL_FINISH 191.f
#define RIDGE_START 902.f
#define RIDGE_FINISH 1168.f
#define ENDURO_FINISH 1440.f
enum { ENDURO_CHECKS = 3 };
extern const float enduroLine[ENDURO_CHECKS];
typedef struct {
  int active, time, passes, lead, wire, rain, open, redPump, pursuit;
  float margin;
  int sector, split[ENDURO_CHECKS], redSplit[ENDURO_CHECKS];
  float clay[2]; // Exposure on Red and player over the whole run.
  Splash spray[BURSTS];
} RiverRun;
enum { TRAPS = 3, TRAP_BEAMS = 3, TRAP_FEEDBACK = 52 };
typedef struct {
  float s, line, radius;
} Beam;
typedef struct {
  const char *name;
  int start, target;
  Beam beams[TRAP_BEAMS];
} Drop;
extern const Drop speedTraps[TRAPS];
typedef struct {
  int id, passed, hits, flash, exitSpeed;
  float offset, miss;
} SpeedTrap;
// Squeeze the rear brake in the air, then let the bike level out.
// The angle here measures only the additional rotation under braking.
enum { TIP_FREE, TIP_SQUEEZE, TIP_EARLY, TIP_LATE, TIP_SETTLE, TIP_DONE, TIP_CANCEL };
#define TIP_START .094f
#define TIP_END .224f
typedef struct {
  int held, stage, landed;
  float lock, rotation, pitch;
} BrakeTap;
// Let the grips go on a long flight. The flight clock, not the
// animation or the frame rate of a replay, defines the catch window.
enum { HAND_IDLE, HAND_AWAY, HAND_EARLY, HAND_LATE, HAND_SET, HAND_DONE };
enum { HAND_LAST = 16, HAND_FIRST = 34, HAND_HOLD = 6, HAND_OUT = 16, HAND_BACK = 14 };
typedef struct {
  int held, blocked, stage, full, landed, best;
  float reach;
} NoHander;
typedef struct {
  float shift, rate;
} RiderAxis;
typedef struct {
  RiderAxis across, forward, down;
} Shoulders;
typedef struct {
  int route, phase, tick, gates, chain, notice, result, marker, fallTicks, cleared, missedGap;
  int practice, spin, spinStart, tricks, landing;
  int cup, place, wake, pass;
  int trail, direct, jersey, jumps, pumps, linked;
  Wheels bike, guide;
  BrakeTap tap;
  NoHander hands;
  Shoulders shoulders;
  Duel duel;
  Sweep sweep;
  Berm berm;
  Transfer transfer;
  Skim skim;
  EdgeRun rim;
  CliffGap gap;
  BigAir jump;
  RiverRun river;
  FourCross four;
  SpeedTrap trap;
  int paint, eagleTick;
  float fastest, longestJump, takeoffRun, lastJump, contactSpeed;
  int sprint; // 1 to SPRINTS, zero on the full route
  Competitor pack[OPPONENTS];
  int flow, centres, streak, longest, autoJumps, queued;
  unsigned copiedMoves, pumpedMoves;
  int copycat, attempts, matches, doubles, run, bestRun, response, responseTicks;
  int freeride, points, combo, lastMove, award, showAward, expires;
  int pumpReady, pumped, carves, bankTicks, bankSector;
  int pulling, manualTicks, manualSector, manuals, setDown, overBalance;
  int whips, whipNotice, sideways;
  int flip, flipStart, spot, flips, flipNotice, offAxis;
  // Extra tucks start on a fresh jump press during an existing rotation.
  int turns, second, third, extended;
  float flipStation;
  int outsideGates, outsideBoost, splitTick;
  int driftTicks, driftCatch, driftSector, drifts, driftBoost;
  int crouch, passes, passNotice, passSide;
  int skidTime, skidSide, skidCount;
  float skidRun, skidChain, bestSkid;
  float tuck, draft;
  float brakePull, lookX, lookY;
  int scope;
  float pan, tilt;
  float lockedDistance, drift, kick, peakKick;
  int holdJump, rear, washout, manualEntry;
  float pitchRate, lastManual, bestManual;
  float frontLift, manualDistance;
  float bankHeight, bankRoll, compression, forkVelocity;
  float rivalSpeed, rivalCrank, crank, takeoff, s, speed, rival, x, slide, lean, height, lift;
} Ride;
static inline bool wholeRidge(const Ride *r) { return r->river.open == WHOLE_RIDGE; }
static inline bool inBowl(const Ride *r, float s) {
  return r->river.open == UPPER_RIDGE || (wholeRidge(r) && s < 221);
}
static inline float shelter(const Ride *r) { return r->river.pursuit ? .42f : 1; }
static inline int duelID(const Ride *r) {
  if (r->river.open)
    return wholeRidge(r) ? ENDURO : r->river.open == UPPER_RIDGE ? SUN_BOWL : OPEN_RIDGE;
  return r->river.rain ? AFTER_RAIN : r->river.wire ? HIGH_WIRE : RIVER_RUN;
}
static inline float raceLine(const Ride *r) {
  if (r->river.open)
    return wholeRidge(r) ? ENDURO_FINISH : r->river.open == UPPER_RIDGE ? SUN_BOWL_FINISH : RIDGE_FINISH;
  return r->river.rain ? RAIN_FINISH : r->river.wire ? WIRE_FINISH : RIVER_FINISH;
}
int firstTakeoff(int route);
void startJump(Ride *r, int spot, bool direct);
float lipDistance(const Ride *r);
float ticksToLip(const Ride *r);
bool hopWindow(const Ride *r);
bool pumpWindow(const Ride *r);
bool canTransfer(const Ride *r);
float ticksToFord(const Ride *r);
int recordIndex(int route, int mode);
int length(int route);
float crownAxis(float s);
float courseHeading(int route, float s);
float path(int route, float s);
float paceScale(int route, float s);
float courseRun(int route, float s);
float elevation(int route, float s);
int bankSide(int route);
float bankRise(float s, float offset);
void saveCheckpoint(Ride *saved, const Ride *r);
void demoStep(Ride *r);
float edge(int route, float s);
float outsideGate(int route, int index);
float outsideLine(int route, float s);
float downhillEdge(int route, float s);
enum { NOTCHES = 7 };
typedef struct {
  int spot;
  float start, end, width;
} Notch;
extern const Notch notches[NOTCHES];
float trailEdge(int k, float s);
int crossingAt(float s);
int notchFor(int spot);
float riderLine(const Ride *r, float t, float s);
float rivalAir(int route, float s);
float gap(int route, int index);
float jumpWindow(float speed, float half);
bool jumpOverGap(const Ride *r);
bool voidAt(int route, float s);
float gate(int route, int i);
float gateTolerance(void);
void reset(Ride *r, int route, bool racing);
void pump(Ride *r);
float flipTurn(int elapsed, int span);
int releaseWindow(const Ride *r);
int openFlip(const Ride *r);
int closeFlip(const Ride *r);
bool tuckAvailable(const Ride *r);
float riderTurn(const Ride *r);
void advance(Ride *r, float steer, bool pedal, bool brake, bool jump);
void startCup(Ride *r);
void startTrail(Ride *r);
void startRiverRun(Ride *r);
void startHighWire(Ride *r);
void startRain(Ride *r);
void startRidge(Ride *r);
void startBowl(Ride *r);
void startEnduro(Ride *r);
void startFourCross(Ride *r, bool upper);
void startJoker(Ride *r, bool upper);
int jokerCount(const Ride *r);
const JokerLine *jokerLine(const Ride *r, int index);
bool missedJoker(const Ride *r, int rider);
void passJoker(Ride *r, int rider, float start, float finish, float x0, float x1);
void startPursuit(Ride *r, int carryCm);
float ridgeMeadow(float s);
float ridgeLimit(float s, int side);
float ridgeRise(float s, float x);
float ridgeApex(float s);
float raceRim(float s, int side);
float gapAlong(float a, float b);
float raceRise(float s, float x);
// Distance from the surveyed centreline to the exposed edge. The HUD,
// recovery system and collision test all need the active cross section.
static inline float dropRim(const Ride *r, float s) {
  if (r->river.open)
    return raceRim(s, -1);
  return r->trail ? trailEdge(r->route, s) : downhillEdge(r->route, s);
}
typedef struct {
  float center, depth;
} Rut;
Rut rainRut(float s);
float rainWater(float s, float x);
float rainTuck(float s);
float ridgeTuck(const Ride *r, float s);
void startTrap(Ride *r, int id);
bool cleanTrap(const Ride *r);
bool trailFlipWindow(const Ride *r);
bool canBrakeTap(const Ride *r);
bool canLetGo(const Ride *r);
bool canCatch(const Ride *r);
bool startTrailFlip(Ride *r, float steer);
bool canChallenge(const Ride *r);
bool challenge(Ride *r);
int sprintStart(int route, int number);
void startSprint(Ride *r, int number);
int sprintTime(const Ride *r);
int sprintMedal(int ticks, int goal);
int sprintSteer(const Ride *r);
int cupFinish(int route, int rider);
int cupPlace(int route, int ticks);
int cupPoints(int place);
int cupMove(const Ride *r, int id);
int copyTotal(int route);
int copyMove(int route, int attempt);
Standings standings(const unsigned times[ROUTES]);
