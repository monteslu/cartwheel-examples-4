// Keep the pass cue in the existing draft strip. Threats and turn
// advice remain visible above it. The gauge fills with the rider's
// compression, turns cyan at the release and drains on the way out.
static bool slingStrip(const Race *r) {
  const Sling *p = &r->sling;
  if (r->lookBack || solo(r) || practice.lesson)
    return false;
  if (!p->phase) {
    if (p->rider >= 0 && r->tow > .109f && !p->locked && r->penalty < .23f && r->slide < .26f) {
      slash(658, 925, 604, 85, INK);
      prompt("Slingshot    /    Hold {sling} or {ghost}", 960, 937, 32);
      pressure(r->tow, 706, 986, 508, AQUA);
      return true;
    }
    if (p->holding && p->holding < 105) {
      slash(716, 930, 488, 74, INK);
      label(heavy, "TUCK IN BEHIND", 960, 967, 32, 2, CREAM);
      return true;
    }
    return false;
  }
  if (p->phase == CLEAR_PASS) {
    char msg[64];
    snprintf(msg, sizeof msg, "PAST %s    +%d", racerName[p->rider], p->bonus);
    slash(707, 929, 506, 77, INK);
    slash(709, 929, 8, 77, C(silks[p->rider]));
    label(heavy, msg, 960, 967, 33, 2, AQUA);
    return true;
  }
  if (p->phase == WIDE_PASS) {
    const char *why = p->fault == SLING_TOO_CLOSE     ? "Release sooner"
                      : p->fault == SLING_TOO_SOON    ? "Wait for cyan"
                      : p->fault == SLING_OUT_OF_LINE ? "Missed the wake"
                      : p->fault == SLING_SLOW_EXIT   ? "Hold your tuck"
                                                      : "Lost the draft";
    slash(741, 929, 438, 73, INK);
    label(heavy, why, 960, 965, 30, 1, CREAM);
    return true;
  }
  bool up = cw_action_pressed(0, buttons[6]);
  float w = 534;
  cw_color silk = C(silks[p->rider]);
  slash(648, 890, 624, 138, INK);
  char target[66];
  snprintf(target, sizeof target, "%s      /      %.1f m", racerName[p->rider], fmaxf(0, p->gap));
  label(heavy, target, 960, 915, 24, 2, silk);
  float fraction = 0;
  cw_color fill = AQUA;
  if (p->phase == IN_WAKE) {
    fraction = p->load / (float)LOAD_TICKS;
    fill = ORANGE;
    const char *hold = up ? "Hold {ghost}    Stay in the draft" : "Hold {sling}    Stay in the draft";
    const char *close = up ? "Hold {ghost}    Close the gap" : "Hold {sling}    Close the gap";
    prompt(p->load == LOAD_TICKS ? close : hold, 960, 937, 33);
  } else if (p->phase == IN_RANGE) {
    fraction = (p->gap - 1.16f) / fmaxf(.13f, p->entry - 1.16f);
    prompt(up ? "Release {ghost}    Carve past" : "Release {sling}    Carve past", 960, 937, 35);
  } else if (p->phase == PULL_OUT) {
    fraction = 1 - p->ticks / (float)ESCAPE_TICKS;
    prompt("{left}   Carve clear   {right}", 960, 938, 34);
  } else {
    fraction = 1 - p->ticks / (float)CHASE_TICKS;
    prompt("Hold {tuck}   to pass", 960, 938, 35);
  }
  pressure(fraction, 960 - .5f * w, 999, w, fill);
  return true;
}

// Give each input a frame of reference on the real approach. The
// trigger release follows the player's actual charge in a retry.
static void passLesson(const Race *r, float y) {
  const Sling *p = &r->sling;
  bool up = drill.state && cw_action_pressed(0, buttons[6]);
  const char *cue = p->won ? "Past Mint     /     Pass clear"
                    : p->phase == IN_RANGE || p->phase == PULL_OUT
                        ? (up ? "Release {ghost}     Tap {left}" : "Release {sling}     Tap {left}")
                    : p->phase != ALONGSIDE ? (up ? "Hold {tuck} + {ghost}     Behind Mint"
                                                  : "Hold {tuck} + {sling}     Behind Mint")
                    : r->ticks < 66         ? "Centre the stick     Hold {tuck}"
                    : r->ticks < 99         ? "Turn {right}     Slide {slide}"
                                            : "Release {slide}     Keep {tuck} held";
  bool ready = p->phase >= IN_RANGE;
  float amount = ready ? 1 : p->load / (float)LOAD_TICKS;
  prompt(cue, 960, y, 35);
  pressure(amount, 733, y + 44, 454, ready ? AQUA : ORANGE);
}
