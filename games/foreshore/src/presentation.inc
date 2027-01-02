// A warm route stripe and a separate cyan marker identify the two
// riders. No button letters live in the artwork. All glyphs follow the
// controller selected in the shell.
#define CREAM C(0xfff2dfff)
#define AQUA C(0x79e1edff)
static const char *className[CLASSES] = {"Open", "Pro",          "Cruise",    "Slalom",  "Squall",
                                         "Pack", "Kestrel Pass", "Slide Jam", "Knockout"};
static int covered(const Race *r) {
  return r->mode == HIGH_PASS ? (int)passMetres(r->s) : (int)r->s - (r->mode == PACK ? PACK_START : 0);
}
static const char *placeName[PACK_RIVALS + 2] = {"", "1st", "2nd", "3rd", "4th", "5th"};
static const char *lensName[3] = {"Chase", "Trucks", "High"};
static void fade(float x, float y, float w, float h, cw_color a, cw_color b, bool vertical) {
  cw_vertex2d v[] = {{V(x, y), {0}, a},
                     {V(x + w, y), {0}, vertical ? a : b},
                     {V(x + w, y + h), {0}, b},
                     {V(x, y + h), {0}, vertical ? b : a}};
  static const uint32_t indices[] = {0, 1, 2, 0, 2, 3};
  cw_r2d_triangles((cw_texture){0}, v, 4, indices, 6);
}
// Keep small text legible over the low sun without cutting a straight
// dark rectangle across the sky. Negative width puts it on the right.
static void cornerShade(float x, float width, float height) {
  enum { COL = 8, ROW = 6 };
  cw_vertex2d v[(COL + 1) * (ROW + 1)];
  uint32_t indices[6 * COL * ROW];
  int index = 0, vertex = 0;
  for (int j = 0; j <= ROW; j++) {
    float t = (float)j / ROW;
    float opacity = 222 * (1 - ease((t - .48f) / .52f));
    for (int i = 0; i <= COL; i++) {
      float u = (float)i / COL;
      unsigned alpha = (unsigned)roundf(opacity * (1 - ease(u)));
      v[vertex++] = (cw_vertex2d){V(x + u * width, t * height), {0}, C(0x080c1900 | alpha)};
      if (!i || !j)
        continue;
      uint32_t a = vertex - COL - 3, b = a + 1, c = vertex - 1, d = c - 1;
      indices[index++] = a;
      indices[index++] = b;
      indices[index++] = c;
      indices[index++] = a;
      indices[index++] = c;
      indices[index++] = d;
    }
  }
  cw_r2d_triangles((cw_texture){0}, v, vertex, indices, index);
}
static void slash(float x, float y, float w, float h, cw_color color) {
  float skew = h * .212f;
  cw_vec2 v[] = {V(x + skew, y), V(x + w + skew, y), V(x + w, y + h), V(x, y + h)};
  cw_r2d_polygon(v, 4, color);
}
static void ribbon(float x, float y, float width) {
  slash(x, y, width * .741f, 8, ORANGE);
  slash(x + width * .75f, y, width * .177f, 8, CREAM);
  slash(x + width * .936f, y, width * .064f, 8, AQUA);
}
static void textLeft(cw_font font, const char *text, float x, float y, float size, float space,
                     cw_color color) {
  cw_text_style st = {.size = size,
                      .letter_spacing = space,
                      .color = color,
                      .shadow_color = C(0x060911bd),
                      .shadow_offset = {0, 2},
                      .shadow_softness = 2};
  cw_r2d_text(font, text, V(x, y - size * .5f), &st);
}
static void action(const char *text, float x, float y, float size) {
  cw_prompt_text(sans, text, 0, V(x, y), size, CW_WHITE, CW_ALIGN_LEFT);
}
static void cupCallout(void);
static void jamCallout(void);
static void passCallout(void) {
  slash(932, 66, 438, 88, C(0x130e20d6));
  slash(932, 66, 6, 88, AQUA);
  const cw_vec2 peak[] = {V(960, 130), V(995, 88), V(1027, 130)};
  const cw_vec2 face[] = {V(983, 130), V(995, 88), V(1027, 130)};
  const cw_vec2 snow[] = {V(981, 105), V(995, 88), V(1008, 105), V(995, 101)};
  cw_r2d_polygon(peak, 3, AQUA);
  cw_r2d_polygon(face, 3, C(0x316385ff));
  cw_r2d_polygon(snow, 4, CREAM);
  action(chosen == HIGH_PASS ? "{air_brake}   Gull Point" : "{air_brake}   Kestrel Pass", 1050, 88, 35);
}
static void entrance(void) {
  char text[110];
  fade(0, 0, 1076, 1080, C(0x091021f1), C(0x09102100), false);
  fade(0, 783, 1920, 297, C(0x080c1a00), C(0x080c1acd), true);
  ribbon(93, 117, 286);
  textLeft(heavy,
           chosen == HIGH_PASS ? "LONGBOARD    /    912 M"
           : chosen == PACK    ? "LONGBOARD    /    560 M"
                               : "LONGBOARD    /    1.12 KM",
           92, 173, 31, 4.5f, CREAM);
  textLeft(heavy, "FORESHORE", 80, 286, 137, -5, CW_WHITE);
  textLeft(sans,
           chosen == HIGH_PASS  ? "Kestrel Pass to Gull Point"
           : chosen == PACK     ? "Rolling start to the harbour"
           : chosen == KNOCKOUT ? "Five boards to the lighthouse"
                                : "Gull Point to the harbour",
           94, 398, 39, 0, CREAM);
  const char *rules[] = {"Catch the blue rider. Finish first.",
                         "Beat the expert without steering help.",
                         "Ride the coast without traffic.",
                         "16 gates. Each miss adds 2.5 seconds.",
                         "Race in the rain. Avoid standing water.",
                         "Start fifth. Draft through the pack and win.",
                         "Beat Blue. Stay low in the crosswind.",
                         "Slide on orange. Let go on blue.",
                         "Last at each line drops out. Win the final duel."};
  action("{left}    {right}", 91, 548, 37);
  textLeft(heavy, className[chosen], 266, 566, 48, 1, CW_WHITE);
  textLeft(sans, rules[chosen], 96, 632, 32, 0, CREAM);
  slash(91, 704, 272, 83, ORANGE);
  prompt(chosen == CRUISE || chosen == SLIDE_JAM ? "{tuck}    Ride" : "{tuck}    Race", 236, 722, 38);
  if (bestTime(chosen) > 0) {
    if (chosen == SLALOM)
      snprintf(text, sizeof text, "Best  %.2f s   /   %d pts", bestTime(chosen) / 60.f, book->high);
    else
      snprintf(text, sizeof text, "Best  %.2f s", bestTime(chosen) / 60.f);
    textLeft(heavy, text, 411, 743, 33, 1, CREAM);
  }
  if (chosen == SLIDE_JAM) {
    if (book->jamHigh)
      snprintf(text, sizeof text, "Best  %d    /    %d linked", book->jamHigh, book->jamChain);
    else
      snprintf(text, sizeof text, "Bronze at %d pts", JAM_BRONZE);
    textLeft(heavy, text, 411, 743, 32, .3f, CREAM);
  }
  if (chosen == PACK) {
    float x = bestTime(PACK) > 0 ? 703 : 418;
    slash(x - 16, 705, 581, 82, INK);
    action("{camera}    Slingshot drill    /    Half speed", x + 18, 724, 32);
  }
  if (chosen == SLALOM && !bestTime(chosen))
    textLeft(heavy, "Gold in 43 s", 411, 743, 33, 1, CREAM);
  action("{slide}    Learn to ride", 96, 831, 36);
  if (chosen == SLIDE_JAM)
    slash(443, 811, 625, 83, C(0x0d1022cf));
  action(chosen == SLIDE_JAM ? "{drill}    First slides   /   Half speed" : "{drill}    Corner drills", 467,
         831, 36);
  if (chosen == CRUISE)
    action("{ghost}    Slide Jam", 844, 831, 36);
  if (chosen == OPEN || chosen == PRO)
    action("{ghost}    Sprint match", 844, 831, 36);
  if (chosen == OPEN || chosen == SQUALL)
    action(chosen == OPEN ? "{camera}    Squall" : "{camera}    Dry road", chosen == OPEN ? 1249 : 844, 831,
           36);
  if (chosen == HIGH_PASS)
    textLeft(heavy, "102 m drop    /    Closed road", 846, 855, 32, .5f, AQUA);
  if (chosen == OPEN)
    action("{back}   Pack + Knockout", 1492, 831, 34);
  if (chosen == PACK || chosen == KNOCKOUT) {
    action("{back}    Open", 844, 831, 36);
    slash(1093, 810, 521, 86, INK);
    action(chosen == PACK ? "{ghost}    Knockout    /    1.12 km" : "{ghost}    Pack race    /    560 m",
           1133, 831, 36);
  }
  if (chosen == SLALOM && ghost.ready)
    action(ghost.enabled ? "{ghost}    Ghost on" : "{ghost}    Ghost off", 844, 832, 35);
  else if (chosen == SLALOM && book->time)
    textLeft(sans, "Match your best to save a ghost.", 844, 853, 30, 0, CREAM);
  action("{left} {right}  Carve", 93, 962, 33);
  action("{tuck}  Tuck", 389, 962, 33);
  if (chosen == SLIDE_JAM || chosen == KNOCKOUT) {
    action("{slide}  Hand down", 568, 962, 33);
    action("{air_brake} + {slide}  Stand up", 874, 962, 33);
    action("{feather}  Pressure", 1256, 962, 33);
  } else {
    action("{slide}  Slide", 617, 962, 33);
    action("{air_brake}  Air brake", 863, 962, 33);
    action(chosen == CRUISE || chosen == SLALOM ? "{look_back}  Look back" : "{sling}  Slingshot", 1183, 962,
           33);
  }
  action("{camera}  Race view", 1537, 962, 33);
  jamCallout();
  passCallout();
  cupCallout();
}

