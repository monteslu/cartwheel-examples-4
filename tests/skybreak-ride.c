#include "../games/skybreak/src/ride.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../games/skybreak/src/ghost.inc"
#include "../games/skybreak/src/opening.inc"
#include "skybreak-tyres.inc"

static void checkOpening(void) {
  Ride actor;
  for (int take = 0; take < 2; ++take) {
    reset(&actor, CROWNLINE, false);
    firstJump();
    float last = 0;
    for (int frame = 0; frame < 720; ++frame) {
      openingPose(&actor, frame);
      assert(!actor.tick && !actor.river.active && actor.phase == SELECT);
      assert(openingA.phase == RACING && actor.height >= 0);
      if (frame <= 10 || frame >= 300) assert(!actor.height && !actor.bike.airTicks);
      assert(actor.s >= last && (!frame || actor.s - last < .2f));
      if (frame == 130) assert(actor.height > 6 && actor.kick < -.7f && actor.bike.airTicks);
      if (frame > 360) assert(actor.s == last && fabsf(actor.kick) < .05f);
      last = actor.s;
    }
  }
}

static RecordBook records;
static Recording current;
static struct { float x, height, s; } actual[12001];
static int gateTime[64];

static void savePoint(const Ride *bike) {
  if (bike->tick == 1)
    current = (Recording){0};
  recordCrossing(&current, bike);
  actual[bike->tick].x = bike->x;
  actual[bike->tick].height = bike->height;
  actual[bike->tick].s = bike->s;
  if (bike->splitTick == bike->tick)
    gateTime[bike->marker - 1] = bike->tick;
}

static void checkGhost(Ride end, RecordBook *book) {
  assert(offsetof(RecordBook, sprints) == 5100 && sizeof(RecordBook) <= 6144);
  assert(current.count == length(end.route) / STEP_M);
  int k = end.route;
  GhostLap lap = {0};
  assert(!readLap(&lap, book, k));
  Ride invalid = end;
  invalid.practice = 1;
  assert(!storeRace(book, &current, &invalid));
  invalid = end;
  invalid.phase = SECOND;
  assert(!storeRace(book, &current, &invalid));
  assert(storeRace(book, &current, &end));
  assert(readLap(&lap, book, k));
  assert(lap.finish == end.tick);
  assert(!storeRace(book, &current, &end));
  assert(raceDelta(&lap, &end) == 0);
  float last = -1, xError = 0, sError = 0, hError = 0;
  for (int t = 0; t <= end.tick; ++t) {
    GhostPose p = ghostAt(&lap, t);
    assert(p.s > last && p.height >= 0 && p.height < 1);
    last = p.s;
    xError += fabsf(actual[t].x - p.x);
    sError += fabsf(actual[t].s - p.s);
    hError += fabsf(actual[t].height - p.height);
  }
  assert(last == length(k));
  assert(xError < end.tick * .055f && sError < end.tick * .28f && hError < end.tick * .05f);
  for (int i = 1; i < length(k) / 45; ++i) {
    end.phase = RACING;
    end.s = 45 * i;
    end.marker = i + 1;
    end.notice = 51;
    end.splitTick = gateTime[i];
    assert(raceDelta(&lap, &end) == 0);
    end.splitTick += 30;
    assert(raceDelta(&lap, &end) == .5f);
  }
  RecordBook broken = *book;
  broken.lines[firstSample(k)] = 0;
  assert(!readLap(&lap, &broken, k) && !lap.count);
}

