// The course selector also serves as a viewfinder. The rider and the
// red jersey stand at the actual start of the selected run-in.
static int jumpChoice, jumpFilm, jumpFilmStart, jumpBest, jumpMedal, jumpNew;
static int bestTurns, multiTotal, unlockedVolt;
static void jumpStats(void) {
  int saved = jumpRecord(records, directSelected, jumpChoice);
  bestGap = notchRecord(records, directSelected, notchFor(jumpChoice));
  jumpBest = saved & HEIGHT_MASK;
  jumpMedal = saved >> 14;
  bestTurns = jumpMedal == 4 ? 1 + extraRecord(records, directSelected, jumpChoice) : 0;
  multiTotal = multiCount(records, directSelected);
}
static void prepareJump(int choice, bool start) {
  jumpChoice = (choice + TAKEOFFS) % TAKEOFFS;
  jumpStats();
  stopBeds();
  jumpFilm = jumpNew = newGap = reviewing = waitingToRide = retryApproach = 0;
  replay = replayRun = replayShot = replayHeld = 0;
  podiumTime = finishHidden = finishShot = 0;
  checkpoint = (Ride){0};
  selectRoute(takeoffs[jumpChoice].route);
  startJump(&g, jumpChoice, directSelected);
  g.jersey = jerseyRank(records, g.route, g.direct);
  g.paint = fittedPaint();
  newBest = newStreak = newManual = 0;
  currentLine = (Recording){0};
  seedTracks();
  startHistory();
  guide = start ? 0 : 2;
  if (!start)
    g.phase = SELECT;
  hitSound(PAWL, .43f, start ? 1.44f : .95f, 0);
}
static void leaveJump(void) {
  jumpFilm = replay = replayRun = replayShot = replayHeld = guide = 0;
  waitingToRide = reviewing = 0;
  finishShot = finishHidden = 0;
  selectRoute(g.route);
  seedTracks();
  hitSound(PAWL, .52f, .73f, 0);
}
static void jumpPicker(const bool *tap) {
  if (tap[5] || tap[4])
    leaveJump();
  else if (tap[2])
    prepareJump(jumpChoice, true);
  else if (tap[0] != tap[1])
    prepareJump(jumpChoice + tap[1] - tap[0], false);
  else if (tap[8] != tap[9])
    prepareJump(firstTakeoff((g.route + ROUTES + tap[8] - tap[9]) % ROUTES), false);
  else if (tap[3]) {
    directSelected ^= 1;
    prepareJump(jumpChoice, false);
  } else if (tap[6])
    cameraMode = (cameraMode + 1) % VIEWS;
  else if (tap[7])
    hideDisplay = !hideDisplay;
}
// Keep the height and the medal from the finished run in liveBike.
// Moving the replay playhead through a touchdown cannot score it again.
static void screenJump(void) {
  bool charged = hasVolt();
  jumpNew = storeJump(records, &g);
  unlockedVolt = !charged && hasVolt();
  if (unlockedVolt)
    for (int k = 0; k < ROUTES; k++)
      chosenPaint[k][g.direct] = 0;
  awardNotch();
  if (jumpNew || newGap)
    cw_shell_save_commit();
  jumpStats();
  liveBike = g;
  liveSave = checkpoint;
  memcpy(liveTrack, track, sizeof track);
  jumpFilm = replay = replayRun = 1;
  replayHUD = !hideDisplay;
  replayHeld = replayHalf = 0;
  replayShot = TRACKSIDE;
  orbitYaw = .93f * bankSide(g.route);
  orbitRange = 4;
  jumpFilmStart = g.jump.launch ? g.jump.launch - 19 : g.tick - 144;
  if (jumpFilmStart < oldest)
    jumpFilmStart = oldest;
  tracksideStation = g.jump.apex ? g.jump.station : takeoffs[jumpChoice].lip;
  tracksideFrame = 4.51f;
  tracksideEye = chooseTripod(tracksideStation);
  watchFrame(jumpFilmStart);
  stopBeds();
  hitSound(PAWL, .39f, liveBike.jump.rank == 4 ? 1.84f : liveBike.jump.rank == 3 ? 1.57f : .93f, 0);
}
static bool jumpButtons(const bool *tap) {
  if (g.phase == SELECT && guide == 2) {
    jumpPicker(tap);
    return true;
  }
  if (g.phase == SELECT && guide && g.trail && tap[3]) {
    prepareJump(firstTakeoff(g.route), false);
    return true;
  }
  if (!(jumpFilm || (g.jump.id && g.phase == FALL && !replay)))
    return false;
  if (tap[5]) {
    leaveJump();
    return true;
  }
  if (tap[2] || tap[4]) {
    prepareJump(jumpChoice, tap[2]);
    return true;
  }
  // In the result camera a single brake tap plays the jump again.
  // Send lens, framing and clean-view controls to the regular replay.
  if (jumpFilm && tap[3]) {
    watchFrame(jumpFilmStart);
    replayHalf = 0;
    replayRun = 1;
    return true;
  }
  return !jumpFilm;
}

