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
#include "ride.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define C cw_hex
#define V cw_v2
#include <stdlib.h>
static Ride g;
enum { HELMET, SHOULDER, CHASE, VIEWS };
static int cameraMode;
#include "world.inc"
static cw_voice trail;
static cw_texture bars;
static cw_font heavy, sans;
static cw_action button[7];
static int *best;
static const char *name[] = {"Cloudspire", "The Narrows",   "Saint Vertigo",
                             "Tidefall",   "Red Cathedral", "Icefall"};
#define ORANGE C(0xff570aff)
#define INK C(0x081523db)
static void sprite(cw_texture tex, float x, float y, float w, float h, float rot, cw_color c) {
  cw_r2d_sprite(&(cw_sprite){
      .texture = tex, .pos = {x, y}, .size = {w, h}, .rotation = rot, .pivot = {.5f, .5f}, .color = c});
}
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
static void box(float x, float y, float w, float h, cw_color color) {
  cw_r2d_round_rect(cw_rect_make(x - w / 2, y - h / 2, w, h), 4, 6, color);
}
static float roadSpeed(void) {
  // Simulation progress is horizontal. Include the vertical descent in
  // the speedometer and air rush, smoothing over the length of the bike.
  float grade = (elevation(g.route, g.s - 1) - elevation(g.route, g.s + 1)) * .5f;
  return hypotf(g.speed * sqrtf(1 + grade * grade), g.slide);
}
static void draw(void *u, double dt) {
  (void)u;
  (void)dt;
  view();
  cw_r2d_begin(&(cw_r2d_pass_desc){.clear = false});
  if (cameraMode == HELMET) {
    float whip = g.spin * sinf(3.141593f * turnProgress((g.tick - g.spinStart) / 21.f));
    float beam = cloudCover(player->position);
    cw_color tint = cw_rgba(.48f + .52f * beam, .57f + .43f * beam, .73f + .27f * beam, 1);
    sprite(bars, 960 + 28 * g.lean + 115 * whip,
           887 - 34 * g.height + (bankCrash() ? 0 : g.fallTicks * 6) + 340 * g.compression, 2130, 1030,
           .075f * g.lean + .29f * whip, tint);
  }
  char str[96];
  int k = g.route;
  if (g.phase == SELECT) {
    box(1660, 396, 410, 72, INK);
    prompt(cameraMode == HELMET     ? "{camera}  Helmet"
           : cameraMode == SHOULDER ? "{camera}  Shoulder"
                                    : "{camera}  Chase",
           1660, 378, 31);
    box(367, 419, 628, 305, INK);
    box(60, 419, 14, 305, ORANGE);
    label(heavy, "SKYBREAK", 367, 338, 105, -4, CW_WHITE);
    label(heavy, "DOWNHILL    /    MTB", 367, 420, 26, 6, C(0xff8f3aff));
    snprintf(str, sizeof str, "%d / %d    %s    %d m", k + 1, ROUTES, name[k], length(k));
    label(heavy, str, 367, 481, 37, 0, CW_WHITE);
    prompt("{left} {right}  Route      {pedal}  Ride", 367, 533, 31);
    snprintf(str, sizeof str, "%d m  VERTICAL DROP", (int)roundf(elevation(k, 0) - elevation(k, length(k))));
    box(1660, 306, 410, 78, INK);
    label(heavy, str, 1660, 306, 32, 1, CW_WHITE);
    if (best[k]) {
      snprintf(str, sizeof str, "BEST    %.2f s", best[k] / 60.f);
      label(heavy, str, 367, 608, 32, 1, CW_WHITE);
    }
    box(960, 1017, 1200, 72, INK);
    prompt("{pedal}  Hold to pedal       {brake}  Brake       {jump}  Jump     /     Tap again to spin", 960,
           1017, 30);
  } else if (g.phase == RACING) {
    box(173, 99, 244, 108, INK);
    snprintf(str, sizeof str, "%02d", (int)(roadSpeed() * 3.6f));
    label(heavy, str, 127, 96, roadSpeed() > 27.77f ? 61 : 81, -2, CW_WHITE);
    label(heavy, "KM/H", 234, 110, 27, 0, C(0xff8a37ff));
    box(1700, 99, 352, 108, INK);
    snprintf(str, sizeof str, "%.1f s   /   %d m", g.tick / 60.f,
             (int)ceilf(elevation(k, g.s) - elevation(k, length(k))));
    label(heavy, str, 1700, 75, 29, 0, CW_WHITE);
    label(heavy, "DROP REMAINING", 1700, 174, 22, 2, CW_WHITE);
    snprintf(str, sizeof str, "%s   %.1f m", g.s > g.rival ? "LEAD" : "CHASE", fabsf(g.s - g.rival));
    label(heavy, str, 1700, 121, 29, 1, C(0xffbf64ff));
    box(960, 60, 490, 9, INK);
    float progress = 490 * g.s / length(k);
    if (progress > 1)
      box(715 + progress / 2, 60, progress, 9, ORANGE);
    box(715 + 490 * g.rival / length(k), 60, 6, 21, CW_WHITE);
    float half = gap(k, g.marker), distance = 45 * g.marker - g.s;
    if (half && distance < 34 && g.height == 0) {
      // The hop lasts 42 ticks. Signal only when it can reach the far lip.
      bool clear = distance + half < g.speed * .66f;
      bool slow = g.speed * .66f < half * 2 + .7f;
      box(960, 157, 422, 80, clear ? C(0xc22614ef) : INK);
      if (clear)
        prompt("{jump}  JUMP NOW", 960, 138, 38);
      else if (slow)
        prompt("{pedal}  MORE SPEED", 960, 140, 34);
      else {
        snprintf(str, sizeof str, "GAP IN   %.1f s", (distance - half) / g.speed);
        label(heavy, str, 960, 157, 36, 1, C(0xffbc58ff));
      }
    } else if (g.landing) {
      box(960, 157, 422, 80, INK);
      label(heavy, "360   /   BOOST", 960, 157, 39, 1, C(0x94ffceff));
    } else if (g.spin) {
      label(heavy, "360", 960, 157, 45, 1, CW_WHITE);
    } else if (g.notice) {
      snprintf(str, sizeof str, "%s    x%d",
               g.result == 2 ? "AIR BOOST"
               : g.result    ? "BOOST"
                             : "MISSED",
               g.chain);
      label(heavy, str, 960, 162, 45, 1, CW_WHITE);
    }
  } else if (g.phase != FALL || bankCrash() || g.fallTicks >= 64) {
    box(960, 471, 780, 302, INK);
    label(heavy,
          g.phase == FIRST  ? "FIRST PLACE"
          : g.phase == FALL ? (g.missedGap   ? "MISSED THE GAP"
                               : bankCrash() ? "HIT THE BANK"
                                             : "OFF THE RIDGE")
                            : "RIVAL WINS",
          960, 395, 78, -2, CW_WHITE);
    snprintf(str, sizeof str, "%s    /    %.2f s    /    %d gates", name[k], g.tick / 60.f, g.gates);
    label(heavy, str, 960, 484, 36, 0, C(0xffaf57ff));
    prompt("{pedal}  Retry         {back}  Routes", 960, 565, 36);
  }
  cw_r2d_end();
  cw_shell_draw();
}
static void begin(int players, void *u) {
  (void)players;
  (void)u;
  reset(&g, g.route, false);
}
static void menu(cw_shell_screen s, void *u) {
  (void)u;
  if (s == CW_SHELL_TITLE)
    cw_shell_start(1);
}
static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  bool active = cw_shell_update();
  float rush = fminf(1, roadSpeed() / 43);
  cw_voice_set_pitch(trail, .64f + rush * .77f);
  cw_voice_set_volume(trail, active && g.phase == RACING ? (.21f + rush * .72f) * (1 - g.height * .61f)
                             : active && g.phase == FALL ? .6f * (1 - g.fallTicks / 72.f)
                                                         : 0);
  if (!active)
    return;
  if (g.phase == FALL && g.fallTicks < 72)
    g.fallTicks++;
  bool tap[7], held[7];
  for (int i = 0; i < 7; i++) {
    tap[i] = cw_action_just_pressed(0, button[i]);
    held[i] = cw_action_pressed(0, button[i]);
  }
  if (tap[6])
    cameraMode = (cameraMode + 1) % VIEWS;
  if (tap[5])
    reset(&g, g.route, false);
  else if (g.phase != RACING) {
    if (g.phase == SELECT && (tap[0] || tap[1]))
      reset(&g, (g.route + ROUTES + tap[1] - tap[0]) % ROUTES, false);
    if (tap[2])
      reset(&g, g.route, true);
  } else {
    float height = g.height;
    float axis = cw_action_raw_strength(0, button[1]) - cw_action_raw_strength(0, button[0]);
    // Ease into corrections near centre. Digital input still gives full lock.
    float travel = fmaxf(0, (fabsf(axis) - .12f) / .88f);
    float steer = copysignf(travel * (.56f + .44f * travel), axis);
    advance(&g, steer, held[2], held[3], tap[4]);
    recordTrail(held[3], height > 0 && !g.height);
    if (height > 0 && !g.height && g.phase == RACING)
      cw_input_rumble(0, g.landing ? .48f : .25f, .18f, 95);
    if (g.phase == FIRST && (!best[g.route] || g.tick < best[g.route])) {
      best[g.route] = g.tick;
      cw_shell_save_commit();
    }
  }
}
static void init(void *u) {
  cw_project_load_input();
  cw_quality_full_resolution(true);
  (void)u;
  const char *keys[] = {"left", "right", "pedal", "brake", "jump", "back", "camera"};
  for (int i = 0; i < 7; i++)
    button[i] = cw_action_find(keys[i]);
  heavy = cw_font_load("fonts/Lato-BlackItalic.ttf", &(cw_font_desc){.sdf_padding = 8});
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){.title = "Skybreak",
                                 .max_players = 1,
                                 .shared_screen = true,
                                 .prompts_setting = true,
                                 .game_save_size = ROUTES * sizeof(int),
                                 .game_save_version = 3,
                                 .start = begin,
                                 .menu_update = menu,
                                 .font = heavy,
                                 .accent = ORANGE});
  trail = cw_audio_play(cw_sound_load("trail.wav", NULL), &(cw_play_desc){.loop = true, .volume = .001f});
  best = cw_shell_game_save();
  bars = cw_texture_load("bars.png", NULL);
  cw_debug_f32("game.x", &g.x);
  cw_debug_f32("game.lean", &g.lean);
  cw_debug_f32("game.fork", &g.compression);
  cw_debug_i32("game.camera", &cameraMode);
  cw_debug_i32("game.tricks", &g.tricks);
  cw_debug_i32("game.spin", &g.spin);
  cw_debug_i32("game.phase", &g.phase);
  cw_debug_i32("game.tick", &g.tick);
  cw_debug_i32("game.route", &g.route);
  cw_debug_i32("game.cleared", &g.cleared);
  cw_debug_i32("game.missed", &g.missedGap);
  cw_debug_i32("game.gates", &g.gates);
}
cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
  static cw_app_desc a = {.title = "Skybreak",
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
