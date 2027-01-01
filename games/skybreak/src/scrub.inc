// Low willow and bilberry settle in drifts that break up the long
// open pastures. The wind shears each crown towards the same side,
// but the ground rises independently under each root in the drift.
static void scrubLine(int end) {
  unsigned keep = seed;
  material(PINE);
  seed = 0x76ec4dc1;
  for (float start = 3; start < end - 7; start += .47f + 1.32f * rnd()) {
    int side = rnd() < .11f ? -1 : 1;
    float range = fminf(87, crownWidth(start, side) - 2.7f);
    if (range < 12)
      continue;
    float bias = rnd();
    float origin = side * (11 + bias * (.63f + .37f * bias) * (range - 11));
    P centre = parkPoint(start, origin);
    float wet = tuftField(.079f * centre.z - .027f * centre.x, .036f * centre.x - .016f * centre.y);
    float area = tuftField(.023f * centre.z + 3.56f, .034f * centre.x + .018f * centre.z);
    float habitat = .61f * wet + .73f * area + .49f * rnd();
    if (habitat < .294f)
      continue;
    float scale = (.27f + .92f * rnd()) * (.62f + .46f * habitat);
    float h = .69f * area + .33f * wet + .29f * (rnd() - .36f);
    float angle = rnd() * 6.28f;
    float sway = .31f + .86f * area;
    float spread = 1.7f + rnd() * (4.1f + habitat * 3.7f);
    bool flowers = h > .22f && rnd() < .054f;
    bool willow = wet > .14f && rnd() < .61f;
    Tint foliage = blendSun((Tint){1.37f, .914f, .493f}, (Tint){.74f, 1.09f, 1.27f}, turnProgress(.57f + h));
    int roots = 1 + (int)(rnd() * (1.64f + spread * .71f));
    for (int i = 0; i < roots; i++) {
      float t = i ? (rnd() - .5f) * spread : 0;
      float s = start + t * .54f * sinf(angle);
      float d = origin + t * cosf(angle) + .32f * spread * (rnd() - .5f);
      if (fabsf(d) < 10.2f || fabsf(d) + 1.8f > crownWidth(s, side) || onPath(s, d))
        continue;
      P p = parkPoint(s, d);
      P edge = t3_vec3_sub(parkPoint(s, d + .19f), p);
      P run = t3_vec3_sub(parkPoint(s + .096f, d), p);
      P normal = unit(cross(edge, run));
      if (normal.y < .61f)
        continue;
      int off = (int)(320 + d * 2) * WALK_W + (int)(48 + s * 2);
      if (((uint8_t *)walkways->pixels)[off * 4 + 2] > 138)
        continue;
      float size = scale * (.73f + .69f * rnd()) * (1 - .83f * fabsf(t) / spread);
      float radius = size * (.77f + .74f * rnd()) * (willow ? .71f : 1.16f);
      float height = size * (willow ? 1.39f : .73f);
      float beam = cloudCover(add(p, PT(0, height, 0)));
      parkShade(s, d, height, radius * 1.52f);
      P wind = lateral(.61f + sway * .47f, height * (.074f + .23f * rnd()));
      P vertical = add(PT(0, .83f, 0), mul(normal, .17f));
      P base = add(p, mul(vertical, -.11f * height));
      Tint colour = lit(foliage, .63f + .56f * rnd());
      float leaf = willow ? .625f : rnd() < .41f ? .875f : .125f;
      float yaw = 6.28f * rnd();
      int boughs = 7 + (int)(6 * rnd() + 7 * size);
      for (int k = 0; k < boughs; k++) {
        float outward = sqrtf((k + rnd()) / boughs);
        float reach = radius * outward * (.63f + .53f * rnd());
        yaw += 2.4f + .73f * (rnd() - .5f);
        P limb = lateral(yaw, 1);
        P root = add(base, mul(limb, reach * .124f));
        float rise = height * (.89f + .46f * rnd()) * (1.12f - .58f * outward * outward);
        P tip = add(add(p, add(mul(limb, reach), wind)), mul(vertical, rise));
        P half = mul(t3_vec3_sub(tip, root), .5f);
        P axis = mul(add(along(yaw, 1), PT(0, .72f * (rnd() - .5f), 0)), radius * (.26f + .29f * rnd()));
        Tint sky = leafLight(colour, unit(add(limb, PT(0, 1.16f - outward, 0))), beam);
        float u = flowers && rnd() < .12f ? .375f : leaf;
        deciduousSpray(add(root, half), axis, half, u, lit(sky, .13f), lit(sky, .97f + .43f * rnd()));
      }
    }
  }
  seed = keep;
}
