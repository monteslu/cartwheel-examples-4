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
#include <stdio.h>
#include <string.h>
#define C cw_hex
#define V cw_v2
#include <stdlib.h>
static Race g;
#include "world.inc"
static cw_voice wheels;
static cw_font heavy, sans;
static cw_action buttons[5];
static int *best;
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
static void box(float x, float y, float w, float h, cw_color color) {
  cw_r2d_round_rect(cw_rect_make(x - w / 2, y - h / 2, w, h), 4, 6, color);
}
static void draw(void *u, double dt) {
  (void)u;
  (void)dt;
  view();
  cw_r2d_begin(&(cw_r2d_pass_desc){.clear = false});
  char text[100];
  if (g.phase == TITLE) {
    box(407, 224, 712, 343, INK);
    box(59, 224, 16, 343, ORANGE);
    label(heavy, "FORESHORE", 407, 141, 110, -4, CW_WHITE);
    label(heavy, "CORSA   /   1.12 KM", 407, 225, 31, 6, ORANGE);
    label(sans, "Beat the blue rider to the harbour", 407, 280, 33, 0, CW_WHITE);
    prompt("{tuck}   Race", 407, 343, 34);
    box(960, 1001, 1050, 80, INK);
    prompt("{left} {right}  Carve       {tuck}  Hold to tuck       {slide}  Slide into a turn", 960, 979, 32);
  } else if (g.phase == RIDING) {
    box(182, 113, 263, 129, INK);
    snprintf(text, sizeof text, "%02d", (int)(g.speed * 3.6f));
    label(heavy, text, 137, 108, 91, -3, CW_WHITE);
    label(heavy, "KM/H", 248, 124, 28, 0, ORANGE);
    box(1694, 113, 333, 129, INK);
    snprintf(text, sizeof text, "%d m left", (int)(FINISH - g.s));
    label(heavy, text, 1694, 86, 39, 0, CW_WHITE);
    snprintf(text, sizeof text, "%s %.1f m", g.s > g.rival ? "Lead" : "Chase", fabsf(g.s - g.rival));
    label(heavy, text, 1694, 140, 29, 1, C(0xffbb81ff));
    box(960, 68, 644, 10, INK);
    box(640 + 640 * g.rival / FINISH, 68, 17, 29, C(0x41deffff));
    box(640 + 640 * g.s / FINISH, 68, 17, 29, ORANGE);
    float turn = curve(g.s + g.speed * 1.15f);
    if (fabsf(turn) * g.speed * g.speed > 8.6f) {
      box(960, 144, 344, 66, INK);
      label(heavy, turn > 0 ? "SLIDE RIGHT" : "SLIDE LEFT", 960, 142, 33, 3, C(0xffc794ff));
    }
  } else {
    const char *result[] = {"", "", "FIRST HOME", "OUTPACED", "OFF ROAD", "COLLISION"};
    box(960, 436, 832, 343, INK);
    label(heavy, result[g.phase], 960, 355, 94, -3, CW_WHITE);
    snprintf(text, sizeof text, "%.2f s    /    %d m    /    %d near passes", g.ticks / 60.f, (int)g.s,
             g.passes);
    label(heavy, text, 960, 448, 34, 0, C(0xffbe90ff));
    prompt("{tuck}   Retry         {back}   Title", 960, 522, 36);
  }
  if (*best && g.phase != RIDING) {
    snprintf(text, sizeof text, "Best   %.2f s", *best / 60.f);
    box(1690, 93, 324, 81, INK);
    label(heavy, text, 1690, 93, 36, 0, CW_WHITE);
  }
  cw_r2d_end();
  cw_shell_draw();
}
static void begin(int players, void *u) {
  (void)players;
  (void)u;
  start(&g);
  g.phase = TITLE;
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
  cw_voice_set_volume(wheels, active && g.phase == RIDING ? .32f + g.slide * .40f : 0);
  cw_voice_set_pitch(wheels, .35f + .04f * g.speed + g.slide * .6f);
  if (!active)
    return;
  if (cw_action_just_pressed(0, buttons[4]))
    begin(1, NULL);
  else if (g.phase != RIDING) {
    if (cw_action_just_pressed(0, buttons[2]))
      start(&g);
  } else {
    ride(&g, cw_action_pressed(0, buttons[1]) - cw_action_pressed(0, buttons[0]),
         cw_action_pressed(0, buttons[2]), cw_action_pressed(0, buttons[3]));
    if (g.phase == WON && (!*best || g.ticks < *best)) {
      *best = g.ticks;
      cw_shell_save_commit();
    }
    if (g.phase == TRAFFIC || g.phase == SHOULDER)
      cw_input_rumble(0, .71f, .40f, 260);
  }
}
static void init(void *u) {
  (void)u;
  cw_project_load_input();
  cw_quality_full_resolution(true);
  const char *actions[] = {"left", "right", "tuck", "slide", "back"};
  for (int i = 0; i < 5; i++)
    buttons[i] = cw_action_find(actions[i]);
  heavy = cw_font_load("fonts/Lato-BlackItalic.ttf", &(cw_font_desc){.sdf_padding = 8});
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){.title = "Foreshore",
                                 .max_players = 1,
                                 .shared_screen = true,
                                 .prompts_setting = true,
                                 .game_save_size = sizeof(int),
                                 .game_save_version = 1,
                                 .start = begin,
                                 .menu_update = menu,
                                 .font = heavy,
                                 .accent = ORANGE});
  best = cw_shell_game_save();
  wheels = cw_audio_play(cw_sound_load("wheels.wav", NULL), &(cw_play_desc){.loop = true, .volume = .001f});
  cw_debug_i32("game.phase", &g.phase);
  cw_debug_i32("game.ticks", &g.ticks);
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
