#include "race.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "foreshore-shield.inc"

// Exercise both the free, fast line and games where the player tries
// to push directly into the rider's path. Inspect individual samples
// so an overlap followed by a compensating jump cannot slip through.
static int pursuitTick(const Race *r, const Race *before) {
  float ds = r->rival - r->s, dx = r->rivalX - r->x;
  assert(hypotf(ds, dx) >= .839f);
  assert(fabsf(r->rivalX - before->rivalX) <= .0841f);
  assert(fabsf(r->blue.vx - 60 * (r->rivalX - before->rivalX)) < .0001f);
  assert(fabsf(r->blue.lean - before->blue.lean) < .229f);
  assert(fabsf(r->blue.tuck - before->blue.tuck) < .109f);
  assert(fabsf(r->blue.slide * r->blue.hand - before->blue.slide * before->blue.hand) < .098f);
  assert(fabsf(r->plant - before->plant) < .092f);
  assert(fabsf(r->blue.yaw) < .40f);
  assert(r->blue.rolling > before->blue.rolling);
  for (int i = 0; i < CARS && motorRoad(r); i++)
    if (fabsf(traffic(i, r->ticks) - r->rival) < 2.382f)
      assert(fabsf(r->rivalX - lane(i)) > 1.37f);
  if (fabsf(ds) >= 1.13f)
    return 0;
  assert(fabsf(dx) > .714f);
  if (fabsf(before->rival - before->s) < 1.13f)
    assert(dx * (before->rivalX - before->x) > 0);
  return fabsf(dx) < 1.35f;
}
// Both the six-tick winning trace and the more aggressive test riders
// follow the same traffic rules. The latter add jitter and try to cross
// the rival's chosen line as soon as there's room.
static float raceAim(const Race *r, float aim, float jitter, bool stick, bool *slide) {
  bool pro = r->mode == PRO;
  for (int i = 0; i < CARS && r->mode != HIGH_PASS; i++) {
    float d = traffic(i, r->ticks) - r->s;
    if (d > -9 && d < 50 && lane(i) > 0)
      aim = pro ? -1.1f : -1.4f;
    if (d > -9 && d < 31)
      aim = -.23f * lane(i);
  }
  float bend = curve(r->s + r->speed * .09f) * r->speed * r->speed;
  float turn = bend * (pro ? 1 : .745f) + 6 * (aim + jitter - r->x) - 2.2f * r->vx;
  *slide = fabsf(bend) > (pro ? 13 : 9) && r->speed > 23;
  return stick ? fminf(1, fmaxf(-1, turn / 8)) : turn > 2 ? 1 : turn < -2 ? -1 : 0;
}
static void boxIn(void) {
  uint32_t seed = 1006;
  int near = 0;
  for (int mode = OPEN; mode <= PRO; mode++)
    for (int n = 0; n < 32; n++) {
      Race r;
      raceClass(&r, mode);
      float jitter = 0, target = mode == PRO ? 1.1f : 1.4f;
      bool stick = n & 1;
      while (r.phase == RIDING && r.ticks < 4800) {
        float aim = target;
        if (stick)
          aim = r.rivalX + (r.rivalX > r.x ? .72f : -.72f);
        else if (fabsf(r.rival - r.s) < 11 && r.ticks > 150)
          aim = r.rivalX + (n % 7 - 3) * .27f;
        seed = seed * 1664525u + 1013904223u;
        jitter = .54f * jitter + ((seed >> 8) / 8388608.f - 1) * (stick ? .322f : .781f);
        bool slide;
        float axis = raceAim(&r, aim, jitter, stick, &slide);
        for (int j = 0; j < 6 && r.phase == RIDING; j++) {
          Race before = r;
          ride(&r, axis, true, slide);
          near += pursuitTick(&r, &before);
        }
      }
    }
  assert(near > 5000);
  // Reverse direction while the old slide is still in full view.
  Race r;
  raceClass(&r, CRUISE);
  for (int i = 0; i < 40; i++)
    ride(&r, i < 24 ? 1 : -1, true, i != 30);
  assert(r.side == -1 && fabsf(r.plant) < .18f);
  for (int i = 0; i < 16; i++)
    ride(&r, -1, true, true);
  assert(r.plant < -.89f);
  fprintf(stderr, "64 pursuit lines, %d ticks alongside, slide reversal clear\n", near);
}
// Choose the approach at 10 Hz, hold each decision for six fixed ticks.
// Keep traffic, drafting and the rebound out of a slide in the replay.
static Race run(int mode, bool tuck, bool record) {
  Race r;
  raceClass(&r, mode);
  float target = mode == PRO || mode == SQUALL ? 1.1f : 1.4f;
  int streak = 0;
  int near = 0, taken = 0, lost = 0, left = 0, right = 0;
  bool wake = false, hook = false, cross = false;
  while (r.phase == RIDING && r.ticks < 4800) {
    bool slide;
    int dir = (int)raceAim(&r, target, 0, false, &slide);
    if (record)
      printf("%d %d\n", dir, slide);
    for (int j = 0; j < 6 && r.phase == RIDING; j++) {
      Race before = r;
      ride(&r, dir, tuck, slide);
      near += pursuitTick(&r, &before);
      taken += before.rival >= before.s && r.rival < r.s;
      lost += before.rival <= before.s && r.rival > r.s;
      left += r.blue.slide * r.blue.hand < -.9f;
      right += r.blue.slide * r.blue.hand > .9f;
      if (mode == OPEN && tuck && r.ticks >= 2579 && r.ticks <= 2588) {
        // The old hand pose reached across the player's trailing arm.
        assert(r.blue.tuck > .91f && r.blue.lean < .47f);
      }
      assert(isfinite(r.speed) && r.speed >= 7 && r.speed <= 34);
      assert(r.points >= streak);
      assert(fabsf(r.rivalX) < 3.7f);
      assert(r.tow >= 0 && r.tow <= 1);
      if (r.notice == 75 && r.event == EXIT) {
        assert(r.speed <= r.entry + .06f && r.drift == 0);
        hook = true;
      }
      if (r.event == TOW)
        wake = true;
      if (r.event == OVERTAKE)
        cross = true;
      streak = r.points;
    }
  }
  fprintf(stderr, "mode %d phase %d ticks %d margin %.2f score %d exits %d passes %d streak %d\n", mode,
          r.phase, r.ticks, r.s - r.rival, r.points, r.exits, r.passes, r.streak);
  if (tuck) {
    assert(r.phase == WON && hook && cross);
    assert(near > 160 && taken >= 1 && left > 12 && right > 12);
    if (mode == OPEN)
      assert(taken == 3 && lost == 2);
    if (mode == OPEN)
      assert(wake);
    assert(r.passes >= 4 && r.exits >= 3 && r.streak >= 5);
    assert(r.s - r.rival > 0 && r.s - r.rival < 6);
  } else
    assert(r.phase == BEATEN);
  return r;
}

// Put the board on either side of a car's collision envelope.
// Test the front on impact and the rear bumper crossing once clear.
static void encounter(int car, float gap, bool collision, bool close) {
  Race r;
  start(&r);
  while (traffic(car, r.ticks) > 810)
    r.ticks++;
  r.s = traffic(car, r.ticks) + (collision ? -.3f : 2.21f);
  r.rival = r.s + 18;
  r.x = lane(car) - copysignf(gap, lane(car));
  ride(&r, 0, true, false);
  assert(r.phase == (collision ? TRAFFIC : RIDING));
  for (int i = 0; i < 8; i++)
    ride(&r, 0, true, false);
  assert(r.passes == (int)close);
  assert(r.points == (close ? 225 : 0));
}

