static const char *crossName[FIELD] = {"RED", "TEAL", "AMBER", "YOU"};
static const char *crossRank[] = {"1ST", "2ND", "3RD", "4TH"};
static cw_color crossColor(int i) {
  return i == 0 ? C(0xff7366ff) : i == 1 ? C(0x4ddbccff) : i == 2 ? C(0xffbb53ff) : CW_WHITE;
}
static void fourGrid(void) {
  char text[96];
  bool joker = g.four.joker.active;
  const uint16_t *score = records->flips[ICEFALL] + crossSlot(&g);
  skyBand(0, 978, 0, 1080, C(0x03131ffa), C(0x03131f00));
  wordmark(90, 93);
  railTitle(heavy, joker ? "FOUR CROSS    /    JOKER" : "CROWNLINE    /    FOUR CROSS", 92, 261, 30, 2, APRICOT);
  railTitle(heavy, duelNames[duelID(&g)], 84, 350, 113, -3, CW_WHITE);
  if (joker)
    snprintf(text, sizeof text, "Take one of %d gold lines to qualify.", jokerCount(&g));
  else
    snprintf(text, sizeof text, "%d m to the flags. Take first from fourth.", (int)roundf(duelLength()));
  railTitle(sans, text, 94, 449, 33, .2f, CW_WHITE);
  for (int i = 0; i < FIELD; i++) {
    float x = 94 + i * 145;
    cw_r2d_rect(cw_rect_make(x, 514, 6, 34), crossColor(i));
    railTitle(heavy, crossName[i], x + 18, 531, 28, 1, crossColor(i));
  }
  if (joker) {
    railTitle(sans, "Ride through both gates on the same fork.", 94, 617, 31, .2f, AQUA);
    railTitle(sans, "Miss one and try the next fork.", 94, 672, 31, .2f, CW_WHITE);
  } else {
    keyLine("Draft with {down} and pass with {left|right}.", 94, 617, 32, AQUA);
    keyLine("Big air? Hold {enduro} and release in green.", 94, 672, 30, CW_WHITE);
  }
  if (joker && riverBest)
    snprintf(text, sizeof text, "BEST WIN   %.3f s", riverBest * .001);
  else if (joker)
    snprintf(text, sizeof text, "ROLLING START");
  else if (score[0])
    snprintf(text, sizeof text, "BEST WIN   %.3f s    /    %d WIN%s", score[0] * .001, score[2],
             score[2] == 1 ? "" : "S");
  else if (score[1] && score[1] <= FIELD)
    snprintf(text, sizeof text, "BEST FINISH    /    %s", crossRank[score[1] - 1]);
  else
    snprintf(text, sizeof text, "ROLLING START");
  railTitle(heavy, text, 94, 760, 30, 1, APRICOT);
  keyLine(g.river.open == UPPER_RIDGE ? "{up|down}   Open Ridge" : "{up|down}   Sun Bowl",
          94, 849, 32, CW_WHITE);
  keyLine(joker ? "{enduro}   Four Cross" : "{enduro}   Joker", 484, 849, 32, AQUA);
  raceControls();
}

