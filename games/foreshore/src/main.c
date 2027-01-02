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
static int visorView;
static float headTurn, headDip, eyeHeight, helmetGap;
typedef struct {
  // A version 1 save already stores the Open record in the first int.
  // Keep the offsets used by the three existing classes. The shell
  // preserves this prefix and zeroes the extension on an old save.
  int best[3], score[3], wins[3];
  int time, high, runs;
  // A Slalom split, including all possible penalties, fits in 14
  // bits. Its high half was always zero on the existing carts. Keep
  // every split in its own word. Jam uses the first ten high halves
  // and Knockout uses the remaining six. Older carts wrote zeros.
  uint32_t split[GATES];
  RunLine line;
  int rainBest, rainScore, rainWins;
  int packBest, packScore, packWins;
  Posture posture;
  CupBook cup;
  int passBest, passScore, passWins;
  uint16_t jamHigh, jamChain;
} Records;
_Static_assert(offsetof(Records, rainBest) == 5728, "Keep the pre-Squall save layout intact");
_Static_assert(offsetof(Records, packBest) == 5740, "Keep Squall records in their original position");
_Static_assert(offsetof(Records, posture) == 5752, "Keep Pack records in their original position");
_Static_assert(offsetof(Records, cup) == 6104, "Keep Slalom posture in the original position");
_Static_assert(offsetof(Records, passBest) == 6128, "Keep the saved Cup checkpoint in its original position");
_Static_assert((int)CORNERS <= GATES && MISSED_TICKS * GATES + REPLAY_LIMIT < 16384 &&
                   CORNERS * 1000 <= UINT16_MAX,
               "Keep Jam scores separate from the Slalom clock");
