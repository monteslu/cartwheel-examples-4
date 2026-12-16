#pragma once
#include <stdbool.h>
#include <stdint.h>
#define W 1820
#define H 880
#define KX 175
#define KY 67
#define PATH 711
#define R 17
#define WALL 42
#define ITEMS 32
#define SCORE 3
typedef struct {
  float x, y;
} Pt;
typedef struct {
  float slide, tilt;
  bool grab, cast, join;
} Pad;
typedef struct {
  Pt p;
  float w, h;
  int hp, rune, hit;
} Stone;
typedef struct {
  Pt p, n;
  float length;
} Shield;
enum { WIDE = 1, SMALL, BOLT, FIRE };
typedef struct {
  Pt p, v;
  int kind, to, age;
} Orb;
typedef struct {
  float s, target, error, tilt;
  int size_ticks, fire, cool, ammo, think, hold, wins, hits, wear;
  bool alive, human, wants;
  Shield shield;
  Stone wall[WALL];
} Lord;
enum { SERVE, LIVE, RESULT, WON };
enum { HIT, PARRY, GRAB, THROW, BONUS, FALL, VICTORY };
typedef struct {
  Pt p;
  int kind, who;
} Event;
typedef struct {
  Lord l[4];
  Orb items[ITEMS];
  Pt ball, v;
  bool charged;
  int state, time, age, round, owner, caught, held, last, immune, winner, alive, broken, skill, returns, claims;
  uint32_t rng;
  Event events[24];
  int count;
} Match;
Pt corner(int i, float x, float y);
void new_match(Match *g, uint32_t seed, int human_mask);
void tick(Match *g, Pad pads[4]);
Pt aim(const Match *g);
