// The balance indicator replaces the airtime display on rear contact.
// Keep the trail clear and the pitch marker in the rider's peripheral view.
static void manualHud(void) {
  char text[64];
  if (g.rear) {
    box(1685, 228, 370, 128, INK);
    bool ready = g.manualDistance >= 4 && g.manualTicks >= 18;
    bool high = g.frontLift >= MANUAL_WARNING;
    cw_color ink = g.overBalance || high ? APRICOT : ready ? AQUA : CW_WHITE;
    bool crossing = g.skim.state == FORD_MANUAL || g.skim.state == FORD_EXIT;
    snprintf(text, sizeof text, "%s    %.1f m", crossing ? "SKIM" : "MANUAL", g.manualDistance);
    label(heavy, text, 1685, 189, 29, .3f, ink);
    box(1685, 224, 324, 9, C(0x48627aff));
    box(1652, 224, 140, 9, AQUA);
    box(1796, 224, 102, 9, ORANGE);
    box(1523 + 324 * g.frontLift, 224, 7, 22, CW_WHITE);
    if (g.overBalance)
      label(heavy, g.washout ? "TOO FAR" : "SET DOWN", 1685, 260, 23, 1, APRICOT);
    else if (g.skim.state == FORD_EXIT) {
      if (g.holdJump)
        prompt("Release {jump}", 1685, 247, 26);
      else
        label(heavy, "Set down", 1685, 260, 25, 1, AQUA);
    } else if (g.skim.state == FORD_MANUAL && !high)
      prompt("Hold {jump} across", 1685, 247, 26);
    else if (!g.holdJump)
      prompt("Tap {jump} to keep up", 1685, 247, 25);
    else if (high)
      prompt("Release {jump}", 1685, 247, 27);
    else
      prompt(ready ? "Feather {jump} to balance" : "Hold {jump}", 1685, 247, 25);
  } else {
    if (!g.washout && g.manualEntry != MANUAL) {
      const char *entry = g.manualEntry == WHIP_PUMP ? "WHIP + PUMP + MANUAL"
                          : g.manualEntry == WHIP    ? "WHIP + MANUAL"
                                                     : "PUMP + MANUAL";
      box(1685, 218, 370, 108, INK);
      label(heavy, entry, 1685, 193, 25, .21f, APRICOT);
      snprintf(text, sizeof text, "%s    %.1f m", newManual ? "NEW BEST" : "CARRIED", g.lastManual);
      label(heavy, text, 1685, 239, 30, .41f, newManual ? AQUA : CW_WHITE);
      return;
    }
    box(1685, 204, 370, 80, INK);
    if (g.washout)
      label(heavy, "TOO FAR BACK", 1685, 204, 28, 1, APRICOT);
    else {
      snprintf(text, sizeof text, "%s    %.1f m", newManual ? "NEW BEST" : "MANUAL", g.lastManual);
      label(heavy, text, 1685, 204, 29, .41f, newManual ? AQUA : CW_WHITE);
    }
  }
}

// Let the rider see the release cue by the speed readout. The thin
// bar is time left to catch after release, then time to change sides.
static void slideHud(void) {
  char text[64];
  bool turning = g.driftTicks > 0;
  bool waiting = g.driftCatch == SLIDE_CATCH;
  bool link = turning && g.skidTime && g.skidSide * g.drift < 0;
  float total = turning ? g.skidRun + (link ? g.skidChain : 0) : g.skidChain;
  int links = turning ? (link ? g.skidCount + 1 : 1) : g.skidCount;
  box(1685, 218, 370, 108, INK);
  if (links > 1)
    snprintf(text, sizeof text, "%d SLIDES    %.1f m", links, total);
  else
    snprintf(text, sizeof text, "SLIDE    %.1f m", total);
  label(heavy, text, 1685, 191, 28, .17f, turning ? CW_WHITE : AQUA);
  if (turning && g.driftCatch)
    prompt(g.drift > 0 ? (waiting ? "Release {brake} and turn {left}" : "Turn {left} to catch")
                       : (waiting ? "Release {brake} and turn {right}" : "Turn {right} to catch"),
           1685, 216, 25);
  else if (turning)
    prompt("Hold {brake} and steer", 1685, 216, 25);
  else if (g.skidTime > SLIDE_LINK - SLIDE_REPORT)
    label(heavy, newSkid ? "NEW BEST" : "CAUGHT", 1685, 229, 23, 1, APRICOT);
  else
    prompt(g.skidSide > 0 ? "Link {brake} + {left}" : "Link {brake} + {right}", 1685, 216, 25);
  float time = turning ? (g.driftCatch ? g.driftCatch / (float)SLIDE_CATCH
                                       : fminf(.95f, g.driftTicks / (float)SLIDE_LOAD))
                       : g.skidTime / (float)SLIDE_LINK;
  box(1685, 256, 322, 6, C(0x48627aff));
  box(1524 + 161 * time, 256, 322 * time, 6, turning && g.driftCatch ? APRICOT : AQUA);
}

