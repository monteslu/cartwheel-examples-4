// A resistant bed breaks through the turf on the high side of the cut.
// Each lens is anchored on a bank triangle. The bedding plane runs across
// the bank, so neighbouring exposures share a dip even as the hill turns.
static void bedLens(P root, P outward, float length, float depth, float h, float dip, float tilt,
                    float weather) {
  enum { CORNERS = 17, RINGS = 7 };
  BlockEdge face[RINGS][CORNERS];
  P up = PT(0, 1, 0);
  P tangent = unit(cross(outward, up));
  // Hard ribs stand proud. Where the same bed has crumbled, the
  // crown rolls into the slope and the joint nearly disappears.
  float rib = tuftField(root.x * .41f, root.z * .67f);
  float joint = tuftField(root.z * .89f, root.y * .69f);
  float worn = turnProgress(.38f + .96f * rib - .53f * joint);
  float cleft = turnProgress(.26f + 1.41f * joint);
  float wedge = .28f * rib - .61f * joint;
  dip += .28f * tuftField(root.z * .23f, root.x * .13f);
  tilt += .23f + .27f * worn;
  h *= .95f - .36f * worn;
  P normal = unit(add(up, add(mul(tangent, -dip - h * wedge / length), mul(outward, tilt))));
  int corners = 9 + (int)(8 * rnd());
  float beam = cloudCover(add(root, mul(up, .68f * h)));
  float seam = .2f + .48f * rnd();
  float scoured = .18f + .41f * rnd();
  float lean = .18f * (rnd() - .5f);
  float erosion = .4f + .36f * rnd() - .21f * worn;
  Tint lime = blendSun(t3_color_hex(0x9eafbf), t3_color_hex(0xe3c7a7),
                       .48f + .33f * weather + .16f * joint);
  for (int i = 0; i < corners; ++i) {
    float t = (i + .53f * rnd()) * 6.2831853f / corners;
    float x = cosf(t), z = sinf(t);
    float l = (.84f + .31f * rnd()) / fmaxf(.76f, fmaxf(fabsf(x), fabsf(z)));
    float overhang = (.05f + .13f * rnd()) * cleft;
    float notch = scoured * (.35f + .65f * rnd()) * cleft;
    float cap = .8f + .32f * rnd();
    float slope = 1 - (.19f + .35f * worn) * (.66f + .34f * x);
    float edge = .54f + .42f * slope;
    float fault = seam * (.56f + .43f * edge) + .11f * (z * rib - x * joint);
    float crown = turnProgress(.47f - .63f * z + .36f * weather);
    float cut = .039f * (rnd() - .5f);
    for (int k = 0; k < RINGS; ++k) {
      // Embed the base, recess the soft layer and bevel the upper lip.
      float lifts[] = {-1.34f, -.24f, fault - .062f, fault, fault + .067f, .85f, 1};
      float spans[] = {.78f, .99f, edge, edge - notch, edge + .34f * overhang, slope + overhang, erosion};
      float shade[] = {.24f, .65f, .79f, .7f - .41f * cleft, .78f, .92f, .97f};
      float rise = cap * lifts[k] + cut + .02f * rnd();
      float r = spans[k] * l * (.97f + .052f * rnd());
      float a = length * (r * x + lean * rise);
      float b = depth * (r * z - .052f * rise);
      P p = add(root, add(mul(tangent, a), mul(outward, b)));
      p.y += h * (rise + x * wedge * r) + a * dip - b * tilt;
      float moss = k == 6 ? .85f * crown : k == 5 ? .38f * crown : k < 2 ? .32f * rnd() : 0;
      face[k][i] = (BlockEdge){p, up, shade[k] * (.86f + .22f * rnd()), moss};
    }
  }
  P cap = add(root, mul(up, h * (1.08f + .15f * rnd() + .13f * worn)));
  BlockEdge peak = {cap, normal, 1, .36f + .42f * rnd()};
  for (int i = 0; i < corners; ++i) {
    int prev = (i + corners - 1) % corners, next = (i + 1) % corners;
    for (int k = 0; k < RINGS; ++k) {
      P around = t3_vec3_sub(face[k][next].point, face[k][prev].point);
      P top = k + 1 == RINGS ? cap : face[k + 1][i].point;
      P rise = t3_vec3_sub(top, face[k ? k - 1 : k][i].point);
      // The front of the outcrop faces the wheel. Accumulate the
      // two adjacent planes at the bevel without rounding the seam.
      face[k][i].normal = unit(cross(around, rise));
    }
  }
  for (int i = 0; i < corners; ++i) {
    int j = (i + 1) % corners;
    for (int k = 0; k + 1 < RINGS; ++k) {
      fragmentFace(face[k][i], face[k][j], face[k + 1][i], lime, beam);
      fragmentFace(face[k + 1][i], face[k][j], face[k + 1][j], lime, beam);
    }
    fragmentFace(face[RINGS - 1][i], face[RINGS - 1][j], peak, lime, beam);
  }
  P cut = add(root, mul(up, .29f * h));
  for (int k = -1; k <= 1; ++k)
    intercept(add(cut, mul(tangent, .59f * k * length)), fmaxf(.49f * length, .82f * depth), 0);
}

static void limestone(int end) {
  unsigned save = seed;
  seed = 0x24ad12u;
  material(ROCK);
  for (float s = 1; s < end - 9; s += 1.86f + 7.74f * rnd()) {
    if (fabsf(s - 102) < 11 || washout(s))
      continue;
    float strength = tuftField(.026f * s + 67.3f, 13.77f);
    float wet = tuftField(.089f * s, 4.09f);
    if (strength + .44f * wet < -.13f)
      continue;
    float row = 2.63f + 2.86f * rnd();
    float drift = .88f * (rnd() - .5f);
    float dip = .33f * strength + .19f * wet;
    float tilt = .05f + .22f * rnd();
    float size = .62f + 1.74f * rnd() * rnd();
    int fragments = 2 + (int)(6 * rnd());
    float at = s;
    for (int j = 0; j < fragments; ++j) {
      P across, normal;
      float level = fminf(5.91f, fmaxf(1.6f, row + j * drift + .81f * (rnd() - .5f)));
      float t = at;
      float length = size * (.48f + .61f * rnd());
      at += (.32f + .79f * rnd()) * length;
      if (washout(t))
        continue;
      P p = bankBlock(t, 1, level, &across, &normal);
      P side = lateral(bearing(t), 1);
      if (normal.y < .2f || normal.y > .87f || dot(normal, side) > -.31f)
        continue;
      P out = unit(PT(normal.x, 0, normal.z));
      float room = dot(t3_vec3_sub(p, ground(t, shoulder(t, 1))), side);
      // Leave handlebar clearance through the whole turn. Limit the
      // wings more aggressively where the bank cuts across the trail.
      float depth = length * (.29f + .38f * rnd());
      float radius = depth * 1.52f + 1.46f * fabsf(dot(cross(out, PT(0, 1, 0)), side)) * length;
      if (room < .53f + radius || t >= end - 3)
        continue;
      float height = (.42f + .51f * rnd()) * length;
      bedLens(p, out, length, depth, height, dip, tilt, wet);
    }
  }
  seed = save;
}
