// A local 7 by 3 formation follows the encounter on the canal map.
// Occupancy moves atomically. Walk ticks interpolate only the display.
int terrain(const Run *r, int cell) {
  int x = cell % 7, y = cell / 7;
  if (r->bridge && x >= 2 && x <= 4)
    return y == 1 ? DECK : WATER;
  // On the south bank lookout positions and hiding spots trade edges.
  if (r->center.y > 675)
    y = 2 - y;
  if (!y && (x == 0 || x == 6))
    return RIDGE;
  if (y == 2 && (x == 1 || x == 5))
    return COVER;
  return OPEN;
}
int occupant(const Run *r, int cell) {
  for (int i = 0; i < 6; i++)
    if (r->u[i].hp && r->u[i].cell == cell)
      return i;
  return -1;
}
int gap(int a, int b) {
  int dx = a % 7 - b % 7, dy = a / 7 - b / 7;
  return max(max(dx, -dx), max(dy, -dy));
}
int reach(const Run *r, int i) {
  const Unit *u = r->u + i;
  return (int[]){2, 4, 5, 4, 3, 2, 2, 6, 2, 2, 4, 6}[u->kind] + (terrain(r, u->cell) == RIDGE);
}
// First step of a shortest orthogonal route, including routes round occupied tiles.
int routeCell(const Run *r, int a, int b) {
  if (a == b)
    return a;
  int first[CELLS], queue[CELLS], n = 1;
  for (int i = 0; i < CELLS; i++)
    first[i] = -1;
  queue[0] = a;
  first[a] = a;
  for (int j = 0; j < n; j++) {
    int c = queue[j];
    for (int i = 0; i < 4; i++) {
      int d = c + (int[]){1, -1, 7, -7}[i];
      if (d < 0 || d >= CELLS || gap(c, d) > 1 || first[d] >= 0 || terrain(r, d) == WATER)
        continue;
      if (d != b && occupant(r, d) >= 0)
        continue;
      first[d] = j ? first[c] : d;
      if (d == b)
        return first[d];
      queue[n++] = d;
    }
  }
  return -1;
}
static void place(Unit *u, int c) {
  u->cell = u->from = u->goal = c;
  u->mark = -1;
}
static void formation(Run *r) {
  Point a = r->army[r->attacker].pos, b = r->defender == ARMIES ? sites[MILL] : r->army[r->defender].pos;
  float x = (a.x + b.x) / 2, y = (a.y + b.y) / 2;
  r->bridge = x >= 766 && x <= 1114 && (fabsf(y - 176) < 80 || fabsf(y - 515) < 80 || fabsf(y - 824) < 80);
  r->center = (Point){r->bridge ? 940
                      : x < 940 ? fminf(620, fmaxf(290, x))
                                : fmaxf(1260, fminf(1610, x)),
                      fminf(875, fmaxf(176, y))};
  if (r->bridge)
    r->center.y = y < 345 ? 176 : y < 670 ? 515 : 824;
  if (r->defender == ARMIES)
    r->center = (Point){1460, 551};
  for (int i = 0; i < 6; i++)
    place(&r->u[i], (int[]){9, 1, 14, 11, 5, 20}[i]);
  r->tactics = r->chosen = r->flash = r->joining = 0;
  r->treat = r->chapter >= FONDUE ? 8 : -1;
  r->treatTime = 0;
  r->aim = 9;
  r->relief = -1;
  if (!r->u[2].hp) {
    float best = 1e6f;
    for (int i = 0; i < TEAMS; i++)
      if (i != r->attacker && r->army[i].active) {
        float d = distance(a, r->army[i].pos);
        if (d < best) {
          best = d;
          r->relief = i;
        }
      }
  }
}
static void walk(Run *r, int i, int cell) {
  Unit *u = r->u + i;
  if (cell < 0 || occupant(r, cell) >= 0)
    return;
  u->from = u->cell;
  u->cell = cell;
  u->walk = 12;
  u->hidden = terrain(r, cell) == COVER;
  if (i < 3)
    r->moves++;
}
static void maneuver(Run *r, int keys) {
  if (keys >> PLAN & 1) {
    r->tactics ^= 1;
    if (!r->u[r->chosen].hp)
      r->chosen = lead(r, 0);
    r->aim = r->u[r->chosen].cell;
  }
  if (!r->tactics)
    return;
  if (keys >> BACK & 1) {
    do
      r->chosen = (r->chosen + 1) % 3;
    while (!r->u[r->chosen].hp);
    r->aim = r->u[r->chosen].cell;
  }
  int x = r->aim % 7, y = r->aim / 7;
  r->aim = min(6, max(0, x + (keys >> RIGHT & 1) - (keys >> LEFT & 1))) +
           7 * min(2, max(0, y + (keys >> DOWN & 1) - (keys >> UP & 1)));
  if ((keys >> SPECIAL & 1) && r->relief >= 0 && !r->joining && r->stock >= 2) {
    r->stock -= 2;
    r->joining = 1;
    r->voice = 4;
  }
  if (keys >> ORDER & 1) {
    Unit *u = r->u + r->chosen;
    int j = occupant(r, r->aim);
    if (j >= 3) {
      u->mark = j;
      u->goal = u->cell;
    } else if (j >= 0 && j != r->chosen) {
      r->chosen = j;
      return;
    } else if (terrain(r, r->aim) != WATER && routeCell(r, u->cell, r->aim) >= 0) {
      u->goal = r->aim;
      u->mark = -1;
    } else
      return;
    r->orders++;
    r->voice = 1;
  }
}
static void motion(Run *r) {
  if (r->treatTime)
    r->treatTime--;
  if (r->flash)
    r->flash--;
  if (r->joining) {
    Army *a = &r->army[r->relief];
    Point goal = a->goal;
    a->goal = r->army[r->attacker].pos;
    advance(a, 4);
    float d = distance(a->pos, a->goal);
    a->goal = goal;
    if (d <= 90) {
      int cell = 14;
      while (cell >= 0 && (terrain(r, cell) == WATER || occupant(r, cell) >= 0))
        cell--;
      r->support = r->relief;
      r->relief = -1;
      r->joining = 0;
      r->squad[2] = r->crew[r->support][0];
      unit(r, 2, r->squad[2]);
      place(&r->u[2], cell);
      r->voice = 4;
    }
  }
  for (int i = 0; i < 6; i++) {
    Unit *u = r->u + i;
    if (!u->hp)
      continue;
    if (u->walk && --u->walk)
      continue;
    if (i < 3 && u->cell == r->treat && u->goal == u->cell) {
      r->treat = -1;
      r->treatTime = 80;
      r->voice = 4;
      if (r->chapter == FONDUE) {
        for (int j = 0; j < 3; j++)
          if (r->u[j].hp < r->u[j].max)
            heal(&r->u[j], 32);
      } else if (r->chapter == FREEZE)
        r->guard = 91;
      else
        r->focus = 100;
    }
    if (u->mark >= 0 && !r->u[u->mark].hp)
      u->mark = -1;
    if (u->cell != u->goal) {
      if (occupant(r, u->goal) >= 0)
        u->goal = u->cell;
      else {
        int next = routeCell(r, u->cell, u->goal);
        if (next < 0)
          u->goal = u->cell;
        else
          walk(r, i, next);
      }
    }
  }
}
static int nearest(const Run *r, int i) {
  int t = -1, d = 99, side = i < 3 ? 3 : 0;
  for (int j = side; j < side + 3; j++)
    if (r->u[j].hp) {
      int v = gap(r->u[i].cell, r->u[j].cell);
      if (v < d) {
        d = v;
        t = j;
      }
    }
  return t;
}
static void closeIn(Run *r, int i, int t) {
  Unit *u = r->u + i;
  if (u->walk || u->goal != u->cell)
    return;
  walk(r, i, routeCell(r, u->cell, r->u[t].cell));
  u->goal = u->cell;
}
int flanked(const Run *r, int i, int t) {
  int a = r->u[i].cell, c = r->u[t].cell;
  for (int j = 0; j < 3; j++)
    if (i != j && r->u[j].hp) {
      int b = r->u[j].cell;
      if (gap(b, c) <= 2 && (a % 7 - c % 7) * (b % 7 - c % 7) + (a / 7 - c / 7) * (b / 7 - c / 7) < 0)
        return 1;
    }
  return 0;
}
static int positional(Run *r, int i, int t, int dmg) {
  Unit *u = r->u + i, *v = r->u + t;
  int bonus = 0;
  if (terrain(r, u->cell) == RIDGE) {
    dmg += 8;
    bonus |= HIGH;
  }
  if (u->hidden) {
    dmg += 24;
    bonus |= AMBUSH;
    u->hidden = 0;
  }
  if (flanked(r, i, t)) {
    dmg += 14;
    bonus |= FLANK;
  }
  if (u->kind == GOOSE && u->mark == t && v->kind != BOAR && gap(u->cell, v->cell) > 1) {
    int c = routeCell(r, v->cell, u->cell);
    if (c >= 0 && occupant(r, c) < 0) {
      walk(r, t, c);
      v->goal = c;
      bonus |= PULL;
    }
  }
  if (bonus) {
    r->bonus = bonus;
    r->flash = 54;
  }
  return dmg;
}