// The moment the bike rolls over the high point, the prompt and
// controller pulse change together. The marker follows the descent.
static bool ridingBerm(void) {
  return !g.bike.airTicks &&
         (g.berm.notice || g.berm.load ||
          (g.bankHeight > .18f && !g.berm.cooldown && g.bike.speed > 4.2f && g.brakePull < .12f));
}
static void bermHud(void) {
  if (g.berm.notice) {
    char text[56];
    snprintf(text, sizeof text, "BERM   +%.1f km/h", 3.6f * g.berm.gain);
    box(1685, 195, 370, 62, INK);
    label(heavy, text, 1685, 195, 30, .5f, AQUA);
    return;
  }
  box(1685, 201, 370, 74, INK);
  if (canTransfer(&g)) {
    prompt(bankSide(g.route) > 0 ? "{left} + {jump}   Transfer" : "{right} + {jump}   Transfer", 1685, 180,
           28);
    if (g.berm.ready) {
      box(1685, 263, 370, 50, INK);
      prompt("Release {down} to pump", 1685, 248, 25);
    }
  } else if (g.berm.ready)
    prompt("Release  {down}  now", 1685, 180, 30);
  else if (g.berm.load >= BERM_PRESS && g.berm.peak >= .227f)
    label(heavy, "ROLL BACK IN", 1685, 195, 29, .6f, APRICOT);
  else
    prompt("Hold  {down}  on bank", 1685, 180, 29);
  float fill = g.berm.ready ? fminf(1, g.bankHeight / g.berm.peak) : g.berm.load / (float)BERM_PRESS;
  box(1685, 225, 330, 6, C(0x48627aff));
  if (fill > 0)
    box(1520 + 165 * fill, 225, 330 * fill, 6, g.berm.ready ? AQUA : APRICOT);
}

