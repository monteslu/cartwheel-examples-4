// Short, previously grazed turf grows between the taller tussocks.
// Its youngest leaves rise from a common sheath, the older ones fan
// out and lie down in the wake of the tyres. Keep the centreline bare.
static t3_mesh *fescue[PATCHES];
enum { FESCUE_POINTS = 126900 };
_Static_assert(FESCUE_POINTS <= MAXV, "Cut turf must fit the strip scratch buffer");
static void shortGrass(int id, int slot) {
  if (route != CROWNLINE)
    return;
  material(PLAIN);
  unsigned saved = seed;
  seed = 0x6e274bd3u ^ (unsigned)id * 0x1932b149u;
  int samples = openSlope ? 10140 : 6990;
  for (int i = 0; i < samples && n <= FESCUE_POINTS - 21; ++i) {
    float at = METRES * rnd(), s = id * METRES + at;
    if (washout(s))
      continue;
    int side = rnd() < .5f ? -1 : 1;
    float rim = shoulder(s, side), edge = margin(s, side);
    // Prefer the wheel margin but do not plant a line of identical
    // length along either edge of the furrow.
    float r = rnd(), gap = (rim - edge + .098f) * r * (.58f + .42f * r) - .098f;
    float x = (edge + gap) * side;
    if (openSlope) {
      x = side * rim * r;
      gap = fabsf(x - meadowLine(s)) - (.051f + .22f * meadowWear(s));
    } else if (side < 0) {
      float split = wornLine(s);
      if (split < -.26f)
        gap = fminf(gap, fabsf(x - split) - branchWidth(s));
    }
    float cushion = tuftField(1.31f * s + x, 2.418f * x - .47f * s);
    float wind = tuftField(.54f * s - .29f * x, .95f * x + .31f * cushion);
    float cut = tuftField(s * 6.23f + .31f * cushion, 4.6f * x + s * 1.78f);
    float wear = turnProgress(.57f + gap * 4.57f + cut * .57f + cushion * .34f);
    if (wear < .05f || rnd() > .79f + cushion * .58f + .271f * cut + .14f * wear)
      continue;
    Footing f = footing(at, x);
    if (atFord(s) && wetStone(s, f.base) > .23f)
      continue;
    P up = unit(add(f.normal, PT(0, .48f, 0)));
    P root = add(f.base, mul(f.normal, -.0057f));
    float exposed = cloudCover(f.base);
    float dry = turnProgress(.28f - .69f * wind + .27f * cut - .23f * cushion);
    float h = (.033f + .055f * rnd()) * (.92f + .38f * cushion + .35f * cut) * (.37f + .63f * wear);
    P fall = add(mul(f.across, .75f * wind + .23f * cushion), mul(f.uphill, .31f * cut - .41f));
    float blade = 1;
    if (openSlope) {
      // Long grass bends over shorter, greener shoots. The crosswind
      // changes with exposure and sweeps across the side of the bank.
      float shelter = tuftField(.173f * s - .27f * x, .31f * x + .064f * s + .21f * wind);
      float soft = turnProgress(.68f + .6f * shelter + .23f * wind);
      float inside = turnProgress((gap + .16f) / .43f);
      h *= 1 + wear * inside * (.45f + .63f * soft);
      blade += inside * (.49f + .29f * soft + .31f * cut);
      fall = add(fall, mul(f.across, .43f * shelter - .17f * dry));
      dry *= 1 - .37f * soft;
    }
    Tint paint = blendSun((Tint){.117f, .202f, .027f}, (Tint){.296f, .273f, .047f}, dry);
    P tilt = unit(add(up, mul(fall, -.47f)));
    Tint young = leafLight(lit(paint, .66f + .47f * rnd() + .28f * cushion), tilt, exposed);
    Tint sheath = lit(young, .19f + .11f * (1 - wear));
    float phase = 6.283185f * rnd();
    int count = 4 + (int)(4 * rnd());
    for (int k = 0; k < count; ++k) {
      float a = phase + k * 2.39996f + .77f * rnd();
      float age = (k + rnd()) / count;
      P axis = add(mul(f.across, cosf(a)), mul(f.uphill, sinf(a)));
      P base = add(root, mul(axis, .007f + .019f * age));
      float length = h * (.68f + .62f * rnd());
      P lean = add(mul(fall, .72f), mul(axis, .21f + age * .89f));
      P tip = add(base, mul(add(mul(up, 1.08f - .67f * age * age), lean), length));
      P side = add(cross(axis, up), mul(axis, .89f * (rnd() - .5f)));
      P width = mul(side, blade * (.0025f + .0034f * rnd()));
      Tint fresh = lit(young, .71f + .48f * rnd() + .21f * (1 - age));
      vertex(add(base, width), sheath, 0, 0);
      vertex(t3_vec3_sub(base, width), lit(sheath, .83f), 0, 0);
      leaf(tip, fresh, length * .55f);
      leafEdges(false);
    }
  }
  storeMeadow(&fescue[slot], FESCUE_POINTS);
  seed = saved;
}
