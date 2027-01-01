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
static Race g, attract;
static int chosen, camera, titleTicks, lensNotice;
typedef struct {
  // A version 1 save already stores the Open record in the first int.
  int best[CLASSES], score[CLASSES], wins[CLASSES];
} Records;
static Records *book;
#include "world.inc"
#include "coastal_audio.inc"
static cw_font heavy, sans;
static cw_action buttons[6];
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
#include "presentation.inc"

static void resetDemo(void) {
  start(&attract);
  titleTicks = 0;
  for (int k = 0; k < 253; k++)
    exhibition(&attract);
}
static void begin(int players, void *u) {
  (void)players;
  (void)u;
  raceClass(&g, chosen);
  g.phase = TITLE;
  lensNotice = 0;
  resetDemo();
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
  foley(active);
  if (!active)
    return;
  if (cw_action_just_pressed(0, buttons[4])) {
    begin(1, NULL);
    return;
  }
  if (g.phase == TITLE) {
    int dir = cw_action_just_pressed(0, buttons[1]) - cw_action_just_pressed(0, buttons[0]);
    chosen = (chosen + dir + CLASSES) % CLASSES;
    if ((++titleTicks & 1) == 0)
      exhibition(&attract);
    if (attract.phase != RIDING)
      resetDemo();
  }
  if (g.phase != RIDING) {
    if (cw_action_just_pressed(0, buttons[2])) {
      lensNotice = 0;
      raceClass(&g, chosen);
    }
    return;
  }
  if (lensNotice)
    lensNotice--;
  if (cw_action_just_pressed(0, buttons[5])) {
    camera = (camera + 1) % 3;
    lensNotice = 64;
  }
  ride(&g, cw_input_axis(0, buttons[0], buttons[1]), cw_action_pressed(0, buttons[2]),
       cw_action_pressed(0, buttons[3]));
  if (g.ticks == 13 || g.ticks == 29)
    impact(KICK, .42f, g.ticks == 13 ? 1.03f : .88f);
  if (g.notice == 75 && g.event == EXIT)
    impact(SNAP, .329f, 1.07f);
  if (g.phase == SHOULDER || g.phase == TRAFFIC)
    impact(HIT, .581f, .94f);
  if (g.phase == WON) {
    int k = g.mode;
    if (!book->best[k] || g.ticks < book->best[k])
      book->best[k] = g.ticks;
    if (book->score[k] < g.points)
      book->score[k] = g.points;
    book->wins[k]++;
    cw_shell_save_commit();
    cw_input_rumble(0, .31f, .48f, 191);
  } else if (g.phase == TRAFFIC || g.phase == SHOULDER)
    cw_input_rumble(0, .71f, .4f, 260);
  else if (g.notice == 75)
    cw_input_rumble(0, .25f, .48f, 93);
  else if (g.drift == 12)
    cw_input_rumble(0, .154f, .284f, 71);
  else if (g.penalty > .34f && g.ticks % 9 == 0)
    cw_input_rumble(0, .396f, .11f, 92);
}
static void init(void *u) {
  (void)u;
  cw_project_load_input();
  cw_quality_full_resolution(true);
  const char *actions[] = {"left", "right", "tuck", "slide", "back", "camera"};
  for (int i = 0; i < 6; i++)
    buttons[i] = cw_action_find(actions[i]);
  heavy = cw_font_load("fonts/Lato-BlackItalic.ttf", &(cw_font_desc){.sdf_padding = 8});
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){.title = "Foreshore",
                                 .max_players = 1,
                                 .shared_screen = true,
                                 .prompts_setting = true,
                                 .game_save_size = sizeof(Records),
                                 .game_save_version = 1,
                                 .start = begin,
                                 .menu_update = menu,
                                 .font = heavy,
                                 .accent = ORANGE});
  book = cw_shell_game_save();
  setupAudio();
  cw_debug_i32("game.phase", &g.phase);
  cw_debug_i32("game.ticks", &g.ticks);
  cw_debug_i32("game.camera", &camera);
  cw_debug_i32("game.mode", &chosen);
  cw_debug_i32("game.notice", &g.notice);
  cw_debug_i32("game.event", &g.event);
  cw_debug_i32("game.exits", &g.exits);
  cw_debug_i32("game.close", &g.passes);
  cw_debug_i32("game.streak", &g.streak);
  cw_debug_i32("game.points", &g.points);
  cw_debug_i32("game.sliding", &g.drift);
  cw_debug_i32("game.best", &book->best[0]);
  cw_debug_f32("game.distance", &g.s);
  cw_debug_f32("game.speed", &g.speed);
  cw_debug_f32("game.x", &g.x);
  cw_debug_f32("game.rival", &g.rival);
  cw_debug_f32("game.wake", &g.tow);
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
