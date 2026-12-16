/* rainfield (working name): shape a floating plot of land with falling pieces so the rain pools into lakes instead of
 * spilling off it. Boil the lakes off with embers for points and to win back the spill; build too much stone and the
 * ground settles.
 *
 *   play     the d-pad or the left stick moves the falling piece over the plot (up is away from the camera), the turn
 *            buttons turn it, drop sends it down, calm (when there is one) clears the field, the shoulders turn the
 *            view a quarter at a time. Any pad; the keyboard is pad 0 (every host maps it with its keymap; the game
 *            binds no keys).
 *   touch    (and the mouse, every pointer slot) tap a cell to put the piece there and drop it, drag to move it without
 *            dropping, and the turn, drop and calm buttons the game draws at the bottom right (only where the host draws
 *            no pad: the manifest declares none, so a cart's host never does).
 *   rainfield_auto plays itself through the same controls with the newcomer bot (bot.c), which reads only what the
 *            screen shows.
 * Debug commands: "stage <lake|fill|leak|tremor>" (a board set up for the look checks), "seed <n>" (a new game). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cartwheel/audio.h"
#include "cartwheel/core.h"
#include "cartwheel/debug.h"
#include "cartwheel/input.h"
#include "cartwheel/pipeline.h"
#include "cartwheel/platform.h"
#include "cartwheel/project.h"
#include "cartwheel/prompt.h"
#include "cartwheel/quality.h"
#include "cartwheel/render2d.h"
#include "cartwheel/render3d.h"
#include "cartwheel/scene_file.h"
#include "cartwheel/shell.h"
#include "cartwheel/ui.h"
#include "bot.h"
#include "pad_prompts.h"
#include "sim.h"
#include "sound.h"
#include "view.h"

#ifndef RAINFIELD_AUTOPILOT
#define RAINFIELD_AUTOPILOT 0
#endif

typedef struct save_data { int64_t best; int32_t games; } save_data;

static int next_course;
static const char *const fields[] = { "Endless", "The Cut", "The Bend", "The Breach" };
static const cw_shell_setting courses = { "Next field", "course", &next_course, fields, 4 };

static struct {
  rf_game g;      /* the game in play */
  rf_game demo;   /* the game behind the title (the bot plays it) */
  rf_bot demo_bot;
  bool in_match, built;
  cw_action mv[4], turn_l, turn_r, drop, calm, view_l, view_r;
  int held_dir, held_t;
  /* the pointer: a press on the board (a tap, or a drag once it moves) or on one of the touch buttons */
  struct { bool down, drag; int btn; cw_vec2 start, last; } tp;
  bool touch_ui;  /* the touch buttons show: the player last used a finger or the mouse */
  int cam_quarter;
  uint32_t ticks;
  int over_t;
  float shown_spill, shown_tremor;
  float lakes_flash;
  int last_lakes;
  /* debug fields */
  int32_t d_state, d_level, d_score, d_best, d_pieces, d_lakes, d_lilies, d_aurora, d_mult, d_calms, d_cue, d_kind, d_px, d_pz, d_rot, d_warn,
      d_settles, d_boils, d_breaks, d_playing, d_tick, d_steam, d_rain, d_streams, d_overs, d_moves, d_turns, d_drops, d_cam, d_rumbles,
      d_taps, d_drags, d_buttons, d_touch_ui;
  float d_spill, d_tremor, d_volume, d_boiled, d_leaked, d_level_left;
  uint32_t d_hash;
  int32_t d_h[RF_N * RF_N];
} G;

static cw_font serif, sans;
static save_data *save(void) { return (save_data *)cw_shell_game_save(); }

/* ── the match ───────────────────────────────────────────────────────── */
static void begin_game(uint32_t seed) {
  if (!seed) seed = RAINFIELD_AUTOPILOT ? 1u : cw_host_seed();
  if (!seed) seed = 0x7a1f1e1du ^ (G.ticks * 2654435761u);
  G.g.best = save()->best;
  const char *level = cw_test_env("RAINFIELD_COURSE");
  int course = level ? atoi(level) : next_course;
  if (course >= 1 && course <= 3) rf_course(&G.g, course);
  else rf_new(&G.g, seed);
  G.in_match = true;
  G.over_t = 0, G.cam_quarter = 0;
  save()->games++;
  rf_view_reset();
  rf_sound_music(true);
}

static void start(int players, void *u) { (void)players, (void)u; begin_game(0); }
static void shell_sound(cw_shell_sound s, void *u) { (void)s, (void)u; rf_sound_menu(); }
static void shell_quit(void *u) { (void)u; G.in_match = false; rf_view_reset(); }
static void draw_background(cw_shell_screen s, cw_vec2 canvas, void *u) { (void)s, (void)canvas, (void)u; } /* the island shows through */
static const char *const PAUSE_ITEMS[2] = { "New field", NULL };
static void pause_item(int index, void *u) { (void)u; if (index == 0 && G.in_match) begin_game(0); }

/* ── input: the d-pad on the board's axes as the camera looks ─────────── */
static void board_dir(int screen_dir, int *dx, int *dz) {
  /* screen_dir: 0 left, 1 right, 2 up (away), 3 down. The camera's forward on the ground: */
  float yaw = rf_view_yaw(), fx = -sinf(yaw), fz = -cosf(yaw);
  int ux = 0, uz = 0;
  if (fabsf(fx) > fabsf(fz)) ux = fx > 0 ? 1 : -1;
  else uz = fz > 0 ? 1 : -1;
  int rx = -uz, rz = ux; /* right of forward */
  switch (screen_dir) {
  case 0: *dx = -rx, *dz = -rz; break;
  case 1: *dx = rx, *dz = rz; break;
  case 2: *dx = ux, *dz = uz; break;
  default: *dx = -ux, *dz = -uz; break;
  }
}

