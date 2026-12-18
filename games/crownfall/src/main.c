#include "arena.h"
#include "match.h"
#include <math.h>
#include <stdio.h>
#include "cartwheel/audio.h"
#include "cartwheel/quality.h"
#include "cartwheel/core.h"
#include "cartwheel/debug.h"
#include "cartwheel/input.h"
#include "cartwheel/platform.h"
#include "cartwheel/project.h"
#include "cartwheel/prompt.h"
#include "cartwheel/render2d.h"
#include "cartwheel/scene_file.h"
#include "cartwheel/shell.h"
#include "cartwheel/ui.h"

#define C cw_hex
#define V cw_v2
#define GOLD C(0xffd583ff)
#define INK C(0x090d18ff)
static const unsigned team[] = {0xff5653ff, 0x52bdffff, 0x43efa4ff, 0xffbf3fff};
static const char *names[] = {"Ember", "Azure", "Jade", "Amber"};
static Match g;
static cw_font serif, sans;
static cw_texture glow;
static int art, match_seed;
static cw_action left, right, up, down, grab, cast;
static cw_sound cue[10];
static int clock_t, title, playing, mask, joiners, charges, saved_wins, positions[4], human[4];
static Pt trail[20], second[20];
static const unsigned prism[] = {0xff5062ff, 0xff992eff, 0xffdf31ff, 0x64ff79ff, 0x46dcffff, 0x7384ffff, 0xd05bffff};
typedef struct {
  float x, y, vx, vy, life, max;
  cw_color c;
} Spark;
static Spark sparks[360];
static unsigned at;
static int skip, notice[4], effect[4];
static bool watching(void) {
  for (int i = 0; i < 4; i++)
    if (g.l[i].alive && g.l[i].human)
      return false;
  return g.state == LIVE;
}
static cw_color alpha(cw_color c, float a) {
  c.a = a;
  return c;
}
static void sprite(cw_texture tex, float x, float y, float w, float h, float rot, cw_color c) {
  cw_r2d_sprite(
      &(cw_sprite){.texture = tex, .pos = {x, y}, .size = {w, h}, .rotation = rot, .pivot = {.5f, .5f}, .color = c});
}
static void halo(float x, float y, float r, cw_color c) {
  if (c.a <= 0)
    return;
  cw_r2d_set_blend(CW_BLEND_ADD);
  sprite(glow, x, y, r, r, 0, c);
  cw_r2d_set_blend(CW_BLEND_ALPHA);
}
static void rect(float x, float y, float w, float h, float r, cw_color c) {
  cw_r2d_round_rect(cw_rect_make(x - w / 2, y - h / 2, w, h), r, 6, c);
}
static void disc(float x, float y, float r, cw_color c) { cw_r2d_circle(V(x, y), r, 32, c); }
static void diamond(float x, float y, float r, cw_color c) { sprite((cw_texture){0}, x, y, r, r, .7854f, c); }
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
static void sound(int k) {
  cw_audio_play(
      cue[k],
      &(cw_play_desc){.volume = k == HIT ? .31f : .43f, .pitch = .96f + .02f * (clock_t % 6), .bus = cw_shell_sfx_bus()});
}
static void particles(void) {
  for (int i = 0; i < 360; i++) {
    Spark *p = sparks + i;
    if (p->life <= 0)
      continue;
    p->life--;
    p->x += p->vx;
    p->y += p->vy;
    p->vy += .1f;
    p->vx *= .966f;
  }
  for (int i = 0; i < g.count; i++) {
    Event e = g.events[i];
    int n = e.kind >= BLAST ? 67 : e.kind == FALL ? 92 : e.kind == HIT ? 18 : 28;
    if (e.kind == BONUS && (e.effect == MOLOTOV || e.effect == SMALL))
      cw_audio_play(cue[BONUS], &(cw_play_desc){.pitch = .51f, .volume = .36f, .bus = cw_shell_sfx_bus()});
    else if (i < 2 || e.kind >= LAUNCH)
      sound(e.kind);
    if ((e.kind == PARRY || e.kind == GRAB) && g.l[e.who].hits % 3 == 0) {
      notice[e.who] = 68;
      effect[e.who] = READY;
    }
    if (e.kind == LAUNCH && e.who >= 0 && (effect[e.who] == READY || effect[e.who] == BOLT || effect[e.who] == STEAL))
      notice[e.who] = 0;
    if (e.kind == BONUS) {
      notice[e.who] = 75;
      effect[e.who] = e.effect;
    }
    if (e.who >= 0 && g.l[e.who].human && (e.kind == GRAB || e.kind == PARRY || e.kind == FALL))
      cw_input_rumble(e.who, .25f, .19f, 65);
    for (int j = 0; j < n; j++) {
      float a = j * 2.39996f + clock_t, sp = 1 + (j * 27 % 17) * .47f, life = 20 + j % 20;
      sparks[at++ % 360] = (Spark){screen_at(e.p, 28).x,
                                   screen_at(e.p, 28).y,
                                   cosf(a) * sp,
                                   sinf(a) * sp - 1,
                                   life,
                                   life,
                                   e.kind >= BLAST       ? (j % 3 ? C(0xff621cff) : GOLD)
                                   : j % 4 && e.who >= 0 ? C(team[e.who])
                                                         : GOLD};
    }
  }
}
static void fresh(void) {
  skip = 0;
  for (int j = 0; j < 4; j++)
    notice[j] = 0;
  match_seed = 1547 + clock_t;
  new_match(&g, match_seed, mask);
  for (int j = 0; j < 20; j++)
    trail[j] = g.ball;
  for (int j = 0; j < 360; j++)
    sparks[j].life = 0;
}
static void begin(int players, void *u) {
  (void)players;
  (void)u;
  title = 1;
  mask = 0;
  fresh();
}
static void menu(cw_shell_screen s, void *u) {
  (void)u;
  if (s == CW_SHELL_TITLE)
    cw_shell_start(4);
}
static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  if (!cw_shell_update())
    return;
  clock_t++;
  Pad pads[4] = {0};
  bool start = false;
  for (int i = 0; i < 4; i++) {
    // The shell frees disconnected seats. Keep each corner listening to its
    // original port, including when a host removes empty virtual pads.
    if (cw_input_player_pad(i) != i) {
      cw_input_assign(i, i, i == 0 ? CW_DEVICE_KEYBOARD | CW_DEVICE_MOUSE | CW_DEVICE_TOUCH : 0);
      mask &= ~(1 << i);
      g.l[i].human = false;
    }
    bool press = cw_action_just_pressed(i, grab);
    float a = cw_input_axis(i, left, right), b = cw_input_axis(i, up, down);
    bool enter = press || cw_action_just_pressed(i, cast) || fabsf(a) > .28f || fabsf(b) > .28f;
    if (enter)
      mask |= 1 << i;
    pads[i] = (Pad){a, b, cw_action_pressed(i, grab), cw_action_just_pressed(i, cast), enter};
    if (press)
      start = true;
  }
  if (title || (g.state == WON && g.time > 45)) {
    if (start) {
      fresh();
      title = 0;
      sound(THROW);
    } else if (title) {
      arena_frame(&g, clock_t, true, art);
      playing = 0;
      return;
    }
  }
  playing = 1;
  int was = g.state;
  if (watching() && start)
    skip = 1;
  for (int i = 0; i < 4; i++)
    if (notice[i])
      notice[i]--;
  tick(&g, pads);
  if (!watching())
    skip = 0;
  for (int n = 1; n < 16 && skip && g.state == LIVE; n++)
    tick(&g, pads);
  if (was != WON && g.state == WON && g.l[g.winner].human) {
    saved_wins++;
    *(int *)cw_shell_game_save() = saved_wins;
    cw_shell_save_commit();
  }
  if (was == RESULT && g.state == SERVE)
    for (int i = 0; i < 20; i++)
      trail[i] = g.ball;
  for (int j = 19; j > 0; j--)
    trail[j] = trail[j - 1];
  trail[0] = g.ball;
  if (g.rainbow_ticks) {
    for (int j = 19; j > 0; j--)
      second[j] = second[j - 1];
    second[0] = g.rainbow.ball;
  }
  arena_frame(&g, clock_t, false, 0);
  particles();
  // Warn only the holder as the aiming arc runs out.
  if (g.state == LIVE && g.caught >= 0 && g.l[g.caught].human) {
    int left_ticks = HOLD_TICKS - g.held;
    if (left_ticks == 60)
      cw_input_rumble(g.caught, .08f, .24f, 55);
    else if (left_ticks == 30)
      cw_input_rumble(g.caught, .16f, .42f, 80);
  }
  joiners = charges = 0;
  for (int i = 0; i < 4; i++) {
    positions[i] = g.l[i].s;
    human[i] = g.l[i].human;
    joiners += human[i];
    charges += g.l[i].ammo;
  }
}
static const unsigned rune_color[] = {0,          0x83ffbaff, 0xff669dff, 0xffeb83ff, 0xff673dff, 0x64dcffff, 0xd5acffff,
                                      0xff9550ff, 0,          0,          0,          0xff6a20ff, 0xc0ffffff};
