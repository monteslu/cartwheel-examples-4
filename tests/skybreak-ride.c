#include "../games/skybreak/src/ride.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(int argc, char **argv) {
  int replay = argc > 2 ? argv[2][0] - '0' : 0;
  for (int k = 0; k < 3; k++) {
    Ride r;
    const int drop[] = {2700, 5400, 10800};
    assert(lroundf(elevation(k, 0) - elevation(k, length(k))) == drop[k]);
    float steepest = 0;
    for (int i = 0; i < length(k); i++) {
      float grade = elevation(k, i) - elevation(k, i + 1);
      steepest = fmaxf(steepest, grade);
      assert(edge(k, i) > fabsf(gate(k, i / 45)) || i % 45 != 0);
    }
    assert(steepest > 4.2f);

    for (int test = 0; test < 4; test++) {
      reset(&r, k, true);
      while (r.phase == RACING && r.tick < 12000) {
        float d = 45 * r.marker - r.s;
        float aim = gate(k, r.marker) * fmaxf(0, 1 - fmaxf(0, d - 3) / 16);
        float err = aim - r.x - .21f * r.slide;
        int steer = test == 0 ? 0 : test == 1 ? -1 : test == 2 ? 0 : (err > .09f) - (err < -.09f);
        if (argc > 1 && k == replay && test == 3)
          putchar("L.Rl_r"[steer + 1 + 3 * (d < 6 && d > 5)]);
        advance(&r, steer, test != 2, false, test == 3 && d < 6 && d > 5);
      }
      if (argc > 1 && k == replay && test == 3)
        putchar(10);
      if (test == 1)
        assert(r.phase == FALL);
      else if (test == 3)
        assert(r.phase == FIRST);
      else
        assert(r.phase == FALL || r.phase == SECOND);
      if (test == 3)
        assert(r.gates == length(k) / 45 - 1);
      if (argc == 1)
        printf("%d %d phase %d tick %d s %.1f gates %d\n", k, test, r.phase, r.tick, r.s, r.gates);
    }
  }
}