static void read_input(rf_input *in) {
  memset(in, 0, sizeof *in);
  /* one cell a press; held, it repeats after a beat */
  int dir = -1;
  for (int d = 0; d < 4; d++)
    if (cw_action_pressed(0, G.mv[d])) { dir = d; break; }
  /* Keep the newest direction while both are down, including through a reversal. */
  if (G.held_dir >= 0 && cw_action_pressed(0, G.mv[G.held_dir])) dir = G.held_dir;
  for (int d = 0; d < 4; d++)
    if (cw_action_just_pressed(0, G.mv[d])) dir = d, G.held_t = 0;
  bool step = false;
  if (dir >= 0) {
    if (dir != G.held_dir) G.held_t = 0;
    step = G.held_t == 0 || (G.held_t >= 10 && (G.held_t - 10) % 4 == 0);
    G.held_t++;
  } else G.held_t = 0;
  G.held_dir = dir;
  if (step) board_dir(dir, &in->dx, &in->dz), G.d_moves++;
  if (cw_action_just_pressed(0, G.turn_l)) in->turn = -1, G.d_turns++;
  if (cw_action_just_pressed(0, G.turn_r)) in->turn = 1, G.d_turns++;
  in->drop = cw_action_pressed(0, G.drop);
  if (cw_action_just_pressed(0, G.drop)) G.d_drops++;
  in->calm = cw_action_just_pressed(0, G.calm);
  if (cw_action_just_pressed(0, G.view_l)) G.cam_quarter--;
  if (cw_action_just_pressed(0, G.view_r)) G.cam_quarter++;
}

/* ── touch and the mouse: every pointer slot (the engine's pointer is the mouse, else the first finger down) ── */
/* the touch buttons, canvas pixels: turn, drop, calm */
enum { TB_TURN, TB_DROP, TB_CALM, TB_COUNT };
static const struct { float x, y, r; const char *label; } TB[TB_COUNT] = {
  { 1585, 815, 62, "turn" }, { 1775, 790, 86, "drop" }, { 1795, 590, 58, "calm" } };
/* the host draws an on-screen pad only when the manifest lists controls; rainfield's lists none (project.cwproj), so
 * the game draws its own buttons wherever the engine's touch controls are off (a cart) or on (native) alike */
#define RF_MANIFEST_CONTROLS 0
static bool host_draws_pad(void) { return RF_MANIFEST_CONTROLS && !cw_touch_controls_on(); }
static int button_at(cw_vec2 p, const rf_game *g) {
  if (host_draws_pad()) return -1;
  for (int i = 0; i < TB_COUNT; i++) {
    if (i == TB_CALM && g->calms <= 0) continue;
    float dx = p.x - TB[i].x, dy = p.y - TB[i].y, r = TB[i].r * 1.2f; /* thumbs miss */
    if (dx * dx + dy * dy <= r * r) return i;
  }
  return -1;
}
static void read_pointer(rf_input *in, bool over) {
  /* RAINFIELD_TOUCH=off: the pointer gate's control, a game that reads no pointer */
  const char *tm = cw_test_env("RAINFIELD_TOUCH");
  if (tm && !strcmp(tm, "off")) return;
  cw_pointer pt = cw_input_pointer();
  if (!pt.present && !G.tp.down) return;
  cw_vec2 p = cw_r2d_window_to_canvas(pt.pos);
  if (pt.pressed) {
    G.touch_ui = true;
    G.tp.down = true, G.tp.drag = false, G.tp.start = G.tp.last = p;
    G.tp.btn = over ? -1 : button_at(p, &G.g);
    if (G.tp.btn == TB_TURN) in->turn = 1, G.d_turns++, G.d_buttons++;
    if (G.tp.btn == TB_DROP) in->drop = true, G.d_drops++, G.d_buttons++;
    if (G.tp.btn == TB_CALM) in->calm = true, G.d_buttons++;
  }
  if (!G.tp.down) return;
  if (over) { /* the end: a tap is a new field */
    if (pt.released) G.tp.down = false, in->drop = G.over_t > 60;
    return;
  }
  /* where the press is: on the tick it lifts, the pointer may already be another slot (the mouse resting elsewhere) */
  if (pt.down) G.tp.last = p;
  p = G.tp.last;
  if (G.tp.btn < 0) {
    float dx = p.x - G.tp.start.x, dy = p.y - G.tp.start.y;
    if (!G.tp.drag && dx * dx + dy * dy > 28.0f * 28.0f) G.tp.drag = true, G.d_drags++;
    int cx, cz;
    if (G.tp.drag && pt.down && rf_view_cell_at(&G.g, p.x, p.y, true, &cx, &cz)) in->to = true, in->tx = cx, in->tz = cz;
    if (pt.released && !G.tp.drag && rf_view_cell_at(&G.g, p.x, p.y, false, &cx, &cz)) {
      in->to = true, in->tx = cx, in->tz = cz, in->drop = true;
      G.d_taps++, G.d_drops++;
    }
  } else if (G.tp.btn == TB_DROP && pt.down) in->drop = true; /* held, it keeps falling fast */
  if (pt.released || !pt.down) G.tp.down = false;
}

/* ── the bot through the controls (rainfield_auto) ────────────────────── */
static struct { rf_bot bot; uint32_t buttons; int hold; } AB;
static void bot_filter(cw_raw_input *in, uint64_t frame, void *u) {
  (void)frame, (void)u;
  if (!G.in_match || cw_shell_screen_now() != CW_SHELL_PLAY) return;
  if (cw_debug_paused() && !cw_debug_steps_left()) return;
  if (AB.hold > 0) {
    AB.hold--;
    in->pads[0].buttons |= AB.buttons;
    return;
  }
  if (G.g.state == RF_OVER) { /* again, after a moment */
    if (G.over_t > 180) in->pads[0].buttons |= 1u << CW_PAD_SOUTH, in->pads[0].pressed |= 1u << CW_PAD_SOUTH;
    return;
  }
  /* RAINFIELD_BOT=idle: the newcomer gate's control, a player who never moves a piece */
  const char *mode = cw_test_env("RAINFIELD_BOT");
  AB.bot.idle = mode && !strcmp(mode, "idle");
  rf_input want;
  rf_bot_step(&AB.bot, &G.g, &want);
  uint32_t b = 0;
  if (want.dx || want.dz)
    for (int d = 0; d < 4; d++) {
      int dx, dz;
      board_dir(d, &dx, &dz);
      if (dx == want.dx && dz == want.dz) b |= 1u << (d == 0 ? CW_PAD_LEFT : d == 1 ? CW_PAD_RIGHT : d == 2 ? CW_PAD_UP : CW_PAD_DOWN);
    }
  if (want.turn > 0) b |= 1u << CW_PAD_EAST;
  if (want.turn < 0) b |= 1u << CW_PAD_WEST;
  if (want.drop) b |= 1u << CW_PAD_SOUTH;
  if (want.calm) b |= 1u << CW_PAD_NORTH;
  if (b) {
    in->pads[0].buttons |= b, in->pads[0].pressed |= b;
    AB.buttons = b & ~(1u << CW_PAD_SOUTH); /* a move or turn held two frames, the drop one (it holds itself) */
    AB.hold = AB.buttons ? 1 : 0;
  }
}

