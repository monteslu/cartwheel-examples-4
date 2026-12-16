/* rainfield's bot: plays like a newcomer who reads only what the screen shows (the hint line, the landing
 * footprint, the next piece, the glowing leaks and the marked peaks). It moves the piece one cell at a time at a
 * person's pace and asks for what a pad press would do; rainfield_auto turns that into pad presses. */
#ifndef RF_BOT_H
#define RF_BOT_H
#include "sim.h"

typedef struct rf_bot {
  int piece_seen;   /* g->pieces when the plan was made */
  bool planned;
  int tx, tz, trot;
  int wait;         /* ticks to the next press */
  int pace;         /* ticks between presses */
  bool idle;        /* the control: never moves, never turns, drops every piece where it appears */
  bool passive;     /* never presses anything at all */
  int calms_used;
  bool competent;   /* a player who knows the game (rf_bot_competent) */
} rf_bot;

void rf_bot_init(rf_bot *b, int pace);
/* a competent player: quicker hands, and plays ahead (rules checks of the later levels; the game never uses it) */
void rf_bot_competent(rf_bot *b);
/* one tick's intent (at most one move, one turn, the drop held once lined up) */
void rf_bot_step(rf_bot *b, const rf_game *g, rf_input *out);

#endif
