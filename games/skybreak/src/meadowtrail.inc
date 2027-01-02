// A trail worn in two meadows by riders taking different approaches.
// A cut follows a particular corner, fades into the main tread and
// leaves a raised strip of grass between the two approaches.
typedef struct {
  float line, cut, load, press;
} MeadowTrail;

static float cutAcross(float s, float start, float inside, float outside, float end) {
  return turnProgress((s - start) / (inside - start)) * turnProgress((end - s) / (end - outside));
}
static MeadowTrail surveyMeadow(float s) {
  float coarse = tuftField(.058f * s, 5.34f);
  float steps = tuftField(.29f * s, .53f * coarse + 4.3f);
  float wet = tuftField(.055f * s, 9.7f);
  float mark = tuftField(.187f * s, 5.91f + .57f * wet);
  float scuff = tuftField(.71f * s, 2.04f);
  float line = .64f * ridgeApex(s + 1.72f) + .54f * coarse + .147f * steps;
  float wear, depth, across;
  float slip = .38f * tuftField(.124f * s, .92f) + .133f * tuftField(.51f * s, .004f * s);
  if (s < 260) {
    // The launch and the landing see much heavier use than the
    // hollow in between. Keep the far lip distinct in helmet view.
    float lift = cutAcross(s, 42, 48, 53, 62);
    float runout = cutAcross(s, 55, 62, 77, 88);
    float worn = tuftField(.37f * s + .4f * wet, 4.1f - .58f * mark);
    wear = .671f + .41f * wet + .23f * mark + .28f * worn + .15f * scuff;
    wear += .31f * runout - .59f * lift + .19f * (1 - turnProgress(s / 18));
    // The short line dives into the first hollow. Further down,
    // one traverse skirts the shoulder above the waterfall.
    float hollow = cutAcross(s, 16, 29, 33, 42);
    float traverse = cutAcross(s, 70, 91, 105, 122);
    float grass = cutAcross(s, 143, 154, 165, 182);
    across = hollow * (-2.24f + .38f * coarse) + traverse * (2.46f - .31f * line)
             - grass * (1.31f + .37f * line);
    depth = .82f * hollow + .62f * traverse + .41f * grass;
  } else {
    wear = .65f + .67f * wet + .38f * mark + .16f * scuff;
    // A shallow rut crosses the high line on entry. The longer
    // exposed cut below leads back into the banked finish.
    float bank = cutAcross(s, 924, 937, 950, 959);
    float lip = cutAcross(s, 973, 985, 995, 1016);
    float landing = cutAcross(s, 1073, 1091, 1096, 1124);
    float sprint = cutAcross(s, 1133, 1150, 1158, 1170);
    across = bank * (1.52f + .32f * wet) - lip * (2.74f + .42f * line)
             + landing * (2.38f - .49f * line) - sprint * (1.36f + .24f * line);
    depth = .49f * bank + .79f * lip + .68f * landing + .56f * sprint;
    wear += .22f * landing + .16f * sprint;
  }
  float cut = line + across + slip * depth;
  float limit = ridgeLimit(s, cut < 0 ? -1 : 1) - .94f;
  cut = copysignf(fminf(limit, fabsf(cut)), cut);
  float press = depth * turnProgress(.82f + .39f * scuff - .62f * wet + .44f * slip);
  return (MeadowTrail){line, cut, turnProgress(wear), press};
}

// The same station is queried by the mesh, footprints, vegetation and
// thousands of grass roots. Interpolate a shared survey at 1/16 station.
// The two windows include all the transitions into singletrack.
static MeadowTrail meadowTrail(float s) {
  enum { RATE = 16, COUNT = (264 + 356) * RATE + 4 };
  static MeadowTrail rows[COUNT];
  static unsigned char ready[COUNT];
  int low = s < 260 ? -24 : 861;
  int offset = s < 260 ? 0 : 264 * RATE + 2;
  float t = (s - low) * RATE;
  int step = (int)t, i = offset + step;
  if (i < 0 || i + 1 >= COUNT || t < 0 || (s < 260 && t > 264 * RATE))
    return surveyMeadow(s);
  for (int k = 0; k < 2; ++k) {
    if (!ready[i + k]) {
      rows[i + k] = surveyMeadow(low + (step + k) / (float)RATE);
      ready[i + k] = 1;
    }
  }
  float b = t - step, a = 1 - b;
  MeadowTrail left = rows[i], right = rows[i + 1];
  return (MeadowTrail){a * left.line + b * right.line, a * left.cut + b * right.cut,
                       a * left.load + b * right.load, a * left.press + b * right.press};
}
static bool secondLine(MeadowTrail p, float x) {
  return p.press > .01f && fabsf(x - p.cut) + .19f * (1 - p.press) < fabsf(x - p.line);
}
static float meadowGap(MeadowTrail p, float x) {
  float gap = fabsf(x - p.line) - (.048f + .315f * p.load);
  return p.press > 0 ? fminf(gap, fabsf(x - p.cut) + .061f - .32f * p.press) : gap;
}
