#include <string.h>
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
static cw_texture crew, foes, city, street, forge, garden, items, glow, maps[CHAPTERS], bosses, relics,
    contraband, barons;
static bool mirrored;
static cw_action buttons[ACTIONS];
static int art, record, played;
static const char *names[] = {"Ruffles",  "Fizz", "Pip",     "Mabel",  "Sir Honks", "Buck",
                              "Whiskers", "Fuse", "Clawdia", "Brutus", "Grub",      "Baron von Bin"};
static const char *places[] = {"North Bridge",  "Bottle Bridge", "Glasshouse Road",
                               "Tire Gardens",  "Neon Pier",     "Foundry Guard",
                               "The Big Wheel", "Canal Road",    "The Foundry"};
static const char *power[] = {"Fork of Fury", "Tin Plate",  "Pizza Crust",
                              "Espresso",     "Barbed Lid", "Soda Pop"};
static const char *effect[] = {"+4 attack",      "+3 armor",          "+25 health",
                               "Faster attacks", "+9 counter damage", "+25 starting rally"};
static const char *callout[] = {"Snatch", "Dive bomb", "Claw rush", "Body slam", "Acid spray", "Bin tax"};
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
  // The tail next to the lance crosses the nominal portrait boundary.
  if (k == GOOSE) {
    l = 506;
    r = 1012;
  }
  if (k == MEDIC)
    r = 505;
  if (k == TANK)
    l = 1026;
  int top = cell / 3 * 512 + 2, h = 508;
  if (k >= 6) {
    l += 42;
    r -= 42;
    top += k >= 9 ? 19 : 40;
    h = 418;
  }
  cw_rect source = cw_rect_make(l + 1, top, r - l - 2, h);
  cw_texture sheet = k < 6 ? crew : foes;
  // Brutus and the Baron have their own higher resolution portrait sheet.
  if (k == DOG || k == BOAR) {
    sheet = barons;
    source = k == DOG ? cw_rect_make(37, 108, 772, 772) : cw_rect_make(843, 0, 930, 886);
  }
  if (g.chapter >= FONDUE && g.mode != TITLE && k == opponent(8, 0, g.night)) {
    sheet = bosses;
    source = cw_rect_make((g.chapter - FONDUE) * 724 + 2, 2, 720, 720);
  }
  cw_r2d_sprite(&(cw_sprite){.texture = sheet,
                             .src = source,
                             .pos = {x, y},
                             .size = {w, w},
                             .rotation = rot,
                             .pivot = {.5f, .5f},
                             .color = color,
                             .flip_x = mirrored,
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
#include "knights.inc"
#include "story.inc"
static void home(void) {
  if (book && !art) {
    court();
    return;
  }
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
  panel(960, 978, 1040, 141, GOLD);
  if (record) {
    char night[96];
    snprintf(night, sizeof night, "{left}    Night %d    /    %s    {right}", g.night + 1,
             chapterName[g.chapter]);
    prompt(night, 960, 921, 32);
  } else
    txt("The Baron wants your crown. Defend the block.", 960, 950, 30, CREAM);
  prompt(record ? "{order}   Continue the reign       {special}   Meet the knights"
                : "{order}   Rally the crew       {special}   Meet the knights",
         960, 987, 32);
}
static int district(void) { return g.stage * 2 + g.route; }
#include "battlefield.inc"
#include "diorama.inc"
static void item(int p, float x, float y, float size) {
  cw_r2d_sprite(&(cw_sprite){.texture = items,
                             .src = cw_rect_make(p % 3 * 512 + 1, p / 3 * 512 + 1, 510, 510),
                             .pos = {x, y},
                             .size = {size, size},
                             .pivot = {.5f, .5f},
                             .color = CW_WHITE});
}
static void cards(void) {
  panel(960, 108, 1220, 147, GOLD);
  heading("Spoils of war", 960, 81, 57);
  txt("Raiding party beaten. Pick an upgrade for every squad.", 960, 145, 30, MINT);
  for (int i = 0; i < 3; i++) {
    int p = g.offers[i];
    float x = 435 + 525 * i, y = i == g.pick ? 487 : 514;
    cw_color tint = i == g.pick ? GOLD : C(0x797795ff);
    if (i == g.pick)
      halo(x, y, 780, alpha(GOLD, .35f));
    panel(x, y, 470, 544, tint);
    txt("ARMY UPGRADE", x, y - 222, 28, tint);
    halo(x, y - 25, 405, C(colors[p]));
    item(p, x, y - 23 + 6 * sinf(clock_s() * 2 + i), 283);
    heading(power[p], x, y + 162, 40);
    txt(effect[p], x, y + 222, 31, MINT);
  }
  panel(960, 930, 1560, 192, GOLD);
  int pick = g.offers[g.pick];
  int speaker = g.crew[g.attacker][pick % 2];
  actor(speaker, 307, 931, 152, 0, CW_WHITE, false);
  char quip[160];
  snprintf(quip, sizeof quip, "%s    \"%s\"", names[speaker], pitch(pick));
  txt(quip, 1024, 888, 33, CREAM);
  if (g.recruit >= 0) {
    snprintf(quip, sizeof quip,
             "{left} {right}  Choose     {order}  Take prize     {special}  Recruit %s to %s instead",
             names[g.recruit], callsign[g.vacancy]);
    prompt(quip, 985, 953, 29);
  } else
    prompt("{left} {right}   Choose         {order}   Take prize", 960, 953, 31);
}
#include "command.inc"
static void fighter(int i) {
  Unit u = g.u[i];
  if (!u.hp && !u.wound)
    return;
  bool boss = i == 3 && g.stage == 4;
  float w = sizeOf(i);
  float x = fx(i), y = fy(i);
  float lunge = sinf(3.14159f * u.lunge / 27), side = i < 3 ? 1 : -1;
  float hit = sinf(3.14159f * u.wound / 28), move = boss ? 19 : 31;
  if (u.amount < 0)
    hit = 0;
  if (u.lunge && fx(u.target) != x)
    side = fx(u.target) > x ? 1 : -1;
  x += side * (move * lunge - 32 * hit);
  float foot = y + w * (u.kind == BUG ? .36f : u.kind >= RAT && u.kind < DOG ? .41f : .45f);
  float rot = side * (lunge * .19f - hit * .15f + .023f * sinf(i + clock_s() * 4));
  float opacity = u.hp ? 1 : u.wound / 28.f;
  y -= lunge * (g.chapter == LUNA ? 42 : 24) + (g.chapter == LUNA ? 14 : 5) * pulse(i);
  cw_color tint = u.hp ? CW_WHITE : alpha(CW_WHITE, opacity);
  sprite(glow, x, foot, w * 1.5f, 62, 0, C(0x090625ee));
  if (g.tactics && i == g.chosen)
    halo(x, y, w * 1.6f, alpha(GOLD, .7f));
  if (g.enemy == i)
    halo(x, y, w * 1.63f, alpha(threat(&g) ? MINT : ROSE, .68f));
  if (g.guard && i < 3)
    halo(x, y, w * 1.65f, alpha(MINT, .55f));
  mirrored = (side < 0) == (u.kind < RAT);
  actor(u.kind, x, y, w, rot, tint, false);
  mirrored = false;
  if (!u.hp)
    return;
  float a = fx(i), b = y - w * .48f - 14;
  cw_color col = i < 3 ? MINT : ROSE;
  rect(a, b, 193, 21, 10, INK);
  float hp = 181.f * u.hp / u.max;
  rect(a + (hp - 181) / 2, b, hp, 11, 4, col);
  if (!g.tactics && g.enemy >= 0 && g.target == i) {
    cw_color block = threat(&g) ? MINT : GOLD;
    diamond(a, b - 32, 26, INK);
    diamond(a, b - 32, 18, block);
  }
}
static void strikeFx(int i) {
  Unit u = g.u[i];
  if (u.lunge && u.hp) {
    float t = 1 - u.lunge / 27.f, a = fx(i), b = fy(i), x = fx(u.target), y = fy(u.target);
    if (u.kind < RAT)
      signature(u.kind, t, a, b, x, y);
    else
      incoming(u.kind, t, a, b, x, y, i >= 3 && g.perfect > 0);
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
// Leave the ruling readable after the stamp itself bounces away.
static int rulingTicks, rulingSlot;
static void updateRuling(void) {
  if (g.mode != FIGHT) {
    rulingTicks = 0;
    return;
  }
  if (g.tactics)
    return;
  if (rulingTicks)
    rulingTicks--;
  if (g.u[3].kind == BOAR && g.u[3].lunge == 9) {
    rulingSlot = g.perfect ? 3 : g.u[3].target;
    rulingTicks = 46;
  }
}
static void battle(void) {
  battlefield();
  tiles();
  int order[] = {0, 1, 2, 3, 4, 5};
  for (int i = 1; i < 6; i++)
    for (int j = i; j > 0 && feet(order[j]).y < feet(order[j - 1]).y; j--) {
      int t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
    }
  for (int j = 0; j < 6; j++)
    fighter(order[j]);
  if (g.tactics) {
    commands();
    return;
  }
  for (int j = 0; j < 6; j++)
    strikeFx(order[j]);
  if (rulingTicks) {
    float sx = fx(rulingSlot), sy = fy(rulingSlot) + 112;
    float opacity = fminf(1, rulingTicks / 12.f);
    cw_color ink = alpha(rulingSlot == 3 ? MINT : ROSE, opacity);
    rect(sx, sy, 242, 77, 9, ink);
    rect(sx, sy, 230, 65, 6, alpha(INK, opacity));
    label(serif,
          g.chapter == COURT ? (rulingSlot == 3 ? "OVERRULED" : "GUILTY")
          : rulingSlot == 3  ? "DENIED"
                             : "FINED",
          sx, sy - 2, g.chapter == COURT ? 29 : 42, 2, ink);
  }
  if (g.burst) {
    float t = 1 - g.burst / 44.f;
    for (int j = 0; j < 60; j++) {
      float x = t * 2420 - 350 - j % 4 * 41, y = 270 + (j * 137) % 583;
      halo(x, y, 95, alpha(GOLD, .73f));
      diamond(x, y, 6 + j % 15, CREAM);
    }
  }
  panel(960, 83, 955, 129, C(0xbb934dff));
  if (g.enemy < 0)
    heading(g.chapter == CANAL ? places[district()]
            : g.stage == 4     ? postName[g.chapter][MILL]
                               : chapterName[g.chapter],
            960, 61, 50);
  char s[96];
  snprintf(s, sizeof s, "%s     /     %s     /     %d counters", callsign[g.attacker],
           g.support >= 0 ? "Reinforced" : "Solo", g.parries);
  if (g.enemy < 0)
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
  if (g.flash || g.joining || g.treatTime) {
    panel(262, 97, 428, 91, MINT);
    txt(g.treatTime        ? (const char *[]){"Everyone gets fondue!", "Frozen solid!",
                                              "Zero gravity soda!"}[g.chapter - FONDUE]
        : g.joining        ? "Reinforcements en route"
        : g.bonus & BLOCK  ? "Buck intercepts!"
        : g.bonus & PULL   ? "Plunger pull!"
        : g.bonus & AMBUSH ? "Ambush!"
        : g.bonus & FLANK  ? "Flank!"
                           : "High ground",
        262, 97, 31, MINT);
  }
  if ((g.perfect || g.burst) && occupant(&g, 3) < 0) {
    if (g.burst)
      snprintf(s, sizeof s, "Royal rush");
    else
      snprintf(s, sizeof s, "Parry  x%d", g.combo);
    panel(960, 226, 364, 88, GOLD);
    heading(s, 960, 224, 43);
  }
  if (g.enemy >= 0) {
    int k = g.u[g.enemy].kind;
    bool now = threat(&g);
    cw_color tint = now ? MINT : GOLD;
    snprintf(s, sizeof s, "%s    /    %s",
             g.enemy == 3 && g.stage == 4 && g.chapter >= FONDUE
                 ? (const char *[]){"Hot dip", "Express post", "Shred rush"}[g.chapter - FONDUE]
             : k == BOAR && g.chapter == COURT         ? "Objection!"
             : k == DOG && g.chapter == LAUNDRY        ? "Tumble dry"
             : k == BOAR && g.u[3].hp * 2 < g.u[3].max ? "Late fees"
                                                       : callout[k - RAT],
             names[g.u[g.target].kind]);
    txt(s, 960, 54, 33, CREAM);
    txt(g.guard      ? "BLOCKING"
        : g.cooldown ? "Recovering"
        : now        ? "GUARD NOW"
                     : "Get ready",
        738, 108, 34, tint);
    rect(1130, 108, 464, 18, 8, C(0x54536aff));
    rect(1280, 108, 159, 18, 8, MINT);
    diamond(1360 - 460 * fminf(1, g.wind / 52.f), 108, 27, CREAM);
  }
  panel(960, 977, 1780, 141, C(0xbe945aff));
  prompt("{order}   Guard on green", 307, 943, 31);
  prompt(g.focus == 100 ? "{special}   Rush ready!" : "{special}   Royal rush", 777, 943, 31);
  prompt("{plan}   Tactics", 1630, 943, 31);
  txt("Move and target", 1630, 1011, 27, MINT);
  prompt("{back}   Rotate", 1260, 943, 31);
  txt(g.guard      ? "Blocking"
      : g.cooldown ? "Recovering"
                   : "Counter ready",
      307, 1011, 27, g.cooldown ? GOLD : MINT);
  rect(777, 1010, 322, 26, 12, C(0x53536bff));
  if (g.focus)
    rect(621 + 1.56f * g.focus, 1010, 3.12f * g.focus, 17, 7, g.focus == 100 ? GOLD : MINT);
  txt(g.rotate           ? "Regrouping"
      : count(&g, 0) > 1 ? "Swap the lead"
                         : "Last stand",
      1260, 1011, 27, g.rotate ? GOLD : DIM);
}
static void result(void) {
  if (g.mode == WON) {
    sceneCard(true);
    return;
  }
  panel(960, 535, 1190, 870, GOLD);
  heading("Curbside defeat", 960, 200, 74);
  actor(opponent(8, 0, g.night), 960, 492, 413, -.04f, CW_WHITE, false);
  char s[140];
  snprintf(s, sizeof s, "Night %d     /     %d battles won     /     %d counters", g.night + 1, g.clashes,
           g.parries);
  txt(s, 960, 751, 32, MINT);
  txt("Guard your keep and keep squads close for reinforcements.", 960, 819, 32, CREAM);
  prompt("{order}   Try this night again", 960, 886, 36);
}
static void draw(void *u, double interp) {
  (void)u;
  (void)interp;
  bool board = !art && (g.mode == MAP || g.mode == CONTACT || g.mode == FIGHT);
  if (board)
    drawDistrict();
  cw_r2d_begin(board ? &(cw_r2d_pass_desc){.clear = false} : NULL);
  if (g.mode == TITLE || art)
    home();
  else if (g.mode == STORY)
    sceneCard(false);
  else if (g.mode == MAP || g.mode == CONTACT)
    battlefield();
  else if (g.mode == FIGHT)
    battle();
  else {
    sprite(g.chapter != CANAL ? maps[g.chapter]
           : g.stage == 4     ? forge
           : g.stage % 2      ? garden
                              : street,
           960, 540, 1920, 1080, 0, CW_WHITE);
    rect(960, 540, 1920, 1080, 0, C(0x10092090));
    sparks(39, 931);
    if (g.mode == LOOT)
      cards();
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
  book = page = villains = 0;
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
  g.heldKeys = 0;
  for (int i = 0; i < ACTIONS; i++) {
    if (cw_action_just_pressed(0, buttons[i]))
      mask |= 1 << i;
    if (cw_action_pressed(0, buttons[i]))
      g.heldKeys |= 1 << i;
  }
  if (g.mode == TITLE && (book || (mask & (1 << SPECIAL)))) {
    if (mask & (1 << SPECIAL | 1 << BACK)) {
      book = !book;
      page = villains = 0;
    } else if (mask & (1 << PLAN)) {
      villains ^= 1;
      page = 0;
    } else
      page = (page + 6 + !!(mask & (1 << RIGHT)) - !!(mask & (1 << LEFT))) % 6;
    if (mask)
      play(0, 10 + page, .3f, false);
    mask = 0;
  }
  if (g.mode == TITLE && record) {
    int direction = !!(mask & (1 << RIGHT)) - !!(mask & (1 << LEFT));
    if (direction)
      reset(&g, (g.night + record + 1 + direction) % (record + 1));
  }
  int old = g.mode;
  step(&g, mask);
  camera();
  updateRuling();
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
  const char *keys[] = {"left", "right", "up", "down", "order", "special", "back", "plan", "closer", "wider"};
  for (int i = 0; i < ACTIONS; i++)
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
  maps[CANAL] = cw_texture_load("field.png", NULL);
  maps[LAUNDRY] = cw_texture_load("wash.png", NULL);
  maps[COURT] = cw_texture_load("court.png", NULL);
  maps[FONDUE] = cw_texture_load("fondue.png", NULL);
  maps[FREEZE] = cw_texture_load("freeze.png", NULL);
  maps[LUNA] = cw_texture_load("luna.png", NULL);
  bosses = cw_texture_load("bosses.png", NULL);
  cw_debug_i32("game.progress", &g.progress);
  cw_debug_i32("game.chapter", &g.chapter);
  cw_debug_i32("game.evidence", &g.evidence);
  cw_debug_i32("game.news", &g.news);
  city = cw_texture_load("city.png", NULL);
  street = cw_texture_load("street.png", NULL);
  forge = cw_texture_load("forge.png", NULL);
  garden = cw_texture_load("garden.png", NULL);
  items = cw_texture_load("items.png", NULL);
  barons = cw_texture_load("barons.png", NULL);
  contraband = cw_texture_load("contraband.png", NULL);
  cw_debug_i32("game.raiders", &villains);
  relics = cw_texture_load("relics.png", NULL);
  instruments();
  cw_debug_i32("game.ruling", &rulingTicks);
  cw_debug_i32("game.stamp", &rulingSlot);
  cw_debug_i32("game.book", &book);
  cw_debug_i32("game.page", &page);
  cw_debug_i32("map.routed", &g.routed);
  cw_debug_i32("map.siege", &g.siege);
  cw_debug_u32("board.triangles", &boardTriangles);
  cw_debug_u32("board.skipped", &boardSkipped);
  cw_debug_i32("map.zoom", &g.zoom);
  cw_debug_i32("map.clock", &g.clock);
  cw_debug_i32("map.held", &g.held);
  cw_debug_i32("map.selected", &g.selected);
  cw_debug_i32("map.plan", &g.plan);
  cw_debug_i32("map.follow", &g.follow);
  cw_debug_i32("map.stock", &g.stock);
  cw_debug_i32("map.breach", &g.breach);
  cw_debug_i32("map.support", &g.support);
  cw_debug_i32("map.clashes", &g.clashes);
  cw_debug_i32("map.moving", &g.army[0].moving);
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
  cw_debug_i32("game.tactics", &g.tactics);
  cw_debug_i32("game.aim", &g.aim);
  cw_debug_i32("game.orders", &g.orders);
  cw_debug_i32("game.recruit", &g.recruit);
  cw_debug_i32("game.moves", &g.moves);
  cw_debug_i32("game.editing", &g.editing);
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
                          .shutdown = finishDistrict,
                          .fixed_update = fixed,
                          .render = draw};
  cw_project_apply_app(&a);
  a.save = cw_shell_save_region();
  a.save_size = cw_shell_save_region_size();
  return cw_scene_app("scenes/main.cwscene", &a);
}
