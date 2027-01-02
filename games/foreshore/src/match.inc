static void keepFrame(void) { finishCam.frames[finishCam.count++ % HISTORY] = g; }
static void startHeat(int card) {
  if (cup.state == CUP_RIDE)
    pursuitStart(&match, &g, &cup);
  else if (card < 0)
    nextHeat(&match, &g);
  else
    newMatch(&match, &g, chosen, card);
  finishCam.count = finishCam.active = finishTicks = lensNotice = 0;
  wipeMarks();
  skateTrace(&g);
  keepFrame();
  impact(TIMER, .23f, .713f);
  cw_input_rumble(0, .068f, .119f, 43);
}
// Return true for lead-in ticks whose controls and feedback belong to
// the starter. The regular riding feedback takes over on the signal.
static bool stepHeat(float steer, uint8_t keys) {
  int roll = match.roll;
  raceHeat(&match, &g, steer, keys);
  keepFrame();
  if (roll) {
    skateTrace(&g);
    if (!match.roll) {
      impact(TIMER, .344f, 1.173f);
      cw_input_rumble(0, .13f, .194f, 72);
    } else if (match.roll % 30 == 0)
      impact(TIMER, .23f, .713f);
    return true;
  }
  if (g.phase != RIDING) {
    if (matchOver(&match))
      nextCard = (match.card + 1) % SPRINTS;
    if (g.phase == WON)
      impact(TIMER, .329f, match.wins == 2 ? 1.351f : 1.127f);
    else if (g.phase == BEATEN)
      impact(KICK, .314f, .697f);
  }
  return false;
}

// A sprint replay includes the last 2.5 seconds, even for a crash.
// Rebuild from the warm part of the ring when seeking backwards.
static void finishSeek(int to) {
  int first = finishCam.first, last = finishCam.count - 1;
  if (to < first)
    to = first;
  if (to > last)
    to = last;
  if (to == finishCam.frame)
    return;
  int from = finishCam.frame + 1;
  if (to != from) {
    from = to - 68;
    if (from < 0)
      from = 0;
    wipeMarks();
  }
  for (int i = from; i <= to; i++) {
    finishCam.run = finishCam.frames[i % HISTORY];
    skateTrace(&finishCam.run);
  }
  finishCam.frame = to;
  if (to == last)
    finishCam.paused = 1;
}
static void reviewSprint(void) {
  finishCam.active = 1;
  finishCam.first = finishCam.count > FINISH_FRAMES ? finishCam.count - FINISH_FRAMES : 0;
  finishCam.frame = -2;
  finishCam.hidden = finishCam.half = finishCam.paused = 0;
  finishCam.camera = 3;
  finishSeek(finishCam.first);
  cw_input_rumble_stop(0);
}
static void finishInput(void) {
  if (cw_action_just_pressed(0, buttons[4])) {
    finishCam.active = 0;
    return;
  }
  if (cw_action_just_pressed(0, buttons[5]))
    finishCam.camera = (finishCam.camera + 1) % 4;
  if (cw_action_just_pressed(0, buttons[6]))
    finishCam.hidden = !finishCam.hidden;
  if (cw_action_just_pressed(0, buttons[2])) {
    if (finishCam.frame + 1 >= finishCam.count) {
      finishSeek(finishCam.first);
      finishCam.paused = 0;
    } else
      finishCam.paused = !finishCam.paused;
    finishCam.half = 0;
    return;
  }
  int nudge = cw_action_pressed(0, buttons[1]) - cw_action_pressed(0, buttons[0]);
  if (nudge) {
    finishCam.paused = 1;
    finishSeek(finishCam.frame + nudge);
    return;
  }
  if (!finishCam.paused && ++finishCam.half == 2) {
    finishCam.half = 0;
    finishSeek(finishCam.frame + 1);
  }
}
