/* rainfield's rules: a floating plot of N x N cells of land, pieces that fall onto it, water that flows over it.
 * Plain C with no engine calls, so the native soak and the rules checks run it with no window. Every length here is
 * in height units (a raise piece lifts a cell by one); the view turns them into metres. One tick is 1/60 s. */
#ifndef RF_SIM_H
#define RF_SIM_H

#include <stdbool.h>
#include <stdint.h>

#define RF_N 12
#define RF_HMAX 9
#define RF_TPS 60
#define RF_LEVEL_TICKS (90 * RF_TPS) /* a level lasts 90 s */
#define RF_LEVEL_MAX 10
#define RF_SPAWN_Y 13.0f /* where a piece appears, in height units over the base */
#define RF_WET 0.04f     /* liquid water under this depth is a film, not a lake's */
#define RF_LAKE_MIN 1.0f /* the least volume a body of water needs to count as a lake */
#define RF_SPILL_MAX 40.0f
#define RF_CALM_MAX 9
#define RF_WARN_TICKS (6 * RF_TPS) /* how long a tremor is telegraphed before the ground settles */
#define RF_FROST_TICKS (11 * RF_TPS)
#define RF_MAX_EVENTS 32
#define RF_QUEUE 3
#define RF_TARGET 30.0f
#define RF_SOURCE_X 1
#define RF_TANK_X (RF_N - 2)

typedef enum { RF_RAISE, RF_CARVE, RF_CLOUD, RF_EMBER, RF_BREAKER, RF_FROST, RF_KIND_COUNT } rf_kind;
typedef enum { RF_READY, RF_PLAY, RF_OVER } rf_state;

/* the hint the HUD shows (what a newcomer reads to know what to do next) */
typedef enum {
  RF_CUE_NONE, RF_CUE_BUILD_RING, RF_CUE_CLOUD_INSIDE, RF_CUE_EMBER_LAKE, RF_CUE_EMBER_DRY, RF_CUE_LEAK, RF_CUE_TREMOR,
  RF_CUE_CARVE, RF_CUE_BREAKER, RF_CUE_FROST, RF_CUE_SPILL_HIGH, RF_CUE_HOLE, RF_CUE_COUNT
} rf_cue;

typedef enum {
  RF_EV_LAND, RF_EV_RAISE, RF_EV_CARVE, RF_EV_CLOUD, RF_EV_BOIL, RF_EV_SCORCH, RF_EV_BREAK, RF_EV_FREEZE, RF_EV_MELT,
  RF_EV_REPAIR, RF_EV_LEVEL, RF_EV_WARN, RF_EV_WARN_OFF, RF_EV_SETTLE, RF_EV_CALM, RF_EV_CALM_EARNED, RF_EV_OVER,
  RF_EV_LAKES, RF_EV_LILY, RF_EV_AURORA, RF_EV_MOVE, RF_EV_ROTATE, RF_EV_BUMP, RF_EV_DROP
} rf_ev_kind;

typedef struct rf_event { rf_ev_kind kind; int x, z; float amount; int64_t points; } rf_event;

typedef struct rf_piece {
  rf_kind kind;
  int shape;        /* index into the kind's shapes */
  int rot;          /* 0..3, quarter turns */
  int x, z;         /* the origin cell */
  float y;          /* the piece's underside, height units */
  bool fast;        /* dropping */
  int n;            /* cells */
  int cx[4], cz[4]; /* its cells on the board, as it stands */
} rf_piece;

typedef struct rf_input {
  int dx, dz;       /* one cell a press (the caller handles repeat), on the board's axes */
  int turn;         /* -1, 0, +1 */
  bool drop;        /* held: fall fast */
  bool calm;        /* pressed */
  bool to;          /* a pointer put the piece on a cell: its pivot goes to (tx, tz), kept on the board */
  int tx, tz;
} rf_input;

typedef struct rf_lake { int cells; float volume, depth_mean, cx, cz; bool lily; int id; } rf_lake;

