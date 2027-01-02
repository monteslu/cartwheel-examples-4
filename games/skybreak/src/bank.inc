// Populate the turf triangles outside the rideable rim. The downhill shelf
// may be several metres wider than the path, or vanish at a sheer face.
static t3_mesh *meadow[PATCHES];
#include "alpine.inc"
#include "undergrowth.inc"
#include "outfield.inc"
// The longest leaf in a fan folds and rolls around its midrib. Hold
// back one extra joint per fan only in the taller patches. No change
// to the ground sample or the distribution of the other blades.
static void foldedGrass(P foot, P tip, P width, P normal, Tint root, Tint sun, float height, float age) {
  P mid = add(foot, mul(t3_vec3_sub(tip, foot), .55f));
  mid = add(mid, mul(normal, (.11f + .14f * age) * height));
  P transverse = cross(normal, width);
  mid = add(mid, mul(transverse, 5.8f * (age - .4f)));
  P rib = add(mul(width, .81f - .34f * age), mul(transverse, .38f + .55f * age));
  P left = add(mid, rib), right = t3_vec3_sub(mid, rib);
  Tint front = lit(sun, .72f + .15f * age), back = lit(sun, .44f + .18f * age);
  float bendAt = .39f * height;
  vertex(add(foot, width), root, 0, 0);
  vertex(t3_vec3_sub(foot, width), root, 0, 0);
  leaf(left, front, bendAt);
  leaf(left, front, bendAt);
  vertex(t3_vec3_sub(foot, width), root, 0, 0);
  leaf(right, back, bendAt);
  leaf(right, back, bendAt);
  leaf(left, front, bendAt);
  leaf(tip, sun, height);
  leafEdges(true);
}
static void growBank(int id, int slot) {
  if (bareRock())
    return;
  seed = 0x9f76c137u ^ (unsigned)id * 0x3a8a45dfu ^ (unsigned)route * 8971;
  material(PLAIN);
  for (int side = -1; side <= 1; side += 2)
    for (int f = 0; f < STRIP_ROWS; f++) {
      float s = id * METRES + f * .25f;
      if (washout(s + .125f))
        continue;
      int width = turfRows(s, side);
      for (int j = 0; j < width; j++) {
        P a = flank(s, side, j), b = flank(s, side, j + 1);
        P c = flank(s + .25f, side, j), d = flank(s + .25f, side, j + 1);
        if (side < 0) {
          P t = a;
          a = b;
          b = t;
          t = c;
          c = d;
          d = t;
        }
        P dx = t3_vec3_sub(b, a), ds = t3_vec3_sub(c, a);
        P normal = unit(add(unit(cross(dx, ds)), uphillNormal(s, incline(s))));
        P across = unit(dx);
        P tangent = unit(cross(normal, across));
        // Fine ryegrass forms denser fans on the high meadows.
        int tufts = (route == CROWNLINE ? 38 : 30) - j;
        for (int i = 0; i < tufts && n <= MAXV - 30; i++) {
          float u = rnd(), v = rnd();
          P base = u + v < 1 ? add(a, add(mul(dx, u), mul(ds, v)))
                             : add(d, add(mul(t3_vec3_sub(c, d), 1 - u), mul(t3_vec3_sub(b, d), 1 - v)));
          if (atFord(s) && wetStone(s, base) > .31f + .55f * v)
            continue;
          float patch = .86f * tuftField(.81f * base.x + .47f * base.z, .78f * base.z - .57f * base.x) +
                        .44f * tuftField(3.4f * base.x, 2.9f * base.z - .31f * base.y);
          if (patch < -.28f && rnd() < .54f)
            continue;
          float dry = turnProgress(.38f + .91f * tuftField(.82f * base.x + .23f * base.z, .53f * base.z) +
                                   .24f * patch);
          float height = (.059f + .157f * rnd()) * (1 + .62f * patch) * (1 + .143f * j);
          float wind = .36f * sinf(1.4f * s + base.x) + .53f * patch;
          if (route == CROWNLINE) {
            float eddy = tuftField(.174f * base.x - .33f * base.z, .51f * base.y + .28f * base.z);
            float damp = tuftField(.06f * base.x + .37f * eddy, .105f * base.z - .093f * base.y);
            wind = .49f * eddy + .41f * patch - .25f * damp;
            dry *= .69f - .35f * damp;
            height *= .94f + .28f * eddy + .22f * damp;
          }
          Tint top = t3_color_hex(route == NARROWS ? 0xf5af47 : patch > .22f ? 0x98ac55 : 0x709140);
          if (route != NARROWS) {
            top.r *= .72f + .81f * dry;
            top.g *= .92f + .18f * dry;
            top.b *= 1.13f - .44f * dry;
          }
          Tint sun = leafLight(lit(top, (.71f + .48f * rnd()) / (1 + .14f * j)), normal, cloudCover(base));
          Tint root = lit(sun, .093f);
          base = add(base, mul(normal, -.021f));
          int fan = route == CROWNLINE ? 6 + (int)(rnd() * 4) : 6;
          for (int k = 0; k < fan; k++) {
            float lean = rnd() - .5f;
            P foot = add(base, mul(across, lean * (.15f + .055f * j)));
            P tip = add(foot, mul(add(normal, add(mul(across, lean + wind), along(bearing(s), rnd() - .5f))),
                                  height * (.48f + .81f * rnd())));
            // Fans stay visible even looking straight along a contour.
            float twist = (rnd() - .5f) * 3.14f;
            P widthDir = add(mul(across, cosf(twist)), mul(tangent, sinf(twist)));
            P half = mul(widthDir, (.0045f + .009f * rnd()) * (1 + .15f * j));
            if (route == CROWNLINE)
              half = mul(half, .46f + .31f * rnd());
            float age = rnd();
            Tint blade = lit(sun, .65f + .75f * age);
            if (!k && height > .115f && n + 3 * fan + 6 <= MAXV) {
              // Airflow pulls the end of the leaf below the arch.
              tip = add(tip, mul(normal, -.073f * height * age));
              foldedGrass(foot, tip, mul(half, 1.21f), normal, root, blade, height, age);
            } else {
              vertex(add(foot, half), root, 0, 0);
              vertex(t3_vec3_sub(foot, half), root, 0, 0);
              leaf(tip, blade, height);
              leafEdges(false);
            }
          }
        }
      }
    }
  wildflowers(id);
  storeMeadow(&meadow[slot], MAXV);
  outfield(id, slot);
}