_Static_assert(offsetof(Records, jamHigh) == 6140, "Keep the Kestrel records in their original position");
_Static_assert(sizeof(Records) <= CW_SHELL_GAME_SAVE_MAX, "Foreshore saved line exceeds the save slot");
static RunLine attempt;
static Posture attemptPosture;
static struct {
  Ghost rider;
  int ready, enabled, shown, delta, notice;
  float opacity, view;
} ghost = {.enabled = 1};
static Records *book;
static int oldBest, award, delta, focusCorner, focusCut;
enum { KO_CLOCK = CORNERS, KO_WINS = KO_CLOCK + CUTS, KO_PHOTOS = KO_WINS + 1 };
_Static_assert((int)KO_PHOTOS < GATES && REPLAY_LIMIT < UINT16_MAX, "Keep all records inside the save");
static int upperMark(int i) { return book->split[i] >> 16; }
static int bestSlide(int i) { return upperMark(i); }
static int bestSplit(int i) { return book->split[i] & UINT16_MAX; }
static void saveMark(int i, int ticks, int points) {
  book->split[i] = ((uint32_t)points << 16) | (uint16_t)ticks;
}
static void storeUpper(int i, int value) {
  saveMark(i, bestSplit(i), value > UINT16_MAX ? UINT16_MAX : value);
}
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
  if (mode == SLIDE_JAM)
    return 0;
  if (mode == HIGH_PASS)
    return book->passBest;
  if (mode == PACK)
    return book->packBest;
  if (mode == KNOCKOUT)
    return upperMark(KO_CLOCK + CUTS - 1);
  return mode == SLALOM ? book->time : mode == SQUALL ? book->rainBest : book->best[mode];
}
static void saveResult(void) {
  oldBest = bestTime(g.mode);
  if (g.mode == KNOCKOUT) {
    if (!cleanKnockout(&g))
      return;
    if (!oldBest || g.ticks < oldBest)
      for (int i = 0; i < CUTS; i++)
        storeUpper(KO_CLOCK + i, g.ko.split[i]);
    storeUpper(KO_WINS, upperMark(KO_WINS) + 1);
    if (g.ko.margin[CUTS - 1] < 1)
      storeUpper(KO_PHOTOS, upperMark(KO_PHOTOS) + 1);
  } else if (g.mode == SLIDE_JAM) {
    if (!jamValid(&g))
      return;
    oldBest = book->jamHigh;
    focusCorner = jamPractice(&g.jam);
    award = jamMedal(g.points);
    if (g.points > oldBest)
      book->jamHigh = g.points;
    if (g.jam.longest > book->jamChain)
      book->jamChain = g.jam.longest;
    for (int i = 0; i < CORNERS; i++)
      if (g.jam.split[i] > bestSlide(i))
        storeUpper(i, g.jam.split[i]);
  } else if (g.mode == SLALOM) {
    int time = g.trial.clock;
    if (g.trial.gate != GATES || time > REPLAY_LIMIT + GATES * MISSED_TICKS || !validLine(&attempt, time))
      return;
    for (int i = 0; i < GATES; i++)
      if (g.trial.split[i] <= (i ? g.trial.split[i - 1] : 0) || g.trial.split[i] >= time)
        return;
    award = medal(time);
    if (!oldBest || time < oldBest || (time == oldBest && !ghost.ready)) {
      book->time = time;
      book->line = attempt;
      book->posture = attemptPosture;
      ghost.ready = 1;
      for (int i = 0; i < GATES; i++)
        saveMark(i, g.trial.split[i], upperMark(i));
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
static cw_action buttons[12];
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
                : chosen == SLIDE_JAM                                   ? 927
                : chosen == HIGH_PASS                                   ? 693
                : chosen == SLALOM                                      ? 1015
                : chosen == PACK                                        ? 45
                : chosen == KNOCKOUT                                    ? 493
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
  kneeError = elbowError = maxPushGap = 0;
  oldBest = award = delta = 0;
  menuAxis = 0;
  lensTicks = 0;
  visorView = 0;
  headTurn = headDip = 0;
  for (int i = 0; i < 3; i++)
    lensWeight[i] = i == camera;
  freshGlass();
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
  // Down is available during a run. Practice and replay keep their
  // drill commands. Step into the visor in one cut to avoid moving
  // the lens through the helmet. Keep the last outside view.
  bool cameraKey = cw_action_just_pressed(0, buttons[5]);
  bool down = !drill.state && !practice.lesson && cw_action_just_pressed(0, buttons[7]);
  if (down || (visorView && cameraKey)) {
    visorView = !visorView;
    lensNotice = 90;
    lensTicks = 0;
    for (int i = 0; i < 3; ++i)
      lensWeight[i] = i == camera;
    cw_input_rumble(0, .049f, .122f, 39);
  } else if (cameraKey) {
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
  if (visorView) {
    cw_vec2 look = cw_input_vector_named(0, "look_left", "look_right", "look_up", "look_down",
                                          CW_DEADZONE_RADIAL, .18f);
    headTurn += (look.x - headTurn) * .158f;
    headDip += (look.y - headDip) * .158f;
  } else
    headTurn = headDip = 0;
}
static void startRun(void) {
  practice = (Practice){0};
  drill = (Drill){0};
  match = (Match){0};
  finishCam.active = 0;
  replay.active = replay.guide = replay.first = recording.length = finishTicks = practiceFinish = 0;
  soleGap = soleShift = maxHandGap = maxReach = maxWheelGap = maxRimGap = maxRoll = 0;
  kneeError = elbowError = maxPushGap = 0;
  oldBest = award = delta = 0;
  lensNotice = 0;
  freshGlass();
  raceClass(&g, chosen);
  resetGhost();
  if (chosen == SLALOM) {
    attemptPosture = (Posture){0};
    startLine(&attempt, &g);
  }
}
static uint8_t ridingButtons(void) {
  uint8_t keys = riderKeys(cw_action_pressed(0, buttons[2]), cw_action_pressed(0, buttons[3])) |
                 (cw_action_pressed(0, buttons[8]) ? AIR_BRAKE : 0) |
                 (cw_action_pressed(0, buttons[9]) ? LOOK_BACK : 0);
  const Race *r = drill.state ? &drill.run : &g;
  if (r->mode == SLIDE_JAM || r->mode == KNOCKOUT)
    keys = jamKeys(keys, cw_action_strength(0, buttons[10]));
  if (!(keys & HAND_SLIDE) && !solo(r) && !practice.lesson && cw_action_pressed(0, buttons[11]))
    keys |= PULL_IN;
  return keys;
}
static float steering(void) {
  // Give analogue steering more travel near centre. Digital directions
  // retain their full throw, including while rehearsing a saved line.
  float raw = cw_input_axis(0, buttons[0], buttons[1]);
  return raw * (.75f + .25f * fabsf(raw));
}
// Preview the wheel breakaway and release in different hands of
// the pad. Do not replay a haptic cue when seeking a recorded tick.
static bool jamCue(const Race *r, float from) {
  if (r->mode != SLIDE_JAM || r->phase != RIDING)
    return false;
  const Jam *j = &r->jam;
  if (r->notice == 75 && (r->event == SLIDE_BANKED || r->event == SLIDE_MISSED)) {
    bool sweet = j->result[j->completed - 1] == PERFECT;
    impact(j->last ? SNAP : KICK, .386f, sweet ? 1.29f : j->last ? 1.06f : .65f);
    cw_input_rumble(0, j->last ? .176f : .42f, sweet ? .596f : j->last ? .266f : .13f, j->last ? 96 : 141);
    return true;
  }
  if (j->completed == CORNERS || (drill.corner && j->completed + 1 != drill.corner))
    return false;
  const Corner *z = &corners[j->completed];
  if (from < z->start && r->s >= z->start) {
    impact(TIMER, .237f, .818f);
    cw_input_rumble(0, .224f, .078f, 65);
    return true;
  }
  if (from < z->blue && r->s >= z->blue) {
    impact(TIMER, .292f, 1.294f);
    cw_input_rumble(0, .041f, .455f, 88);
    return true;
  }
  return false;
}
static bool slingCue(const Race *r) {
  const Sling *p = &r->sling;
  if (p->ticks || r->phase != RIDING || p->phase == FREE_AIR)
    return false;
  if (p->phase == IN_RANGE) {
    impact(TIMER, .167f, .964f);
    cw_input_rumble(0, .327f, .133f, 116);
  } else if (p->phase == ALONGSIDE) {
    cw_input_rumble(0, p->side < 0 ? .36f : .091f, p->side < 0 ? .13f : .441f, 74);
  } else if (p->phase == CLEAR_PASS) {
    impact(TIMER, .26f, 1.3f);
    cw_input_rumble(0, .169f, .48f, 123);
  } else
    return false;
  return true;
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
  if (g.phase == TITLE && !practice.lesson &&
      (cw_action_just_pressed(0, buttons[10]) ||
       ((chosen == CRUISE || chosen == SLIDE_JAM) && cw_action_just_pressed(0, buttons[6])))) {
    chosen = chosen == SLIDE_JAM ? OPEN : SLIDE_JAM;
    begin(1, NULL);
    cw_input_rumble(0, .106f, .142f, 48);
    return;
  }
  if (g.phase == TITLE && !practice.lesson && (chosen == PACK || chosen == KNOCKOUT) &&
      cw_action_just_pressed(0, buttons[6])) {
    chosen = chosen == PACK ? KNOCKOUT : PACK;
    begin(1, NULL);
    cw_input_rumble(0, .097f, .174f, 48);
    return;
  }
  if (g.phase == TITLE && !practice.lesson && cw_action_just_pressed(0, buttons[8])) {
    chosen = chosen == HIGH_PASS ? OPEN : HIGH_PASS;
    begin(1, NULL);
    cw_input_rumble(0, .054f, .131f, 42);
    return;
  }
  if (cw_action_just_pressed(0, buttons[4])) {
    cw_input_rumble_stop(0);
    if (g.phase == TITLE && !practice.lesson && (chosen == OPEN || chosen == PACK || chosen == KNOCKOUT))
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
    if (chosen == PACK && cw_action_just_pressed(0, buttons[5])) {
      beginReview(SLING_PASS);
      return;
    }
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
      beginReview(chosen == SLIDE_JAM ? GLOVE_TURN : LEFT_PASS);
      return;
    }
    int dir = (raw > .564f) - (raw < -.564f);
    if (!menuAxis && dir) {
      // Leave the shortcuts to Pro (right) and Cruise (left) intact.
      static const int turn[2][CLASSES] = {
          {CRUISE, OPEN, SLALOM, PRO, CRUISE, CRUISE, CRUISE, CRUISE, CRUISE},
          {PRO, SLALOM, OPEN, CRUISE, PRO, PRO, OPEN, OPEN, PRO}};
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
    if (g.mode == KNOCKOUT && (g.phase == WON || g.phase == BEATEN) && g.ko.cut) {
      int dir = cw_action_just_pressed(0, buttons[1]) - cw_action_just_pressed(0, buttons[0]);
      if (dir) {
        focusCut = (focusCut + g.ko.cut + dir) % g.ko.cut;
        cw_input_rumble(0, .043f, .098f, 25);
      }
      if (drillPressed) {
        beginReview(OWN_RUN);
        drill.cut = focusCut + 1;
        int crossing = g.ko.split[focusCut];
        takeOver((crossing ? crossing : g.ko.decision[focusCut]) - 4 * 60);
        return;
      }
    }
    if (g.mode == SLIDE_JAM && (g.phase == WON || g.phase == BEATEN)) {
      int dir = cw_action_just_pressed(0, buttons[1]) - cw_action_just_pressed(0, buttons[0]);
      if (dir) {
        focusCorner = (focusCorner + CORNERS + dir) % CORNERS;
        cw_input_rumble(0, .052f, .101f, 28);
      }
      if (drillPressed) {
        beginReview(OWN_RUN);
        drill.corner = focusCorner + 1;
        takeOver(g.jam.approach[focusCorner]);
        return;
      }
    }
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
  wetGlass(&g, headTurn, headDip);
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
  catchSpray(&g, previousStation, headTurn);
  if (cup.state == CUP_RIDE && g.phase != RIDING && judgeStage(&cup, &book->cup, &g, &match) && cup.champion)
    cw_shell_save_commit();
  skateTrace(&g);
  if (!inPack(&g) && (g.ticks == 13 || g.ticks == 29))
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
  if (jamCue(&g, previousStation))
    return;
  if (g.mode == KNOCKOUT) {
    if (g.phase != RIDING)
      focusCut = g.ko.cut ? g.ko.cut - 1 : 0;
    if (g.phase == BEATEN)
      impact(KICK, .54f, .71f);
    else if (g.ko.safe && g.ko.split[g.ko.safe - 1] == g.ticks) {
      impact(TIMER, .344f, 1.06f + .078f * g.ko.safe);
      if (g.phase == RIDING) {
        cw_input_rumble(0, .09f, .54f, 83);
        return;
      }
    }
  }
  if (slingCue(&g))
    return;
  // A centre stud or loose gravel cannot cancel a timing cue.
  bool timingPulse = g.mode == SLALOM && g.event >= THROUGH && (75 - g.notice < (g.event == WIDE ? 9 : 5));
  int station = (int)floorf(g.s);
  bool joint = g.mode == HIGH_PASS && previousStation < station && (station == UPHILL || station == DOWNHILL);
  if (joint)
    impact(JOINT, .411f, fmaxf(.53f, g.speed / 27));
  float tap = !timingPulse && g.phase == RIDING ? g.carve.tap : 0;
  if (tap > .12f)
    impact(JOINT, .256f * tap, fmaxf(.59f, g.speed / 25));
  bool tapped = !timingPulse && previousStation < station && fabsf(g.x) < .191f && hasStud(station);
  if (tapped)
    impact(SNAP, .167f, .754f);
  if (timingPulse && g.notice == 75) {
    int last = g.trial.gate - 1;
    delta = book->time ? g.trial.split[last] - bestSplit(last) : 0;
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
  } else if (g.mode == SLIDE_JAM && g.phase == BEATEN) {
    award = NO_MEDAL;
    oldBest = book->jamHigh;
    focusCorner = jamPractice(&g.jam);
    cw_input_rumble(0, .331f, .123f, 121);
  } else if ((match.heat || inPack(&g) || g.mode == HIGH_PASS) && g.phase == BEATEN) {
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
  else if (tap > .12f)
    cw_input_rumble(0, .112f * tap, .382f * tap, 45);
  else if (g.penalty > .34f && g.ticks % 9 == 0)
    cw_input_rumble(0, .396f, .11f, 92);
  else if (tapped)
    cw_input_rumble(0, .112f, .18f, 38);
  else if (g.airBrake > .18f && (keys & AIR_BRAKE) && g.ticks % 8 == 0)
    cw_input_rumble(0, .205f * g.airBrake * g.speed / 34, .071f * g.airBrake, 65);
  else if (!inPack(&g) && (g.ticks == 13 || g.ticks == 29))
    cw_input_rumble(0, .134f, .081f, 52);
  else if (g.slide > .71f && g.ticks % 9 == 0 && (g.drift < 8 || g.drift > 19))
    cw_input_rumble(0, .055f, .14f, 43);
  else if (g.mode == HIGH_PASS && g.ticks % 7 == 0 && g.scrub > .163f)
    cw_input_rumble(0, .082f * g.scrub, .256f * g.scrub, 86);
  else if (inPack(&g) && g.ticks % 7 == 0 && g.pack.pressure > .16f)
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
  const char *actions[] = {"left",  "right", "tuck",      "slide",     "back",    "camera",
                           "ghost", "drill", "air_brake", "look_back", "feather", "sling"};
  for (int i = 0; i < 12; i++)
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
  cw_debug_f32("game.loaded", &g.carve.rail);
  cw_debug_f32("game.pitchLoad", &g.carve.pitch);
  cw_debug_f32("game.boardYaw", &g.carve.yaw);
  cw_debug_f32("game.torso", &g.carve.torso);
  cw_debug_f32("game.standSlide", &g.carve.stand);
  cw_debug_f32("game.wrist", &g.carve.wrist);
  cw_debug_i32("game.puckDown", &rigs[1].puckDown);
  cw_debug_f32("game.pushGap", &maxPushGap);
  cw_debug_f32("game.floorPush", &rigs[1].push);
  cw_debug_f32("game.deckFlex", &rigs[1].flex);
  cw_debug_f32("game.kneeError", &kneeError);
  cw_debug_f32("game.elbowError", &elbowError);
  cw_debug_i32("game.hasGhost", &ghost.ready);
  cw_debug_i32("game.ghostOn", &ghost.enabled);
  cw_debug_i32("game.ghostShown", &ghost.shown);
  cw_debug_i32("game.ghostDelta", &ghost.delta);
  cw_debug_f32("game.ghostDistance", &ghost.rider.s);
  cw_debug_f32("game.ghostX", &ghost.rider.x);
  cw_debug_f32("game.ghostSlide", &ghost.rider.slide);
  cw_debug_i32("game.jamZones", &g.jam.completed);
  cw_debug_i32("game.jamLanded", &g.jam.landed);
  cw_debug_i32("game.jamPerfect", &g.jam.perfect);
  cw_debug_i32("game.jamChain", &g.jam.longest);
  cw_debug_i32("game.jamLast", &g.jam.last);
  cw_debug_field("game.jamHigh", &book->jamHigh, CW_DBG_U16, 1);
  cw_debug_field("game.jamRecord", &book->jamChain, CW_DBG_U16, 1);
  cw_debug_field("game.courseMarks", book->split, CW_DBG_U32, GATES);
  cw_debug_i32("game.jamChoice", &focusCorner);
  cw_debug_i32("game.drillCorner", &drill.corner);
  cw_debug_i32("game.drillScore", &drill.run.jam.last);
  cw_debug_f32("game.jamPressure", &g.jam.pressure);
  cw_debug_f32("game.jamCharge", &g.jam.charge);
  cw_debug_f32("game.slideDistance", &g.jam.banked);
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
  cw_debug_i32("game.slingState", &g.sling.phase);
  cw_debug_i32("game.slingTarget", &g.sling.rider);
  cw_debug_i32("game.slingLoad", &g.sling.load);
  cw_debug_i32("game.slingTick", &g.sling.ticks);
  cw_debug_i32("game.slingFault", &g.sling.fault);
  cw_debug_i32("game.slingWon", &g.sling.won);
  cw_debug_i32("game.slingSpent", &g.sling.swept);
  cw_debug_i32("game.slingBonus", &g.sling.bonus);
  cw_debug_i32("game.replaySling", &replay.run.sling.phase);
  cw_debug_i32("game.replaySlingWon", &replay.run.sling.won);
  cw_debug_i32("game.drillSling", &drill.run.sling.phase);
  cw_debug_i32("game.drillSlingWon", &drill.run.sling.won);
  cw_debug_f32("game.slingGap", &g.sling.gap);
  cw_debug_f32("game.slingFold", &g.sling.fold);
  cw_debug_f32("game.slingRush", &g.sling.rush);
  cw_debug_f32("game.slingLaunch", &g.sling.launch);
  cw_debug_i32("game.cuts", &g.ko.cut);
  cw_debug_i32("game.safe", &g.ko.safe);
  cw_debug_i32("game.outMask", &g.ko.retired);
  cw_debug_field("game.cutPlace", g.ko.place, CW_DBG_I32, CUTS);
  cw_debug_field("game.cutTime", g.ko.split, CW_DBG_I32, CUTS);
  cw_debug_field("game.cutOut", g.ko.out, CW_DBG_I32, CUTS);
  cw_debug_field("game.cutAt", g.ko.decision, CW_DBG_I32, CUTS);
  cw_debug_field("game.cutMargin", g.ko.margin, CW_DBG_F32, CUTS);
  cw_debug_i32("game.reviewCuts", &replay.run.ko.cut);
  cw_debug_i32("game.drillCuts", &drill.run.ko.cut);
  cw_debug_i32("game.cutChoice", &focusCut);
  cw_debug_i32("game.drillBeam", &drill.cut);
  cw_debug_i32("game.packLeader", &g.pack.lead);
  cw_debug_f32("game.packPressure", &g.pack.pressure);
  cw_debug_i32("game.reviewPackRank", &replay.run.pack.rank);
  cw_debug_i32("game.reviewPackTaken", &replay.run.pack.mask);
  cw_debug_i32("game.drillPackRank", &drill.run.pack.rank);
  cw_debug_i32("game.drillPackTaken", &drill.run.pack.mask);
  cw_debug_i32("game.rainScore", &book->rainScore);
  cw_debug_i32("game.rainWins", &book->rainWins);
  cw_debug_i32("game.droplets", &shower.droplets);
  cw_debug_i32("game.dust", &dust.count);
  cw_debug_f32("game.launchEast", &launchEast);
  cw_debug_i32("game.ticks", &g.ticks);
  cw_debug_i32("game.camera", &camera);
  cw_debug_i32("game.visor", &visorView);
  cw_debug_i32("game.beads", &shield.count);
  cw_debug_i32("game.merged", &shield.joins);
  cw_debug_i32("game.splashes", &shield.splashes);
  cw_debug_f32("game.sprayHit", &shield.hit);
  cw_debug_f32("game.headTurn", &headTurn);
  cw_debug_f32("game.headDip", &headDip);
  cw_debug_f32("game.eyeHeight", &eyeHeight);
  cw_debug_f32("game.helmetGap", &helmetGap);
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