typedef struct rf_game {
  uint32_t rng, seed;
  rf_state state;
  int tick, level, level_t;
  int8_t h[RF_N][RF_N];
  uint8_t hole[RF_N][RF_N];
  float w[RF_N][RF_N];    /* liquid water depth */
  int course, dealt, intake_z, tank_z;
  float delivered, current[RF_N][RF_N][2], cascade[RF_N][RF_N][4];
  float ice[RF_N][RF_N];  /* frozen water: ground for the water over it, never flows, never leaks */
  int frost_t;            /* ticks the ice has left */
  float leak[RF_N][RF_N]; /* water lost from this cell this tick (edges and holes), for the view's streams */
  float leak_glow[RF_N][RF_N]; /* a slow follower of leak, so a small leak stays visible */
  float spill, spill_max;
  float land, tremor_cap;
  int warn_t;             /* >0: a tremor is coming in this many ticks */
  bool warn_cells[RF_N][RF_N];
  int settles;
  int calms;
  rf_piece cur;
  rf_kind next[RF_QUEUE];
  int next_shape[RF_QUEUE];
  int pieces;             /* pieces landed */
  bool drop_lock;         /* the drop still held from the last piece: the next one waits for a fresh press */
  int intro;              /* index into the opening sequence */
  int rebuild;            /* stones still owed after a calm (the plot is bare: the rim goes up before any cloud) */
  int cloud_at;           /* the tick the last cloud was dealt: clouds come no closer together than rf_cloud_gap */
  int breaker_at;         /* the same for breakers (1.5 x the gap) */
  int rain_t, rain_on_at;
  int64_t score, best;
  int64_t last_gain; int last_gain_t;
  int lakes, lilies; bool aurora;
  rf_lake lake[24]; int nlake;
  uint8_t lake_of[RF_N][RF_N]; /* 0 none, else 1 + index into lake[] */
  float water_total, lake_volume;
  int mult;
  int land_version;       /* bumps when the land, holes or ice change (the view rebuilds the land mesh) */
  int max_lakes_level;    /* most lakes at once this level (5+ earns a calm at the level's end) */
  float boiled_total, leaked_total, rained_total, poured_total;
  int boils, breaks, repairs, freezes, quakes_warned;
  rf_cue cue;
  rf_event ev[RF_MAX_EVENTS]; int nev;
  /* tuning (the rules checks' controls change these) */
  bool no_intro;          /* control: no gentle opening (raw random pieces from the first) */
  bool harsh_quake;       /* control: a tremor halves all the land at once, no warning */
  int spike_level;        /* control: at this level the rain comes six times as fast, clouds keep no gap and breakers come four times as often
                           * (a spike the balance check must catch) */
} rf_game;

void rf_course(rf_game *g, int course);
void rf_new(rf_game *g, uint32_t seed);
void rf_tick(rf_game *g, const rf_input *in);
/* the cells a kind's shape covers at a rotation, relative to the origin (returns the count) */
int rf_shape_cells(rf_kind kind, int shape, int rot, int cx[4], int cz[4]);
int rf_shape_count(rf_kind kind);
/* the height the current piece will land at (its footprint's highest ground or water) */
float rf_landing_y(const rf_game *g, const rf_piece *p);
float rf_fall_speed(const rf_game *g);
/* ground (land and ice) of a cell, and its water surface */
static inline float rf_ground(const rf_game *g, int x, int z) { return (float)g->h[z][x] + g->ice[z][x]; }
static inline float rf_surface(const rf_game *g, int x, int z) { return rf_ground(g, x, z) + g->w[z][x]; }
int rf_mult_lakes(const rf_game *g);
int rf_mult_lilies(const rf_game *g);
int rf_mult_aurora(const rf_game *g);
float rf_refund(int level);
/* the least time between two clouds dealt, ticks: the water comes with the clock, not with how fast pieces are dropped */
int rf_cloud_gap(int level);
int rf_rain_every(int level);
uint32_t rf_hash(const rf_game *g);
const char *rf_kind_name(rf_kind k);
#define RF_AURORA_VOLUME 26.0f
#define RF_LILY_DEPTH 1.25f
#define RF_LILY_CELLS 4

#endif