// The strip looks forward with the player. The amber end is the
// exposed edge and the blue interval marks the possible landing zone.
static void transferHud(void) {
  const Transfer *t = &g.transfer;
  char text[48];
  int side = bankSide(g.route);
  box(1685, 217, 370, 106, INK);
  if (t->notice) {
    if (t->last) {
      snprintf(text, sizeof text, "%s  %.2f m", newTransfer ? "NEW BEST" : "TRANSFER", t->last);
      label(heavy, text, 1685, 193, 29, .24f, AQUA);
      snprintf(text, sizeof text, "+%.1f km/h", 3.6f * t->gain);
      label(heavy, text, 1685, 236, 28, .3f, CW_WHITE);
    } else {
      label(heavy, "TRANSFER MISSED", 1685, 193, 28, .3f, APRICOT);
      label(sans, t->across < TRANSFER_MIN ? "Jump farther across" : "Turn uphill on landing", 1685, 236, 25,
            .2f, CW_WHITE);
    }
    return;
  }
  bool turn = t->roll || g.bike.span - g.bike.airTicks <= 19;
  if (turn)
    prompt(side > 0 ? "Turn uphill  {right}" : "Turn uphill  {left}", 1685, 177, 28);
  else
    label(heavy, "LAND IN BLUE", 1685, 190, 27, .6f, AQUA);
  float rim = trailEdge(g.route, g.s);
  float width = fmaxf(.01f, t->from + rim);
  float target = fmaxf(TRANSFER_MIN, t->from + .32f);
  float fraction = fminf(1, fmaxf(0, t->across / width));
  float here = 1685 + side * (155 - 310 * fraction);
  box(1685, 226, 310, 8, C(0x48627aff));
  if (target < width) {
    float w = 310 * (1 - target / width);
    box(1685 - side * (155 - .5f * w), 226, w, 8, AQUA);
  }
  box(1685 - side * 155, 226, 7, 21, APRICOT);
  box(here, 226, 6, 22, CW_WHITE);
  if (t->roll)
    snprintf(text, sizeof text, "%.2f m   /   HOLD THE TURN", t->across);
  else
    snprintf(text, sizeof text, "%.2f m   /   %.2f m TO DROP", t->across, fmaxf(0, width - t->across));
  label(heavy, text, 1685, 250, 19, .22f, CW_WHITE);
}
// Show the amount of dirt left between the contact patch and the
// drop. The direction to turn back depends on the side of the mountain.
static bool ridingEdge(void) {
  if (!g.trail || g.jump.id || g.bike.airTicks || g.sideways)
    return false;
  float towards = bankSide(g.route) * g.x;
  return g.rim.metres || g.rim.notice ||
         (!g.rim.cooldown && g.bike.speed >= 5 && g.brakePull < .12f && towards < -.47f &&
          trailEdge(g.route, g.s) + towards < EDGE_WIDTH + .45f);
}
static void edgeHud(void) {
  const EdgeRun *e = &g.rim;
  char text[64];
  box(1685, 217, 370, 106, INK);
  if (e->notice) {
    snprintf(text, sizeof text, "%s   %.1f m", newEdge ? "BEST EDGE" : "EDGE", e->last);
    label(heavy, text, 1685, 196, 30, .5f, AQUA);
    snprintf(text, sizeof text, "+%.1f km/h", 3.6f * e->gain);
    label(heavy, text, 1685, 236, 28, .5f, CW_WHITE);
    return;
  }
  float room = trailEdge(g.route, g.s) + bankSide(g.route) * g.x;
  float fill = fminf(1, e->metres / EDGE_LENGTH);
  if (e->ready)
    prompt(bankSide(g.route) > 0 ? "Carve right  {right}" : "Carve left  {left}", 1685, 179, 29);
  else
    prompt("Hold  {down}  or  {tuck}    3 m", 1685, 179, 29);
  snprintf(text, sizeof text, "%.1f m", floorf(e->metres * 10) * .1f);
  label(heavy, text, 1579, 228, 25, .6f, e->ready ? AQUA : CW_WHITE);
  snprintf(text, sizeof text, "%d cm  TO DROP", (int)(room * 100));
  label(heavy, text, 1744, 228, 22, .15f, room < .34f ? APRICOT : CW_WHITE);
  box(1685, 253, 330, 6, C(0x48627aff));
  if (fill > 0)
    box(1520 + 165 * fill, 253, 330 * fill, 6, e->ready ? AQUA : APRICOT);
}

// Lead into the manual from dry ground. Once balanced, give the same
// controls and warning line as a normal manual, with the far bank as cue.
static bool fordGuide(void) {
  if (g.skim.notice)
    return true;
  float frames = ticksToFord(&g);
  return frames > 0 && frames < 146 && !g.rear && !g.bike.airTicks && !g.berm.load && !g.transfer.roll &&
         !g.driftTicks;
}
static void fordHud(void) {
  char text[64];
  bool scored = g.skim.state == FORD_SCORED;
  if (g.skim.notice) {
    box(1685, 216, 370, 104, INK);
    label(heavy, scored ? (newSkim ? "SKIM    /    NEW BEST" : "SKIM    /    BOOST") : "SKIM    /    MISSED",
          1685, 194, 25, 1, scored ? AQUA : APRICOT);
    if (scored)
      snprintf(text, sizeof text, "%.1f km/h    %.1f m", .1f * roundf(36 * g.skim.speed), g.lastManual);
    else
      snprintf(text, sizeof text, "Keep the front up");
    label(heavy, text, 1685, 238, 29, .61f, CW_WHITE);
    return;
  }
  float ticks = ticksToFord(&g);
  bool sweet = ticks >= SKIM_LATE && ticks <= SKIM_EARLY;
  box(1685, 224, 370, 120, INK);
  if (bestSkim)
    snprintf(text, sizeof text, "SKIM    %.1f km/h", .1f * bestSkim);
  else
    snprintf(text, sizeof text, "STREAM SKIM");
  label(heavy, text, 1685, 189, 26, 1, sweet ? AQUA : CW_WHITE);
  float start = 1523, step = 324.f / 100;
  box(1685, 221, 324, 8, C(0x48627aff));
  box(start + step * (100 - .5f * (SKIM_LATE + SKIM_EARLY)), 221, step * (SKIM_EARLY - SKIM_LATE), 8, AQUA);
  box(start + step * (100 - fminf(ticks, 100)), 221, 7, 21, CW_WHITE);
  if (ticks >= SKIM_LATE)
    prompt(sweet ? "Hold  {jump}  now" : "Hold  {jump}  in green", 1685, 240, 26);
  else
    label(heavy, "Ride through", 1685, 252, 25, .3f, CW_WHITE);
}
