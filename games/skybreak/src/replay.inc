// Watch the most recent six seconds without branching into practice.
// Preserve the live state separately so even a full history keeps its
// oldest restorable frame, and leave the rival's line untouched.
static Ride liveBike, liveSave;
static ContactSample liveTrack[FIELD][TRAIL_TICKS];
static int replayHUD, replayRun, replayHalf, replayHeld;
static int replayEnd(void) {
  // A crash has no on-trail pose beyond the last pre-impact tick.
  return liveBike.phase == FALL ? latest : liveBike.tick;
}
#include "trackside.inc"
static void watchFrame(int tick) {
  if (tick >= liveBike.tick) {
    g = liveBike;
    checkpoint = liveSave;
    memcpy(track, liveTrack, sizeof track);
  } else {
    seekRide(tick);
    g.practice = liveBike.practice;
    reviewing = 0;
  }
}
static bool replayInput(const bool *tap, const bool *held) {
  if (!replay) {
    if (g.phase == SELECT || waitingToRide || reviewing) {
      replayHeld = 0;
      return false;
    }
    // Do not flash the instruments for 21 frames when the player
    // holds Display to enter replay from a clean view. A short press
    // only becomes a toggle on release. Ignore a held menu button.
    if (!held[7]) {
      if (replayHeld > 0 && replayHeld < 22) {
        if (atLine() || g.phase == FALL)
          finishHidden ^= 1;
        else
          hideDisplay ^= 1;
      }
      replayHeld = 0;
      return false;
    }
    if (!replayHeld && !tap[7])
      return false;
    if (++replayHeld != 22 || g.tick <= oldest)
      return false;
    liveBike = g;
    liveSave = checkpoint;
    memcpy(liveTrack, track, sizeof track);
    replay = replayHUD = 1;
    replayHeld = replayRun = replayHalf = replayShot = 0;
    orbitYaw = .88f * bankSide(g.route);
    orbitRange = 3.6f;
    if (g.phase != RACING) {
      watchFrame(replayEnd() - 125);
      replayRun = 1;
    }
    stopBeds();
    return true;
  }
  if (tap[2] || tap[5]) {
    watchFrame(liveBike.tick);
    replay = replayRun = replayShot = 0;
    return true;
  }
  if (tap[7])
    replayHUD ^= 1;
  if (tap[6]) {
    replayShot = (replayShot + 1) % SHOTS;
    if (replayShot == TRACKSIDE) {
      tracksideStation = g.s;
      tracksideFrame = 4.3f;
    }
  }
  if (replayShot == TRACKSIDE) {
    // Pick a place to stand, then hold that spot through play and scrub.
    // Raise or lower magnification independently of the orbit settings.
    float shift = held[1] - held[0];
    float previous = tracksideStation;
    tracksideStation =
        fminf(liveBike.s, fmaxf(history[oldest % HISTORY].bike.s, tracksideStation + .232f * shift));
    if (tap[6] || tracksideStation != previous)
      tracksideEye = chooseTripod(tracksideStation);
    tracksideFrame = fminf(10.8f, fmaxf(2.56f, tracksideFrame + .074f * (held[8] - held[9])));
  } else {
    orbitYaw = fminf(1.53f, fmaxf(-1.53f, orbitYaw + .027f * (held[1] - held[0])));
    orbitRange = fminf(7.2f, fmaxf(2.03f, orbitRange + .061f * (held[8] - held[9])));
  }
  if (tap[4]) {
    replayRun ^= 1;
    if (replayRun && g.tick == replayEnd())
      watchFrame(oldest);
  }
  if (held[3] && liveBike.jump.rolled < ROLLOUT) {
    replayRun = 0;
    watchFrame(g.tick - (tap[3] ? 1 : 3));
  } else if (replayRun && (replayHalf ^= 1)) {
    if (g.tick < replayEnd())
      watchFrame(g.tick + 1);
    if (g.tick == replayEnd())
      replayRun = 0;
  }
  return true;
}
static void replayPanel(void) {
  if (!replayHUD)
    return;
  char text[72];
  box(960, 956, 1730, 159, INK);
  const char *lens[] = {"ORBIT", "TELEPHOTO", "TRACKSIDE"};
  snprintf(text, sizeof text, "REPLAY    /    %s    /    %s      %.2f s", lens[replayShot],
           replayRun ? "HALF SPEED" : "PAUSED", (g.tick - replayEnd()) / 60.f);
  label(heavy, text, 960, 908, 32, 2, CW_WHITE);
  float fraction = (float)(g.tick - oldest) / fmaxf(1, replayEnd() - oldest);
  box(960, 949, 1340, 6, C(0x546878ff));
  if (fraction > 0)
    box(290 + 670 * fraction, 949, 1340 * fraction, 6, ORANGE);
  box(290 + 1340 * fraction, 949, 6, 18, CW_WHITE);
  if (replayShot == TRACKSIDE)
    prompt("{left} {right}  Move    {up} {down}  Zoom    {camera}  Lens    {brake}  Rewind    {jump}  Play / "
           "pause    {display}  HUD    {pedal}  Return",
           960, 977, 30);
  else
    prompt(
        "{left} {right}  Orbit     {up} {down}  Distance     {camera}  Lens     {brake}  Rewind     {jump}  "
        "Play / pause     "
        "{display}  HUD     {pedal}  Return",
        960, 977, 30);
}