/* ── the tick ────────────────────────────────────────────────────────── */
static void rumble(const rf_game *g) {
  for (int i = 0; i < g->nev; i++) {
    switch (g->ev[i].kind) {
    case RF_EV_RAISE: case RF_EV_CARVE: cw_input_rumble(0, 0.25f, 0.1f, 70), G.d_rumbles++; break;
    case RF_EV_BOIL: cw_input_rumble(0, 0.35f, 0.5f, 420), G.d_rumbles++; break;
    case RF_EV_BREAK: cw_input_rumble(0, 0.9f, 0.4f, 300), G.d_rumbles++; break;
    case RF_EV_WARN: cw_input_rumble(0, 0.3f, 0.0f, 500), G.d_rumbles++; break;
    case RF_EV_SETTLE: cw_input_rumble(0, 1.0f, 0.6f, 1100), G.d_rumbles++; break;
    case RF_EV_OVER: cw_input_rumble(0, 0.5f, 0.2f, 600), G.d_rumbles++; break;
    default: break;
    }
  }
  if (g->warn_t > 0 && g->warn_t % 60 == 0) cw_input_rumble(0, 0.15f + 0.35f * (1 - (float)g->warn_t / RF_WARN_TICKS), 0, 220);
}

static void publish(void) {
  const rf_game *g = G.in_match ? &G.g : &G.demo;
  G.d_state = G.in_match ? (int32_t)g->state : -1, G.d_level = g->level, G.d_score = (int32_t)(g->score > 2000000000 ? 2000000000 : g->score);
  G.d_best = (int32_t)(save()->best > 2000000000 ? 2000000000 : save()->best);
  G.d_pieces = g->pieces, G.d_lakes = g->lakes, G.d_lilies = g->lilies, G.d_aurora = g->aurora, G.d_mult = g->mult, G.d_calms = g->calms;
  G.d_cue = (int32_t)g->cue, G.d_kind = (int32_t)g->cur.kind, G.d_px = g->cur.x, G.d_pz = g->cur.z, G.d_rot = g->cur.rot, G.d_warn = g->warn_t;
  G.d_settles = g->settles, G.d_boils = g->boils, G.d_breaks = g->breaks, G.d_tick = g->tick;
  G.d_spill = g->spill / g->spill_max, G.d_tremor = g->land / g->tremor_cap, G.d_volume = g->lake_volume, G.d_boiled = g->boiled_total;
  G.d_leaked = g->leaked_total, G.d_level_left = (float)(RF_LEVEL_TICKS - g->level_t) / RF_TPS;
  G.d_hash = rf_hash(g);
  G.d_playing = G.in_match && cw_shell_screen_now() == CW_SHELL_PLAY;
  for (int z = 0; z < RF_N; z++)
    for (int x = 0; x < RF_N; x++) G.d_h[z * RF_N + x] = g->h[z][x] + (g->hole[z][x] ? 100 : 0);
  rf_view_counts(&G.d_steam, &G.d_rain, &G.d_streams);
  G.d_cam = G.cam_quarter;
  G.d_touch_ui = G.touch_ui;
}

static char pending_stage[16];
static void stage(const char *what);
static void fixed_update(void *u, double dt) {
  (void)u, (void)dt;
  G.ticks++;
  if (!G.built) return;
  if (!cw_shell_update()) {
    publish();
    return;
  }
  if (!G.in_match) {
    publish();
    return;
  }
  /* a test's staged board (RAINFIELD_STAGE: the program survey's and the look checks' boards), once */
  static bool env_staged;
  const char *st = cw_test_env("RAINFIELD_STAGE");
  if (st && *st && !env_staged) env_staged = true, stage(st);
  if (pending_stage[0]) stage(pending_stage), pending_stage[0] = 0;
  rf_input in;
  read_input(&in);
  if (in.dx || in.dz || in.turn || in.calm || cw_action_just_pressed(0, G.drop)) G.touch_ui = false; /* the pad again */
  read_pointer(&in, G.g.state == RF_OVER);
  if (G.g.state == RF_OVER) {
    G.over_t++;
    if (G.over_t > 60 && (cw_action_just_pressed(0, G.drop) || in.drop)) begin_game(0);
    publish();
    return;
  }
  rf_tick(&G.g, &in);
  rf_view_events(&G.g);
  rf_sound_events(&G.g);
  rumble(&G.g);
  for (int i = 0; i < G.g.nev; i++)
    if (G.g.ev[i].kind == RF_EV_OVER) {
      G.d_overs++;
      if (!G.g.course && G.g.score > save()->best) save()->best = G.g.score;
#if !RAINFIELD_AUTOPILOT
      cw_shell_save_commit();
#endif
    }
  if (G.g.lakes != G.last_lakes) G.lakes_flash = 1, G.last_lakes = G.g.lakes;
  publish();
}

/* ── the HUD ─────────────────────────────────────────────────────────── */
static cw_color rgba(float r, float g, float b, float a) { return (cw_color){ r, g, b, a }; }
static const cw_color INK = { 0.96f, 0.93f, 0.88f, 1 }, QUIET = { 0.72f, 0.70f, 0.78f, 1 }, AMBER = { 1.0f, 0.72f, 0.36f, 1 }, SKY = { 0.55f, 0.85f, 1.0f, 1 };
static const float KIND_RGB[RF_KIND_COUNT][3] = { { 1.0f, 0.62f, 0.25f }, { 0.65f, 0.45f, 1.0f }, { 0.35f, 0.75f, 1.0f },
                                                  { 1.0f, 0.42f, 0.12f }, { 1.0f, 0.28f, 0.2f }, { 0.6f, 0.9f, 1.0f } };
static const char *const KIND_NAME[RF_KIND_COUNT] = { "STONE", "CARVE", "RAIN CLOUD", "EMBER", "BREAKER", "FROST" };

