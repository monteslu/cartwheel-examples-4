#include "campaign.h"
#include <string.h>

#include <math.h>
static void deploy(Run *r);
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
  r->chapter = night % CHAPTERS;
  r->seed = night * 127 + 43;
  r->squad[0] = KING;
  r->squad[1] = SKUNK;
  r->squad[2] = SCOUT;
  deploy(r);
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
      i < 3 ? hp[k] + 25 * r->perks[FEAST] : hp[k] * ((k == BOAR ? 118 : 155) + difficulty * 2) / 100;
  int dmg = i < 3 ? power[k] + 4 * r->perks[POWER] : power[k] * (100 + difficulty) / 100;
  r->u[i] = (Unit){.kind = k, .hp = health, .max = health, .attack = dmg, .cd = 35 + i * 17};
}
int opponent(int district, int slot, int night) {
  static const int squads[][3] = {{RAT, CAT, BIRD}, {BUG, RAT, BIRD}, {DOG, CAT, RAT},
                                  {CAT, BUG, BIRD}, {BUG, DOG, CAT},  {DOG, BIRD, RAT},
                                  {CAT, BIRD, DOG}, {DOG, BUG, CAT},  {BOAR, BIRD, RAT}};
  int arc = night % CHAPTERS - FONDUE;
  if (arc >= 0) {
    static const int bosses[][3] = {{BUG, CAT, DOG}, {BIRD, BUG, CAT}, {RAT, DOG, BIRD}};
    if (district == 8)
      return bosses[arc][slot];
    // The district boss cannot turn up as a recruit before the showdown.
    static const int guards[][4] = {{DOG, RAT, BIRD, CAT}, {BUG, DOG, CAT, RAT}, {BIRD, BUG, DOG, CAT}};
    return guards[arc][(district + slot + night / CHAPTERS) % 4];
  }
  if (night % CHAPTERS == LAUNDRY) {
    // Brutus stays at the washer until both socks are accounted for.
    if (district == 8)
      return (int[]){DOG, BUG, BIRD}[slot];
    static const int laundry[] = {CAT, RAT, BUG, BIRD};
    return laundry[(district + slot + night / CHAPTERS) % 4];
  }
  int foe = squads[district][slot];
  return foe == BOAR ? BOAR : RAT + (foe - RAT + night) % 5;
}
static void encounter(Run *r) {
  r->rotate = 0;
  int k = r->stage * 2 + r->route;
  for (int i = 0; i < 3; i++) {
    unit(r, i, r->squad[i]);
    int foe = opponent(k, i, r->night);
    unit(r, i + 3, foe);
    if (k == 8 && i == 0 && r->chapter >= FONDUE) {
      Unit *boss = r->u + 3;
      boss->hp = boss->max = 700 + 32 * min(8, r->night);
      boss->attack += 9;
    }
    if (k == 8 && r->chapter == LAUNDRY && i == 0) {
      // Brutus guards the washer with a reinforced basket of wet socks.
      r->u[3].max *= 3;
      r->u[3].hp = r->u[3].max;
    }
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
static float distance(Point a, Point b);
static void advance(Army *a, float speed);
#include "tactics.inc"
#include "field.inc"

static void strike(Run *r, int i) {
  Unit *u = r->u + i;
  int k = u->kind, t = lead(r, 3);
  if (t < 0)
    return;
  if (u->cell != u->goal) {
    u->cd = 3;
    return;
  }
  int dmg = u->attack + (i == 2 ? 4 : 0);
  u->cd = period[k] - min(30, r->perks[HASTE] * 9);
  u->lunge = 27;

  if (k == SCOUT || k == BIRD)
    t = weakest(r, 3);
  if (k == MEDIC) {
    int w = weakest(r, 0);
    if (r->u[w].hp < r->u[w].max) {
      r->focus = min(100, r->focus + 5);
      heal(r->u + w, 2 * dmg);
      u->target = w;
      r->voice = 4;
      return;
    }
  }
  if (u->mark >= 0 && r->u[u->mark].hp)
    t = u->mark;
  else if (gap(u->cell, r->u[t].cell) > reach(r, i))
    t = nearest(r, i);
  if (gap(u->cell, r->u[t].cell) > reach(r, i)) {
    u->cd = 6;
    u->lunge = 0;
    closeIn(r, i, t);
    return;
  }
  if (k == RAT && !u->stolen && r->stock < 12) {
    r->stock++;
    u->stolen = 1;
  }
  if (k == CAT && gap(u->cell, r->u[t].cell) == 1)
    u->cd /= 2;
  if (k == DOG) {
    Unit *foe = r->u + t;
    int push = foe->cell + (foe->cell % 7 >= u->cell % 7 ? 1 : -1);
    if (foe->kind != BOAR && push >= 0 && push < CELLS && push / 7 == foe->cell / 7 &&
        terrain(r, push) != WATER && occupant(r, push) < 0) {
      walk(r, t, push);
      foe->goal = push;
    } else
      dmg += 12;
  }
  if (k == SKUNK || k == BUG)
    r->poison = 210;
  if (k == GOOSE && r->enemy == t && r->wind > 18)
    r->wind += 9;
  if (k == KING && r->u[t].hp * 3 <= r->u[t].max)
    dmg *= 2;
  u->target = t;
  r->focus = min(100, r->focus + 5);
  hit(r, t, positional(r, i, t, dmg));
}
static void order(Run *r, int keys) {
  if ((keys >> BACK & 1) && !r->rotate && count(r, 0) > 1) {
    // Rotate living units only. Keep health and attack timers with the fighter.
    int front = lead(r, 0), last = front;
    int cells[3];
    for (int j = 0; j < 3; j++)
      cells[j] = r->u[j].cell;
    Unit first = r->u[front];
    for (int j = front + 1; j < 3; j++)
      if (r->u[j].hp) {
        r->u[last] = r->u[j];
        last = j;
      }
    r->u[last] = first;
    for (int j = 0; j < 3; j++)
      if (r->u[j].hp) {
        Unit *u = r->u + j;
        u->from = u->cell;
        u->cell = u->goal = cells[j];
        u->walk = 12;
        u->hidden = terrain(r, u->cell) == COVER;
      }
    for (int j = 0; j < 6; j++)
      r->u[j].lunge = 0;
    if (r->enemy >= 0)
      r->target = r->u[r->enemy].kind == BIRD ? weakest(r, 0) : front;
    r->rotate = 120;
    r->voice = 4;
  }
  if ((keys >> ORDER & 1) && !r->cooldown) {
    r->guard = max(18, r->guard);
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
    r->wind = k == BOAR ? 52 : k == CAT ? 30 : 41;
    if (k == BOAR && r->u[3].hp * 2 < r->u[3].max)
      r->wind = r->turn % 2 ? 31 : 43;
    if (k == RAT && r->night > 0)
      r->wind = 26;
    if (r->chapter == LUNA && k == RAT && r->stage == 4)
      r->wind = r->u[3].hp * 2 < r->u[3].max ? 29 : 48;
    r->target = k == BIRD ? weakest(r, 0) : nearest(r, r->enemy);
    r->voice = 6;
    return;
  }
  Unit *attacker = r->u + r->enemy;
  if (gap(attacker->cell, r->u[r->target].cell) > reach(r, r->enemy)) {
    closeIn(r, r->enemy, r->target);
    if (!attacker->walk)
      r->target = nearest(r, r->enemy);
  }
  if (--r->wind)
    return;
  Unit *u = r->u + r->enemy;
  int k = u->kind, t = r->target;
  if (gap(u->cell, r->u[t].cell) > reach(r, r->enemy)) {
    r->enemy = -1;
    r->delay = 12;
    return;
  }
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
    for (int j = 0; j < 3; j++)
      if (r->u[j].hp && r->u[j].kind == TANK && j != t && gap(r->u[j].cell, r->u[t].cell) <= 1) {
        t = j;
        u->target = j;
        r->bonus = BLOCK;
        r->flash = 45;
        break;
      }
    int armor = 3 * r->perks[ARMOR] + (r->u[t].kind == TANK ? 9 : 0);
    if (k == RAT && r->chapter == LUNA && r->stage == 4) {
      // The grater shreds stored rush, and a successful guard saves it.
      r->focus = max(0, r->focus - 18);
    }
    r->combo = 0;
    hit(r, t, max(3, u->attack - armor));
    if (k == BOAR || k == BUG)
      for (int i = 0; i < 3; i++)
        if (i != t)
          hit(r, i, max(3, u->attack / 2 - armor / 2));
    r->voice = 7;
  }
  r->delay = max(8, 26 - 3 * r->stage);
  r->enemy = -1;
}

static void reward(Run *r) {
  r->clashes++;
  if (r->stage == 4) {
    r->mode = WON;
    r->voice = 9;
    return;
  }
  r->army[r->defender].active = 0;
  int left = 0, total = 0;
  for (int i = 0; i < 3; i++) {
    Unit *u = r->u + i;
    if (u->kind == r->squad[0] || u->kind == r->squad[1]) {
      left += u->hp;
      total += u->max;
    }
  }
  r->army[r->attacker].strength = max(20, 100 * left / total);
  r->recruit = -1;
  for (int i = 0; i < TEAMS; i++) {
    int team = (i + r->attacker) % TEAMS;
    if (r->army[team].active && r->crew[team][2] < 0) {
      r->vacancy = team;
      for (int k = 3; k < 5; k++) {
        int taken = 0;
        for (int a = 0; a < TEAMS; a++)
          for (int b = 0; b < 3; b++)
            taken |= r->crew[a][b] == r->u[k].kind;
        if (!taken) {
          r->recruit = r->u[k].kind;
          break;
        }
      }
      break;
    }
  }
  r->mode = LOOT;
  r->pick = 0;
  r->voice = 8;
  r->offers[0] = next(r) % 6;
  for (int j = 1; j < 3; j++) {
    do {
      r->offers[j] = next(r) % 6;
    } while (r->offers[j] == r->offers[0] || r->offers[j] == r->offers[j - 1]);
  }
}
static void fight(Run *r, int keys) {
  if (count(r, 0) && count(r, 3)) {
    maneuver(r, keys);
    if (r->tactics)
      return;
    motion(r);
  }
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
      r->army[r->attacker].active = 0;
      r->cargo[r->attacker] = 0;
      r->notice = r->attacker + 1;
      r->mode = LOST;
      for (int i = 0; i < TEAMS; i++)
        if (r->army[i].active) {
          r->selected = i;
          r->follow = 1;
          r->cursor = r->army[i].pos;
          r->mode = MAP;
          r->plan = 1;
          break;
        }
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
void step(Run *r, int keys) {
  r->voice = 0;
  r->tick++;
  int yes = keys >> ORDER & 1, dir = !!(keys & (1 << RIGHT | 1 << DOWN)) - !!(keys & (1 << LEFT | 1 << UP));
  switch (r->mode) {
  case TITLE:
    if (yes) {
      r->mode = STORY;
      r->voice = 1;
    }
    break;
  case STORY:
    if (yes) {
      r->mode = MAP;
      r->voice = 1;
    }
    break;
  case MAP:
    field(r, keys);
    break;
  case CONTACT:
    if ((keys >> SPECIAL & 1) && r->support >= 0 && r->stock >= 2 && r->defender < ARMIES) {
      r->stock -= 2;
      r->army[r->defender].active = 0;
      r->clashes++;
      r->mode = MAP;
      r->voice = 8;
      r->routed = 100;
    } else if (yes || (keys >> PLAN & 1) || !--r->countdown) {
      r->tactics = keys >> PLAN & 1;
      r->mode = FIGHT;
      r->voice = 1;
    }
    break;
  case FIGHT:
    fight(r, keys);
    break;
  case LOOT:
    if ((keys >> SPECIAL & 1) && r->recruit >= 0) {
      r->crew[r->vacancy][2] = r->recruit;
      r->mode = MAP;
      r->voice = 4;
      break;
    }
    if (dir) {
      r->pick = (r->pick + dir + 3) % 3;
      r->voice = 1;
    }
    if (yes) {
      r->perks[r->offers[r->pick]]++;
      r->mode = MAP;
      r->voice = 4;
    }
    break;
  case WON:
  case LOST:
    if (yes) {
      int n = r->night + (r->mode == WON);
      reset(r, n);
      r->mode = STORY;
    }
    break;
  }
}
