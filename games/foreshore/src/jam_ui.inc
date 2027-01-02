static const char *slideVerdict[] = {"",     "CLEAN", "PERFECT", "EARLY", "WRONG WAY",
                                     "WIDE", "LATE",  "MISSED",  "EARLY", "NO CARVE"};
static const char *slideHint[] = {"",
                                  "Aim for the middle of the blue zone.",
                                  "Hold your speed into the next turn.",
                                  "Stay sideways until the blue stripe.",
                                  "Turn toward the orange arrow.",
                                  "Start wider and stay off the gravel.",
                                  "Let go before the second blue stripe.",
                                  "Start your slide on orange.",
                                  "Wait for the orange stripe.",
                                  "Steer into the slide as you start."};
static void jamCallout(void) {
  slash(492, 66, 401, 88, C(0x130e20d6));
  slash(492, 66, 6, 88, ORANGE);
  // A tipped deck and two curved urethane trails.
  const cw_vec2 deck[] = {V(536, 97),  V(539, 90),  V(547, 88),  V(592, 109),
                          V(596, 116), V(591, 124), V(582, 124), V(540, 104)};
  cw_r2d_polygon(deck, 8, CREAM);
  for (int i = 0; i < 2; i++) {
    float u = 536 + i * 33, y = 102 + i * 16;
    const cw_vec2 trail[] = {V(u + 4, y),      V(u + 11, y + 1), V(u + 4, y + 10),
                             V(u + 3, y + 21), V(u, y + 22),     V(u - 1, y + 10)};
    cw_r2d_polygon(trail, 6, ORANGE);
  }
  action(chosen == SLIDE_JAM ? "{feather}   Open" : "{feather}   Slide Jam", 620, 88, 35);
}
static void jamTrack(float x, float y, float w) {
  for (int i = 0; i < CORNERS; i++) {
    const Corner *c = &corners[i];
    cw_color ink = i >= g.jam.completed ? C(0xfff3dfae) : g.jam.split[i] ? AQUA : C(0xe34826ff);
    slash(x + c->start * w / FINISH - 2, y - 4, (c->end - c->start) * w / FINISH + 3, 16, ink);
  }
}
static const char *lessonSlideCue(const Race *r, int guide) {
  bool hand = guide == GLOVE_TURN;
  const Corner *c = &corners[hand ? 0 : 1];
  if (r->s >= c->blue)
    return "Let go and hold {tuck} to tuck";
  if (r->s < c->start - 9)
    return hand ? "Hold {tuck} and line up for the left" : "Hold {tuck} and set up for the right";
  if (!r->wasSliding)
    return hand ? "Tap {left} and hold {slide}" : "Tap {right} and hold {air_brake} + {slide}";
  if (r->side != c->side)
    return hand ? "Release and slide left" : "Release and slide right";
  if (r->jam.style != hand)
    return hand ? "Full pressure to put a hand down" : "Ease off to half pressure";
  return "Centre the stick and keep sliding";
}
static void jamGuide(const Race *r) {
  char text[112];
  const Jam *j = &r->jam;
  int i = drill.corner ? drill.corner - 1 : j->completed;
  if (i == CORNERS)
    return;
  const Corner *c = &corners[i];
  float approach = c->start - r->s;
  if (approach > r->speed * 3.6f && approach > 48) {
    if (i == 0 && r->ticks < 125) {
      slash(584, 94, 739, 69, INK);
      prompt("Slide on orange    /    Release on blue", 960, 109, 33);
    }
    return;
  }
  float lead = fmaxf(9, r->speed * .761f);
  float t = (r->s - c->start + lead) / (c->end - c->start + lead);
  float a = lead / (c->end - c->start + lead);
  float b = (c->blue - c->start + lead) / (c->end - c->start + lead);
  bool exit = r->s >= c->blue;
  bool wrong = r->wasSliding && r->side != c->side;
  const char *direction = c->side > 0 ? "RIGHT" : "LEFT";
  slash(677, 90, 546, 86, C(0x110f21e8));
  if (wrong)
    label(heavy, "RESET THE BOARD", 960, 120, 30, 2, ORANGE);
  else if (exit && !r->wasSliding)
    label(heavy, "NEXT TURN", 960, 119, 30, 2, CREAM);
  else if (exit)
    prompt("Release     /    Hold {tuck}", 960, 101, 34);
  else if (r->wasSliding && approach < 7) {
    snprintf(text, sizeof text, "%s    /    %.1f m", j->style ? "HAND DOWN" : "STAND UP", j->metres);
    label(heavy, text, 960, 119, 31, 2, CREAM);
  } else if (approach < .317f * r->speed)
    prompt(c->side > 0 ? "{right}   {slide}   Slide right" : "{left}   {slide}   Slide left", 960, 101, 34);
  else {
    snprintf(text, sizeof text, "SLIDE %s     %d m", direction, (int)ceilf(approach));
    label(heavy, text, 960, 119, 31, 2, CREAM);
  }
  float x = 707, w = 500;
  slash(x, 154, w * a, 10, C(0xe8e0c959));
  slash(x + w * a, 154, w * (b - a), 10, ORANGE);
  slash(x + w * b, 154, w * (1 - b), 10, AQUA);
  slash(x + w * (b + (1 - b) * .5f) - 1, 151, 3, 16, C(0x063049ff));
  if (t >= 0)
    slash(x + w * t - 5, 145, 9, 28, CW_WHITE);
}
static void jamPoints(const Race *r) {
  char text[112];
  const Jam *j = &r->jam;
  fade(0, 808, 556, 272, C(0x080d1de5), C(0x080e1a00), false);
  if (j->chain > 1)
    snprintf(text, sizeof text, "%d pts     /    %d linked", r->points, j->chain);
  else
    snprintf(text, sizeof text, "%d pts", r->points);
  textLeft(heavy, text, 51, 970, 42, -1, CREAM);
  int badge = jamMedal(r->points);
  int goal[] = {JAM_BRONZE, JAM_SILVER, JAM_GOLD, book->jamHigh > JAM_GOLD ? book->jamHigh : JAM_GOLD};
  cw_color scoreColour = badge == GOLD ? C(0xffcf61ff) : AQUA;
  pressure((float)r->points / goal[badge], 54, 1011, 291, scoreColour);
  if (j->completed && r->notice) {
    int k = j->completed - 1;
    if (j->last) {
      snprintf(text, sizeof text, "%s  +%d", slideVerdict[j->result[k]], j->last);
      textLeft(heavy, text, 52, 912, 32, 1, AQUA);
      if (bestSlide(k)) {
        snprintf(text, sizeof text, "Corner %d    /    PB  %+d", k + 1, j->last - bestSlide(k));
        textLeft(sans, text, 51, 869, 26, 0, CREAM);
      }
    } else {
      textLeft(heavy, slideVerdict[j->result[k]], 52, 907, 32, 1, ORANGE);
      textLeft(sans, slideHint[j->result[k]], 52, 866, 26, 0, CREAM);
    }
  } else if (r->wasSliding) {
    textLeft(heavy, "SLIDE", 52, 916, 28, 2, CREAM);
    pressure(j->pressure, 170, 911, 175, j->pressure > .74f ? ORANGE : AQUA);
  } else {
    const char *next[] = {"Bronze", "Silver", "Gold", "Best"};
    if (badge == GOLD && r->points >= goal[badge])
      snprintf(text, sizeof text, "Gold    /    %d perfect", j->perfect);
    else
      snprintf(text, sizeof text, "%s     %d", next[badge], goal[badge]);
    textLeft(heavy, text, 52, 911, 28, 1, scoreColour);
  }
}
static void jamAdvice(const Jam *j, int k, int y) {
  if (!j->split[k]) {
    textLeft(sans, slideHint[j->result[k]], 90, y, 31, 0, CREAM);
    return;
  }
  const Release *hit = &j->exit[k];
  char cue[48], text[108];
  if (!hit->tucked)
    snprintf(cue, sizeof cue, "Tuck as you release");
  else if (fabsf(hit->offset) < .19f)
    snprintf(cue, sizeof cue, "Dead centre");
  else
    snprintf(cue, sizeof cue, "Release %.1f m %s", fabsf(hit->offset), hit->offset > 0 ? "earlier" : "later");
  snprintf(text, sizeof text, "%s   /   %d km/h in   /   %s", hit->handDown ? "Hand down" : "Stand up",
           hit->speed, cue);
  textLeft(sans, text, 90, y, 31, 0, CREAM);
}
static void jamResult(void) {
  const Jam *j = &g.jam;
  char text[105];
  const char *badge[] = {"NO MEDAL", "BRONZE", "SILVER", "GOLD"};
  const cw_color colours[] = {CREAM, C(0xff9560ff), C(0xb9e7f3ff), C(0xffcf61ff)};
  fade(0, 0, 1334, 1080, C(0x080c19fc), C(0x080c1900), false);
  ribbon(88, 99, 283);
  textLeft(heavy, "SLIDE JAM", 89, 157, 33, 4, AQUA);
  textLeft(heavy, badge[award], 79, 248, 101, -2, colours[award]);
  snprintf(text, sizeof text, "%d pts     /     %d of %d     /     %.1f m", g.points, j->landed, CORNERS,
           j->banked);
  textLeft(heavy, text, 88, 357, 43, 0, CW_WHITE);
  if (award == NO_MEDAL)
    snprintf(text, sizeof text, "Bronze at %d pts    /    Records unchanged", JAM_BRONZE);
  else
    snprintf(text, sizeof text, "%s   %d     /     %d perfect     /     %d linked",
             g.points > oldBest ? "New best" : "Best", book->jamHigh, j->perfect, j->longest);
  textLeft(sans, text, 90, 427, 32, 0, CREAM);
  for (int i = 0; i < CORNERS; i++) {
    float x = 90 + 67 * i;
    float height = 4 + 85 * (j->split[i] / 1000.f);
    cw_color tint = j->result[i] == PERFECT ? AQUA : j->split[i] ? CREAM : ORANGE;
    slash(x, 511, 52, 89, C(0xffedde28));
    slash(x, 600 - height, 52, height, tint);
    if (i == focusCorner)
      slash(x - 2, 608, 56, 7, ORANGE);
    snprintf(text, sizeof text, "%02d", i + 1);
    label(heavy, text, x + 23, 640, 25, 1, i == focusCorner ? CW_WHITE : CREAM);
  }
  int k = focusCorner;
  snprintf(text, sizeof text, "%s   /   %d pts   /   Best  %d", slideVerdict[j->result[k]], j->split[k],
           bestSlide(k));
  textLeft(heavy, text, 90, 710, 34, .2f, j->split[k] ? AQUA : ORANGE);
  jamAdvice(j, k, 761);
  action("{left} {right}    Pick corner", 90, 822, 33);
  snprintf(text, sizeof text, "{drill}   Practise %02d", k + 1);
  action(text, 478, 822, 33);
  action("{tuck}    Retry      {slide}    Replay      {back}    Title", 90, 907, 36);
}
static void jamDrillReport(void) {
  const Jam *j = &drill.run.jam;
  int k = drill.corner - 1;
  char text[99];
  fade(0, 0, 1305, 1080, C(0x080c19fa), C(0x080c1900), false);
  ribbon(88, 158, 276);
  snprintf(text, sizeof text, "PRACTICE   /   %02d   /   TRY %d", k + 1, drill.tries);
  textLeft(heavy, text, 89, 223, 33, 2, AQUA);
  bool lesson = slideLesson(drill.guide), ok = drill.state == COMPLETED;
  bool change = lesson && !ok && j->last;
  textLeft(heavy, change ? "SWITCH SLIDE" : slideVerdict[j->result[k]], 82, 317, 96, -2,
           ok ? CW_WHITE : ORANGE);
  if (change)
    action(drill.guide == GLOVE_TURN ? "Hold {slide} on its own for a hand slide"
                                     : "Hold {air_brake} + {slide} for a stand-up slide",
           90, 404, 33);
  else
    jamAdvice(j, k, 422);
  if (lesson) {
    const char *task = drill.guide == GLOVE_TURN ? "Hand down to the left" : "Stand up to the right";
    if (ok)
      snprintf(text, sizeof text, "%d pts     /     %s", j->last, task);
    else
      snprintf(text, sizeof text, "Goal    /    %s", task);
    textLeft(heavy, text, 91, 548, 35, .3f, CW_WHITE);
    textLeft(sans, "Only a complete ride can set a record.", 91, 608, 31, 0, CREAM);
    action(ok ? drill.guide == GLOVE_TURN ? "{tuck}   Next turn" : "{tuck}   Ride Slide Jam"
              : "{tuck}   Try again",
           91, 751, 35);
    if (ok)
      action("{drill}   Repeat", 510, 751, 35);
    action("{back}   Demo", 91, 831, 34);
    return;
  }
  int difference = j->last - g.jam.split[k];
  if (!difference)
    snprintf(text, sizeof text, "%d pts     /     Matched your run", j->last);
  else
    snprintf(text, sizeof text, "%d pts     /     Original  %d     /     %+d", j->last, g.jam.split[k],
             difference);
  textLeft(heavy, text, 91, 545, 36, .2f, CW_WHITE);
  textLeft(sans, "Practice leaves your record unchanged.", 91, 603, 31, 0, CREAM);
  action(drill.mark > 0 ? "{tuck}   Again      {left}   Start earlier" : "{tuck}   Again", 91, 751, 35);
  action("{back}   Return to replay", 91, 831, 34);
}
