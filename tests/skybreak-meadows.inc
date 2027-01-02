static float turnProgress(float t) {
  t = fmaxf(0, fminf(1, t));
  return t * t * (3 - 2 * t);
}
#include "../games/skybreak/src/field.inc"
#include "../games/skybreak/src/meadowtrail.inc"

// Sample the two worn lines on both sides of every mesh seam. The
// survey cache must agree with the continuous terrain everywhere.
static void checkMeadows(void) {
  int cuts = 0, stubble = 0, firm = 0;
  float minimum = 10, error = 0, difference = 0;
  for (int meadow = 0; meadow < 2; ++meadow) {
    float start = meadow ? 862 : -23, end = meadow ? 1216 : 239;
    MeadowTrail prev = meadowTrail(start);
    bool crossing = false;
    for (int i = 0; i < (end - start) * 64; ++i) {
      float s = start + i / 64.f;
      MeadowTrail p = meadowTrail(s), exact = surveyMeadow(s);
      error = fmaxf(error, fmaxf(fabsf(p.line - exact.line), fabsf(p.cut - exact.cut)));
      difference = fmaxf(difference, fmaxf(fabsf(p.line - prev.line), fabsf(p.cut - prev.cut)));
      minimum = fminf(minimum, ridgeLimit(s, p.cut < 0 ? -1 : 1) - fabsf(p.cut));
      assert(isfinite(p.line) && isfinite(p.cut));
      assert(p.load >= 0 && p.press >= 0 && p.load <= 1 && p.press <= 1);
      assert(meadowGap(p, p.line) < 0);
      assert(!secondLine(p, p.line));
      bool open = fabsf(p.cut - p.line) > .81f;
      cuts += open && !crossing;
      crossing = open;
      if (p.press > .35f && fabsf(p.cut - p.line) > 1.4f) {
        assert(meadowGap(p, p.cut) < 0);
        assert(secondLine(p, p.cut));
        assert(meadowGap(p, (p.line + p.cut) / 2) > .3f);
        ++stubble;
      }
      firm += p.load > .73f;
      prev = p;
    }
  }
  assert(cuts == 7 && stubble > 6000 && firm > 13500);
  assert(minimum > 1.84f && error < .001f && difference < .019f);
  puts("Meadows: seven splits, tyre clearance, grass between ruts, sub-millimetre survey");
}