static const char *const rune_name[] = {"",       "WIDER",   "SHRUNK", "ROCKETS", "FIRE AWAY", "REPAIRED", "POWER HITS",
                                        "ROCKET", "BLOCKED", "ARMED",  "STOLEN",  "BURNING",   "MULTIBALL"};
static void jewel(float x, float y, int kind, float r) {
  cw_color c = C(rune_color[kind]);
  diamond(x, y, r * 1.44f, INK);
  diamond(x, y, r * 1.19f, c);
  diamond(x, y, r * .95f, INK);
  if (kind == RAINBOW) {
    for (int j = 0; j < 7; j++)
      cw_r2d_arc(V(x, y), r * .19f, r * .72f, j * .898f, (j + 1) * .898f, 6, C(prism[j]));
    return;
  }
  if (kind <= 2) {
    rect(x, y, r, .19f * r, 1, c);
    if (kind == 1)
      rect(x, y, .19f * r, r, 1, c);
  } else if (kind == MEND) {
    for (int j = -1; j <= 1; j += 2)
      rect(x + j * r * .23f, y - r * .18f, r * .37f, r * .28f, 0, c);
    rect(x, y + r * .17f, r * .65f, r * .27f, 0, c);
  } else if (kind == SMITE) {
    for (int j = -1; j <= 1; j += 2)
      sprite((cw_texture){0}, x + j * .21f * r, y, r * .21f, r * .88f, .5f, c);
  } else if (kind == FIRE) {
    rect(x, y + r * .15f, r * .48f, r * .68f, 2, C(0x43efa4ff));
    rect(x, y - r * .32f, r * .2f, r * .45f, 1, GOLD);
    rect(x, y + r * .18f, r * .48f, r * .19f, 0, c);
  } else {
    rect(x, y, r * .37f, r * .79f, r * .15f, CW_WHITE);
    diamond(x, y - r * .33f, r * .26f, C(0xff473aff));
    for (int side = -1; side <= 1; side += 2)
      sprite((cw_texture){0}, x + side * r * .24f, y + r * .26f, r * .15f, r * .46f, -side * .5f, c);
  }
}
static void rail(int i) {
  Lord *l = &g.l[i];
  Shield h = l->shield;
  Pt screen = screen_at(h.p, 32);
  float x = screen.x, y = screen.y, len = h.length + 8;
  float rot = atan2f(-h.n.x, h.n.y);
  cw_color c = l->fire ? C(0xff762eff) : C(team[i]);
  float a = cosf(rot), b = sinf(rot);
  if (l->cool) {
    float p = 1 - l->cool / 420.f;
    sprite((cw_texture){0}, x - 22 * b, y + 22 * a, len * .74f, 7, rot, INK);
    sprite((cw_texture){0}, x - 22 * b, y + 22 * a, len * .74f * p, 4, rot, GOLD);
  }
  if (l->hold && !l->cool && !l->fire) {
    halo(x, y, 115, alpha(CW_WHITE, .38f));
    for (int j = -1; j <= 1; j += 2)
      disc(x + j * a * len * .48f, y + j * b * len * .48f, 5, CW_WHITE);
  }
  if (l->fire > 0) {
    for (int j = 0; j < 17; j++) {
      float t = fmodf(clock_t * .036f + j * .61803f, 1), d = len * .46f * sinf(j * 41.73f);
      float u = x + a * d + 5 * sinf(9 * t + j), v = y + b * d - 39 * t;
      halo(u, v, 55, alpha(C(0xff5a06ff), .42f * (1 - t)));
      disc(u, v, 8 * (1 - t), alpha(t < .38f ? GOLD : C(0xff4914ff), 1 - t));
    }
  } else if (l->parry)
    cw_r2d_circle_lines(V(x, y), 20, 3, 24, GOLD);
}
static void fortress(int i) {
  Lord *l = &g.l[i];
  cw_color c = C(team[i]);
  Pt p = screen_at(corner(i, KX, KY), 24);
  float x = p.x, y = p.y;
  if (!l->alive) {
    label(serif, "FALLEN", x, y, 26, 4, c);
    return;
  }
  for (int j = 0; j < WALL; j++)
    if (l->wall[j].hp && l->wall[j].rune && l->wall[j].rune != BOLT && l->wall[j].rune != FIRE) {
      Pt r = screen_at(l->wall[j].p, wall_top(j) + 4);
      jewel(r.x, r.y, l->wall[j].rune, 12);
    }
  rail(i);
  if (l->ammo && l->human && g.state == LIVE) {
    int to = target_for(&g, i);
    if (to >= 0) {
      Pt mark = screen_at(corner(to, KX, KY), 58);
      for (int j = 0; j < 4; j++)
        cw_r2d_arc(V(mark.x, mark.y), 43 + i * 6, 48 + i * 6, j * 1.571f - .21f, j * 1.571f + .21f, 9, c);
    }
  }
}
static void hud(int i) {
  Lord *l = &g.l[i];
  int sign = i == 0 || i == 3 ? 1 : -1;
  float x = sign > 0 ? 0 : 1920, y = i < 2 ? 47 : 1031;
  cw_color c = C(team[i]);
  char text[64];
  snprintf(text, 64, "%s", names[i]);
  label(serif, text, x + sign * 133, y, 43, 2, c);
  if (l->human)
    snprintf(text, 64, "P%d", i + 1);
  else
    snprintf(text, 64, "CPU");
  label(sans, l->alive ? text : "OUT", x + sign * 298, y, 26, 1, CW_WHITE);
  for (int k = 0; k < SCORE; k++) {
    float xx = x + sign * (371 + 41 * k);
    diamond(xx, y, 24, C(0x070919ff));
    diamond(xx, y, 19, k < l->wins ? GOLD : alpha(c, .43));
    if (k < l->wins)
      diamond(xx, y, 9, CW_WHITE);
  }
  if (!l->alive)
    return;
  if (l->ammo) {
    jewel(x + sign * 509, y, 3, 23);
    if (l->ammo > 1)
      jewel(x + sign * 554, y, 3, 23);
  } else
    for (int k = 0; k < 3; k++)
      disc(x + sign * (501 + k * 18), y, 5, k < l->hits % 3 ? GOLD : alpha(c, .42f));
  float tx = x + sign * 673;
  if (notice[i]) {
    label(sans, rune_name[effect[i]], tx, y, 21, 1, effect[i] == MOLOTOV || effect[i] == SMALL ? C(0xff876aff) : GOLD);
  } else {
    int power[] = {l->size_ticks > 0 ? WIDE : SMALL, FIRE, SMITE};
    int ticks[] = {l->size_ticks < 0 ? -l->size_ticks : l->size_ticks, l->fire, l->smite};
    float dx = -48;
    for (int j = 0; j < 3; j++)
      if (ticks[j]) {
        jewel(tx + dx, y - 6, power[j], 16);
        float ratio = (float)ticks[j] / (j == 0 ? (l->size_ticks > 0 ? 720 : 480) : j == 1 ? 270 : 2);
        rect(tx + dx, y + 17, 38 * ratio, 5, 1, C(rune_color[power[j]]));
        dx += 48;
      }
  }
}
static void star(void) {
  if (g.rainbow_ticks) {
    int n = RAINBOW_TICKS - g.rainbow_ticks;
    for (int j = n < 19 ? n : 19; j > 1; j--) {
      Pt t = screen_at(second[j], 24);
      float z = 1 - j * .045f;
      disc(t.x, t.y, 15 * z, alpha(C(prism[(j / 2 + clock_t / 4) % 7]), z * .94f));
    }
    Pt p = screen_at(g.rainbow.ball, 24);
    cw_r2d_arc(V(p.x, p.y), 24, 27, -1.571f, -1.571f + 6.283f * g.rainbow_ticks / RAINBOW_TICKS, 50, CW_WHITE);
  }
  cw_color c = g.owner < 0 ? GOLD : C(team[g.owner]);
  for (int j = 19; j >= 1; j--) {
    Pt p = screen_at(trail[j], 24);
    float z = (20 - j) / 20.f;
    disc(p.x, p.y, 13 * z, alpha(c, z * .65f));
  }
  Pt ball = screen_at(g.ball, 24);
  float x = ball.x, y = ball.y;
  halo(x, y, g.charged ? 185 : 125, alpha(c, .52f));
  if (g.charged)
    cw_r2d_circle_lines(V(x, y), 26, 2, 36, GOLD);
  if (g.caught >= 0) {
    Pt n = aim(&g);
    for (int j = 1; j <= 12; j++) {
      Pt q = screen_at((Pt){g.ball.x + n.x * (25 + j * 20), g.ball.y + n.y * (25 + j * 20)}, 24);
      disc(q.x, q.y, 5 - j * .22f, GOLD);
    }
    cw_r2d_arc(V(x, y), 32, 36, -1.571f, 4.712f - g.held * .0349f, 40, CW_WHITE);
  }
}
static void card(float w, float h) {
  rect(960, 550, w + 22, h + 23, 34, C(0x05071399));
  rect(960, 540, w + 6, h + 6, 28, GOLD);
  rect(960, 540, w, h, 27, C(0x101929ff));
  cw_r2d_round_rect_lines(cw_rect_make(969 - w / 2, 549 - h / 2, w - 18, h - 18), 19, 8, 2, C(0x916944ff));
  for (int i = -1; i <= 1; i += 2) {
    diamond(960 + i * w / 2, 540, 36, GOLD);
    diamond(960 + i * w / 2, 540, 23, INK);
  }
}

