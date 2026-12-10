/* rainfield_soak: the rules with no window and no GPU. Plays seeds with the newcomer bot (and with the idle control,
 * which must lose) and prints one line a game, then a summary line the rules check reads.
 *   rainfield_soak [games] [ticks] [--idle] [--no-intro] [--harsh-quake] [--spike level] [--first seed] [--pace n] [--competent] [--levels]
 * --competent plays the competent bot (bot.h); --levels adds a line a level a game ("lv: seed=.. level=.. ..."): the
 * spill's peak and what leaked, rained, poured and boiled in it, its tremors, and whether the game ended in it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bot.h"
#include "sim.h"

typedef struct { int reached; float spill_peak, leaked, rained, poured, boiled; int settles, warned, warn_ticks_min, pieces, boils, calms; bool died; } lvstat;

int main(int argc, char **argv) {
  int games = 20, ticks = RF_LEVEL_TICKS * 3, pace = 8, pos = 0, spike = 0, first = 0;
  bool passive = false, idle = false, no_intro = false, harsh = false, competent = false, levels = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--idle")) idle = true;
    else if (!strcmp(argv[i], "--passive")) passive = true;
    else if (!strcmp(argv[i], "--no-intro")) no_intro = true;
    else if (!strcmp(argv[i], "--harsh-quake")) harsh = true;
    else if (!strcmp(argv[i], "--competent")) competent = true;
    else if (!strcmp(argv[i], "--levels")) levels = true;
    else if (!strcmp(argv[i], "--pace") && i + 1 < argc) pace = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--spike") && i + 1 < argc) spike = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--first") && i + 1 < argc) first = atoi(argv[++i]);
    else if (pos == 0) games = atoi(argv[i]), pos++;
    else ticks = atoi(argv[i]);
  }
  int reached2 = 0, quakes = 0, warned = 0, settle_deaths = 0, settle_n = 0;
  float settle_spill = 0;
  long long score_sum = 0;
  for (int s = first; s < first + games; s++) {
    static rf_game g;
    memset(&g, 0, sizeof g);
    g.no_intro = no_intro, g.harsh_quake = harsh, g.spike_level = spike;
    rf_new(&g, 1000u + (uint32_t)s * 7919u);
    rf_bot b;
    rf_bot_init(&b, pace);
    if (competent) rf_bot_competent(&b);
    b.idle = idle, b.passive = passive;
    int t = 0, lv2_at = -1, last_settles = 0, settle_at = -100000, warn_start = -1;
    float spill_max_seen = 0, spill_at_settle = 0;
    lvstat L[RF_LEVEL_MAX + 1];
    memset(L, 0, sizeof L);
    for (int i = 0; i <= RF_LEVEL_MAX; i++) L[i].warn_ticks_min = 1 << 30;
    L[1].reached = 1;
    float prev_leak = 0, prev_rain = 0, prev_pour = 0, prev_boil = 0;
    int prev_pieces = 0, prev_boils = 0, prev_calms = 0, prev_warned = 0;
    while (t < ticks && g.state == RF_PLAY) {
      rf_input in;
      rf_bot_step(&b, &g, &in);
      int lv = g.level;
      int was_warn = g.warn_t;
      rf_tick(&g, &in);
      lvstat *l = &L[lv];
      if (g.spill > spill_max_seen) spill_max_seen = g.spill;
      if (g.spill > l->spill_peak) l->spill_peak = g.spill;
      l->leaked += g.leaked_total - prev_leak, prev_leak = g.leaked_total;
      l->rained += g.rained_total - prev_rain, prev_rain = g.rained_total;
      l->poured += g.poured_total - prev_pour, prev_pour = g.poured_total;
      l->boiled += g.boiled_total - prev_boil, prev_boil = g.boiled_total;
      l->pieces += g.pieces - prev_pieces, prev_pieces = g.pieces;
      l->boils += g.boils - prev_boils, prev_boils = g.boils;
      l->calms += b.calms_used - prev_calms, prev_calms = b.calms_used;
      l->warned += g.quakes_warned - prev_warned, prev_warned = g.quakes_warned;
      if (!was_warn && g.warn_t > 0) warn_start = t;
      if (g.level >= 2 && lv2_at < 0) lv2_at = t;
      if (g.settles != last_settles) {
        last_settles = g.settles, settle_at = t, spill_at_settle = g.spill, l->settles++;
        int lead = warn_start >= 0 ? t - warn_start : 0;
        if (lead < l->warn_ticks_min) l->warn_ticks_min = lead;
        warn_start = -1;
      }
      if (g.level != lv) L[g.level].reached = 1;
      if (t - settle_at == 600) settle_spill += g.spill - spill_at_settle, settle_n++;
      if (g.state == RF_OVER) {
        l->died = true;
        if (t - settle_at < 600) settle_deaths++;
      }
      t++;
    }
    reached2 += lv2_at >= 0;
    quakes += g.settles, warned += g.quakes_warned;
    score_sum += g.score;
    if (levels)
      for (int i = 1; i <= RF_LEVEL_MAX; i++) {
        if (!L[i].reached) break;
        const lvstat *l = &L[i];
        printf("lv: seed=%d level=%d spill_peak=%.1f leaked=%.1f rained=%.1f poured=%.1f boiled=%.1f pieces=%d boils=%d calms=%d warned=%d settles=%d warn_min=%d died=%d\n",
               s, i, l->spill_peak, l->leaked, l->rained, l->poured, l->boiled, l->pieces, l->boils, l->calms, l->warned, l->settles,
               l->settles ? l->warn_ticks_min : -1, l->died);
      }
    printf("seed %d: ticks=%d level=%d score=%lld pieces=%d lakes=%d spill_peak=%.1f leaked=%.1f boiled=%.1f boils=%d warned=%d settles=%d calms_used=%d over=%d hash=%08x\n",
           s, t, g.level, (long long)g.score, g.pieces, g.lakes, spill_max_seen, g.leaked_total, g.boiled_total, g.boils, g.quakes_warned, g.settles,
           b.calms_used, g.state == RF_OVER, rf_hash(&g));
  }
  printf("summary games=%d reached_level2=%d settles=%d warned=%d mean_score=%lld settle_deaths=%d settle_spill_mean=%.2f\n", games, reached2, quakes, warned,
         games ? score_sum / games : 0, settle_deaths, settle_n ? settle_spill / (float)settle_n : 0.0f);
  return 0;
}