static void training(Practice *p, Race *r, int n, float steer, bool tuck, bool slide) {
  for (int k = 0; k < n; k++)
    practiceStep(p, r, steer, tuck, slide);
}
static void coach(void) {
  Race r;
  Practice p;
  practiceStart(&p, &r);
  training(&p, &r, 300, 0, false, false);
  assert(r.ticks == 0 && p.state == WAITING);
  training(&p, &r, 4, 0, true, false);
  training(&p, &r, 280, 0, false, false);
  assert(p.state == RESETTING && p.fault == LOST_WAKE);
  training(&p, &r, 91, 0, false, false);
  training(&p, &r, 108, 0, true, false);
  assert(p.state == PASSED && r.credited);
  training(&p, &r, 69, 0, false, false);
  assert(p.lesson == LESSON_CAR && p.state == WAITING);
  training(&p, &r, 12, -1, false, false);
  training(&p, &r, 202, 0, false, false);
  assert(p.state == RESETTING && p.fault == HIT_CAR);
  training(&p, &r, 85, 0, false, false);
  assert(p.lesson == LESSON_CAR && r.ticks == 896);
  training(&p, &r, 68, -1, false, false);
  training(&p, &r, 167, 0, false, false);
  assert(p.state == PASSED);
  training(&p, &r, 60, 0, false, false);
  assert(p.lesson == LESSON_SLIDE && p.state == WAITING);
  training(&p, &r, 16, 1, true, true);
  training(&p, &r, 1, 1, true, false);
  assert(p.fault == TOO_SOON);
  training(&p, &r, 91, 0, false, false);
  training(&p, &r, 46, 1, true, true);
  training(&p, &r, 1, 1, false, false);
  assert(p.fault == MISSED_TUCK);
  training(&p, &r, 91, 0, false, false);
  training(&p, &r, 144, 1, true, true);
  assert(p.fault == TOO_LATE);
  training(&p, &r, 90, 1, true, true);
  assert(p.neutral && p.state == WAITING);
  training(&p, &r, 2, 0, false, false);
  training(&p, &r, 38, 1, true, true);
  assert(canRelease(&r));
  training(&p, &r, 1, 0, true, false);
  assert(p.state == PASSED && r.exits == 1);
  training(&p, &r, 60, 0, false, false);
  assert(p.state == READY_TO_RACE && r.phase == WON && p.retries == 5);
}
static int gateAim(const Race *r, bool *slide) {
  int m = r->trial.gate;
  float goal = m < GATES ? gates[m].x : 0;
  float bend = curve(r->s + r->speed * .14f) * r->speed * r->speed;
  float correction = 13 * (goal - r->x) - 3 * r->vx + .43f * bend;
  *slide = fabsf(bend) > 16 && r->speed > 24;
  return correction > 1.8f ? 1 : correction < -1.8f ? -1 : 0;
}

static void compareLine(const RunLine *line, bool record) {
  // Ride a slower line under the saved run with continuous steering.
  Race r;
  raceClass(&r, SLALOM);
  int visible = 0;
  float largest = 0, least = 1e8f;
  while (r.phase == RIDING && r.ticks < 4200) {
    bool slide;
    int dir = gateAim(&r, &slide);
    bool tuck = r.ticks >= 54;
    if (record)
      printf("%d %d %d\n", dir, slide, tuck);
    for (int j = 0; j < 6 && r.phase == RIDING; j++) {
      ride(&r, dir, tuck, slide);
      Ghost ghost = followLine(line, r.ticks);
      float gap = ghost.s - r.s;
      if (gap > 1.42f)
        visible++;
      if (r.ticks > 190) {
        largest = fmaxf(largest, gap);
        least = fminf(least, gap);
      }
    }
  }
  fprintf(stderr,
          "pursuit %d ticks, %d centres, %d misses, %d pts, %d exits, %.2f..%.2f m lead, %d visible\n",
          r.trial.clock, r.trial.centres, r.trial.missed, r.points, r.exits, least, largest, visible);
  assert(r.phase == WON && r.trial.gate == GATES && r.ticks > line->ticks);
  assert(r.ticks == 2495 && r.trial.clock == 2495 && r.points == 16000 && r.trial.centres == 14 &&
         r.exits == 2);
  assert(lineDelta(line, &r) == r.trial.clock - line->ticks);
  assert(visible > 1400);
}

static void longRun(void) {
  // Keep riding the shoulder at minimum speed, missing gates. Validate
  // the longest replay, its penalty mask and a retry into the same buffer.
  Race r;
  raceClass(&r, SLALOM);
  RunLine poor = {0};
  startLine(&poor, &r);
  while (r.phase == RIDING && r.ticks < 9800) {
    Race before = r;
    ride(&r, 1, false, true);
    recordLine(&poor, &before, &r);
  }
  assert(r.phase == WON && r.trial.missed >= 14);
  assert(validLine(&poor, r.trial.clock) && lineDelta(&poor, &r) == 0);
  assert(poor.ticks + MISSED_TICKS * r.trial.missed == r.trial.clock);
  assert(followLine(&poor, poor.ticks).s == FINISH);
  int previous = r.trial.clock;
  raceClass(&r, SLALOM);
  startLine(&poor, &r);
  assert(!validLine(&poor, previous) && !poor.missMask && poor.count == 1);
}

static void slalom(bool record, bool chase) {
  assert(medal(0) == NO_MEDAL);
  assert(medal(GOLD_TICKS) == GOLD && medal(GOLD_TICKS + 1) == SILVER);
  assert(medal(SILVER_TICKS) == SILVER && medal(SILVER_TICKS + 1) == BRONZE);
  assert(medal(BRONZE_TICKS) == BRONZE && medal(BRONZE_TICKS + 1) == NO_MEDAL);
  Race r;
  raceClass(&r, SLALOM);
  float gap;
  assert(solo(&r) && coming(&r, &gap) < 0);
  for (int m = 0; m < GATES; m++) {
    const Gate *pole = &gates[m];
    assert(fabsf(pole->x) + pole->clearance + .31f < 3.9f);
    assert(pole->station > r.s && pole->station < FINISH);
    // Position before the timing line and pass it in one tick. A miss
    // must spoil the chain, add one penalty and still let us ride on.
    r.s = pole->station - .011f;
    r.x = pole->x + (m % 3 == 0 ? .08f : m % 3 == 1 ? pole->clearance - .03f : pole->clearance + .03f);
    r.vx = 0;
    ride(&r, 0, true, false);
    assert(r.trial.gate == m + 1);
    assert(r.trial.split[m] == r.ticks + r.trial.missed * MISSED_TICKS);
    assert(r.event == (m % 3 == 0 ? CENTRE : m % 3 == 1 ? THROUGH : WIDE));
    if (m % 3 == 2)
      assert(r.lines == 0 && r.combo == 0);
    ride(&r, 0, true, false);
    assert(r.trial.gate == m + 1 && r.trial.missed == (m + 1) / 3);
  }
  raceClass(&r, SLALOM);
  assert(!r.trial.clock && !r.trial.missed && !r.trial.gate && !r.trial.centres);
  RunLine line = {0};
  assert(!validLine(&line, 2483));
  startLine(&line, &r);
  static Ghost poses[4201];
  while (r.phase == RIDING && r.ticks < 4200) {
    bool slide;
    int dir = gateAim(&r, &slide);
    if (record)
      printf("%d %d\n", dir, slide);
    for (int j = 0; j < 6 && r.phase == RIDING; j++) {
      Race before = r;
      ride(&r, dir, true, slide);
      recordLine(&line, &before, &r);
      assert(r.phase == WON || !validLine(&line, r.trial.clock));
      poses[r.ticks] = (Ghost){r.s, r.x, r.lean, r.tuck, r.plant, r.rolling, r.airBrake, r.glance};
    }
  }
  assert(validLine(&line, r.trial.clock));
  assert(!validLine(&line, r.trial.clock + 1));
  assert(followLine(&line, 0).s == 0 && followLine(&line, 9999).s == FINISH);
  float peak[6] = {0};
  for (int i = 1; i < r.ticks; i++) {
    Ghost a = followLine(&line, i), b = poses[i];
    Race at = {.s = b.s, .trial.clock = i};
    assert(abs(lineDelta(&line, &at)) <= 1);
    const float gap[] = {a.s - b.s,       a.x - b.x,         a.lean - b.lean,
                         a.tuck - b.tuck, a.slide - b.slide, a.rolling - b.rolling};
    for (int k = 0; k < 6; k++)
      peak[k] = fmaxf(peak[k], fabsf(gap[k]));
  }
  fprintf(stderr, "record error %.4f m %.4f x %.4f lean %.4f tuck %.4f slide %.4f rolling\n", peak[0],
          peak[1], peak[2], peak[3], peak[4], peak[5]);
  assert(peak[0] < .065f && peak[1] < .025f && peak[2] < .11f);
  assert(peak[3] < .14f && peak[4] < .16f && peak[5] < .13f);
  RunLine invalid = line;
  invalid.key[10].quarterTick = invalid.key[9].quarterTick;
  assert(!validLine(&invalid, r.trial.clock));
  invalid = line;
  invalid.count--;
  assert(!validLine(&invalid, r.trial.clock));
  invalid = line;
  invalid.missMask = 1u << 3;
  assert(validLine(&invalid, r.trial.clock + MISSED_TICKS));
  Race first = {.s = 151, .trial.gate = 3}, second = {.s = 231, .trial.gate = 4};
  assert(lineDelta(&line, &first) == lineDelta(&invalid, &first));
  assert(lineDelta(&line, &second) == lineDelta(&invalid, &second) + MISSED_TICKS);
  compareLine(&line, chase);
  assert(r.phase == WON && r.trial.gate == GATES && !r.trial.missed);
  assert(r.trial.centres == 15 && r.trial.clock == 2483 && medal(r.trial.clock) == GOLD);
  assert(!r.passes && !r.passed && !r.credited && r.exits == 2 && r.points == 16625);
  for (int i = 1; i < GATES; i++)
    assert(r.trial.split[i] > r.trial.split[i - 1]);
  fprintf(stderr, "slalom %d ticks, %d centres, %d misses, %d pts\n", r.trial.clock, r.trial.centres,
          r.trial.missed, r.points);
}

