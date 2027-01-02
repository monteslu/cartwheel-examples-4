#include "cartwheel/audio.h"
#include "cartwheel/core.h"
#include "cartwheel/debug.h"
#include "cartwheel/input.h"
#include "cartwheel/project.h"
#include "cartwheel/prompt.h"
#include "cartwheel/quality.h"
#include "cartwheel/render2d.h"
#include "cartwheel/scene_file.h"
#include "cartwheel/shell.h"
#include "cartwheel/ui.h"
#include "ride.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define C cw_hex
#define V cw_v2
#include <stdlib.h>
static Ride g, checkpoint;
static int waitingToRide, mode, newStreak, trailBest, directSelected, trailFastest;
static int copySelected, copyBest, copyBonus;
static int riverBest, trapBest;
static bool enteringEvent, handoffJump;
static int bestBalance, newManual, bestEdge, newEdge, bestGap, newGap;
static int bestSlide, newSkid, bestSweep, bestTransfer, newTransfer, bestSkim, newSkim;
enum { HELMET, SHOULDER, CHASE, VIEWS };
static int cameraMode, hideDisplay, airLens, helmetFlips;
static float headVertical;
enum { ORBIT, TELEPHOTO, TRACKSIDE, SHOTS };
static int titleTicks, demo, showcase = -1, replay, replayShot;
// The grid can wait indefinitely. Keep its clock separate from the
// simulation, then carry that offset through the ride and its replays.
static int gridTicks, coverTicks;
static float mountainSeconds(void) {
  return (g.tick + g.fallTicks + coverTicks + gridTicks) / 60.f;
}
// Integrate the ridge wind speed before sampling the travelling fronts.
// Its derivative drives the fabric tension and the helmet microphone.
static float windSeconds(void) {
  float t = mountainSeconds();
  return g.river.pursuit ? 1.64f * t + .081f * sinf(2.13f * t) + .177f * sinf(.73f * t) : t;
}
static float windStrength(void) {
  float t = mountainSeconds();
  return g.river.pursuit ? 1.64f + .17253f * cosf(2.13f * t) + .12921f * cosf(.73f * t) : 1;
}
static float tracksideStation, tracksideFrame;
static float orbitYaw, orbitRange;
static int podiumTime, finishShot, finishHidden;
static bool atLine(void) { return g.phase == FIRST || g.phase == SECOND; }
static bool resultView;
enum { PHOTO = 3 };
static float photoTilt, photoZoom;
static bool closeDuel(void) {
  return g.river.active && atLine() && fabsf(g.river.margin) <= 2.25f &&
         !missedJoker(&g, OPPONENTS) && !missedJoker(&g, g.four.leader);
}

#include "ghost.inc"
#include "pacer.inc"
static Pacer pacer;
static int selectedSprint = 1, sprintBest, sprintRank, sprintClock, sprintTotal;
static int finishTick;
// Skybreak has no game-specific Settings rows. Built-in shell preferences
// live separately, leaving all 6144 bytes for ghosts, Cup and sprint times.
_Static_assert(sizeof(RecordBook) <= CW_SHELL_GAME_SAVE_MAX, "Skybreak save overflow");
static RecordBook *records;
#include "showdown.inc"
static Showdown showdown;
#include "pursuit.inc"
static Pursuit pursuit;
static int raceShell;
static void clearSeries(void) {
  showdown = (Showdown){0};
  pursuit = (Pursuit){0};
  raceShell = 0;
}
static Recording currentLine;
static GhostLap personal;
static GhostPose ghost;
static int ghostEnabled = 1, ghostActive, ghostVisible, ghostAvailable, newBest, oldBest;
static float deltaSeconds;
static void ghostClock(void) {
  copyBest = records->copy[g.route] >> 8;
  copyBonus = records->copy[g.route] & 255;
  ghostAvailable = hasGhost(records, g.route);
  sprintBest = sprintRank = sprintClock = 0;
  if (g.sprint) {
    chartSprint(&pacer, g.route, g.sprint);
    sprintBest = records->sprints[g.route][g.sprint - 1];
    sprintClock = sprintTime(&g);
    sprintRank = sprintMedal(g.phase == SELECT                 ? sprintBest
                             : g.phase == FIRST && !g.practice ? sprintClock
                                                               : 0,
                             pacer.finish);
    finishTick = pacer.finish;
    ghostActive = g.phase != SELECT && pacer.finish;
    ghost = ghostActive ? pacer.tape[g.tick < finishTick ? g.tick : finishTick] : (GhostPose){0};
    deltaSeconds = ghostActive ? sprintDelta(&pacer, &g) : 0;
    return;
  }
  finishTick = personal.finish;
  ghostActive = ghostEnabled && !demo && g.phase != SELECT && !g.cup && !g.freeride && !g.flow && !g.trail &&
                personal.count;
  ghost = ghostActive ? ghostAt(&personal, g.tick) : (GhostPose){0};
  deltaSeconds = ghostActive ? raceDelta(&personal, &g) : 0;
}

static float viewPower(int level) { return level == 3 ? 7 : level == 2 ? 3 : 1; }
#include "world.inc"
static float roadSpeed(void) {
  return hypotf(g.trail ? g.bike.speed : g.speed * paceScale(g.route, g.s), g.slide);
}
#include "foley.inc"
static cw_font heavy, sans;
static cw_action button[10], tuckTrigger, enduroTrigger;
static int *best;
static const char *name[] = {"Cloudspire",    "The Narrows", "Saint Vertigo", "Tidefall",
                             "Red Cathedral", "Icefall",     "Crownline"};
