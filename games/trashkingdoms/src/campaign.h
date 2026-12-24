#pragma once
enum { TITLE, MAP, CONTACT, FIGHT, LOOT, LOST, WON, STORY };
enum { CANAL, LAUNDRY, COURT, FONDUE, FREEZE, LUNA, CHAPTERS };
enum { LEFT, RIGHT, UP, DOWN, ORDER, SPECIAL, BACK, PLAN, CLOSER, WIDER, ACTIONS };
enum { KING, SKUNK, SCOUT, MEDIC, GOOSE, TANK, RAT, BIRD, CAT, DOG, BUG, BOAR };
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
  int cell, from, walk, goal, mark, hidden, stolen;
  int kind, hp, max, attack, cd, wound, lunge, amount, target;
} Unit;
typedef struct {
  int mode, night, stage, route, pick, tick, delay, parries;
  int treat, treatTime;
  int chapter, progress, evidence, cargo[TEAMS], news, newsTime;
  int crew[TEAMS][3], editing, slot, swap, recruit, vacancy;
  Point center;
  int bridge, tactics, chosen, aim, relief, joining, bonus, flash, moves, orders;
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

enum { OPEN, WATER, RIDGE, COVER, DECK, CELLS = 21 };
enum { FLANK = 1, AMBUSH = 2, HIGH = 4, PULL = 8, BLOCK = 16 };
int terrain(const Run *r, int cell);
int occupant(const Run *r, int cell);
int reach(const Run *r, int i);
int gap(int a, int b);
int routeCell(const Run *r, int a, int b);
int flanked(const Run *r, int i, int t);

int clue(const Run *r, int site);
