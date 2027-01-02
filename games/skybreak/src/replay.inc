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
#include "reel.inc"
static int reelTick = -1, toggleOnRelease;
static const char *reelTitle;
static void playHighlight(void) {
  Cut cut = bestMoment();
  reelTick = cut.tick;
  replayShot = reelTitle ? (replayShot + 1) % SHOTS : TRACKSIDE;
  reelTitle = cut.name;
  replayRun = 1;
  replayHalf = 0;
  tracksideStation = reelFrame(cut.tick)->s;
  tracksideFrame = 4.3f;
  if (replayShot == TRACKSIDE)
    tracksideEye = chooseTripod(tracksideStation);
  watchFrame(cut.tick - 76);
}
// Only a forward step makes sound. Seeking, scrubbing and changing lenses
// never replay an impact or feed anything back to the live bike.
static float microphoneDistance(void) {
  if (replayShot != TRACKSIDE)
    return replayShot == TELEPHOTO ? 7 : orbitRange;
  P d = t3_vec3_sub(sightBike(&g), tracksideEye);
  return sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
}
static void rollFilm(void) {
  float s = g.s, height = g.height;
  float before = microphoneDistance();
  watchFrame(g.tick + 1);
  float range = microphoneDistance();
  // Pitch follows the change in source distance, measured using the
  // same eye on both frames so a tripod move cannot detune the bike.
  float radial = fminf(51, fmaxf(-51, 60 * (before - range)));
  float pitch = .5f * 343 / (343 - radial);
  float reach = 1 / sqrtf(1 + range * range / 155);
  float speed = turnProgress(roadSpeed() / (g.trail ? 29.f : 51.f));
  float pan =
      replayShot == TRACKSIDE ? -.38f * bankSide(g.route) * radial / (7 + fabsf(radial)) : -.18f * g.lean;
  float off = turnProgress(g.height * 4.7f);
  float contact = reach * (1 - off);
  if (g.route == CROWNLINE) {
    float s = replayShot == TRACKSIDE ? tracksideStation : g.s;
    float metres = courseRun(CROWNLINE, springStation) - courseRun(CROWNLINE, s);
    cw_voice_set_volume(waterfall, .37f / (1 + .017f * metres * metres));
    cw_voice_set_pitch(waterfall, .562f);
    cw_voice_set_pan(waterfall, .37f * tanhf(metres * .19f));
    crossWater(reach, pitch, false);
  }
  // Leave some mountain wind at the microphone as the freehub recedes.
  float gust = tuftField(g.s * .15f, g.tick * .004f);
  rushGain += .17f * (.143f + .033f * gust + reach * (.16f * speed + .14f * off) - rushGain);
  hubGain += .25f * (reach * (.079f + .13f * off) * speed - hubGain);
  soilGain += .39f * (contact * (.07f + .39f * speed) * turnProgress(roadSpeed() * .21f) - soilGain);
  cw_voice_set_volume(headwind, rushGain);
  cw_voice_set_pitch(headwind, .58f + .046f * gust + .088f * speed);
  cw_voice_set_pan(headwind, .22f * pan);
  cw_voice_set_volume(freewheel, hubGain);
  cw_voice_set_pitch(freewheel, pitch * (.64f + .98f * speed));
  cw_voice_set_pan(freewheel, pan);
  cw_voice_set_volume(trail, soilGain);
  cw_voice_set_pitch(trail, pitch * (.76f + .58f * speed));
  cw_voice_set_pan(trail, pan);
  if (!height && g.height > 0)
    hitSound(CHAIN, .18f * reach, pitch * 1.34f, pan);
  if (replayShot == TRACKSIDE && s < tracksideStation && g.s >= tracksideStation)
    hitSound(WHOOSH, .49f * reach * speed, pitch * 1.32f, pan);
  if (height > 0 && !g.height) {
    float load = g.trail ? turnProgress(g.contactSpeed / 6.5f) : .78f;
    float level = reach * (.17f + .6f * load);
    hitSound(REAR_TYRE, level, pitch * (1.06f - .2f * load), pan);
    hitSound(FORK, level * .72f, pitch * 1.14f, pan);
    hitSound(GRIT, level * .34f, pitch * 1.47f, pan);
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
    reelTick = -1;
    reelTitle = NULL;
    toggleOnRelease = 0;
    replayHeld = replayRun = replayHalf = replayShot = 0;
    orbitYaw = .88f * bankSide(g.route);
    orbitRange = 3.6f;
    if (held[6]) {
      replayHUD = !(atLine() || g.phase == FALL ? finishHidden : hideDisplay);
      playHighlight();
    } else if (g.phase != RACING) {
      watchFrame(replayEnd() - 125);
      replayRun = 1;
    }
    stopBeds();
    return true;
  }
  if (tap[2] || tap[5]) {
    stopBeds();
    watchFrame(liveBike.tick);
    replay = replayRun = replayShot = 0;
    reelTitle = NULL;
    reelTick = -1;
    return true;
  }
  if (held[7] && tap[6] && liveBike.jump.rolled < ROLLOUT) {
    toggleOnRelease = 0;
    playHighlight();
    return true;
  }
  // Allow the rider to press the two buttons on different frames.
  if (tap[7])
    toggleOnRelease = 1;
  if (!held[7] && toggleOnRelease) {
    replayHUD ^= 1;
    toggleOnRelease = 0;
  }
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
      rollFilm();
    if (g.tick == replayEnd())
      replayRun = 0;
  }
  if (!replayRun)
    stopBeds();
  return true;
}
static void replayPanel(void) {
  if (!replayHUD)
    return;
  char text[72];
  box(960, 956, 1730, 159, INK);
  const char *lens[] = {"ORBIT", "TELEPHOTO", "TRACKSIDE"};
  snprintf(text, sizeof text, "%s    /    %s    /    %s      %.2f s", reelTitle ? reelTitle : "REPLAY",
           lens[replayShot], replayRun ? "HALF SPEED" : "PAUSED", (g.tick - replayEnd()) / 60.f);
  label(heavy, text, 931, 908, 30, 2, CW_WHITE);
  prompt(reelTitle ? "{display} + {camera}  Next angle" : "{display} + {camera}  Highlight", 1610, 892, 26);
  float fraction = (float)(g.tick - oldest) / fmaxf(1, replayEnd() - oldest);
  box(960, 949, 1340, 6, C(0x546878ff));
  if (fraction > 0)
    box(290 + 670 * fraction, 949, 1340 * fraction, 6, ORANGE);
  if (reelTitle) {
    float at = (float)(reelTick - oldest) / fmaxf(1, replayEnd() - oldest);
    box(290 + 1340 * at, 949, 4, 15, APRICOT);
  }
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