static float text(cw_font f, const char *s, float x, float y, float size, cw_color c, cw_text_align al, float spacing) {
  cw_text_style st = { .size = size, .color = c, .letter_spacing = spacing, .shadow_color = rgba(0, 0, 0, 0.7f * c.a), .shadow_offset = cw_v2(0, size * 0.05f),
                       .shadow_softness = size * 0.1f };
  cw_text_metrics m = cw_font_measure(f, s, &st);
  if (al == CW_ALIGN_CENTER) x -= m.width * 0.5f;
  else if (al == CW_ALIGN_RIGHT) x -= m.width;
  cw_r2d_text(f, s, cw_v2(x, y), &st);
  return m.width;
}
static void fmt_num(int64_t v, char *out, size_t cap) {
  char raw[32];
  snprintf(raw, sizeof raw, "%lld", (long long)v);
  int n = (int)strlen(raw), o = 0;
  for (int i = 0; i < n && o < (int)cap - 2; i++) {
    out[o++] = raw[i];
    if ((n - i - 1) % 3 == 0 && i < n - 1) out[o++] = ',';
  }
  out[o] = 0;
}
static void panel(float x, float y, float w, float h) {
  cw_r2d_round_rect(cw_rect_make(x, y, w, h), 18, 0, rgba(0.06f, 0.05f, 0.10f, 0.55f));
  cw_r2d_round_rect_lines(cw_rect_make(x, y, w, h), 18, 1.5f, 0, rgba(1, 0.85f, 0.7f, 0.12f));
}
/* a piece's shape as small tiles */
static void shape_tiles(rf_kind k, int shape, float cx, float cy, float cell, float a) {
  int ox[4], oz[4];
  int n = rf_shape_cells(k, shape, 0, ox, oz);
  int minx = 9, maxx = -9, minz = 9, maxz = -9;
  for (int i = 0; i < n; i++) minx = ox[i] < minx ? ox[i] : minx, maxx = ox[i] > maxx ? ox[i] : maxx, minz = oz[i] < minz ? oz[i] : minz, maxz = oz[i] > maxz ? oz[i] : maxz;
  float w = (float)(maxx - minx + 1) * cell, h = (float)(maxz - minz + 1) * cell;
  cw_color c = rgba(KIND_RGB[k][0], KIND_RGB[k][1], KIND_RGB[k][2], a);
  for (int i = 0; i < n; i++) {
    float x = cx - w * 0.5f + (float)(ox[i] - minx) * cell, y = cy - h * 0.5f + (float)(oz[i] - minz) * cell;
    if (k == RF_EMBER || k == RF_BREAKER || k == RF_FROST || k == RF_CLOUD)
      cw_r2d_circle(cw_v2(x + cell * 0.5f, y + cell * 0.5f), cell * 0.42f, 0, c);
    else cw_r2d_round_rect(cw_rect_make(x + 2, y + 2, cell - 4, cell - 4), cell * 0.18f, 0, c);
    if (k == RF_CARVE) cw_r2d_rect(cw_rect_make(x + cell * 0.3f, y + cell * 0.45f, cell * 0.4f, cell * 0.1f), rgba(0.1f, 0.05f, 0.2f, a));
    if (k == RF_RAISE) {
      cw_r2d_rect(cw_rect_make(x + cell * 0.3f, y + cell * 0.45f, cell * 0.4f, cell * 0.1f), rgba(0.3f, 0.15f, 0.05f, a));
      cw_r2d_rect(cw_rect_make(x + cell * 0.45f, y + cell * 0.3f, cell * 0.1f, cell * 0.4f), rgba(0.3f, 0.15f, 0.05f, a));
    }
  }
}
static void meter(float x, float y, float w, const char *label, float frac, cw_color fill, const char *right, float glow) {
  text(sans, label, x, y, 24, QUIET, CW_ALIGN_LEFT, 3);
  if (right) text(sans, right, x + w, y, 24, INK, CW_ALIGN_RIGHT, 0);
  float by = y + 34, bh = 22;
  cw_r2d_round_rect(cw_rect_make(x, by, w, bh), 11, 0, rgba(0, 0, 0, 0.45f));
  frac = fminf(1, fmaxf(0, frac));
  if (frac > 0.005f) cw_r2d_round_rect(cw_rect_make(x, by, fmaxf(22, w * frac), bh), 11, 0, fill);
  if (glow > 0) cw_r2d_round_rect_lines(cw_rect_make(x - 3, by - 3, w + 6, bh + 6), 13, 3, 0, rgba(fill.r, fill.g, fill.b, glow));
  for (int i = 1; i < 4; i++) cw_r2d_rect(cw_rect_make(x + w * (float)i / 4, by + 4, 2, bh - 8), rgba(1, 1, 1, 0.15f));
}

static const char *cue_text(rf_cue c) {
  switch (c) {
  case RF_CUE_BUILD_RING: return "Wall the rim with stone so the rain has somewhere to pool.";
  case RF_CUE_CLOUD_INSIDE: return "Drop the rain cloud inside your walls.";
  case RF_CUE_EMBER_LAKE: return "Drop the ember in a lake: it boils away and empties the spill.";
  case RF_CUE_EMBER_DRY: return "No lake yet: an ember on dry land scorches a shallow dip.";
  case RF_CUE_LEAK: return "A leak! Mend the glowing edge with stone.";
  case RF_CUE_TREMOR: return "Too much stone: the glowing peaks will settle. Carve them first.";
  case RF_CUE_CARVE: return "Carving lowers every cell it lands on by one.";
  case RF_CUE_BREAKER: return "A breaker punches a hole. Keep it away from your lakes.";
  case RF_CUE_FROST: return "Frost freezes a lake for a while: ice cannot leak.";
  case RF_CUE_SPILL_HIGH: return "The spill is nearly full. {calm}: calm the field.";
  case RF_CUE_HOLE: return "Water is draining through a hole: drop stone on it to mend it.";
  default: return NULL;
  }
}

