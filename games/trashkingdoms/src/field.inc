// World coordinates follow the banks and bridge decks in field.png.
const Point sites[] = {{342, 219}, {345, 838}, {1518, 217}, {1502, 827}, {235, 547}, {1658, 527}};
const int teams[TEAMS][2] = {{KING, SKUNK}, {GOOSE, SCOUT}, {TANK, MEDIC}};
static const float bridge[] = {176, 515, 824};
enum { WEST = 845, EAST = 1035 };
static float distance(Point a, Point b) { return hypotf(a.x - b.x, a.y - b.y); }
static int closest(float y) {
  int best = 0;
  for (int i = 1; i < 3; i++)
    if (fabsf(y - bridge[i]) < fabsf(y - bridge[best]))
      best = i;
  return best;
}
int nearby(Point p) {
  for (int i = 0; i < 6; i++)
    if (distance(p, sites[i]) <= 82)
      return i;
  return -1;
}
Point destination(Point p) {
  int site = nearby(p);
  if (site >= 0)
    return sites[site];
  if (p.x > WEST && p.x < EAST)
    p.y = bridge[closest(p.y)];
  return p;
}
// A redirected squad already on a bridge must reach a bank before changing lanes.
int path(Point a, Point b, Point out[3]) {
  int n = 0;
  if (a.x > WEST && a.x < EAST) {
    if (a.y == b.y) {
      out[0] = b;
      return 1;
    }
    a = (Point){b.x < 940 ? WEST : EAST, a.y};
    out[n++] = a;
  }
  if (b.x > WEST && b.x < EAST) {
    out[n++] = (Point){a.x <= WEST ? WEST : EAST, b.y};
  } else if ((a.x <= WEST) != (b.x <= WEST)) {
    float start = a.x <= WEST ? WEST : EAST, end = start == WEST ? EAST : WEST, best = 1e6f;
    for (int i = 0; i < 3; i++) {
      Point left = {start, bridge[i]}, right = {end, bridge[i]};
      float d = distance(a, left) + distance(b, right);
      if (d < best) {
        best = d;
        out[0] = left;
        out[1] = right;
      }
    }
    n = 2;
  }
  out[n++] = b;
  return n;
}
int raider(int i) { return (int[]){0, 2, 5, 7}[i - TEAMS]; }
static void deploy(Run *r) {
  const Point spawn[] = {{404, 529},  {453, 342},  {435, 690}, {1245, 211},
                         {1340, 736}, {1428, 486}, {1200, 579}};
  for (int i = 0; i < ARMIES; i++) {
    Army *a = r->army + i;
    *a = (Army){.active = 1, .pos = spawn[i], .goal = spawn[i], .strength = 100};
    if (i >= TEAMS) {
      a->depart = (int[]){240, 540, 920, 1500}[i - TEAMS];
      a->objective = (int[]){0, 1, KEEP, KEEP}[i - TEAMS];
    }
  }
  for (int i = 0; i < TEAMS; i++) {
    r->crew[i][0] = teams[i][0];
    r->crew[i][1] = teams[i][1];
    r->crew[i][2] = -1;
  }
  r->owner[2] = r->owner[3] = -1;
  r->cursor = spawn[0];
  r->follow = 1;
  r->stock = 2;
  r->zoom = 100;
  r->support = -1;
}
static void advance(Army *a, float speed) {
  Point via[3];
  int n = path(a->pos, a->goal, via);
  a->moving = 0;
  for (int j = 0; j < n; j++) {
    float d = distance(a->pos, via[j]);
    if (d <= speed) {
      a->pos = via[j];
      speed -= d;
      continue;
    }
    a->pos.x += (via[j].x - a->pos.x) * speed / d;
    a->pos.y += (via[j].y - a->pos.y) * speed / d;
    a->travel += speed;
    a->moving = 1;
    return;
  }
}
static void engage(Run *r, int team, int other) {
  r->attacker = team;
  r->defender = other;
  int id = other == ARMIES ? 8 : raider(other);
  r->stage = id / 2;
  r->route = id % 2;
  r->squad[0] = r->crew[team][0];
  r->squad[1] = r->crew[team][1];
  r->support = -1;
  float best = 245;
  for (int i = 0; i < TEAMS; i++)
    if (i != team && r->army[i].active) {
      float d = distance(r->army[team].pos, r->army[i].pos);
      if (d < best) {
        r->support = i;
        best = d;
      }
    }
  r->squad[2] = r->crew[team][2] >= 0 ? r->crew[team][2] : r->support < 0 ? KING : r->crew[r->support][0];
  encounter(r);
  if (r->support < 0 && r->crew[team][2] < 0)
    r->u[2] = (Unit){0};
  for (int j = 0; j < 2; j++)
    r->u[j].hp = max(1, r->u[j].max * r->army[team].strength / 100);
  if (id != 8)
    r->u[5] = (Unit){0};
  formation(r);
  r->mode = CONTACT;
  r->countdown = 120;
  r->delay = 28;
  r->voice = 6;
}
// Each clue belongs to exactly one carrier or to the court once filed.
// A fallen escort releases its witness back to the original post.
int clue(const Run *r, int site) {
  if (r->chapter >= FONDUE) {
    if (r->siege == 900)
      return 0;
    if (r->chapter == FONDUE)
      return site == 2 || site == 3;
    if (r->chapter == FREEZE)
      return site == 0 || site == 3;
    return site == 0;
  }
  if (r->chapter == CANAL)
    return 0;
  int bit = site == 0 ? 1 : site == 3 ? 2 : 0;
  for (int i = 0; i < TEAMS; i++)
    if (r->cargo[i] & bit)
      return 0;
  return bit & ~r->evidence;
}
static void announce(Run *r, int news) {
  r->news = news;
  r->newsTime = 240;
  r->voice = 8;
}
static void mission(Run *r) {
  if (r->chapter >= FONDUE) {
    if (r->siege == 900)
      return;
    int done = 0;
    if (r->chapter == FONDUE) {
      // The two valves must stay under friendly control for two full seconds.
      int both = r->owner[2] == 1 && r->owner[3] == 1;
      if (!r->news && (r->owner[2] == 1 || r->owner[3] == 1))
        announce(r, 9);
      r->progress = both ? r->progress + 1 : 0;
      done = r->progress >= 120;
    } else if (r->chapter == FREEZE) {
      // Heat comes from staffed buildings. An unattended boiler cools gradually.
      int staffed = 0;
      for (int i = 0; i < TEAMS; i++)
        if (r->army[i].active) {
          int post = nearby(r->army[i].pos);
          if ((post == 0 || post == 3) && r->owner[post] == 1)
            staffed |= 1 << post;
        }
      int gain = staffed == 9 ? 4 : staffed ? 2 : -1;
      r->progress = min(800, max(0, r->progress + gain));
      if (!r->news && staffed)
        announce(r, 11);
      done = r->progress == 800;
    } else {
      if (!r->news && r->owner[0] == 1)
        announce(r, 13);
      done = r->owner[0] == 1 && r->clashes >= 3;
    }
    if (done) {
      r->siege = 900;
      announce(r, 10 + 2 * (r->chapter - FONDUE));
    }
    return;
  }
  if (r->chapter == CANAL) {
    if (!r->news && r->held)
      announce(r, 1);
    if (r->siege == 899 && r->held >= 3)
      announce(r, 2);
    r->siege = r->held >= 3 ? min(900, r->siege + 1) : 0;
    return;
  }
  for (int i = 0; i < TEAMS; i++)
    if (r->army[i].active) {
      int p = nearby(r->army[i].pos), bit = clue(r, p);
      if (bit && r->owner[p] == 1) {
        if (r->chapter == LAUNDRY) {
          r->evidence |= bit;
          announce(r, r->evidence == 3 ? 4 : 3);
        } else {
          r->cargo[i] |= bit;
          announce(r, bit == 1 ? 5 : 6);
        }
      }
      if (p == MILL && r->cargo[i]) {
        r->evidence |= r->cargo[i];
        r->cargo[i] = 0;
        announce(r, r->evidence == 3 ? 8 : 7);
      }
    }
  if (r->evidence == 3)
    r->siege = 900;
}
static void field(Run *r, int keys) {
  if (r->editing) {
    if (keys & ((1 << BACK) | (1 << PLAN) | (1 << SPECIAL))) {
      r->editing = 0;
      return;
    }
    int x = r->slot % 3, y = r->slot / 3;
    x = (x + 3 + (keys >> RIGHT & 1) - (keys >> LEFT & 1)) % 3;
    y = (y + 3 + (keys >> DOWN & 1) - (keys >> UP & 1)) % 3;
    r->slot = y * 3 + x;
    if ((keys >> ORDER & 1) && r->army[y].active) {
      int *a = &r->crew[y][x];
      if (r->swap < 0) {
        if (*a >= 0)
          r->swap = r->slot;
      } else {
        int *b = &r->crew[r->swap / 3][r->swap % 3];
        if (*a >= 0 || r->swap % 3 == 2) {
          int temp = *a;
          *a = *b;
          *b = temp;
          r->swap = -1;
          r->voice = 4;
        }
      }
    }
    return;
  }
  if (r->plan && (keys >> SPECIAL & 1)) {
    r->editing = 1;
    r->slot = r->selected * 3;
    r->swap = -1;
    return;
  }
  if (keys & (1 << PLAN)) {
    r->plan ^= 1;
    r->notice = 0;
    r->voice = 1;
  }
  if (keys & (1 << BACK)) {
    do {
      r->selected = (r->selected + 1) % TEAMS;
    } while (!r->army[r->selected].active);
    r->follow = 1;
    r->voice = 1;
  }
  Army *a = r->army + r->selected;
  int held = r->heldKeys | keys;
  r->zoom = max(100, min(365, r->zoom + 5 * ((held >> CLOSER & 1) - (held >> WIDER & 1))));
  int dx = (held >> RIGHT & 1) - (held >> LEFT & 1), dy = (held >> DOWN & 1) - (held >> UP & 1);
  if (r->follow)
    r->cursor = a->pos;
  if (dx || dy) {
    float speed = 670.f / r->zoom / (dx && dy ? 1.4142f : 1);
    r->follow = 0;
    r->cursor.x = fminf(1760, fmaxf(165, r->cursor.x + speed * dx));
    r->cursor.y = fminf(881, fmaxf(156, r->cursor.y + speed * dy));
  }
  if (keys & (1 << ORDER)) {
    a->goal = destination(r->cursor);
    r->follow = 1;
    r->voice = 1;
  }
  if ((keys & (1 << SPECIAL)) && r->stock >= 2 && !a->boost) {
    r->stock -= 2;
    a->boost = 360;
    a->strength = min(100, a->strength + 35);
    r->voice = 4;
  }
  if (r->plan)
    return;
  if (r->routed)
    r->routed--;
  if (r->newsTime)
    r->newsTime--;
  r->clock++;
  if (!(r->clock % 480))
    r->stock = min(12, r->stock + r->held);
  for (int i = 0; i < ARMIES; i++) {
    Army *u = r->army + i;
    if (!u->active)
      continue;
    if (i >= TEAMS) {
      if (i == 5) {
        // The garrison sorties to reclaim eastern outposts when the player takes one.
        if (r->owner[2] == 1)
          u->objective = 2;
        else if (r->owner[3] == 1)
          u->objective = 3;
        else if (r->clock < 1800)
          u->objective = MILL;
        else
          u->objective = KEEP;
      }
      if (r->clock < u->depart)
        continue;
      if (u->objective < POSTS && r->owner[u->objective] == -1)
        u->objective = KEEP;
      u->goal = sites[u->objective];
      advance(u, .52f + .036f * min(r->night, 8));
    } else {
      advance(u, (float[]){1.07f, 1.31f, .91f}[i] * (u->boost ? 1.85f : 1));
      if (u->boost)
        u->boost--;
      int s = nearby(u->pos);
      if ((s == KEEP || (s >= 0 && s < POSTS && r->owner[s] == 1)) && !(r->clock % 6))
        u->strength = min(100, u->strength + 1);
    }
  }
  if (r->follow)
    r->cursor = a->pos;
  for (int i = 0; i < TEAMS; i++)
    if (r->army[i].active) {
      for (int j = TEAMS; j < ARMIES; j++)
        if (r->army[j].active && distance(r->army[i].pos, r->army[j].pos) < 86) {
          engage(r, i, j);
          return;
        }
    }
  r->held = 0;
  for (int p = 0; p < POSTS; p++) {
    int flag = 0;
    for (int i = 0; i < ARMIES; i++)
      if (r->army[i].active && distance(r->army[i].pos, sites[p]) < 72)
        flag |= i < TEAMS ? 1 : 2;
    int side = flag == 1 ? 1 : flag == 2 ? -1 : 0;
    if (side && r->owner[p] != side) {
      if (r->capture[p] * side < 0)
        r->capture[p] = 0;
      r->capture[p] += side;
      if (r->capture[p] * side >= 120) {
        int item = (int[]){FEAST, ARMOR, HASTE, POWER}[p];
        if (side == 1)
          r->perks[item]++;
        else if (r->owner[p] == 1)
          r->perks[item]--;
        r->owner[p] = side;
        r->capture[p] = 0;
        r->voice = side == 1 ? 8 : 7;
      }
    } else
      r->capture[p] = 0;
    r->held += r->owner[p] == 1;
  }
  int danger = 0;
  for (int i = TEAMS; i < ARMIES; i++)
    if (r->army[i].active && distance(r->army[i].pos, sites[KEEP]) < 72)
      danger = 1;
  r->breach = danger ? r->breach + 1 : 0;
  if (r->breach >= 360) {
    r->mode = LOST;
    r->voice = 10;
    return;
  }
  mission(r);
  if (r->siege >= 900)
    for (int i = 0; i < TEAMS; i++)
      if (r->army[i].active && distance(r->army[i].pos, sites[MILL]) < 75) {
        engage(r, i, ARMIES);
        return;
      }
}
