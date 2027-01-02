// Replay selection sees both ends of the circular history and a separate
// copy of the live ride. The crash pose must never become a camera target.
#include "../games/skybreak/src/ride.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { HISTORY = 361 };
typedef struct {
  Ride bike;
} Frame;
static Frame history[HISTORY];
static int oldest;
static Ride liveBike;
static int replayEnd(void) { return liveBike.tick - (liveBike.phase == FALL); }
#include "../games/skybreak/src/reel.inc"

static void expect(int tick, const char *name) {
  Cut c = bestMoment();
  assert(!strcmp(name, c.name) && c.tick == tick);
  assert(reelFrame(c.tick)->tick == tick);
}
static Ride *at(int t) { return &history[t % HISTORY].bike; }
static void resetFilm(int tick, int span) {
  oldest = tick - span;
  for (int t = oldest; t < tick; t++)
    *at(t) = (Ride){.tick = t, .phase = RACING};
  liveBike = (Ride){.tick = tick, .phase = RACING};
}
int main(void) {
  resetFilm(1104, 2);
  expect(1102, "RIDE");
  resetFilm(1104, HISTORY);
  expect(1056, "RIDE");
  at(781)->passes = 1;
  expect(781, "PASS");
  for (int t = 819; t < 852; t++)
    at(t)->transfer.flight = 1;
  for (int t = 852; t < 862; t++)
    at(t)->transfer.roll = t - 851;
  at(862)->transfer.runs = 1;
  expect(835, "TRANSFER");
  for (int t = 890; t < 939; t++)
    at(t)->height = 1 - (t - 914) * (t - 914) * .0016f;
  at(939)->flips = 1;
  at(1032)->manuals = 1;
  expect(914, "BACKFLIP");
  for (int t = 1075; t < 1104; t++)
    at(t)->skim.wet = t < 1083 ? t - 1074 : 8;
  liveBike.skim = (Skim){.state = FORD_SCORED, .wet = 8};
  expect(1079, "STREAM SKIM");
  liveBike.phase = FALL;
  expect(914, "BACKFLIP");
  oldest = 1045;
  expect(1055, "RIDE");
  // Crossing begins before the oldest frame. Always choose a retained tick.
  oldest = 1097;
  liveBike.phase = RACING;
  Cut clip = bestMoment();
  assert(clip.tick >= oldest && clip.tick <= replayEnd());
  resetFilm(1604, HISTORY);
  for (int t = 1500; t < 1604; ++t) {
    at(t)->height = t < 1532 ? (t - 1499) * .04f : (1604 - t) * .016f;
    if (t >= 1546 && t <= 1574)
      at(t)->hands.reach = 1;
  }
  expect(1531, "AIR");
  liveBike.hands.landed = 1;
  expect(1560, "NO HANDER");
  oldest = 1566;
  expect(1570, "NO HANDER");
  oldest = 1580;
  expect(1580, "AIR");
  puts("Replay passed short starts, a full history, transfers, tricks, a water crossing and a crash.");
}