static void hud(const rf_game *g, float dt) {
  char b[96], c2[64];
  float t = (float)cw_time();
  /* top left: the score, the multiplier */
  panel(40, 36, 420, 320);
  if (g->course) {
    text(sans, "CISTERN", 70, 56, 24, QUIET, CW_ALIGN_LEFT, 4);
    snprintf(b, sizeof b, "%.1f / %.0f", fminf(g->delivered, RF_TARGET), RF_TARGET);
    text(serif, b, 70, 84, 60, AMBER, CW_ALIGN_LEFT, 0);
    meter(70, 150, 360, fields[g->course], g->delivered / RF_TARGET, AMBER, NULL, 0);
  } else {
    text(sans, "SCORE", 70, 56, 24, QUIET, CW_ALIGN_LEFT, 4);
    fmt_num(g->score, b, sizeof b);
    float pop = g->last_gain_t > 0 ? 1 + 0.08f * (float)g->last_gain_t / 90.0f : 1;
    text(serif, b, 70, 84, 74 * pop, g->last_gain_t > 0 ? AMBER : INK, CW_ALIGN_LEFT, 0);
    if (g->last_gain_t > 0) {
      b[0] = '+';
      fmt_num(g->last_gain, b + 1, sizeof b - 1);
      text(sans, b, 430, 64, 30, rgba(AMBER.r, AMBER.g, AMBER.b, fminf(1, (float)g->last_gain_t / 30)), CW_ALIGN_RIGHT, 0);
    }
    fmt_num(save()->best > g->score ? save()->best : g->score, c2, sizeof c2);
    snprintf(b, sizeof b, "BEST  %s", c2);
    text(sans, b, 70, 168, 24, QUIET, CW_ALIGN_LEFT, 2);
  }
  /* the multiplier and what makes it */
  snprintf(b, sizeof b, "x%d", g->mult);
  text(serif, b, 70, 210, 64, SKY, CW_ALIGN_LEFT, 0);
  float ly = 214;
  snprintf(b, sizeof b, "%d lake%s", g->lakes, g->lakes == 1 ? "" : "s");
  G.lakes_flash = fmaxf(0, G.lakes_flash - dt * 0.8f);
  text(sans, b, 220, ly, 26, rgba(0.75f + 0.25f * G.lakes_flash, 0.9f, 1, 1), CW_ALIGN_LEFT, 0);
  if (g->course) { fmt_num(g->score, c2, sizeof c2); snprintf(b, sizeof b, "%s pts", c2); }
  else snprintf(b, sizeof b, "level %d", g->level);
  text(sans, b, 220, ly + 34, 26, INK, CW_ALIGN_LEFT, 0);
  if (g->lilies) { snprintf(b, sizeof b, "x%d moonlil%s", rf_mult_lilies(g), g->lilies == 1 ? "y" : "ies"); text(sans, b, 220, ly + 68, 26, rgba(1, 0.75f, 0.88f, 1), CW_ALIGN_LEFT, 0); }
  if (g->aurora) text(sans, "x3 veil of light", 220, ly + (g->lilies ? 102 : 68), 26, rgba(0.6f, 1, 0.8f, 1), CW_ALIGN_LEFT, 0);
  /* bottom left: what comes next (the touch buttons are all on the right) */
  float nx = 40, ny = 826;
  panel(nx, ny, 360, 214);
  text(sans, "NEXT", nx + 26, ny + 16, 24, QUIET, CW_ALIGN_LEFT, 4);
  text(sans, KIND_NAME[g->next[0]], nx + 334, ny + 16, 24, rgba(KIND_RGB[g->next[0]][0], KIND_RGB[g->next[0]][1], KIND_RGB[g->next[0]][2], 1), CW_ALIGN_RIGHT, 2);
  shape_tiles(g->next[0], g->next_shape[0], nx + 118, ny + 126, 44, 1);
  shape_tiles(g->next[1], g->next_shape[1], nx + 278, ny + 96, 24, 0.6f);
  shape_tiles(g->next[2], g->next_shape[2], nx + 278, ny + 166, 24, 0.4f);
  /* top right: the level and its clock */
  panel(1530, 36, 350, 108);
  snprintf(b, sizeof b, g->course ? "RUN %d" : "LEVEL %d", g->course ? g->course : g->level);
  text(serif, b, 1556, 54, 40, INK, CW_ALIGN_LEFT, 2);
  int left = (RF_LEVEL_TICKS - g->level_t) / RF_TPS;
  if (g->level < RF_LEVEL_MAX) {
    snprintf(b, sizeof b, g->course ? "%d:%02d left" : "next in %d:%02d", left / 60, left % 60);
    text(sans, b, 1854, 64, 22, QUIET, CW_ALIGN_RIGHT, 0);
  }
  cw_r2d_round_rect(cw_rect_make(1556, 112, 298, 8), 4, 0, rgba(0, 0, 0, 0.4f));
  cw_r2d_round_rect(cw_rect_make(1556, 112, 298 * (float)g->level_t / RF_LEVEL_TICKS, 8), 4, 0, rgba(0.9f, 0.8f, 0.6f, 0.8f));
  /* bottom right: the spill, the stone weight, the calms (under the level when the touch buttons have that corner) */
  float gy = G.touch_ui && !host_draws_pad() ? 160 : 750;
  panel(1530, gy, 350, 290);
  float spill = g->spill / g->spill_max;
  G.shown_spill += (spill - G.shown_spill) * fminf(1, dt * 6);
  snprintf(b, sizeof b, "%d%%", (int)lroundf(spill * 100));
  float sg = spill > 0.7f ? 0.35f + 0.3f * sinf(t * 2.2f) : 0;
  meter(1556, gy + 22, 298, "SPILL", G.shown_spill, rgba(0.30f, 0.62f, 1.0f, 0.95f), b, sg);
  float trem = g->land / g->tremor_cap;
  G.shown_tremor += (trem - G.shown_tremor) * fminf(1, dt * 6);
  if (g->warn_t > 0) snprintf(b, sizeof b, "falls in %d", (g->warn_t + RF_TPS - 1) / RF_TPS);
  else snprintf(b, sizeof b, "%d%%", (int)lroundf(trem * 100));
  float tg = g->warn_t > 0 ? 0.45f + 0.35f * sinf(t * 2.4f) : 0;
  meter(1556, gy + 112, 298, g->warn_t > 0 ? "PEAKS" : "STONE WEIGHT", G.shown_tremor, g->warn_t > 0 ? rgba(1.0f, 0.42f, 0.18f, 0.95f) : rgba(0.95f, 0.70f, 0.35f, 0.9f), b, tg);
  if (g->course) {
    text(sans, "Spring", 1556, gy + 204, 25, SKY, CW_ALIGN_LEFT, 1);
    text(sans, "Cistern", 1556, gy + 246, 25, AMBER, CW_ALIGN_LEFT, 1);
  } else {
    text(sans, "CALMS", 1556, gy + 206, 24, QUIET, CW_ALIGN_LEFT, 3);
    for (int i = 0; i < RF_CALM_MAX && i < 9; i++) {
      bool have = i < g->calms;
      cw_r2d_circle(cw_v2(1567 + (float)i * 34, gy + 262), 11, 0, have ? rgba(0.75f, 0.9f, 1, 0.95f) : rgba(1, 1, 1, 0.1f));
    }
    if (g->calms > 0) cw_prompt_text(sans, "{calm} calm", -1, cw_v2(1854, gy + 202), 26, INK, CW_ALIGN_RIGHT);
  }
  /* the hint, right of the next piece, under the island: a long one on two lines, so no line runs under the land */
  const char *cue = g->course ? (g->cur.kind == RF_CARVE ?
      "Carve a path from the blue spring to the gold rings." :
      "Seal gaps in the banks. Keep the channel open.") : cue_text(g->cue);
  if (cue) {
    char l1[96];
    const char *l2 = NULL;
    size_t n = strlen(cue), cut = 0;
    if (n > 34)
      for (size_t i = 0; i < n; i++)
        if (cue[i] == ' ' && (!cut || abs((int)(2 * i) - (int)n) < abs((int)(2 * cut) - (int)n))) cut = i;
    snprintf(l1, sizeof l1, "%.*s", (int)(cut ? cut : n), cue);
    if (cut) l2 = cue + cut + 1;
    float w = cw_prompt_text_size(sans, l1, -1, 26).x, h = l2 ? 84 : 50, hx = 420, hy = 1040 - h;
    if (l2) w = fmaxf(w, cw_prompt_text_size(sans, l2, -1, 26).x);
    cw_r2d_round_rect(cw_rect_make(hx, hy, w + 48, h), 18, 0, rgba(0.06f, 0.05f, 0.1f, 0.6f));
    cw_color cc = g->cue == RF_CUE_LEAK || g->cue == RF_CUE_HOLE || g->cue == RF_CUE_TREMOR ? rgba(1, 0.8f, 0.6f, 1) : INK;
    cw_prompt_text(sans, l1, -1, cw_v2(hx + 24, hy + 8), 26, cc, CW_ALIGN_LEFT);
    if (l2) cw_prompt_text(sans, l2, -1, cw_v2(hx + 24, hy + 42), 26, cc, CW_ALIGN_LEFT);
  }
  if (G.touch_ui && !host_draws_pad()) {
    if (cw_shell_prompts_shown()) text(sans, "tap a cell: drop there", 66, 730, 24, rgba(0.85f, 0.83f, 0.9f, 0.85f), CW_ALIGN_LEFT, 0);
    if (cw_shell_prompts_shown()) text(sans, "drag: move it", 66, 768, 24, rgba(0.85f, 0.83f, 0.9f, 0.85f), CW_ALIGN_LEFT, 0);
    for (int i = 0; i < TB_COUNT; i++) {
      if (i == TB_CALM && g->calms <= 0) continue;
      bool held = G.tp.down && G.tp.btn == i;
      cw_vec2 c = cw_v2(TB[i].x, TB[i].y);
      cw_r2d_circle(c, TB[i].r, 0, rgba(0.06f, 0.05f, 0.10f, held ? 0.75f : 0.5f));
      cw_r2d_circle_lines(c, TB[i].r, 2.5f, 0, i == TB_DROP ? rgba(AMBER.r, AMBER.g, AMBER.b, 0.7f) : rgba(1, 0.85f, 0.7f, 0.35f));
      if (i == TB_TURN) { /* a quarter-turn arrow */
        for (int k = 0; k < 10; k++) {
          float a0 = -2.4f + 2.6f * (float)k / 10;
          cw_r2d_circle(cw_v2(c.x + cosf(a0) * 24, c.y - 10 + sinf(a0) * 24), 4, 0, INK);
        }
        cw_r2d_circle(cw_v2(c.x + cosf(0.2f) * 24 + 4, c.y - 10 + sinf(0.2f) * 24 - 8), 6, 0, INK);
      } else if (i == TB_DROP) { /* a chevron down */
        for (int k = -4; k <= 4; k++) cw_r2d_circle(cw_v2(c.x + (float)k * 6, c.y - 18 + (float)(4 - abs(k)) * 6), 5, 0, AMBER);
      } else cw_r2d_circle_lines(cw_v2(c.x, c.y - 10), 16, 3, 0, SKY); /* calm: a still ring */
      text(sans, TB[i].label, c.x, c.y + TB[i].r * 0.28f, 24, INK, CW_ALIGN_CENTER, 1);
    }
  } else if (cw_shell_prompts_shown()) { /* the controls (Settings > Show controls), a column over the next piece: the left side is open sky there */
    static const char *const keys[] = { "{move_left|move_right|move_up|move_down} move", "{turn_left|turn_right} turn", "{drop} drop", "{view_left|view_right} view" };
    for (int i = 0; i < 4; i++)
      cw_prompt_text(sans, keys[i], -1, cw_v2(66, 654 + (float)i * 40), 24, rgba(0.85f, 0.83f, 0.9f, 0.85f), CW_ALIGN_LEFT);
  }
  /* the end */
  if (g->state == RF_OVER) {
    float a = fminf(1, (float)G.over_t / 40.0f);
    cw_r2d_round_rect(cw_rect_make(560, 330, 800, 380), 28, 0, rgba(0.05f, 0.04f, 0.09f, 0.82f * a));
    text(serif, g->delivered >= RF_TARGET && g->spill < g->spill_max ? "CISTERN FULL" :
         g->level_t >= RF_LEVEL_TICKS ? "TIME IS UP" : "THE SPILL IS FULL", 960, 370, 60, rgba(1, 0.85f, 0.7f, a), CW_ALIGN_CENTER, 4);
    fmt_num(g->score, c2, sizeof c2);
    snprintf(b, sizeof b, "score %s", c2);
    text(serif, b, 960, 470, 52, rgba(INK.r, INK.g, INK.b, a), CW_ALIGN_CENTER, 0);
    if (g->course) snprintf(b, sizeof b, "%s    %.1f / %.0f", fields[g->course], g->delivered, RF_TARGET);
    else snprintf(b, sizeof b, "reached level %d", g->level);
    text(sans, b, 960, 545, 30, rgba(QUIET.r, QUIET.g, QUIET.b, a), CW_ALIGN_CENTER, 0);
    if (G.over_t > 60) {
      if (G.touch_ui) text(sans, "tap: a new field", 960, 600, 34, rgba(INK.r, INK.g, INK.b, a), CW_ALIGN_CENTER, 0);
      else cw_prompt_text(sans, "{drop}: a new field", -1, cw_v2(960, 620), 34, rgba(INK.r, INK.g, INK.b, a), CW_ALIGN_CENTER);
    }
  }
  (void)c2;
}

