static void raceControls(void) {
  shadeEdge(845, 1080, C(0x08142100), C(0x081421e6));
  startButton();
  keyLine(g.direct ? "{brake}   Direct" : "{brake}   Assisted", 426, 956, 34, MIST);
  keyLine(lateLight ? "{left|right}   Evening" : "{left|right}   Midday", 774, 956, 34, MIST);
  keyLine("{camera}   View", 1158, 956, 34, MIST);
  keyLine("{back}   Routes", 1533, 956, 34, MIST);
}
// The River Run fits on one descent. Keep the approach visible even
// when the steering reminder and the landing gauge are up together.
static void riverIntro(void) {
  skyBand(0, 948, 0, 1080, C(0x03131ff2), C(0x03131f00));
  wordmark(90, 93);
  railTitle(heavy, "CROWNLINE    /    HEAD TO HEAD", 92, 270, 29, 2, APRICOT);
  static const char *routeName[] = {"RIVER RUN", "HIGH WIRE", "AFTER RAIN"};
  static const char *crossing[] = {"from the summit to the far bank.", "along the exposed ridge.",
                                   "down two wet headwalls."};
  static const char *start[] = {"Beat the red jersey across the stream.",
                                "Red starts 3 m behind you at speed.", "Follow Red through the spray."};
  static const char *first[] = {"Hold {down} to tuck in behind red.",
                                "Hold {down} to tuck. Release in the air.",
                                "Hold {down} to draft behind Red."};
  static const char *second[] = {"Steer {left|right} to pass.", "Press {down} as you descend to pump.",
                                 "Steer {left|right} out of the wet rut to pass."};
  int id = duelID(&g);
  railTitle(heavy, routeName[id], 84, 358, 113, -3, CW_WHITE);
  char text[96];
  snprintf(text, sizeof text, "%d m %s", (int)roundf(duelLength()), crossing[id]);
  railTitle(sans, text, 94, 470, 33, .2f, CW_WHITE);
  railTitle(sans, start[id], 94, 518, 33, .2f, CW_WHITE);
  keyLine(first[id], 94, 611, 32, AQUA);
  keyLine(second[id], 94, 666, 32, CW_WHITE);
  snprintf(text, sizeof text, "{up|down}   Race  %d / %d       {jump}   %s", id + 1, DUELS,
           routeName[(id + 1) % DUELS]);
  keyLine(text, 94, 799, 32, AQUA);
  if (riverBest) {
    snprintf(text, sizeof text, "BEST WIN    %.3f s", riverBest * .001);
    railTitle(heavy, text, 94, 737, 32, 1, APRICOT);
  }
  raceControls();
}

