#include "campaign.h"
#include <string.h>

int bonus(const Run *r) {
  return (int[]){ARMOR, POWER, FEAST, CHARGE, HASTE, SPIKES, POWER, ARMOR, 0}[2 * r->stage + r->route];
}
static int min(int a, int b) { return a < b ? a : b; }
static int max(int a, int b) { return a > b ? a : b; }
static const int hp[] = {128, 86, 84, 86, 112, 177, 65, 60, 88, 125, 84, 530};
static const int power[] = {20, 12, 15, 12, 24, 16, 18, 13, 23, 27, 16, 41};
static const int period[] = {84, 114, 66, 95, 99, 103, 93, 101, 86, 115, 85, 83};
static int next(Run *r) {
  r->seed = (int)(((unsigned)r->seed * 1664525u + 1013904223u) >> 1);
  return r->seed;
}
void reset(Run *r, int night) {
  memset(r, 0, sizeof *r);
  r->night = night;
  r->seed = night * 127 + 43;
  r->squad[0] = KING;
  r->squad[1] = SKUNK;
  r->squad[2] = SCOUT;
  r->unlocked = 7;
  r->enemy = -1;
}
int count(const Run *r, int side) {
  int n = 0;
  for (int i = side; i < side + 3; i++)
    n += r->u[i].hp > 0;
  return n;
}
static int lead(const Run *r, int side) {
  for (int i = side; i < side + 3; i++)
    if (r->u[i].hp > 0)
      return i;
  return -1;
}
static int weakest(const Run *r, int side) {
  int w = lead(r, side);
  for (int i = side; i < side + 3; i++)
    if (r->u[i].hp && r->u[i].hp * r->u[w].max < r->u[w].hp * r->u[i].max)
      w = i;
  return w;
}
static void unit(Run *r, int i, int k) {
  int difficulty = r->stage * 13 + min(r->night, 8) * 10;
  int health =
      i < 3 ? hp[k] + 25 * r->perks[FEAST] : hp[k] * ((k == TRUCK ? 118 : 155) + difficulty * 2) / 100;
  int dmg = i < 3 ? power[k] + 4 * r->perks[POWER] : power[k] * (100 + difficulty) / 100;
  r->u[i] = (Unit){.kind = k, .hp = health, .max = health, .attack = dmg, .cd = 35 + i * 17};
}
int opponent(int district, int slot, int night) {
  static const int squads[][3] = {{RAT, CAT, BIRD}, {BUG, RAT, BIRD}, {DOG, CAT, RAT},
                                  {CAT, BUG, BIRD}, {BUG, DOG, CAT},  {DOG, BIRD, RAT},
                                  {CAT, BIRD, DOG}, {DOG, BUG, CAT},  {TRUCK, BIRD, RAT}};
  int foe = squads[district][slot];
  return foe == TRUCK ? TRUCK : RAT + (foe - RAT + night) % 5;
}
void encounter(Run *r) {
  r->rotate = 0;
  int k = r->stage * 2 + r->route;
  for (int i = 0; i < 3; i++) {
    unit(r, i, r->squad[i]);
    int foe = opponent(k, i, r->night);
    unit(r, i + 3, foe);
  }
  r->focus = min(100, 20 + 25 * r->perks[CHARGE]);
  r->enemy = -1;
  r->wind = r->guard = r->cooldown = r->turn = r->burst = r->combo = r->perfect = r->poison = 0;
}
int threat(const Run *r) { return r->enemy >= 0 && r->wind <= 18 && r->wind > 0; }
static void hit(Run *r, int i, int value) {
  if (i < 0 || !r->u[i].hp)
    return;
  Unit *u = r->u + i;
  u->amount = min(u->hp, value);
  u->hp -= u->amount;
  u->wound = 28;
  if (!r->voice)
    r->voice = 2;
}
static void heal(Unit *u, int amount) {
  if (!u->hp)
    return;
  u->amount = -min(amount, u->max - u->hp);
  u->hp -= u->amount;
  u->wound = 25;
}
static void strike(Run *r, int i) {
  Unit *u = r->u + i;
  int k = u->kind, t = lead(r, 3);
  if (t < 0)
    return;
  int dmg = u->attack + (i == 2 ? 4 : 0);
  u->cd = period[k] - min(30, r->perks[HASTE] * 9);
  u->lunge = 27;
  r->focus = min(100, r->focus + 5);
  if (k == SCOUT)
    t = weakest(r, 3);
  if (k == MEDIC) {
    int w = weakest(r, 0);
    if (r->u[w].hp < r->u[w].max) {
      heal(r->u + w, 2 * dmg);
      u->target = w;
      r->voice = 4;
      return;
    }
  }
  if (k == SKUNK)
    r->poison = 210;
  if (k == GOOSE && r->enemy == t && r->wind > 18)
    r->wind += 9;
  if (k == KING && r->u[t].hp * 3 <= r->u[t].max)
    dmg *= 2;
  u->target = t;
  hit(r, t, dmg);
}
static void order(Run *r, int keys) {
  if ((keys >> BACK & 1) && !r->rotate && count(r, 0) > 1) {
    // Rotate living units only. Keep health and attack timers with the fighter.
    int front = lead(r, 0), last = front;
    Unit first = r->u[front];
    for (int j = front + 1; j < 3; j++)
      if (r->u[j].hp) {
        r->u[last] = r->u[j];
        last = j;
      }
    r->u[last] = first;
    for (int j = 0; j < 6; j++)
      r->u[j].lunge = 0;
    if (r->enemy >= 0)
      r->target = r->u[r->enemy].kind == BIRD ? weakest(r, 0) : front;
    r->rotate = 120;
    r->voice = 4;
  }
  if ((keys >> ORDER & 1) && !r->cooldown) {
    r->guard = 18;
    r->cooldown = 42;
    r->voice = 1;
  }
  if ((keys >> SPECIAL & 1) && r->focus == 100) {
    r->focus = 0;
    r->burst = 44;
    for (int i = 0; i < 3; i++) {
      if (r->u[i].hp)
        heal(r->u + i, 16);
      hit(r, i + 3, 39 + 6 * r->perks[POWER]);
    }
    r->voice = 5;
  }
}
static void enemyTurn(Run *r) {
  if (r->enemy >= 0 && !r->u[r->enemy].hp) {
    r->enemy = -1;
    r->wind = 0;
  }
  if (r->enemy < 0) {
    if (--r->delay > 0)
      return;
    do {
      r->enemy = 3 + (r->turn++ % 3);
    } while (!r->u[r->enemy].hp);
    int k = r->u[r->enemy].kind;
    r->wind = k == TRUCK ? 52 : k == CAT ? 30 : 41;
    if (k == TRUCK && r->u[3].hp * 2 < r->u[3].max)
      r->wind = r->turn % 2 ? 31 : 43;
    if (k == RAT && r->night > 0)
      r->wind = 26;
    r->target = k == BIRD ? weakest(r, 0) : lead(r, 0);
    r->voice = 6;
    return;
  }
  if (--r->wind)
    return;
  Unit *u = r->u + r->enemy;
  int k = u->kind, t = r->target;
  u->lunge = 26;
  u->target = t;
  if (r->guard) {
    r->combo++;
    r->parries++;
    r->perfect = 28;
    r->focus = min(100, r->focus + 22);
    hit(r, r->enemy, 15 + min(20, r->combo * 4) + 9 * r->perks[SPIKES]);
    r->voice = 3;
  } else {
    int armor = 3 * r->perks[ARMOR] + (r->u[t].kind == TANK ? 9 : 0);
    r->combo = 0;
    hit(r, t, max(3, u->attack - armor));
    if (k == TRUCK || k == BUG)
      for (int i = 0; i < 3; i++)
        if (i != t)
          hit(r, i, max(3, u->attack / 2 - armor / 2));
    r->voice = 7;
  }
  r->delay = max(8, 26 - 3 * r->stage);
  r->enemy = -1;
}
static void reward(Run *r) {
  r->history[r->stage] = r->route;
  if (r->stage == 4) {
    r->mode = WON;
    r->voice = 9;
    return;
  }
  r->mode = LOOT;
  r->pick = 0;
  r->voice = 8;
  r->offers[0] = r->stage < 3 ? RECRUIT + r->stage : (r->route ? SPIKES : HASTE);
  for (int j = 1; j < 3; j++) {
    do {
      r->offers[j] = next(r) % 6;
    } while (r->offers[j] == r->offers[0] || r->offers[j] == r->offers[j - 1]);
  }
}
static void fight(Run *r, int keys) {
  for (int i = 0; i < 6; i++) {
    Unit *u = r->u + i;
    if (u->wound)
      u->wound--;
    if (u->lunge)
      u->lunge--;
  }
  if (r->rotate)
    r->rotate--;
  if (r->burst)
    r->burst--;
  if (r->perfect)
    r->perfect--;
  if (r->cooldown)
    r->cooldown--;
  if (r->guard)
    r->guard--;
  if (!count(r, 3)) {
    if (!--r->delay)
      reward(r);
    return;
  }
  if (!count(r, 0)) {
    if (!--r->delay) {
      r->mode = LOST;
      r->voice = 10;
    }
    return;
  }
  order(r, keys);
  if (r->poison && !(--r->poison % 60))
    for (int i = 3; i < 6; i++)
      hit(r, i, 6);
  for (int i = 0; i < 3; i++)
    if (r->u[i].hp && --r->u[i].cd == 0)
      strike(r, i);
  if (count(r, 3))
    enemyTurn(r);
  if (!count(r, 3) || !count(r, 0)) {
    r->delay = 48;
    r->enemy = -1;
    r->wind = 0;
  }
}
static void cycle(Run *r, int dir) {
  int old = r->squad[r->slot], k = old;
  do {
    k = (k + dir + 6) % 6;
  } while (!(r->unlocked & (1 << k)));
  for (int j = 0; j < 3; j++)
    if (r->squad[j] == k)
      r->squad[j] = old;
  r->squad[r->slot] = k;
  encounter(r);
}
void step(Run *r, int keys) {
  r->voice = 0;
  r->tick++;
  int yes = keys >> ORDER & 1, dir = !!(keys & (1 << RIGHT | 1 << DOWN)) - !!(keys & (1 << LEFT | 1 << UP));
  switch (r->mode) {
  case TITLE:
    if (yes) {
      r->mode = MAP;
      encounter(r);
      r->voice = 1;
    }
    break;
  case MAP:
    if (dir && r->stage != 4) {
      r->route ^= 1;
      r->voice = 1;
      encounter(r);
    }
    if (yes) {
      r->mode = LINEUP;
      r->slot = 0;
      r->voice = 1;
    }
    break;
  case LINEUP:
    if (keys & (1 << LEFT | 1 << RIGHT))
      r->slot = (r->slot + dir + 3) % 3;
    if (keys & (1 << UP | 1 << DOWN))
      cycle(r, dir);
    if (keys >> BACK & 1)
      r->mode = MAP;
    else if (yes) {
      encounter(r);
      r->mode = FIGHT;
      r->delay = 28;
      r->voice = 1;
    }
    break;
  case FIGHT:
    fight(r, keys);
    break;
  case LOOT:
    if (dir) {
      r->pick = (r->pick + dir + 3) % 3;
      r->voice = 1;
    }
    if (yes) {
      int p = r->offers[r->pick];
      if (p >= RECRUIT) {
        int hero = MEDIC + p - RECRUIT;
        r->unlocked |= 1 << hero;
        r->squad[hero == TANK ? 0 : 1] = hero;
      } else
        r->perks[p]++;
      r->perks[bonus(r)]++;
      r->stage++;
      r->mode = MAP;
      r->route = 0;
      r->voice = 4;
      encounter(r);
    }
    break;
  case WON:
  case LOST:
    if (yes) {
      int n = r->night + (r->mode == WON);
      reset(r, n);
      r->mode = MAP;
      encounter(r);
    }
    break;
  }
}