static void render(void *u, double alpha) {
  (void)u;
  pad_prompts_seats(1, pad_prompts_playing());
  static double last;
  double now = cw_time();
  float dt = last > 0 ? (float)fminf(0.1f, (float)(now - last)) : 1.0f / 60;
  last = now;
  bool play = G.in_match && cw_shell_screen_now() == CW_SHELL_PLAY;
  const rf_game *g = G.in_match ? &G.g : &G.demo;
  if (G.built) {
    rf_view_frame(g, (float)alpha, dt, G.in_match ? G.cam_quarter : 0, true);
    float rain = g->tick >= g->rain_on_at && g->state == RF_PLAY ? fminf(1, 0.3f + 0.07f * (float)g->level) : 0;
    rf_sound_update(G.in_match ? rain : rain * 0.4f);
  }
  if (G.in_match && cw_shell_hud_shown() && !getenv("RAINFIELD_NO_HUD")) {
    cw_r2d_begin(NULL);
    hud(&G.g, dt);
    cw_r2d_end();
  }
  (void)play;
  cw_quality_auto_measure(cw_shell_screen_now() == CW_SHELL_PLAY);
  cw_shell_draw();
}

/* ── debug: boards set up for the look checks ─────────────────────────── */
static void stage(const char *what) {
  rf_game *g = &G.g;
  if (!G.in_match) begin_game(4242);
  int N = RF_N;
  memset(g->h, 0, sizeof g->h), memset(g->w, 0, sizeof g->w), memset(g->hole, 0, sizeof g->hole), memset(g->ice, 0, sizeof g->ice);
  for (int i = 0; i < N; i++) g->h[0][i] = g->h[N - 1][i] = g->h[i][0] = g->h[i][N - 1] = 2;
  for (int i = 3; i < 9; i++) g->h[6][i] = 1; /* a low ridge across the middle: two basins */
  g->spill = 0;
  g->cur.y = RF_SPAWN_Y;
  if (!strcmp(what, "lake")) {
    for (int z = 1; z < N - 1; z++)
      for (int x = 1; x < N - 1; x++) g->w[z][x] = 1.6f - (float)g->h[z][x];
    g->cur.kind = RF_EMBER, g->cur.shape = 0, g->cur.rot = 0, g->cur.x = 4, g->cur.z = 3, g->cur.fast = false, g->cur.y = 7;
    g->cur.n = 1, g->cur.cx[0] = 4, g->cur.cz[0] = 3;
    g->rain_on_at = g->tick + 1;
  } else if (!strcmp(what, "fill")) {
    g->cur.kind = RF_CLOUD, g->cur.shape = 0, g->cur.rot = 0, g->cur.x = 4, g->cur.z = 3, g->cur.fast = false, g->cur.y = 5;
    g->cur.n = 4;
    int k = 0;
    for (int dz = 0; dz < 2; dz++)
      for (int dx = 0; dx < 2; dx++) g->cur.cx[k] = 4 + dx, g->cur.cz[k] = 3 + dz, k++;
    g->rain_on_at = g->tick + 1;
  } else if (!strcmp(what, "leak")) {
    for (int z = 1; z < N - 1; z++)
      for (int x = 1; x < N - 1; x++) g->w[z][x] = 1.4f - (float)g->h[z][x];
    g->h[0][5] = 0, g->h[0][6] = 0;
  } else if (!strcmp(what, "tremor")) {
    for (int z = 2; z < 6; z++)
      for (int x = 2; x < 10; x++) g->h[z][x] = 5;
  }
  g->land_version++;
}
static void cmd_stage(int argc, const char **argv, cw_reply *r) {
  if (argc < 2) { cw_reply_error(r, "usage: stage <lake|fill|leak|tremor>"); return; }
  /* from the title: play starts, and the board is staged on the first tick of play */
  if (!G.in_match) {
    snprintf(pending_stage, sizeof pending_stage, "%s", argv[1]);
    cw_shell_start(1);
  } else stage(argv[1]);
  cw_reply_printf(r, "{\"stage\":\"%s\"}", argv[1]);
}
/* the title: the bot plays a field behind the menus (the shell's ticks: a scene app's fixed_update runs only in play) */
static void menu_update(cw_shell_screen screen, void *u) {
  (void)u;
  G.ticks++;
  if (!G.built) return;
  if (!G.in_match && screen == CW_SHELL_TITLE) {
    if (G.demo.state != RF_PLAY || G.demo.tick > RF_LEVEL_TICKS * 2) rf_new(&G.demo, 777u + G.ticks), rf_bot_init(&G.demo_bot, 6), rf_view_reset();
    rf_input in;
    rf_bot_step(&G.demo_bot, &G.demo, &in);
    rf_tick(&G.demo, &in);
    rf_view_events(&G.demo);
  }
#if RAINFIELD_AUTOPILOT
  if (screen == CW_SHELL_TITLE && !G.in_match) cw_shell_start(1);
#endif
  publish();
}