static void pressure(float value, float x, float y, float w, cw_color colour) {
  value = fmaxf(0, fminf(1, value));
  slash(x, y, w, 8, C(0xeeddcc51));
  if (value > .001f)
    slash(x, y, w * value, 8, colour);
}
#include "jam_ui.inc"
#include "cut_ui.inc"
#include "sling_ui.inc"
static void speedo(void) {
  char text[86];
  cornerShade(0, 541, g.mode == SLALOM && ghost.ready ? 336 : 301);
  slash(38, 41, 7, 97, ORANGE);
  int speed = (int)(g.speed * 3.6f + .5f);
  snprintf(text, sizeof text, "%02d", speed);
  textLeft(heavy, text, 73, 81, 95, -3, CW_WHITE);
  textLeft(heavy, "KM/H", speed >= 100 ? 265 : 213, 107, 28, 1, CREAM);
  pressure(speed / 120.f, 42, 145, 249, ORANGE);
  int t = g.mode == SLALOM ? g.trial.clock : g.ticks - match.launch;
  bool high = g.mode == HIGH_PASS;
  float travelled = high ? passMetres(g.s) : g.s;
  float rival = high ? passMetres(g.rival) : g.rival;
  float finish = high ? passMetres(PASS_FINISH) : match.heat ? sectors[match.sector].line : FINISH;
  float from = g.mode == PACK ? PACK_START : match.start;
  float distance = finish - from;
  float current = (travelled - from) / distance;
  snprintf(text, sizeof text, "%05.2f s", t / 60.f);
  textLeft(heavy, text, 50, 178, 29, .5f, CREAM);
  if (g.mode == SQUALL) {
    textLeft(heavy, "GRIP", 50, 220, 25, 1.5f, CREAM);
    float grip = wetGrip(&g);
    pressure(grip, 147, 217, 144, grip < .532f ? ORANGE : AQUA);
  }
  if (high) {
    float gust = passWind(g.s, g.ticks);
    if (gust > .003f) {
      textLeft(heavy, "CROSSWIND", 50, 226, 25, 1, CREAM);
      float x = 287 - gust * 42;
      slash(x, 257, 289 - x, 5, AQUA);
      cw_vec2 arrow[] = {V(x - 17, 259), V(x + 4, 247), V(x + 4, 271)};
      cw_r2d_polygon(arrow, 3, AQUA);
    } else {
      textLeft(heavy, "GRIP", 50, 220, 25, 1.5f, CREAM);
      pressure(1 - g.scrub, 147, 217, 144, g.scrub > .34f ? ORANGE : AQUA);
    }
  }
  if (inPack(&g)) {
    snprintf(text, sizeof text, "%s   /   %d", placeName[g.pack.rank], PACK_RIVALS + 1 - g.ko.cut);
    textLeft(heavy, text, 50, 229, 40, 1, g.pack.rank == 1 ? AQUA : CW_WHITE);
  }
  cornerShade(1920, -528, 229);
  float remaining = finish - travelled;
  snprintf(text, sizeof text, "%d m", high ? (int)fmaxf(1, floorf(remaining + .5f)) : (int)ceilf(remaining));
  if (g.mode != KNOCKOUT)
    label(heavy, text, 1735, 66, 49, -1, CW_WHITE);
  if (g.mode == KNOCKOUT)
    nextCut(&g);
  else if (!solo(&g)) {
    const char *position = g.s >= g.rival ? "Lead" : "Chase";
    float gap = fabsf(travelled - rival);
    if (high && gap < .005f)
      snprintf(text, sizeof text, "Level");
    else if (high && gap < .995f)
      snprintf(text, sizeof text, "%s %d cm", position, (int)(100 * gap + .5f));
    else
      snprintf(text, sizeof text, "%s %.1f m", position, gap);
    label(heavy, text, 1735, 121, 31, 0, g.s >= g.rival ? CREAM : AQUA);
  } else if (g.mode == SLALOM) {
    snprintf(text, sizeof text, "%d / %d gates", g.trial.gate - g.trial.missed, GATES);
    label(heavy, text, 1735, 121, 31, 0, AQUA);
  } else if (g.mode == SLIDE_JAM) {
    snprintf(text, sizeof text, "%d / %d slides", g.jam.landed, CORNERS);
    label(heavy, text, 1735, 121, 31, 0, AQUA);
  } else
    label(heavy, "Cruise", 1735, 121, 31, 1, AQUA);
  // Give the gantry clock the full width as it crosses the top edge.
  float lift = cup.state ? ease((24 - (finish - g.s)) / 7.f) : 0;
  float x = 695, y = 51 - 96 * lift, w = 530;
  slash(x, y, w, 9, C(0x080e1dc7));
  pressure(current, x, y, w, ORANGE);
  if (inPack(&g)) {
    if (g.mode == KNOCKOUT)
      for (int i = 0; i < CUTS - 1; i++)
        slash(x + w * beams[i] / distance - 2, y - 7, 5, 23, i < g.ko.safe ? AQUA : CREAM);
    for (int i = 0; i < PACK_RIVALS; i++) {
      if (g.ko.retired & (1 << i))
        continue;
      float progress = (g.pack.member[i].s - from) / distance;
      slash(x + w * progress - 3, y - 11 + 8 * i, 7, 7, C(silks[i]));
    }
  } else if (!solo(&g))
    slash(x + w * fmaxf(0, (rival - match.start) / distance) - 4, y - 6, 11, 23, AQUA);
  if (g.mode == SLALOM) {
    if (ghost.ready && ghost.notice)
      textLeft(heavy, ghost.enabled ? "Ghost on" : "Ghost off", 50, 221, 31, 1, AQUA);
    else if (ghost.ready && ghost.enabled) {
      snprintf(text, sizeof text, "PB  %+.2f s", ghost.delta / 60.f);
      textLeft(heavy, text, 50, 219, 30, .5f, ghost.delta > 0 ? CREAM : AQUA);
    }
    if (ghost.ready && ghost.enabled)
      slash(x + w * ghost.rider.s / FINISH - 5, y - 14, 10, 7, AQUA);
    for (int m = 0; m < GATES; m++) {
      cw_color ink = m >= g.trial.gate                                           ? C(0xffffdda0)
                     : fabsf(g.trial.line[m] - gates[m].x) <= gates[m].clearance ? AQUA
                                                                                 : C(0xe43224ff);
      slash(x + w * gates[m].station / FINISH - 2, y - 4, 5, 17, ink);
    }
  }
  if (g.mode == SLIDE_JAM)
    jamTrack(x, y, w);
  slash(x + w * current - 5, y - 8, 11, 26, CREAM);
}
#include "slalom.inc"
static void advisory(const Race *run) {
  if (run->airBrake > .094f) {
    int y = run->mode == SLALOM ? 801 : 842;
    slash(795, y, 311, 66, INK);
    label(heavy, "AIR BRAKE", 960, y + 30, 31, 2, CREAM);
    pressure(run->airBrake, 798, y + 66, 308, AQUA);
  }
  if (run->mode == SLIDE_JAM) {
    jamGuide(run);
    return;
  }
  float d;
  int car = coming(run, &d);
  float seconds = car < 0 ? 4 : d / (run->speed + 12 + car % 3);
  bool threat = car >= 0 && seconds < 2.07f && fabsf(run->x - lane(car)) < 2.341f;
  float turn = curve(run->s + run->speed * .87f);
  bool corner = fabsf(turn) * run->speed * run->speed > 9 &&
                run->s + run->speed < (run->mode == HIGH_PASS ? PASS_FINISH : FINISH);
  if (threat) {
    float dir = lane(car) < 0 ? 1 : -1;
    slash(786, 91, 332, 67, C(0x922f1de8));
    label(heavy, dir > 0 ? "PASS RIGHT" : "PASS LEFT", 960, 125, 31, 3, CW_WHITE);
  } else if (run->lookBack) {
    slash(819, 91, 268, 61, INK);
    label(heavy, "LOOK BACK", 960, 121, 29, 2, CREAM);
  } else if (run->penalty > .18f) {
    slash(793, 87, 319, 62, INK);
    label(heavy, run->x > 0 ? "CARVE LEFT" : "CARVE RIGHT", 960, 118, 29, 3, CREAM);
  } else if (canRelease(run)) {
    slash(707, 90, 491, 68, INK);
    prompt("Release {slide}    Hold {tuck}", 960, 103, 33);
    pressure((45 - run->drift) / 33.f, 718, 162, 469, AQUA);
  } else if (run->mode == SLALOM) {
    lineUp(run);
  } else if (run->mode == HIGH_PASS && run->s > -621 && run->s < -479 && run->tuck < .48f) {
    slash(714, 90, 475, 68, INK);
    prompt("Hold {tuck}   in the wind", 960, 103, 33);
  } else if (corner) {
    slash(776, 90, 353, 61, INK);
    // Keep the corner direction visible as the rider loads a pass.
    // A hand slide during the release would cancel the attempt.
    bool winding = run->sling.phase >= IN_WAKE && run->sling.phase <= PULL_OUT;
    const char *call =
        winding ? (turn > 0 ? "RIGHT BEND" : "LEFT BEND") : (turn > 0 ? "SLIDE RIGHT" : "SLIDE LEFT");
    label(heavy, call, 960, 119, 30, 2, CREAM);
  }
}
static void points(void) {
  char text[100];
  boardsNearby();
  if (lensNotice) {
    slash(1693, 925, 173, 54, INK);
    label(heavy, visorView ? "Visor" : lensName[camera], 1785, 953, 26, 1, CREAM);
  } else if (!visorView && g.ticks < 136 && !drill.state && !practice.lesson && !g.lookBack) {
    slash(1630, 925, 236, 54, INK);
    prompt("{drill}  Visor", 1756, 931, 28);
  }
  if (g.mode == SLIDE_JAM) {
    jamPoints(&g);
    return;
  }
  if (!slingStrip(&g) && g.tow > .097f && !solo(&g)) {
    // In the uphill view the rider whose wake we are using can fill
    // the lower third of the screen. Keep the meter near the gap.
    if (g.lookBack) {
      slash(1593, 162, 267, 66, INK);
      label(heavy, "DRAFTING", 1735, 186, 26, 2, AQUA);
      pressure(g.tow, 1622, 208, 215, AQUA);
    } else {
      slash(728, 931, 450, 76, INK);
      label(heavy, "DRAFTING", 960, 959, 30, 3, AQUA);
      pressure(g.tow, 781, 983, 351, AQUA);
    }
  }
  if (g.mode == SLALOM)
    showSplit();
  if (g.points > 0) {
    fade(0, 847, 551, 233, C(0x080d1dc7), C(0x080d1d00), false);
    if (g.combo > 0 && g.lines > 1)
      snprintf(text, sizeof text, "%d    x%d", g.points, g.lines > 5 ? 5 : g.lines);
    else
      snprintf(text, sizeof text, "%d pts", g.points);
    textLeft(heavy, text, 51, 969, 43, -1, CREAM);
    if (g.combo > 0)
      pressure(g.combo / 360.f, 53, 1007, 247, ORANGE);
    if (g.notice && g.event == SLINGSHOT)
      textLeft(heavy, "SLINGSHOT", 51, 904, 27, 2, AQUA);
    else if (g.notice && g.event <= SAVED) {
      static const char *names[] = {"", "IN THE DRAFT", "OVERTAKE", "CLOSE PASS", "CLEAN EXIT", "RECOVERED"};
      textLeft(heavy, names[g.event], 51, 904, 27, 2, AQUA);
    }
  }
}
static void result(void) {
  if (g.mode == KNOCKOUT && (g.phase == WON || g.phase == BEATEN) && g.ko.cut) {
    cutReport();
    return;
  }
  if (g.mode == SLIDE_JAM) {
    jamResult();
    return;
  }
  if (g.mode == SLALOM) {
    slalomResult();
    return;
  }
  const char *result[] = {"", "", "FIRST HOME", "OUTPACED", "OFF ROAD", "COLLISION"};
  char text[106];
  fade(0, 0, 1329, 1080, C(0x080c19fa), C(0x080c1900), false);
  ribbon(86, 154, 284);
  textLeft(heavy, g.mode == CRUISE ? "HOME SAFE" : result[g.phase], 78, 259, 103, -3, CW_WHITE);
  const char *cause =
      g.phase == TRAFFIC                         ? "Pass on the other side of the centre line."
      : g.phase == SHOULDER                      ? "Release the tuck and slide before the bend."
      : g.mode == HIGH_PASS && g.phase == BEATEN ? "Stay low on the bridge. Slide into the hairpins."
      : g.mode == HIGH_PASS                      ? "You beat Blue to Gull Point."
      : g.mode == PACK && g.phase == BEATEN      ? "Use the draft, then slip out before you catch them."
      : g.mode == PACK                           ? "From fifth to first on the final descent."
      : g.phase == BEATEN                        ? "Stay low behind the blue rider to draft."
      : g.mode == CRUISE                         ? "The harbour is yours."
                                                 : "You won the run to the harbour.";
  textLeft(sans, cause, 89, 368, 34, 0, CREAM);
  snprintf(text, sizeof text, "%.2f s    /    %d m    /    %d km/h", g.ticks / 60.f,
           g.mode == HIGH_PASS ? covered(&g) : (int)fminf(FINISH, g.s) - (g.mode == PACK ? PACK_START : 0),
           (int)(g.peak * 3.6f + .5f));
  textLeft(heavy, text, 90, 467, 42, 0, CW_WHITE);
  if (g.mode == HIGH_PASS) {
    float gap = g.phase == WON || g.phase == BEATEN ? g.passMargin : passMetres(g.s) - passMetres(g.rival);
    snprintf(text, sizeof text, "%d pts      %d clean exits      %.2f m %s Blue", g.points, g.exits,
             fabsf(gap), gap >= 0 ? "ahead of" : "behind");
  } else if (inPack(&g))
    snprintf(text, sizeof text, "%s of %d      %d pts      %d clean exits", placeName[g.pack.rank],
             PACK_RIVALS + 1 - g.ko.cut, g.points, g.exits);
  else
    snprintf(text, sizeof text, "%d pts      %d clean exits      %d close passes", g.points, g.exits,
             g.passes);
  textLeft(sans, text, 93, 544, 33, 0, CREAM);
  if (g.mode == KNOCKOUT && bestTime(g.mode)) {
    snprintf(text, sizeof text, "Best   %.2f s      /      Wins   %d", bestTime(g.mode) / 60.f,
             upperMark(KO_WINS));
    textLeft(heavy, text, 91, 637, 33, 1, AQUA);
  } else if (bestTime(g.mode) > 0) {
    snprintf(text, sizeof text, "Best   %.2f s     /     %d pts", bestTime(g.mode) / 60.f,
             g.mode == HIGH_PASS ? book->passScore
             : g.mode == PACK    ? book->packScore
             : g.mode == SQUALL  ? book->rainScore
                                 : book->score[g.mode]);
    textLeft(heavy, text, 91, 637, 33, 1, AQUA);
  }
  if (g.sling.won) {
    snprintf(text, sizeof text, "%d slingshot pass%s", g.sling.won, g.sling.won == 1 ? "" : "es");
    textLeft(heavy, text, 91, 693, 30, 1, CREAM);
  }
  action("{tuck}   Retry       {slide}   Replay       {back}   Title", 91, 783, 37);
  action(recording.length < 240 ? "{drill}   Practise from the start"
                                : "{drill}   Practise the last 4 seconds",
         91, 859, 33);
}
#include "lesson.inc"
#include "drills.inc"
#include "scorecard.inc"
#include "trophy.inc"
static void reviewOverlay(void) {
  if (replay.hidden)
    return;
  char text[112];
  const Race *r = &replay.run;
  const char *lens = replay.camera == 3 ? "Rail" : lensName[replay.camera];
  const char *rate = replay.rate == 1 ? "1x" : replay.rate == 2 ? "1/2x" : "1/4x";
  bool end = r->ticks == recording.length;
  cornerShade(0, 894, 203);
  slash(61, 44, 9, 56, ORANGE);
  textLeft(heavy, replay.guide ? "DEMO" : "REPLAY", 97, 73, 42, 2, CW_WHITE);
  snprintf(text, sizeof text, "%s    /    %s%s", lens, end ? "End" : rate,
           replay.paused && !end ? "    Paused" : "");
  textLeft(heavy, text, 311, 77, 33, 1, AQUA);
  cornerShade(1920, -759, 242);
  if (replay.guide)
    textLeft(heavy,
             replay.guide == SLING_PASS   ? "PASS MINT"
             : replay.guide == GLOVE_TURN ? "1 / 2    HAND DOWN"
             : replay.guide == STAND_TURN ? "2 / 2    STAND UP"
             : replay.guide == LEFT_PASS  ? "1 / 2    PASS LEFT"
                                          : "2 / 2    FINAL BEND",
             1474, 53, 32, 2, CREAM);
  slash(1487, replay.guide ? 90 : 41, 369, 70, ORANGE);
  prompt(replay.guide == SLING_PASS ? "{drill}   Try this pass"
         : replay.guide             ? "{drill}   Try this corner"
         : end                      ? "{drill}   Try again"
                                    : "{drill}   Take over",
         1671, replay.guide ? 105 : 56, 33);
  fade(0, 840, 1920, 240, C(0x080c1900), C(0x080c19f8), true);
  if (inPack(r))
    snprintf(text, sizeof text, "%d km/h    /    %d m    /    %s", (int)(r->speed * 3.6f + .5f), covered(r),
             placeName[r->pack.rank]);
  else
    snprintf(text, sizeof text, "%d km/h    /    %d m", (int)(r->speed * 3.6f + .5f), covered(r));
  textLeft(heavy, text, 62, 916, 31, 1, CREAM);
  int duration = recording.length - replay.first;
  snprintf(text, sizeof text, "%05.2f    /    %05.2f s", (r->ticks - replay.first) / 60.f, duration / 60.f);
  textLeft(heavy, text, 1574, 916, 31, 1, CW_WHITE);
  if (replay.guide == SLING_PASS) {
    passLesson(r, 885);
  } else if (slideLesson(replay.guide) && r->jam.completed < (replay.guide == GLOVE_TURN ? 1 : 2)) {
    jamGuide(r);
    prompt(lessonSlideCue(r, replay.guide), 960, 890, 34);
  } else if (r->notice && r->phase == RIDING) {
    static const char *events[] = {"",      "DRAFT",  "OVERTAKE", "CLOSE PASS", "CLEAN EXIT", "RECOVERED",
                                   "CLEAR", "CENTRE", "MISS",     "SLIDE",      "MISSED",     "SLINGSHOT"};
    cw_color ink = r->event == WIDE || r->event == SLIDE_MISSED ? ORANGE : AQUA;
    if (r->mode == SLIDE_JAM && r->jam.completed) {
      int i = r->jam.completed - 1;
      snprintf(text, sizeof text, "%02d   /   %s   %d pts", i + 1, slideVerdict[r->jam.result[i]],
               r->jam.split[i]);
      label(heavy, text, 959, 916, 31, 1, ink);
    } else
      label(heavy, events[r->event], 959, 916, 31, 2, ink);
  }
  float t = (r->ticks - replay.first) / (float)duration;
  pressure(t, 61, 949, 1798, ORANGE);
  for (int i = replay.first; i < recording.length; i++) {
    int event = recording.event[i];
    if (event == NONE || event == SAVED)
      continue;
    float x = 61 + (i + 1 - replay.first) * 1798.f / duration;
    cw_color color = event == WIDE || event == SLIDE_MISSED ? C(0xff3d25ff) : event == EXIT ? CREAM : AQUA;
    slash(x - 2.5f, 944, 5, 18, color);
  }
  slash(55 + t * 1798, 940, 12, 26, CREAM);
  action(end ? "{tuck}   Restart" : replay.paused ? "{tuck}   Play" : "{tuck}   Pause", 63, 995, 31);
  action(replay.paused ? "{left} {right}   Frame" : "{left} {right}   Skip 3 s", 366, 995, 31);
  action(replay.guide && replay.guide != SLING_PASS ? "{slide}   Switch" : "{slide}   Speed", 732, 995, 31);
  action("{camera}   Camera", 1011, 995, 31);
  action("{ghost}   Hide", 1342, 995, 31);
  action(replay.guide ? "{back}   Title" : "{back}   Results", 1612, 995, 31);
}
static void draw(void *u, double dt) {
  (void)u;
  (void)dt;
  bool demo = !drill.state && !replay.active && g.phase == TITLE;
  view(finishCam.active ? &finishCam.run
       : drill.state    ? &drill.run
       : replay.active  ? &replay.run
       : demo           ? &attract
                        : &g,
       demo ? titleTicks : -1);
  cw_r2d_begin(&(cw_r2d_pass_desc){.clear = false});
  if (finishCam.active)
    finishOverlay();
  else if (match.heat && cup.state != CUP_RESULT)
    scorecard();
  else if (drill.state)
    drillOverlay();
  else if (replay.active)
    reviewOverlay();
  else if (cup.state == CUP_RESULT)
    cupOutcome();
  else if (cup.state == CUP_SELECT)
    showGrid();
  else if (demo)
    entrance();
  else if (practice.lesson)
    lessonCard();
  else if (g.phase == RIDING) {
    speedo();
    advisory(&g);
    points();
    if (cup.state == CUP_RIDE) {
      slash(41, 276, 215, 46, INK);
      textLeft(heavy, cup.entry.round ? "CUP    2 / 3" : "CUP    1 / 3", 60, 298, 25, 2, CREAM);
    }
  } else
    result();
  if (cup.leaving)
    cupLeave();
  cw_r2d_end();
  cw_shell_draw();
}