// This is race status even when control hints are hidden. Each notch
// marks a possible fork. On entry the distance counts down to the exit.
static void jokerHud(void) {
  const Joker *j = &g.four.joker;
  int me = OPPONENTS, line = j->choice[me], count = jokerCount(&g);
  int hit = j->clear[me];
  if (hit && !j->notice)
    return;
  const JokerLine *p = jokerLine(&g, line);
  char text[64];
  cw_color gold = C(0xffcf42ff), ink = gold;
  if (hit) {
    snprintf(text, sizeof text, "JOKER %d    /    CLEAR", hit);
    ink = AQUA;
  } else if (!p) {
    snprintf(text, sizeof text, "NO FORKS LEFT");
    ink = APRICOT;
  } else {
    bool entry = j->entry[me] != 0;
    int distance = (int)ceilf(wheelDistance(entry ? p->exit : p->entry) - wheelDistance(g.s));
    bool left = (line + (g.river.open == UPPER_RIDGE)) % 2;
    const char *next = entry ? "EXIT" : line == count - 1 ? "LAST" : "JOKER";
    if (j->notice && j->missed)
      snprintf(text, sizeof text, "MISSED    /    %d TO GO", count - line);
    else
      snprintf(text, sizeof text, "%s    %s    %d m", next, entry ? "AHEAD" : left ? "LEFT" : "RIGHT", distance);
  }
  box(245, 263, 386, 70, INK);
  label(heavy, text, 245, 259, 26, .96f, ink);
  float width = 386.f / count;
  for (int k = 0; k < count; ++k) {
    cw_color bar = hit == k + 1 ? AQUA : hit || k > line ? C(0x57727dff) : k == line ? gold : APRICOT;
    box(52 + width * (k + .5f), 295, width - 4, 6, bar);
  }
}
// The coloured marks sit on the same side as each rider's bars.
// Keep the middle of the view clear even in a four-wide sprint.
static void fourHud(void) {
  const FourCross *f = &g.four;
  char text[64];
  int wheel = f->wheel;
  bool draft = g.draft > .24f && wheel >= 0;
  bool dq = missedJoker(&g, OPPONENTS);
  bool clear = f->place == 1 && !dq;
  box(245, 95, 386, 96, INK);
  if (dq)
    snprintf(text, sizeof text, "DQ");
  else
    snprintf(text, sizeof text, "%d / 4", f->place);
  railTitle(heavy, text, 74, 92, 40, 0, CW_WHITE);
  if (dq)
    snprintf(text, sizeof text, "MISSED");
  else if (missedJoker(&g, f->leader))
    snprintf(text, sizeof text, "SOLO");
  else if (f->rider[f->leader].time)
    snprintf(text, sizeof text, "%s IN", crossName[f->leader]);
  else if (fabsf(f->gap) < 1)
    snprintf(text, sizeof text, "%+d cm", (int)roundf(-100 * f->gap));
  else
    snprintf(text, sizeof text, "%+.1f m", -f->gap);
  railTitle(heavy, text, 210, 92, 39, -.5f, clear ? AQUA : APRICOT);
  box(245, 142, 386, 6, C(0x4f6577ff));
  if (g.draft > .025f) {
    float w = fminf(g.draft, 1) * 386;
    box(52 + .5f * w, 142, w, 6, wheel >= 0 ? crossColor(wheel) : AQUA);
  }
  if (f->joker.active)
    jokerHud();
  if (!cw_shell_prompts_shown() || dq)
    return;
  cw_color ink = CW_WHITE;
  if (raceRim(g.s, -1) + g.x < 1.45f && g.slide < .2f) {
    snprintf(text, sizeof text, "CLIFF    /    GO RIGHT");
    ink = APRICOT;
  } else if (g.duel.blocked) {
    snprintf(text, sizeof text, "MOVE OUT TO PASS");
    ink = APRICOT;
  } else if (draft) {
    snprintf(text, sizeof text, "DRAFT    /    %s", crossName[wheel]);
    ink = crossColor(wheel);
  } else if (f->timer && f->change > 0) {
    snprintf(text, sizeof text, "%s    /    %s", crossRank[f->place - 1], clear ? "IN THE LEAD" : "PASS");
    ink = AQUA;
  } else {
    const Challenger *c = &f->rider[f->nearest];
    if (fabsf(gapAlong(g.s, c->s)) > 3.4f || fabsf(g.x - c->line) < .65f)
      return;
    snprintf(text, sizeof text, "%s ON %s", crossName[f->nearest], c->line < g.x ? "LEFT" : "RIGHT");
    ink = crossColor(f->nearest);
  }
  box(245, 181, 386, 66, INK);
  label(heavy, text, 245, 181, 27, 1, ink);
}