static void riverHud(void) {
  float lead = g.river.margin;
  cw_color ink = lead >= 0 ? AQUA : APRICOT;
  char gap[36];
  if (fabsf(lead) < 1)
    snprintf(gap, sizeof gap, "%+d cm", (int)copysignf(fmaxf(1, roundf(fabsf(lead) * 100)), lead));
  else
    snprintf(gap, sizeof gap, "%+.1f m", lead);
  box(245, 95, 386, 96, INK);
  railTitle(heavy, lead >= 0 ? "1 / 2" : "2 / 2", 74, 91, 40, 0, CW_WHITE);
  railTitle(heavy, gap, 216, 91, 43, -.45f, ink);
  box(245, 141, 386, 5, C(0x4f6577ff));
  if (g.draft > .025f) {
    float w = fminf(g.draft, 1) * 386;
    box(52 + w * .5f, 141, w, 5, AQUA);
  }
  if (!cw_shell_prompts_shown())
    return;
  if (g.river.rain) {
    const char *tip = g.duel.blocked ? "MOVE OUT TO PASS"
                      : fabsf(lead) < 2.65f && fabsf(g.duel.line - g.x) > .49f
                          ? (g.duel.line > g.x ? "RED ON RIGHT" : "RED ON LEFT")
                      : !g.bike.airTicks && rainWater(g.s, g.x) > .45f ? "DEEP RUT"
                      : g.draft > .52f                                 ? "DRAFTING"
                                                                       : NULL;
    if (tip) {
      box(245, 181, 386, 66, INK);
      label(heavy, tip, 245, 181, 27, 1, g.duel.blocked ? APRICOT : AQUA);
    }
  } else if (g.river.wire) {
    if (fabsf(lead) < 3.2f && fabsf(g.duel.line - g.x) > .51f) {
      box(245, 181, 386, 66, INK);
      label(heavy, g.duel.line > g.x ? "RED ON RIGHT" : "RED ON LEFT", 245, 181, 27, 1, APRICOT);
    } else if (!g.crouch && !g.bike.airTicks) {
      box(245, 181, 386, 66, INK);
      keyLine("Hold  {down}  to tuck", 92, 181, 30, CW_WHITE);
    }
  } else if (fabsf(lead) < .42f && g.s > 105) {
    box(245, 181, 386, 66, INK);
    label(heavy, "NECK AND NECK", 245, 181, 27, 1, CW_WHITE);
  } else if (lead >= 0) {
    if (g.s > 92 || (g.river.passes && g.duel.ahead < 72)) {
      box(245, 181, 386, 66, INK);
      label(heavy, "HOLD THE LEAD", 245, 181, 27, 1, AQUA);
    }
  } else if (lead > -5.6f && !g.bike.airTicks && !g.duel.passing) {
    box(245, 181, 386, 66, INK);
    keyLine("Pass   {left|right}", 121, 181, 32, CW_WHITE);
  } else if (!g.crouch && !g.bike.airTicks && !g.rear) {
    box(245, 181, 386, 66, INK);
    keyLine("Hold  {down}  to tuck", 92, 181, 30, CW_WHITE);
  } else if (g.draft > .55f && lead < -5) {
    box(245, 181, 386, 66, INK);
    label(heavy, "DRAFTING", 245, 181, 26, 1, AQUA);
  }
}
// In the final seconds compare the two timing marks. Drop the trick
// prompts once a new trick could only land beyond the finish.
static void riverSplit(void) {
  float distance = wheelDistance(raceLine(&g));
  box(1685, 208, 370, 92, INK);
  for (int i = 0; i < 2; ++i) {
    float station = i ? g.rival : g.s;
    float metres = fmaxf(0, distance - wheelDistance(station));
    float y = i ? 226 : 189;
    float x = 1843 - 228 * fminf(1, metres / 32);
    cw_color ink = i ? C(0xff5a41ff) : AQUA;
    railTitle(heavy, i ? "#8" : "YOU", 1520, y, 24, 1, i ? ink : CW_WHITE);
    cw_r2d_line(V(1615, y), V(1843, y), 3, C(0x5a7183ff));
    cw_r2d_line(V(1615, y), V(x, y), 5, ink);
    box(x, y, 9, 19, ink);
  }
  cw_r2d_line(V(1846, 173), V(1846, 243), 3, CW_WHITE);
}
static void raceMargin(char *text, size_t size) {
  float gap = fabsf(g.river.margin);
  if (gap < .005f)
    snprintf(text, size, "%s", gap > 0 ? "Under 1 cm" : "Level");
  else if (gap < 1)
    snprintf(text, size, "%d cm", (int)roundf(100 * gap));
  else
    snprintf(text, size, "%.2f m", gap);
}
static void photoResult(void) {
  bool won = g.phase == FIRST;
  char text[72], margin[30];
  raceMargin(margin, sizeof margin);
  shadeEdge(0, 212, C(0x04111cee), C(0x04111c00));
  shadeEdge(865, 1080, C(0x04111c00), C(0x04111cf6));
  railTitle(heavy, "PHOTO FINISH", 76, 82, 44, 1.25f, CW_WHITE);
  snprintf(text, sizeof text, "%s     /     %s", won ? "YOU WIN" : "RED WINS", margin);
  label(heavy, text, 960, 82, 45, .8f, won ? AQUA : APRICOT);
  snprintf(text, sizeof text, "%.3f s", g.river.time * .001);
  label(heavy, text, 1715, 82, 44, .83f, CW_WHITE);
  prompt("{left|right}  Rotate     {up|down}  Zoom     {display}  Hide     {camera}  Angle     {pedal}  "
         "Retry     {back}  Routes",
         960, 984, 33);
}
static void riverResult(void) {
  char text[72];
  bool won = g.phase == FIRST;
  resultHeader(g.practice ? "PRACTICE" : won ? "YOU WIN" : "RED WINS", won ? AQUA : CW_WHITE);
  snprintf(text, sizeof text, "%.3f s", g.river.time * .001);
  resultValue(won ? "YOUR TIME" : "RED'S TIME", text, 1194, 420, CW_WHITE);
  raceMargin(text, sizeof text);
  resultValue("MARGIN", text, 1520, 420, won ? AQUA : APRICOT);
  resultLine(532);
  if (riverBest)
    snprintf(text, sizeof text, "%.3f s", riverBest * .001);
  else
    snprintf(text, sizeof text, "—");
  resultValue(newBest ? "NEW BEST" : "BEST WIN", text, 1194, 586, newBest ? AQUA : CW_WHITE);
  resultNumber("LEAD CHANGES", g.river.passes, 1520, 586);
  if (g.river.rain && !g.practice) {
    if (won) {
      snprintf(text, sizeof text, "PEAK    %.1f km/h", 3.6f * g.fastest);
      railTitle(heavy, text, 1194, 747, 30, .8f, APRICOT);
    } else
      keyLine("Tuck behind Red. Steer out to pass.", 1194, 746, 29, AQUA);
  } else if (g.river.wire && !g.practice) {
    if (won) {
      snprintf(text, sizeof text, "%s    /    %d PUMP%s", newBest ? "NEW BEST" : "HIGH WIRE", g.pumps,
               g.pumps == 1 ? "" : "S");
      railTitle(heavy, text, 1194, 747, 30, .8f, APRICOT);
    } else
      keyLine("Release in the air. Tap {down} as you descend.", 1194, 746, 28, AQUA);
  } else if (g.practice || won)
    railTitle(heavy,
              g.practice ? "PRACTICE    /    NO RECORD"
              : newBest  ? "FASTEST CROSSING"
                         : "RIVER RUN",
              1194, 747, 30, .8f, APRICOT);
  else if (g.river.passes)
    keyLine("Tuck  {down}  after the pass", 1194, 746, 30, AQUA);
  else
    keyLine("Hold {down} to draft, then steer {left|right} to pass", 1194, 746, 28, AQUA);
}
