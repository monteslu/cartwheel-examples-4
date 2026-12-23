#pragma once
enum { TITLE, MAP, LINEUP, FIGHT, LOOT, LOST, WON };
enum { LEFT, RIGHT, UP, DOWN, ORDER, SPECIAL, BACK };
enum { KING, SKUNK, SCOUT, MEDIC, GOOSE, TANK, RAT, BIRD, CAT, DOG, BUG, TRUCK };
enum { POWER, ARMOR, FEAST, HASTE, SPIKES, CHARGE, RECRUIT };
typedef struct {
  int kind, hp, max, attack, cd, wound, lunge, amount, target;
} Unit;
typedef struct {
  int mode, night, stage, route, pick, slot, tick, delay, parries;
  int squad[3], unlocked, perks[6], offers[3], history[5];
  Unit u[6];
  int focus, guard, cooldown, enemy, wind, target, combo, poison, burst, perfect;
  int voice, turn, seed, rotate;
} Run;
void reset(Run *r, int night);
void step(Run *r, int pressed);
void encounter(Run *r);
int count(const Run *r, int side);
int threat(const Run *r);
int bonus(const Run *r);
int opponent(int district, int slot, int night);
