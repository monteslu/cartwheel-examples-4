#include "race.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

// Choose the approach at 10 Hz, hold each decision for six fixed ticks.
// Keep traffic, drafting and the rebound out of a slide in the replay.
static Race run(int mode, bool tuck, bool record) {
  Race r;
  raceClass(&r, mode);
  float target = mode == PRO ? 1.1f : 1.4f;
  int streak = 0;
  bool wake = false, hook = false, cross = false;
  while (r.phase == RIDING && r.ticks < 4800) {
    float aim = target;
    for (int j = 0; j < CARS; j++) {
      float d = traffic(j, r.ticks) - r.s;
      if (d > -9 && d < 50 && lane(j) > 0)
        aim = -target;
      if (d > -9 && d < 31)
        aim = -.23f * lane(j);
    }
    float bend = curve(r.s + r.speed * .09f) * r.speed * r.speed;
    float correction = bend * (mode == PRO ? 1 : .745f) + 6 * (aim - r.x) - 2.2f * r.vx;
    int dir = correction > 2 ? 1 : correction < -2 ? -1 : 0;
    int slide = fabsf(bend) > (mode == PRO ? 13 : 9) && r.speed > 23;
    if (record)
      printf("%d %d\n", dir, slide);
    for (int j = 0; j < 6 && r.phase == RIDING; j++) {
      ride(&r, dir, tuck, slide);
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
      poses[r.ticks] = (Ghost){r.s, r.x, r.lean, r.tuck, r.side * r.slide, r.rolling};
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
  assert(a->rival == b->rival && a->rivalX == b->rivalX && a->rivalSpeed == b->rivalSpeed);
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
static void watchRace(int mode) {
  static Recording tape;
  static Race poses[REPLAY_LIMIT + 1];
  Race r, copy;
  raceClass(&r, mode);
  tape.length = 0;
  poses[0] = r;
  while (r.phase == RIDING) {
    int tick = r.ticks;
    assert(tick < REPLAY_LIMIT);
    // Exercise fractional stick values, quick successive presses and
    // the full duration of a slide at the lower speed limit.
    float axis = .85f * sinf(.0573f * tick) + .12f * cosf(.311f * tick);
    bool slide = mode == CRUISE || tick % 83 >= 62;
    bool tuck = tick % 17 < 11;
    recordRide(&tape, &r, axis, tuck, slide);
    assert(tape.event[tick] == (r.notice == 75 ? r.event : NONE));
    poses[r.ticks] = r;
  }
  assert(r.ticks == tape.length && tape.length > 0);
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
      bool didMove = drillStep(&d, &tape, -1, true, true);
      assert(didMove == (i >= COUNT_IN - mark));
    }
    assert(d.state == IN_CONTROL && d.countdown == 0);
    sameRun(&d.run, &poses[mark]);
    // The original controls should generate the original next pose.
    assert(drillStep(&d, &tape, tape.steer[mark], tape.buttons[mark] & 1, tape.buttons[mark] & 2));
    sameRun(&d.run, &poses[mark + 1]);
  }
  startDrill(&d, &tape, OWN_RUN, tape.length, NULL);
  assert(d.mark == tape.length - 240);
  startDrill(&d, &tape, OWN_RUN, -3, NULL);
  assert(d.mark == 0);
  startDrill(&d, &tape, OWN_RUN, tape.length - 1, NULL);
  while (d.state == COUNTDOWN)
    drillStep(&d, &tape, 1, false, false);
  int last = tape.length - 1;
  assert(drillStep(&d, &tape, tape.steer[last], tape.buttons[last] & 1, tape.buttons[last] & 2));
  assert(d.state == (r.phase == WON ? COMPLETED : TRY_AGAIN));
  assert(!drillStep(&d, &tape, 1, true, false));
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
    recordRide(&tape, &r, sinf(.019f * r.ticks) > .13f ? 1 : -1, true, false);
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
        drillStep(&d, &tape, 0, false, false);
      assert(d.tries == attempt && d.run.ticks == mark);
      int direction = guide == LEFT_PASS ? -1 : 1;
      int duration = attempt == 1 ? 0 : attempt == 2 ? 900 : guide == LEFT_PASS ? 60 : 39;
      while (d.state == IN_CONTROL) {
        int age = d.run.ticks - mark;
        assert(age < 900);
        drillStep(&d, &tape, age < duration ? direction : 0, true, false);
      }
      assert(d.state == (attempt == 3 ? COMPLETED : TRY_AGAIN));
    }
    if (guide == LEFT_PASS)
      assert(d.passedLeft && d.run.s >= FIRST_EXIT && d.run.phase == RIDING);
    else
      assert(d.run.phase == WON && d.run.s > d.run.rival);
  }
}
int main(int argc, char **argv) {
  cornerDrills();
  reviewClearance();
  for (int mode = 0; mode < CLASSES; mode++)
    watchRace(mode);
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
}