static cw_color jumpColour(int rank) {
  return rank == 4 ? AQUA : rank == 3 ? C(0xffce62ff) : rank == 2 ? C(0xd4edffff) : rank ? APRICOT : MIST;
}
static void jumpMenu(void) {
  const Takeoff *spot = &takeoffs[jumpChoice];
  const int x = 1238;
  char title[96];
  skyBand(948, 1341, 0, 1080, C(0x05152100), C(0x071421e6));
  skyBand(1341, 1920, 0, 1080, C(0x071421e6), C(0x05111efb));
  railTitle(heavy, "BIG AIR", x, 114, 72, -2, CW_WHITE);
  int gold = 0, diamond = 0;
  for (int j = 0; j < TAKEOFFS; j++) {
    int rank = jumpRecord(records, directSelected, j) >> 14;
    gold += rank >= 3;
    diamond += rank == 4;
  }
  snprintf(title, sizeof title, "%02d / %02d   GOLD", gold, TAKEOFFS);
  railTitle(heavy, title, x + 336, 93, 26, .7f, jumpColour(3));
  snprintf(title, sizeof title, "%02d / %02d   DIAMOND", diamond, TAKEOFFS);
  railTitle(heavy, title, x + 336, 137, 25, .7f, AQUA);
  cw_r2d_line(V(x, 188), V(1824, 188), 1.6f, C(0x7eaabb88));
  snprintf(title, sizeof title, "{up} {down}   %s", name[spot->route]);
  keyLine(title, x, 232, 32, MIST);
  snprintf(title, sizeof title, "{left} {right}   Jump   %02d / %02d", jumpChoice + 1, TAKEOFFS);
  keyLine(title, x, 306, 33, AQUA);
  railTitle(heavy, spot->name, x, 393, 66, -1, CW_WHITE);
  snprintf(title, sizeof title, "%.2f m", spot->target * .01f);
  railTitle(heavy, "TARGET", x, 501, 25, 1, APRICOT);
  railTitle(heavy, title, x, 554, 47, -1, CW_WHITE);
  const char *record = bestTurns == 3   ? "TRIPLE DIAMOND"
                       : bestTurns == 2 ? "DOUBLE DIAMOND"
                       : jumpMedal      ? awardName[jumpMedal]
                                        : "BEST";
  railTitle(heavy, record, x + 332, 501, 25, 1, jumpColour(jumpMedal));
  if (jumpBest)
    snprintf(title, sizeof title, "%.2f m", jumpBest * .01f);
  else
    snprintf(title, sizeof title, "—");
  railTitle(heavy, title, x + 332, 554, 47, -1, CW_WHITE);
  cw_r2d_line(V(x, 616), V(1824, 616), 1.6f, C(0x7eaabb88));
  keyLine("Pedal to the lip. Tap {jump} in green.", x, 651, 28, CW_WHITE);
  keyLine("Clear the height for silver.", x, 693, 28, CW_WHITE);
  keyLine("Pump with {down} to land gold.", x, 735, 28, CW_WHITE);
  keyLine("Add a flip for diamond. Hold {up} in air.", x, 777, 27, AQUA);
  keyLine("Tap {jump} again during the pull to tuck.", x, 819, 27, AQUA);
  keyLine(directSelected ? "{brake}   Direct steering" : "{brake}   Assisted steering", x, 879, 28, AQUA);
  box(877, 958, 508, 94, INK);
  snprintf(title, sizeof title,
           multiTotal >= VOLT_GOAL ? "VOLT UNLOCKED    /    %d JUMPS" : "VOLT FRAME    /    %d OF 3 JUMPS",
           multiTotal);
  railTitle(heavy, title, 650, 937, 27, .5f, C(0xd9ff6aff));
  railTitle(sans,
            multiTotal >= VOLT_GOAL ? "Change frames in the Trail guide."
                                    : "Double or triple and earn Diamond.",
            650, 977, 24, 0, CW_WHITE);
  box(x + 131, 966, 262, 86, ORANGE);
  keyLine("{pedal}   Ride", x + 49, 966, 37, C(0x06121cff));
  keyLine("{back}   Routes", x + 348, 966, 30, CW_WHITE);
  if (notchFor(jumpChoice) >= 0) {
    int count = gapCount(records, directSelected);
    box(419, 802, 708, 166, INK);
    snprintf(title, sizeof title, "CLIFF GAPS    %d / %d", count, NOTCHES);
    railTitle(heavy, title, 98, 758, 29, .8f, APRICOT);
    if (bestGap) {
      snprintf(title, sizeof title, "BEST  %.1f m", bestGap * .1f);
      railTitle(heavy, title, 485, 758, 29, .8f, AQUA);
    }
    keyLine("Lean {left} before the lip. Hop over the cut.", 98, 807, 26, CW_WHITE);
    keyLine(count == NOTCHES ? "Solar frame unlocked. Pick a finish in the guide."
                             : "Clear 2.5 m each. All seven unlock the Solar frame.",
            98, 851, 25, count == NOTCHES ? APRICOT : CW_WHITE);
  }
  box(330, 962, 530, 76, INK);
  const char *cam[] = {"{camera}  Helmet", "{camera}  Shoulder", "{camera}  Chase"};
  prompt(cam[cameraMode], 193, 945, 29);
  prompt(hideDisplay ? "{display}  HUD off" : "{display}  HUD on", 457, 945, 29);
}
// The pulse and the centre of the rotation share one clock. Once the
// rider spots the landing, leave the rest of the display clear for the pump.
static const char *flipName(void) {
  if (g.turns == 3)
    return "TRIPLE";
  if (g.turns == 2)
    return "DOUBLE";
  return g.offAxis ? "OFF AXIS" : "FLIP";
}
static void flipTiming(int x, int y, int width) {
  int gate = releaseWindow(&g);
  box(x, y, width + 30, 102, INK);
  if (g.spot)
    label(heavy,
          g.spot == 1    ? flipName()
          : g.spot == -1 ? "EARLY"
                         : "LATE",
          x, y - 12, 29, 1, g.spot == 1 ? AQUA : APRICOT);
  else if (tuckAvailable(&g))
    prompt(g.turns == 1 ? "Hold {up}   {jump} Double" : "Hold {up}   {jump} Triple", x, y - 29, 28);
  else
    prompt(gate == 1      ? "Release  {up}"
           : g.turns == 3 ? "Triple   Hold {up}"
           : g.turns == 2 ? "Double   Hold {up}"
                          : "Hold  {up}  to flip",
           x, y - 29, 31);
  box(x, y + 27, width, 7, C(0x48566bff));
  float left = (float)openFlip(&g) / g.flip, right = (float)closeFlip(&g) / g.flip;
  box(x + width * ((left + right) * .5f - .5f), y + 27, width * (right - left), 8, AQUA);
  float u = (g.tick - g.flipStart) / (float)g.flip;
  box(x + width * (u - .5f), y + 27, 7, 21, CW_WHITE);
}
// The metre counter moves only above open air. Leave the centre of
// the screen clear for the line back to the landing.
static void cliffHud(void) {
  if (g.route != CROWNLINE)
    return;
  const CliffGap *cut = &g.gap;
  int i = cut->pending  ? cut->pending - 1
          : cut->notice ? cut->site - 1
          : cut->flight ? cut->flight - 1
                        : crossingAt(g.s);
  if (i < 0 || (g.jump.id && g.jump.id != notches[i].spot + 1))
    return;
  char text[72];
  float room = trailEdge(g.route, g.s) + g.x;
  float t = (notches[i].start - g.s) / fmaxf(1, g.speed);
  int x = 305, y = 790;
  if (cut->pending) {
    box(x, y, 470, 94, INK);
    snprintf(text, sizeof text, "ROLL OUT    %.1f m", cut->metres);
    label(heavy, text, x, y - 11, 29, 0, CW_WHITE);
    box(x, y + 23, 404, 6, C(0x455867ff));
    float fill = 404.f * (ROLLOUT - cut->rollout) / ROLLOUT;
    if (fill > 0)
      box(x - 202 + fill * .5f, y + 23, fill, 6, AQUA);
    return;
  }
  if (cut->notice) {
    snprintf(text, sizeof text, "%s   %.1f m", newGap ? "BEST GAP" : "CLIFF GAP", cut->last);
    box(x, y, 470, 77, INK);
    if (!g.practice && g.gap.runs == NOTCHES)
      snprintf(text, sizeof text, "ALL SEVEN   /   SOLAR");
    label(heavy, text, x, y, 34, 0, AQUA);
    return;
  }
  if (cut->flight && (room < 0 || cut->metres)) {
    box(x, y, 470, 102, INK);
    snprintf(text, sizeof text, "OVER THE EDGE    %.1f m", cut->metres);
    label(heavy, text, x, y - 18, 27, 0, cut->metres >= CLIFF_MIN ? AQUA : CW_WHITE);
    if (room < 0)
      prompt("Steer back  {right}", x, y + 7, 26);
    else
      label(heavy, "OVER LAND", x, y + 21, 22, 1, AQUA);
  } else if (!g.bike.airTicks && t > 0 && t < 1.28f && g.bike.speed > 9 && !g.rear) {
    box(x, y, 470, 102, INK);
    label(heavy, "CLIFF GAP", x, y - 18, 27, 1, APRICOT);
    if (g.x > -.98f)
      prompt("{left}   Outside line", x, y + 7, 26);
    else if (t < .47f)
      prompt("Hop   {jump}", x, y + 7, 26);
    else
      label(heavy, "HOLD YOUR LINE", x, y + 22, 22, 1, AQUA);
  }
}
static void jumpHud(void) {
  const Takeoff *spot = &takeoffs[g.jump.id - 1];
  char title[96];
  int x = 1627;
  box(x, 132, 478, 170, INK);
  snprintf(title, sizeof title, "%s    /    %.2f m", spot->name, .01f * spot->target);
  label(heavy, title, x, 79, 30, 0, CW_WHITE);
  if (g.jump.landing) {
    if (g.jump.rank) {
      snprintf(title, sizeof title, "%s     %.2f m", g.jump.trick > 2 ? flipName() : awardName[g.jump.rank],
               .01f * g.jump.peak);
      label(heavy, title, x, 154, 41, 0, jumpColour(g.jump.rank));
    } else
      label(heavy, "MISSED", x, 151, 38, 1, APRICOT);
    return;
  }
  if (g.jump.launch) {
    if (g.flip && !g.spot)
      flipTiming(x, 283, 448);
    int left = g.bike.span - g.bike.airTicks;
    bool ready = pumpWindow(&g);
    snprintf(title, sizeof title, "%.2f m", g.jump.peak * .01f);
    label(heavy, title, x - 102, 147, 39, -1, g.jump.peak >= spot->target ? AQUA : CW_WHITE);
    if (g.flip && g.spot < 0)
      label(heavy, g.spot == -1 ? "EARLY" : "LATE", x + 110, 147, 30, 1, APRICOT);
    else if (g.pumpReady)
      label(heavy, "LOADED", x + 110, 147, 29, 1, AQUA);
    else if (ready)
      prompt("{down}  Pump", x + 110, 131, 30);
    else if (trailFlipWindow(&g))
      prompt("Hold {up}  Flip", x + 106, 131, 27);
    else if (g.flip && g.spot == 1)
      label(heavy, "SPOTTED", x + 110, 147, 26, 1, AQUA);
    else {
      snprintf(title, sizeof title, "%.2f s", g.bike.airTicks / 60.f);
      label(heavy, title, x + 110, 147, 32, 0, MIST);
    }
    float fraction = fminf(1, fmaxf(0, left / 60.f));
    box(x, 193, 406, 7, C(0x48566bff));
    box(x - 128.5f, 193, 149, 7, AQUA);
    box(x - 203 + 406 * fraction, 193, 7, 21, CW_WHITE);
  } else {
    float d = lipDistance(&g);
    float left = ticksToLip(&g);
    bool ready = hopWindow(&g);
    if (ready)
      prompt("{jump}   Jump now", x, 125, 37);
    else if (left > spot->early && left <= 34)
      prompt("{jump}   Get ready", x, 125, 34);
    else {
      snprintf(title, sizeof title, d >= 0 ? "%d m TO LIP" : "LAND IT", (int)ceilf(d));
      label(heavy, title, x, 145, 35, .5f, APRICOT);
    }
    // The moving pin and the green segment use exactly the same
    // scale as the prompt, even at the narrow crests.
    float step = 406.f / 72;
    float centre = x + 203 - 12 * step;
    float pin = centre - fminf(60, fmaxf(-12, left)) * step;
    box(x, 193, 406, 7, C(0x48566bff));
    box(centre + (spot->late - spot->early) * step * .5f, 193, (spot->early + spot->late) * step,
        ready ? 12 : 8, AQUA);
    box(pin, 193, 7, 21, CW_WHITE);
  }
}
static void jumpCard(void) {
  if (!replayHUD)
    return;
  BigAir j = liveBike.jump;
  char text[80];
  const Takeoff *spot = &takeoffs[j.id - 1];
  box(335, 160, 536, 222, INK);
  railTitle(heavy, spot->name, 101, 89, 30, .3f, CW_WHITE);
  railTitle(heavy, j.rank ? awardName[j.rank] : "MISSED", 401, 89, 29, .7f, jumpColour(j.rank));
  snprintf(text, sizeof text, "%.2f m", j.peak * .01f);
  railTitle(heavy, text, 97, 158, 65, -1, CW_WHITE);
  if (j.launch)
    snprintf(text, sizeof text, "%.2f s", (j.landing - j.launch) / 60.f);
  else
    snprintf(text, sizeof text, "—");
  railTitle(heavy, text, 402, 166, 38, 0, MIST);
  snprintf(text, sizeof text, "%s    %.2f m     /     %s", jumpNew ? "NEW BEST" : "BEST", jumpBest * .01f,
           j.trick == -1   ? "Hold longer"
           : j.trick == -2 ? "Release earlier"
           : j.missed      ? "Try the green marker"
           : j.rank == 1   ? "Beat the target"
           : j.rank == 2   ? "Pump for gold"
           : unlockedVolt  ? "Volt unlocked"
           : j.trick >= 5  ? "Triple + pump"
           : j.trick >= 3  ? "Double + pump"
           : j.trick == 2  ? "Off axis + pump"
           : j.trick == 1  ? "Flip + pump"
           : j.whip        ? "Whip + pump"
                           : "Clean pump");
  railTitle(sans, text, 101, 230, 25, 0, AQUA);
  if (liveBike.gap.runs && j.rank) {
    box(335, 324, 536, 82, INK);
    snprintf(text, sizeof text, "%s    %.1f m", newGap ? "NEW BEST GAP" : "CLIFF GAP", liveBike.gap.last);
    railTitle(heavy, text, 101, 324, 32, .7f, APRICOT);
  }
  box(960, 965, 1630, 114, INK);
  prompt("{pedal}  Retry     {brake}  Replay     {jump}  Jumps     {camera}  Lens     {display}  HUD     "
         "{back}  Routes",
         960, 949, 32);
}
