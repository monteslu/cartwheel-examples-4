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
    g->events[g->count++] = (Event){p, k, i, 0};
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
  g->held = g->immune = g->time = g->age = g->broken = g->returns = g->claims = g->blocked = g->missed = 0;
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
    // Four marks per layer. Each castle has the same deck, independently shuffled.
    int deck[] = {WIDE, SMALL, BOLT, FIRE, MEND, SMITE, WIDE, SMALL, BOLT, FIRE, MEND, SMITE};
    for (int j = 0; j < 12; j++) {
      int pick = j + (int)(rnd(g) * (12 - j)), n;
      do
        n = 14 * (j / 4) + (int)(rnd(g) * 14);
      while (l->wall[n].rune);
      l->wall[n].rune = deck[pick];
      deck[pick] = deck[j];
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
// Aiming the shield along a different side selects a different opponent.
int target_for(const Match *g, int from) {
  Shield h = g->l[from].shield;
  int who = -1;
  float best = -2;
  for (int i = 0; i < 4; i++)
    if (i != from && g->l[i].alive) {
      float score = dot(h.n, unit(add(corner(i, KX, KY), h.p, -1)));
      if (score > best) {
        who = i;
        best = score;
      }
    }
  return who;
}
static bool harmful(int kind) { return kind == SMALL || kind == FIRE; }
static bool orb(Match *g, Pt p, int kind, int to, int from) {
  if (to < 0 || !g->l[to].alive)
    return false;
  for (int k = 0; k < ITEMS; k++)
    if (!g->items[k].kind) {
      Orb *o = &g->items[k];
      *o = (Orb){.p = p, .kind = kind, .to = to, .from = from};
      Pt goal = corner(to, KX, KY);
      // A shot follows the line to the keep. A rune flies to a fixed, marked
      // place on the rail, never tracking a player's subsequent movement.
      Pt dir = unit(add(goal, p, -1));
      float best = 1e10f;
      for (int j = 0; j <= 64; j++) {
        float s = PATH * j / 64.f;
        Pt delta = add(along(to, s, 0).p, p, -1);
        float err = fabsf(delta.x * dir.y - delta.y * dir.x);
        if (dot(delta, dir) < 0)
          err += 10000;
        if (err < best) {
          best = err;
          o->lane = s;
        }
      }
      if (kind != SHOT) {
        float center = from == to ? g->l[to].s : o->lane;
        o->lane = limit(center + (rnd(g) - .5f) * 244, 40, PATH - 40);
      }
      // Split a burst across the rail so a curse can be dodged without
      // sacrificing a reward. Search outward from the natural landing.
      if (kind != SHOT) {
        float pick = o->lane, bestCost = 1e9f;
        for (int n = 0; n < 33; n++) {
          float lane = 45 + n * (PATH - 90) / 32.f, cost = fabsf(lane - o->lane);
          for (int j = 0; j < ITEMS; j++) {
            const Orb *other = g->items + j;
            if (other == o || !other->kind || other->to != to)
              continue;
            float gap = harmful(other->kind) == harmful(kind) ? 94 : 193;
            cost += 8 * fmaxf(0, gap - fabsf(other->lane - lane));
          }
          if (cost < bestCost) {
            pick = lane;
            bestCost = cost;
          }
        }
        o->lane = pick;
      }
      o->gate = along(to, o->lane, 0).p;
      Pt d = add(kind == SHOT ? goal : o->gate, p, -1);
      o->distance = sqrtf(dot(d, d));
      o->v = unit(d);
      return true;
    }
  return false;
}
static void smash(Match *g, int i, Stone *b, int owner) {
  b->hp = 0;
  b->hit = 22;
  g->broken++;
  event(g, b->p, HIT, i);
  if (b->rune)
    orb(g, b->p, b->rune, owner, i);
  b->rune = 0;
}
static void bonus(Match *g, int i, int kind, Pt p) {
  if (g->count < 24)
    g->events[g->count++] = (Event){p, BONUS, i, kind};
}
static void collect(Match *g, Orb *a) {
  Lord *l = &g->l[a->to];
  g->claims++;
  switch (a->kind) {
  case WIDE:
    l->size_ticks = 720;
    break;
  case SMALL:
    l->size_ticks = -480;
    break;
  case BOLT:
    l->ammo = 2;
    break;
  case FIRE:
    l->fire = 270;
    break;
  case SMITE:
    l->smite = 2;
    l->cool = 0;
    break;
  case MEND: {
    int fixed = 0;
    for (int j = 0; j < WALL && fixed < 4; j++) {
      Stone *b = l->wall + j;
      Pt d = add(b->p, g->ball, -1);
      if (!b->hp && (fabsf(d.x) > b->w / 2 + R || fabsf(d.y) > b->h / 2 + R)) {
        b->hp = 1;
        b->hit = 0;
        fixed++;
      }
    }
    if (!fixed) {
      l->size_ticks = 720;
      a->kind = WIDE;
    }
    break;
  }
  }
  bonus(g, a->to, a->kind, a->p);
}
static bool intercept(Shield h, Pt p) {
  Pt d = add(p, h.p, -1), axis = {h.n.y, -h.n.x};
  return fabsf(dot(d, h.n)) <= 27 && fabsf(dot(d, axis)) <= h.length * .5f + 12;
}
static void magic(Match *g) {
  for (int k = 0; k < ITEMS && g->state == LIVE; k++) {
    Orb *a = &g->items[k];
    if (!a->kind)
      continue;
    Lord *l = &g->l[a->to];
    if (!l->alive) {
      a->kind = 0;
      continue;
    }
    a->age++;
    bool shot = a->kind == SHOT;
    // Give even a neighbouring defender time to cover the marked crossing.
    Pt path = add(a->gate, a->p, -1);
    float distance = dot(path, a->v);
    float speed = shot ? (distance > 0 && a->age < 42 ? fminf(17, distance / (42 - a->age)) : 17)
                       : limit(a->distance / 125.f, 3.2f, 9);
    a->p = add(a->p, a->v, speed);
    if (intercept(l->shield, a->p)) {
      if (shot) {
        g->blocked++;
        if (l->parry && !l->fire && l->ammo < 2) {
          l->ammo++;
          l->parry = 0;
          bonus(g, a->to, STEAL, a->p);
        } else
          bonus(g, a->to, BLOCK, a->p);
      } else
        collect(g, a);
      a->kind = 0;
      continue;
    }
    if (!shot) {
      if (a->age * speed > a->distance + 32) {
        g->missed++;
        a->kind = 0;
      }
      continue;
    }
    // A fired bolt can only breach stones it actually reaches. It cannot
    // curve around the defender or jump a gap to a new target.
    for (int j = 0; j < WALL; j++) {
      Stone *b = &l->wall[j];
      Pt d = add(a->p, b->p, -1);
      if (!b->hp || fabsf(d.x) > b->w / 2 + 7 || fabsf(d.y) > b->h / 2 + 7)
        continue;
      for (int n = 0; n < WALL; n++) {
        Stone *other = l->wall + n;
        Pt delta = add(other->p, b->p, -1);
        if (other->hp && dot(delta, delta) < 72 * 72)
          smash(g, a->to, other, a->from);
      }
      a->kind = 0;
      break;
    }
    Pt remaining = add(corner(a->to, KX, KY), a->p, -1);
    if (a->kind && dot(remaining, remaining) < 46 * 46) {
      a->kind = 0;
      remove_lord(g, a->to);
    }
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
    if (best > 245 * 245) {
      l->target = 390 + l->error;
      float nearest = 1e9f;
      for (int k = 0; k < ITEMS; k++) {
        Orb *a = &g->items[k];
        if (!a->kind || a->to != i)
          continue;
        Pt delta = add(a->gate, a->p, -1);
        float cost = dot(delta, delta) * (a->kind == SHOT ? .1f : 1);
        if (cost >= nearest)
          continue;
        nearest = cost;
        l->target = a->lane + l->error * .65f;
        if (harmful(a->kind))
          l->target = limit(a->lane + (a->lane > 355 ? -175 : 175), 0, PATH);
      }
    }
  }
  if (g->caught == i) {
    int j = enemy(g, i);
    Pt dir = unit(add(corner(j, KX, KY), g->ball, -1)), n = l->shield.n;
    l->tilt = limit(atan2f(n.x * dir.y - n.y * dir.x, dot(n, dir)) + l->error * .006f, -1.16f, 1.16f);
    return (Pad){.grab = g->held < 57 - g->skill * 4};
  }
  return (Pad){.slide = limit((l->target - l->s) / 32, -1, 1) * (.205f + skill * 1.21f) * sx[i],
               .grab = l->wants,
               .cast = l->ammo && rnd(g) < .0025f + skill * .018f};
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

    l->shield = along(i, l->s, l->size_ticks > 0 ? 218 : l->size_ticks < 0 ? 76 : 138);
    if (g->caught == i) {
      g->ball = add(l->shield.p, l->shield.n, R + 16);
      if (!c.grab || ++g->held >= 180)
        release(g);
    }
    if (g->state == LIVE && c.cast && l->ammo && orb(g, l->shield.p, SHOT, target_for(g, i), i)) {
      l->ammo--;
      event(g, l->shield.p, THROW, i);
    }
    if (l->parry)
      l->parry--;
    if (c.grab && !l->hold)
      l->parry = 12;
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
      if (!(g->immune && i == g->last) && dot(off, off) < (R + 13) * (R + 13) && dot(off, g->v) < 0) {
        g->charged = false;
        g->owner = g->last = i;
        g->immune = 7;
        g->returns++;
        l->hits++;
        if (l->hits % 3 == 0 && l->ammo < 2)
          l->ammo++;

        if (l->hold && !l->cool && !l->fire && dot(n, d) > 0) {
          g->caught = i;
          g->held = 0;
          l->tilt = 0;
          g->ball = add(h.p, n, R + 16);
          event(g, p, GRAB, i);
          return;
        }
        if (l->smite || (g->alive == 2 && l->hits % 3 == 0)) {
          g->charged = true;
          if (l->smite)
            l->smite--;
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
        smash(g, i, b, g->owner);
        if (g->charged) {
          g->charged = false;
          for (int k = 0; k < WALL; k++) {
            Stone *other = &l->wall[k];
            Pt delta = add(other->p, b->p, -1);
            if (other->hp && dot(delta, delta) < 86 * 86)
              smash(g, i, other, g->owner);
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
}
