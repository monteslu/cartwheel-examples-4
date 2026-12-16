#include "match.h"
#include <math.h>
#include <string.h>
#define PI 3.14159265f
static const int sx[] = {1, -1, -1, 1}, sy[] = {1, 1, -1, -1};
static float limit(float n, float a, float b) { return n < a ? a : n > b ? b : n; }
static Pt add(Pt a, Pt b, float t) { return (Pt){a.x + b.x * t, a.y + b.y * t}; }
static float dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }
static Pt unit(Pt a) {
  float m = sqrtf(dot(a, a));
  return m < .0001f ? (Pt){1, 0} : (Pt){a.x / m, a.y / m};
}
static Pt turn(Pt n, float t) { return (Pt){n.x * cosf(t) - n.y * sinf(t), n.y * cosf(t) + n.x * sinf(t)}; }
static float rnd(Match *g) {
  g->rng = 1664525 * g->rng + 1013904223;
  return (g->rng >> 8) / 16777216.f;
}
Pt corner(int i, float x, float y) { return (Pt){sx[i] > 0 ? x : W - x, sy[i] > 0 ? y : H - y}; }
static void event(Match *g, Pt p, int k, int i) {
  if (g->count < 24)
    g->events[g->count++] = (Event){p, k, i};
}
static Shield along(int i, float s, float len) {
  // A straight run, a quarter circle, then the short side of the keep.
  float x = 65 + s, y = 310, a = 0;
  if (s > 415) {
    a = limit((s - 415) / 100, 0, PI / 2);
    x = 480 + 100 * sinf(a);
    y = 210 + 100 * cosf(a) - fmaxf(0, s - 415 - 50 * PI);
  }
  return (Shield){corner(i, x, y), {sx[i] * sinf(a), sy[i] * cosf(a)}, len};
}
static void prepare(Match *g) {
  g->round++;
  g->skill = g->round > 7 ? 6 : g->round - 1;
  g->alive = 4;
  g->owner = g->caught = g->last = g->winner = -1;
  g->held = g->immune = g->time = g->age = g->broken = g->returns = g->claims = 0;
  g->charged = false;
  g->state = SERVE;
  g->ball = (Pt){W / 2, H / 2};
  g->v = (Pt){0};
  memset(g->items, 0, sizeof(g->items));
  for (int i = 0; i < 4; i++) {
    Lord *l = &g->l[i];
    *l = (Lord){.s = 355, .target = 355, .wins = l->wins, .human = l->human, .alive = true};
    l->shield = along(i, l->s, 138);
    int k = 0;
    for (int j = 0; j < 3; j++) {
      for (int x = 0; x < 8; x++)
        l->wall[k++] = (Stone){corner(i, 32 + x * 64, 142 + 33 * j), 64, 33, 1, 0, 0};
      for (int y = 0; y < 6; y++)
        l->wall[k++] = (Stone){corner(i, 347 + 66 * j, 10.5f + 21 * y), 66, 21, 1, 0, 0};
    }
    for (int j = 0; j < 4; j++) {
      int n;
      do
        n = (int)(rnd(g) * WALL);
      while (l->wall[n].rune);
      l->wall[n].rune = j + 1;
    }
  }
}
void new_match(Match *g, uint32_t seed, int mask) {
  *g = (Match){.rng = seed};
  for (int i = 0; i < 4; i++)
    g->l[i].human = (mask >> i) & 1;
  prepare(g);
}
static int enemy(Match *g, int from) {
  int best = -1;
  for (int j = 1; j < 4; j++) {
    int i = (j + from) % 4;
    if (g->l[i].alive && (best < 0 || g->l[i].wins > g->l[best].wins))
      best = i;
  }
  return best;
}
static float speed(Match *g) { return limit(720 + g->returns * 21 + g->age * .043f + g->skill * 16, 720, 1440); }
static Pt trajectory(Pt n) {
  n = unit(n);
  if (fabsf(n.y) < .19f)
    n.y = copysignf(.19f, n.y);
  if (fabsf(n.x) < .19f)
    n.x = copysignf(.19f, n.x);
  return unit(n);
}
static void launch(Match *g, Pt n) { g->v = add((Pt){0}, trajectory(n), speed(g)); }
Pt aim(const Match *g) {
  if (g->caught < 0)
    return unit(g->v);
  const Lord *l = &g->l[g->caught];
  return trajectory(turn(l->shield.n, l->tilt));
}
static void release(Match *g) {
  g->charged = true;
  g->v = add((Pt){0}, aim(g), speed(g));
  g->last = g->caught;
  g->immune = 10;
  event(g, g->ball, THROW, g->caught);
  g->l[g->caught].cool = 420;
  g->caught = -1;
}
static void remove_lord(Match *g, int i) {
  if (!g->l[i].alive)
    return;
  g->l[i].alive = false;
  g->alive--;
  event(g, corner(i, KX, KY), FALL, i);
  if (g->caught == i)
    release(g);
  if (g->alive == 1) {
    for (int j = 0; j < 4; j++)
      if (g->l[j].alive) {
        g->winner = j;
        g->time = 0;
        g->state = ++g->l[j].wins >= SCORE ? WON : RESULT;
        event(g, corner(j, KX, KY), VICTORY, j);
      }
  }
}
static void orb(Match *g, Pt p, int kind, int to) {
  if (to < 0)
    return;
  for (int k = 0; k < ITEMS; k++)
    if (!g->items[k].kind) {
      g->items[k] = (Orb){.p = p, .kind = kind, .to = to};
      return;
    }
}
static void smash(Match *g, int i, Stone *b) {
  b->hp = 0;
  b->hit = 22;
  g->broken++;
  event(g, b->p, HIT, i);
  if (b->rune && g->owner >= 0 && g->l[g->owner].alive) {
    int target = b->rune == SMALL || b->rune == FIRE ? i : g->owner;
    orb(g, b->p, b->rune, target);
  }
}
static void magic(Match *g) {
  for (int k = 0; k < ITEMS; k++) {
    Orb *a = &g->items[k];
    if (!a->kind)
      continue;
    Lord *l = &g->l[a->to];
    if (!l->alive) {
      a->kind = 0;
      continue;
    }
    Pt dest = l->shield.p;
    Stone *best = 0;
    if (a->kind == 5) {
      float min = 1e9;
      for (int j = 0; j < WALL; j++)
        if (l->wall[j].hp) {
          Pt d = add(l->wall[j].p, a->p, -1);
          float ds = dot(d, d);
          if (ds < min) {
            min = ds;
            best = &l->wall[j];
          }
        }
      dest = best ? best->p : corner(a->to, KX, KY);
    }
    Pt d = add(dest, a->p, -1);
    a->age++;
    a->v = unit(d);
    a->p = add(a->p, a->v, a->kind == 5 ? 24 : 11);
    if (dot(d, d) > 28 * 28 && a->age < 210)
      continue;
    event(g, dest, BONUS, a->to);
    g->claims++;
    switch (a->kind) {
    case WIDE:
      l->size_ticks = 720;
      break;
    case SMALL:
      l->size_ticks = -600;
      break;
    case BOLT:
      l->ammo = 2;
      break;
    case FIRE:
      l->fire = 300;
      break;
    case 5:
      if (best) {
        for (int j = 0; j < WALL; j++) {
          Stone *b = &l->wall[j];
          Pt delta = add(b->p, dest, -1);
          if (b->hp && dot(delta, delta) < 80 * 80) {
            b->rune = 0;
            smash(g, a->to, b);
          }
        }
      } else
        remove_lord(g, a->to);
      break;
    }
    a->kind = 0;
    if (g->state != LIVE)
      return;
  }
}
static Pad bot(Match *g, int i) {
  Lord *l = &g->l[i];
  float skill = g->skill / 18.f;
  if (--l->think <= 0) {
    l->think = 24 - (int)(skill * 20) + rnd(g) * 4;
    l->error = (rnd(g) * 2 - 1) * (193 - 230 * skill);
    l->wants = rnd(g) < .08f + skill * .78f;
    Pt local = corner(i, g->ball.x, g->ball.y), v = {g->v.x * sx[i], g->v.y * sy[i]};
    float best = 1e9;
    l->target = 390;
    // Predict crossings of the actual curved rail, including a rebound off the rim.
    for (int t = 0; t <= 5 + (int)(skill * 31); t += 2) {
      for (int k = 0; k <= 32; k++) {
        Pt p = along(0, k * PATH / 32.f, 0).p;
        Pt d = add(local, p, -1);
        float cost = dot(d, d) + t * 90;
        if (cost < best) {
          best = cost;
          l->target = k * PATH / 32.f + l->error;
        }
      }
      local = add(local, v, 1 / 30.f);
      if (local.x < R || local.x > W - R)
        v.x = -v.x;
      if (local.y < R || local.y > H - R)
        v.y = -v.y;
    }
    if (best > 320 * 320)
      l->target = 390 + l->error;
  }
  if (g->caught == i) {
    int j = enemy(g, i);
    Pt dir = unit(add(corner(j, KX, KY), g->ball, -1)), n = l->shield.n;
    l->tilt = limit(atan2f(n.x * dir.y - n.y * dir.x, dot(n, dir)) + l->error * .006f, -1.16f, 1.16f);
    return (Pad){.grab = g->held < 57 - g->skill * 4};
  }
  return (Pad){.slide = limit((l->target - l->s) / 32, -1, 1) * (.245f + skill * 1.18f) * sx[i],
               .grab = l->wants,
               .cast = l->ammo && rnd(g) < .005f + skill * .017f};
}
static void shields(Match *g, Pad pads[4]) {
  for (int i = 0; i < 4; i++) {
    Lord *l = &g->l[i];
    if (!l->alive)
      continue;
    Pad c = l->human ? pads[i] : bot(g, i);
    if (l->cool)
      l->cool--;
    if (l->fire)
      l->fire--;
    l->size_ticks += (l->size_ticks < 0) - (l->size_ticks > 0);
    float ds = c.slide * sx[i];
    // Release along the exact dotted path drawn on the previous frame.
    if (g->caught == i && l->human && !c.grab)
      ds = 0;
    else if (g->caught == i && l->human)
      l->tilt = limit(l->tilt - c.tilt * .046f * sy[i], -1.16f, 1.16f);
    else if (fabsf(ds) < .1f && fabsf(c.tilt) > .1f)
      ds = -c.tilt * sy[i];
    float margin = l->size_ticks > 0 ? 42 : 8;
    l->s = limit(l->s + ds * 19, margin, PATH - margin);
    float shrink = limit(1 - (g->age - 2100) / 1600.f, 0.52f, 1);
    l->shield = along(i, l->s, shrink * (l->size_ticks > 0 ? 204 : l->size_ticks < 0 ? 96 : 138));
    if (g->caught == i) {
      g->ball = add(l->shield.p, l->shield.n, R + 16);
      if (!c.grab || ++g->held >= 180)
        release(g);
    }
    if (g->state == LIVE && c.cast && l->ammo) {
      l->ammo--;
      orb(g, l->shield.p, 5, enemy(g, i));
    }
    l->hold = c.grab;
  }
}
static void move(Match *g) {
  if (g->immune)
    g->immune--;
  // Six small steps keep the fastest star inside the thinnest brick at contact.
  for (int s = 0; s < 6 && g->caught < 0 && g->state == LIVE; s++) {
    Pt p = add(g->ball, g->v, 1 / 360.f);
    if (p.x < R || p.x > W - R)
      g->v.x = -g->v.x;
    if (p.y < R || p.y > H - R)
      g->v.y = -g->v.y;
    p.x = limit(p.x, R, W - R);
    p.y = limit(p.y, R, H - R);
    g->ball = p;
    for (int i = 0; i < 4; i++) {
      Lord *l = &g->l[i];
      if (!l->alive)
        continue;
      Shield h = l->shield;
      Pt n = h.n, t = {n.y, -n.x}, d = add(p, h.p, -1);
      float u = limit(dot(d, t), -h.length * .5f, h.length * .5f);
      Pt off = add(d, t, -u);
      if (l->wear < 2 && !(g->immune && i == g->last) && dot(off, off) < (R + 13) * (R + 13) && dot(off, g->v) < 0) {
        g->charged = false;
        g->owner = g->last = i;
        g->immune = 7;
        g->returns++;
        l->hits++;
        if (l->hits % 3 == 0 && l->ammo < 2)
          l->ammo++;
        if (g->age >= 60 * 50)
          l->wear++;
        if (l->wear < 2 && l->hold && !l->cool && !l->fire && dot(n, d) > 0) {
          g->caught = i;
          g->held = 0;
          l->tilt = 0;
          g->ball = add(h.p, n, R + 16);
          event(g, p, GRAB, i);
          return;
        }
        Pt normal = unit(off);
        Pt out = add(g->v, normal, -2 * dot(g->v, normal));
        launch(g, turn(out, .62f * u / h.length));
        event(g, p, PARRY, i);
        break;
      }
      d = add(p, corner(i, KX, KY), -1);
      if (dot(d, d) < 57 * 57) {
        remove_lord(g, i);
        launch(g, d);
        break;
      }
      for (int j = 0; j < WALL; j++) {
        Stone *b = &l->wall[j];
        if (!b->hp)
          continue;
        d = add(p, b->p, -1);
        Pt q = {d.x - limit(d.x, -b->w / 2, b->w / 2), d.y - limit(d.y, -b->h / 2, b->h / 2)};
        if (dot(q, q) > R * R || dot(q, g->v) >= 0)
          continue;
        Pt normal = unit(q);
        if (!g->charged)
          launch(g, add(g->v, normal, -2 * dot(g->v, normal)));
        smash(g, i, b);
        if (g->charged) {
          g->charged = false;
          for (int k = 0; k < WALL; k++) {
            Stone *other = &l->wall[k];
            Pt delta = add(other->p, b->p, -1);
            if (other->hp && dot(delta, delta) < 86 * 86)
              smash(g, i, other);
          }
        }
        break;
      }
    }
  }
}
void tick(Match *g, Pad pads[4]) {
  g->count = 0;
  g->time++;
  for (int i = 0; i < 4; i++)
    if (pads[i].join)
      g->l[i].human = true;
  if (g->state == RESULT) {
    if (g->time > 155)
      prepare(g);
    return;
  }
  if (g->state == WON)
    return;
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < WALL; j++)
      if (g->l[i].wall[j].hit)
        g->l[i].wall[j].hit--;
  shields(g, pads);
  if (g->state == SERVE) {
    if (g->time < 108)
      return;
    int i = (int)(rnd(g) * 4);
    Pt goal = corner(i, 100 + rnd(g) * 350, 95);
    // The first serve teaches a solo player to catch before asking them to chase.
    int lone = -1, count = 0;
    for (int k = 0; k < 4; k++)
      if (g->l[k].human)
        lone = k, count++;
    if (g->round == 1 && count == 1)
      goal = corner(lone, 420, 310);
    launch(g, add(goal, g->ball, -1));
    g->state = LIVE;
    event(g, g->ball, THROW, -1);
  }
  g->age++;
  if (g->caught < 0)
    move(g);
  if (g->state != LIVE)
    return;
  magic(g);
  // Overtime strips the walls. Every subsequent serve homes in on a remaining crown.
  if (g->state != LIVE)
    return;
  if (g->age >= 60 * 35 && g->age % 20 == 0) {
    for (int i = 0; i < 4; i++)
      if (g->l[i].alive)
        for (int j = WALL - 1; j >= 0; j--) {
          Stone *b = &g->l[i].wall[j];
          if (b->hp) {
            b->rune = 0;
            smash(g, i, b);
            break;
          }
        }
  }
  if (g->age >= 60 * 50 && g->age % 126 == 0 && g->caught < 0 && g->state == LIVE) {
    int i = enemy(g, g->owner >= 0 ? g->owner : (int)(rnd(g) * 4));
    Pt heading = unit(add(corner(i, KX, KY), g->ball, -1));
    g->v = add((Pt){0}, heading, speed(g));
  }
}