static void gallery(int argc, const char **argv, cw_reply *r) {
  art = argc > 1 ? argv[1][0] - '0' : 0;
  if (art < 0 || art > 4)
    art = 0;
  cw_reply_printf(r, "{\"art\":%d}", art);
}
static void wordmark(float y, float scale) {
  float h = 116 * scale;
  for (int i = 6; i >= 0; i -= 2)
    label(serif, "CROWNFALL", 960, y + i * scale, h, 3 * scale, i == 0 ? C(0xffedbaff) : i == 2 ? GOLD : C(0x713213ff));
  for (int s = -1; s <= 1; s += 2) {
    rect(960 + s * 218 * scale, y + 101 * scale, 361 * scale, 2 * scale, 0, GOLD);
    diamond(960 + s * 404 * scale, y + 101 * scale, 6 * scale, GOLD);
  }
  diamond(960, y + 101 * scale, 16 * scale, GOLD);
  diamond(960, y + 101 * scale, 10 * scale, C(0xab301bff));
}
static void draw(void *u, double alpha_time) {
  (void)u;
  (void)alpha_time;
  cw_r2d_begin(NULL);
  for (int k = 0; k < 46; k++) {
    float u = fmodf(k * 759.27f + 6 * sinf(clock_t * .018f + k * 4.f), 1920),
          v = 980 - fmodf(k * 491.7f + clock_t *(.34f + .015f * k), 875);
    float light = (sinf(k * 6.72f + clock_t * .032f) + 1) * .32f;
    halo(u, v, 15 + k % 7, alpha(GOLD, light));
    disc(u, v, 1 + k % 2, alpha(GOLD, light));
  }
  char text[96];
  if (!title) {
    for (int j = 0; j < 2; j++) {
      rect(960, 49 + 982 * j, 1920, 98, 0, C(0x060e19ed));
      rect(960, 98 + 884 * j, 1830, 3, 1, C(0xa47942ff));
      for (int side = -1; side <= 1; side += 2)
        diamond(960 + side * 345, 98 + 884 * j, 15, GOLD);
    }
    for (int i = 0; i < 4; i++) {
      halo(i == 0 || i == 3 ? 165 : 1755, i < 2 ? 18 : 1062, 485, alpha(C(team[i]), .26f));
      fortress(i);
      hud(i);
    }
    snprintf(text, sizeof(text), "ROUND  %02d", g.round);
    label(serif, text, 960, 45, 36, 4, GOLD);
  }
  bool incoming = false, burning = false, drops = false;
  for (int k = 0; k < ITEMS; k++) {
    Orb *a = &g.items[k];
    if (!a->kind)
      continue;
    bool shot = a->kind == SHOT || a->kind == MOLOTOV, bad = a->kind == SMALL;
    Pt item = prop_point(a), gate = screen_at(a->gate, 24);
    cw_color c = C(rune_color[a->kind]);
    float dx = a->gate.x - a->p.x, dy = a->gate.y - a->p.y;
    if (g.l[a->to].human && dx * a->v.x + dy * a->v.y > 0) {
      if (a->kind == MOLOTOV)
        burning = true;
      else if (shot)
        incoming = true;
      else
        drops = true;
      float r = 20 + 2 * sinf(clock_t * .17f);
      cw_r2d_circle_lines(V(gate.x, gate.y), r + 2, 5, 32, INK);
      cw_r2d_circle_lines(V(gate.x, gate.y), r, 3, 32, c);
      if (shot || bad) {
        const char *word = a->kind == MOLOTOV ? "FIRE" : shot ? "BLOCK" : "DODGE";
        float yy = gate.y + (gate.y < 540 ? 42 : -42);
        rect(gate.x, yy, 80, 25, 7, INK);
        label(sans, word, gate.x, yy, 17, 1, c);
      } else
        jewel(gate.x, gate.y, a->kind, 13);
    }
    if (shot) {
      // A tapered plume follows the actual path, including the bottle arc.
      for (int j = 28; j > 0; j--) {
        float age = j * .42f;
        if (age > a->age)
          continue;
        Orb prev = *a;
        float delta = a->kind == MOLOTOV ? 27 + a->distance * age / 85.f : 35 + age * 12;
        prev.age -= age;
        prev.p.x -= a->v.x * delta;
        prev.p.y -= a->v.y * delta;
        Pt t = prop_point(&prev);
        float u = j / 28.f, w = 1 - u, r = 3 + 8 * w;
        float phase = clock_t * .24f + j * 2.4f + k;
        t.x += u * 14 * sinf(phase);
        t.y += u * 10 * cosf(phase) - u * u * 20;
        if (j > 12)
          disc(t.x, t.y, 7 + 6 * u, alpha(C(0xb4b3b7ff), w * .36f));
        halo(t.x, t.y, 48 + 24 * w, alpha(C(0xff550cff), .17f * w));
        disc(t.x, t.y, r * .74f, alpha(j < 7 ? C(0xffec82ff) : C(0xff5716ff), w * w));
        if (j % 3 == 0)
          disc(t.x + 18 * cosf(phase), t.y + 15 * sinf(phase), 2, alpha(GOLD, w));
      }
    }
  }
  for (int j = 0; j < 360; j++) {
    Spark *p = sparks + j;
    if (p->life <= 0)
      continue;
    float z = p->life / p->max;
    sprite((cw_texture){0}, p->x, p->y, 4 + 8 * z, 2 + 6 * z, p->life * .18f, alpha(p->c, z));
  }
  if (title) {

    if (art == 4) {
      rect(960, 540, 1920, 1080, 0, C(0x000000ff));
      wordmark(480, 2);
    } else if (art == 1) {
      wordmark(98, .76f);
      label(serif, "Four houses", 960, 848, 34, 3, GOLD);
      label(serif, "One crown", 960, 916, 44, 3, CW_WHITE);
    } else if (!art) {
      label(serif, "Four houses    /    One crown", 960, 184, 30, 5, GOLD);
      wordmark(305, 1);
      rect(960, 618, 726, 229, 18, C(0x060c16df));
      cw_r2d_round_rect_lines(cw_rect_make(597, 503, 726, 229), 18, 8, 2, C(0xb99058ff));
      label(serif, "First to three crowns", 960, 555, 37, 1, GOLD);
      prompt("{slide_left} {slide_right}  Ride the wall     {catch}  Hold to catch", 960, 596, 29);
      label(sans, "Release to smash through the enemy walls", 960, 681, 28, 0, CW_WHITE);
      rect(960, 827, 410, 88, 38, GOLD);
      rect(960, 827, 404, 82, 38, C(0x163d50ff));
      prompt("{catch}  Start match", 960, 801, 38);
      label(sans, "1 to 4 players    /    Join on any pad", 960, 942, 27, 1, GOLD);
      if (saved_wins) {
        snprintf(text, sizeof(text), "Matches won    %d", saved_wins);
        label(sans, text, 960, 990, 24, 1, CW_WHITE);
      }
    }
  } else {
    if (g.state == LIVE || g.state == SERVE)
      star();
    if (g.state == SERVE) {
      rect(960, 396, 452, 74, 15, C(0x050d1dde));
      label(serif, "Get ready", 960, 390, 46, 3, GOLD);
      snprintf(text, sizeof(text), "CPU level %d    /    First to three", g.skill + 1);
      rect(960, 657, 498, 58, 14, C(0x050d1dde));
      label(sans, text, 960, 652, 27, 1, CW_WHITE);
      if (g.round == 1) {
        label(sans, "Collect", 864, 797, 24, 1, C(0xb2ffdfff));
        label(sans, "Dodge", 1238, 797, 24, 1, C(0xffb19fff));
      }
    }
    for (int i = 0; i < 4; i++)
      for (int j = 0; j < WALL; j++) {
        Stone *b = &g.l[i].wall[j];
        if (!b->hit)
          continue;
        float t = 1 - b->hit / 22.f;
        cw_r2d_circle_lines(V(screen_at(b->p, 28).x, screen_at(b->p, 28).y), 12 + t * 53, 3 * (1 - t), 28,
                            alpha(GOLD, (1 - t) * .78f));
      }
    if (g.state >= RESULT) {
      card(660, 290);
      label(serif, g.state == WON ? "Match champion" : "Round winner", 960, 460, 36, 3, GOLD);
      label(serif, names[g.winner], 960, 527, 65, 2, C(team[g.winner]));
      if (g.state == WON)
        prompt("{catch}  Rematch", 960, 605, 31);
      else
        label(sans, "The walls rise again", 960, 616, 28, 0, CW_WHITE);
    }
    if (cw_shell_prompts_shown()) {
      if (watching())
        prompt(skip ? "Fast forward" : "{catch}  Fast forward", 960, 1009, 27);
      else if (g.caught >= 0 && g.l[g.caught].human)
        prompt("{tilt_up} {tilt_down}  Aim     Release {catch} to strike", 960, 1009, 27);
      else if (burning)
        label(sans, "Molotov   /   Block to save your wall", 960, 1031, 24, 0, GOLD);
      else if (incoming)
        prompt("Block   /   Tap {catch} to steal", 960, 1009, 24);
      else if (drops)
        label(sans, "Collect power-ups   /   Dodge the minus", 960, 1031, 24, 0, GOLD);
      else if (g.alive == 2 && g.state == LIVE)
        prompt("Every third return hits hard    {cast} Fire", 960, 1009, 22);
      else if (g.age < 450 && g.round == 1)
        prompt("{catch}  Hold to catch     {cast}  Fire after 3 returns", 960, 1009, 25);
      else
        prompt("{catch}  Catch     {cast}  Fire     {pause}  Pause", 960, 1009, 26);
    }
  }
  cw_r2d_end();
  cw_shell_draw();
}
static void init(void *u) {
  (void)u;
  cw_project_load_input();
  cw_quality_full_resolution(true);
  left = cw_action_find("slide_left");
  right = cw_action_find("slide_right");
  up = cw_action_find("tilt_up");
  down = cw_action_find("tilt_down");
  grab = cw_action_find("catch");
  cast = cw_action_find("cast");
  serif = cw_font_load("fonts/Cinzel.ttf", &(cw_font_desc){.sdf_padding = 8});
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){.title = "Crownfall",
                                 .max_players = 4,
                                 .shared_screen = true,
                                 .prompts_setting = true,
                                 .game_save_size = sizeof(int),
                                 .game_save_version = 1,
                                 .start = begin,
                                 .menu_update = menu,
                                 .font = serif,
                                 .accent = GOLD});
  saved_wins = *(int *)cw_shell_game_save();
  glow = cw_texture_load("glow.png", NULL);
  for (int i = 0; i < 10; i++) {
    char path[32];
    snprintf(path, 32, "cue%d.ogg", i);
    cue[i] = cw_sound_load(path, &(cw_sound_desc){.mode = CW_SOUND_SAMPLE, .max_voices = 3});
  }
  cw_sound music = cw_sound_load("court.ogg", &(cw_sound_desc){.mode = CW_SOUND_SAMPLE, .loop = true});
  cw_audio_play(music, &(cw_play_desc){.volume = .33f, .loop = true, .bus = cw_shell_music_bus(), .priority = 10});
  cw_debug_command("gallery", "gallery 0..4 for launcher captures", gallery);
  cw_debug_i32("game.seed", &match_seed);
  cw_debug_i32("game.rainbow", &g.rainbow_ticks);
  cw_debug_i32("game.p4_fire", &g.l[3].fire);
  cw_debug_i32("game.playing", &playing);
  cw_debug_i32("game.skip", &skip);
  cw_debug_i32("game.p1_ammo", &g.l[0].ammo);
  cw_debug_i32("game.p1_size", &g.l[0].size_ticks);
  cw_debug_i32("game.p1_fire", &g.l[0].fire);
  cw_debug_i32("game.blocked", &g.blocked);
  cw_debug_i32("game.missed", &g.missed);
  cw_debug_i32("game.age", &g.age);
  cw_debug_i32("game.round", &g.round);
  cw_debug_i32("game.phase", &g.state);
  cw_debug_i32("game.humans", &joiners);
  cw_debug_i32("game.level", &g.skill);
  cw_debug_i32("game.broken", &g.broken);
  cw_debug_i32("game.caught", &g.caught);
  cw_debug_i32("game.held", &g.held);
  cw_debug_i32("game.alive", &g.alive);
  cw_debug_i32("game.returns", &g.returns);
  cw_debug_i32("game.claims", &g.claims);
  cw_debug_i32("game.charges", &charges);
  cw_debug_i32("game.wins", &saved_wins);
  cw_debug_i32("game.winner", &g.winner);
  cw_debug_f32("star.x", &g.ball.x);
  cw_debug_f32("star.y", &g.ball.y);
  static const char *const keys[] = {"rail.1", "rail.2", "rail.3", "rail.4", "human.1", "human.2", "human.3", "human.4"};
  for (int i = 0; i < 4; i++) {
    cw_debug_i32(keys[i], positions + i);
    cw_debug_i32(keys[i + 4], human + i);
  }
}
cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
  static cw_app_desc a = {.title = "Crownfall",
                          .width = 1920,
                          .height = 1080,
                          .debug = true,
                          .init = init,
                          .warmup = arena_init,
                          .fixed_update = fixed,
                          .render = draw,
                          .touch_pointer = false};
  cw_project_apply_app(&a);
  a.save = cw_shell_save_region();
  a.save_size = cw_shell_save_region_size();
  return cw_scene_app("scenes/main.cwscene", &a);
}