static void sameRun(const Race *a, const Race *b) {
  assert(a->phase == b->phase && a->ticks == b->ticks && a->mode == b->mode);
  assert(a->points == b->points && a->event == b->event && a->exits == b->exits && a->passes == b->passes);
  assert(a->speed == b->speed && a->s == b->s && a->x == b->x && a->vx == b->vx);
  assert(a->rolling == b->rolling && a->lean == b->lean && a->tuck == b->tuck && a->slide == b->slide);
  assert(a->airBrake == b->airBrake && a->glance == b->glance && a->lookBack == b->lookBack);
  assert(a->scrub == b->scrub && a->passMargin == b->passMargin);
  assert(a->rival == b->rival && a->rivalX == b->rivalX && a->rivalSpeed == b->rivalSpeed);
  assert(a->plant == b->plant && a->side == b->side);
  assert(a->blue.vx == b->blue.vx && a->blue.passing == b->blue.passing && a->blue.yaw == b->blue.yaw);
  assert(a->blue.line == b->blue.line && a->blue.wake == b->blue.wake && a->blue.brake == b->blue.brake);
  assert(a->blue.tuck == b->blue.tuck && a->blue.lean == b->blue.lean && a->blue.slide == b->blue.slide);
  assert(a->blue.rolling == b->blue.rolling && a->blue.hand == b->blue.hand);
  assert(a->blue.pump == b->blue.pump && a->blue.spring == b->blue.spring);
  assert(!memcmp(&a->ko, &b->ko, sizeof a->ko));
  assert(!memcmp(&a->sling, &b->sling, sizeof a->sling));
  assert(!memcmp(&a->pack, &b->pack, sizeof a->pack));
  assert(!memcmp(&a->jam, &b->jam, sizeof a->jam));
  assert(!memcmp(&a->carve, &b->carve, sizeof a->carve));
  assert(a->trial.clock == b->trial.clock && a->trial.missed == b->trial.missed);
  for (int i = 0; i < GATES; i++) {
    assert(a->trial.split[i] == b->trial.split[i]);
    assert(a->trial.line[i] == b->trial.line[i]);
  }
}
static int traceStart, traceEnd;
static void traced(const Race *a) {
  if (!traceStart)
    traceStart = a->ticks;
  else
    assert(traceEnd + 1 == a->ticks);
  traceEnd = a->ticks;
}
static float passChoice(const Race *r, int i, bool *slide) {
  float steer = raceAim(r, .51f, .18f * sinf(r->s * .235f), i >= 79, slide);
  if (i == 1)
    *slide = false;
  else if (i >= 3) {
    int duration = 6 * (2 + i % 6);
    float threshold = 7 + .5f * (i / 6);
    float aim = r->s + r->speed * .09f;
    float bend = curve(aim) * r->speed * r->speed;
    *slide =
        r->drift > 0 ? r->drift < duration : fabsf(bend) > threshold && r->s >= r->awardAt && r->speed > 21;
  }
  return steer;
}
static void watchRace(int mode, bool fullPass) {
  static Recording tape;
  static Race poses[REPLAY_LIMIT + 1];
  Race r, copy;
  raceClass(&r, mode);
  tape.length = 0;
  poses[0] = r;
  float turn = 0;
  bool carve = false;
  while (r.phase == RIDING) {
    int tick = r.ticks;
    assert(tick < REPLAY_LIMIT);
    // Exercise fractional stick values, quick successive presses and
    // the full duration of a slide at the lower speed limit.
    float axis = .85f * sinf(.0573f * tick) + .12f * cosf(.311f * tick);
    bool slide = mode == CRUISE || tick % 83 >= 62;
    bool tuck = tick % 17 < 11;
    uint8_t keys = riderKeys(tuck, slide);
    if (tick % 181 >= 123)
      keys |= AIR_BRAKE;
    if (tick % 131 < 27)
      keys |= LOOK_BACK;
    // Follow the same six-tick windows as the gamepad run. Reach the
    // gust, both passes and the finish, then seek and take over there.
    if (fullPass) {
      if (tick % 6 == 0)
        turn = passChoice(&r, 7, &carve);
      axis = turn;
      keys = riderKeys(true, carve);
    }
    recordRide(&tape, &r, axis, keys);
    assert(tape.buttons[tick] == keys);
    assert(tape.event[tick] == (r.notice == 75 ? r.event : NONE));
    poses[r.ticks] = r;
  }
  assert(r.ticks == tape.length && tape.length > 0);
  if (fullPass)
    assert(r.phase == WON && r.ticks == 2228 && r.points == 6200 && r.exits == 8);
  if (mode == CRUISE)
    assert(r.ticks > 9400);
  seekRide(&tape, &copy, -19, NULL);
  sameRun(&copy, &poses[0]);
  float previousYaw = 0;
  while (playRide(&tape, &copy)) {
    sameRun(&copy, &poses[copy.ticks]);
    float lead = railLead(&tape, copy.s);
    float dx = road(copy.s) + copy.x - road(copy.s + lead) + 4.016f;
    float yaw = atan2f(dx, -lead);
    assert(hypotf(dx, lead) > 2.2f);
    if (copy.ticks > 1)
      assert(fabsf(remainderf(yaw - previousYaw, 6.283185f)) < .146f);
    previousYaw = yaw;
  }
  assert(!playRide(&tape, &copy));
  sameRun(&copy, &r);
  // Any frame of a real run is a valid branch point, including the
  // first frame, the last one before a crash and a checkpoint edge.
  Drill d = {0};
  static Recording saved;
  memcpy(&saved, &tape, sizeof tape);
  for (int mark = 0; mark < r.ticks; mark += 19) {
    startDrill(&d, &tape, OWN_RUN, mark, NULL);
    assert(d.mark == mark && d.countdown == COUNT_IN);
    for (int i = 0; i < COUNT_IN; i++) {
      bool didMove = drillStep(&d, &tape, -1, riderKeys(true, true));
      assert(didMove == (i >= COUNT_IN - mark));
    }
    assert(d.state == IN_CONTROL && d.countdown == 0);
    sameRun(&d.run, &poses[mark]);
    // The original controls should generate the original next pose.
    assert(drillStep(&d, &tape, tape.steer[mark], tape.buttons[mark]));
    sameRun(&d.run, &poses[mark + 1]);
  }
  startDrill(&d, &tape, OWN_RUN, tape.length, NULL);
  assert(d.mark == (tape.length > 240 ? tape.length - 240 : 0));
  startDrill(&d, &tape, OWN_RUN, -3, NULL);
  assert(d.mark == 0);
  startDrill(&d, &tape, OWN_RUN, tape.length - 1, NULL);
  while (d.state == COUNTDOWN)
    drillStep(&d, &tape, 1, riderKeys(false, false));
  int last = tape.length - 1;
  assert(drillStep(&d, &tape, tape.steer[last], tape.buttons[last]));
  assert(d.state == (r.phase == WON ? COMPLETED : TRY_AGAIN));
  assert(!drillStep(&d, &tape, 1, riderKeys(true, false)));
  sameRun(&d.run, &r);
  assert(memcmp(&saved, &tape, sizeof tape) == 0);
  for (int tick = r.ticks + 72; tick >= 0; tick -= 17) {
    traceStart = traceEnd = 0;
    seekRide(&tape, &copy, tick, traced);
    int end = tick > r.ticks ? r.ticks : tick;
    sameRun(&copy, &poses[end]);
    assert(traceEnd == end);
    if (end > 144)
      assert(traceStart == end - 144);
    if (copy.ticks < r.ticks) {
      assert(playRide(&tape, &copy));
      sameRun(&copy, &poses[end + 1]);
    }
  }
  fprintf(stderr, "review mode %d exact through %d ticks and reverse seeks\n", mode, r.ticks);
}

