#include "campaign.h"
#include "cartwheel/audio.h"
#include "cartwheel/quality.h"
#include "cartwheel/core.h"
#include "cartwheel/debug.h"
#include "cartwheel/input.h"
#include "cartwheel/project.h"
#include "cartwheel/prompt.h"
#include "cartwheel/render2d.h"
#include "cartwheel/scene_file.h"
#include "cartwheel/shell.h"
#include "cartwheel/ui.h"
#include <math.h>
#include <stdio.h>
#define C cw_hex
#define V cw_v2
#define GOLD C(0xffcc61ff)
#define CREAM C(0xfff3cbff)
#define INK C(0x110f26ff)
#define MINT C(0x60f7cdff)
#define ROSE C(0xff655fff)
#define DIM C(0xbebaddff)
static Run g;
static cw_font serif, sans;
static cw_texture crew, foes, city, street, forge, garden, items, glow;
static cw_action buttons[7];
static int art, record, played;
static const char *names[] = {"Ruffles",  "Fizz", "Pip",     "Mabel",  "Sir Honks", "Buck",
                              "Whiskers", "Fuse", "Clawdia", "Brutus", "Grub",      "The Collector"};
static const char *role[] = {"King", "Alchemist", "Archer", "Medic", "Lancer", "Bulwark"};
static const char *skill[] = {"Double damage to foes below one third health.",
                              "Poisons the entire enemy crew.",
                              "Picks off the weakest enemy first.",
                              "Restores health to the most wounded ally.",
                              "Delays attacks with a mighty honk.",
                              "Shrugs off nine damage from each direct hit."};
static const char *places[] = {"Burger Keep", "Bottle Bridge", "Ivy Court",  "Tire Gardens",   "Neon Pier",
                               "Can Alley",   "The Big Wheel", "Scrap Market", "The Last Pickup"};
static const char *power[] = {"Fork of Fury", "Tin Plate",  "Pizza Crust",
                              "Espresso",     "Barbed Lid", "Soda Pop"};
static const char *effect[] = {"+4 attack",      "+3 armor",          "+25 health",
                               "Faster attacks", "+9 counter damage", "+25 starting rally"};
static const char *flavor[] = {"Still has ketchup on it.", "May contain beans.",
                               "The good kind of stale.",  "No sleep till garbage day.",
                               "Do not lick the rim.",     "Now with extra bubbles."};
