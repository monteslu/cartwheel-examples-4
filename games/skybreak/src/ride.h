#pragma once
#include <stdbool.h>
enum { CLOUDSPIRE, NARROWS, VERTIGO, TIDEFALL, CATHEDRAL, ICEFALL, ROUTES };
enum { SELECT, RACING, FIRST, SECOND, FALL };
enum { CARVE, AIR, SPIN, PUMP, GATE, SPIN_PUMP, MANUAL, WHIP, WHIP_PUMP, DRIFT };
typedef struct {
  int route, phase, tick, gates, chain, notice, result, marker, fallTicks, cleared, missedGap;
  int practice, spin, spinStart, tricks, landing;
  int freeride, points, combo, lastMove, award, showAward, expires;
  int pumpReady, pumped, carves, bankTicks, bankSector;
  int pulling, manualTicks, manualSector, manuals, setDown, overBalance;
  int whips, whipNotice, sideways;
  int driftTicks, driftCatch, driftSector, drifts, driftBoost;
  float lockedDistance, drift, kick, peakKick;
  float frontLift, manualDistance;
  float bankHeight, bankRoll, compression, forkVelocity;
  float rivalSpeed, rivalCrank, crank, takeoff, s, speed, rival, x, slide, lean, height, lift;
} Ride;
int length(int route);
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
float rivalAir(int route, float s);
float gap(int route, int index);
float jumpWindow(float speed, float half);
bool jumpOverGap(const Ride *r);
bool voidAt(int route, float s);
float gate(int route, int i);
void reset(Ride *r, int route, bool racing);
void pump(Ride *r);
void advance(Ride *r, float steer, bool pedal, bool brake, bool jump);
