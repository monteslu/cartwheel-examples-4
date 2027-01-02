// Keep the stage selector in the existing live attract scene. Only a
// confirmed start consumes a stored checkpoint, never a look at the
// other route or a trip back to the title.
static void previewStage(void) {
  chosen = cupMode(&cup);
  finishCam.active = match.heat = 0;
  firstDemo();
}
static void leaveCup(void) {
  if (cup.state == CUP_SELECT && cup.entry.round && cup.entry.route != book->cup.saved.route) {
    book->cup.saved = cup.entry;
    cw_shell_save_commit();
  }
  chosen = cup.origin;
  begin(1, NULL);
}
static void launchStage(void) {
  bool resume = cupResume(&book->cup);
  if (!startStage(&cup, &book->cup))
    return;
  if (resume)
    cw_shell_save_commit();
  chosen = cupMode(&cup);
  startRun();
  if (cup.entry.round == CUP_FINAL)
    startHeat(0);
}
static void cupReview(void) {
  if (cup.entry.round == CUP_FINAL)
    reviewSprint();
  else
    beginReview(OWN_RUN);
}
static bool cupInput(void) {
  bool go = cw_action_just_pressed(0, buttons[2]);
  bool back = cw_action_just_pressed(0, buttons[4]);
  if (!cup.state) {
    if (g.phase != TITLE || practice.lesson || !cw_action_just_pressed(0, buttons[9]))
      return false;
    enterCup(&cup, &book->cup, chosen);
    previewStage();
    impact(TIMER, .198f, 1.024f);
    return true;
  }
  if (cup.leaving) {
    if (back)
      leaveCup();
    else if (go)
      cup.leaving = 0;
    return true;
  }
  if (cup.state == CUP_SELECT) {
    float raw = cw_input_axis(0, buttons[0], buttons[1]);
    int dir = (raw > .564f) - (raw < -.564f);
    if (go)
      launchStage();
    else if (back)
      leaveCup();
    else if (!menuAxis && dir && cup.entry.round != CUP_FINAL) {
      switchTrack(&cup);
      previewStage();
      menuAxis = dir;
      cw_input_rumble(0, .071f, .116f, 42);
    } else {
      if (fabsf(raw) < .288f)
        menuAxis = 0;
      demoStep();
    }
    return true;
  }
  if (back) {
    if (cup.state == CUP_RESULT && !canAdvance(&cup) && !canRetry(&cup))
      leaveCup();
    else {
      cup.leaving = 1;
      cw_input_rumble_stop(0);
    }
    return true;
  }
  if (cup.state == CUP_RIDE)
    return false;
  if (cw_action_just_pressed(0, buttons[6]) && cupRetry(&cup)) {
    launchStage();
    return true;
  }
  if (cw_action_just_pressed(0, buttons[3])) {
    cupReview();
    return true;
  }
  if (cw_action_just_pressed(0, buttons[7]) && cup.entry.round != CUP_FINAL) {
    cupReview();
    takeOver(recording.length);
    return true;
  }
  if (go) {
    if (cupAdvance(&cup, &book->cup)) {
      cw_shell_save_commit();
      previewStage();
    } else if (canRetry(&cup)) {
      cupRetry(&cup);
      launchStage();
    } else {
      enterCup(&cup, &book->cup, cup.origin);
      previewStage();
    }
    return true;
  }
  if (g.phase == WON && finishTicks < 36000)
    finishTicks++;
  return true;
}
