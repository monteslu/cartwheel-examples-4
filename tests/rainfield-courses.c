/* The short route through each course and the same board left alone. */
#include "sim.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  for (int c = 1; c <= 3; c++) for (int play = 0; play <= 1; play++) {
    rf_game g = {0};
    rf_course(&g, c);
    const int x[] = {4, 6, 3, 9, 2}, z[] = {g.intake_z, 6, 2, 8, 1};
    for (int i = 0; i <= RF_LEVEL_TICKS && g.state == RF_PLAY; i++) {
      rf_input in = {0};
      int n = i / 45;
      if (play && i % 45 == 2 && n < 5)
        in = (rf_input){.to = true, .tx = x[n], .tz = z[n], .turn = n == 1, .drop = true};
      rf_tick(&g, &in);
    }
    printf("course %d %s: tick %d, delivered %.2f, spilled %.2f\n", c, play ? "played" : "idle", g.tick, g.delivered, g.spill);
    assert(g.state == RF_OVER);
    assert((g.delivered >= RF_TARGET && g.spill < g.spill_max) == play);
    assert(g.delivered <= g.poured_total);
  }
}
