// A private practice ride can end differently from the original line.
// Keep the outcome on screen until the next deliberate controller tap.
static void drillReport(void) {
  if (drill.corner) {
    jamDrillReport();
    return;
  }
  const Race *r = &drill.run;
  bool ok = drill.state == COMPLETED;
  const char *title = !ok                                                     ? "TRY AGAIN"
                      : drill.cut && drill.cut < CUTS                         ? "THROUGH"
                      : drill.guide == LEFT_PASS || drill.guide == SLING_PASS ? "PASS CLEAR"
                      : solo(r)                                               ? "FINISHED"
                                                                              : "FIRST HOME";
  const char *tip = r->phase == SHOULDER  ? "Ease off the turn before you reach the verge."
                    : r->phase == TRAFFIC ? "Cross the centre line before the headlights reach you."
                    : r->phase == BEATEN && inPack(r) ? "Draft behind a board and slip out before it brakes."
                    : r->phase == BEATEN              ? "Tuck in behind the blue board to build speed."
                    : drill.guide == LEFT_PASS && !ok ? "Stay left of the oncoming car."
                    : drill.guide == LEFT_PASS        ? "You held the inside line past the car."
                    : drill.guide                     ? "You beat the blue rider to the harbour."
                                                      : "Your original result and records are unchanged.";
  if (drill.guide == SLING_PASS) {
    tip = ok                                  ? "Clean pass on Mint. Try the same line at race speed."
          : r->sling.fault == SLING_TOO_SOON  ? "Hold until the bar turns cyan."
          : r->sling.fault == SLING_TOO_CLOSE ? "Release sooner. Give your board room to turn."
          : r->sling.fault == SLING_STOPPED   ? "Wait until you move left of Mint before the slide."
          : r->sling.fault == SLING_SLOW_EXIT ? "Slide right as you reach Mint. Tuck to finish the pass."
          : r->sling.phase == FREE_AIR        ? "Hold the left trigger or Up behind Mint at the start."
                                              : "Tap left as you release, then slide into the right bend.";
  }
  char line[118];
  fade(0, 0, 1329, 1080, C(0x080c19fa), C(0x080c1900), false);
  ribbon(86, 136, 284);
  snprintf(line, sizeof line, "PRACTICE      /      TRY %d", drill.tries);
  textLeft(heavy, line, 90, 202, 31, 3, AQUA);
  textLeft(heavy, title, 78, 298, 103, -2, CW_WHITE);
  textLeft(sans, tip, 91, 414, 33, 0, CREAM);
  snprintf(line, sizeof line, "From %.2f s      /      %d m      /      %d km/h", drill.mark / 60.f,
           covered(r), (int)(r->speed * 3.6f + .5f));
  textLeft(heavy, line, 90, 517, 35, 0, CW_WHITE);
  if (drill.cut && ok) {
    int i = drill.cut - 1;
    snprintf(line, sizeof line, "%s      /      %s at %.2f s", cutName[i], placeName[r->ko.place[i]],
             r->ko.split[i] / 60.f);
    textLeft(sans, line, 90, 594, 31, 0, CREAM);
  }
  if (r->mode == SLALOM) {
    snprintf(line, sizeof line, "%.2f s      /      %d gates cleared      /      %d missed",
             r->trial.clock / 60.f, r->trial.gate - r->trial.missed, r->trial.missed);
    textLeft(sans, line, 90, 594, 31, 0, CREAM);
  }
  action(drill.guide == SLING_PASS && ok   ? "{tuck}   Race Pack"
         : drill.guide == LEFT_PASS && ok  ? "{tuck}   Next corner"
         : drill.guide == FINAL_BEND && ok ? "{tuck}   Race Open"
                                           : "{tuck}   Try again",
         91, 730, 36);
  if (drill.guide && ok)
    action("{drill}   Repeat", 448, 730, 36);
  else if (!drill.guide && drill.mark > 0)
    action("{left}   Start earlier", 413, 730, 36);
  action(drill.guide ? "{back}   Watch demo" : "{back}   Return to replay", 91, 814, 33);
}
static void drillOverlay(void) {
  if (drill.state == COMPLETED || drill.state == TRY_AGAIN) {
    drillReport();
    return;
  }
  const Race *r = &drill.run;
  char line[92];
  cornerShade(0, 671, 252);
  cornerShade(1920, -574, 235);
  slash(55, 40, 8, 85, ORANGE);
  snprintf(line, sizeof line, "PRACTICE    /    TRY %d", drill.tries);
  textLeft(heavy, line, 88, 61, 35, 2, CW_WHITE);
  if (drill.corner) {
    snprintf(line, sizeof line, "CORNER %02d   /   %s", drill.corner,
             corners[drill.corner - 1].side > 0 ? "RIGHT" : "LEFT");
    textLeft(heavy, line, 89, 111, 26, 2, AQUA);
  } else
    textLeft(heavy,
             drill.guide == SLING_PASS  ? "PASS MINT    /    HALF SPEED"
             : drill.guide == LEFT_PASS ? "1 / 2   PASS LEFT"
             : drill.guide              ? "2 / 2   FINAL BEND"
                                        : "UNRANKED",
             89, 111, 26, 2, AQUA);
  snprintf(line, sizeof line, "%3d km/h    /    %d m", (int)(r->speed * 3.6f + .5f), covered(r));
  textLeft(heavy, line, 1517, 65, 36, 0, CW_WHITE);
  snprintf(line, sizeof line, "From   %.2f s", drill.mark / 60.f);
  textLeft(heavy, line, 1641, 117, 28, 1, CREAM);
  fade(0, 894, 1920, 186, C(0x080c1900), C(0x080c19ed), true);
  action("{drill}   Repeat", 60, 990, 33);
  action(drill.guide ? "{back}   Demo" : "{back}   Replay", 1586, 990, 33);
  if (drill.countdown) {
    slash(827, 124, 262, 156, INK);
    snprintf(line, sizeof line, "%d", (drill.countdown + 29) / 30);
    label(heavy, line, 960, 197, 113, 0, CW_WHITE);
    pressure((COUNT_IN - drill.countdown) / (float)COUNT_IN, 827, 280, 261, ORANGE);
  } else if (r->ticks < drill.mark + 25) {
    slash(858, 108, 195, 81, INK);
    label(heavy, "GO", 961, 145, 57, 2, AQUA);
  } else if (!drill.guide || slideLesson(drill.guide)) {
    advisory(r);
  }
  if (drill.guide == SLING_PASS) {
    passLesson(r, 972);
    return;
  }
  const char *cue;
  if (drill.cut && drill.cut > r->ko.safe) {
    snprintf(line, sizeof line, "%s    /    %s    /    %d m", cutName[drill.cut - 1], placeName[r->pack.rank],
             (int)ceilf(beams[drill.cut - 1] - r->s));
    cue = line;
  } else if (slideLesson(drill.guide)) {
    cue = lessonSlideCue(r, drill.guide);
  } else if (drill.guide == LEFT_PASS) {
    if (drill.passedLeft)
      cue = "Clear. Straighten up and hold {tuck}";
    else if (r->x < -1.56f)
      cue = "Centre the stick and hold {tuck}";
    else
      cue = "Carve {left} and hold {tuck} to pass";
  } else if (drill.guide == FINAL_BEND) {
    if (traffic(6, r->ticks) < r->s)
      cue = "Hold {tuck} to the line";
    else if ((r->ticks < drill.mark + 68 && r->x < 1.56f) || r->x < .29f)
      cue = "Ease {right} and hold {tuck}";
    else
      cue = "Centre the stick and hold {tuck}";
  } else if (slingStrip(r)) {
    return;
  } else if (r->mode == SLIDE_JAM) {
    cue = "{slide}   Slide      {air_brake} + {slide}    Stand up";
  } else if (r->mode == SLALOM && r->notice && r->event >= THROUGH) {
    cue = r->event == WIDE ? "Missed gate" : r->event == CENTRE ? "Centre" : "Clear";
  } else {
    cue = "{tuck}   Tuck      {slide}   Slide      {camera}   Camera";
  }
  prompt(cue, 960, 990, 34);
}