// Without steering, Flow takes the rider down the mountain. The green
// targets reward actively steering and must all remain reachable, even
// with the speed bonus from a perfect streak on the narrowest courses.
static void checkFlow(int route, int output) {
  int count = length(route) / 45 - 1, jumps = 0;
  for (int i = 1; i <= count; ++i) {
    float span = gap(route, i);
    if (span) {
      assert(fabsf(gate(route, i)) < edge(route, i * 45 - span));
      assert(fabsf(gate(route, i)) < edge(route, i * 45 + span));
      jumps++;
    }
  }
  Ride coast;
  reset(&coast, route, true);
  coast.flow = true;
  while (coast.phase == RACING && coast.tick < 11000) {
    assert(coast.rival > coast.s && coast.rival - coast.s < 8);
    advance(&coast, 0, true, false, false);
  }
  assert(coast.phase == FIRST && coast.autoJumps == jumps && coast.cleared == jumps);
  assert(coast.centres < count && !coast.points && coast.longest < count);
  Ride line;
  reset(&line, route, true);
  line.flow = true;
  while (line.phase == RACING && line.tick < 11000) {
    float distance = 45 * line.marker - line.s;
    float weight = fminf(1, fmaxf(0, (23 - distance) / 14));
    float target = line.marker > count ? 0 : gate(route, line.marker) * weight;
    float err = target - line.x - .19f * line.slide;
    int steer = (err > .065f) - (err < -.065f);
    if (output)
      putchar("L.R"[steer + 1]);
    advance(&line, steer, true, false, false);
  }
  if (output)
    putchar('\n');
  assert(line.phase == FIRST && line.cleared == jumps && line.tick < coast.tick);
  assert(line.centres == count && line.gates == count && line.longest == count && line.streak == count);
  Ride early;
  reset(&early, route, true);
  early.flow = true;
  while (early.phase == RACING && early.s < 32)
    advance(&early, 0, true, false, false);
  advance(&early, 0, true, false, true);
  assert(early.queued && !early.height);
  while (early.phase == RACING && early.s < 60)
    advance(&early, 0, true, false, false);
  assert(early.phase == RACING && early.cleared == 1 && !early.autoJumps && !early.queued);
  // Holding away from the hill deliberately overrides the assist.
  Ride fall;
  reset(&fall, route, true);
  fall.flow = true;
  for (int i = 0; i < 120; ++i)
    advance(&fall, -bankSide(route), true, false, false);
  assert(fall.phase == FALL && !fall.missedGap);
}

// Every one of the 64 combinations must be reachable with digital
// steering. No jumps are removed. Saving the outer line has a real
// time advantage, even when compared with a clean run down the middle.
static int choices(int mask, int output, int mode) {
  Ride r;
  reset(&r, CROWNLINE, true);
  r.freeride = mode == FREERIDE_MODE;
  int forks = 0, count = 0;
  int take[34] = {0};
  for (int i = 1; i < 32; i++) {
    float x = outsideGate(CROWNLINE, i);
    if (!x)
      continue;
    assert(x < gate(CROWNLINE, i) - 2.2f && !gap(CROWNLINE, i));
    assert(-x + .76f < downhillEdge(CROWNLINE, i * 45));
    take[i] = (mask >> forks++) & 1;
    count += take[i];
  }
  assert(forks == 6);
  while (r.phase == RACING && r.tick < 5200) {
    int i = r.marker;
    float left = 45 * i - r.s;
    float aim = gate(CROWNLINE, i) * fmaxf(0, 1 - fmaxf(0, left - 3) / 16);
    if (take[i] || take[i - 1]) {
      float ahead = outsideLine(CROWNLINE, r.s + .24f * r.speed);
      if (ahead < -.06f || outsideLine(CROWNLINE, r.s) < -.08f)
        aim = ahead;
    }
    float err = aim - r.x - .21f * r.slide;
    int steering = (err > .09f) - (err < -.09f);
    bool jump = left < 6 && left > 5 && !r.height;
    if (output)
      putchar("L.Rl_r"[steering + 1 + 3 * jump]);
    advance(&r, steering, true, false, jump);
    if (mode == RACE_MODE)
      savePoint(&r);
  }
  if (output)
    putchar(10);
  assert(r.phase == FIRST && r.cleared == 14 && r.gates == 31 && r.outsideGates == count);
  if (mode == RACE_MODE) {
    RecordBook privateBook = {0};
    checkGhost(r, &privateBook);
  }
  return mode == FREERIDE_MODE ? r.points : r.tick;
}

#include "skybreak-cup.inc"
#include "skybreak-sprints.inc"