// Aggressive alternating turns put the board near the uphill rail
// just as the replay would swing past. Check the whole downhill run.
static void reviewClearance(void) {
  Recording tape = {0};
  Race r;
  raceClass(&r, CRUISE);
  while (r.phase == RIDING)
    recordRide(&tape, &r, sinf(.019f * r.ticks) > .13f ? 1 : -1, riderKeys(true, false));
  seekRide(&tape, &r, 0, NULL);
  float last = 0;
  while (playRide(&tape, &r)) {
    float lead = railLead(&tape, r.s);
    float x = road(r.s) + r.x - road(r.s + lead) + 4.016f;
    float yaw = atan2f(x, -lead);
    assert(hypotf(x, lead) > 2.2f);
    if (r.ticks > 1)
      assert(fabsf(remainderf(yaw - last, 6.283185f)) < .06f);
    last = yaw;
  }
}
static void cornerDrills(void) {
  Recording tape = {0};
  Drill d = {0};
  startDrill(&d, &tape, OWN_RUN, 5, NULL);
  assert(d.state == NO_DRILL);
  for (int guide = LEFT_PASS; guide <= FINAL_BEND; guide++) {
    d = (Drill){0};
    int mark = recordGuide(&tape, guide);
    assert(mark == (guide == LEFT_PASS ? 2055 : 2320));
    assert(tape.length == (guide == LEFT_PASS ? 2233 : 2716));
    Race end;
    seekRide(&tape, &end, tape.length, NULL);
    assert(guide == LEFT_PASS ? end.s >= FIRST_EXIT : end.phase == WON);
    for (int attempt = 1; attempt <= 3; attempt++) {
      startDrill(&d, &tape, guide, mark, NULL);
      while (d.state == COUNTDOWN)
        drillStep(&d, &tape, 0, riderKeys(false, false));
      assert(d.tries == attempt && d.run.ticks == mark);
      int direction = guide == LEFT_PASS ? -1 : 1;
      int duration = attempt == 1 ? 0 : attempt == 2 ? 900 : guide == LEFT_PASS ? 60 : 39;
      while (d.state == IN_CONTROL) {
        int age = d.run.ticks - mark;
        assert(age < 900);
        drillStep(&d, &tape, age < duration ? direction : 0, riderKeys(true, false));
      }
      assert(d.state == (attempt == 3 ? COMPLETED : TRY_AGAIN));
    }
    if (guide == LEFT_PASS)
      assert(d.passedLeft && d.run.s >= FIRST_EXIT && d.run.phase == RIDING);
    else
      assert(d.run.phase == WON && d.run.s > d.run.rival);
  }
}
static void fromGrid(const Match *m, const Race *run) {
  // Holding tuck without steering cannot clear any of the twelve
  // starts. An abandoned controller should lose each race as well.
  for (int tuck = 0; tuck <= 1; tuck++) {
    Race r = *run;
    Match copy = *m;
    while (r.phase == RIDING)
      raceHeat(&copy, &r, 0, riderKeys(tuck, false));
    assert(r.phase != WON);
  }
}
static void splitDecision(void) {
  // In either direction the first board over the stripe can be second
  // by the end of the tick. Check both a sector and the full-course line.
  for (int k = 0; k < 2; k++)
    for (int blue = 0; blue < 2; blue++) {
      Race r;
      start(&r);
      Match m = {.heat = 1, .sector = k ? SPRINTS - 1 : 0};
      float stripe = sectors[m.sector].line;
      r.ticks = k ? 2654 : 884;
      r.x = -1.62f;
      r.rivalX = 1.44f;
      r.s = stripe - (blue ? .157f : .04f);
      r.rival = stripe - (blue ? .04f : .157f);
      r.speed = blue ? 32 : 16;
      r.rivalSpeed = blue ? 16 : 32;
      raceHeat(&m, &r, 0, riderKeys(true, false));
      assert(r.s >= stripe && r.rival >= stripe);
      assert((r.s > r.rival) == blue);
      assert((r.phase == BEATEN) == blue);
      assert(m.wins == 1 - blue && m.losses == blue);
      assert(fabsf(fabsf(m.margin) - .077f) < .001f);
    }
}
static void sprints(bool print) {
  splitDecision();
  int schedule[SPRINTS][HEATS] = {0};
  int close = 0, traffic = 0, shoulder = 0;
  for (int mode = OPEN; mode <= PRO; mode++)
    for (int card = 0; card < SPRINTS; card++) {
      Match m;
      Race r;
      newMatch(&m, &r, mode, card);
      for (int heat = 0; heat < HEATS; heat++) {
        if (heat)
          nextHeat(&m, &r);
        int sector = m.sector;
        schedule[sector][heat]++;
        assert(!matchOver(&m) && m.heat == heat + 1 && m.roll == ROLL_IN && r.mode == mode);
        int opening = r.ticks;
        nextHeat(&m, &r);
        assert(r.ticks == opening && m.sector == sector);
        for (int frame = 0; frame < ROLL_IN; frame++) {
          Race before = r, demo = r;
          exhibition(&demo);
          raceHeat(&m, &r, -1, riderKeys(false, true));
          assert(r.s == demo.s && r.rival == demo.rival && r.x == demo.x && r.ticks == opening + frame + 1);
          assert(r.phase == RIDING && m.roll == ROLL_IN - frame - 1);
          pursuitTick(&r, &before);
        }
        assert(m.launch == r.ticks && m.start == r.s && !r.points && !r.notice && !r.drafting);
        if (!heat)
          fromGrid(&m, &r);
        bool win = heat != 1;
        // Take two different racing lines around the switchback.
        // Holding the slide through the late bend lets Blue through.
        bool slideTest = mode == OPEN && card == 0 && heat == 1;
        bool output = print && (!heat || slideTest);
        char trace[145];
        int used = 0;
        while (r.phase == RIDING) {
          bool slide;
          int steer = raceAim(&r, 1, 0, false, &slide);
          slide &= slideTest || (mode == OPEN && (sector == 0 || sector == 2 || sector == 5));
          if (!win && !slideTest)
            steer = card & 1 ? 1 : 0;
          assert(used + 1 < (int)sizeof trace);
          trace[used++] = (char)('0' + steer + 1 + 3 * slide);
          for (int i = 0; i < 6 && r.phase == RIDING; i++) {
            Race last = r;
            raceHeat(&m, &r, steer, riderKeys(win || slideTest, slide));
            if (r.phase != TRAFFIC && r.phase != SHOULDER)
              pursuitTick(&r, &last);
          }
        }
        trace[used] = 0;
        assert(win == (r.phase == WON));
        assert(m.results[heat] == r.phase);
        assert(m.wins + m.losses == heat + 1);
        assert(!!matchOver(&m) == (heat == HEATS - 1));
        if (r.phase == WON || r.phase == BEATEN) {
          assert(fmaxf(r.s, r.rival) >= sectors[sector].line);
          assert(win == (m.margin >= 0));
          close += fabsf(m.margin) < .5f;
        }
        traffic += r.phase == TRAFFIC;
        shoulder += r.phase == SHOULDER;
        if (output)
          printf("%d %d %d %d %d %.3f %s\n", mode, sector, m.launch, r.ticks, r.phase, m.margin, trace);
        int tick = r.ticks;
        raceHeat(&m, &r, -1, riderKeys(false, true));
        assert(r.ticks == tick && m.wins + m.losses == heat + 1);
      }
      assert(m.wins == 2 && m.losses == 1);
      int tick = r.ticks;
      nextHeat(&m, &r);
      assert(r.ticks == tick && m.heat == 3);
      // Straight sets take two heats and never accidentally start a third.
      newMatch(&m, &r, mode, card + SPRINTS);
      for (int j = 0; j < 2; j++) {
        if (j)
          nextHeat(&m, &r);
        while (r.phase == RIDING)
          raceHeat(&m, &r, 1, riderKeys(false, false));
        assert(r.phase != WON && m.losses == j + 1);
      }
      nextHeat(&m, &r);
      assert(m.heat == 2 && m.card == card && matchOver(&m));
    }
  for (int s = 0; s < SPRINTS; s++)
    for (int j = 0; j < HEATS; j++)
      assert(schedule[s][j] == 2);
  assert(close && traffic && shoulder);
}
static void squallHandling(void) {
  // Enter the first long left at equal speed and steering load. The
  // wheel path is almost dry here, the outside lane is holding water.
  Race inside;
  raceClass(&inside, SQUALL);
  inside.s = 69;
  inside.rival = 81;
  inside.speed = 25;
  inside.x = .748f;
  inside.steer = -1;
  inside.tuck = 1;
  Race pool = inside;
  pool.x = 2.89f;
  Race slide = pool;
  slide.slide = 1;
  assert(runoff(inside.s, inside.x) < .05f && runoff(pool.s, pool.x) > .78f);
  assert(wetGrip(&inside) > .8f && wetGrip(&pool) < .47f && wetGrip(&slide) > .72f);
  ride(&inside, -1, true, false);
  ride(&pool, -1, true, false);
  ride(&slide, -1, true, true);
  assert(inside.speed > pool.speed + .05f);
  assert(pool.vx > 0 && inside.vx < 0 && slide.vx < inside.vx);

  // Starting in a tuck and leaving the stick centred loses the
  // contest. Analogue approaches can win it without being perfect.
  int wins = 0, lost = 0;
  for (int i = -1; i < 24; i++) {
    Race r;
    raceClass(&r, SQUALL);
    while (r.phase == RIDING && r.ticks < 4100) {
      bool brake;
      float target = .47f + .087f * i;
      float axis = raceAim(&r, target, .084f * sinf(.079f * r.ticks), true, &brake);
      for (int k = 0; k < 6 && r.phase == RIDING; k++) {
        Race before = r;
        ride(&r, i < 0 ? 0 : axis, true, i >= 0 && brake);
        assert(wetGrip(&r) > .3f && wetGrip(&r) <= 1);
        pursuitTick(&r, &before);
      }
    }
    if (i < 0)
      assert(r.phase != WON);
    else {
      wins += r.phase == WON;
      lost += r.phase == BEATEN;
    }
  }
  assert(wins > 3 && lost > 1);
  fprintf(stderr, "Squall: %d analogue wins, %d outpaced, %d crashes\n", wins, lost, 24 - wins - lost);
}
// Five independent decks on a closed road. Keep the order by identity
// so a change of leader cannot hide a jump or an arm pose popping.
static int packStep(const Race *r, const Race *before) {
  assert(r->mode == PACK && !solo(r) && !motorRoad(r));
  assert(r->pack.rank > 0 && r->pack.rank <= PACK_RIVALS + 1);
  assert(r->pack.lead >= 0 && r->pack.lead < PACK_RIVALS);
  assert(r->rival == r->pack.member[r->pack.lead].s);
  assert(r->pack.pressure >= 0 && r->pack.pressure <= 1);
  int close = 0;
  for (int i = 0; i < PACK_RIVALS; i++) {
    const PackRider *a = &before->pack.member[i], *b = &r->pack.member[i];
    assert(b->s > a->s && r->rival >= b->s);
    assert(fabsf(b->x - a->x) < .09f && fabsf(b->x) < 3.61f);
    assert(fabsf(b->speed - a->speed) < .35f);
    assert(b->pose.rolling > a->pose.rolling);
    assert(fabsf(b->look) <= 1 && fabsf(b->look - a->look) < .249f);
    assert(fabsf(b->pose.slide - a->pose.slide) < .14f);
    assert(fabsf(b->pose.tuck - a->pose.tuck) < .105f);
    for (int j = i + 1; j <= PACK_RIVALS; j++) {
      float dx = b->x - (j == PACK_RIVALS ? r->x : r->pack.member[j].x);
      float ds = b->s - (j == PACK_RIVALS ? r->s : r->pack.member[j].s);
      assert(hypotf(dx, ds) > 1.02f);
      if (fabsf(ds) < .93f) {
        float oldX = a->x - (j == PACK_RIVALS ? before->x : before->pack.member[j].x);
        assert(dx * oldX > 0);
        if (fabsf(dx) < 1.48f)
          close++;
      }
    }
  }
  return close;
}
#include "foreshore-knockout.inc"
#include "foreshore-slingshot.inc"
static void packRuns(bool print) {
  static Recording cleanLine;
  int wins = 0, losses = 0, close = 0, turns = 0;
  for (int i = 0; i < 26; i++) {
    Race r;
    raceClass(&r, PACK);
    assert(r.pack.rank == 5 && r.s == PACK_START && r.speed > 24);
    float metres;
    assert(coming(&r, &metres) < 0);
    while (r.phase == RIDING && r.ticks < 2100) {
      float target = .31f * tanhf(57 * curve(r.s + 9));
      if (i > 1)
        target += .165f * (i - 14);
      float turn = curve(r.s + r.speed * .125f) * r.speed * r.speed;
      float axis = (.745f * turn + 8 * (target - r.x) - 2.054f * r.vx) / 10.4f;
      if (i == 0)
        axis = (axis > .261f) - (axis < -.261f);
      if (i == 1)
        axis = 0;
      bool slide = i != 1 && (r.drift ? r.drift <= 18 : fabsf(turn) > 9.5f && r.s >= r.awardAt);
      if (i == 0 && print)
        printf("%d %d\n", (int)axis, slide);
      for (int k = 0; k < 6 && r.phase == RIDING; k++) {
        Race before = r;
        if (!i)
          recordRide(&cleanLine, &r, axis, riderKeys(true, slide));
        else
          ride(&r, axis, true, slide);
        close += packStep(&r, &before);
        if (!i && r.pack.rank != before.pack.rank)
          turns++;
      }
    }
    if (!i) {
      assert(r.phase == WON && r.pack.rank == 1 && r.pack.passes == 4 && r.pack.mask == 15);
      assert(turns >= 8 && r.ticks == 1251 && r.points == 6950 && r.exits == 5);
    } else if (i == 1)
      assert(r.phase == BEATEN || r.phase == SHOULDER);
    assert(r.phase == WON || r.phase == BEATEN || r.phase == SHOULDER);
    wins += r.phase == WON;
    losses += r.phase == BEATEN;
  }
  assert(wins > 1 && losses > 1 && close > 30);
  slingshots(&cleanLine);
  fprintf(stderr, "Pack: %d wins, %d beaten, %d changes of place, %d close pairs\n", wins, losses, turns,
          close);
}
static void shoulderControls(bool record) {
  // Looking behind can only affect the pose and view. The same
  // steering and all the nearby riders continue toward the finish.
  for (int mode = OPEN; mode < CLASSES; mode++) {
    Race face, check, brake;
    raceClass(&face, mode);
    check = brake = face;
    for (int t = 0; t < 80; t++) {
      float turn = .19f * sinf(t * .078f);
      rideKeys(&face, turn, HOLD_TUCK);
      rideKeys(&check, turn, HOLD_TUCK | LOOK_BACK);
      rideKeys(&brake, turn, HOLD_TUCK | AIR_BRAKE);
      Race plain = check;
      plain.lookBack = false;
      plain.glance = 0;
      sameRun(&face, &plain);
      assert(face.phase == RIDING && brake.phase == RIDING);
      assert(check.lookBack && check.glance > 0);
    }
    assert(brake.speed < face.speed - 1 && brake.airBrake > .998f && brake.tuck < .001f);
    for (int t = 0; t < 25; t++)
      rideKeys(&brake, .76f, HOLD_TUCK | HAND_SLIDE | AIR_BRAKE);
    assert(brake.slide > .94f && brake.airBrake < .001f);
    for (int t = 0; t < 55; t++)
      rideKeys(&check, 0, HOLD_TUCK);
    assert(!check.lookBack && check.glance == 0);
  }
  // All sixteen combinations fit in each half of a sample byte.
  Posture posture = {0};
  RunLine line = {0};
  for (int i = 1; i <= LINE_STEPS; i++) {
    line.count = i + 1;
    Race a = {.s = i * 1.6f - .16f, .airBrake = (i % 4) / 3.f, .glance = ((i / 4) % 4) / 3.f};
    Race b = a;
    b.s += .33f;
    recordPosture(&posture, &line, &a, &b);
  }
  for (int i = 0; i <= LINE_STEPS; i++) {
    Ghost g = {.s = i * 1.6f};
    followPosture(&posture, &g);
    assert(fabsf(g.airBrake - (i % 4) / 3.f) < .0002f);
    assert(fabsf(g.glance - ((i / 4) % 4) / 3.f) < .0002f);
  }
  // Trade a little speed after the first pair of corners. This puts
  // Blue alongside for the final car instead of far up the road.
  Race wet;
  raceClass(&wet, SQUALL);
  int changes = 0;
  while (wet.phase == RIDING) {
    bool slide;
    int dir = (int)raceAim(&wet, 1.1f, 0, false, &slide);
    int i = wet.ticks / 6;
    bool brake = (i >= 223 && i < 231) || (i >= 303 && i < 309);
    if (record)
      printf("%d %d 1 %d\n", dir, slide, brake);
    for (int j = 0; j < 6 && wet.phase == RIDING; j++) {
      bool lead = wet.rival <= wet.s;
      rideKeys(&wet, dir, riderKeys(true, slide) | (brake ? AIR_BRAKE : 0));
      changes += (wet.rival <= wet.s) != lead;
    }
  }
  assert(wet.phase == WON && wet.ticks == 2742 && wet.points == 6425 && changes == 5);
  assert(wet.s - wet.rival > .5f && wet.s - wet.rival < .6f);
}
// All four routes, checkpoint boundaries and every qualifying offset.
// A finish replay must not grant a second title, even for a slower win.
static void cupTests(bool record) {
  for (int route = 0; route < CUP_TRACKS; route++) {
    CupBook history = {0};
    assert(!cupResume(&history));
    for (int pass = 0; pass < 2; pass++) {
      Cup cup;
      enterCup(&cup, &history, PRO);
      assert(cup.state == CUP_SELECT && cup.origin == PRO);
      Match match = {0};
      Race r = {0};
      for (int round = 0; round < 2; round++) {
        assert(cup.entry.round == round && cup.state == CUP_SELECT);
        switchTrack(&cup);
        switchTrack(&cup);
        if (route & (1 << round))
          switchTrack(&cup);
        int mode = round ? ((route & 2) ? SQUALL : OPEN) : ((route & 1) ? SLALOM : PACK);
        assert(cupMode(&cup) == mode);
        assert(startStage(&cup, &history));
        assert(!cupResume(&history) && !startStage(&cup, &history));
        raceClass(&r, mode);
        switchTrack(&cup);
        assert(cupMode(&cup) == mode);
        assert(!judgeStage(&cup, &history, &r, &match));
        while (r.phase == RIDING)
          exhibition(&r);
        assert(judgeStage(&cup, &history, &r, &match));
        assert(cup.earned >= 1 && !judgeStage(&cup, &history, &r, &match));
        assert(canAdvance(&cup) && cupAdvance(&cup, &history));
        assert(!cupAdvance(&cup, &history) && cupResume(&history));
        int score = cupPoints(&cup);
        Ticket accepted = cup.entry;
        enterCup(&cup, &history, OPEN);
        assert(!memcmp(&cup.entry, &accepted, sizeof accepted) && cupPoints(&cup) == score);
      }
      switchTrack(&cup);
      assert(cup.entry.round == CUP_FINAL && cup.entry.route == route && cupMode(&cup) == OPEN);
      assert(startStage(&cup, &history) && !cupResume(&history));
      pursuitStart(&match, &r, &cup);
      assert(match.roll == ROLL_IN && r.mode == OPEN && match.sector == SPRINTS - 1 && match.heat == 1);
      while (match.roll)
        raceHeat(&match, &r, 0, 0);
      while (r.phase == RIDING) {
        bool slide;
        int dir = raceAim(&r, 1, 0, false, &slide);
        for (int tick = 0; tick < 6 && r.phase == RIDING; tick++)
          raceHeat(&match, &r, dir, riderKeys(true, pass && slide));
      }
      assert(r.phase == WON && match.wins == 1);
      assert(judgeStage(&cup, &history, &r, &match));
      assert(cup.champion && cup.newBest == !pass);
      assert(!canRetry(&cup) && !canAdvance(&cup));
      assert(!judgeStage(&cup, &history, &r, &match));
      assert(history.titles[route] == pass + 1 && history.fastest[route] > 0);
      for (int k = 0; k < CUP_TRACKS; k++)
        if (route != k)
          assert(!history.titles[k] && !history.fastest[k]);
    }
  }
  CupBook h = {0};
  Cup c;
  Match m;
  Race r;
  enterCup(&c, &h, OPEN);
  assert(startStage(&c, &h));
  raceClass(&r, PACK);
  while (r.phase == RIDING)
    ride(&r, 1, false, false);
  assert(r.phase == SHOULDER && judgeStage(&c, &h, &r, NULL));
  assert(c.earned == 0 && canRetry(&c) && cupRetry(&c) && !cupRetry(&c));
  assert(startStage(&c, &h) && judgeStage(&c, &h, &r, NULL));
  assert(!canRetry(&c) && cupAdvance(&c, &h));
  enterCup(&c, &h, OPEN);
  assert(c.entry.retryUsed && startStage(&c, &h));
  raceClass(&r, OPEN);
  r.phase = TRAFFIC;
  assert(judgeStage(&c, &h, &r, NULL) && !canRetry(&c) && !canAdvance(&c));
  assert(!cupResume(&h));
  for (int wet = 0; wet < 2; wet++)
    for (int close = 0; close < 2; close++) {
      h.saved = (Ticket){.round = 1, .route = wet << 1, .credit = {0, 0}};
      enterCup(&c, &h, OPEN);
      assert(startStage(&c, &h));
      raceClass(&r, wet ? SQUALL : OPEN);
      r.phase = BEATEN;
      r.rival = r.s + (close ? 10 : 10.02f);
      assert(judgeStage(&c, &h, &r, NULL));
      assert(c.earned == (close ? 2 + wet : 1));
      assert(canAdvance(&c) == (close && wet) && canRetry(&c));
    }
  for (int medalTier = 0; medalTier <= GOLD; medalTier++) {
    const int times[] = {BRONZE_TICKS + 1, BRONZE_TICKS, SILVER_TICKS, GOLD_TICKS};
    const int credit[] = {1, 2, 3, 5};
    enterCup(&c, &h, OPEN);
    switchTrack(&c);
    assert(startStage(&c, &h));
    raceClass(&r, SLALOM);
    r.phase = WON;
    r.trial.clock = times[medalTier];
    assert(judgeStage(&c, &h, &r, NULL));
    assert(c.earned == credit[medalTier] && canRetry(&c) == (medalTier != GOLD));
    assert(cupAdvance(&c, &h));
    h.saved = (Ticket){0};
  }
  for (int phase = SHOULDER; phase <= TRAFFIC; phase++) {
    h.saved = (Ticket){.round = 1, .credit = {4, 0}};
    enterCup(&c, &h, SLALOM);
    assert(startStage(&c, &h));
    raceClass(&r, OPEN);
    r.phase = phase;
    assert(judgeStage(&c, &h, &r, NULL) && canAdvance(&c) && canRetry(&c));
    assert(cupAdvance(&c, &h) && cupPoints(&c) == 4);
    assert(startStage(&c, &h));
    pursuitStart(&m, &r, &c);
    while (r.phase == RIDING)
      raceHeat(&m, &r, 1, HOLD_TUCK);
    assert(judgeStage(&c, &h, &r, &m) && !c.champion && canRetry(&c));
    assert(cupRetry(&c) && startStage(&c, &h));
    assert(c.entry.retryUsed && cupPoints(&c) == 4);
  }

  float previous = 40;
  for (int score = CUP_QUALIFY; score <= 10; score++) {
    int bonus = score >= 5 ? 5 : 0;
    h.saved = (Ticket){.round = 2,
                       .route = score == 10 ? 3
                                : bonus     ? 2
                                            : 0,
                       .credit = {score - bonus, bonus}};
    assert(cupResume(&h));
    enterCup(&c, &h, PACK);
    assert(startStage(&c, &h));
    pursuitStart(&m, &r, &c);
    float grid = r.rival - r.s;
    assert(fabsf(grid - (13.52f - .6f * score)) < .0001f);
    while (m.roll)
      raceHeat(&m, &r, 0, 0);
    assert(r.rival - r.s < previous && r.rival - r.s > 4);
    previous = r.rival - r.s;
    Race idle = r;
    Match gate = m;
    while (idle.phase == RIDING)
      raceHeat(&gate, &idle, 0, HOLD_TUCK);
    assert(idle.phase != WON);
    char trace[150];
    int count = 0;
    while (r.phase == RIDING) {
      bool slide;
      int dir = raceAim(&r, 1, 0, false, &slide);
      assert(count + 1 < (int)sizeof trace);
      trace[count++] = (char)('0' + dir + 1 + 3 * slide);
      for (int tick = 0; tick < 6 && r.phase == RIDING; tick++)
        raceHeat(&m, &r, dir, riderKeys(true, slide));
    }
    trace[count] = 0;
    assert(r.phase == WON);
    if (record)
      printf("%d %d %d %.3f %s\n", score, m.launch, r.ticks, m.margin, trace);
  }
  h.saved = (Ticket){.round = 3};
  assert(!cupResume(&h));
  h.saved = (Ticket){.round = 2, .credit = {0, 1}};
  assert(!cupResume(&h));
  h.saved = (Ticket){.round = 1, .route = 4};
  assert(!cupResume(&h));
  h.saved = (Ticket){.round = 1, .retryUsed = 2};
  assert(!cupResume(&h));
  h.saved = (Ticket){.round = 1, .credit = {8, 0}};
  assert(!cupResume(&h));
  h.saved = (Ticket){.round = 1, .route = 1, .credit = {4, 0}};
  assert(!cupResume(&h));
  h.saved = (Ticket){.round = 2, .route = 2, .credit = {3, 4}};
  assert(!cupResume(&h));
}

