// Follow a curved limb without flipping its seam when it passes
// vertical. A ring shares its profile, lighting and grain with the
// next segment. The arm tapers away inside the last leaf cluster.
typedef struct {
  P p;
  Tint light;
  float u, v;
} Cambium;
enum { TRUNK_SIDES = 14 };
static void barkVertex(Cambium a) { vertex(a.p, a.light, a.u, a.v); }
static void growth(const P *path, const float *radius, int rows, int sides, float grain, float breadth,
                   float phase, float exposure, Tint hue) {
  if (sides > TRUNK_SIDES || sides < 3 || rows < 2)
    CW_FATAL("Skybreak invalid bark profile");
  Cambium prior[TRUNK_SIDES + 1];
  P reference = lateral(phase, 1);
  float barkU = grain + (.108f - breadth * .5f) * sinf(phase * 5.51f);
  float depth = fminf(1, breadth * 7);
  float start = .981f - (.072f - .06f * depth) * (.5f + .5f * cosf(phase));
  float run = (.075f + .13f * depth) * (.89f + .084f * sinf(phase));
  for (int k = 0; k < rows; ++k) {
    int l = k ? k - 1 : k, h = k + 1 < rows ? k + 1 : k;
    P chord = t3_vec3_sub(path[h], path[l]);
    float length = sqrtf(fmaxf(1e-9f, dot(chord, chord)));
    P axis = mul(chord, 1 / length);
    if (fabsf(dot(axis, reference)) > .94f)
      reference = fabsf(axis.y) > .75f ? PT(1, 0, 0) : PT(0, 1, 0);
    P across = unit(cross(axis, reference));
    reference = cross(across, axis);
    float taper = fminf(.55f, (radius[l] - radius[h]) / length);
    float t = k / (rows - 1.f);
    float sway = .0081f * sinf(phase + 4.7f * t);
    float shade = .85f + .15f * cosf(phase * 1.03f + 6 * t);
    float rim = .88f + .24f * turnProgress(t * 4) - .17f * turnProgress((t - .81f) * 4);
    Cambium first = {0}, last = {0}, prev = {0};
    for (int j = 0; j <= sides; ++j) {
      float u = (float)j / sides;
      Cambium q = {0};
      if (j == sides)
        q = first;
      else {
        float a = u * 6.283185307f;
        float rough = .079f * cosf(a * 3 + phase + .49f * t) + .045f * sinf(a * 5 - phase + 1.6f * t);
        P outward = add(mul(reference, cosf(a)), mul(across, sinf(a)));
        float foot = 1.f - turnProgress(t * 3);
        q.p = add(path[k], mul(outward, radius[k] * (1 + rough * (1 + .77f * foot))));
        P normal = unit(add(outward, mul(axis, taper)));
        float patch = turnProgress(.55f + .33f * sinf(a * 2 + phase + t * 7) + .38f * cosf(t * 12 - a * 3));
        float direct = exposure * shade * (.53f + .47f * patch);
        q.light = daylight(lit(hue, rim * (.94f + rough)), normal, direct);
        q.v = start - run * t + .003f * sinf(a * 2 + phase + t * 1.8f);
        if (!j)
          first = q;
      }
      q.u = barkU + breadth * (u - .5f) + sway;
      Cambium old = k ? prior[j] : q;
      if (k && j) {
        barkVertex(prev);
        barkVertex(old);
        barkVertex(last);
        barkVertex(last);
        barkVertex(old);
        barkVertex(q);
      }
      prior[j] = q;
      prev = old;
      last = q;
    }
  }
}
static void hardwoodFoot(P foot, P knee, P fork, P crown, float s, float d, float h, float grain, float phase,
                         float exposure, Tint hue) {
  P sway = lateral(phase + 1.14f, h * .0126f);
  const P centre[] = {add(foot, PT(0, -.157f * h, 0)),
                      foot,
                      add(betweenPoints(foot, knee, .33f), mul(sway, .24f)),
                      knee,
                      add(betweenPoints(knee, fork, .52f), sway),
                      fork,
                      betweenPoints(fork, crown, .49f),
                      crown};
  const float girth[] = {.051f * h, .038f * h, .028f * h, .023f * h,
                         .019f * h, .016f * h, .010f * h, .002f * h};
  growth(centre, girth, 8, TRUNK_SIDES, grain, .181f, phase, exposure, hue);
  // The opposite headland has its own survey. Only the park along
  // the riding line carries the coordinates for a root fan.
  if (d < 13 || d > 200 || s < 0 || s > MAX_STATIONS - LEAD_IN - 3)
    return;
  // Roots meet the exact two ground triangles under their individual
  // tips. On steep ground the uphill roots can climb above the base.
  int roots = 4 + (int)(1.6f + 1.54f * cosf(phase * 4));
  for (int i = 0; i < roots; ++i) {
    float a = phase + 6.283185f * i / roots + .23f * cosf(i * 3.7f + phase);
    float length = h * (.093f + .035f * sinf(phase + i * 5.9f));
    P tip = parkPoint(s + sinf(a) * length / 1.87f, d + cosf(a) * length);
    P mid = betweenPoints(foot, tip, .39f);
    mid = add(add(mid, mul(sway, sinf(a))), PT(0, h * .006f, 0));
    P root[] = {add(foot, PT(0, .058f * h, 0)), mid, add(tip, PT(0, -.039f * h, 0))};
    float radius[] = {.019f * h, .012f * h, .002f * h};
    growth(root, radius, 3, 5, grain, .072f, a, exposure * .73f, hue);
  }
}