#define ORANGE C(0xff570aff)
#define INK C(0x081523db)
static void label(cw_font f, const char *str, float x, float y, float size, float space, cw_color c) {
  cw_text_style st = {.size = size,
                      .color = c,
                      .letter_spacing = space,
                      .shadow_color = C(0x070916dc),
                      .shadow_offset = {0, 2},
                      .shadow_softness = 1};
  cw_text_metrics m = cw_font_measure(f, str, &st);
  cw_r2d_text(f, str, V(x - m.width / 2, y - size * .5f), &st);
}
static void prompt(const char *s, float x, float y, float sz) {
  cw_prompt_text(sans, s, 0, V(x, y), sz, CW_WHITE, CW_ALIGN_CENTER);
}
static void box(float x, float y, float w, float h, cw_color color) {
  cw_r2d_round_rect(cw_rect_make(x - w / 2, y - h / 2, w, h), 4, 6, color);
}
#include "podium.inc"
#include "launch.inc"
#include "direct.inc"
#include "jersey.inc"
#include "balance.inc"
#include "outlook.inc"
#include "rush.inc"
#include "flow.inc"
#include "rewind.inc"
#include "replay.inc"
#include "jumpstage.inc"
static const char *medal(int routeId, int points) {
  int sectors = length(routeId) / 45;
  if (points >= 900 * sectors)
    return "GOLD";
  if (points >= 600 * sectors)
    return "SILVER";
  if (points >= 250 * sectors)
    return "BRONZE";
  return "FINISH";
}
#include "results.inc"
// Place the takeoff and landing windows on the same instrument. The
// moving pin tracks distance to the lip, then vertical velocity in flight.
static void timingBar(float progress, float opening, bool loaded) {
  const float w = 340, start = 78;
  box(start + w / 2, 250, w, 8, C(0x48627aff));
  if (opening < 1)
    box(start + w * (1 + opening) / 2, 250, w * (1 - opening), 8, loaded ? ORANGE : C(0x81ffbcff));
  box(start + w * fminf(1, fmaxf(0, progress)), 250, 7, 24, CW_WHITE);
}
static void jumpGuide(int k) {
  float half = gap(k, g.marker), distance = 45 * g.marker - g.s;
  if (g.height > 0) {
    if (g.flip) {
      box(248, 218, 394, 108, INK);
      if (g.spot < 0)
        label(heavy, g.spot == -1 ? "EARLY" : "LATE", 248, 204, 32, 2, ORANGE);
      else if (g.spot == 1) {
        if (g.pumpReady)
          label(heavy, "LOADED", 248, 204, 32, 2, AQUA);
        else
          prompt("{down}  PUMP", 248, 204, 36);
      } else if (releaseWindow(&g) == 1)
        prompt("RELEASE   {up}", 248, 204, 35);
      else
        prompt("HOLD   {up}", 248, 204, 35);
      box(248, 250, 340, 9, C(0x48627aff));
      box(299, 250, 170, 9, AQUA);
      box(401, 250, 34, 9, ORANGE);
      box(78 + 340.f * (g.tick - g.flipStart) / g.flip, 250, 7, 24, CW_WHITE);
      return;
    }
    if (!jumpOverGap(&g))
      return;
    box(248, 218, 394, 108, INK);
    if (g.peakKick >= .74f && fabsf(g.kick) > .24f)
      label(heavy, "STRAIGHTEN", 248, 204, 32, 1, ORANGE);
    else if (g.peakKick && g.lift >= 0)
      label(heavy, "WHIP", 248, 204, 33, 2, CW_WHITE);
    else if (g.pumpReady)
      label(heavy, "LOADED", 248, 204, 32, 2, C(0x91ffdaff));
    else if (g.lift < 0)
      prompt("{down}  PUMP", 248, 204, 36);
    else if (!g.spin)
      prompt(g.pulling ? "{jump}  BACKFLIP" : "{jump} SPIN    {up} + {jump} FLIP", 248, 204,
             g.pulling ? 34 : 26);
    else
      label(heavy, "ROTATING", 248, 204, 29, 2, CW_WHITE);
    timingBar((5 - g.lift) / 10, .5f, g.pumpReady);
  } else if (half && distance < 34 &&
             (!g.sprint || g.marker * 45 < sprintStart(k, g.sprint) + SPRINT_LENGTH)) {
    float remaining = distance - half;
    float window = jumpWindow(g.speed, half);
    bool clear = remaining < window;
    box(248, 218, 394, 108, INK);
    if ((g.flow || g.cup || g.sprint) && (clear || g.queued))
      label(heavy, g.queued ? "JUMP READY" : "AUTO JUMP", 248, 204, 32, 2, C(0x91ffdaff));
    else if (clear)
      prompt("{jump}  JUMP NOW", 248, 204, 36);
    else if (window < .7f)
      prompt("{pedal}  MORE SPEED", 248, 204, 32);
    else {
      char text[32];
      snprintf(text, sizeof text, "GAP IN   %.1f s", remaining / g.speed);
      label(heavy, text, 248, 204, 33, 1, C(0xffbc58ff));
    }
    timingBar(1 - remaining / (34 - half), 1 - fmaxf(0, window) / (34 - half), false);
  }
}
// Inspect after loading a district and after switching routes. The
// count is a high-water mark in 64 KiB WebAssembly pages.
// The brake pitch and the release band share angular units. A faster
// wheel moves the pin sooner. Return to the pump cue on the way down.
static void tapTiming(void) {
  box(1685, 201, 370, 74, INK);
  bool release = g.tap.rotation >= TIP_START;
  if (release)
    prompt("Release  {brake}", 1685, 173, 30);
  else
    label(heavy, "RELEASE IN GREEN", 1685, 187, 27, 1, CW_WHITE);
  const float px = 330 / .286f;
  box(1685, 221, 330, 8, C(0x48627aff));
  box(1520 + (TIP_START + TIP_END) * .5f * px, 221, px * (TIP_END - TIP_START), 12, C(0x5ee890ff));
  float pin = 1520 + g.tap.rotation * px;
  box(pin, 221, 10, 23, C(0x091927ff));
  box(pin, 221, 6, 19, CW_WHITE);
}
// A moving pin follows the flight clock. The green band ends one
// small safety margin before the time required to reach the grips.
static void handTiming(void) {
  const NoHander *h = &g.hands;
  box(1685, 201, 370, 74, INK);
  if (canCatch(&g))
    prompt("Release  {enduro}  now", 1685, 173, 29);
  else if (h->stage == HAND_SET && !h->reach && !g.pumpReady && g.lift < 0)
    prompt("Tap  {down}  to pump", 1685, 173, 29);
  else if (h->stage == HAND_AWAY && h->full) {
    char time[40];
    snprintf(time, sizeof time, "NO HANDER   %.2f s", h->full / 60.f);
    label(heavy, time, 1685, 187, 27, 1, CW_WHITE);
  } else {
    const char *msg = h->stage == HAND_SET ? (h->reach ? "REGRIP" : "CAUGHT") : h->stage == HAND_LATE ? "TOO LATE"
                      : h->stage == HAND_EARLY ? "TOO SOON" : "NO HANDER";
    label(heavy, msg, 1685, 187, 27, 1, h->stage == HAND_SET ? AQUA :
          h->stage == HAND_AWAY ? CW_WHITE : APRICOT);
  }
  int span = g.bike.span;
  float px = 330.f / span;
  float begin = 1520 + (span - HAND_FIRST) * px;
  float end = 1520 + (span - HAND_LAST) * px;
  box(1685, 221, 330, 8, C(0x48627aff));
  box((begin + end) * .5f, 221, end - begin, 12, C(0x5ee890ff));
  float pin = 1520 + fminf(330, g.bike.airTicks * px);
  box(pin, 221, 10, 23, C(0x091927ff));
  box(pin, 221, 6, 19, CW_WHITE);
}
static int memoryPages;
static int demoCamera(int tick) { return tick < 245 ? CHASE : tick < 650 ? HELMET : SHOULDER; }
static void draw(void *u, double dt) {
#if defined(__wasm__)
  memoryPages = (int)__builtin_wasm_memory_size(0);
#endif
  (void)u;
  (void)dt;
  int raceCamera = cameraMode, raceHidden = hideDisplay;
  bool title = cw_shell_screen_now() == CW_SHELL_TITLE;
  bool playing = cw_shell_hud_shown();
  if (title) {
    cameraMode = demo ? demoCamera(g.tick) : SHOULDER;
    hideDisplay = 1;
    // Let the shell process its presentation and audio before painting
    // over the menu during the hands-off part of the demonstration.
    if (demo)
      cw_shell_draw();
  }
  if (replay && !title) {
    cameraMode = CHASE;
    hideDisplay = 1;
  }
  refreshCup();
  ghostClock();
  resultView = !title && !replay && atLine();
  // The player mesh is visible to an external stunt camera. Keep
  // the actual perspective choice available to the lens solver.
  airLens = cameraMode;
  if (flipView() || g.phase == FALL)
    cameraMode = CHASE;
  if (resultView) {
    cameraMode = CHASE;
    hideDisplay = 1;
    Ride result = g;
    coastThrough();
    view();
    g = result;
  } else
    view();
  cw_r2d_begin(&(cw_r2d_pass_desc){.clear = false});
  char str[96];
  int k = g.route;
  if (title && demo) {
    demoBanner();
  } else if (!playing) {
    // Shell menus own the foreground.
  } else if (replay) {
    if (jumpFilm)
      jumpCard();
    else
      replayPanel();
  } else if (g.phase == SELECT) {
    if (g.trap.id)
      trapIntro();
    else if (g.river.active)
      riverIntro();
    else if (guide == 2)
      jumpMenu();
    else if (guide)
      ridingGuide();
    else
      routePanel();
  } else if (reviewing) {
    reviewBar();
  } else if (waitingToRide) {
    box(960, 901, 642, 116, INK);
    label(heavy, retryApproach ? "RUN-IN    /    PRACTICE" : "CHECKPOINT    /    PRACTICE", 960, 876, 29, 2,
          C(0xffaf57ff));
    prompt("{pedal}  Resume       {back}  Routes", 960, 927, 35);
  } else if (g.phase == RACING && !hideDisplay && g.scope) {
    outlookStrip();
  } else if (g.phase == RACING && !hideDisplay && g.jump.id) {
    jumpHud();
    cliffHud();
  } else if (g.phase == RACING && !hideDisplay && g.trap.id) {
    trapHud();
  } else if (g.phase == RACING && !hideDisplay && g.trail) {
    if (canLookOut()) {
      box(960, 985, 610, 72, INK);
      prompt("Hold  {brake}  and tap  {jump}  for a closer look", 960, 970, 28);
    }
    float remaining = wheelDistance(g.river.active ? raceLine(&g) : length(k)) - wheelDistance(g.s);
    if (g.river.active)
      riverHud();
    else {
      if (g.direct)
        directMap();
      breakawayHud();
      sweepHud();
      cliffHud();
    }
    box(1685, 99, 370, 104, INK);
    snprintf(str, sizeof str, "%02d", (int)roundf(roadSpeed() * 3.6f));
    label(heavy, str, 1568, 86, roadSpeed() >= 27.65f ? 56 : 67, -1, CW_WHITE);
    label(heavy, "KM/H", 1568, 131, 21, 1, APRICOT);
    cw_r2d_line(V(1638, 65), V(1638, 132), 1.5f, C(0x90b5cb84));
    snprintf(str, sizeof str, "%d:%04.1f", g.tick / 3600, g.tick % 3600 / 60.f);
    label(heavy, str, 1751, 80, 37, 0, CW_WHITE);
    snprintf(str, sizeof str, "%d m LEFT", (int)ceilf(remaining));
    label(heavy, g.practice ? "PRACTICE" : str, 1751, 122, 23, 1, AQUA);
    bool sliding = !g.bike.airTicks && !g.rear &&
                   (g.driftTicks >= 5 || (g.skidTime && !g.landing && !g.washout && !g.setDown));
    if (g.bike.airTicks && g.hands.stage && (g.hands.reach || g.hands.stage == HAND_SET))
      handTiming();
    else if (g.river.active && remaining < 29)
      riverSplit();
    else if (g.flip && g.spot != 1)
      flipTiming(1685, 215, 340);
    else if (g.transfer.flight || g.transfer.roll)
      transferHud();
    else if (sliding)
      slideHud();
    else if (fordGuide())
      fordHud();
    else if (g.rear || (!g.bike.airTicks && (g.washout || g.setDown)))
      manualHud();
    else if (g.transfer.notice && !g.bike.airTicks && !g.berm.load)
      transferHud();
    else if (ridingEdge() && !g.berm.load)
      edgeHud();
    else if (ridingBerm())
      bermHud();
    else if (g.bike.airTicks && g.tap.stage == TIP_SQUEEZE)
      tapTiming();
    else if (g.bike.airTicks && g.bike.span >= TRICK_FLIGHT) {
      // Keep the middle of the view clear. The remaining bar drains
      // at the actual flight rate, including over a falling landing.
      box(1685, 201, 370, 74, INK);
      int left = g.bike.span - g.bike.airTicks;
      bool straighten = fabsf(g.kick) > .21f && (g.peakKick > .72f || left < 28);
      if (straighten)
        prompt("Release  {brake}", 1685, 180, 32);
      else if (g.holdJump && left < 31)
        label(heavy, "REAR WHEEL", 1685, 191, 28, 1, AQUA);
      else if (g.pumpReady)
        label(heavy, "LOADED", 1685, 191, 30, 1, AQUA);
      else if (g.tap.stage == TIP_LATE && g.tap.held)
        prompt("Too long    Release {brake}", 1685, 180, 28);
      else if (g.hands.stage == HAND_EARLY && left > 32)
        label(heavy, "EARLY CATCH", 1685, 191, 27, 1, APRICOT);
      else if (canLetGo(&g) && (g.bike.airTicks <= 72 || !g.hands.landed) && !g.crouch)
        prompt("Hold  {enduro}  No hander", 1685, 180, 27);
      else if ((g.river.wire || g.river.open) && g.crouch)
        prompt("Release  {down}",1685,180,32);
      else if (g.lift < 0)
        prompt("Tap  {down}  to pump", 1685, 180, 32);
      else if (g.tap.stage == TIP_SETTLE)
        label(heavy, "NOSE SET", 1685, 191, 30, 1, AQUA);
      else if (g.tap.stage == TIP_EARLY || g.tap.stage == TIP_LATE)
        label(heavy, g.tap.stage == TIP_EARLY ? "EARLY" : "LATE", 1685, 191, 29, 1, APRICOT);
      else if (canBrakeTap(&g))
        prompt("Hold  {brake}  to tip", 1685, 180, 31);
      else if ((g.river.wire || g.river.open) && !g.flip)
        label(heavy,"WAIT FOR DROP",1685,191,27,1,CW_WHITE);
      else if (g.flip)
        label(heavy, "SPOTTED", 1685, 191, 30, 1, AQUA);
      else if (g.peakKick > .1f)
        label(heavy, "WHIP", 1685, 191, 30, 1, CW_WHITE);
      else if (trailFlipWindow(&g))
        prompt("Hold  {up}  to flip", 1685, 180, 31);
      else if (left > 41)
        prompt("{brake}  +  {left|right}   Whip", 1685, 180, 31);
      else {
        snprintf(str, sizeof str, "%.1f m", g.height);
        label(heavy, str, 1685, 191, 30, 1, CW_WHITE);
      }
      float bar = 330.f * left / g.bike.span;
      box(1685, 225, 330, 6, C(0x48627aff));
      box(1520 + .5f * bar, 225, bar, 6, straighten ? APRICOT : g.lift < 0 ? AQUA : CW_WHITE);
    } else if (g.landing && g.hands.stage && !g.whipNotice) {
      box(1685, 195, 370, 62, INK);
      bool clean = g.hands.stage == HAND_DONE;
      if (clean && g.pumped)
        snprintf(str, sizeof str, "CATCH + PUMP");
      else if (clean)
        snprintf(str, sizeof str, "NO HANDER   %.2f s", g.hands.full / 60.f);
      else
        snprintf(str, sizeof str, "%s", g.hands.stage == HAND_EARLY ? "EARLY CATCH" : "LATE CATCH");
      label(heavy, str, 1685, 195, 27, 1, clean ? AQUA : APRICOT);
    } else if (g.landing) {
      box(1685, 195, 370, 62, INK);
      const char *name = g.flipNotice && g.spot < 0 ? (g.spot == -1 ? "EARLY" : "LATE")
                         : g.flipNotice             ? flipName()
                         : g.sideways               ? "SKID"
                         : g.whipNotice             ? (g.pumped ? "WHIP + PUMP" : "WHIP")
                         : g.tap.stage == TIP_DONE  ? (g.pumped ? "TAP + PUMP" : "BRAKE TAP")
                         : g.pumped                 ? "PUMP"
                                                    : "AIR";
      snprintf(str, sizeof str, "%s    %.1f m", name, g.lastJump);
      label(heavy, str, 1685, 195, (g.whipNotice && g.pumped) || g.tap.stage == TIP_DONE || g.flipNotice ? 26 : 32, 1,
            g.sideways                                 ? APRICOT
            : g.pumped || g.whipNotice || g.flipNotice || g.tap.stage == TIP_DONE ? AQUA
                                                       : CW_WHITE);
    }
    if (g.linked && !g.bike.airTicks) {
      // Keep the streak clear of the landing distance.
      int y = fordGuide() || sliding || g.transfer.notice || g.transfer.roll ? 322
              : g.rear                                                ? 335
              : g.setDown && g.manualEntry != MANUAL                  ? 312
              : (g.landing || g.setDown || g.washout || ridingBerm()) ? 284
                                                                      : 195;
      box(1685, y, 370, 58, INK);
      snprintf(str, sizeof str, "%d IN A ROW", g.streak);
      label(heavy, str, 1685, y, 30, 1, APRICOT);
    }
  } else if (g.phase == RACING && !hideDisplay) {
    if (g.practice)
      label(heavy, "PRACTICE", 960, 98, 24, 3, CW_WHITE);
    box(173, 99, 244, 108, INK);
    snprintf(str, sizeof str, "%02d", (int)(roadSpeed() * 3.6f));
    label(heavy, str, 127, 96, roadSpeed() > 27.77f ? 61 : 81, -2, CW_WHITE);
    label(heavy, "KM/H", 234, 110, 27, 0, C(0xff8a37ff));
    if (g.sprint)
      sprintHud();
    else if (g.cup)
      cupHud();
    else if (g.copycat)
      copyHud();
    else if (g.flow) {
      flowLine();
    } else if (g.freeride) {
      box(1700, 99, 352, 108, INK);
      snprintf(str, sizeof str, "%d PTS", g.points);
      label(heavy, str, 1700, 79, 40, 1, CW_WHITE);
      snprintf(str, sizeof str, "FREERIDE   /   %dx", g.combo ? g.combo : 1);
      label(heavy, str, 1700, 122, 25, 2, C(0xffbd70ff));
      if (g.expires) {
        float w = 352 * g.expires / 240.f;
        box(1524 + w / 2, 152, w, 6, C(0x91ffdaff));
      }
    } else {
      box(1700, 99, 352, 108, INK);
      snprintf(str, sizeof str, "%.1f s   /   %d m", g.tick / 60.f,
               (int)ceilf(elevation(k, g.s) - elevation(k, length(k))));
      label(heavy, str, 1700, 75, 29, 0, CW_WHITE);
      label(heavy, "DROP REMAINING", 1700, 174, 22, 2, CW_WHITE);
      snprintf(str, sizeof str, "%s   %.1f m", g.s > g.rival ? "LEAD" : "CHASE",
               fabsf(wheelDistance(g.s) - wheelDistance(g.rival)));
      label(heavy, str, 1700, 121, 29, 1, C(0xffbf64ff));
      if (g.passNotice || g.draft > .09f || g.tuck > .35f) {
        box(1700, 234, 352, 76, INK);
        label(heavy,
              g.passNotice     ? "SLIPSTREAM PASS"
              : g.draft > .09f ? "SLIPSTREAM"
                               : "TUCK",
              1700, 217, 26, 2, C(0x91ffdaff));
        if (!g.passNotice)
          box(1540 + 160 * g.draft, 252, 320 * g.draft + 1, 6, C(0x91ffdaff));
      }
    }
    box(960, 60, 490, 9, INK);
    float start = g.sprint ? sprintStart(k, g.sprint) : 0, span = g.sprint ? SPRINT_LENGTH : length(k);
    float progress = 490 * (g.s - start) / span;
    if (progress > 1)
      box(715 + progress / 2, 60, progress, 9, ORANGE);
    if (g.cup) {
      for (int i = 0; i < OPPONENTS; i++) {
        float x = 715 + 490 * fminf(1, g.pack[i].s / length(k));
        box(x, 49 + 11 * i, 8, 10, silk(i + 1));
      }
      box(715 + progress, 60, 5, 38, CW_WHITE);
    } else if (!g.freeride && !g.flow && !g.sprint)
      box(715 + 490 * g.rival / length(k), 60, 6, 21, CW_WHITE);
    if (ghostActive) {
      if (g.sprint) {
        box(715 + 490 * fminf(1, (ghost.s - start) / span), 75, 9, 14, AQUA);
      } else {
        box(1364, 72, 260, 55, INK);
        snprintf(str, sizeof str, "BEST   %+.2f s", fabsf(deltaSeconds) < .005f ? 0.f : deltaSeconds);
        label(heavy, str, 1364, 72, 26, 1, deltaSeconds > .008f ? C(0xffbf64ff) : C(0x74eaffff));
        box(715 + 490 * ghost.s / length(k), 75, 7, 14, C(0x74eaffff));
      }
    }
    if (cw_shell_prompts_shown()) {
      if (g.copycat && !g.flip)
        copyGuide();
      else
        jumpGuide(k);
    }
    if (!g.copycat && (!g.sprint || g.marker * 45 < start + span) && outsideGate(k, g.marker) &&
        g.marker * 45 - g.s < 39 && !g.height) {
      box(244, 210, 386, 78, INK);
      label(heavy, g.x < -1.5f ? "AIM FOR TEAL" : "LEFT FOR BOOST", 244, 209, 30, 1, C(0x52ffebff));
    }
    if (g.copycat && g.responseTicks && !g.height) {
      copyResult();
    } else if (g.flip) {
      box(960, 157, 384, 74, INK);
      label(heavy, "BACKFLIP", 960, 157, 37, 2, g.spot == 1 ? AQUA : CW_WHITE);
    } else if (g.flipNotice && g.spot < 0) {
      box(960, 156, 632, 74, INK);
      label(heavy,
            g.spot == -1   ? "EARLY   /   HOLD LONGER"
            : g.spot == -2 ? "LATE   /   RELEASE SOONER"
                           : "WIDE   /   AIM FOR THE RUT",
            960, 156, 33, 1, ORANGE);
    } else if (g.flipNotice && !g.freeride) {
      box(960, 157, 488, 76, INK);
      label(heavy, g.pumped ? "BACKFLIP   /   PUMP" : "BACKFLIP   /   BOOST", 960, 157, 35, 1, AQUA);
    } else if (g.sideways) {
      box(960, 156, 488, 74, INK);
      label(heavy, "SKID  /  SPEED LOST", 960, 156, 33, 1, ORANGE);
    } else if (g.driftCatch) {
      box(960, 156, 626, 74, INK);
      prompt(g.drift > 0 ? "Release brake and steer  {left}" : "Release brake and steer  {right}", 960, 156,
             31);
    } else if (g.driftBoost && !g.freeride) {
      label(heavy, "DRIFT   /   BOOST", 960, 157, 38, 1, C(0x94ffceff));
    } else if (g.peakKick) {
      box(960, 156, 382, 72, INK);
      snprintf(str, sizeof str, "WHIP    %d%%", (int)(100 * g.peakKick + .5f));
      label(heavy, str, 960, 156, 35, 2, g.peakKick >= .74f ? C(0x91ffdaff) : CW_WHITE);
    } else if (g.whipNotice && !g.freeride) {
      label(heavy, g.pumped ? "WHIP   /   PUMP" : "WHIP   /   BOOST", 960, 157, 39, 1, C(0x94ffceff));
    } else if (g.frontLift > 0 && !g.height) {
      bool ready = g.manualTicks >= 22;
      box(960, 163, 428, 105, INK);
      if (g.overBalance)
        snprintf(str, sizeof str, "FRONT DROP");
      else if (g.manualSector == g.marker)
        snprintf(str, sizeof str, "MANUAL   %.1f m", g.manualDistance);
      else
        snprintf(str, sizeof str, "%s   %.1f m", ready ? "SET DOWN" : "HOLD", g.manualDistance);
      label(heavy, str, 960, 146, 31, 2, ready ? C(0x91ffdaff) : CW_WHITE);
      box(960, 193, 366, 9, C(0x546878ff));
      box(1009, 193, 157, 9, C(0x91ffdaff));
      box(1115, 193, 56, 9, ORANGE);
      box(777 + 366 * g.frontLift, 193, 8, 22, CW_WHITE);
    } else if (g.setDown && !g.freeride) {
      label(heavy, "MANUAL   /   BOOST", 960, 157, 38, 1, C(0x94ffceff));
    } else if (g.freeride && g.showAward && !g.spin) {
      const char *moves[] = {"BANK CARVE", "AIR",      "360",        "PUMP",        "GATE",
                             "360 + PUMP", "MANUAL",   "WHIP",       "WHIP + PUMP", "DRIFT",
                             "OUTSIDE",    "BACKFLIP", "FLIP + PUMP"};
      snprintf(str, sizeof str, "%s    +%d", moves[g.lastMove], g.award);
      box(960, 156, 486, 68, INK);
      label(heavy, str, 960, 156, 34, 1, C(0x98ffdaff));
    } else if (g.pumped) {
      box(960, 157, 484, 80, INK);
      label(heavy, g.landing ? "360   /   PUMP" : "PUMP   /   BOOST", 960, 157, 39, 1, C(0x94ffceff));
    } else if (g.landing) {
      box(960, 157, 422, 80, INK);
      label(heavy, "360   /   BOOST", 960, 157, 39, 1, C(0x94ffceff));
    } else if (g.spin) {
      label(heavy, "360", 960, 157, 45, 1, CW_WHITE);
    } else if (g.outsideBoost && !g.freeride) {
      box(960, 158, 514, 76, INK);
      snprintf(str, sizeof str, "OUTSIDE   %d / 6   + BOOST", g.outsideGates);
      label(heavy, str, 960, 158, 33, 1, C(0x52ffebff));
    } else if (g.notice && g.flow && !g.copycat) {
      if (g.streak) {
        box(960, 158, 438, 76, INK);
        snprintf(str, sizeof str, "PERFECT   /   %d", g.streak);
        label(heavy, str, 960, 157, 40, 1, C(0x91ffdaff));
      } else {
        label(heavy, g.result ? "GATE" : "WIDE", 960, 157, 36, 1, CW_WHITE);
      }
    } else if (g.notice && !g.copycat && (!g.freeride || !g.result)) {
      if (g.result)
        snprintf(str, sizeof str, "%s    x%d", g.result == 2 ? "AIR BOOST" : "BOOST", g.chain);
      else
        snprintf(str, sizeof str, g.sprint ? "MISSED    +0.50 s" : "GATE MISSED");
      label(heavy, str, 960, 162, 45, 1, CW_WHITE);
    }
  } else if (resultView) {
    resultPanel();
  } else if (g.phase == FALL && g.jump.id) {
    box(960, 965, 1060, 108, INK);
    prompt("{pedal}  Retry     {jump}  Choose jump     {back}  Routes", 960, 948, 34);
  } else if (g.phase == FALL && g.fallTicks >= 64 && !finishHidden)
    fallPanel();
  cw_r2d_end();
  if (title || replay || resultView || flipView() || g.phase == FALL) {
    cameraMode = raceCamera;
    hideDisplay = raceHidden;
  }
  if (!title || !demo)
    cw_shell_draw();
}
// Quick start always opens the Cloudspire race. Once the first reel
// starts, Play opens the exact route and discipline shown on screen.
static const struct {
  int route, mode;
} preview[] = {
    {CROWNLINE, TRAIL_MODE}, {CLOUDSPIRE, RACE_MODE}, {CROWNLINE, CUP_MODE}, {TIDEFALL, RACE_MODE},
    {CATHEDRAL, CUP_MODE},   {VERTIGO, RACE_MODE},    {ICEFALL, CUP_MODE},   {NARROWS, RACE_MODE},
};
#include "opening.inc"
static void titlePose(void) {
  raceMenu();
  reset(&g, showcase < 0 ? CROWNLINE : preview[showcase].route, false);
  if (showcase < 0) {
    firstJump();
    g.trail = 1;
    g.paint = fittedPaint();
  } else if (preview[showcase].mode == TRAIL_MODE)
    startTrail(&g);
}
static void begin(int players, void *u) {
  (void)players;
  (void)u;
  // Keep the wind running across a live takeover. Both the grid and
  // the ride mix from the last levels the demonstration left behind.
  if (!demo)
    stopBeds();
  reviewing = jumpFilm = replay = replayHeld = 0;
  guide = coverTicks = titleTicks = gridTicks = demo = waitingToRide = 0;
  handoffJump = false;
  raceMenu();
  clearSeries();
  selectedSprint = 1;
  copySelected = directSelected = 0;
  mode = showcase < 0 ? RACE_MODE : preview[showcase].mode;
  selectRoute(showcase < 0 ? CLOUDSPIRE : preview[showcase].route);
  showcase = -1;
}
static void duelGrid(int id) {
  selectRoute(CROWNLINE);
  if (id != RIVER_RUN) {
    if (id == ENDURO)
      startEnduro(&g);
    else if (id == SUN_BOWL)
      startBowl(&g);
    else if (id == OPEN_RIDGE && pursuit.leg == 2)
      startPursuit(&g, pursuit.carry);
    else if (id == OPEN_RIDGE)
      startRidge(&g);
    else if (id == AFTER_RAIN)
      startRain(&g);
    else
      startHighWire(&g);
    g.phase = SELECT;
    g.direct = directSelected;
    g.jersey = jerseyRank(records, g.route, g.direct);
    g.paint = fittedPaint();
  }
  g.river.active = 1;
  riverBest = duelRecord(records, directSelected, id);
  raceShell = shellRank(records, directSelected);
  podiumTime = finishHidden = finishShot = 0;
}
static void crossGrid(bool upper, bool joker) {
  selectRoute(CROWNLINE);
  if (joker)
    startJoker(&g, upper);
  else
    startFourCross(&g, upper);
  g.phase = SELECT;
  g.direct = directSelected;
  g.jersey = jerseyRank(records, g.route, g.direct);
  g.paint = fittedPaint();
  riverBest = crossBest(records, &g);
  raceShell = shellRank(records, directSelected);
  podiumTime = finishHidden = finishShot = 0;
}
static void trapGrid(int id) {
  selectRoute(CROWNLINE);
  startTrap(&g, id);
  g.phase = SELECT;
  g.direct = directSelected;
  g.jersey = jerseyRank(records, g.route, g.direct);
  g.paint = fittedPaint();
  trapBest = trapRecord(records, &g);
  podiumTime = finishHidden = finishShot = 0;
}
// A title choice goes straight to the start line. Keep the normal
// Play selection, attract reel and all seven route indices intact.
static void takeOver(void);
static void chooseDescent(int item, void *u) {
  (void)u;
  if (demo) {
    if (!item)
      takeOver();
    else {
      cw_shell_to_title();
      demo = titleTicks = coverTicks = 0;
      titlePose();
    }
    return;
  }
  showcase = 0;
  cw_shell_start(1);
  enteringEvent = true;
  if (item == 3) {
    crossGrid(true, false);
    return;
  }
  if (item == 2) {
    duelGrid(OPEN_RIDGE);
    return;
  }
  if (item == 1) {
    trapGrid(1);
    return;
  }
  g.river.active = 1;
  riverBest = riverRecord(records, directSelected);
  raceShell = shellRank(records, directSelected);
}
static void background(cw_shell_screen screen, cw_vec2 size, void *u) {
  (void)u;
  if (screen != CW_SHELL_TITLE)
    box(size.x * .5f, size.y * .5f, size.x, size.y, C(0x07142190));
}
static void resetResults(void) {
  podiumTime = finishHidden = finishShot = 0;
  newBest = newStreak = newManual = newEdge = newGap = newTransfer = newSkim = newSkid = 0;
  oldBest = g.sprint ? records->sprints[g.route][g.sprint - 1] : best[recordIndex(g.route, RACE_MODE)];
  currentLine = (Recording){0};
  readLap(&personal, records, g.route);
}
// The demo already ran real inputs. Keep the whole bike, the opponent
// pack, the contact history and the exact lens that produced this frame.
// The shell still assigns the controller and sets up the chosen mode.
static void takeOver(void) {
  Ride ride = g;
  int clock = coverTicks;
  cw_shell_start(1);
  g = ride;
  g.practice = 1;
  gridTicks = clock;
  cameraMode = demoCamera(g.tick);
  hideDisplay = 0;
  handoffJump = enteringEvent = true;
  resetResults();
  hitSound(PAWL, .48f, 1.57f, 0);
}
static void menu(cw_shell_screen s, void *u) {
  (void)u;
  if (s == CW_SHELL_TITLE) {
    gridTicks = 0;
    jumpFilm = replay = replayHeld = 0;
  }
  if (s != CW_SHELL_TITLE) {
    stopBeds();
    return;
  }
  clearSeries();
  if (!demo) {
    if (!coverTicks)
      titlePose();
    if (showcase < 0) {
      float height = g.height;
      openingPose(&g, coverTicks);
      if (height && !g.height) {
        hitSound(REAR_TYRE, .25f, .91f, .22f);
        hitSound(FORK, .17f, .79f, .28f);
      } else if (!height && g.height)
        hitSound(HUB, .09f, .93f, .26f);
    }
    // The shell pauses the gameplay tree here. Run the air and hub
    // from its menu tick, in sync with the takeoff and landing.
    float motion = showcase < 0 ? 1 - turnProgress((coverTicks - 290) / 70.f) : 0;
    mountainSound(g.bike.speed * motion, .38f * motion, true);
    if (++coverTicks == 24 * 60 * 60 * 60)
      coverTicks = 0;
  }
  // A rider can press Pedal and Jump together to take control already
  // pedalling. Claim that chord before Pedal can accept the Play row.
  if (demo && cw_action_just_pressed(0, button[4])) {
    takeOver();
    return;
  }
  // Navigation cancels the demonstration and starts a fresh idle timer.
  // Leave acceptance to the shell so the controller that started the
  // game retains its normal menu and pause behaviour.
  for (int i = 0; i < 4; i++) {
    if (cw_action_pressed(i, cw_action_find("ui_up")) || cw_action_pressed(i, cw_action_find("ui_down")) ||
        cw_action_just_pressed(i, cw_action_find("ui_accept")) ||
        cw_action_just_pressed(i, cw_action_find("ui_start")) ||
        cw_action_just_pressed(i, cw_action_find("ui_back"))) {
      if (demo) {
        coverTicks = 0;
        titlePose();
      }
      titleTicks = demo = 0;
      return;
    }
  }
  if (++titleTicks == 300) {
    // The prompt always enters Play, even if Settings was highlighted.
    cw_shell_to_title();
    if (showcase < 0)
      showcase = 0;
    reset(&g, preview[showcase].route, true);
    if (preview[showcase].mode == TRAIL_MODE)
      startTrail(&g);
    else if (preview[showcase].mode == CUP_MODE)
      startCup(&g);
    checkpoint = (Ride){0};
    seedTracks();
    startHistory();
    cw_shell_set_title_items((const char *[]){"Ride now", "Menu"});
    demo = 1;
  }
  if (!demo)
    return;
  float height = g.height;
  remember();
  demoStep(&g);
  saveCheckpoint(&checkpoint, &g);
  recordTrail(false, height > 0 && !g.height);
  mountainSound(roadSpeed(), .44f * fminf(1, fminf(g.tick, 1080 - g.tick) / 45.f), false);
  if (g.tick >= 1080 || g.phase != RACING) {
    demo = titleTicks = coverTicks = 0;
    showcase = (showcase + 1) % (sizeof preview / sizeof preview[0]);
    titlePose();
    stopBeds();
  }
}
static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  bool active = cw_shell_update();
  if (!active && cw_shell_screen_now() == CW_SHELL_TITLE)
    return; // The menu tick mixes both the opening jump and the demo.
  if (active && !replay && g.phase == SELECT) {
    if (shoutTicks || cheering)
      stopBeds();
    if (++gridTicks >= 24 * 60 * 60 * 60)
      gridTicks = 0;
    mountainSound(0, 0, true);
  } else if (active && !reviewing && !replay && !waitingToRide && g.phase == RACING) {
    finishCrowd();
    mountainSound(roadSpeed(), 1, !cw_action_pressed(0, button[2]));
  } else if (active && g.phase == FALL && !reviewing && !replay)
    mountainSound(roadSpeed(), .6f * (1 - g.fallTicks / 72.f), true);
  else if (active && (g.phase == FIRST || g.phase == SECOND) && !replay)
    mountainSound(roadSpeed(), 0, true);
  else if (!active || !replay || !replayRun)
    stopBeds();
  if (!active)
    return;
  if (g.phase == FALL && g.fallTicks < 72)
    g.fallTicks++;
  // The title item is accepted on Pedal. The shell may begin the
  // match inside this very update. Launch only on the next press.
  if (enteringEvent) {
    enteringEvent = false;
    return;
  }
  bool tap[10], held[10];
  for (int i = 0; i < 10; i++) {
    tap[i] = cw_action_just_pressed(0, button[i]);
    held[i] = cw_action_pressed(0, button[i]);
  }
  // The handoff button must be released before it can raise the
  // front wheel, even if control changes one tick before touchdown.
  if (handoffJump) {
    handoffJump = held[4];
    held[4] = tap[4] = false;
  }
  if ((g.trap.id || g.river.active) && g.phase == SELECT && !tap[2]) {
    if (tap[5]) {
      clearSeries();
      selectRoute(CROWNLINE);
      return;
    }
    if (g.river.open && !pursuit.leg && cw_action_just_pressed(0, enduroTrigger)) {
      if (g.four.active)
        crossGrid(g.river.open == UPPER_RIDGE, !g.four.joker.active);
      else
        duelGrid(wholeRidge(&g) ? OPEN_RIDGE : ENDURO);
      hitSound(PAWL, .55f, wholeRidge(&g) || g.four.joker.active ? 1.52f : .91f, 0);
      return;
    }
    int step = tap[4] || tap[8] ? 1 : tap[9] ? -1 : 0;
    // Steering and the order lock in at the first start. Light and
    // camera are still available on each of the three grids.
    if (showdown.round > 1 || pursuit.leg == 2)
      tap[3] = false;
    if (showdown.round > 1 || pursuit.leg)
      step = 0;
    if (tap[3] || step) {
      if (tap[3])
        directSelected ^= 1;
      if (g.trap.id)
        trapGrid(1 + (g.trap.id - 1 + step + TRAPS) % TRAPS);
      else if (g.four.active)
        crossGrid((g.river.open == UPPER_RIDGE) != !!step, g.four.joker.active);
      else if (g.river.open) {
        int id = duelID(&g);
        if (pursuit.leg == 1)
          openPursuit(&pursuit, records, pursuit.entry, directSelected);
        if (step)
          id = id == OPEN_RIDGE ? SUN_BOWL : OPEN_RIDGE;
        duelGrid(id);
      } else
        duelGrid((duelID(&g) + step + DUELS) % DUELS);
      if (showdown.round)
        openShowdown(&showdown, duelID(&g), g.direct);
    }
    if (g.four.active && tap[7])
      hideDisplay = !hideDisplay;
    else if (g.river.open && tap[7] && pursuit.leg <= 1) {
      if (pursuit.leg) {
        int entry = pursuit.entry;
        pursuit = (Pursuit){0};
        duelGrid(entry);
      } else {
        openPursuit(&pursuit, records, duelID(&g), directSelected);
        duelGrid(SUN_BOWL);
      }
      hitSound(PAWL, .55f, pursuit.leg ? 1.52f : .91f, 0);
    } else if (g.river.active && !g.river.open && tap[7] && showdown.round <= 1) {
      if (showdown.round)
        showdown = (Showdown){0};
      else
        openShowdown(&showdown, duelID(&g), g.direct);
      hitSound(PAWL, .55f, showdown.round ? 1.52f : .91f, 0);
    }
    if (tap[0] != tap[1]) {
      if (g.river.open && tap[0])
        lowCloud ^= 1;
      else
        lateLight ^= 1;
    }
    if (tap[6])
      cameraMode = (cameraMode + 1) % VIEWS;
    if (tap[0] != tap[1] || tap[3] || step || tap[6])
      hitSound(PAWL, .42f, .97f, 0);
    return;
  }
  if (jumpButtons(tap))
    return;
  if (g.phase == SELECT && (tap[2] || tap[5] || tap[4]))
    hitSound(PAWL, .54f, tap[2] ? 1.13f : tap[5] ? .67f : .86f, 0);
  else if (g.phase == SELECT && !guide) {
    if (tap[0] != tap[1])
      hitSound(PAWL, .45f, tap[0] ? .93f : 1.08f, tap[0] ? -.31f : .31f);
    else if (tap[8] != tap[9] || tap[7] || tap[6] ||
             (tap[3] && (mode == SPRINT_MODE || mode == FLOW_MODE || mode == TRAIL_MODE ||
                         (mode == RACE_MODE && hasGhost(records, g.route)))))
      hitSound(PAWL, .41f, tap[8] ? 1.22f : 1.43f, 0);
  }
  if (g.phase == SELECT && guide) {
    if (tap[4] || tap[5] || tap[2])
      guide = 0;
    else if (g.route == CROWNLINE && tap[0] != tap[1]) {
      lateLight ^= 1;
      guide = 0;
      hitSound(PAWL, .44f, lateLight ? .79f : 1.32f, .08f);
    } else if (tap[9] && g.trail && g.route == CROWNLINE) {
      helmetFlips ^= 1;
      hitSound(PAWL, .39f, helmetFlips ? 1.28f : .85f, 0);
    } else if (tap[6] && g.trail && (bestSweep >= 3 || hasSolar() || hasVolt())) {
      changeFrame();
      hitSound(PAWL, .42f, .83f + g.paint * .094f, 0);
    }
    return;
  }
  if (g.phase == SELECT && tap[4] && !tap[2]) {
    guide = 1;
    return;
  }
  if (!replay && atLine() && podiumTime < 600)
    ++podiumTime;
  if (replayInput(tap, held))
    return;
  // Reserve the two-button shortcut without changing the live camera.
  if (replayHeld)
    tap[6] = false;
  if (atLine() || g.phase == FALL) {
    if (tap[6]) {
      if (!finishShot && closeDuel()) {
        finishShot = PHOTO;
        hitSound(SHUTTER, .55f, 1, 0);
        photoZoom = 0;
        photoTilt = g.river.rain ? .56f : .32f;
      } else
        finishShot = finishShot == PHOTO ? 1 : (finishShot + 1) % 3;
    }
    if (finishShot == PHOTO) {
      photoZoom = fminf(1, fmaxf(0, photoZoom + .023f * (held[9] - held[8])));
      photoTilt = fminf(1.16f, fmaxf(.015f, photoTilt + .014f * (held[1] - held[0])));
    }
  } else {
    if (tap[7] && (g.phase == SELECT || waitingToRide || reviewing))
      hideDisplay = !hideDisplay;
    if (tap[6])
      cameraMode = (cameraMode + 1) % VIEWS;
  }
  if (tap[5] && g.phase == SELECT)
    cw_shell_to_title();
  else if (tap[5]) {
    reviewing = waitingToRide = 0;
    clearSeries();
    selectRoute(g.route);
  } else if (reviewing) {
    if (tap[2]) {
      latest = g.tick - 1;
      reviewing = 0;
    } else if (held[3] || held[0] != held[1]) {
      seekRide(g.tick + (held[3] ? -3 : held[1] ? 1 : -1));
    }
  } else if (g.phase == FALL && tap[8] && !tap[2] && approachTick >= 0) {
    finishHidden = finishShot = 0;
    resumeApproach();
    hitSound(PAWL, .51f, 1.38f, 0);
  } else if (g.phase == FALL && tap[3] && latest >= oldest) {
    finishHidden = finishShot = 0;
    seekRide(latest);
  } else if (waitingToRide) {
    if (held[2])
      waitingToRide = 0;
  } else if (g.phase == FALL && g.fallTicks >= 64 && checkpoint.tick && tap[4]) {
    g = checkpoint;
    finishHidden = finishShot = 0;
    retryApproach = 0;
    startHistory();
    waitingToRide = 1;
    // Discard airborne debris from the failed attempt. Seed the next
    // wheel sample at the restored rival instead of the start line.
    seedTracks();
  } else if (g.phase != RACING) {
    if (g.phase == SELECT && !tap[2] && (tap[8] || tap[9]))
      nextMode(tap[8] - tap[9]);
    if (g.phase == SELECT && mode == RACE_MODE && tap[3] && hasGhost(records, g.route))
      ghostEnabled = !ghostEnabled;
    if (g.phase == SELECT && mode == FLOW_MODE && tap[3] && !tap[2]) {
      copySelected = !copySelected;
      selectRoute(g.route);
    }
    if (g.phase == SELECT && mode == TRAIL_MODE && tap[3] && !tap[2]) {
      directSelected = !directSelected;
      selectRoute(g.route);
    }
    if (g.phase == SELECT && mode == SPRINT_MODE && tap[3] && !tap[2]) {
      selectedSprint = selectedSprint % SPRINTS + 1;
      selectRoute(g.route);
    }
    // Steering on the launch frame must not switch courses.
    if (g.trap.id && atLine() && tap[4]) {
      trapGrid(1 + g.trap.id % TRAPS);
    } else if (g.river.active && showdown.round && atLine() && !g.practice && (tap[2] || tap[4])) {
      if (advanceShowdown(&showdown)) {
        stopBeds();
        duelGrid(showdownRace(&showdown, showdown.round));
        hitSound(PAWL, .56f, 1.18f, 0);
      }
    } else if (g.river.open && pursuit.leg && atLine() && !g.practice && (tap[2] || tap[4])) {
      if (advancePursuit(&pursuit)) {
        stopBeds();
        duelGrid(pursuit.leg == 2 ? OPEN_RIDGE : SUN_BOWL);
        hitSound(PAWL, .56f, 1.18f, 0);
      }
    } else if (g.four.active && atLine() && tap[4]) {
      crossGrid(g.river.open == UPPER_RIDGE, g.four.joker.active);
    } else if (g.river.open && atLine() && tap[4]) {
      duelGrid(duelID(&g));
    } else if (g.river.active && !showdown.round && atLine() && tap[4]) {
      duelGrid((duelID(&g) + 1) % DUELS);
    } else if (g.sprint && g.phase == FIRST && tap[4]) {
      selectedSprint = selectedSprint % SPRINTS + 1;
      selectRoute((g.route + (selectedSprint == 1)) % ROUTES);
    } else if (g.cup && (g.phase == FIRST || g.phase == SECOND) && tap[4]) {
      selectRoute(nextRound());
    } else if (tap[2]) {
      if (g.phase != SELECT)
        stopBeds();
      checkpoint = (Ride){0};
      bool river = g.river.active;
      if (g.trap.id)
        startTrap(&g, g.trap.id);
      else if (g.four.joker.active)
        startJoker(&g, g.river.open == UPPER_RIDGE);
      else if (g.four.active)
        startFourCross(&g, g.river.open == UPPER_RIDGE);
      else if (river && wholeRidge(&g))
        startEnduro(&g);
      else if (river && g.river.open == UPPER_RIDGE)
        startBowl(&g);
      else if (river && g.river.pursuit)
        startPursuit(&g, pursuit.carry);
      else if (river && g.river.open)
        startRidge(&g);
      else if (river && g.river.rain)
        startRain(&g);
      else if (river && g.river.wire)
        startHighWire(&g);
      else if (river)
        startRiverRun(&g);
      else
        reset(&g, g.route, true);
      if (mode == CUP_MODE)
        startCup(&g);
      if (mode == SPRINT_MODE)
        startSprint(&g, selectedSprint);
      if (mode == TRAIL_MODE) {
        if (!river && !g.trap.id)
          startTrail(&g);
        g.direct = directSelected;
        g.jersey = jerseyRank(records, g.route, g.direct);
        g.paint = fittedPaint();
      }
      g.freeride = mode == FREERIDE_MODE;
      g.flow = mode == FLOW_MODE;
      g.copycat = g.flow && copySelected;
      if (g.copycat)
        g.rival = 8.47f;
      resetResults();
      seedTracks();
      startHistory();
    } else if (g.phase == SELECT && (tap[0] || tap[1]))
      selectRoute((g.route + ROUTES + tap[1] - tap[0]) % ROUTES);
  } else {
    remember();
    float raised = g.frontLift, height = g.height, oldBank = g.bankHeight, oldGap = g.s - g.rival;
    // Keep the direction of the glance in the rewind history just
    // like fork travel. Looking never changes the steering input.
    cw_vec2 look =
        cw_input_vector_named(0, "look_left", "look_right", "look_up", "look_down", CW_DEADZONE_RADIAL, .18f);
    g.lookX += .158f * (look.x - g.lookX);
    g.lookY += .158f * (look.y - g.lookY);
    if (fabsf(g.lookX) < .0001f)
      g.lookX = 0;
    if (fabsf(g.lookY) < .0001f)
      g.lookY = 0;
    float axis = cw_action_raw_strength(0, button[1]) - cw_action_raw_strength(0, button[0]);
    // Ease into corrections near centre. Digital input still gives full lock.
    float travel = fmaxf(0, (fabsf(axis) - .12f) / .88f);
    float steer = copysignf(travel * (.56f + .44f * travel), axis);
    outlookInput(held, tap, look);
    if (g.trail && !g.scope && tap[9] && g.bike.airTicks)
      startTrailFlip(&g, steer);
    else if (g.trail && !g.trap.id && !g.river.active && !g.jump.id && !g.scope && tap[9] && challenge(&g)) {
      hitSound(PAWL, .42f, 1.55f, 0);
      cw_input_rumble(0, .08f, .26f, 65);
    }
    // Keep the stick free for fine lateral corrections while tucking.
    // This binding never scrolls a route menu or a replay camera.
    bool trigger = g.trail && cw_action_pressed(0, tuckTrigger);
    if (!g.scope && (tap[8] || (trigger && cw_action_just_pressed(0, tuckTrigger))))
      pump(&g);
    g.holdJump = g.trail && held[4] && !g.scope;
    g.pulling = held[9] && !g.scope;
    g.crouch = (held[8] || trigger) && !g.scope;
    g.hands.held = g.river.open && !g.scope && cw_action_pressed(0, enduroTrigger);
    int priorHands = g.hands.stage;
    bool catching = canCatch(&g);
    float oldMargin = g.direct ? marginAtWheel() : 0;
    float oldS = g.s;
    bool bermReady = g.berm.ready, edgeReady = g.rim.ready;
    float approach = ticksToFord(&g);
    // The click precedes the sweet spot by one typical reaction time.
    bool approaching = g.jump.id && !g.jump.launch && !g.jump.landing && ticksToLip(&g) > 13;
    bool descending = pumpWindow(&g);
    int fork = g.four.joker.choice[OPPONENTS];
    int firstPost = g.four.joker.entry[OPPONENTS];
    float priorTip = g.tap.rotation;
    advance(&g, g.scope ? 0 : steer, held[2] && !g.scope, held[3], tap[4] && !g.scope);
    if (g.four.joker.active && g.phase == RACING) {
      const Joker *j = &g.four.joker;
      bool entry = j->entry[OPPONENTS] && !firstPost;
      bool stamp = firstPost && j->clear[OPPONENTS];
      if (entry || stamp || fork != j->choice[OPPONENTS]) {
        hitSound(PAWL, .57f, stamp ? 1.81f : entry ? 1.24f : .72f, 0);
        cw_input_rumble(0, stamp ? .37f : .08f, entry ? .23f : .42f, stamp ? 116 : 54);
      }
    }
    if (!catching && canCatch(&g)) {
      hitSound(PAWL, .37f, 1.42f, 0);
      cw_input_rumble(0, .08f, .32f, 67);
    }
    if (g.hands.stage != priorHands && g.hands.stage == HAND_DONE) {
      hitSound(FORK, .34f, 1.18f, 0);
      cw_input_rumble(0, .38f, .28f, 115);
    }
    if (g.tap.lock > 0)
      g.lockedDistance += g.tap.lock * (wheelDistance(g.s) - wheelDistance(oldS));
    if (g.tap.stage == TIP_SQUEEZE && priorTip < TIP_START && g.tap.rotation >= TIP_START) {
      hitSound(PAWL, .46f, 1.29f, .23f);
      cw_input_rumble(0, .047f, .41f, 68);
    }
    if (g.jump.id && g.phase == RACING) {
      if (approaching && !g.bike.airTicks && ticksToLip(&g) <= 13) {
        hitSound(PAWL, .46f, 1.53f, 0);
        cw_input_rumble(0, .04f, .41f, 66);
      } else if (!descending && !g.pumpReady && pumpWindow(&g)) {
        hitSound(PAWL, .38f, .83f, 0);
        cw_input_rumble(0, .25f, .09f, 82);
      }
    }
    if (approach > SKIM_EARLY + 10 && ticksToFord(&g) <= SKIM_EARLY + 10 && fordGuide() && !hideDisplay) {
      hitSound(PAWL, .34f, 1.32f, .22f);
      cw_input_rumble(0,.034f,.238f,63);
    }
    if (!edgeReady && g.rim.ready) {
      hitSound(PAWL, .37f, 1.41f, -.45f * bankSide(g.route));
      cw_input_rumble(0, .07f, .37f, 57);
    }
    if (!bermReady && g.berm.ready)
      cw_input_rumble(0, .052f, .31f, 56);
    recordCrossing(&currentLine, &g);
    if (held[3] && g.drift)
      g.lockedDistance += turnProgress(fabsf(g.drift) * 1.85f) * (wheelDistance(g.s) - wheelDistance(oldS));
    // The saddle is coming up fast. Give a little under half a second
    // to let go of Jump before a fully held input tips the bike back.
    if (g.trail && g.rear && !g.overBalance && raised < MANUAL_WARNING && g.frontLift >= MANUAL_WARNING)
      cw_input_rumble(0, .07f, .39f, 74);
    if (raised > 0 && !g.frontLift && !g.height && g.phase == RACING) {
      if (g.trail) {
        hitSound(FORK, g.overBalance ? .49f : .21f, .98f + .14f * (1 - g.overBalance), .05f);
        hitSound(CHAIN, g.overBalance ? .26f : .058f, 1.27f, .19f);
      } else
        hitSound(TYRES, g.overBalance ? .62f : .32f, 1.18f, .06f);
      cw_input_rumble(0, g.overBalance ? .43f : .22f, .13f, 72);
    }
    rideSound(height, oldBank, oldGap, oldS, held[3]);
    respondToTrick(height);
    // One pulse on entering the exposed strip. Check the live run
    // only, so seeking a replay cannot fire the controller.
    if (g.direct && g.phase == RACING && !g.height && oldMargin >= .61f && marginAtWheel() < .61f)
      cw_input_rumble(0, .14f, .48f, 82);
    saveCheckpoint(&checkpoint, &g);
    recordTrail(held[3], height > 0 && !g.height);
    crossWater(1,1,true);
    if (g.phase == FALL) {
      approachTick = findApproach();
      finishHidden = finishShot = 0;
    }
    if (height > 0 && !g.height && g.phase == RACING) {
      if (g.trail) {
        float load = turnProgress(g.contactSpeed / 6.5f);
        cw_input_rumble(0, .07f + .54f * load, .05f + .26f * load, (int)(39 + load * 71));
      } else
        cw_input_rumble(0,
                        g.pumped       ? .62f
                        : g.flipNotice ? .57f
                        : g.landing    ? .48f
                                       : .25f,
                        g.pumped ? .32f : .18f, 95);
    }
    if (g.jump.id) {
      if (g.jump.rolled == ROLLOUT && g.phase == RACING)
        screenJump();
      else if (g.phase == FIRST) {
        // An unusually fast attempt can run off the end of the
        // course during the rollout. Keep retry on the selected lip.
        g.phase = RACING;
        g.jump.rolled = ROLLOUT;
        screenJump();
      }
    } else if (g.trap.id) {
      if (g.trap.flash == TRAP_FEEDBACK) {
        bool hit = g.trap.miss <= 0;
        float side = tanhf(2.3f * g.trap.offset);
        float v = fminf(1, g.bike.speed / 44.f);
        hitSound(WHOOSH, .19f + .29f * v, .86f + .48f * v, hit ? .62f * side : -.65f * side);
        if (fabsf(g.trap.miss) < .17f)
          hitSound(CHAIN, .22f, .95f + v * .26f, .68f * side);
        hitSound(PAWL, .67f, hit ? 1.13f + .23f * g.trap.hits : .61f, 0);
        cw_input_rumble(0, hit ? .09f : .52f, hit ? .39f : .14f, hit ? 60 : 112);
      }
      if (atLine()) {
        newBest = storeTrap(records, &g);
        trapBest = trapRecord(records, &g);
        if (newBest)
          cw_shell_save_commit();
      }
    } else if (g.river.active) {
      if (atLine()) {
        newBest = storeRiver(records, &g);
        riverBest = g.four.active ? crossBest(records, &g) : duelRecord(records, g.direct, duelID(&g));
        bool posted = scoreShowdown(&showdown, records, &g);
        bool final = scorePursuit(&pursuit, records, &g);
        if (newBest || (posted && showdown.upgrade) || (final && pursuit.upgrade) ||
            (g.four.active && !g.practice))
          cw_shell_save_commit();
        bool won = g.phase == FIRST;
        hitSound(PAWL, .63f, won ? 1.81f : .81f, 0);
        cw_input_rumble(0, won ? .54f : .28f, .24f, 155);
      }
    } else if (g.trail) {
      newBest = storeTrail(records, &g);
      newStreak = storeTrailStreak(records, &g);
      trailBest = trailRecord(records, &g);
      trailFastest = trailTime(records, &g);
      bool jersey = awardJersey(records, &g);
      bool sweep = storeSweep(records, &g);
      if (sweep) {
        bestSweep = sweepRecord(records, &g);
        if (bestSweep >= 3) {
          g.sweep.award = bestSweep == SWEEP_MOVES ? SWEEP_NOTICE : 102;
          chosenPaint[g.route][g.direct] = 0;
        }
      }
      if (g.sweep.notice == SWEEP_NOTICE) {
        hitSound(PAWL, .53f, 1.37f, 0);
        cw_input_rumble(0, .38f, .52f, 188);
      }
      if (g.setDown == MANUAL_NOTICE) {
        newManual = storeManual(records, &g);
        bestBalance = manualRecord(records, &g);
        hitSound(PAWL, newManual ? .46f : .34f, newManual ? 1.35f : 1.07f, 0);
      }
      if (g.driftBoost == SLIDE_REPORT) {
        newSkid = storeSlide(records, &g);
        bestSlide = slideRecord(records, &g);
      }
      if (g.gap.notice == CLIFF_REPORT)
        awardNotch();
      if (g.skim.notice == SKIM_REPORT) {
        newSkim = storeSkim(records,&g);
        bestSkim = skimRecord(records,&g);
      }
      if (g.transfer.notice == TRANSFER_REPORT) {
        newTransfer = storeTransfer(records, &g);
        bestTransfer = transferRecord(records, &g);
      }
      if (g.rim.notice == EDGE_REPORT) {
        newEdge = storeEdge(records, &g);
        bestEdge = edgeRecord(records, &g);
      }
      if (newBest || newStreak || jersey || sweep || (newGap && g.gap.notice == CLIFF_REPORT) ||
          (newSkim && g.skim.notice == SKIM_REPORT) ||
          (newTransfer && g.transfer.notice == TRANSFER_REPORT) || (newEdge && g.rim.notice == EDGE_REPORT) ||
          (newManual && g.setDown == MANUAL_NOTICE) || (newSkid && g.driftBoost == SLIDE_REPORT))
        cw_shell_save_commit();
    } else if (storeCopy(records, &g)) {
      newBest = 1;
      cw_shell_save_commit();
    } else if (g.phase == FIRST && !g.practice && g.flow && !g.copycat &&
               g.centres > best[recordIndex(g.route, FLOW_MODE)]) {
      best[recordIndex(g.route, FLOW_MODE)] = g.centres;
      cw_shell_save_commit();
    } else if (g.phase == FIRST && !g.practice && g.freeride &&
               g.points > best[recordIndex(g.route, FREERIDE_MODE)]) {
      best[recordIndex(g.route, FREERIDE_MODE)] = g.points;
      cw_shell_save_commit();
    } else if (storeSprint(records, &g)) {
      newBest = 1;
      countSprints();
      cw_shell_save_commit();
    } else if (storeRound(records, &g)) {
      newBest = 1;
      cw_shell_save_commit();
    } else if (storeRace(records, &currentLine, &g)) {
      newBest = oldBest != g.tick;
      cw_shell_save_commit();
    }
  }
}
static void init(void *u) {
  cw_project_load_input();
  cw_quality_full_resolution(true);
  (void)u;
  const char *keys[] = {"left", "right", "pedal", "brake", "jump", "back", "camera", "display", "down", "up"};
  for (int i = 0; i < 10; i++)
    button[i] = cw_action_find(keys[i]);
  tuckTrigger = cw_action_find("tuck");
  enduroTrigger = cw_action_find("enduro");
  heavy = cw_font_load("fonts/Lato-BlackItalic.ttf", &(cw_font_desc){.sdf_padding = 8});
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){.title = "",
                                 .selection = CW_SHELL_SELECT_INVERSE,
                                 .draw_background = background,
                                 .draw_title = startScreen,
                                 .max_players = 1,
                                 .shared_screen = true,
                                 .prompts_setting = true,
                                 .game_save_size = sizeof(RecordBook),
                                 .game_save_version = 3,
                                 .title_item = chooseDescent,
                                 .start = begin,
                                 .menu_update = menu,
                                 .font = heavy,
                                 .accent = ORANGE});
  raceMenu();
  makeFoley();
  startBeds();
  records = cw_shell_game_save();
  best = records->best;
  countSprints();
  cw_debug_i32("game.drop", &g.trap.id);
  cw_debug_i32("game.beams", &g.trap.passed);
  cw_debug_i32("game.beamHits", &g.trap.hits);
  cw_debug_i32("game.exitSpeed", &g.trap.exitSpeed);
  cw_debug_i32("game.trapBest", &trapBest);
  cw_debug_i32("game.pursuit", &pursuit.leg);
  cw_debug_i32("game.pursuitCarry", &pursuit.carry);
  cw_debug_i32("game.pursuitPosted", &pursuit.posted);
  cw_debug_i32("game.pursuitBest", &pursuit.best);
  cw_debug_i32("game.pursuitUpgrade", &pursuit.upgrade);
  cw_debug_i32("game.showdown", &showdown.round);
  cw_debug_i32("game.showdownWins", &showdown.wins);
  cw_debug_i32("game.showdownTotal", &showdown.total);
  cw_debug_i32("game.showdownAward", &showdown.award);
  cw_debug_i32("game.showdownUpgrade", &showdown.upgrade);
  cw_debug_i32("game.raceShell", &raceShell);
  cw_debug_i32("game.river", &g.river.active);
  cw_debug_i32("game.openRidge", &g.river.open);
  cw_debug_i32("game.fourCross", &g.four.active);
  cw_debug_i32("game.joker", &g.four.joker.active);
  cw_debug_i32("game.jokerNext", &g.four.joker.choice[OPPONENTS]);
  cw_debug_i32("game.jokerEntry", &g.four.joker.entry[OPPONENTS]);
  cw_debug_i32("game.jokerDone", &g.four.joker.clear[OPPONENTS]);
  cw_debug_i32("game.jokerRed", &g.four.joker.clear[0]);
  cw_debug_i32("game.jokerTeal", &g.four.joker.clear[1]);
  cw_debug_i32("game.jokerAmber", &g.four.joker.clear[2]);
  cw_debug_i32("game.crossPlace", &g.four.place);
  cw_debug_i32("game.crossWheel", &g.four.wheel);
  cw_debug_i32("game.crossPasses", &g.four.gains);
  cw_debug_i32("game.crossFirst", &g.four.leader);
  cw_debug_f32("game.crossRed", &g.four.rider[0].line);
  cw_debug_f32("game.crossTeal", &g.four.rider[1].line);
  cw_debug_f32("game.crossAmber", &g.four.rider[2].line);
  cw_debug_i32("game.enduroSector", &g.river.sector);
  cw_debug_i32("game.enduroFirst", &g.river.split[0]);
  cw_debug_i32("game.enduroRed", &g.river.redSplit[0]);
  cw_debug_i32("game.highWire", &g.river.wire);
  cw_debug_i32("game.afterRain", &g.river.rain);
  cw_debug_i32("game.visor", &visorHits);
  cw_debug_f32("game.grime", &g.river.clay[1]);
  cw_debug_f32("game.redGrime", &g.river.clay[0]);
  cw_debug_i32("game.riverTime", &g.river.time);
  cw_debug_i32("game.riverBest", &riverBest);
  cw_debug_i32("game.riverPasses", &g.river.passes);
  cw_debug_f32("game.riverGap", &g.river.margin);
  cw_debug_i32("game.sprint", &g.sprint);
  cw_debug_i32("game.sprintTime", &sprintClock);
  cw_debug_i32("game.sprintBest", &sprintBest);
  cw_debug_i32("game.sprintGoal", &pacer.finish);
  cw_debug_i32("game.sprintMedal", &sprintRank);
  cw_debug_i32("game.sprintTotal", &sprintTotal);
  cw_debug_i32("game.cup", &g.cup);
  cw_debug_f32("game.redFlip", &redFlip);
  cw_debug_i32("game.place", &g.place);
  cw_debug_i32("game.cupRounds", &series.rounds);
  cw_debug_i32("game.cupPlace", &seriesPlace);
  cw_debug_i32("game.cupPoints", &series.points[0]);
  cw_debug_i32("game.cupBest", &roundBest);
  cw_debug_i32("game.wake", &g.wake);
  cw_debug_f32("game.teal", &g.pack[1].s);
  cw_debug_f32("game.gold", &g.pack[2].s);
  cw_debug_i32("game.ghostEnabled", &ghostEnabled);
  cw_debug_i32("game.ghostActive", &ghostActive);
  cw_debug_i32("game.ghostAvailable", &ghostAvailable);
  cw_debug_i32("game.ghostVisible", &ghostVisible);
  cw_debug_i32("game.ghostTime", &finishTick);
  cw_debug_i32("game.newBest", &newBest);
  cw_debug_f32("game.ghostDistance", &ghost.s);
  cw_debug_f32("game.ghostX", &ghost.x);
  cw_debug_f32("game.ghostHeight", &ghost.height);
  cw_debug_f32("game.delta", &deltaSeconds);
  cw_debug_i32("game.mode", &mode);
  cw_debug_i32("game.trail", &g.trail);
  cw_debug_i32("game.duelTime", &g.duel.time);
  cw_debug_i32("game.duelElapsed", &g.duel.elapsed);
  cw_debug_i32("game.duelHold", &g.duel.ahead);
  cw_debug_i32("game.duelWins", &g.duel.wins);
  cw_debug_i32("game.duelAttempts", &g.duel.attempts);
  cw_debug_i32("game.duelBlocked", &g.duel.blocked);
  cw_debug_f32("game.duelGap", &g.duel.gap);
  cw_debug_f32("game.duelLine", &g.duel.line);
  cw_debug_i32("game.jerseys", (int *)&records->jerseys);
  cw_debug_i32("game.direct", &g.direct);
  cw_debug_i32("game.jersey", &g.jersey);
  cw_debug_i32("game.trailFastest", &trailFastest);
  cw_debug_f32("game.lookX", &g.lookX);
  cw_debug_f32("game.lookY", &g.lookY);
  cw_debug_i32("game.scope", &g.scope);
  cw_debug_f32("game.pan", &g.pan);
  cw_debug_f32("game.tilt", &g.tilt);
  cw_debug_i32("game.trailJumps", &g.jumps);
  cw_debug_i32("game.trailPumps", &g.pumps);
  cw_debug_i32("game.newStreak", &newStreak);
  cw_debug_i32("game.trailBest", &trailBest);
  cw_debug_i32("game.trailAir", &g.bike.airTicks);
  cw_debug_i32("game.trailFlight", &g.bike.span);
  cw_debug_i32("game.guideFlight", &g.guide.span);
  cw_debug_f32("game.lastJump", &g.lastJump);
  cw_debug_i32("game.crownTrail", &records->trail[CROWNLINE]);
  cw_debug_f32("game.velocity", &g.bike.speed);
  cw_debug_f32("game.guideHeight", &g.guide.height);
  cw_debug_i32("game.guide", &guide);
  cw_debug_i32("game.sunset", &lateLight);
  cw_debug_i32("game.cloudSea", &lowCloud);
  cw_debug_i32("game.eagleTick", &g.eagleTick);
  cw_debug_f32("game.quillX", &farPrimary.x);
  cw_debug_f32("game.quillY", &farPrimary.y);
  cw_debug_f32("game.quillZ", &farPrimary.z);
  cw_debug_i32("game.flow", &g.flow);
  cw_debug_i32("game.copycat", &g.copycat);
  cw_debug_i32("game.attempts", &g.attempts);
  cw_debug_i32("game.matches", &g.matches);
  cw_debug_i32("game.doubles", &g.doubles);
  cw_debug_i32("game.copyStreak", &g.run);
  cw_debug_i32("game.response", &g.response);
  cw_debug_i32("game.copyBest", &copyBest);
  cw_debug_i32("game.copyBonus", &copyBonus);
  cw_debug_i32("game.flowBest", &best[recordIndex(CLOUDSPIRE, FLOW_MODE)]);
  cw_debug_i32("game.centres", &g.centres);
  cw_debug_i32("game.streak", &g.streak);
  cw_debug_i32("game.longest", &g.longest);
  cw_debug_i32("game.autoJumps", &g.autoJumps);
  cw_debug_i32("game.points", &g.points);
  cw_debug_i32("game.combo", &g.combo);
  cw_debug_f32("game.frontLift", &g.frontLift);
  cw_debug_f32("game.tuck", &g.tuck);
  cw_debug_f32("game.draft", &g.draft);
  cw_debug_i32("game.passes", &g.passes);
  cw_debug_f32("game.rival", &g.rival);
  cw_debug_i32("game.drifts", &g.drifts);
  cw_debug_i32("game.skidCount", &g.skidCount);
  cw_debug_i32("game.skidTime", &g.skidTime);
  cw_debug_i32("game.bestSlide", &bestSlide);
  cw_debug_i32("game.applause", &shoutTicks);
  cw_debug_i32("game.sweep", &g.sweep.count);
  cw_debug_i32("game.sweepMoves", &g.sweep.active);
  cw_debug_i32("game.sweepPeak", &g.sweep.best);
  cw_debug_i32("game.sweepWin", &g.sweep.notice);
  cw_debug_i32("game.sweepBank", &g.sweep.bank);
  cw_debug_i32("game.bestSweep", &bestSweep);
  cw_debug_i32("game.paint", &g.paint);
  cw_debug_f32("game.skidRun", &g.skidRun);
  cw_debug_f32("game.treadGap", &treadGap);
  cw_debug_f32("game.seatedGap", &seatedGap);
  cw_debug_f32("game.skidChain", &g.skidChain);
  cw_debug_f32("game.drift", &g.drift);
  cw_debug_i32("game.driftCatch", &g.driftCatch);
  cw_debug_i32("game.whips", &g.whips);
  cw_debug_i32("game.flip", &g.flip);
  cw_debug_i32("game.spot", &g.spot);
  cw_debug_i32("game.flips", &g.flips);
  cw_debug_i32("game.offAxis", &g.offAxis);
  cw_debug_i32("game.turns", &g.turns);
  cw_debug_i32("game.second", &g.second);
  cw_debug_i32("game.third", &g.third);
  cw_debug_i32("game.bestTurns", &bestTurns);
  cw_debug_i32("game.multiCount", &multiTotal);
  cw_debug_i32("game.jumpTrick", &liveBike.jump.trick);
  cw_debug_i32("game.flipStart", &g.flipStart);
  cw_debug_i32("game.flipNotice", &g.flipNotice);
  cw_debug_f32("game.ghostFlip", &ghost.flip);
  cw_debug_f32("game.kick", &g.kick);
  cw_debug_i32("game.sideways", &g.sideways);
  cw_debug_i32("game.manuals", &g.manuals);
  cw_debug_i32("game.manualEntry", &g.manualEntry);
  cw_debug_i32("game.rear", &g.rear);
  cw_debug_i32("game.washout", &g.washout);
  cw_debug_i32("game.bestBalance", &bestBalance);
  cw_debug_i32("game.newManual", &newManual);
  cw_debug_f32("game.balance", &g.manualDistance);
  cw_debug_f32("game.bestManual", &g.bestManual);
  cw_debug_f32("game.lastManual", &g.lastManual);
  cw_debug_i32("game.overBalance", &g.overBalance);
  cw_debug_i32("game.carves", &g.carves);
  cw_debug_i32("game.pumped", &g.pumped);
  cw_debug_i32("game.bestPoints", &best[recordIndex(CLOUDSPIRE, FREERIDE_MODE)]);
  cw_debug_f32("game.distance", &g.s);
  cw_debug_f32("game.speed", &g.speed);
  cw_debug_f32("game.x", &g.x);
  cw_debug_f32("game.slide", &g.slide);
  cw_debug_f32("game.lean", &g.lean);
  cw_debug_f32("game.fork", &g.compression);
  cw_debug_i32("game.cloudspireBest", &best[recordIndex(CLOUDSPIRE, RACE_MODE)]);
  cw_debug_i32("game.crownBest", &best[recordIndex(CROWNLINE, RACE_MODE)]);
  cw_debug_i32("game.crownFlow", &best[recordIndex(CROWNLINE, FLOW_MODE)]);
  cw_debug_i32("game.checkpoint", &checkpoint.tick);
  cw_debug_i32("game.podiumTime", &podiumTime);
  cw_debug_f32("game.photoTilt", &photoTilt);
  cw_debug_f32("game.photoZoom", &photoZoom);
  cw_debug_i32("game.finishShot", &finishShot);
  cw_debug_i32("game.finishHidden", &finishHidden);
  cw_debug_i32("game.replay", &replay);
  cw_debug_i32("game.lens", &replayShot);
  cw_debug_i32("game.highlight", &reelTick);
  cw_debug_f32("game.trackside", &tracksideStation);
  cw_debug_f32("game.framing", &tracksideFrame);
  cw_debug_f32("game.lensX", &tracksideEye.x);
  cw_debug_f32("game.lensY", &tracksideEye.y);
  cw_debug_f32("game.lensZ", &tracksideEye.z);
  cw_debug_i32("game.replayRun", &replayRun);
  cw_debug_i32("game.replayHUD", &replayHUD);
  cw_debug_i32("game.reviewing", &reviewing);
  cw_debug_i32("game.waiting", &waitingToRide);
  cw_debug_i32("game.gridTicks", &gridTicks);
  cw_debug_f32("game.wind", &rushGain);
  cw_debug_i32("game.practice", &g.practice);
  cw_debug_i32("game.demo", &demo);
  cw_debug_f32("game.brakePull", &g.brakePull);
  cw_debug_i32("game.noHanders", &g.hands.landed);
  cw_debug_i32("game.handStage", &g.hands.stage);
  cw_debug_i32("game.handTime", &g.hands.full);
  cw_debug_i32("game.handBest", &g.hands.best);
  cw_debug_f32("game.reach", &g.hands.reach);
  cw_debug_i32("game.brakeTaps", &g.tap.landed);
  cw_debug_i32("game.tapStage", &g.tap.stage);
  cw_debug_f32("game.tapRotation", &g.tap.rotation);
  cw_debug_f32("game.rearLock", &g.tap.lock);
  cw_debug_f32("game.tipAngle", &g.tap.pitch);
  cw_debug_i32("game.spotChoice", &jumpChoice);
  cw_debug_i32("game.jumpId", &g.jump.id);
  cw_debug_i32("game.jumpApex", &g.jump.apex);
  cw_debug_i32("game.jumpPeak", &g.jump.peak);
  cw_debug_i32("game.jumpLaunch", &g.jump.launch);
  cw_debug_i32("game.jumpLanding", &g.jump.landing);
  cw_debug_i32("game.jumpFilm", &jumpFilm);
  cw_debug_i32("game.jumpMedal", &jumpMedal);
  cw_debug_i32("game.jumpBest", &jumpBest);
  cw_debug_i32("game.jumpResult", &liveBike.jump.rank);
  cw_debug_i32("game.jumpNew", &jumpNew);
  cw_debug_i32("game.bestGap", &bestGap);
  cw_debug_i32("game.newGap", &newGap);
  cw_debug_i32("game.gapRuns", &g.gap.runs);
  cw_debug_i32("game.gapPending", &g.gap.pending);
  cw_debug_i32("game.gapRoll", &g.gap.rollout);
  cw_debug_i32("game.gapSite", &g.gap.site);
  cw_debug_f32("game.gapAir", &g.gap.metres);
  cw_debug_f32("game.gapOutside", &g.gap.width);
  cw_debug_f32("game.gapLast", &g.gap.last);
  cw_debug_i32("game.bestTransfer", &bestTransfer);
  cw_debug_i32("game.newTransfer", &newTransfer);
  cw_debug_i32("game.skim", &g.skim.state);
  cw_debug_i32("game.skimWet", &g.skim.wet);
  cw_debug_i32("game.skimNotice", &g.skim.notice);
  cw_debug_f32("game.skimSpeed", &g.skim.speed);
  cw_debug_f32("game.skimGain", &g.skim.gain);
  cw_debug_i32("game.bestSkim", &bestSkim);
  cw_debug_i32("game.newSkim", &newSkim);
  cw_debug_i32("game.crossing", &g.transfer.flight);
  cw_debug_i32("game.turnBack", &g.transfer.roll);
  cw_debug_i32("game.transfers", &g.transfer.runs);
  cw_debug_f32("game.transferWidth", &g.transfer.across);
  cw_debug_f32("game.transferGain", &g.transfer.gain);
  cw_debug_i32("game.bestEdge", &bestEdge);
  cw_debug_i32("game.edgeReady", &g.rim.ready);
  cw_debug_i32("game.edgeRuns", &g.rim.runs);
  cw_debug_f32("game.edgeMetres", &g.rim.metres);
  cw_debug_f32("game.edgeLast", &g.rim.last);
  cw_debug_f32("game.edgeGain", &g.rim.gain);
  cw_debug_i32("game.bermLoad", &g.berm.load);
  cw_debug_i32("game.bermReady", &g.berm.ready);
  cw_debug_i32("game.bermPumps", &g.berm.pumps);
  cw_debug_f32("game.bermGain", &g.berm.gain);
  cw_debug_f32("game.bankHeight", &g.bankHeight);
  cw_debug_f32("game.bankRoll", &g.bankRoll);
  cw_debug_i32("game.hidden", &hideDisplay);
  cw_debug_i32("game.camera", &cameraMode);
  cw_debug_i32("game.helmetFlips", &helmetFlips);
  cw_debug_f32("game.headVertical", &headVertical);
  cw_debug_i32("game.tricks", &g.tricks);
  cw_debug_i32("game.spin", &g.spin);
  cw_debug_i32("game.phase", &g.phase);
  cw_debug_i32("game.fescueRoots", &fescueRoots);
  cw_debug_i32("game.pressedRoots", &pressedRoots);
  cw_debug_i32("game.creasedRoots", &creasedRoots);
  cw_debug_i32("game.treadContacts", &treadContacts);
  cw_debug_i32("game.treadSignature", &treadSignature);
  cw_debug_i32("game.cityCorners", &cityCorners);
  cw_debug_i32("game.cityUnique", &cityUnique);
  cw_debug_i32("game.memoryPages", &memoryPages);
  cw_debug_i32("game.tick", &g.tick);
  cw_debug_i32("game.route", &g.route);
  cw_debug_i32("game.cleared", &g.cleared);
  cw_debug_i32("game.missed", &g.missedGap);
  cw_debug_i32("game.fallTicks", &g.fallTicks);
  cw_debug_i32("game.fallMetres", &fallMetres);
  cw_debug_i32("game.approach", &approachTick);
  cw_debug_i32("game.gates", &g.gates);
  cw_debug_i32("game.outsideGates", &g.outsideGates);
  cw_debug_i32("game.outsideBoost", &g.outsideBoost);
}
cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
  static cw_app_desc a = {.title = "Skybreak",
                          .width = 1920,
                          .height = 1080,
                          .debug = true,
                          .init = init,
                          .shutdown = shutdownRide,
                          .fixed_update = fixed,
                          .render = draw};
  cw_project_apply_app(&a);
  // Preserve the order of surfaces on the valley floor 1.5 km below.
  a.reversed_depth = true;
  a.save = cw_shell_save_region();
  a.save_size = cw_shell_save_region_size();
  return cw_scene_app("scenes/main.cwscene", &a);
}
