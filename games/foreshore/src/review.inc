// Replays have their own camera and clock. The result, saved line,
// lesson state, haptics and live steering are never simulated again.
static void seekReview(int tick) {
  wipeMarks();
  if (tick < replay.first)
    tick = replay.first;
  seekRide(&recording, &replay.run, tick, skateTrace);
  replay.subTick = 0;
  if (replay.run.ticks == recording.length)
    replay.paused = 1;
}
static void beginReview(int guide) {
  visorView = lensNotice = 0;
  headTurn = headDip = 0;
  memset(&replay, 0, sizeof replay);
  drill = (Drill){0};
  replay.active = 1;
  replay.rate = halfSpeedGuide(guide) ? 2 : 1;
  replay.guide = guide;
  replay.camera = guide ? 0 : 3;
  if (guide)
    replay.first = recordGuide(&recording, guide);
  cw_input_rumble_stop(0);
  seekReview(replay.first);
}

static void takeOver(int mark) {
  replay.active = replay.hidden = 0;
  practiceFinish = 0;
  wipeMarks();
  startDrill(&drill, &recording, replay.guide, mark, skateTrace);
  cw_input_rumble_stop(0);
  impact(TIMER, .234f, .728f);
}
static void drillInput(void) {
  if (cw_action_just_pressed(0, buttons[4])) {
    // Return to the original line, paused on the exact handover frame.
    replay.active = replay.paused = 1;
    replay.seekDir = replay.held = 0;
    seekReview(drill.mark);
    drill = (Drill){0};
    cw_input_rumble_stop(0);
    return;
  }
  if (cw_action_just_pressed(0, buttons[7])) {
    takeOver(drill.mark);
    return;
  }
  if (drill.state == TRY_AGAIN || drill.state == COMPLETED) {
    // A steering correction can still be held at the timing line.
    // Keep that from seeking back while accepting an explicit retry.
    bool retry = cw_action_just_pressed(0, buttons[2]);
    if (drill.settle) {
      drill.settle--;
      if (!drill.cut || !retry)
        return;
    }
    if (drill.run.phase == WON && practiceFinish < 36000)
      practiceFinish++;
    if (retry) {
      if (drill.guide == SLING_PASS && drill.state == COMPLETED) {
        chosen = PACK;
        startRun();
      } else if (drill.guide == GLOVE_TURN && drill.state == COMPLETED)
        beginReview(STAND_TURN);
      else if (drill.guide == STAND_TURN && drill.state == COMPLETED) {
        chosen = SLIDE_JAM;
        startRun();
      } else if (drill.guide == LEFT_PASS && drill.state == COMPLETED)
        beginReview(FINAL_BEND);
      else if (drill.guide == FINAL_BEND && drill.state == COMPLETED) {
        chosen = OPEN;
        startRun();
      } else
        takeOver(drill.mark);
    } else if (!drill.guide && drill.mark > 0 && cw_action_just_pressed(0, buttons[0])) {
      takeOver(drill.mark - 180);
    }
    return;
  }
  cameraInput();
  stick = steering();
  bool countdown = drill.state == COUNTDOWN;
  float from = drill.run.s;
  bool moved = drillStep(&drill, &recording, stick, ridingButtons());
  Race *r = &drill.run;
  if (moved)
    skateTrace(r);
  if (countdown) {
    if (!drill.countdown) {
      impact(TIMER, .322f, 1.234f);
      cw_input_rumble(0, .129f, .227f, 66);
    } else if (drill.countdown % 30 == 0)
      impact(TIMER, .234f, .728f);
    return;
  }
  if (!moved)
    return;
  if (drill.corner && r->jam.completed < drill.corner && r->notice == 75)
    return;
  if (jamCue(r, from) || slingCue(r))
    return;
  if (drill.state == TRY_AGAIN) {
    impact(r->phase == BEATEN ? KICK : HIT, .469f, .956f);
    cw_input_rumble(0, .41f, .18f, 136);
  } else if (drill.state == COMPLETED) {
    impact(SNAP, .36f, 1.11f);
    cw_input_rumble(0, .21f, .36f, 131);
  } else if (r->notice == 75 && r->event >= THROUGH) {
    impact(r->event == WIDE ? KICK : TIMER, .267f, r->event == CENTRE ? 1.18f : .84f);
    cw_input_rumble(0, .085f, .265f, 71);
  } else if (r->drift == 12)
    cw_input_rumble(0, .154f, .284f, 71);
}
static void reviewInput(void) {
  if (cw_action_just_pressed(0, buttons[4])) {
    replay.active = 0;
    if (replay.guide) {
      replay.guide = replay.first = 0;
      begin(1, NULL);
      return;
    }
    // Restore the skid and loose gravel on a crash frame.
    seekReview(recording.length);
    trace.run = &g;
    return;
  }
  if (cw_action_just_pressed(0, buttons[7])) {
    // For a guided corner the player always gets the whole example.
    // Personal replays resume from the exact frame on the timeline.
    takeOver(replay.guide ? replay.first : replay.run.ticks);
    return;
  }
  if (cw_action_just_pressed(0, buttons[6]))
    replay.hidden = !replay.hidden;
  if (cw_action_just_pressed(0, buttons[5]))
    replay.camera = (replay.camera + 1) % 4;
  if (cw_action_just_pressed(0, buttons[3])) {
    if (replay.guide && replay.guide != SLING_PASS) {
      if (slideLesson(replay.guide))
        beginReview(replay.guide == GLOVE_TURN ? STAND_TURN : GLOVE_TURN);
      else
        beginReview(replay.guide == LEFT_PASS ? FINAL_BEND : LEFT_PASS);
      return;
    }
    replay.rate = replay.rate == 4 ? 1 : replay.rate * 2;
    replay.subTick = 0;
  }
  if (cw_action_just_pressed(0, buttons[2])) {
    if (replay.run.ticks == recording.length) {
      seekReview(0);
      replay.paused = 0;
    } else
      replay.paused = !replay.paused;
    return;
  }
  // Skip three seconds in motion. In pause mode a tap moves exactly
  // one simulation tick so the rider can inspect a line or a close pass.
  float axis = cw_input_axis(0, buttons[0], buttons[1]);
  int dir = (axis > .57f) - (axis < -.57f);
  if (dir != replay.seekDir) {
    replay.seekDir = dir;
    replay.held = 0;
  }
  if (dir) {
    int hold = replay.held++;
    if (!hold || (hold >= 21 && (hold - 21) % (replay.paused ? 4 : 13) == 0)) {
      int step = replay.paused ? 1 : 180;
      seekReview(replay.run.ticks + dir * step);
      return;
    }
  }
  if (replay.paused || ++replay.subTick < replay.rate)
    return;
  replay.subTick = 0;
  if (playRide(&recording, &replay.run))
    skateTrace(&replay.run);
  if (replay.run.ticks == recording.length)
    replay.paused = 1;
}