#include "skybreak-flips.inc"
#include "skybreak-copycat.inc"
#include "skybreak-trail.inc"
#include "skybreak-direct.inc"
#include "skybreak-breakaway.inc"
#include "skybreak-balance.inc"
#include "skybreak-slide.inc"
#include "skybreak-sweep.inc"
#include "skybreak-berm.inc"
#include "skybreak-transfer.inc"
#include "skybreak-skim.inc"
#include "skybreak-river-run.inc"
#include "skybreak-speed-trap.inc"
#include "skybreak-rain.inc"
#include "skybreak-open-ridge.inc"
#include "../games/skybreak/src/pursuit.inc"
#include "skybreak-pursuit.inc"
#include "skybreak-braketap.inc"
#include "skybreak-no-hander.inc"
#include "skybreak-enduro.inc"
#include "skybreak-four-cross.inc"
#include "skybreak-meadows.inc"
#include "skybreak-joker.inc"
#include "../games/skybreak/src/showdown.inc"
#include "skybreak-showdown.inc"
#include "skybreak-edge.inc"
#include "skybreak-notches.inc"
#include "skybreak-bigair.inc"
#include "skybreak-tucks.inc"

int main(int argc, char **argv) {
  checkOpening();
  checkTyres();
  if (argc == 2 && !strcmp(argv[1], "--no-hander")) {
    checkCatches(true);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--joker")) {
    checkJoker(true);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--four-cross")) {
    checkFourCross(true);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--enduro")) {
    checkEnduro(true);
    return 0;
  }
  if (argc == 2 && (!strcmp(argv[1], "--open-ridge") || !strcmp(argv[1], "--bowl"))) {
    bool upper = !strcmp(argv[1], "--bowl");
    downhill(upper, false, true, true, true);
    downhill(upper, true, true, true, true);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--brake-tap")) {
    checkTaps(true);
    return 0;
  }
  if (argc == 2 && !strcmp(argv[1], "--pursuit")) {
    checkPursuit(true);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--sweep")) {
    checkSweep();
    return 0;
  }
  if (argc == 1) {
    checkCup(0);
    checkSprints(0);
    checkFlips();
    checkCopycat();
    checkTrail();
    checkDirect();
    checkBreakaway();
    checkBalance();
    checkSlides();
    checkSweep();
    checkBerm();
    checkTransfers();
    checkSkim();
    checkRiver();
    checkWire();
    checkTraps();
    checkRain();
    checkOpenRidge();
    checkPursuit(false);
    checkTaps(false);
    checkCatches(false);
    checkEnduro(false);
    checkFourCross(false);
    checkMeadows();
    checkJoker(false);
    checkShowdown();
    checkEdge();
    checkNotches();
    checkBigAir();
    checkTucks();
    flipLine(false);
  }
  if (argc > 1 && !strcmp(argv[1], "--direct")) {
    directDescent(CROWNLINE, true);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--copycat")) {
    for (int k = 0; k < ROUTES; k++)
      copyLine(k, DOUBLE, true);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--flips")) {
    flipLine(true);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--sprints")) {
    checkSprints(1);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--cup-coast")) {
    cupRun(CLOUDSPIRE, 0, 1);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--cup")) {
    checkCup(1);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "--outside")) {
    int mask = argc > 2 ? atoi(argv[2]) : 63;
    assert(mask >= 0 && mask < 64);
    choices(mask, 1, RACE_MODE);
    return 0;
  }
  if (argc == 1) {
    int best = choices(63, 0, RACE_MODE);
    int centre = choices(0, 0, RACE_MODE);
    for (int i = 1; i < 63; i++) {
      int ticks = choices(i, 0, RACE_MODE);
      assert(ticks > best && ticks < centre);
    }
    int points = choices(63, 0, FREERIDE_MODE);
    assert(points > choices(0, 0, FREERIDE_MODE));
    printf("Crownline lines 64/64, centre %d, outside %d, points %d\n", centre, best, points);
  }

  int used[MODES * ROUTES] = {0};
  for (int k = 0; k < ROUTES; ++k)
    for (int m = 0; m < MODES; ++m) {
      int index = recordIndex(k, m);
      assert(index >= 0 && index < MODES * ROUTES && !used[index]);
      assert(k >= 6 || index == m * 6 + k);
      used[index] = 1;
    }
  int flowTape = argc > 1 && !strcmp(argv[1], "--flow");
  for(int k=0;k<ROUTES;k++)
    checkFlow(k, flowTape && k == (argc > 2 ? argv[2][0] - '0' : CLOUDSPIRE));
  if (flowTape)
    return 0;
  Ride tuck, soloTuck, upright;
  reset(&upright, CLOUDSPIRE, true);
  tuck = upright;
  tuck.crouch = 1;
  soloTuck = tuck;
  soloTuck.freeride = 1;
  for (int i = 1; i <= 108; ++i) {
    advance(&tuck, 0, true, false, false);
    advance(&soloTuck, 0, true, false, false);
    advance(&upright, 0, true, false, false);
    if (fabsf(tuck.rival - tuck.s) < 1)
      assert(fabsf(riderLine(&tuck, tuck.rival, tuck.s) - tuck.x) > 1);
    if (i == 62) {
      assert(tuck.draft > .65f && tuck.tuck > .9f);
      assert(!soloTuck.draft && !upright.draft && tuck.speed > soloTuck.speed && soloTuck.speed > upright.speed);
      Ride stop = tuck;
      advance(&stop, 0, false, true, false);
      assert(stop.draft == 0 && stop.tuck < tuck.tuck);
    }
  }
  assert(tuck.passes == 1 && tuck.s > tuck.rival && upright.s < upright.rival);
  assert(!soloTuck.passes && !upright.passes);
  for (int mode = 0; mode <= 1; ++mode) {
    for (int side = -1; side <= 1; side += 2) {
      Ride slip;
      reset(&slip, CLOUDSPIRE, true);
      slip.freeride = mode;
      for (int i = 0; i < 61; ++i) advance(&slip, 0, true, false, false);
      for (int i = 0; i < 15; ++i) advance(&slip, side, false, true, false);
      assert(slip.driftCatch && side * slip.drift > .8f);
      Ride late = slip, jumpOut = slip, repeat = slip;
      repeat.driftSector = repeat.marker;
      advance(&repeat, -side, true, false, false);
      assert(!repeat.drifts && !repeat.points);
      advance(&jumpOut, -side, true, false, true);
      assert(!jumpOut.drifts && !jumpOut.drift && !jumpOut.driftCatch);
      for (int i = 0; i < 14; ++i) advance(&late, 0, true, false, false);
      advance(&late, -side, true, false, false);
      assert(!late.drifts && !late.driftCatch);
      float before = slip.speed;
      advance(&slip, -side, true, false, false);
      assert(slip.drifts == 1 && slip.driftBoost && slip.speed > before + 4);
      assert(slip.points == mode * 300);
    }
    Ride lift;
    reset(&lift, CLOUDSPIRE, true);
    lift.freeride = mode;
    lift.pulling = 1;
    for (int i = 0; i < 48; ++i) advance(&lift, 0, true, false, false);
    assert(lift.frontLift > .7f && lift.manualTicks > 22);
    Ride brake = lift, jump = lift, drop = lift;
    lift.pulling = 0;
    for (int i = 0; i < 25; ++i) {
      advance(&lift, 0, true, false, false);
      advance(&brake, 0, true, true, false);
      advance(&jump, 0, true, false, !i);
      advance(&drop, 0, true, false, false);
    }
    assert(lift.manuals == 1 && lift.frontLift == 0 && lift.setDown);
    assert(mode ? lift.points > 150 : !lift.points);
    assert(!brake.manuals && !jump.manuals && drop.overBalance && !drop.manuals);
    lift.pulling = 1;
    for (int i = 0; i < 48; ++i) advance(&lift, 0, true, false, false);
    lift.pulling = 0;
    for (int i = 0; i < 24; ++i) advance(&lift, 0, true, false, false);
    assert(lift.manuals == 1 && lift.phase == RACING);
  }
  // The turn below the opening plunge should hide the river, then reveal
  // it as both bikes leave the crest. Keep the original finish altitude.
  assert(elevation(VERTIGO, 0) == 0);
  assert(elevation(VERTIGO, 33) < elevation(VERTIGO, 44) - 8);
  assert(elevation(VERTIGO, 74) < elevation(VERTIGO, 44) - 90);
  assert(fabsf(elevation(VERTIGO, length(VERTIGO)) + 10800) < .1f);
  // Steer up the bank and let go. Check the exposed side separately
  // on every route, including the two with a left-hand bank.
  for (int k = 0; k < ROUTES; k++) {
    int side = (k == NARROWS || k == ICEFALL) ? -1 : 1;
    // Test the leading edge of the HUD window at every washout.
    for (int i = 1; i * 45 < length(k); i++) {
      float half = gap(k, i);
      if (!half) continue;
      for (int speed = 12; speed <= 30; speed += 3) {
        Ride bike;
        reset(&bike, k, true);
        bike.marker = i;
        bike.speed = speed;
        bike.s = i * 45 - half - jumpWindow(speed, half);
        advance(&bike, 0, true, false, true);
        assert(jumpOverGap(&bike));
        while (bike.height && bike.phase == RACING) advance(&bike, 0, true, false, false);
        assert(bike.phase == RACING && bike.s >= i * 45 + half);
        bike.takeoff = i * 45 + half;
        assert(!jumpOverGap(&bike));
      }
    }
    Ride hit;
    reset(&hit, k, true);
    for (int n = 0; n < 70; n++) advance(&hit, side, true, false, false);
    assert(hit.phase == RACING && hit.bankHeight > .4f && side * hit.x > 1.9f);
    assert(hit.bankRoll * side > .35f);
    float top = hit.bankHeight;
    Ride turn = hit;
    for (int n = 0; n < 20; n++) advance(&turn, -side, true, false, false);
    assert(turn.phase == RACING && turn.bankHeight < top * .25f);
    assert(turn.slide * side < 0 && turn.s > hit.s);
    for (int n = 0; n < 60; n++) advance(&hit, 0, true, false, false);
    assert(hit.phase == RACING && hit.bankHeight < top * .35f);
    // Recover the line with the normal steering and clear the first ravine.
    while (hit.phase == RACING && hit.tick < 360 && !hit.cleared)
      demoStep(&hit);
    assert(hit.phase == RACING && hit.cleared == 1);
    reset(&hit, k, true);
    hit.x = -side * edge(k, 0);
    hit.slide = -side * 4;
    advance(&hit, -side, true, false, false);
    assert(hit.phase == FALL);
  }
  for (int k = 0; k < ROUTES; ++k) {
    for (int cup = 0; cup <= 1; ++cup) {
      Ride demo;
      reset(&demo, k, true);
      if (cup) startCup(&demo);
      for (int n = 0; n < 1080; ++n) demoStep(&demo);
      assert(demo.phase == RACING && demo.cleared >= 3 && demo.gates >= 7);
    }
  }
  // Proportional input and suspension recovery are deterministic at 60 Hz.
  Ride soft, hard;
  reset(&soft, CLOUDSPIRE, true);
  reset(&hard, CLOUDSPIRE, true);
  for (int i = 0; i < 8; ++i) {
    advance(&soft, .25f, true, false, false);
    advance(&hard, 1, true, false, false);
  }
  assert(soft.x < hard.x && fabsf(4 * soft.lean - hard.lean) < .001f);
  advance(&soft, 0, false, true, false);
  assert(soft.compression > 0);
  for (int i = 0; i < 25; ++i)
    advance(&soft, 0, false, false, i == 0);
  assert(soft.height > 0 && soft.compression < 0);
  while (soft.height > 0 && soft.phase == RACING)
    advance(&soft, 0, false, false, false);
  assert(soft.compression > 0);
  for (int i = 0; i < 32; ++i)
    advance(&soft, 0, false, false, false);
  assert(soft.phase == RACING && fabsf(soft.compression) < .002f);
  // Feet stop driving the cranks when coasting, braking or jumping.
  Ride bike;
  reset(&bike, CLOUDSPIRE, true);
  advance(&bike, 0, true, false, false);
  float phase = bike.crank;
  assert(phase > 0);
  advance(&bike, 0, false, false, false);
  advance(&bike, 0, true, true, false);
  advance(&bike, 0, true, false, true);
  assert(bike.crank == phase && bike.height > 0);
  reset(&bike, ICEFALL, true);
  assert(bike.crank == 0);
  // Ride the same gap four ways. Only an early second tap followed by
  // a centred landing should earn the extra burst.
  for (int mode = 0; mode < 4; mode++) {
    Ride rider;
    reset(&rider, CLOUDSPIRE, true);
    for (int tick = 0; tick < 213; tick++) {
      bool spin = mode == 1 || mode == 2;
      bool jump = tick == 162 || (spin && tick == 171) || (mode == 3 && tick == 190);
      int steer = mode != 2 && tick >= 125 && tick < 136 ? -1 : 0;
      float crank = rider.rivalCrank;
      advance(&rider, steer, true, false, jump);
      if (fabsf(rider.rival - 45) <= 5.5f)
        assert(rider.rivalCrank == crank);
      if (rider.rival > 54 || rider.rival < 36)
        assert(rider.rivalCrank > crank);
      if (tick == 175) {
        // Keep the rival airborne just ahead of a pedalling rider at the lip.
        float lead = courseRun(CLOUDSPIRE, rider.rival) - courseRun(CLOUDSPIRE, rider.s);
        assert(lead > 5 && lead < 12 && fabsf(rider.rival - 45) < 3);
      }
    }
    assert(rider.phase == RACING && rider.cleared == 1);
    assert(rider.tricks == (mode == 1) && !!rider.landing == (mode == 1));
    assert(!rider.spin);
  }
  // Both directions of a whip, a short flick below threshold, a skid,
  // and a pumped landing. A spin must not be awarded on top.
  for (int side = -1; side <= 1; side += 2)
    for (int scenario = 0; scenario < 4; ++scenario) {
      Ride r;
      reset(&r, CLOUDSPIRE, true);
      r.freeride = 1;
      for (int tick=0; tick<213; ++tick) {
        bool kick = tick >= 165 && tick < (scenario == 1 ? 205 : scenario == 2 ? 169 : 181);
        if (tick == 190 && scenario == 3) pump(&r);
        advance(&r, kick ? side : tick >= 125 && tick < 136 ? -1 : 0, true, kick, tick==162 || tick==173);
      }
      assert(r.phase==RACING && r.cleared==1 && !r.tricks && !r.spin);
      assert(!!r.sideways == (scenario==1));
      if (scenario==1) assert(!r.combo && r.points==100);
      if (scenario==2) assert(!r.whips && r.points==400);
      if (scenario==0 || scenario==3) {
        assert(r.whips==1 && r.points==(scenario==3 ? 1700 : 1300));
        assert(r.whipNotice && !r.peakKick && fabsf(r.kick)<.02f);
      }
    }
  // A pump before the apex should not count. Work on the trail itself
  // cannot award jump points, and the combo cannot keep growing forever.
  for (int late = 0; late < 2; late++) {
    Ride rider;
    reset(&rider, CLOUDSPIRE, true);
    rider.freeride = 1;
    for (int tick = 0; tick < 213; tick++) {
      if (tick == (late ? 190 : 175)) pump(&rider);
      advance(&rider, tick >= 125 && tick < 136 ? -1 : 0, true, false, tick == 162 || tick == 171);
    }
    assert(rider.combo == 2 && rider.points == (late ? 1500 : 1100));
    assert(!!rider.pumped == late && !rider.pumpReady);
    rider.expires = 1;
    advance(&rider, 0, true, false, false);
    assert(rider.combo == 0);
  }
  Ride solo;
  reset(&solo, CLOUDSPIRE, true);
  solo.freeride = 1;
  for (int tick=0; tick<67; tick++) {
    if (tick==25) pump(&solo);
    advance(&solo,0,true,false,tick==0);
  }
  assert(!solo.points && !solo.pumped && !solo.pumpReady);
  for(int pass=0;pass<2;pass++){
    solo.x=2.5f;
    advance(&solo,0,true,false,false);
    solo.x=0;
    advance(&solo,0,true,false,false);
  }
  assert(solo.carves==1 && solo.points==250);
  int replay = argc > 2 ? argv[2][0] - '0' : 0;
  for (int k = 0; k < ROUTES; k++) {
    Ride r;
    const int drop[] = {2700, 5400, 10800, 3600, 5940, 9900, 1260};
    assert(lroundf(elevation(k, 0) - elevation(k, length(k))) == drop[k]);
    // A slow hop at the red line must run out of airtime inside the gap.
    reset(&r, k, true);
    r.s = 42.9f;
    r.speed = 3;
    advance(&r, 0, false, false, true);
    for (int tick = 0; tick < 48; tick++)
      advance(&r, 0, false, false, false);
    assert(r.phase == FALL && r.missedGap && !r.cleared);
    reset(&r, k, true);
    assert(!r.missedGap && !r.fallTicks && r.phase == RACING);
    assert(!voidAt(k, 43) && voidAt(k, 43.1f) && !voidAt(k, 47));
    if (k == CLOUDSPIRE) assert(elevation(k,42) > elevation(k,36) + 3);
    if (k == CROWNLINE) {
      // The first rider crests the hollow in view of the pack. Keep
      // both reversals and the climb before the first washout.
      float middle = courseHeading(k, 26);
      assert(courseHeading(k, 10) - middle > .77f);
      assert(courseHeading(k, 40) - middle > .49f);
      assert(elevation(k, 43) > elevation(k, 29) + 5);
    }
    float steepest = 0, turns = 0;
    for (int i = 0; i < length(k); i++) {
      float grade = elevation(k, i) - elevation(k, i + 1);
      steepest = fmaxf(steepest, grade);
      float bend = fabsf(courseHeading(k, i + 1) - courseHeading(k, i));
      // Preserve room at the inner edge and keep the line winding even on steep pitches.
      assert(courseRun(k, i + 1) - courseRun(k, i) > edge(k, i) * bend);
      turns += bend;
      if (i % 90 == 89) {
        assert(turns > 1.5f);
        turns = 0;
      }
      assert(edge(k, i) > fabsf(gate(k, i / 45)) || i % 45 != 0);
    }
    assert(steepest > 4.2f);

    for (int test = 0; test < 4; test++) {
      reset(&r, k, true);
      Ride saved = {0};
      int checkpoints = 0;
      while (r.phase == RACING && r.tick < 12000) {
        float d = 45 * r.marker - r.s;
        float aim = gate(k, r.marker) * fmaxf(0, 1 - fmaxf(0, d - 3) / 16);
        if (k % 3 == 2)
          aim *= .62f;
        float err = aim - r.x - .21f * r.slide;
        int steer = test == 0 ? 0 : test == 1 ? -1 : test == 2 ? 0 : (err > .09f) - (err < -.09f);
        if (argc > 1 && k == replay && test == 3)
          putchar("L.Rl_r"[steer + 1 + 3 * (d < 6 && d > 5)]);
        float before = r.rival;
        advance(&r, steer, test != 2, false, test == 3 && d < 6 && d > 5 && r.height == 0);
        if (test == 3)
          savePoint(&r);
        int last = saved.tick;
        saveCheckpoint(&saved, &r);
        if (saved.tick != last) {
          checkpoints++;
          assert(saved.tick == r.tick && saved.practice && !r.practice);
          assert(!saved.height && !voidAt(k, saved.s) && saved.phase == RACING);
          assert(saved.rival == r.rival && saved.cleared == r.cleared);
          // The restored bike must stay upright with the stick centred
          // while the player gets their bearings.
          Ride coast = saved;
          for (int t = 0; t < 20; t++)
            advance(&coast, 0, true, false, false);
          assert(coast.phase == RACING);
        }
        assert(r.rival > before && r.rival - before < .5f);
        if (test == 3 && k == VERTIGO && r.tick == 178) {
          assert(r.rival > r.s && r.rival - r.s < 6);
          assert(fabsf(rivalAir(k, r.rival)) < .6f);
        }
        if (test == 3 && k == CLOUDSPIRE) {
          // A clean run chases through the meadow and takes the lead
          // after the second takeoff, well before the third jump.
          if (r.tick == 300 || r.tick == 480)
            assert(r.rival > r.s && r.rival - r.s < 7);
          if (r.tick == 690)
            assert(r.rival < r.s && r.s - r.rival < 8);
        }
      }
      if (argc > 1 && k == replay && test == 3)
        putchar(10);
      if (test == 3)
        checkGhost(r, &records);
      if (test == 3)
        assert(checkpoints >= length(k) / 45 - 1);
      if (test == 0 || test == 2)
        assert(r.missedGap && !r.cleared);
      if (test == 3)
        assert(r.cleared == ((int[]){8, 16, 30, 11, 16, 25, 14})[k]);
      if (test == 1)
        assert(r.phase == FALL);
      else if (test == 3)
        assert(r.phase == FIRST);
      else
        assert(r.phase == FALL || r.phase == SECOND);
      if (test == 3)
        assert(r.gates == length(k) / 45 - 1);
      if (argc == 1)
        printf("%d %d phase %d tick %d s %.1f gates %d\n", k, test, r.phase, r.tick, r.s, r.gates);
    }
  }
  for (int k = 0; k < ROUTES; ++k) {
    GhostLap saved;
    assert(readLap(&saved, &records, k));
    assert(saved.finish == records.best[recordIndex(k, RACE_MODE)]);
  }
}
