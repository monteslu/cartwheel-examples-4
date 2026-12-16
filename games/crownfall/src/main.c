#include "match.h"
#include <math.h>
#include <stdio.h>
#include "cartwheel/audio.h"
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
static cw_texture court, glow, rulers, logo, shields, blocks;
static cw_action left, right, up, down, grab, cast;
static cw_sound cue[7];
static int clock_t, title, playing, mask, joiners, charges, saved_wins, positions[4], human[4];
static Pt trail[20];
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
    int n = e.kind == FALL ? 92 : e.kind == HIT ? 18 : 28;
    if (i < 2)
      sound(e.kind);
    if ((e.kind == PARRY || e.kind == GRAB) && g.l[e.who].hits % 3 == 0) {
      notice[e.who] = 68;
      effect[e.who] = 6;
    }
    if (e.kind == BONUS) {
      Lord *l = &g.l[e.who];
      notice[e.who] = 75;
      effect[e.who] = l->size_ticks == 720    ? WIDE
                      : l->size_ticks == -600 ? SMALL
                      : l->fire == 300        ? FIRE
                      : l->ammo == 2          ? BOLT
                                              : 5;
    }
    if (e.who >= 0 && g.l[e.who].human && (e.kind == GRAB || e.kind == PARRY || e.kind == FALL))
      cw_input_rumble(e.who, .25f, .19f, 65);
    for (int j = 0; j < n; j++) {
      float a = j * 2.39996f + clock_t, sp = 1 + (j * 27 % 17) * .47f, life = 20 + j % 20;
      sparks[at++ % 360] = (Spark){
          50 + e.p.x, 100 + e.p.y, cosf(a) * sp, sinf(a) * sp - 1, life, life, j % 4 && e.who >= 0 ? C(team[e.who]) : GOLD};
    }
  }
}
static void fresh(void) {
  skip = 0;
  for (int j = 0; j < 4; j++)
    notice[j] = 0;
  new_match(&g, 1547 + clock_t, mask);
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
  particles();
  joiners = charges = 0;
  for (int i = 0; i < 4; i++) {
    positions[i] = g.l[i].s;
    human[i] = g.l[i].human;
    joiners += human[i];
    charges += g.l[i].ammo;
  }
}
static void jewel(float x, float y, int kind, float r) {
  static const unsigned color[] = {0, 0x9effecff, 0xd796ffff, 0xffeb83ff, 0xff8048ff, 0xffeb83ff};
  cw_color c = C(color[kind]);
  diamond(x, y, r * 1.44f, INK);
  diamond(x, y, r * 1.19f, c);
  diamond(x, y, r * .95f, INK);
  if (kind <= 2) {
    rect(x, y, r, .19f * r, 1, c);
    if (kind == 1)
      rect(x, y, .19f * r, r, 1, c);
  } else if (kind == 4) {
    diamond(x, y, r * .57f, c);
    disc(x, y + 2, r * .19f, GOLD);
  } else {
    sprite((cw_texture){0}, x, y, r * .32f, r, .55f, c);
  }
}
static void portrait(int i, float x, float y, float size) {
  cw_r2d_sprite(&(cw_sprite){.texture = rulers,
                             .src = {(i == 1 || i == 2) ? 628 : 0, i >= 2 ? 628 : 0, 625, 625},
                             .pos = {x, y},
                             .pivot = {.5, .5},
                             .size = {size, size}});
}
static void rail(int i) {
  Lord *l = &g.l[i];
  Shield h = l->shield;
  float x = h.p.x + 50, y = h.p.y + 100, len = h.length + 26;
  float rot = atan2f(-h.n.x, h.n.y);
  cw_color c = l->fire ? C(0xff762eff) : C(team[i]);
  float a = cosf(rot), b = sinf(rot);
  for (int k = -1; k <= 1; k++)
    halo(x + k * a * len * .33f, y + k * b * len * .33f, 115, alpha(c, .55f));
  cw_rect src = {0, 103 + 278 * i, 1254, 227};
  for (int k = 1; k >= 0; k--)
    cw_r2d_sprite(&(cw_sprite){.texture = shields,
                               .src = src,
                               .pos = {x, y + k * 7},
                               .size = {len, 40},
                               .rotation = rot,
                               .pivot = {.5f, .5f},
                               .color = k ? C(0x05020abb) : CW_WHITE});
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
  if (l->fire > 0)
    jewel(x, y, 4, 21);
}
static void fortress(int i) {
  Lord *l = &g.l[i];
  cw_color c = C(team[i]);
  Pt p = corner(i, KX, KY);
  if (!l->alive) {
    rect(p.x + 50, p.y + 100, 205, 46, 15, C(0x050c17cc));
    label(serif, "FALLEN", p.x + 50, p.y + 98, 26, 4, c);
    return;
  }
  float x = p.x + 50, y = p.y + 100;
  halo(x, y, 250, alpha(c, .65f));
  disc(x, y + 4, 55, INK);
  cw_r2d_circle_lines(V(x, y), 54, 2, 56, GOLD);
  portrait(i, x, y - 4 + sinf(clock_t * .046f + i) * 2, 124);
  for (int j = 0; j < WALL; j++) {
    Stone *b = &l->wall[j];
    if (!b->hp)
      continue;
    rect(51 + b->p.x, 105 + b->p.y, b->w + 3, b->h + 2, 4, C(0x070914aa));
  }
  for (int j = 0; j < WALL; j++) {
    Stone *b = &l->wall[j];
    if (!b->hp)
      continue;
    // Different crops, brightness, orientation and stone for each place in the wall.
    unsigned k = (j + 1) * 2654435761u + i * 33679u;
    k ^= k >> 15;
    k *= 2246822519u;
    k ^= k >> 13;
    float shade = .78f + .22f * (k & 31) / 31.f;
    float inset = (k >> 5) % 56;
    float u = 20 + 482 * (k % 3) + ((k >> 12) & 1 ? inset : 0), v = 31 + 266 * i + (k >> 13) % 13;
    float dx = 50 + b->p.x, dy = 100 + b->p.y;
    cw_r2d_sprite(&(cw_sprite){.texture = blocks,
                               .src = {u, v, 443 - inset, 222 - (k >> 18) % 18},
                               .pos = {dx, dy},
                               .pivot = {.5, .5},
                               .size = {b->w + 1, b->h + 2},
                               .flip_x = (k >> 23) & 1,
                               .color = cw_rgba(shade, shade, shade, 1)});
    float dist = hypotf(g.ball.x - b->p.x, g.ball.y - b->p.y);
    if (!title && dist < 136)
      halo(dx, dy, 94, alpha(GOLD, .34f * (1 - dist / 136)));
  }
  for (int j = 0; j < WALL; j++)
    if (l->wall[j].hp && l->wall[j].rune)
      jewel(50 + l->wall[j].p.x, 99 + l->wall[j].p.y, l->wall[j].rune, 12);
  if (l->wear < 2)
    rail(i);
  if (g.age >= 3000 && l->wear < 2) {
    for (int k = 0; k < 2 - l->wear; k++)
      diamond(x - 10 + k * 20, y + 41, 12, GOLD);
  }
  if (notice[i]) {
    static const char *names[] = {"", "WIDER", "SHRUNK", "TWO CASTS", "BURNING", "BREACH", "CAST READY"};
    rect(x, y + 34, 166, 37, 10, INK);
    label(sans, names[effect[i]], x, y + 31, 22, 1, GOLD);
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
  if (l->ammo) {
    jewel(x + sign * 509, y, 3, 23);
    if (l->ammo > 1)
      jewel(x + sign * 554, y, 3, 23);
  } else if (l->alive)
    for (int k = 0; k < 3; k++)
      disc(x + sign * (501 + k * 18), y, 5, k < l->hits % 3 ? GOLD : alpha(c, .42f));
}
static void star(void) {
  cw_color c = g.owner < 0 ? GOLD : C(team[g.owner]);
  for (int j = 19; j >= 1; j--) {
    Pt p = trail[j];
    float z = (20 - j) / 20.f;
    disc(p.x + 50, p.y + 100, 15 * z, alpha(c, z * .65f));
  }
  float x = g.ball.x + 50, y = g.ball.y + 100;
  halo(x, y, g.charged ? 270 : 190, c);
  disc(x, y, 21, c);
  disc(x, y, 14, CW_WHITE);
  if (g.charged)
    cw_r2d_circle_lines(V(x, y), 26, 2, 36, GOLD);
  if (g.caught >= 0) {
    Pt n = aim(&g);
    for (int j = 1; j <= 12; j++)
      disc(x + n.x * (25 + j * 20), y + n.y * (25 + j * 20), 5 - j * .22f, GOLD);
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
static void draw(void *u, double alpha_time) {
  (void)u;
  (void)alpha_time;
  cw_r2d_begin(&(cw_r2d_pass_desc){.clear = true,
                                   .clear_color = INK,
                                   .virtual_width = 1920,
                                   .virtual_height = 1080,
                                   .scale = CW_SCALE_FIT,
                                   .scale_filter = CW_SCALE_FILTER_LINEAR});
  sprite(court, 960, 540, 1920, 1080, 0, CW_WHITE);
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
      rect(48 + j * 1824, 540, 3, 880, 1, C(0xa47942ff));
    }
    for (int i = 0; i < 4; i++) {
      halo(i == 0 || i == 3 ? 165 : 1755, i < 2 ? 18 : 1062, 485, alpha(C(team[i]), .26f));
      fortress(i);
      hud(i);
    }
    snprintf(text, sizeof(text), "ROUND  %02d", g.round);
    label(serif, text, 960, 45, 36, 4, GOLD);
  }
  for (int k = 0; k < ITEMS; k++) {
    Orb *a = &g.items[k];
    if (!a->kind)
      continue;
    float x = 50 + a->p.x, y = 100 + a->p.y;
    halo(x, y, 107, GOLD);
    jewel(x, y, a->kind, 24);
  }
  for (int j = 0; j < 360; j++) {
    Spark *p = sparks + j;
    if (p->life <= 0)
      continue;
    float z = p->life / p->max;
    sprite((cw_texture){0}, p->x, p->y, 4 + 8 * z, 2 + 6 * z, p->life * .18f, alpha(p->c, z));
  }
  if (title) {
    for (int i = 0; i < 4; i++) {
      float x = i == 0 || i == 3 ? 272 : 1648, y = (i < 2 ? 282 : 793) + 4 * sinf(clock_t * .029f + i * 2);
      halo(x, y, 678, alpha(C(team[i]), .74f));
      disc(x, y, 194, C(0x080e1ad7));
      cw_r2d_circle_lines(V(x, y), 193, 5, 96, GOLD);
      portrait(i, x, y, 419);
    }
    sprite(logo, 960, 316, 930, 310, 0, CW_WHITE);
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
  } else {
    if (g.state == LIVE || g.state == SERVE)
      star();
    if (g.state == SERVE) {
      rect(960, 396, 452, 74, 15, C(0x050d1dde));
      label(serif, "Get ready", 960, 390, 46, 3, GOLD);
      snprintf(text, sizeof(text), "CPU level %d    /    First to three", g.skill + 1);
      rect(960, 657, 498, 58, 14, C(0x050d1dde));
      label(sans, text, 960, 652, 27, 1, CW_WHITE);
    }
    for (int i = 0; i < 4; i++)
      for (int j = 0; j < WALL; j++) {
        Stone *b = &g.l[i].wall[j];
        if (!b->hit)
          continue;
        float t = 1 - b->hit / 22.f;
        cw_r2d_circle_lines(V(50 + b->p.x, 100 + b->p.y), 12 + t * 53, 3 * (1 - t), 28, alpha(GOLD, (1 - t) * .78f));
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
    if (g.age >= 2100 && g.state == LIVE) {
      rect(960, 137, 482, 48, 15, C(0x050a19e0));
      label(sans, g.age >= 3000 ? "Last stand   /   Two blocks each" : "Overtime   /   Walls crumbling", 960, 134, 25, 1,
            GOLD);
    }
    if (cw_shell_prompts_shown()) {
      if (watching())
        prompt(skip ? "Fast forward" : "{catch}  Fast forward", 960, 1009, 27);
      else if (g.caught >= 0 && g.l[g.caught].human)
        prompt("{tilt_up} {tilt_down}  Aim     Release {catch} to strike", 960, 1009, 27);
      else if (g.age < 450 && g.round == 1)
        prompt("{catch}  Hold to catch     {cast}  Cast after 3 returns", 960, 1009, 25);
      else
        prompt("{catch}  Catch     {cast}  Cast     {pause}  Pause", 960, 1009, 26);
    }
  }
  cw_r2d_end();
  cw_shell_draw();
}
static void init(void *u) {
  (void)u;
  cw_project_load_input();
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
  court = cw_texture_load("court.png", NULL);
  glow = cw_texture_load("glow.png", NULL);
  blocks = cw_texture_load("blocks.png", NULL);
  rulers = cw_texture_load("rulers.png", NULL);
  shields = cw_texture_load("shields.png", NULL);
  logo = cw_texture_load("crownfall.png", NULL);
  for (int i = 0; i < 7; i++) {
    char path[32];
    snprintf(path, 32, "cue%d.ogg", i);
    cue[i] = cw_sound_load(path, &(cw_sound_desc){.mode = CW_SOUND_SAMPLE, .max_voices = 3});
  }
  cw_sound music = cw_sound_load("court.ogg", &(cw_sound_desc){.mode = CW_SOUND_SAMPLE, .loop = true});
  cw_audio_play(music, &(cw_play_desc){.volume = .33f, .loop = true, .bus = cw_shell_music_bus(), .priority = 10});
  cw_debug_i32("game.playing", &playing);
  cw_debug_i32("game.skip", &skip);
  cw_debug_i32("game.age", &g.age);
  cw_debug_i32("game.round", &g.round);
  cw_debug_i32("game.phase", &g.state);
  cw_debug_i32("game.humans", &joiners);
  cw_debug_i32("game.level", &g.skill);
  cw_debug_i32("game.broken", &g.broken);
  cw_debug_i32("game.caught", &g.caught);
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
                          .fixed_update = fixed,
                          .render = draw,
                          .touch_pointer = false};
  cw_project_apply_app(&a);
  a.save = cw_shell_save_region();
  a.save_size = cw_shell_save_region_size();
  return cw_scene_app("scenes/main.cwscene", &a);
}