static void passTests(bool record) {
  float length = passMetres(PASS_FINISH), drop = grade(PASS_START) - grade(PASS_FINISH);
  assert(fabsf(length - 912.49f) < .06f && fabsf(drop - 102.01f) < .04f);
  assert(!passMetres(PASS_START - 1) && passMetres(1) == length && passMetres(-.000001f) <= length);
  int left = 0, right = 0, sign = 0;
  float previous = 0;
  for (int i = 0; i <= (PASS_FINISH - PASS_START) * 8; i++) {
    float s = PASS_START + i / 8.f;
    float m = passMetres(s);
    if (i)
      assert(m - previous > .124f && m - previous < .16f);
    previous = m;
    float bend = curve(s);
    assert(isfinite(bend) && fabsf(bend) < .023f);
    if (bend > .005f && sign != 1) {
      right++;
      sign = 1;
    }
    if (bend < -.005f && sign != -1) {
      left++;
      sign = -1;
    }
    float dy = grade(s) - grade(s + 1);
    assert(dy > .034f && dy < .21f);
    if (s < -604 || s > -446)
      assert(!passWind(s, i));
  }
  assert(left >= 4 && right >= 4);
  Race a, b;
  raceClass(&a, HIGH_PASS);
  assert(!motorRoad(&a) && !solo(&a));
  a.s = -535;
  a.x = 0;
  a.speed = 30;
  a.ticks = 960;
  a.rival = a.s + 19;
  a.rivalSpeed = 29;
  b = a;
  for (int i = 0; i < 30; i++) {
    rideKeys(&a, 0, HOLD_TUCK);
    rideKeys(&b, 0, AIR_BRAKE);
  }
  assert(a.speed > b.speed + 2 && b.x < 2 * a.x && b.vx < 2 * a.vx && a.x < 0);
  raceClass(&a, HIGH_PASS);
  a.s = -366;
  a.speed = 31;
  a.rival = a.s + 12;
  a.rivalSpeed = 26;
  b = a;
  for (int i = 0; i < 32; i++) {
    ride(&a, 1, true, false);
    ride(&b, 1, true, true);
  }
  assert(a.scrub > .4f && a.scrub > b.scrub + .21f);
  for (int lead = 0; lead <= 1; ++lead) {
    raceClass(&a, HIGH_PASS);
    a.x = -1.7f;
    a.rivalX = 1.4f;
    a.s = lead ? -.028f : -.16f;
    a.speed = lead ? 12 : 31;
    a.rival = lead ? -.16f : -.028f;
    a.rivalSpeed = lead ? 31 : 12;
    ride(&a, 0, true, false);
    assert(a.s >= PASS_FINISH && a.rival >= PASS_FINISH);
    assert((a.phase == WON) == lead && (a.passMargin > 0) == lead);
    assert((a.s < a.rival) == lead);
  }
  for (int dir = -1; dir <= 1; dir += 2) {
    raceClass(&a, HIGH_PASS);
    while (a.phase == RIDING && a.ticks < 600)
      ride(&a, dir, true, false);
    assert(a.phase == SHOULDER);
    raceClass(&a, HIGH_PASS);
    assert(!a.scrub && a.s == PASS_START && !a.ticks);
  }
  // Sweep a range of controller lines. The same six-tick steering
  // pattern can win or lose, depending on the timing of the slide.
  int wins = 0, losses = 0, close = 0, swaps = 0;
  for (int i = 0; i < 99; i++) {
    Race r;
    raceClass(&r, HIGH_PASS);
    int changes = 0;
    float closest = 100;
    while (r.phase == RIDING) {
      bool slide = false;
      float steer = passChoice(&r, i, &slide);
      if (record && i == 7)
        printf("%d %d\n", (int)steer, slide);
      for (int j = 0; j < 6 && r.phase == RIDING; j++) {
        Race before = r;
        if (i == 0)
          exhibition(&r);
        else
          ride(&r, steer, true, slide);
        close += pursuitTick(&r, &before);
        assert(r.scrub >= 0 && r.scrub <= 1 && r.ticks < REPLAY_LIMIT);
        assert(r.s > before.s && r.rival > before.rival && !r.passes);
        changes += (r.s >= r.rival) != (before.s >= before.rival);
        closest = fminf(closest, hypotf(r.s - r.rival, r.x - r.rivalX));
      }
    }
    assert(r.phase == WON || r.phase == BEATEN);
    assert((r.passMargin >= 0) == (r.phase == WON));
    if (i == 1)
      assert(r.phase == BEATEN);
    if (i == 7) {
      assert(r.phase == WON && r.ticks == 2228 && r.points == 6200 && r.exits == 8);
      assert(closest < 1.45f && changes == 3);
    }
    wins += r.phase == WON;
    losses += r.phase == BEATEN;
    swaps += changes > 1;
  }
  assert(wins > 20 && losses > 10 && swaps > 10 && close > 500);
  fprintf(stderr,
          "pass %.2f m, %.2f m descent, %d wins %d losses, %d with multiple lead changes, %d close samples\n",
          length, drop, wins, losses, swaps, close);
}

