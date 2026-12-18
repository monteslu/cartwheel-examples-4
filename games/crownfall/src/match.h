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
#define BUMPER 145
#define ITEMS 32
#define SCORE 3
#define HOLD_TICKS 180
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
enum { WIDE = 1, SMALL, BOLT, FIRE, MEND, SMITE, SHOT, BLOCK, READY, STEAL, MOLOTOV, RAINBOW };
typedef struct {
  Pt p, v, gate;
  int kind, to, age, from;
  float lane, distance;
} Orb;
typedef struct {
  float s, target, error, tilt;
  int size_ticks, fire, cool, ammo, think, hold, wins, hits, smite, parry;
  bool alive, human, wants;
  Shield shield;
  Stone wall[WALL];
} Lord;
enum { SERVE, LIVE, RESULT, WON };
enum { HIT, PARRY, GRAB, THROW, BONUS, FALL, VICTORY, LAUNCH, BLAST, SHATTER };
typedef struct {
  Pt p;
  int kind, who, effect;
} Event;
enum { RAINBOW_TICKS = 600 };
typedef struct {
  Pt ball, v;
  bool charged;
  int owner, last, immune;
} Star;
typedef struct {
  Lord l[4];
  Orb items[ITEMS];
  Star rainbow;
  int rainbow_ticks;
  Pt ball, v;
  bool charged;
  int state, time, age, round, owner, caught, held, last, immune, winner, alive, broken, skill, returns, claims, blocked,
      missed;
  uint32_t rng;
  Event events[24];
  int count;
} Match;
Pt corner(int i, float x, float y);
void new_match(Match *g, uint32_t seed, int human_mask);
void tick(Match *g, Pad pads[4]);
Pt aim(const Match *g);
int target_for(const Match *g, int from);
