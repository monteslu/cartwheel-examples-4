#pragma once
enum { TITLE, MAP, CONTACT, FIGHT, LOOT, LOST, WON };
enum { LEFT, RIGHT, UP, DOWN, ORDER, SPECIAL, BACK, PLAN, CLOSER, WIDER, ACTIONS };
enum { KING, SKUNK, SCOUT, MEDIC, GOOSE, TANK, RAT, BIRD, CAT, DOG, BUG, TRUCK };
enum { POWER, ARMOR, FEAST, HASTE, SPIKES, CHARGE };
enum { TEAMS = 3, ARMIES = 7, POSTS = 4, KEEP = 4, MILL = 5 };
typedef struct {
  float x, y;
} Point;
typedef struct {
  Point pos, goal;
  int active, moving, boost, depart, objective, strength;
  float travel;
} Army;
typedef struct {
  int kind, hp, max, attack, cd, wound, lunge, amount, target;
} Unit;
typedef struct {
  int mode, night, stage, route, pick, tick, delay, parries;
  int squad[3], perks[6], offers[3];
  Unit u[6];
  int focus, guard, cooldown, enemy, wind, target, combo, poison, burst, perfect;
  int voice, turn, seed, rotate;
  Army army[ARMIES];
  int owner[POSTS], capture[POSTS], held, stock, clock, selected, plan, follow, breach, clashes, attacker,
      defender, support;
  Point cursor;
  int zoom, heldKeys, siege, notice, countdown, routed;
} Run;
extern const Point sites[];
extern const int teams[TEAMS][2];
void reset(Run *r, int night);
void step(Run *r, int pressed);
int count(const Run *r, int side);
int threat(const Run *r);
int opponent(int district, int slot, int night);
int path(Point start, Point end, Point out[3]);
Point destination(Point p);
int nearby(Point p);
int raider(int i);
