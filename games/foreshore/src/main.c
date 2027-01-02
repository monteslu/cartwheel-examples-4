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
#include "race.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define C cw_hex
#define V cw_v2
#include <stdlib.h>
static Race g, attract;
static Recording recording;
static struct {
  Race run;
  int active, paused, rate, subTick, camera, hidden, seekDir, held, guide, first;
} replay;
static Drill drill;
static Match match;
static Cup cup;
static int nextCard;
// Hold the sprint finish and enough history for the tire traces at
// the start of a slow motion review. The full-course tape stays separate.
enum { FINISH_FRAMES = 150, HISTORY = FINISH_FRAMES + 72 };
static struct {
  Race run, frames[HISTORY];
  int active, count, first, frame, paused, camera, half, hidden;
} finishCam;
static int finishTicks, practiceFinish;
static Practice practice;
static float lensWeight[3] = {1, 0, 0}, lensOrigin[3];
static int lensTicks, menuAxis;
static float stick;
static int chosen, camera, titleTicks, lensNotice;
typedef struct {
  // A version 1 save already stores the Open record in the first int.
  // Keep the offsets used by the three existing classes. The shell
  // preserves this prefix and zeroes the extension on an old save.
  int best[3], score[3], wins[3];
  int time, high, runs, split[GATES];
  RunLine line;
  int rainBest, rainScore, rainWins;
  int packBest, packScore, packWins;
  Posture posture;
  CupBook cup;
  int passBest, passScore, passWins;
} Records;
_Static_assert(offsetof(Records, rainBest) == 5728, "Keep the pre-Squall save layout intact");
_Static_assert(offsetof(Records, packBest) == 5740, "Keep Squall records in their original position");
_Static_assert(offsetof(Records, posture) == 5752, "Keep Pack records in their original position");
_Static_assert(offsetof(Records, cup) == 6104, "Keep Slalom posture in the original position");
_Static_assert(offsetof(Records, passBest) == 6128, "Keep the saved Cup checkpoint in its original position");
_Static_assert(sizeof(Records) <= CW_SHELL_GAME_SAVE_MAX, "Foreshore saved line exceeds the save slot");
static RunLine attempt;
static Posture attemptPosture;
static struct {
  Ghost rider;
  int ready, enabled, shown, delta, notice;
  float opacity, view;
} ghost = {.enabled = 1};
static Records *book;
static int oldBest, award, delta;
static void resetGhost(void) {
  ghost.ready = validLine(&book->line, book->time);
  ghost.rider = (Ghost){0};
  ghost.shown = ghost.delta = ghost.notice = 0;
  ghost.opacity = ghost.view = 0;
}
static void paceGhost(void) {
  ghost.shown = 0;
  ghost.opacity = 0;
  if (!ghost.ready || !ghost.enabled || g.phase != RIDING) {
    ghost.view *= .923f;
    return;
  }
  ghost.rider = followLine(&book->line, g.ticks);
  followPosture(&book->posture, &ghost.rider);
  ghost.delta = lineDelta(&book->line, &g);
  // Fade on approach so a ghost never hides the player, the next
  // timing post, or the low camera during a close overtake.
  float lead = (ghost.rider.s - g.s) * (g.lookBack ? -1 : 1);
  float reach = hypotf(lead, ghost.rider.x - g.x);
  float fade = fminf((reach - .619f) / 1.307f, (lead + 1.199f) / 1.416f);
  fade = fminf(fade, (127 - lead) / 29.f);
  fade = fminf(fade, (book->line.ticks - g.ticks) / 29.f);
  ghost.opacity = .436f * fmaxf(0, fminf(1, fade));
  ghost.shown = ghost.opacity > .009f;
  float target = ghost.shown && !g.lookBack ? fminf(1, ghost.opacity * 3.6f) : 0;
  ghost.view += .092f * (target - ghost.view);
}
static int bestTime(int mode) {
  if (mode == HIGH_PASS)
    return book->passBest;
  if (mode == PACK)
    return book->packBest;
  return mode == SLALOM ? book->time : mode == SQUALL ? book->rainBest : book->best[mode];
}
static void saveResult(void) {
  oldBest = bestTime(g.mode);
  if (g.mode == SLALOM) {
    int time = g.trial.clock;
    award = medal(time);
    if (!oldBest || time < oldBest || (time == oldBest && !ghost.ready)) {
      book->time = time;
      book->line = attempt;
      book->posture = attemptPosture;
      ghost.ready = validLine(&book->line, time);
      memcpy(book->split, g.trial.split, sizeof book->split);
    }
    if (g.points > book->high)
      book->high = g.points;
    book->runs++;
  } else if (g.mode == HIGH_PASS) {
    if (!oldBest || g.ticks < oldBest)
      book->passBest = g.ticks;
    if (g.points > book->passScore)
      book->passScore = g.points;
    book->passWins++;
  } else if (g.mode == PACK) {
    if (!oldBest || g.ticks < oldBest)
      book->packBest = g.ticks;
    if (g.points > book->packScore)
      book->packScore = g.points;
    book->packWins++;
  } else if (g.mode == SQUALL) {
    if (!oldBest || g.ticks < oldBest)
      book->rainBest = g.ticks;
    if (g.points > book->rainScore)
      book->rainScore = g.points;
    book->rainWins++;
  } else {
    int k = g.mode;
    if (!oldBest || g.ticks < oldBest)
      book->best[k] = g.ticks;
    if (g.points > book->score[k])
      book->score[k] = g.points;
    book->wins[k]++;
  }
  cw_shell_save_commit();
}