static void cmd_water(int argc, const char **argv, cw_reply *r) {
  if (argc < 9) { cw_reply_error(r, "usage: water <transmission> <roughness> <attenuation m> <thickness> <normal scale> <r> <g> <b>"); return; }
  float v[8];
  for (int i = 0; i < 8; i++) v[i] = (float)atof(argv[i + 1]);
  rf_view_water(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
  cw_reply_printf(r, "{\"water\":1}");
}
/* where a cell's top and a touch button are on the canvas (the pointer gate aims with these) */
static void cmd_where(int argc, const char **argv, cw_reply *r) {
  if (argc >= 3 && !strcmp(argv[1], "button")) {
    int i = atoi(argv[2]);
    if (i < 0 || i >= TB_COUNT) { cw_reply_error(r, "button 0 turn, 1 drop, 2 calm"); return; }
    cw_reply_printf(r, "{\"x\":%.1f,\"y\":%.1f}", TB[i].x, TB[i].y);
    return;
  }
  if (argc < 3) { cw_reply_error(r, "usage: where <x> <z> | where button <0 turn|1 drop|2 calm>"); return; }
  int x = atoi(argv[1]), z = atoi(argv[2]);
  if (x < 0 || z < 0 || x >= RF_N || z >= RF_N) { cw_reply_error(r, "off the board"); return; }
  float sx, sy;
  const rf_game *g = G.in_match ? &G.g : &G.demo;
  rf_view_project((float)x + 0.5f - RF_N * 0.5f, rf_surface(g, x, z) * RF_UNIT, (float)z + 0.5f - RF_N * 0.5f, &sx, &sy);
  int hx = -1, hz = -1;
  rf_view_cell_at(g, sx, sy, false, &hx, &hz);
  cw_reply_printf(r, "{\"x\":%.1f,\"y\":%.1f,\"hit_x\":%d,\"hit_z\":%d}", sx, sy, hx, hz);
}
static void cmd_seed(int argc, const char **argv, cw_reply *r) {
  uint32_t s = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 10) : 1;
  begin_game(s);
  cw_reply_printf(r, "{\"seed\":%u}", s);
}

