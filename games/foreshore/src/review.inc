// Replays have their own camera and clock. The result, saved line,
// lesson state, haptics and live steering are never simulated again.
static void seekReview(int tick) {
  wipeMarks();
  seekRide(&recording, &replay.run, tick, skateTrace);
  replay.subTick = 0;
  if (replay.run.ticks == recording.length)
    replay.paused = 1;
}
static void beginReview(void) {
  memset(&replay, 0, sizeof replay);
  replay.active = replay.rate = 1;
  replay.camera = 3;
  cw_input_rumble_stop(0);
  seekReview(0);
}
static void reviewInput(void) {
  if (cw_action_just_pressed(0, buttons[4])) {
    replay.active = 0;
    // Restore the skid and loose gravel on a crash frame.
    seekReview(recording.length);
    trace.run = &g;
    return;
  }
  if (cw_action_just_pressed(0, buttons[6]))
    replay.hidden = !replay.hidden;
  if (cw_action_just_pressed(0, buttons[5]))
    replay.camera = (replay.camera + 1) % 4;
  if (cw_action_just_pressed(0, buttons[3])) {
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