// Keep the last 32 metres visible for all four bikes. The markers
// stop at the timing line even if someone is coasting beyond it.
static void fourSplit(void) {
  float distance = wheelDistance(raceLine(&g));
  box(1685, 244, 370, 164, INK);
  for (int i = 0; i < FIELD; ++i) {
    float metres = fmaxf(0, distance - wheelDistance(i == OPPONENTS ? g.s : g.four.rider[i].s));
    float y = i == OPPONENTS ? 190 : 226 + 36 * i;
    float x = 1843 - 202 * fminf(1, metres / 32);
    cw_color ink = missedJoker(&g, i) ? C(0x8f979bff) : crossColor(i);
    railTitle(heavy, crossName[i], 1520, y, 24, 1, ink);
    cw_r2d_line(V(1641, y), V(1843, y), 3, C(0x5a7183ff));
    if (x > 1642)
      cw_r2d_line(V(1641, y), V(x, y), 5, ink);
    box(x, y, 9, 19, ink);
  }
  cw_r2d_line(V(1846, 173), V(1846, 316), 3, CW_WHITE);
}
static void fourResult(void) {
  const FourCross *f = &g.four;
  static const char *outcome[] = {"YOU WIN", "SECOND", "THIRD", "FOURTH"};
  bool dq = missedJoker(&g, OPPONENTS);
  resultHeader(g.practice ? "PRACTICE" : dq ? "NO JOKER" : outcome[f->place - 1],
               dq ? APRICOT : f->place == 1 ? AQUA : CW_WHITE);
  int order[OPPONENTS] = {0, 1, 2};
  for (int a = 1; a < OPPONENTS; ++a) {
    for (int b = a; b > 0; --b) {
      const Challenger *left = &f->rider[order[b - 1]], *right = &f->rider[order[b]];
      bool faster = left->time ? !right->time || left->time <= right->time : left->s >= right->s;
      bool missed = missedJoker(&g, order[b - 1]);
      if (missed != missedJoker(&g, order[b]) ? !missed : faster)
        break;
      int swap = order[b];
      order[b] = order[b - 1];
      order[b - 1] = swap;
    }
  }
  char text[64];
  for (int rank = 1, j = 0; rank <= FIELD; ++rank) {
    bool player = rank == f->place;
    int i = player ? OPPONENTS : order[j++];
    float y = 361 + 65 * rank;
    if (player)
      cw_r2d_rect(cw_rect_make(1193, y - 31, 643, 61), C(0x33717e94));
    cw_r2d_rect(cw_rect_make(1193, y - 23, 7, 46), crossColor(i));
    railTitle(heavy, missedJoker(&g, i) ? "DQ" : crossRank[rank - 1], 1218, y, 32, 1, MIST);
    railTitle(heavy, crossName[i], 1361, y, 36, .7f, crossColor(i));
    // The winning line is worth remembering for a rematch. Match
    // each number to the stamp the rider earned on the way down.
    int fork = f->joker.clear[i];
    if (fork) {
      snprintf(text, sizeof text, "%d", fork);
      box(1541, y - 1, 35, 37, C(0xffcd30ff));
      label(heavy, text, 1541, y - 1, 24, 1, C(0x08121fff));
    }
    int ms = player ? g.river.time : f->rider[i].time;
    if (missedJoker(&g, i))
      snprintf(text, sizeof text, "No Joker");
    else if (ms)
      riverTime(text, sizeof text, ms);
    else
      snprintf(text, sizeof text, "%.2f m left", gapAlong(f->rider[i].s, g.s));
    railTitle(heavy, text, 1597, y, 34, .48f, CW_WHITE);
  }
  resultLine(671);
  if (riverBest)
    riverTime(text, sizeof text, riverBest);
  else
    snprintf(text, sizeof text, "—");
  resultValue(newBest ? "NEW BEST" : "BEST WIN", text, 1195, 718, newBest ? AQUA : CW_WHITE);
  if (f->joker.active && !dq)
    resultNumber("YOUR FORK", f->joker.clear[OPPONENTS], 1538, 718);
  else if (g.hands.landed) {
    snprintf(text, sizeof text, "%.2f s", g.hands.best / 60.f);
    resultValue("NO HANDER", text, 1538, 718, AQUA);
  } else
    resultNumber("PASSES", g.four.gains, 1538, 718);
}
