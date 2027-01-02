// Keep the mountain visible. The selector fades out before the riding
// line, and the profile is drawn from the same elevations as the bike.
static int guide;

#define MIST C(0xc3d5dfff)
#define APRICOT C(0xff924fff)
#define AQUA C(0x83eadbff)
static void railTitle(cw_font face, const char *s, float x, float middle, float px, float spacing,
                      cw_color ink) {
  cw_text_style style = {.size = px, .letter_spacing = spacing, .color = ink};
  cw_r2d_text(face, s, V(x, middle - .5f * px), &style);
}
static void keyLine(const char *s, float x, float y, float px, cw_color ink) {
  cw_prompt_text(sans, s, 0, V(x, y - .57f * px), px, ink, CW_ALIGN_LEFT);
}
#include "sweep-hud.inc"
static void skyBand(float x1, float x2, float y1, float y2, cw_color a, cw_color b) {
  const cw_vertex2d v[] = {
      {V(x1, y1), V(0, 0), a}, {V(x2, y1), V(0, 0), b}, {V(x2, y2), V(0, 0), b}, {V(x1, y2), V(0, 0), a}};
  const uint32_t idx[] = {0, 1, 2, 0, 2, 3};
  cw_r2d_triangles((cw_texture){0}, v, 4, idx, 6);
}
// A fade above and below the photograph leaves the middle of the
// frame clear for the bikes. Both timing labels have equal contrast.
static void shadeEdge(float y1, float y2, cw_color a, cw_color b) {
  const cw_vertex2d v[] = {
      {V(0, y1), V(0, 0), a}, {V(1920, y1), V(0, 0), a}, {V(1920, y2), V(0, 0), b}, {V(0, y2), V(0, 0), b}};
  const uint32_t idx[] = {0, 1, 2, 0, 2, 3};
  cw_r2d_triangles((cw_texture){0}, v, 4, idx, 6);
}
static void wordmark(float x, float y) {
  for (int j = 0; j < 3; j++) {
    float u = x + 16 * j;
    cw_r2d_line(V(u, y + 20), V(u + 18, y - 19), 9,
                j == 0   ? C(0xfc5021ff)
                : j == 1 ? C(0xff782fff)
                         : C(0xffad55ff));
  }
  railTitle(heavy, "SKYBREAK", x + 67, y, 54, -2, CW_WHITE);
}
// Leave the right side uncovered for the rider. Size the title to fit
// the safe area and let larger system text use the spare room in each row.
static float titleSize(cw_font face, const char *text, float px, float width, float height, float kern) {
  cw_text_style s = {.size = px, .letter_spacing = kern};
  float w = cw_font_measure(face, text, &s).width, h = cw_text_drawn_size(face, px);
  return px * fminf(1, fminf(width / fmaxf(1, w), height / fmaxf(1, h)));
}
static void coverText(cw_font face, const char *text, float left, float cy, float size, float kern, cw_color c) {
  cw_text_style s = {.size = size, .letter_spacing = kern, .color = c};
  cw_r2d_text(face, text, V(left, cy - .5f * cw_text_drawn_size(face, size)), &s);
}
static void raceMenu(void) {
  cw_shell_set_title_items_n((const char *[]){"Head to Head", "Speed Trap", "Open Ridge", "Four Cross"}, 4);
}
static cw_rect demoButton(int item) { return cw_rect_make(item ? 1140 : 1510, 908, 348, 114); }
static void startScreen(cw_vec2 canvas, cw_shell_title_row *rows, int n, int selected, void *user) {
  (void)user;
  if (demo) {
    // This pass precedes the demo's 3D pass. Register the same areas
    // the banner paints later. A tap elsewhere goes back to the menu.
    rows[0].bounds = demoButton(0);
    rows[1].bounds = demoButton(1);
    rows[2].bounds = cw_rect_make(0, 0, canvas.x, canvas.y);
    return;
  }
  const float left = 99;
  skyBand(0, 492, 0, canvas.y, C(0x03111bf4), C(0x061522d5));
  skyBand(492, 1107, 0, canvas.y, C(0x061522d5), C(0x0a1b2900));
  for (int j = 0; j < 3; ++j) {
    float x = left + 15 + j * 19;
    cw_r2d_line(V(x, 136), V(x + 20, 94), 11, j == 0 ? ORANGE : j == 1 ? C(0xff7c2fff) : C(0xffaf52ff));
  }
  float size = titleSize(sans, "DOWNHILL RACING", 28, 525, 40, 7);
  coverText(sans, "DOWNHILL RACING", left + 92, 113, size, 7, CW_WHITE);
  size = titleSize(heavy, "SKYBREAK", 164, 715, 172, -6);
  coverText(heavy, "SKYBREAK", left - 10, 232, size, -6, CW_WHITE);
  const float top = 371, step = fminf(112, 510.f / n);
  for (int i = 0; i < n; ++i) {
    const char *text = rows[i].label;
    cw_rect r = cw_rect_make(left, top + i * step, 515, step - 10);
    rows[i].bounds = r;
    bool current = i == selected;
    float cy = r.y + r.h * .5f;
    if (current) {
      cw_r2d_rect(r, ORANGE);
      float x = left + r.w - 52;
      cw_r2d_line(V(x, cy - 15), V(x + 15, cy), 6, C(0x0a121bff));
      cw_r2d_line(V(x, cy + 15), V(x + 15, cy), 6, C(0x0a121bff));
    }
    size = titleSize(heavy, text, 53, r.w - 111, r.h - 16, -.5f);
    coverText(heavy, text, left + 30, cy - 2, size, -.5f, current ? C(0x08121aff) : CW_WHITE);
  }
  const char *subtitle = selected == 0   ? "Choose a mountain and a riding style."
                         : selected == 1 ? "Race Red once or take on all three descents."
                         : selected == 2 ? "Hit every gate at top speed."
                         : selected == 3 ? "Carve your own line down the headwall."
                         : selected == 4 ? "Beat three riders to the flags on Crownline."
                         : selected == 5 ? "Adjust controls, sound and display."
                                         : "Leave Skybreak.";
  size = titleSize(sans, subtitle, 31, 765, 49, 0);
  coverText(sans, subtitle, left + 2, top + n * step + 37, size, 0, C(0xd1e2ecff));
  const char *hints = "{ui_up|ui_down}  Choose       {ui_accept}  Select";
  cw_vec2 m = cw_prompt_text_size(sans, hints, 0, 32);
  size = 32 * fminf(1, fminf(672 / fmaxf(1, m.x), 56 / fmaxf(1, m.y)));
  cw_prompt_text(sans, hints, 0, V(left, 982), size, CW_WHITE, CW_ALIGN_LEFT);
}
static void demoBanner(void) {
  skyBand(0, 735, 871, 1080, C(0x03131fe8), C(0x05131d00));
  skyBand(937, 1280, 871, 1080, C(0x03131f00), C(0x05131dd5));
  skyBand(1280, 1920, 871, 1080, C(0x05131dd5), C(0x05131de8));
  wordmark(79, 949);
  railTitle(sans, name[g.route], 145, 1010, 29, 1, CW_WHITE);
  railTitle(heavy, g.trail ? "TRAIL DEMO" : g.cup ? "CUP DEMO" : "DEMO", 382, 1010, 27, 1, AQUA);
  const char *choice[] = {"{ui_accept}  Start line", "{jump}  Ride now"};
  for (int i = 0; i < 2; ++i) {
    cw_rect r = demoButton(i);
    float cx = r.x + .5f * r.w, cy = r.y + .5f * r.h;
    box(cx, cy, r.w, r.h, i ? C(0x0b1c2df5) : C(0x0a1726da));
    if (i)
      cw_r2d_rect(cw_rect_make(r.x, r.y, 7, r.h), ORANGE);
    cw_vec2 extent = cw_prompt_text_size(heavy, choice[i], 0, 44);
    float px = 44 * fminf(1, (r.w - 44) / fmaxf(1, extent.x));
    extent = cw_prompt_text_size(heavy, choice[i], 0, px);
    cw_prompt_text(heavy, choice[i], 0, V(cx, cy - .5f * extent.y), px, CW_WHITE, CW_ALIGN_CENTER);
  }
}
static void startButton(void) {
  const char *title = mode == CUP_MODE ? "Race" : "Ride";
  cw_text_style type = {.size = 46, .color = C(0x071624ff)};
  float word = cw_font_measure(heavy, title, &type).width;
  float icon = cw_prompt_action_size(button[2], 0, 47).x;
  float left = 232 - .5f * (word + 19 + icon);
  box(232, 956, 292, 99, ORANGE);
  cw_prompt_action(button[2], 0, V(left, 933), 47, CW_WHITE);
  cw_r2d_text(heavy, title, V(left + icon + 19, 929), &type);
}
static const char *awardName[] = {"", "BRONZE", "SILVER", "GOLD", "DIAMOND"};
static const char *sprintName[ROUTES][SPRINTS] = {
    {"Sky gate", "Fir traverse", "Twin lips", "Valley floor"},
    {"Lake run", "Narrows", "Copper chute", "Last light"},
    {"Sheer face", "The needle", "Cloud bank", "River bend"},
    {"High tide", "Coral bend", "Bay crossing", "Sandbar"},
    {"Red arch", "Mesa line", "Canyon run", "Dust chute"},
    {"Blue ice", "The saddle", "Cold front", "Crevasses"},
    {"First dive", "Upper park", "Long chute", "Lower bowl"},
};
static void sprintCard(int k) {
  box(332, 232, 524, 316, C(0x061421e9));
  char s[68];
  snprintf(s, sizeof s, "SPRINTS    %02d  /  %02d", sprintTotal, ROUTES * SPRINTS);
  railTitle(heavy, s, 103, 117, 34, 1, CW_WHITE);
  for (int j = 0; j < SPRINTS; ++j) {
    int y = 185 + j * 52;
    bool current = (j == g.sprint - 1);
    if (current) {
      box(332, y, 480, 49, C(0x24555fd6));
      box(95, y, 5, 48, AQUA);
    }
    int score = records->sprints[k][j];
    snprintf(s, sizeof s, "%02d   %s", j + 1, sprintName[k][j]);
    railTitle(heavy, s, 112, y, 31, 0, current ? CW_WHITE : MIST);
    if (score)
      snprintf(s, sizeof s, "%.2f s", score / 60.f);
    else
      snprintf(s, sizeof s, "Open");
    railTitle(sans, s, 434, y, 29, 0, score ? AQUA : MIST);
  }
}
static void profileMap(int routeId, float x, float y, float w, float h) {
  enum { N = 176 };
  cw_vertex2d v[(N + 1) * 2];
  cw_vec2 ray[N + 1];
  uint32_t indices[6 * N];
  float end = length(routeId), distance = wheelDistance(end), crown = elevation(routeId, 0),
        drop = crown - elevation(routeId, end);
  for (unsigned i = 0; i <= N; i++) {
    float s = end * i / N;
    cw_vec2 p = V(x + w * wheelDistance(s) / distance, y + h * (crown - elevation(routeId, s)) / drop);
    ray[i] = p;
    v[i * 2] = (cw_vertex2d){p, V(0, 0), C(0x94ddd67d)};
    v[i * 2 + 1] = (cw_vertex2d){V(p.x, y + h + 9), V(0, 0), C(0x4da59f09)};
    if (i) {
      uint32_t k = 2 * i;
      uint32_t cell[] = {k - 2, k - 1, k, k, k - 1, k + 1};
      memcpy(indices + 6 * (i - 1), cell, sizeof cell);
    }
  }
  cw_r2d_triangles((cw_texture){0}, v, (N + 1) * 2, indices, 6 * N);
  cw_r2d_polyline(ray, N + 1, 3.4f, false, AQUA);
  if (g.sprint) {
    float start = sprintStart(routeId, g.sprint), stop = start + SPRINT_LENGTH;
    int i = (int)(N * start / end), j = (int)(N * stop / end);
    skyBand(ray[i].x, ray[j].x, y - 9, y + h + 9, C(0xffb95042), C(0xffdd7863));
    cw_r2d_polyline(ray + i, j - i + 1, 6, false, C(0xffd16cff));
  }
  for (int i = 1; i * 45 < end; i++) {
    if (g.trail || !gap(routeId, i))
      continue;
    float s = i * 45, u = x + w * wheelDistance(s) / distance;
    float a = y + h * (crown - elevation(routeId, s)) / drop;
    cw_r2d_line(V(u, a - 4), V(u, a - 13), 3, APRICOT);
  }
  for (int i = 0; i <= N; i += N) {
    cw_r2d_arc(ray[i], 0, 8, 0, 6.2831853f, 18, CW_WHITE);
    cw_r2d_arc(ray[i], 0, 4, 0, 6.2831853f, 14, C(0x112631ff));
  }
}
static void trailStats(int k) {
  char text[40];
  int count = 0;
  int start = g.sprint ? sprintStart(k, g.sprint) : 0;
  int end = g.sprint ? start + SPRINT_LENGTH : length(k);
  for (int i = start / 45 + 1; i * 45 < end; ++i)
    count += gap(k, i) > 0;
  const char *title[] = {g.sprint ? "SPRINT" : "COURSE", "DROP", g.trail ? "SURFACE" : "JUMPS"};
  float column[] = {89, 330, 554};
  int val[] = {(int)roundf(wheelDistance(end) - wheelDistance(start)),
               (int)roundf(elevation(k, start) - elevation(k, end)), count};
  for (int i = 0; i < 3; i++) {
    railTitle(sans, title[i], column[i], 433, 23, 3, i == 2 ? APRICOT : MIST);
    snprintf(text, sizeof text, "%d%s", val[i], i == 2 ? "" : " m");
    if (g.trail && i == 2)
      snprintf(text, sizeof text, "%s", bareRock() ? "Rock" : "Dirt");
    railTitle(heavy, text, column[i], 480, 41, 0, CW_WHITE);
  }
}
static void modeList(int k) {
  const char *choice[] = {"Race", "Freeride", "Flow", "Cup", "Sprint", "Trail"};
  const int order[] = {FLOW_MODE, RACE_MODE, FREERIDE_MODE, CUP_MODE, SPRINT_MODE, TRAIL_MODE};
  keyLine("{up|down}   Mode", 89, 567, 30, MIST);
  for (int j = 0; j < RIDE_MODES; j++) {
    int item = order[j];
    float y = 612 + 49 * j;
    bool selected = mode == item;
    if (selected) {
      skyBand(86, 307, y - 22, y + 22, C(0xff6929ff), C(0xff8737ff));
      cw_r2d_line(V(80, y - 22), V(80, y + 22), 3, CW_WHITE);
    }
    railTitle(heavy, choice[item], 101, y, 35, 0, selected ? C(0x081524ff) : MIST);
  }
  char text[80] = {0};
  if (mode == SPRINT_MODE) {
    railTitle(heavy, sprintName[k][selectedSprint - 1], 347, 622, 38, -.8f, CW_WHITE);
    keyLine("{brake}  Next section", 347, 681, 29, MIST);
    railTitle(sans, "+0.50 s per miss", 347, 729, 29, 0, MIST);
    snprintf(text, sizeof text, "GOLD   %.2f s", pacer.finish / 60.f);
    railTitle(heavy, text, 347, 794, 31, 1, C(0xffd16cff));
    if (sprintRank)
      snprintf(text, sizeof text, "%s    %.2f s", awardName[sprintRank], sprintBest / 60.f);
    else
      snprintf(text, sizeof text, "5 GATES");
    railTitle(heavy, text, 347, 846, 29, 1, AQUA);
    return;
  }
  if (mode == TRAIL_MODE) {
    railTitle(heavy, g.direct ? "Direct steering" : "Assisted steering", 347, 630, 36, -.6f, CW_WHITE);
    railTitle(sans, g.direct ? "Lean into bends." : "Follow the red rider.", 347, 688, 29, 0, MIST);
    keyLine(g.direct ? "{brake}  Turn assist on" : "{brake}  Turn assist off", 347, 730, 29, MIST);
    int bestTime = trailFastest;
    if (bestTime)
      snprintf(text, sizeof text, "BEST   %d:%05.2f", bestTime / 3600, bestTime % 3600 / 60.f);
    else
      snprintf(text, sizeof text, "OPEN TRAIL");
    int streak = trailBest;
    railTitle(heavy, text, 347, streak ? 793 : 809, 30, 1.3f, AQUA);
    if (streak) {
      snprintf(text, sizeof text, "STREAK    %d", streak);
      railTitle(heavy, text, 347, 845, 29, 1, APRICOT);
    }
    return;
  }
  int value = mode == CUP_MODE ? roundBest : best[recordIndex(k, mode)];
  const char *tag[] = {"Head to head", "Trick run", "Follow the leader", "Four riders"};
  railTitle(heavy, g.copycat ? "Copycat" : tag[mode], 347, 630, 37, -.6f, CW_WHITE);
  if (mode == CUP_MODE) {
    keyLine("Hold  {down}  to draft.", 347, 688, 29, MIST);
    railTitle(sans, "Auto jump at speed.", 347, 730, 29, 0, MIST);
    if (value)
      snprintf(text, sizeof text, "%s    %.2f s", places[cupPlace(k, value) - 1], value / 60.f);
    else
      snprintf(text, sizeof text, "10   6   3   1    PTS");
  } else if (g.copycat) {
    railTitle(sans, "Copy the red rider.", 347, 688, 29, 0, MIST);
    railTitle(sans, "Auto jump at speed.", 347, 730, 29, 0, MIST);
    int count = records->copy[k] >> 8;
    if (count)
      snprintf(text, sizeof text, "BEST   %d / %d    +%d", count, copyTotal(k), records->copy[k] & 255);
    else
      snprintf(text, sizeof text, "%d   TRICKS", copyTotal(k));
  } else if (mode == FLOW_MODE) {
    railTitle(sans, "Auto jump at speed.", 347, 688, 29, 0, MIST);
    railTitle(sans, "Centre each gate.", 347, 730, 29, 0, MIST);
    if (value)
      snprintf(text, sizeof text, "BEST   %d / %d", value, length(k) / 45 - 1);
    else
      snprintf(text, sizeof text, "FIRST RIDE");
  } else if (mode == FREERIDE_MODE) {
    railTitle(sans, "Link tricks within", 347, 688, 29, 0, MIST);
    railTitle(sans, "four seconds.", 347, 730, 29, 0, MIST);
    if (value)
      snprintf(text, sizeof text, "BEST   %d", value);
    else
      snprintf(text, sizeof text, "GOLD   %d", 900 * (length(k) / 45));
  } else {
    railTitle(sans, "Beat the red jersey.", 347, 688, 29, 0, MIST);
    railTitle(sans, "Time your jumps.", 347, 730, 29, 0, MIST);
    if (value)
      snprintf(text, sizeof text, "BEST   %.2f s", value / 60.f);
    else
      snprintf(text, sizeof text, "%d   GATES", length(k) / 45 - 1);
  }
  railTitle(heavy, text, 347, 809, 30, 1.3f, AQUA);
}
static void routePanel(void) {
  const int k = g.route;
  skyBand(1006, 1300, 0, 1080, C(0x08192500), C(0x081925de));
  skyBand(1300, 1920, 0, 1080, C(0x081925de), C(0x05111efa));
  cw_xform2d column = cw_xform2d_identity();
  column.tx = 1168;
  cw_r2d_set_transform(&column);
  wordmark(88, 93);
  char which[56];
  snprintf(which, sizeof which, "{left|right}   Route    %02d / %02d", k + 1, ROUTES);
  keyLine(which, 89, 185, 30, MIST);
  cw_text_style title = {.size = 87, .letter_spacing = -2.4f};
  float fit = fminf(1, 580 / cw_font_measure(heavy, name[k], &title).width);
  railTitle(heavy, name[k], 83, 257, 87 * fit, -2.4f * fit, CW_WHITE);
  profileMap(k, 96, 327, 556, 68);
  trailStats(k);
  cw_r2d_line(V(87, 531), V(664, 531), 1.7f, C(0x90b5cb69));
  modeList(k);
  startButton();
  if (g.trail)
    keyLine(k == CROWNLINE ? "{jump}  Guide / Light / Big Air" : "{jump}  Guide & Big Air", 384, 958,
            k == CROWNLINE ? 23 : 27, CW_WHITE);
  else
    keyLine("{jump}   Guide", 433, 958, 32, CW_WHITE);
  cw_r2d_set_transform(NULL);
  if (g.sprint)
    sprintCard(k);
  if (mode == CUP_MODE && series.rounds)
    cupTable(272, 201);
  box(460, 956, 784, 82, C(0x061522e4));
  const char *cam[] = {"{camera}  Helmet", "{camera}  Shoulder", "{camera}  Chase"};
  prompt(cam[cameraMode], 211, 937, 30);
  prompt(hideDisplay ? "{display}  HUD off" : "{display}  HUD on", 485, 937, 30);
  prompt("{back}  Title", 724, 937, 30);
  if (mode == TRAIL_MODE) {
    sweepCard();
    int rank = jerseyRank(records, k, g.direct);
    char text[56];
    int won = 0;
    for (int j = 0; j < ROUTES; j++)
      won += jerseyRank(records, j, g.direct) > 0;
    snprintf(text, sizeof text, "%d / %d", won, ROUTES);
    box(331, 793, 526, 196, C(0x061522dc));
    railTitle(heavy,
              rank == 2 ? "GOLD JERSEY"
              : rank    ? "RED JERSEY"
                        : "BREAKAWAY",
              98, 737, 30, 1, rank == 2 ? C(0xffcb55ff) : CW_WHITE);
    railTitle(heavy, text, 473, 737, 29, 1, AQUA);
    if (bestTransfer) {
      keyLine("{up}   Breakaway", 98, 782, 26, CW_WHITE);
      snprintf(text, sizeof text, "TRANSFER  %.2f m", .01f * bestTransfer);
      railTitle(heavy, text, 346, 795, 22, .2f, AQUA);
    } else
      keyLine("{up}   Race the red jersey", 98, 782, 28, CW_WHITE);
    if (bestEdge) {
      snprintf(text, sizeof text, "EDGE  %.1f m", .1f * bestEdge);
      railTitle(heavy, text, 98, 842, 22, .2f, AQUA);
      if (bestBalance) {
        snprintf(text, sizeof text, "MANUAL  %.1f m", .1f * bestBalance);
        railTitle(heavy, text, 243, 842, 22, .2f, AQUA);
      }
      if (bestSlide) {
        snprintf(text, sizeof text, "SLIDES  %.1f m", .1f * bestSlide);
        railTitle(heavy, text, 416, 842, 22, .2f, AQUA);
      }
    } else if (bestSlide) {
      if (bestBalance)
        snprintf(text, sizeof text, "BEST    MANUAL  %.1f m     SLIDES  %.1f m", .1f * bestBalance,
                 .1f * bestSlide);
      else
        snprintf(text, sizeof text, "BEST SLIDES    %.1f m", .1f * bestSlide);
      railTitle(heavy, text, 98, 842, bestBalance ? 23 : 28, .4f, AQUA);
    } else if (bestBalance) {
      snprintf(text, sizeof text, "BEST MANUAL    %.1f m", .1f * bestBalance);
      railTitle(heavy, text, 98, 842, 28, .61f, AQUA);
    } else
      keyLine("Tuck {down} at the edge for 3 m. Turn in.", 98, 842, 24, MIST);
  }
  if (mode == FLOW_MODE) {
    if (g.copycat) {
      box(358, 274, 578, 398, C(0x051421ea));
      railTitle(heavy, "COPYCAT", 109, 127, 37, 2, CW_WHITE);
      railTitle(sans, "Wait for takeoff, then match the trick.", 109, 181, 26, 0, MIST);
      keyLine("{jump}   Spin", 109, 250, 32, CW_WHITE);
      keyLine("{brake} + {left|right}   Whip", 109, 304, 32, CW_WHITE);
      keyLine("{up} + {jump}   Backflip", 109, 358, 32, CW_WHITE);
      keyLine("Tap {down} as you drop for a bonus.", 109, 422, 27, AQUA);
    }
    box(252, 863, 368, 73, C(0x061522e4));
    prompt(g.copycat ? "{brake}  Gate run" : "{brake}  Try Copycat", 252, 846, 29);
  }
  if (mode == RACE_MODE && ghostAvailable) {
    box(217, 863, 298, 73, C(0x061522e4));
    prompt(ghostEnabled ? "{brake}  Ghost on" : "{brake}  Ghost off", 217, 846, 29);
  }
}
static void ridingGuide(void) {
  skyBand(0, 1920, 0, 1080, C(0x030f19dc), C(0x03101cd6));
  box(960, 535, 1640, 854, C(0x071623ef));
  wordmark(210, 191);
  if (g.route == CROWNLINE)
    keyLine(lateLight ? "{left|right}    Switch to midday" : "{left|right}    Switch to evening", 637, 190,
            30, AQUA);
  if (g.route == CROWNLINE && g.trail) {
    railTitle(heavy, "Riding guide", 1211, 162, 50, -1, CW_WHITE);
    keyLine(helmetFlips ? "{up}  Helmet flips   /   Ride along" : "{up}  Helmet flips   /   Side view", 1212,
            220, 28, AQUA);
  } else
    railTitle(heavy, "Riding guide", 1210, 190, 56, -1, CW_WHITE);
  cw_r2d_line(V(211, 267), V(1707, 267), 2, C(0x72919e88));
  const char *left[] = {"{pedal}   Pedal",
                        "{left|right}   Steer",
                        "{brake}   Brake",
                        "{jump}   Jump at the lip",
                        "{down}   Tuck behind a rival",
                        "{camera}   Change view",
                        "{display}   Toggle HUD",
                        "Hold {display}  Replay    {display} + {camera}  Highlight"};
  const char *right[] = {"{jump}   Tap again in the air to spin",
                         "{brake} + {left|right}   Drift on dirt",
                         "{brake} + {left|right}   Whip in the air",
                         "{down}   Tap just before landing to pump",
                         "{up}   Hold for a manual",
                         "Hold {up} + tap {jump}   Backflip while rising",
                         "Release {up} in the green to land",
                         "Hold {brake} after a crash to rewind"};
  const char *descent[] = {
      "{look_left|look_right}   Look across the trail", "Release the stick to follow the wheel rut.",
      "{brake} + {left|right}   Whip in the air",       "Brake before a bend or hold to stop.",
      "Link pumps or whips to build a streak.",         "Let go to straighten before landing.",
      "Tap {down} as you land to pump the bike.",       "Hold {brake} after a fall to rewind."};
  if (g.trail) {
    if (g.direct)
      descent[1] = "Lean into bends. Orange marks the drop.";
    left[3] = "{jump}   Tap to hop. Hold for a manual.";
    left[4] = "{down}  or  {tuck}   Tuck. Release off the bank.";
    descent[0] = "Tuck on bank. Turn out + {jump} to cross.";
    descent[5] = "{brake} + {jump}   Zoom in when stopped";
    descent[2] = "{up}   Start Breakaway on dirt";
    descent[3] = "{brake} + {left|right}   Slide on dirt. Whip in air.";
    descent[4] = "Hold {up} in air. Release in green.";
  }
  railTitle(heavy, "Ride", 213, 335, 45, 0, APRICOT);
  railTitle(heavy, g.trail ? "Trail technique" : "Tricks & replay", 888, 335, 45, 0, APRICOT);
  if (g.trail && g.route == CROWNLINE) {
    if (bestSkim) {
      char mark[42];
      snprintf(mark, sizeof mark, "BEST SKIM    %.1f km/h", .1f * bestSkim);
      railTitle(heavy, mark, 1334, 338, 26, .5f, AQUA);
    } else
      keyLine("Hold {jump} to skim the stream", 1298, 337, 25, AQUA);
  }
  for (int j = 0; j < 8; j++) {
    keyLine(left[j], 211, 404 + 55 * j, 32, CW_WHITE);
    keyLine(g.trail ? descent[j] : right[j], 886, 404 + 55 * j, 32, CW_WHITE);
  }
  cw_r2d_line(V(211, 843), V(1707, 843), 2, C(0x72919e88));
  keyLine("{back}   Return", 211, 901, 31, CW_WHITE);
  if (g.trail && (bestSweep >= 3 || hasSolar() || hasVolt())) {
    char switcher[48];
    snprintf(switcher, sizeof switcher, "{camera}   Frame   %s", frameName(g.paint));
    keyLine(switcher, 451, 901, 31, CW_WHITE);
    unsigned tint[] = {0xf89149ff, 0,          0,          0xd6dddfff, 0x3dbeffff,
                       0x31df9aff, 0xeb4d97ff, 0xff7739ff, 0xcbff12ff};
    skyBand(778, 838, 888, 915, C(tint[g.paint]),
            C(g.paint == VOLT    ? 0x17eeeeff
              : g.paint == SOLAR ? 0xffec91ff
              : g.paint == 6     ? 0x4dfbffff
                                 : tint[g.paint]));
  }
  if (g.trail)
    keyLine("{brake}    Big Air     /     28 jump challenges", 889, 901, 31, AQUA);
  else
    railTitle(sans, "Flow, Cup and Sprint jump automatically at speed.", 889, 899, 30, 0, AQUA);
}
