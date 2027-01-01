// These are hop ticks on a real approach. The bike rides every turn,
// takes off and lands in the normal fixed-step solver.
static Ride flySpot(int spot, bool direct, bool extend, int hop) {
  Ride r;
  startJump(&r, spot, direct);
  int pressed = 0;
  for (int t = 1; t <= 960 && r.phase == RACING && r.jump.rolled < ROLLOUT; ++t) {
    if (extend && !pressed && t > hop && r.bike.airTicks && r.bike.span - r.bike.airTicks < 17) {
      if (r.jump.launch && !r.jump.landing)
        assert(pumpWindow(&r));
      pump(&r);
      pressed = t;
    }
    r.crouch = pressed && t - pressed < 17;
    float prediction = r.x + .26f * r.slide;
    int steer = direct ? (prediction > .22f ? -1 : prediction < -.22f ? 1 : 0) : 0;
    advance(&r, steer, true, false, t == hop);
  }
  return r;
}
// Hold Up after takeoff and release it with the tyres above the rider.
// The same trajectory, including side speed on Direct, still has to carry
// the rider to the landing. A perfect catch cannot rescue a low jump.
static Ride inverted(int spot, bool direct, int hop, int delay, int release, int lean, bool load) {
  Ride r;
  startJump(&r, spot, direct);
  assert(!startTrailFlip(&r, lean));
  for (int t = 1; t <= 960 && r.phase == RACING && r.jump.rolled < ROLLOUT; ++t) {
    if (t == hop + delay) {
      assert(r.bike.airTicks == delay);
      assert(startTrailFlip(&r, lean));
      assert(!startTrailFlip(&r, -lean));
      assert(r.offAxis == lean);
    }
    // Allow the boundary test to let go on the very last lit tick.
    int hold = release == 90 ? 9 * r.flip / 10 : (release * r.flip + 99) / 100;
    r.pulling = r.flip && r.tick - r.flipStart < hold;
    if (load && r.flip && r.bike.span - r.bike.airTicks <= 16 && !r.pumpReady)
      pump(&r);
    float lateral = r.x + .26f * r.slide;
    int steer = direct ? (lateral > .22f ? -1 : lateral < -.22f ? 1 : 0) : 0;
    advance(&r, steer, true, false, t == hop);
  }
  return r;
}
static void checkBigAir(void) {
  static const int times[TAKEOFFS] = {312, 262, 252, 237, 262, 252, 272, 267, 277, 297, 222, 207, 317, 297,
                                      247, 232, 242, 312, 232, 317, 307, 212, 242, 297, 292, 262, 197, 317};
  // Roll through the trigger with both forms of steering. A long brake
  // on the approach must neither restart the glide nor freeze its clock.
  for (int k = 0; k < ROUTES; ++k) {
    for (int direct = 0; direct <= 1; ++direct) {
      Ride ride;
      reset(&ride, k, true);
      startTrail(&ride);
      ride.direct = direct;
      assert(!ride.eagleTick);
      while (ride.s < 8.5f && ride.phase == RACING && ride.tick < 370) {
        assert(!ride.eagleTick);
        advance(&ride, 0, true, false, false);
      }
      assert(ride.s >= 8.5f);
      int trigger = k == CROWNLINE ? ride.tick : 0;
      for (int i = 0; i < 140; ++i) {
        assert(ride.eagleTick == trigger);
        advance(&ride, 0, false, true, false);
      }
      assert(ride.tick >= trigger + 140 && ride.eagleTick == trigger);
      reset(&ride, k, true);
      assert(!ride.eagleTick);
    }
  }
  int trials = 0;
  RecordBook book = {0}, diamonds = {0};
  assert(length(CROWNLINE) / 45 < BIG_AIR_FIRST);
  assert(sizeof book == 6144);
  for (int k = 0; k < ROUTES; k++)
    assert(takeoffs[firstTakeoff(k)].route == k);
  for (int d = 0; d <= 1; d++) {
    int k = d ? TIDEFALL : CLOUDSPIRE;
    assert(length(k) / 45 < BIG_AIR_FIRST);
    for (int i = 0; i < TAKEOFFS; i++) {
      assert(!jumpRecord(&book, d, i));
      // Every tick the riding HUD marks green must allow a clean
      // gold on a pedalled approach. Also exercise the pump cue.
      Ride rolling;
      startJump(&rolling, i, d);
      int green = 0;
      for (int t = 1; t < times[i] + 16; ++t) {
        if (hopWindow(&rolling)) {
          Ride onCue = flySpot(i, d, true, t);
          if (onCue.jump.rank != 3)
            fprintf(stderr, "spot %d mode %d tick %d remaining %.3f rank %d\n", i, d, t, ticksToLip(&rolling),
                    onCue.jump.rank);
          assert(onCue.jump.rank == 3);
          Ride turn = inverted(i, d, t, 13, 55, d ? -1 : 1, true);
          assert(turn.jump.rank == 4 && turn.jump.trick == 2 && turn.flips == 1);
          assert(turn.jump.launch == onCue.jump.launch && turn.jump.landing == onCue.jump.landing);
          assert(turn.jump.peak == onCue.jump.peak);
          ++green;
          ++trials;
        }
        float prediction = rolling.x + .26f * rolling.slide;
        int steer = d ? (prediction > .22f ? -1 : prediction < -.22f ? 1 : 0) : 0;
        advance(&rolling, steer, true, false, false);
      }
      assert(green >= 8);
      Ride full = flySpot(i, d, true, times[i]);
      assert(full.phase == RACING && full.practice && full.jump.id == i + 1 && full.jump.rolled == ROLLOUT);
      assert(full.jump.rank == 3 && full.jump.pump && full.jump.peak >= takeoffs[i].target);
      assert(full.jump.apex > full.jump.launch && full.jump.landing > full.jump.apex);
      Ride plain = flySpot(i, d, false, times[i]);
      assert(plain.jump.rank == 2 && !plain.jump.pump);
      assert(storeJump(&book, &plain) && (jumpRecord(&book, d, i) >> 14) == 2);
      assert(storeJump(&book, &full));
      assert((jumpRecord(&book, d, i) >> 14) == 3);
      assert((jumpRecord(&book, d, i) & HEIGHT_MASK) == full.jump.peak);
      assert(!storeJump(&book, &plain) && !storeJump(&book, &full));
      assert(!storeTrail(&book, &full) && !storeTrailStreak(&book, &full));
      assert(!storeSweep(&book, &full) && !awardJersey(&book, &full));
      Ride straight = inverted(i, d, times[i], 18, 68, 0, true);
      assert(straight.jump.rank == 4 && straight.jump.trick == 1 && straight.spot == 1);
      assert(!straight.flip && straight.jump.rolled == ROLLOUT);
      assert(storeJump(&diamonds, &full));
      assert(storeJump(&diamonds, &straight));
      assert(!storeJump(&diamonds, &straight));
      assert((jumpRecord(&diamonds, d, i) >> 14) == 4);
      // An older cart must still read its own word as gold. A higher
      // gold on a new cart should increase the height but keep diamond.
      assert((diamonds.flips[k][BIG_AIR_FIRST + i] >> 14) == 3);
      Ride higher = full;
      higher.jump.peak += 3;
      assert(storeJump(&diamonds, &higher));
      assert(jumpRecord(&diamonds, d, i) == ((4 << 14) | higher.jump.peak));
      if (!d)
        assert(!jumpRecord(&diamonds, true, i));
      Ride firstCue = inverted(i, d, times[i], 12, 40, 0, true);
      Ride lastCue = inverted(i, d, times[i], 12, 90, 0, true);
      assert(firstCue.jump.rank == 4 && lastCue.jump.rank == 4);
      Ride early = inverted(i, d, times[i], 12, 17, -1, true);
      Ride late = inverted(i, d, times[i], 12, 96, 1, true);
      assert(early.jump.trick == -1 && late.jump.trick == -2);
      assert(early.jump.missed && late.jump.missed);
      assert(!early.flips && !late.flips);
      assert(!storeJump(&diamonds, &early) && !storeJump(&diamonds, &late));
      Ride flat = inverted(i, d, times[i], 15, 55, 0, false);
      assert(flat.jump.rank == 2 && flat.jump.trick == 1 && !flat.jump.pump);
      full.jump.peak += 2;
      full.phase = FALL;
      assert(!storeJump(&book, &full));
      full.phase = RACING;
      --full.jump.rolled;
      assert(!storeJump(&book, &full));
    }
    // A later race can replace every real sample without touching
    // either the jump records or the outside timing slots.
    Ride race;
    reset(&race, k, true);
    Recording line = {0};
    line.count = length(k) / STEP_M;
    for (int i = 0; i < line.count; i++)
      line.sample[i] = 1;
    race.phase = FIRST;
    race.tick = line.last = line.count;
    int last = length(k) / 45;
    line.flips[last] = 1234;
    assert(storeRace(&book, &line, &race));
    GhostLap ghostLap;
    assert(readLap(&ghostLap, &book, k));
    assert(ghostLap.flips[last] == 1234);
    for (int i = 0; i < TAKEOFFS; i++) {
      assert((jumpRecord(&book, d, i) >> 14) == 3);
      assert(!ghostLap.flips[BIG_AIR_FIRST + i]);
    }
  }
  // Crownline uses exactly 32 gate words. A ghost at the last
  // possible gate must be separate from all 56 diamond flags.
  Ride crown;
  reset(&crown, CROWNLINE, true);
  Recording recorded = {0};
  recorded.count = length(CROWNLINE) / STEP_M;
  for (int i = 0; i < recorded.count; ++i)
    recorded.sample[i] = 1;
  crown.phase = FIRST;
  crown.tick = recorded.last = recorded.count;
  recorded.flips[32] = 1201;
  assert(storeRace(&diamonds, &recorded, &crown));
  GhostLap restored;
  assert(readLap(&restored, &diamonds, CROWNLINE));
  assert(restored.flips[32] == 1201);
  for (int i = 0; i < TAKEOFFS; i++) {
    assert(!restored.flips[BIG_AIR_FIRST + i]);
    assert((jumpRecord(&diamonds, 0, i) >> 14) == 4);
    assert((jumpRecord(&diamonds, 1, i) >> 14) == 4);
  }
  Ride rolled = flySpot(0, false, false, 0);
  assert(rolled.jump.rank < 2);
  Ride miss = flySpot(1, false, false, 0);
  assert(miss.jump.missed && !miss.jump.rank && !storeJump(&book, &miss));
  printf("Big Air, %d jumps in both steering modes, %d green inputs. Gold and diamond before and after ghost "
         "replacement.\n",
         TAKEOFFS, trials);
}