static const char *callout[] = {"Snatch", "Dive bomb", "Claw rush", "Body slam", "Acid spray", "Compactor"};
static const unsigned colors[] = {0xff6650ff, 0xb7fc54ff, 0xffb534ff, 0xc49cffff, 0xffdc70ff, 0x44e6d0ff};
static float clock_s(void) { return g.tick / 60.f; }
static float pulse(float phase) { return .5f + .5f * sinf(clock_s() * 3 + phase); }
#include "music.h"
static cw_color alpha(cw_color c, float a) {
  c.a = a;
  return c;
}
static void sprite(cw_texture tex, float x, float y, float w, float h, float rot, cw_color c) {
  cw_r2d_sprite(&(cw_sprite){
      .texture = tex, .pos = {x, y}, .size = {w, h}, .rotation = rot, .pivot = {.5f, .5f}, .color = c});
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
static void txt(const char *s, float x, float y, float sz, cw_color color) {
  label(sans, s, x, y, sz, 0, color);
}
static void heading(const char *s, float x, float y, float sz) { label(serif, s, x, y, sz, 1, CREAM); }
static void panel(float x, float y, float w, float h, cw_color trim) {
  rect(x, y + 6, w + 4, h + 5, 21, C(0x08091496));
  rect(x, y, w, h, 19, trim);
  rect(x, y, w - 5, h - 5, 17, C(0x111126fc));
}
static void line(float x, float y, float a, float b, float w, cw_color c) {
  sprite((cw_texture){0}, (x + a) / 2, (y + b) / 2, hypotf(a - x, b - y), w, atan2f(b - y, a - x), c);
}
static void actor(int k, float x, float y, float w, float rot, cw_color color, bool mirror) {
  // One square per portrait. Keep the endcaps of the neighbouring weapons out.
  int cell = k % 6;
  int l = cell % 3 * 512, r = l + 512;
  int top = cell / 3 * 512 + 2, h = 508;
  if (k >= 6) {
    l += 42;
    r -= 42;
    top += k >= 9 ? 19 : 40;
    h = 418;
  }
  cw_r2d_sprite(&(cw_sprite){.texture = k < 6 ? crew : foes,
                             .src = cw_rect_make(l + 1, top, r - l - 2, h),
                             .pos = {x, y},
                             .size = {w, w},
                             .rotation = rot,
                             .pivot = {.5f, .5f},
                             .color = color,
                             .flip_y = mirror});
}
static void sparks(int n, float floor) {
  for (int i = 0; i < n; i++) {
    float t = fmodf(i * .618034f + clock_s() * (.05f + .007f * (i % 9)), 1);
    float x = fmodf(113 * i * i + 71 * i + 41.f, 1920) + 29 * sinf(i + 6 * t);
    float y = floor - t * (320 + ((i * 53) % 340));
    float s = sinf(t * 3.14159f) * (2 + i % 5);
    halo(x, y, 6 * s, alpha(GOLD, s * .08f));
    diamond(x, y, s, CREAM);
  }
}
static void titlemark(float x, float y, float scale) {
  for (int i = 0; i < 2; i++) {
    const char *s = i ? "KINGDOMS" : "TRASH";
    float z = scale * (i ? 96 : 137), v = y + (i ? 64 : -53) * scale;
    for (int j = 9; j >= 0; j -= 3)
      label(serif, s, x, v + j * scale, z, 4 * scale,
            j == 0   ? (i ? GOLD : CREAM)
            : j == 3 ? C(0x9e4624ff)
                     : INK);
  }
}
static void home(void) {
  if (art == 4) {
    rect(960, 540, 1920, 1080, 0, C(0x000000ff));
    titlemark(960, 540, 2.42f);
    return;
  }
  sprite(city, 960, 540, 1920, 1080, 0, C(0x9992baff));
  if (art == 3)
    return;
  rect(960, 540, 1920, 1080, 0, C(0x14102455));
  halo(960, 635, 1350, C(0xff7c37aa));
  if (art == 2) {
    actor(KING, 960, 540, 975, -.08f, CW_WHITE, false);
    return;
  }
  if (art == 1) {
    actor(KING, 960, 687, 686, -.025f, CW_WHITE, false);
    titlemark(960, 226, .99f);
    return;
  }
  for (int i = -2; i <= 2; i++) {
    int k = (int[]){MEDIC, SCOUT, KING, GOOSE, SKUNK}[i + 2];
    float x = 960 + i * 361;
    if (i == 0)
      continue;
    int outer = i == -2 || i == 2;
    actor(k, x, outer ? 650 : 557, outer ? 414 : 518, .02f * sinf(clock_s() * 2 + i), CW_WHITE, false);
  }
  actor(KING, 960, 625 + 4 * sinf(clock_s() * 2), 632, -.03f, CW_WHITE, false);
  sparks(62, 975);
  panel(960, 173, 948, 280, C(0xc88c48ff));
  titlemark(960, 158, 1.17f);
  panel(960, 978, 790, 141, GOLD);
  if (record) {
    char night[96];
    snprintf(night, sizeof night, "{left}    Night %d    {right}", g.night + 1);
    prompt(night, 960, 921, 32);
  } else
    txt("Garbage day is coming. Defend the block.", 960, 950, 30, CREAM);
  prompt(record ? "{order}   Continue the reign" : "{order}   Rally the crew", 960, 988, 34);
}
static int district(void) { return g.stage * 2 + g.route; }
static void routeMap(void) {
  const int xs[] = {280, 576, 787, 908, 1155, 1260, 1370, 1584, 1740};
  const int ys[] = {305, 521, 264, 775, 370, 737, 221, 620, 342};
  sprite(city, 960, 540, 1920, 1080, 0, CW_WHITE);
  rect(960, 540, 1920, 1080, 0, C(0x100d2938));
  float x = 225, y = 798;
  for (int stage = 0; stage < 5; stage++) {
    int chosen = stage * 2 + (stage < g.stage ? g.history[stage] : g.route);
    if (stage <= g.stage) {
      int n = stage == g.stage && stage != 4 ? 2 : 1;
      for (int j = 0; j < n; j++) {
        int k = j ? chosen ^ 1 : chosen;
        line(x, y, xs[k], ys[k], 11, INK);
        line(x, y, xs[k], ys[k], 6, j ? DIM : stage < g.stage ? MINT : GOLD);
      }
      if (stage < g.stage) {
        x = xs[chosen];
        y = ys[chosen];
      }
    }
  }
  disc(x, y, 55, INK);
  actor(g.squad[0], x, y, 101, 0, CW_WHITE, false);
  for (int i = 0; i < 9; i++) {
    if (i / 2 < g.stage)
      continue;
    float a = xs[i], b = ys[i];
    if (i / 2 > g.stage) {
      disc(a, b, 19, INK);
      diamond(a, b, 16, GOLD);
      continue;
    }
    bool selected = i == district();
    float r = selected ? 70 + 4 * pulse(0) : 48;
    if (selected)
      halo(a, b, 302, GOLD);
    disc(a, b, r + 6, INK);
    disc(a, b, r + 2, selected ? GOLD : DIM);
    disc(a, b, r - 5, INK);
    actor(opponent(i, 0, g.night), a, b, 1.7f * r, 0, CW_WHITE, false);
    panel(a, b - r - 29, 258, 53, selected ? GOLD : DIM);
    txt(places[i], a, b - r - 29, 29, selected ? GOLD : CREAM);
  }
  char s[120];
  snprintf(s, sizeof s, "Night %d    /    District %d of 5", g.night + 1, g.stage + 1);
  panel(960, 65, 760, 89, GOLD);
  heading(s, 960, 63, 37);
  panel(960, 958, 1488, 185, GOLD);
  heading(places[district()], 960, 910, 43);
  if (g.stage == 4)
    txt("Stop the garbage truck before it empties the kingdom.", 960, 963, 31, CREAM);
  else {
    snprintf(s, sizeof s, "Claim %s    /    %s for the whole crew", power[bonus(&g)], effect[bonus(&g)]);
    txt(s, 960, 963, 31, MINT);
  }
  prompt(g.stage < 4 ? "{up} {down}   Choose route         {order}   Set formation"
                     : "{order}   Set formation",
         960, 995, 30);
}
static void item(int p, float x, float y, float size) {
  cw_r2d_sprite(&(cw_sprite){.texture = items,
                             .src = cw_rect_make(p % 3 * 512 + 1, p / 3 * 512 + 1, 510, 510),
                             .pos = {x, y},
                             .size = {size, size},
                             .pivot = {.5f, .5f},
                             .color = CW_WHITE});
}
static void cards(bool loot) {
  int pick = loot ? g.pick : g.slot;
  panel(960, 108, 1220, 147, GOLD);
  heading(loot ? "Spoils of war" : "Assemble your crew", 960, 81, 57);
  char s[180];
  if (loot)
    snprintf(s, sizeof s, "%s secured. Choose one more prize.", power[bonus(&g)]);
  else
    snprintf(s, sizeof s, "%s    /    %s, %s and %s", places[district()], names[g.u[3].kind],
             names[g.u[4].kind], names[g.u[5].kind]);
  txt(s, 960, 145, 30, MINT);
  for (int i = 0; i < 3; i++) {
    int p = g.offers[i];
    bool hero = !loot || p >= RECRUIT;
    int k = loot ? p - RECRUIT + MEDIC : g.squad[i];
    float x = 435 + 525 * i, y = i == pick ? 487 : 514;
    cw_color tint = i == pick ? GOLD : C(0x797795ff);
    if (i == pick)
      halo(x, y, 780, alpha(GOLD, .35f));
    panel(x, y, 470, 544, tint);
    txt(loot ? (hero ? "RECRUIT" : "CREW UPGRADE")
             : ((const char *[]){"FRONT   /   First hit", "MIDDLE   /   Support", "REAR   /   +4 attack"})[i],
        x, y - 222, 28, tint);
    if (hero) {
      halo(x, y - 31, 409, alpha(C(colors[k]), .52f));
      actor(k, x, y - 23, 314, sinf(clock_s() * 2 + i) * .023f, CW_WHITE, false);
      heading(names[k], x, y + 162, 44);
      if (loot)
        snprintf(s, sizeof s, "%s", role[k]);
      else
        snprintf(s, sizeof s, "%d health    /    %d attack", g.u[i].max, g.u[i].attack + (i == 2 ? 4 : 0));
      txt(s, x, y + 222, 28, MINT);
    } else {
      cw_color tint2 = C(colors[p]);
      halo(x, y - 25, 405, tint2);
      item(p, x, y - 23 + 6 * sinf(clock_s() * 2 + i), 283);
      heading(power[p], x, y + 162, 40);
      txt(effect[p], x, y + 222, 31, MINT);
    }
  }
  panel(960, 930, 1560, 192, GOLD);
  int prize = g.offers[pick];
  const char *desc =
      loot ? (prize < RECRUIT ? flavor[prize] : skill[MEDIC + prize - RECRUIT]) : skill[g.squad[pick]];
  txt(desc, 960, 888, 36, CREAM);
  prompt(
      loot
          ? "{left} {right}   Choose         {order}   Take prize"
          : "{left} {right}   Slot      {up} {down}   Change fighter      {back}   Map      {order}   Battle",
      960, 953, 31);
}
static float fx(int i) { return (float[]){610, 363, 208, 1310, 1557, 1712}[i]; }
static float fy(int i) { return (float[]){639, 450, 711}[i % 3]; }
static void fighter(int i) {
  Unit u = g.u[i];
  if (!u.hp && !u.wound)
    return;
  bool boss = u.kind == TRUCK;
  float w = boss ? 461 : i % 3 == 0 ? 361 : 286;
  float x = fx(i), y = fy(i);
  float lunge = sinf(3.14159f * u.lunge / 27), side = i < 3 ? 1 : -1;
  float hit = sinf(3.14159f * u.wound / 28), move = boss ? 55 : 130;
  if (u.amount < 0)
    hit = 0;
  x += side * (move * lunge - 32 * hit);
  float foot = y + w * (u.kind >= DOG ? .36f : u.kind >= RAT ? .41f : .45f);
  float rot = side * (lunge * .19f - hit * .15f + .023f * sinf(i + clock_s() * 4));
  float opacity = u.hp ? 1 : u.wound / 28.f;
  y -= lunge * 53 + 5 * pulse(i);
  cw_color tint = u.hp ? CW_WHITE : alpha(CW_WHITE, opacity);
  actor(u.kind, x, foot + w * .17f, w * .86f, -rot, alpha(C(0x99b9feff), opacity * .17f), true);
  sprite(glow, x, foot, w * 1.52f, 122, 0, C(0x05011bef));
  sprite(glow, x, foot, w * 1.35f, 68, 0, C(0x000000ee));
  if (g.enemy == i)
    halo(x, y, w * 1.63f, alpha(threat(&g) ? MINT : ROSE, .68f));
  if (g.guard && i < 3)
    halo(x, y, w * 1.65f, alpha(MINT, .55f));
  actor(u.kind, x, y, w, rot, tint, false);
  if (!u.hp)
    return;
  float a = fx(i), b = fy(i) - w * .5f - 19;
  cw_color col = i < 3 ? MINT : ROSE;
  rect(a, b, 193, 21, 10, INK);
  float hp = 181.f * u.hp / u.max;
  rect(a + (hp - 181) / 2, b, hp, 11, 4, col);
  if (g.enemy >= 0 && g.target == i) {
    cw_color block = threat(&g) ? MINT : GOLD;
    diamond(a, b - 32, 26, INK);
    diamond(a, b - 32, 18, block);
  }
}
static void strikeFx(int i) {
  Unit u = g.u[i];
  if (u.lunge && u.hp) {
    float t = 1 - u.lunge / 27.f, a = fx(i), b = fy(i), x = fx(u.target), y = fy(u.target);
    cw_color c = i < 3 ? C(colors[u.kind]) : ROSE;
    for (int j = 0; j < 15; j++) {
      float f = fminf(1, fmaxf(0, t * 1.85f - j * .028f));
      float px = a + (x - a) * f, py = b + (y - b) * f - 405 * f * (1 - f);
      float r = (16 - j) * sinf(3.14159f * t);
      if (f > 0 && f < 1) {
        halo(px, py, 6 * r, c);
        disc(px, py, r, 11 > j ? CREAM : c);
      }
    }
  }
  if (!u.wound)
    return;
  float t = 1 - u.wound / 28.f, x = fx(i), y = fy(i), a = sinf(3.14159f * t);
  cw_color c = u.amount < 0 ? MINT : GOLD;
  halo(x, y, 340, alpha(c, a * .43f));
  for (int j = 0; j < 18; j++) {
    float rad = j * 2.39996f, d = (71 + (j * 71) % 177) * t;
    float px = cosf(rad) * d, py = sinf(rad) * d;
    line(x + px, y + py, x + px * 1.25f, y + py * 1.25f, 6 * a, c);
  }
  char s[20];
  snprintf(s, sizeof s, "%+d", -u.amount);
  label(sans, s, x, y - 54 - 114 * t, 60, 0, c);
}
static void battle(void) {
  int order[] = {1, 4, 2, 5, 0, 3};
  for (int j = 0; j < 6; j++)
    fighter(order[j]);
  for (int j = 0; j < 6; j++)
    strikeFx(order[j]);
  if (g.burst) {
    float t = 1 - g.burst / 44.f;
    for (int j = 0; j < 60; j++) {
      float x = t * 2420 - 350 - j % 4 * 41, y = 270 + (j * 137) % 583;
      halo(x, y, 95, alpha(GOLD, .73f));
      diamond(x, y, 6 + j % 15, CREAM);
    }
  }
  panel(960, 83, 955, 129, C(0xbb934dff));
  heading(places[district()], 960, 61, 50);
  char s[96];
  snprintf(s, sizeof s, "District %d of 5       /       %d counters", g.stage + 1, g.parries);
  txt(s, 960, 117, 27, CREAM);
  float px = 1848;
  for (int i = 0; i < 6; i++)
    if (g.perks[i]) {
      disc(px, 78, 37, INK);
      item(i, px, 78, 59);
      if (g.perks[i] > 1) {
        snprintf(s, sizeof s, "%d", g.perks[i]);
        disc(px + 19, 105, 17, INK);
        txt(s, px + 19, 105, 26, GOLD);
      }
      px -= 71;
    }
  if (g.perfect || g.burst) {
    if (g.burst)
      snprintf(s, sizeof s, "Royal rush");
    else
      snprintf(s, sizeof s, "Parry  x%d", g.combo);
    panel(960, 226, 364, 88, GOLD);
    heading(s, 960, 224, 43);
  }
  if (g.enemy >= 0) {
    int k = g.u[g.enemy].kind;
    float y = 364;
    bool now = threat(&g);
    cw_color tint = now ? MINT : GOLD;
    panel(960, y, 291, 153, tint);
    txt(k == TRUCK && g.u[3].hp * 2 < g.u[3].max ? "Overdrive" : callout[k - RAT], 960, y - 46, 28, CREAM);
    txt(g.guard      ? "BLOCKING"
        : g.cooldown ? "Recovering"
        : now        ? "GUARD NOW"
                     : "Get ready",
        960, y + 1, 34, tint);
    rect(960, y + 45, 247, 14, 6, C(0x54536aff));
    rect(1041, y + 45, 83, 14, 6, MINT);
    diamond(1080 - 240 * g.wind / 52.f, y + 45, 22, CREAM);
  }
  panel(960, 977, 1410, 141, C(0xbe945aff));
  prompt("{order}   Guard on green", 535, 943, 31);
  prompt(g.focus == 100 ? "{special}   Rush ready!" : "{special}   Royal rush", 960, 943, 31);
  prompt("{back}   Rotate", 1400, 943, 31);
  txt(g.guard      ? "Blocking"
      : g.cooldown ? "Recovering"
                   : "Counter ready",
      535, 1011, 27, g.cooldown ? GOLD : MINT);
  rect(960, 1010, 322, 26, 12, C(0x53536bff));
  if (g.focus)
    rect(804 + 1.56f * g.focus, 1010, 3.12f * g.focus, 17, 7, g.focus == 100 ? GOLD : MINT);
  txt(g.rotate           ? "Regrouping"
      : count(&g, 0) > 1 ? "Swap the lead"
                         : "Last stand",
      1400, 1011, 27, g.rotate ? GOLD : DIM);
}
static void result(void) {
  bool win = g.mode == WON;
  panel(960, 535, 1190, 870, GOLD);
  heading(win ? "Long live the trash!" : "Curbside defeat", 960, 200, 74);
  actor(win ? KING : TRUCK, 960, 492, 413, -.04f, CW_WHITE, false);
  char s[140];
  snprintf(s, sizeof s, "Night %d     /     %d districts won     /     %d counters", g.night + 1,
           g.stage + win, g.parries);
  txt(s, 960, 751, 32, MINT);
  txt(win ? "The city is yours. Tomorrow they bring reinforcements."
          : "A perfect guard turns their strongest swing against them.",
      960, 819, 32, CREAM);
  prompt(win ? "{order}   Take on the next night" : "{order}   Try this night again", 960, 886, 36);
}
static void draw(void *u, double interp) {
  (void)u;
  (void)interp;
  cw_r2d_begin(NULL);
  if (g.mode == TITLE || art)
    home();
  else if (g.mode == MAP)
    routeMap();
  else {
    sprite(g.stage == 4 ? forge : g.stage % 2 ? garden : street, 960, 540, 1920, 1080, 0, CW_WHITE);
    if (g.mode != FIGHT)
      rect(960, 540, 1920, 1080, 0, C(0x10092090));
    sparks(39, 931);
    if (g.mode == FIGHT)
      battle();
    else if (g.mode == LOOT || g.mode == LINEUP)
      cards(g.mode == LOOT);
    else
      result();
  }
  cw_r2d_end();
  cw_shell_draw();
}
static void gallery(int argc, const char **argv, cw_reply *r) {
  art = argc > 1 ? argv[1][0] - '0' : 0;
  if (art < 0 || art > 4)
    art = 0;
  cw_reply_printf(r, "{\"art\":%d}", art);
}
static void begin(int players, void *u) {
  (void)players;
  (void)u;
  reset(&g, record);
}
static void menu(cw_shell_screen s, void *u) {
  (void)u;
  if (s == CW_SHELL_TITLE)
    cw_shell_start(1);
}
static void fixed(void *u, double dt) {
  (void)u;
  (void)dt;
  if (!cw_shell_update())
    return;
  int mask = 0;
  for (int i = 0; i < 7; i++)
    if (cw_action_just_pressed(0, buttons[i]))
      mask |= 1 << i;
  if (g.mode == TITLE && record) {
    int direction = !!(mask & (1 << RIGHT)) - !!(mask & (1 << LEFT));
    if (direction)
      reset(&g, (g.night + record + 1 + direction) % (record + 1));
  }
  int old = g.mode;
  step(&g, mask);
  score();
  played = g.tick;
  if (g.voice == 3 || g.voice == 7)
    cw_input_rumble(0, .13f, .25f, 64);
  if (old != WON && g.mode == WON && g.night + 1 > record) {
    record = g.night + 1;
    *(int *)cw_shell_game_save() = record;
    cw_shell_save_commit();
  }
}
static void init(void *u) {
  (void)u;
  cw_project_load_input();
  cw_quality_full_resolution(true);
  const char *keys[] = {"left", "right", "up", "down", "order", "special", "back"};
  for (int i = 0; i < 7; i++)
    buttons[i] = cw_action_find(keys[i]);
  serif = cw_font_load("fonts/Cinzel.ttf", &(cw_font_desc){.sdf_padding = 8});
  sans = cw_ui_font_sans();
  cw_prompt_set_font(sans);
  cw_shell_init(&(cw_shell_desc){.title = "Trash Kingdoms",
                                 .max_players = 1,
                                 .shared_screen = true,
                                 .prompts_setting = true,
                                 .game_save_size = sizeof(int),
                                 .game_save_version = 1,
                                 .start = begin,
                                 .menu_update = menu,
                                 .font = serif,
                                 .accent = GOLD});
  record = *(int *)cw_shell_game_save();
  if (record < 0 || record > 100000)
    record = 0;
  glow = cw_texture_load("glow.png", NULL);
  crew = cw_texture_load("crew.png", NULL);
  foes = cw_texture_load("foes.png", NULL);
  city = cw_texture_load("city.png", NULL);
  street = cw_texture_load("street.png", NULL);
  forge = cw_texture_load("forge.png", NULL);
  garden = cw_texture_load("garden.png", NULL);
  items = cw_texture_load("items.png", NULL);
  instruments();
  cw_debug_command("gallery", "gallery 0..4 for launcher art", gallery);
  cw_debug_i32("game.phase", &g.mode);
  cw_debug_i32("game.tick", &played);
  cw_debug_i32("game.stage", &g.stage);
  cw_debug_i32("game.route", &g.route);
  cw_debug_i32("game.parries", &g.parries);
  cw_debug_i32("game.wind", &g.wind);
  cw_debug_i32("game.focus", &g.focus);
  cw_debug_i32("game.front", &g.squad[0]);
  cw_debug_i32("game.hero", &g.u[0].hp);
  cw_debug_i32("game.foe", &g.u[3].hp);
  cw_debug_i32("game.lead", &g.u[0].kind);
  cw_debug_i32("game.rotate", &g.rotate);
  cw_debug_i32("game.night", &g.night);
}
cw_app_desc cw_main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  cw_scene_register_builtin_types();
  static cw_app_desc a = {.title = "Trash Kingdoms",
                          .width = 1920,
                          .height = 1080,
                          .debug = true,
                          .init = init,
                          .fixed_update = fixed,
                          .render = draw};
  cw_project_apply_app(&a);
  a.save = cw_shell_save_region();
  a.save_size = cw_shell_save_region_size();
  return cw_scene_app("scenes/main.cwscene", &a);
}