// Digital controls at the same six-tick cadence used by romdev. Set
// up on the outside, cut across the arrow, alternate a shoulder-button
// stand-up check and a planted hand, then straighten up between blues.
static int jamChoice(const Race *r, uint8_t *keys) {
  int i = r->jam.completed;
  const Corner *c = &corners[i < CORNERS ? i : CORNERS - 1];
  float gap = c->start - r->s;
  float bend = curve(r->s + .093f * r->speed) * r->speed * r->speed;
  float prep = fminf(1, fmaxf(0, (48 - gap) / 23)) * fminf(1, fmaxf(0, (gap - 5) / 16));
  float target = .27f * tanhf(67 * curve(r->s + 8)) - 1.35f * prep * c->side;
  if (gap < 3)
    target = c->side * .834f;
  float t = (.493f * bend + 7.63f * (target - r->x) - 1.871f * r->vx) / 10.64f;
  bool launch = i < CORNERS && gap < r->speed * .154f;
  bool active = launch && r->s < (c->blue + c->end) * .5f - .049f * r->speed;
  if (gap < r->speed * .316f && gap > -3)
    t = c->side * .682f;
  if (active && gap < -3)
    t = fminf(.413f, fmaxf(-.148f, t * c->side)) * c->side;
  *keys = jamKeys(HOLD_TUCK | (active ? HAND_SLIDE | ((i & 1) ? AIR_BRAKE : 0) : 0), 0);
  return (t > .31f) - (t < -.31f);
}

