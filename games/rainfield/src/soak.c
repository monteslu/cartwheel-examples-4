/* rainfield_soak: the rules with no window and no GPU. Plays seeds with the newcomer bot (and with the idle control,
 * which must lose) and prints one line a game, then a summary line the rules check reads.
 *   rainfield_soak [games] [ticks] [--idle] [--no-intro] [--harsh-quake] [--pace n] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bot.h"
#include "sim.h"

int main(int argc, char **argv) {
  int games = 20, ticks = RF_LEVEL_TICKS * 3, pace = 8, pos = 0;
  bool passive = false, idle = false, no_intro = false, harsh = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--idle")) idle = true;
    else if (!strcmp(argv[i], "--passive")) passive = true;
    else if (!strcmp(argv[i], "--no-intro")) no_intro = true;
    else if (!strcmp(argv[i], "--harsh-quake")) harsh = true;
    else if (!strcmp(argv[i], "--pace") && i + 1 < argc) pace = atoi(argv[++i]);
    else if (pos == 0) games = atoi(argv[i]), pos++;
    else ticks = atoi(argv[i]);
  }
  int reached2 = 0, quakes = 0, warned = 0, settle_deaths = 0, settle_n = 0;
  float settle_spill = 0;
  long long score_sum = 0;
  for (int s = 0; s < games; s++) {
    static rf_game g;
    memset(&g, 0, sizeof g);
    g.no_intro = no_intro, g.harsh_quake = harsh;
    rf_new(&g, 1000u + (uint32_t)s * 7919u);
    rf_bot b;
    rf_bot_init(&b, pace);
    b.idle = idle, b.passive = passive;
    int t = 0, lv2_at = -1, last_settles = 0, settle_at = -100000;
    float spill_max_seen = 0, spill_at_settle = 0;
    while (t < ticks && g.state == RF_PLAY) {
      rf_input in;
      rf_bot_step(&b, &g, &in);
      rf_tick(&g, &in);
      if (g.spill > spill_max_seen) spill_max_seen = g.spill;
      if (g.level >= 2 && lv2_at < 0) lv2_at = t;
      if (g.settles != last_settles) last_settles = g.settles, settle_at = t, spill_at_settle = g.spill;
      if (t - settle_at == 600) settle_spill += g.spill - spill_at_settle, settle_n++;
      if (g.state == RF_OVER && t - settle_at < 600) settle_deaths++;
      t++;
    }
    reached2 += lv2_at >= 0;
    quakes += g.settles, warned += g.quakes_warned;
    score_sum += g.score;
    printf("seed %d: ticks=%d level=%d score=%lld pieces=%d lakes=%d spill_peak=%.1f leaked=%.1f boiled=%.1f boils=%d warned=%d settles=%d calms_used=%d over=%d hash=%08x\n",
           s, t, g.level, (long long)g.score, g.pieces, g.lakes, spill_max_seen, g.leaked_total, g.boiled_total, g.boils, g.quakes_warned, g.settles,
           b.calms_used, g.state == RF_OVER, rf_hash(&g));
  }
  printf("summary games=%d reached_level2=%d settles=%d warned=%d mean_score=%lld settle_deaths=%d settle_spill_mean=%.2f\n", games, reached2, quakes, warned,
         games ? score_sum / games : 0, settle_deaths, settle_n ? settle_spill / (float)settle_n : 0.0f);
  return 0;
}
