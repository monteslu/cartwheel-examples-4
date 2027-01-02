// Tufts over the first folds beyond the bank. Sample the actual steep
// triangles, including the crease on the far side of the opening jump.
// The meadow and its footpaths come from the same course coordinates.
static t3_mesh *rough[PATCHES], *brush[PATCHES];
static void outfield(int id, int slot) {
  if (route != CROWNLINE)
    return;
  seed = 0x8c91974bu ^ (unsigned)id * 0xf9817bu;
  material(PLAIN);
  P north = PT(0, 1, 0);
  for (int i = 0; i < 8860 && n <= MAXV - 7 * 3; ++i) {
    // A second, looser scattering carries the long blades up the far
    // shoulder. Overlap the strips and taper each independently.
    bool slope = i >= 6350;
    float s = (id + rnd()) * METRES;
    int side = rnd() < .106f ? -1 : 1;
    float r = rnd();
    float d = slope ? 14 + r * (27.3f + 16.6f * r) : 9 + r * (7.7f + r * 17.4f);
    if (d > crownWidth(s, side) - 1.7f)
      continue;
    int y = (int)(320 + side * d * 2), x = (int)(48 + s * 2);
    if (y < 0 || x < 0 || y >= WALK_H || x >= WALK_W)
      continue;
    const uint8_t *m = (const uint8_t *)walkways->pixels + 4 * (y * WALK_W + x);
    float trail = m[0] / 255.f;
    if (trail > .58f || trail > rnd() || m[2] > 163)
      continue;
    P p = parkPoint(s, side * d);
    float clump = tuftField(p.x * .92f + .3f * p.z, p.z * .81f - .53f * p.x);
    float field = tuftField(.16f * p.z - .12f * p.x, .086f * p.x + .14f * p.z);
    float roughness = clump + .84f * field;
    if (roughness < -.32f && rnd() < .64f)
      continue;
    float damp = turnProgress(.62f - field * .62f + clump * .28f);
    P across = unit(t3_vec3_sub(parkPoint(s, side * d + .24f), p));
    P run = unit(t3_vec3_sub(parkPoint(s + .141f, side * d), p));
    P normal = unit(cross(across, run));
    if (normal.y < .05f)
      continue;
    P up = unit(add(mul(normal, .43f), north));
    float bendAlong = .58f * clump + .46f * tuftField(.27f * p.z, .51f * p.x);
    float light = cloudCover(p) * (1 - m[1] / 512.f);
    Tint paint = blendSun((Tint){.37f, .324f, .052f}, (Tint){.085f, .209f, .027f}, damp);
    Tint sun = leafLight(lit(paint, .49f + .41f * rnd()), normal, light);
    Tint base = lit(sun, .11f);
    float length = (.148f + .218f * rnd()) * (1 + .33f * roughness) * (1 - trail);
    length *= .83f + .17f * turnProgress((d - 9) / 1.7f) - .73f * turnProgress((r - .74f) / .26f);
    if (slope)
      length *= (1.32f + .43f * damp) * (.54f + .46f * turnProgress((d - 14) / 3));
    float span = slope ? .28f + .33f * r : .144f + .193f * r;
    int stems = 4 + (int)(rnd() * 4);
    for (int k = 0; k < stems; k++) {
      float t = rnd() - .5f, u = rnd() - .5f;
      P bottom = add(add(p, mul(up, -.036f)), add(mul(across, t * span), mul(run, u * span)));
      float h = length * (.71f + .71f * rnd());
      P apex = add(bottom, mul(add(up, add(mul(across, bendAlong + t), mul(run, u * .96f))), h));
      P width = add(mul(across, rnd() - .5f), mul(run, rnd() - .5f));
      width = mul(width, (.013f + .028f * rnd()) * (1 + .6f * r + (slope ? .53f : 0)));
      leaf(add(bottom, width), base, 0);
      leaf(t3_vec3_sub(bottom, width), base, 0);
      leaf(apex, lit(sun, .72f + .73f * rnd()), h);
    }
  }
  storeMeadow(&rough[slot], MAXV);
  undergrowth(id, true);
  storeMeadow(&brush[slot], BRUSH_VERTS);
}