static void firstSlides(void) {
  static Recording lesson;
  for (int guide = GLOVE_TURN; guide <= STAND_TURN; guide++) {
    int i = guide == STAND_TURN, mark = recordGuide(&lesson, guide);
    Race example;
    seekRide(&lesson, &example, lesson.length, NULL);
    assert(mark == (i ? 428 : 156) && example.jam.completed == i + 1 && example.jam.result[i] == PERFECT);
    assert(example.jam.exit[i].handDown == !i && example.jam.split[i] == (i ? 965 : 928));
    Drill d = {0};
    for (int attempt = 0; attempt < 4; attempt++) {
      startDrill(&d, &lesson, guide, mark, NULL);
      assert(d.tries == attempt + 1 && d.corner == i + 1);
      for (int j = 0; j < COUNT_IN; j++) {
        bool advanced = drillStep(&d, &lesson, 0, 0);
        assert(advanced);
      }
      assert(d.state == IN_CONTROL && d.run.ticks == mark);
      int frames = 0;
      while (d.state == IN_CONTROL) {
        const Corner *c = &corners[i];
        int age = d.run.ticks - mark;
        frames++;
        assert(frames < 540);
        float turn = age >= 47 && age < 76 ? c->side : 0;
        bool slide = attempt && age >= 52 && d.run.s < .5f * (c->blue + c->end);
        bool stand = attempt == 1 ? !i : i;
        uint8_t key = jamKeys(HOLD_TUCK | (slide ? HAND_SLIDE : 0) | (slide && stand ? AIR_BRAKE : 0), 0);
        if (attempt == 3 && slide) {
          // Release the trigger progressively over 1.8 metres. Passing
          // through half pressure on the way up is still a glove slide.
          float left = .5f * (c->blue + c->end) - d.run.s;
          float release = fminf(1, left / 1.8f);
          key = jamKeys(HOLD_TUCK, .218f + ((stand ? .535f : 1) - .218f) * release);
        }
        bool advanced = drillStep(&d, &lesson, turn, key);
        assert(advanced == !(frames & 1));
      }
      assert(frames == (d.run.ticks - mark) * 2);
      assert(d.state == (attempt >= 2 ? COMPLETED : TRY_AGAIN));
      assert(d.run.jam.completed == i + 1 && !jamValid(&d.run));
      if (attempt)
        assert(d.run.jam.last > 900);
      else
        assert(!d.run.jam.last);
    }
  }
}
static void mixedSlides(void) {
  // Ride the same ten bends but deliberately skip selected slides.
  // A miss ends the chain without spoiling a medal earned elsewhere.
  const struct {
    unsigned turns;
    int landed, longest, last, medal, weakest;
  } cases[] = {{0, 0, 0, 0, NO_MEDAL, 0},   {5, 2, 1, 0, NO_MEDAL, 1},   {7, 3, 3, 0, BRONZE, 3},
               {0x155, 5, 1, 0, BRONZE, 1}, {0x2ae, 6, 3, 1, SILVER, 0}, {0x3cf, 8, 4, 4, SILVER, 4},
               {0x3f7, 9, 6, 6, GOLD, 3}};
  for (unsigned n = 0; n < sizeof cases / sizeof cases[0]; n++) {
    Race r;
    raceClass(&r, SLIDE_JAM);
    int turn = 0;
    uint8_t keys = 0;
    while (r.phase == RIDING) {
      assert(r.ticks < REPLAY_LIMIT);
      if (!(r.ticks % 6)) {
        turn = jamChoice(&r, &keys);
        if (!(cases[n].turns & (1u << r.jam.completed)))
          keys = HOLD_TUCK;
      }
      rideKeys(&r, turn, keys);
    }
    bool won = cases[n].medal != NO_MEDAL;
    assert(r.phase == (won ? WON : BEATEN) && jamValid(&r) == won);
    assert(jamMedal(r.points) == cases[n].medal && r.jam.landed == cases[n].landed);
    assert(r.jam.chain == cases[n].last && r.jam.longest == cases[n].longest);
    assert(jamPractice(&r.jam) == cases[n].weakest);
  }
}
static void slideJam(bool print) {
  assert(jamMedal(2499) == NO_MEDAL && jamMedal(2500) == BRONZE && jamMedal(5299) == BRONZE);
  assert(jamMedal(5300) == SILVER && jamMedal(8099) == SILVER && jamMedal(8100) == GOLD);
  assert(jamKeys(LOOK_BACK, .09f) == LOOK_BACK);
  for (int i = 3; i <= 15; i++) {
    Race r;
    raceClass(&r, SLIDE_JAM);
    uint8_t key = jamKeys(HOLD_TUCK, i / 15.f);
    assert((key >> 4) == i);
    rideKeys(&r, -1, key);
    assert(r.jam.pressure == i / 15.f);
  }
  static Recording tape;
  Race analog, r;
  raceClass(&r, SLIDE_JAM);
  analog = r;
  uint8_t keys = 0;
  int turn = 0;
  float maxStand = 0, maxPump = 0;
  while (r.phase == RIDING) {
    assert(r.ticks < REPLAY_LIMIT);
    if (!(r.ticks % 6)) {
      turn = jamChoice(&r, &keys);
      if (print)
        printf("%d %d 1 %d\n", turn, !!(keys & HAND_SLIDE), !!(keys & AIR_BRAKE));
    }
    float pull = !(keys & HAND_SLIDE) ? 0 : keys & AIR_BRAKE ? .53f : 1.f;
    recordRide(&tape, &r, turn, keys);
    rideKeys(&analog, turn, jamKeys(HOLD_TUCK, pull));
    sameRun(&r, &analog);
    assert(fabsf(r.carve.rail) <= 1 && fabsf(r.carve.torso) <= 1 && fabsf(r.carve.yaw) < .652f);
    if (r.carve.stand > .92f)
      assert(fabsf(r.plant) < .439f);
    maxStand = fmaxf(maxStand, r.carve.stand);
    maxPump = fmaxf(maxPump, r.carve.pump);
  }
  assert(jamValid(&r) && r.ticks == 2758 && r.points == 9624 && r.jam.landed == 10 && r.jam.perfect == 10);
  assert(r.jam.exit[0].handDown && !r.jam.exit[1].handDown && r.jam.exit[0].offset < -.4f &&
         r.jam.exit[0].tucked && r.jam.exit[0].speed > 60);
  assert(r.jam.banked > 120 && maxStand > .98f && maxPump > .71f);
  assert(r.jam.split[0] == 910 && r.jam.split[9] == 974 && jamPractice(&r.jam) == 0);
  Race copy;
  seekRide(&tape, &copy, tape.length, NULL);
  sameRun(&r, &copy);
  // Re-enter each corner from the markers saved by the original run.
  // Earlier starts may run across a preceding judgement. Only the
  // chosen corner determines when control returns to the result card.
  for (int i = 0; i < CORNERS; i++) {
    for (int shift = 0; shift <= 211; shift += 211) {
      Drill d = {.corner = i + 1};
      startDrill(&d, &tape, OWN_RUN, r.jam.approach[i] - shift, NULL);
      while (d.state == COUNTDOWN)
        drillStep(&d, &tape, 0, 0);
      assert(d.run.jam.completed <= i && d.run.s < corners[i].start);
      while (d.state == IN_CONTROL) {
        int t = d.run.ticks;
        assert(t < tape.length);
        drillStep(&d, &tape, tape.steer[t], tape.buttons[t]);
      }
      assert(d.state == COMPLETED && d.run.jam.completed == i + 1 && d.run.jam.last == r.jam.split[i]);
      assert(!jamValid(&d.run));
      startDrill(&d, &tape, OWN_RUN, r.jam.approach[i], NULL);
      while (d.state == COUNTDOWN || d.state == IN_CONTROL)
        drillStep(&d, &tape, 0, HOLD_TUCK);
      assert(d.state == TRY_AGAIN && d.run.jam.completed == i + 1 && d.run.jam.last == 0);
    }
  }
  seekRide(&tape, &copy, tape.length, NULL);
  sameRun(&r, &copy);
  // A single valid slide is insufficient for a medal. A failed run
  // must never update a high score, even with a new individual best.
  seekRide(&tape, &copy, 282, NULL);
  rideKeys(&copy, 0, HOLD_TUCK | HAND_SLIDE);
  rideKeys(&copy, 0, HOLD_TUCK | HAND_SLIDE);
  while (copy.phase == RIDING)
    rideKeys(&copy, 0, HOLD_TUCK);
  assert(copy.phase == BEATEN && copy.points == 932 && copy.jam.split[0] > r.jam.split[0] &&
         !jamValid(&copy));
  copy.phase = WON;
  assert(!jamValid(&copy));
  copy = r;
  copy.points++;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.split[3]++;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.exit[2].offset = NAN;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.exit[2].speed = 0;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.exit[2].tucked = 0;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.longest--;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.result[2] = HELD_ON;
  assert(!jamValid(&copy));
  copy = r;
  copy.ticks = REPLAY_LIMIT + 1;
  assert(!jamValid(&copy));
  copy = r;
  copy.phase = BEATEN;
  assert(!jamValid(&copy));
  copy = r;
  copy.s = FINISH - 1;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.completed--;
  assert(!jamValid(&copy));
  copy = r;
  copy.jam.approach[4] = 0;
  assert(!jamValid(&copy));
  copy = r;
  copy.s = NAN;
  assert(!jamValid(&copy));
}