/* ── start up ────────────────────────────────────────────────────────── */
static bool warmup(void *u) {
  (void)u;
  if (!G.built) {
    rf_view_init(cw_tree_root(cw_scene_app_tree()));
    rf_new(&G.demo, 777);
    rf_bot_init(&G.demo_bot, 6);
    cw_font_preload_range(serif, 32, 126);
    cw_font_preload_range(sans, 32, 126);
    G.built = true;
  }
  return true;
}

static void init(void *u) {
  (void)u;
  cw_project_load_input();
  cw_input_pointer_channel(true); /* taps and drags are recorded, replayed and hashed with the pad */
  const char *mv[4] = { "move_left", "move_right", "move_up", "move_down" };
  for (int i = 0; i < 4; i++) G.mv[i] = cw_action_find(mv[i]);
  G.turn_l = cw_action_find("turn_left"), G.turn_r = cw_action_find("turn_right"), G.drop = cw_action_find("drop"), G.calm = cw_action_find("calm");
  G.view_l = cw_action_find("view_left"), G.view_r = cw_action_find("view_right");
  G.held_dir = -1;
  serif = cw_font_load("fonts/Cinzel.ttf", &(cw_font_desc){ .sdf_padding = 8 });
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){ .title = "RAINFIELD", .subtitle = "keep the rain on the island", .max_players = 1, .prompts_setting = true, .game_save_size = sizeof(save_data),
                                  .settings_items = &courses, .settings_item_count = 1,
                                  .game_save_version = 1, .start = start, .quit = shell_quit, .sound = shell_sound, .draw_background = draw_background,
                                  .pause_items = { PAUSE_ITEMS[0], PAUSE_ITEMS[1] }, .pause_item = pause_item, .menu_update = menu_update,
                                  .font = serif, .accent = (cw_color){ 1.0f, 0.74f, 0.42f, 1 } });
  cw_quality_full_resolution(true);
  rf_sound_init();
  cw_post_settings *ps = cw_pipeline_settings(cw_pipeline_of(cw_scene_app_tree()));
  ps->hdr = true;
  ps->tonemap = CW_TONEMAP_AGX;
  ps->exposure = 1.0f;
  ps->bloom = true, ps->bloom_intensity = 0.09f, ps->bloom_threshold = 1.1f, ps->bloom_knee = 0.5f, ps->bloom_radius = 0.65f, ps->bloom_levels = 5;
  /* ambient occlusion in the crevices: the terraces' feet, the cliff's folds, the rock's hollows */
  ps->ssao = true, ps->ssao_radius = 0.7f, ps->ssao_intensity = 1.2f, ps->ssao_power = 1.5f;
  ps->vignette = true, ps->vignette_intensity = 0.3f, ps->vignette_smoothness = 0.6f;
  static const char *names[] = { "game.state", "game.level", "game.score", "game.best", "game.pieces", "game.lakes", "game.lilies", "game.aurora", "game.mult",
                                 "game.calms", "game.cue", "piece.kind", "piece.x", "piece.z", "piece.rot", "game.warn", "game.settles", "game.boils",
                                 "game.breaks", "game.playing", "game.tick", "fx.steam", "fx.rain", "fx.streams", "game.overs", "input.moves",
                                 "input.turns", "input.drops", "view.quarter", "fx.rumbles", "input.taps", "input.drags", "input.buttons",
                                 "input.touch_ui" };
  int32_t *ptrs[] = { &G.d_state, &G.d_level, &G.d_score, &G.d_best, &G.d_pieces, &G.d_lakes, &G.d_lilies, &G.d_aurora, &G.d_mult, &G.d_calms, &G.d_cue,
                      &G.d_kind, &G.d_px, &G.d_pz, &G.d_rot, &G.d_warn, &G.d_settles, &G.d_boils, &G.d_breaks, &G.d_playing, &G.d_tick, &G.d_steam,
                      &G.d_rain, &G.d_streams, &G.d_overs, &G.d_moves, &G.d_turns, &G.d_drops, &G.d_cam, &G.d_rumbles,
                      &G.d_taps, &G.d_drags, &G.d_buttons, &G.d_touch_ui };
  for (int i = 0; i < (int)(sizeof names / sizeof names[0]); i++) cw_debug_i32(names[i], ptrs[i]);
  cw_debug_i32("game.course", &G.g.course);
  cw_debug_f32("game.delivered", &G.g.delivered);
  cw_debug_f32("game.spill", &G.d_spill);
  cw_debug_f32("game.tremor", &G.d_tremor);
  cw_debug_f32("game.volume", &G.d_volume);
  cw_debug_f32("game.boiled", &G.d_boiled);
  cw_debug_f32("game.leaked", &G.d_leaked);
  cw_debug_f32("game.level_left", &G.d_level_left);
  cw_debug_u32("game.seed", &G.g.seed);
  cw_debug_u32("game.hash", &G.d_hash);
  cw_debug_field("game.heights", G.d_h, CW_DBG_I32, RF_N * RF_N);
  cw_debug_command("stage", "stage <lake|fill|leak|tremor>: a board set up for the look checks", cmd_stage);
  cw_debug_command("water", "water <transmission> <roughness> <attenuation m> <thickness> <normal scale> <r> <g> <b>: the water's material (look development)", cmd_water);
  cw_debug_command("seed", "seed <n>: a new game from that seed", cmd_seed);
  cw_debug_command("where", "where <x> <z>: a cell's top on the canvas (and the cell a pointer there picks); where button <0 turn|1 drop|2 calm>", cmd_where);
#if RAINFIELD_AUTOPILOT
  rf_bot_init(&AB.bot, 8);
  cw_set_raw_input_filter(bot_filter, NULL);
#else
  (void)bot_filter;
  rf_sound_music(true);
#endif
}

cw_app_desc cw_main(int argc, char **argv) {
  (void)argc, (void)argv;
  cw_scene_register_builtin_types();
  static cw_app_desc app = { .title = "rainfield", .width = 1920, .height = 1080, .debug = true, .init = init, .warmup = warmup, .fixed_update = fixed_update,
                             .render = render, .touch_pointer = false };
  cw_project_apply_app(&app);
  app.save = cw_shell_save_region();
  app.save_size = cw_shell_save_region_size();
  return cw_scene_app("scenes/main.cwscene", &app);
}