#include "world.inc"
#include "coastal_audio.inc"
static cw_font heavy, sans;
static cw_action buttons[10];
#define ORANGE C(0xff682aff)
#define INK C(0x170f24d9)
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
#include "presentation.inc"

static void resetDemo(void) {
  wipeMarks();
  raceClass(&attract, chosen);
  titleTicks = 0;
  int opening = cup.state == CUP_SELECT && cup.entry.round == CUP_FINAL ? 2211
                : chosen == HIGH_PASS                                   ? 693
                : chosen == SLALOM                                      ? 1015
                : chosen == PACK                                        ? 45
                                                                        : 253;
  for (int k = 0; k < opening; k++) {
    exhibition(&attract);
    if (k >= opening - 68)
      skateTrace(&attract);
  }
}
static void firstDemo(void) {
  practice = (Practice){0};
  drill = (Drill){0};
  match = (Match){0};
  finishCam.active = 0;
  replay.active = replay.guide = replay.first = recording.length = finishTicks = practiceFinish = 0;
  soleGap = soleShift = maxHandGap = maxReach = maxWheelGap = maxRimGap = maxRoll = 0;
  oldBest = award = delta = 0;
  menuAxis = 0;
  lensTicks = 0;
  for (int i = 0; i < 3; i++)
    lensWeight[i] = i == camera;
  raceClass(&g, chosen);
  g.phase = TITLE;
  resetGhost();
  lensNotice = 0;
  resetDemo();
}
static void begin(int players, void *u) {
  (void)players;
  (void)u;
  cup = (Cup){0};
  firstDemo();
}
static void menu(cw_shell_screen s, void *u) {
  (void)u;
  if (s == CW_SHELL_TITLE)
    cw_shell_start(1);
}
static void cameraInput(void) {
  if (lensNotice)
    lensNotice--;
  if (cw_action_just_pressed(0, buttons[5])) {
    memcpy(lensOrigin, lensWeight, sizeof lensOrigin);
    camera = (camera + 1) % 3;
    lensTicks = 17;
    lensNotice = 72;
    cw_input_rumble(0, .062f, .142f, 37);
  }
  if (lensTicks) {
    float t = ease((18 - lensTicks) / 17.f);
    for (int i = 0; i < 3; i++)
      lensWeight[i] = lensOrigin[i] + ((i == camera) - lensOrigin[i]) * t;
    lensTicks--;
  }
}
static void startRun(void) {
  practice = (Practice){0};
  drill = (Drill){0};
  match = (Match){0};
  finishCam.active = 0;
  replay.active = replay.guide = replay.first = recording.length = finishTicks = practiceFinish = 0;
  soleGap = soleShift = maxHandGap = maxReach = maxWheelGap = maxRimGap = maxRoll = 0;
  oldBest = award = delta = 0;
  lensNotice = 0;
  raceClass(&g, chosen);
  resetGhost();
  if (chosen == SLALOM) {
    attemptPosture = (Posture){0};
    startLine(&attempt, &g);
  }
}
static uint8_t ridingButtons(void) {
  return riderKeys(cw_action_pressed(0, buttons[2]), cw_action_pressed(0, buttons[3])) |
         (cw_action_pressed(0, buttons[8]) ? AIR_BRAKE : 0) |
         (cw_action_pressed(0, buttons[9]) ? LOOK_BACK : 0);
}
static float steering(void) {
  // Give analogue steering more travel near centre. Digital directions
  // retain their full throw, including while rehearsing a saved line.
  float raw = cw_input_axis(0, buttons[0], buttons[1]);
  return raw * (.75f + .25f * fabsf(raw));
}
#include "review.inc"
#include "match.inc"
static void demoStep(void) {
  if ((++titleTicks & 1) == 0) {
    exhibition(&attract);
    skateTrace(&attract);
  }
  if (attract.phase != RIDING)
    resetDemo();
}
#include "series.inc"
static void readControls(void) {
  if (finishCam.active) {
    finishInput();
    return;
  }
  if (drill.state) {
    drillInput();
    return;
  }
  if (replay.active) {
    reviewInput();
    return;
  }
  if (cupInput())
    return;
  if (g.phase == TITLE && !practice.lesson && cw_action_just_pressed(0, buttons[8])) {
    chosen = chosen == HIGH_PASS ? OPEN : HIGH_PASS;
    begin(1, NULL);
    cw_input_rumble(0, .054f, .131f, 42);
    return;
  }
  if (cw_action_just_pressed(0, buttons[4])) {
    cw_input_rumble_stop(0);
    if (g.phase == TITLE && !practice.lesson && (chosen == OPEN || chosen == PACK))
      chosen = chosen == OPEN ? PACK : OPEN;
    begin(1, NULL);
    return;
  }
  if (ghost.notice)
    ghost.notice--;
  if (!practice.lesson && chosen == SLALOM && ghost.ready && cw_action_just_pressed(0, buttons[6])) {
    ghost.enabled = !ghost.enabled;
    ghost.notice = 75;
    cw_input_rumble(0, .066f, .116f, 33);
  }
  float raw = cw_input_axis(0, buttons[0], buttons[1]);
  stick = steering();
  bool startPressed = cw_action_just_pressed(0, buttons[2]);
  bool lessonPressed = cw_action_just_pressed(0, buttons[3]);
  bool drillPressed = cw_action_just_pressed(0, buttons[7]);
  bool upPressed = cw_action_just_pressed(0, buttons[6]);
  if (g.phase == TITLE) {
    if (cw_action_just_pressed(0, buttons[5]) && (chosen == OPEN || chosen == SQUALL)) {
      chosen = chosen == OPEN ? SQUALL : OPEN;
      resetDemo();
      cw_input_rumble(0, .074f, .142f, 51);
    }
    if (upPressed && (chosen == OPEN || chosen == PRO)) {
      startRun();
      startHeat(nextCard);
      return;
    }
    if (drillPressed) {
      beginReview(LEFT_PASS);
      return;
    }
    int dir = (raw > .564f) - (raw < -.564f);
    if (!menuAxis && dir) {
      // Leave the shortcuts to Pro (right) and Cruise (left) intact.
      static const int turn[2][CLASSES] = {{CRUISE, OPEN, SLALOM, PRO, CRUISE, CRUISE, CRUISE},
                                           {PRO, SLALOM, OPEN, CRUISE, PRO, PRO, OPEN}};
      chosen = turn[dir > 0][chosen];
      menuAxis = dir;
      resetDemo();
      cw_input_rumble(0, .049f, .11f, 34);
    }
    if (fabsf(raw) < .288f)
      menuAxis = 0;
    demoStep();
    if (lessonPressed) {
      practiceStart(&practice, &g);
      return;
    }
  }
  if (practice.state == READY_TO_RACE) {
    if (lessonPressed)
      practiceStart(&practice, &g);
    else if (startPressed) {
      chosen = OPEN;
      startRun();
    }
    return;
  }
  if (!practice.lesson && g.phase != RIDING) {
    if (match.heat) {
      if (startPressed)
        startHeat(matchOver(&match) ? nextCard : -1);
      else if (upPressed && matchOver(&match))
        startHeat(match.card);
      else if (lessonPressed)
        reviewSprint();
      else if (g.phase == WON && finishTicks < 36000)
        finishTicks++;
    } else if (startPressed)
      startRun();
    else if (g.phase != TITLE && recording.length && (lessonPressed || drillPressed)) {
      beginReview(OWN_RUN);
      if (drillPressed)
        takeOver(recording.length);
    } else if (g.phase == WON && finishTicks < 36000)
      finishTicks++;
    return;
  }
  cameraInput();
  uint8_t keys = ridingButtons();
  bool tuck = keys & HOLD_TUCK, slide = keys & HAND_SLIDE;
  float previousStation = g.s;
  float previousGap = g.rival - g.s;
  if (match.heat) {
    if (stepHeat(stick, keys))
      return;
  } else if (practice.lesson) {
    if (!practiceStep(&practice, &g, stick, tuck, slide))
      return;
  } else if (g.mode == SLALOM) {
    Race before = g;
    recordRide(&recording, &g, stick, keys);
    recordLine(&attempt, &before, &g);
    recordPosture(&attemptPosture, &attempt, &before, &g);
    paceGhost();
  } else
    recordRide(&recording, &g, stick, keys);
  if (cup.state == CUP_RIDE && g.phase != RIDING && judgeStage(&cup, &book->cup, &g, &match) && cup.champion)
    cw_shell_save_commit();
  skateTrace(&g);
  if (g.mode != PACK && (g.ticks == 13 || g.ticks == 29))
    impact(KICK, .42f, g.ticks == 13 ? 1.03f : .88f);
  if (!practice.lesson && g.notice == 75 && g.event == EXIT)
    impact(SNAP, .329f, 1.07f);
  if (g.phase == SHOULDER || g.phase == TRAFFIC)
    impact(HIT, .581f, .94f);
  if (practice.lesson) {
    if (practice.state == PASSED) {
      impact(SNAP, .328f, 1.08f);
      cw_input_rumble(0, .153f, .373f, 106);
    } else if (practice.state == RESETTING)
      cw_input_rumble(0, .412f, .21f, 144);
    else if (g.drift == 12)
      cw_input_rumble(0, .154f, .284f, 71);
    return;
  }
  // A centre stud or loose gravel cannot cancel a timing cue.
  bool timingPulse = g.mode == SLALOM && g.event >= THROUGH && (75 - g.notice < (g.event == WIDE ? 9 : 5));
  int station = (int)floorf(g.s);
  bool joint = g.mode == HIGH_PASS && previousStation < station && (station == UPHILL || station == DOWNHILL);
  if (joint)
    impact(JOINT, .411f, fmaxf(.53f, g.speed / 27));
  bool tapped = !timingPulse && previousStation < station && fabsf(g.x) < .191f && hasStud(station);
  if (tapped)
    impact(SNAP, .167f, .754f);
  if (timingPulse && g.notice == 75) {
    int last = g.trial.gate - 1;
    delta = book->time ? g.trial.split[last] - book->split[last] : 0;
    if (g.event == WIDE) {
      impact(KICK, .373f, .614f);
      cw_input_rumble(0, .484f, .16f, 141);
    } else {
      impact(TIMER, .29f, g.event == CENTRE ? 1.18f : .881f);
      cw_input_rumble(0, .049f, g.event == CENTRE ? .51f : .241f, 69);
    }
    return;
  }
  if (g.phase == WON) {
    if (!match.heat && !cup.state)
      saveResult();
    cw_input_rumble(0, .31f, .48f, 191);
  } else if ((match.heat || g.mode == PACK || g.mode == HIGH_PASS) && g.phase == BEATEN) {
    cw_input_rumble(0, .28f, .185f, 143);
  } else if (g.phase == TRAFFIC || g.phase == SHOULDER)
    cw_input_rumble(0, .71f, .4f, 260);
  else if (g.notice == 75)
    cw_input_rumble(0, .25f, .48f, 93);
  else if (g.drift == 12)
    cw_input_rumble(0, .154f, .284f, 71);
  else if (timingPulse)
    return;
  else if (joint)
    cw_input_rumble(0, .182f, .35f, 67);
  else if (g.penalty > .34f && g.ticks % 9 == 0)
    cw_input_rumble(0, .396f, .11f, 92);
  else if (tapped)
    cw_input_rumble(0, .112f, .18f, 38);
  else if (g.airBrake > .18f && (keys & AIR_BRAKE) && g.ticks % 8 == 0)
    cw_input_rumble(0, .205f * g.airBrake * g.speed / 34, .071f * g.airBrake, 65);
  else if (g.mode != PACK && (g.ticks == 13 || g.ticks == 29))
    cw_input_rumble(0, .134f, .081f, 52);
  else if (g.slide > .71f && g.ticks % 9 == 0 && (g.drift < 8 || g.drift > 19))
    cw_input_rumble(0, .055f, .14f, 43);
  else if (g.mode == HIGH_PASS && g.ticks % 7 == 0 && g.scrub > .163f)
    cw_input_rumble(0, .082f * g.scrub, .256f * g.scrub, 86);
  else if (g.mode == PACK && g.ticks % 7 == 0 && g.pack.pressure > .16f)
    cw_input_rumble(0, .23f * g.pack.pressure, .39f * g.pack.pressure, 69);
  else if (g.mode == SQUALL && g.ticks % 8 == 0 && runoff(g.s, g.x) > .57f)
    cw_input_rumble(0, .129f * runoff(g.s, g.x), .229f * runoff(g.s, g.x), 61);
  else if (!solo(&g) && (g.rival < g.s) != (previousGap < 0) && fabsf(g.rivalX - g.x) < 1.44f)
    cw_input_rumble(0, .074f, .16f, 46);
}
static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  bool active = cw_shell_update();
  if (active)
    readControls();
  // Spatial audio follows this frame's board positions, including a
  // stepped or paused replay and the instant the rider crosses the line.
  foley(active && !cup.leaving && (!practice.lesson || practice.state == TRYING));
}
static void init(void *u) {
  (void)u;
  cw_project_load_input();
  cw_quality_full_resolution(true);
  const char *actions[] = {"left",   "right", "tuck",  "slide",     "back",
                           "camera", "ghost", "drill", "air_brake", "look_back"};
  for (int i = 0; i < 10; i++)
    buttons[i] = cw_action_find(actions[i]);
  heavy = cw_font_load("fonts/Lato-BlackItalic.ttf", &(cw_font_desc){.sdf_padding = 8});
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){.title = "Foreshore",
                                 .max_players = 1,
                                 .shared_screen = true,
                                 .prompts_setting = true,
                                 .game_save_size = sizeof(Records),
                                 .game_save_version = 1,
                                 .start = begin,
                                 .menu_update = menu,
                                 .font = heavy,
                                 .accent = ORANGE});
  book = cw_shell_game_save();
  setupAudio();
  cw_debug_i32("game.phase", &g.phase);
  cw_debug_i32("game.cup", &cup.state);
  cw_debug_i32("game.clockFace", &meet.readout);
  cw_debug_i32("game.cupExit", &cup.leaving);
  cw_debug_i32("game.earned", &cup.earned);
  cw_debug_i32("game.champion", &cup.champion);
  cw_debug_i32("game.cupBest", &cup.newBest);
  cw_debug_field("game.round", &cup.entry.round, CW_DBG_U8, 1);
  cw_debug_field("game.route", &cup.entry.route, CW_DBG_U8, 1);
  cw_debug_field("game.retryUsed", &cup.entry.retryUsed, CW_DBG_U8, 1);
  cw_debug_field("game.firstCredit", cup.entry.credit, CW_DBG_U8, 1);
  cw_debug_field("game.secondCredit", cup.entry.credit + 1, CW_DBG_U8, 1);
  cw_debug_field("game.savedRound", &book->cup.saved.round, CW_DBG_U8, 1);
  cw_debug_field("game.cupPackOpen", &book->cup.titles[0], CW_DBG_U16, 1);
  cw_debug_field("game.cupSlalomOpen", &book->cup.titles[1], CW_DBG_U16, 1);
  cw_debug_field("game.cupPackSquall", &book->cup.titles[2], CW_DBG_U16, 1);
  cw_debug_field("game.cupSlalomSquall", &book->cup.titles[3], CW_DBG_U16, 1);
  cw_debug_i32("game.card", &match.card);
  cw_debug_i32("game.heat", &match.heat);
  cw_debug_i32("game.sector", &match.sector);
  cw_debug_i32("game.redWins", &match.wins);
  cw_debug_i32("game.blueWins", &match.losses);
  cw_debug_i32("game.roll", &match.roll);
  cw_debug_i32("game.launch", &match.launch);
  cw_debug_f32("game.margin", &match.margin);
  cw_debug_i32("game.finishCam", &finishCam.active);
  cw_debug_i32("game.finishFrame", &finishCam.frame);
  cw_debug_i32("game.finishTotal", &finishCam.count);
  cw_debug_i32("game.finishPaused", &finishCam.paused);
  cw_debug_i32("game.finishCamera", &finishCam.camera);
  cw_debug_i32("game.finishTick", &finishCam.run.ticks);
  cw_debug_i32("game.review", &replay.active);
  cw_debug_i32("game.guide", &replay.guide);
  cw_debug_i32("game.guideStart", &replay.first);
  cw_debug_i32("game.reviewLength", &recording.length);
  cw_debug_i32("game.drill", &drill.state);
  cw_debug_i32("game.drillMark", &drill.mark);
  cw_debug_i32("game.drillCountdown", &drill.countdown);
  cw_debug_i32("game.practiceFinish", &practiceFinish);
  cw_debug_i32("game.drillTries", &drill.tries);
  cw_debug_i32("game.drillTicks", &drill.run.ticks);
  cw_debug_i32("game.drillPhase", &drill.run.phase);
  cw_debug_i32("game.drillPoints", &drill.run.points);
  cw_debug_i32("game.drillMissed", &drill.run.trial.missed);
  cw_debug_f32("game.drillDistance", &drill.run.s);
  cw_debug_f32("game.drillX", &drill.run.x);
  cw_debug_i32("game.reviewPaused", &replay.paused);
  cw_debug_i32("game.reviewTicks", &replay.run.ticks);
  cw_debug_i32("game.reviewRate", &replay.rate);
  cw_debug_i32("game.reviewCamera", &replay.camera);
  cw_debug_i32("game.reviewHidden", &replay.hidden);
  cw_debug_i32("game.reviewPhase", &replay.run.phase);
  cw_debug_i32("game.reviewPoints", &replay.run.points);
  cw_debug_f32("game.reviewX", &replay.run.x);
  cw_debug_f32("game.reviewDistance", &replay.run.s);
  cw_debug_f32("game.reviewRivalX", &replay.run.rivalX);
  cw_debug_f32("game.reviewRivalSlide", &replay.run.blue.slide);
  cw_debug_f32("game.reviewRivalRolling", &replay.run.blue.rolling);
  cw_debug_i32("game.finishTicks", &finishTicks);
  cw_debug_f32("game.wheelGap", &maxWheelGap);
  cw_debug_f32("game.handGap", &maxHandGap);
  cw_debug_f32("game.handAdjust", &maxReach);
  cw_debug_f32("game.soleGap", &soleGap);
  cw_debug_f32("game.soleShift", &soleShift);
  cw_debug_f32("game.rimGap", &maxRimGap);
  cw_debug_f32("game.deckRoll", &maxRoll);
  cw_debug_i32("game.hasGhost", &ghost.ready);
  cw_debug_i32("game.ghostOn", &ghost.enabled);
  cw_debug_i32("game.ghostShown", &ghost.shown);
  cw_debug_i32("game.ghostDelta", &ghost.delta);
  cw_debug_f32("game.ghostDistance", &ghost.rider.s);
  cw_debug_f32("game.ghostX", &ghost.rider.x);
  cw_debug_f32("game.ghostSlide", &ghost.rider.slide);
  cw_debug_i32("game.gates", &g.trial.gate);
  cw_debug_i32("game.clock", &g.trial.clock);
  cw_debug_i32("game.missed", &g.trial.missed);
  cw_debug_i32("game.centres", &g.trial.centres);
  cw_debug_i32("game.split", &delta);
  cw_debug_i32("game.medal", &award);
  cw_debug_i32("game.trialBest", &book->time);
  cw_debug_i32("game.trialCount", &book->runs);
  cw_debug_i32("game.grit", &grit.count);
  cw_debug_i32("game.marks", &trace.line[0].marked);
  cw_debug_i32("game.rivalMarks", &trace.line[1].marked);
  cw_debug_i32("game.lesson", &practice.lesson);
  cw_debug_i32("game.instruction", &practice.state);
  cw_debug_i32("game.retry", &practice.retries);
  cw_debug_i32("game.reason", &practice.fault);
  cw_debug_i32("game.transition", &lensTicks);
  cw_debug_f32("game.stick", &stick);
  cw_debug_f32("game.airBrake", &g.airBrake);
  cw_debug_f32("game.glance", &g.glance);
  cw_debug_f32("game.drillBrake", &drill.run.airBrake);
  cw_debug_f32("game.reviewBrake", &replay.run.airBrake);
  cw_debug_f32("game.reviewGlance", &replay.run.glance);
  cw_debug_f32("game.ghostBrake", &ghost.rider.airBrake);
  cw_debug_f32("game.ghostGlance", &ghost.rider.glance);
  cw_debug_f32("game.lowView", &lensWeight[1]);
  cw_debug_f32("game.highView", &lensWeight[2]);
  cw_debug_i32("game.wins", &book->wins[0]);
  cw_debug_i32("game.rainBest", &book->rainBest);
  cw_debug_i32("game.packBest", &book->packBest);
  cw_debug_i32("game.passBest", &book->passBest);
  cw_debug_i32("game.passScore", &book->passScore);
  cw_debug_i32("game.passWins", &book->passWins);
  cw_debug_f32("game.scrub", &g.scrub);
  cw_debug_f32("game.passMargin", &g.passMargin);
  cw_debug_i32("game.packScore", &book->packScore);
  cw_debug_i32("game.packWins", &book->packWins);
  cw_debug_i32("game.packRank", &g.pack.rank);
  cw_debug_i32("game.packTaken", &g.pack.mask);
  cw_debug_i32("game.packLeader", &g.pack.lead);
  cw_debug_f32("game.packPressure", &g.pack.pressure);
  cw_debug_i32("game.reviewPackRank", &replay.run.pack.rank);
  cw_debug_i32("game.reviewPackTaken", &replay.run.pack.mask);
  cw_debug_i32("game.drillPackRank", &drill.run.pack.rank);
  cw_debug_i32("game.drillPackTaken", &drill.run.pack.mask);
  cw_debug_i32("game.rainScore", &book->rainScore);
  cw_debug_i32("game.rainWins", &book->rainWins);
  cw_debug_i32("game.droplets", &shower.count);
  cw_debug_i32("game.ticks", &g.ticks);
  cw_debug_i32("game.camera", &camera);
  cw_debug_i32("game.mode", &chosen);
  cw_debug_i32("game.notice", &g.notice);
  cw_debug_i32("game.event", &g.event);
  cw_debug_i32("game.exits", &g.exits);
  cw_debug_i32("game.close", &g.passes);
  cw_debug_i32("game.streak", &g.streak);
  cw_debug_i32("game.points", &g.points);
  cw_debug_i32("game.sliding", &g.drift);
  cw_debug_i32("game.best", &book->best[0]);
  cw_debug_f32("game.distance", &g.s);
  cw_debug_f32("game.speed", &g.speed);
  cw_debug_f32("game.x", &g.x);
  cw_debug_f32("game.rival", &g.rival);
  cw_debug_f32("game.rivalX", &g.rivalX);
  cw_debug_f32("game.rivalVx", &g.blue.vx);
  cw_debug_f32("game.rivalLean", &g.blue.lean);
  cw_debug_f32("game.rivalSlide", &g.blue.slide);
  cw_debug_f32("game.rivalRolling", &g.blue.rolling);
  cw_debug_f32("game.rivalYaw", &g.blue.yaw);
  cw_debug_f32("game.rivalTuck", &g.blue.tuck);
  cw_debug_f32("game.rivalPan", &riderPan);
  cw_debug_f32("game.rivalGain", &riderGain);
  cw_debug_f32("game.plant", &g.plant);
  cw_debug_f32("game.wake", &g.tow);
}
cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
  static cw_app_desc a = {.title = "Foreshore",
                          .width = 1920,
                          .height = 1080,
                          .debug = true,
                          .init = init,
                          .shutdown = shutdownGame,
                          .fixed_update = fixed,
                          .render = draw};
  cw_project_apply_app(&a);
  a.save = cw_shell_save_region();
  a.save_size = cw_shell_save_region_size();
  return cw_scene_app("scenes/main.cwscene", &a);
}
