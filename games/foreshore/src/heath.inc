// Sheltered lips carry glossy, paired leaves. A shallow fold picks up
// the sun along the vein as the rider moves around the plant. The pitch
// and the dry edge change on each branch, even within one patch.
static void leaf(P base, P end, P across, float width, float light, float tint, float youth) {
  P span = mul(across, width);
  P axis = t3_vec3_sub(end, base);
  P up = unit(cross(across, axis));
  if (up.y < 0)
    up = mul(up, -1);
  P middle = add(base, mul(axis, .553f));
  P vein = add(middle, mul(up, width * (.231f + .32f * rnd())));
  P a = t3_vec3_sub(middle, span), b = add(middle, mul(span, .787f + .431f * rnd()));
  float green = 1.771f + .12f * youth;
  Tint foot = {.287f * light, .143f * light, tint};
  Tint rib = {.851f * light, .56f * light, tint};
  Tint upper = {1.316f * light, (.391f + .719f * youth) * light, tint};
  for (int i = 0; i < 2; i++) {
    P outer = i ? a : b;
    Tint wall = {(.657f + .212f * i) * light, (.871f - .396f * i) * light, tint};
    vertex(base, foot, 1.78f, 0);
    vertex(outer, wall, green, .52f);
    vertex(vein, rib, 1.949f, .53f);
    vertex(vein, rib, 1.949f, .53f);
    vertex(outer, wall, green, .52f);
    vertex(end, upper, green, 1);
  }
}
static void heath(P root, float h, float light, float tint) {
  int stems = 5 + (int)(6 * rnd());
  float habit = .29f + .643f * rnd(), pitch = .023f + .373f * rnd();
  float phi = rnd() * 6.283185f;
  P foot = add(root, PT(0, -h * .159f, 0));
  for (int j = 0; j < stems; j++) {
    phi += 2.39996f + (rnd() - .5f) * .873f;
    float width = .32f + .796f * rnd();
    P reach = PT(cosf(phi), 0, sinf(phi));
    P transverse = PT(reach.z, 0, -reach.x);
    float tall = (.432f + .72f * rnd()) * (1.13f - width * .31f);
    P stem = mul(add(mul(reach, width * habit), PT(-tall * pitch, tall, 0)), h);
    P tip = add(root, stem);
    bole(foot, tip, .018f * h, .005f * h, 3, .723f * light);
    int pairs = 2 + (int)(3 * rnd());
    float brightness = light * (.646f + .571f * rnd());
    for (int k = 0; k < pairs; k++) {
      float t = .286f + .638f * (k + .786f * rnd()) / pairs;
      P joint = betweenTips(foot, tip, t);
      for (int sign = -1; sign <= 1; sign += 2) {
        P across = unit(add(mul(reach, 1.139f), mul(transverse, -.817f * sign)));
        float size = (.122f + .171f * rnd()) * h * (1.233f - t * .418f);
        float lift = -.207f + .619f * t + .592f * rnd();
        P outward = add(mul(transverse, sign * .618f), add(mul(reach, .497f), PT(0, lift, 0)));
        float tone = .428f * t + .54f * rnd();
        leaf(joint, add(joint, mul(outward, size)), across, size * (.192f + .144f * rnd()), brightness, tint,
             tone);
      }
    }
    leaf(tip, add(tip, mul(stem, .193f)), transverse, h * .052f, brightness, tint, .826f);
  }
}

// Wind, slope and drainage divide the two high meadows into irregular
// drifts. Tufts grow from the same triangles as the trunks and rocks.
static void meadow(int first) {
  float cover = woodland(first + SECTION * .5f);
  if (cover < .003f)
    return;
  for (int i = 0; i < 468; i++) {
    float t = SECTION * rnd(), d = 1.662f + rnd() * 12.46f;
    float s = t + first;
    if (woodland(s) < .273f)
      continue;
    P root = footing(t, d);
    float shelter = terrain(s * .186f, d * .416f) + .717f * terrain(root.x * .413f, root.z * .718f);
    if (shelter < -.378f || root.y < grade(s) - 4)
      continue;
    float m = (.189f + .354f * rnd()) * (1 + .249f * shelter);
    int family = shelter > .586f ? 15
                 : rnd() < .069f ? 13 + (int)(2 * rnd())
                                 : (shelter < -.135f ? 11 + (int)(2 * rnd()) : 8 + (int)(3 * rnd()));
    float light = .642f + .537f * rnd();
    float warm = 1.141f + .336f * rnd() - .217f * shelter;
    int count = 4 + (int)(8 * rnd());
    float width = m * (.871f + 1.261f * rnd());
    for (int j = 0; j < count; j++) {
      float a = t + (rnd() - .5f) * 2.3f * width;
      float b = d + (rnd() - .5f) * 1.3f * width;
      if (a < 0 || a >= SECTION || b < 1.303f || groundNormal(a, b).y < .497f)
        continue;
      int sprite = j && rnd() < .75f ? 8 + (int)(3 * rnd()) : family;
      tussock(a, b, m * (.386f + .934f * rnd()), sprite, light * (.716f + .539f * rnd()), warm);
    }
  }
}
