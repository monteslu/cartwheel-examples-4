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
static void skyBand(float x1, float x2, float y1, float y2, cw_color a, cw_color b) {
  const cw_vertex2d v[] = {
      {V(x1, y1), V(0, 0), a}, {V(x2, y1), V(0, 0), b}, {V(x2, y2), V(0, 0), b}, {V(x1, y2), V(0, 0), a}};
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
// The shell retains its actual menu (including pointer hit boxes).
// Draw the type above it so the wordmark stays clean at browser size.
static void titleMark(void) {
  for (int i = 0; i < 3; ++i) {
    float x = 917 + 32 * i;
    cw_r2d_line(V(x, 180), V(x + 33, 112), 18,
                i == 0   ? C(0xff531bff)
                : i == 1 ? C(0xff7d2bff)
                         : C(0xffad55ff));
  }
  label(heavy, "SKYBREAK", 960, 278, 171, -6, CW_WHITE);
  label(sans, "DOWNHILL RACING", 962, 405, 35, 10, C(0xf2f9ffff));
}
static void demoBanner(void) {
  skyBand(0, 735, 871, 1080, C(0x03131fe8), C(0x05131d00));
  skyBand(1485, 1920, 871, 1080, C(0x03131f00), C(0x05131de8));
  wordmark(79, 949);
  railTitle(sans, name[g.route], 145, 1010, 29, 1, CW_WHITE);
  railTitle(heavy, g.cup ? "CUP DEMO" : "DEMO", 382, 1010, 27, 1, AQUA);
  cw_prompt_text(heavy, "{ui_accept}  Play", 0, V(1722, 936), 50, CW_WHITE, CW_ALIGN_CENTER);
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
  for (int i = 1; i * 45 < end; i++) {
    if (!gap(routeId, i))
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
  for (int i = 1; i * 45 < length(k); i++)
    count += gap(k, i) > 0;
  const char *title[] = {"COURSE", "DROP", "JUMPS"};
  float column[] = {89, 330, 554};
  int val[] = {(int)roundf(wheelDistance(length(k))), (int)roundf(elevation(k, 0) - elevation(k, length(k))),
               count};
  for (int i = 0; i < 3; i++) {
    railTitle(sans, title[i], column[i], 433, 23, 3, i == 2 ? APRICOT : MIST);
    snprintf(text, sizeof text, "%d%s", val[i], i == 2 ? "" : " m");
    railTitle(heavy, text, column[i], 480, 41, 0, CW_WHITE);
  }
}
static void modeList(int k) {
  const char *choice[] = {"Race", "Freeride", "Flow", "Cup"};
  const int order[] = {FLOW_MODE, RACE_MODE, FREERIDE_MODE, CUP_MODE};
  keyLine("{up|down}   Mode", 89, 567, 30, MIST);
  for (int j = 0; j < 4; j++) {
    int item = order[j];
    float y = 635 + 61 * j;
    bool selected = mode == item;
    if (selected) {
      skyBand(86, 307, y - 27, y + 28, C(0xff6929ff), C(0xff8737ff));
      cw_r2d_line(V(80, y - 27), V(80, y + 28), 3, CW_WHITE);
    }
    railTitle(heavy, choice[item], 101, y, 37, 0, selected ? C(0x081524ff) : MIST);
  }
  char text[80] = {0};
  int value = mode == CUP_MODE ? roundBest : best[recordIndex(k, mode)];
  const char *tag[] = {"Head to head", "Trick run", "Follow the leader", "Four riders"};
  railTitle(heavy, tag[mode], 347, 630, 37, -.6f, CW_WHITE);
  if (mode == CUP_MODE) {
    keyLine("Hold  {down}  to draft.", 347, 688, 29, MIST);
    railTitle(sans, "Auto jump at speed.", 347, 730, 29, 0, MIST);
    if (value)
      snprintf(text, sizeof text, "%s    %.2f s", places[cupPlace(k, value) - 1], value / 60.f);
    else
      snprintf(text, sizeof text, "10   6   3   1    PTS");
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
  keyLine("{jump}   Guide", 433, 958, 32, CW_WHITE);
  cw_r2d_set_transform(NULL);
  if (mode == CUP_MODE && series.rounds)
    cupTable(272, 201);
  box(460, 956, 784, 82, C(0x061522e4));
  const char *cam[] = {"{camera}  Helmet", "{camera}  Shoulder", "{camera}  Chase"};
  prompt(cam[cameraMode], 211, 937, 30);
  prompt(hideDisplay ? "{display}  HUD off" : "{display}  HUD on", 485, 937, 30);
  prompt("{back}  Title", 724, 937, 30);
  if (mode == RACE_MODE && ghostAvailable) {
    box(217, 863, 298, 73, C(0x061522e4));
    prompt(ghostEnabled ? "{brake}  Ghost on" : "{brake}  Ghost off", 217, 846, 29);
  }
}
static void ridingGuide(void) {
  skyBand(0, 1920, 0, 1080, C(0x030f19dc), C(0x03101cd6));
  box(960, 535, 1640, 854, C(0x071623ef));
  wordmark(210, 191);
  railTitle(heavy, "Riding guide", 1210, 190, 56, -1, CW_WHITE);
  cw_r2d_line(V(211, 267), V(1707, 267), 2, C(0x72919e88));
  const char *left[] = {"{pedal}   Pedal",          "{left|right}   Steer",         "{brake}   Brake",
                        "{jump}   Jump at the lip", "{down}   Tuck behind a rival", "{camera}   Change view",
                        "{display}   Toggle HUD"};
  const char *right[] = {"{jump}   Tap again in the air to spin",
                         "{brake} + {left|right}   Drift on dirt",
                         "{brake} + {left|right}   Whip in the air",
                         "{down}   Tap just before landing to pump",
                         "{up}   Hold for a manual",
                         "Hold {display}   Watch your replay",
                         "Hold {brake} after a crash to rewind"};
  railTitle(heavy, "Ride", 213, 335, 45, 0, APRICOT);
  railTitle(heavy, "Tricks & replay", 888, 335, 45, 0, APRICOT);
  for (int j = 0; j < 7; j++) {
    keyLine(left[j], 211, 410 + 63 * j, 32, CW_WHITE);
    keyLine(right[j], 886, 410 + 63 * j, 32, CW_WHITE);
  }
  cw_r2d_line(V(211, 843), V(1707, 843), 2, C(0x72919e88));
  keyLine("{back}   Return", 211, 901, 31, CW_WHITE);
  railTitle(sans, "Flow and Cup jump automatically at speed.", 889, 899, 30, 0, AQUA);
}