int main(int argc, char **argv) {
  firstSlides();
  mixedSlides();
  slideJam(argc > 1 && !strcmp(argv[1], "jam"));
  passTests(argc > 1 && !strcmp(argv[1], "pass"));
  cupTests(argc > 1 && !strcmp(argv[1], "cup"));
  shoulderControls(argc > 1 && !strcmp(argv[1], "stance"));
  packRuns(argc > 1 && !strcmp(argv[1], "pack"));
  knockoutRuns(argc > 1 && !strcmp(argv[1], "knockout"));
  squallHandling();
  shieldChecks();
  sprints(argc > 1 && !strcmp(argv[1], "sprints"));
  boxIn();
  cornerDrills();
  reviewClearance();
  for (int mode = 0; mode < CLASSES; mode++)
    watchRace(mode, false);
  watchRace(HIGH_PASS, true);
  slalom(argc > 1 && !strcmp(argv[1], "slalom"), argc > 1 && !strcmp(argv[1], "ghost"));
  longRun();
  coach();
  for (int i = 0; i < CARS; i++) {
    encounter(i, 1.28f, true, false);
    encounter(i, 1.37f, false, true);
    encounter(i, 2.39f, false, false);
  }
  Race r;
  start(&r);
  while (r.phase == RIDING && r.ticks < 600)
    ride(&r, 1, true, false);
  assert(r.phase == SHOULDER);
  int ticks = r.ticks;
  ride(&r, 0, true, false);
  assert(r.ticks == ticks);
  start(&r);
  assert(r.phase == RIDING && r.ticks == 0 && !r.notice && !r.passes && !r.points);
  r.s = 143;
  r.x = lane(0);
  ride(&r, 0, false, false);
  assert(r.phase == TRAFFIC);

  raceClass(&r, CRUISE);
  float gap;
  assert(coming(&r, &gap) < 0);
  for (int i = 0; i < 300; i++)
    ride(&r, 1, false, false);
  assert(r.phase == RIDING && fabsf(r.x) <= 4.018f);
  r.s = FINISH - .01f;
  ride(&r, 0, true, false);
  assert(r.phase == WON);

  start(&r);
  int sign = curve(3) > 0 ? 1 : -1;
  for (int i = 0; i < 5; i++)
    ride(&r, sign, false, true);
  ride(&r, 0, true, false);
  assert(r.exits == 0);
  r.drift = 46;
  r.wasSliding = true;
  r.entry = 24;
  ride(&r, 0, true, false);
  assert(r.exits == 0);
  r.drift = 23;
  r.wasSliding = true;
  ride(&r, 0, false, false);
  assert(r.exits == 0);
  r.drift = 23;
  r.wasSliding = true;
  r.awardAt = r.s + 5;
  ride(&r, 0, true, false);
  assert(r.exits == 0);
  start(&r);
  while (r.phase == RIDING && r.ticks < 4200)
    exhibition(&r);
  assert(r.phase == WON && r.exits > 3 && r.passed);
  for (int mode = PRO; mode < CLASSES; mode++) {
    raceClass(&r, mode);
    while (r.phase == RIDING && r.ticks < 4200)
      exhibition(&r);
    assert(r.phase == WON);
    if (mode == SLALOM)
      assert(!r.trial.missed && r.trial.gate == GATES);
  }
  bool print = argc > 1 && !strcmp(argv[1], "replay");
  Race race = run(OPEN, true, print);
  Race repeat = run(OPEN, true, false);
  assert(race.ticks == repeat.ticks && race.points == repeat.points);
  run(PRO, true, false);
  run(OPEN, false, false);
  run(SQUALL, true, argc > 1 && !strcmp(argv[1], "squall"));
  run(SQUALL, false, false);
}
