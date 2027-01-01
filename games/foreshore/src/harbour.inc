// The finish overlooks a working harbour. Dimensions are in metres
// above the same water plane that the sun reflects in.
static const float anchors[][3] = {{217, 212, 17}, {318, 325, 23}, {182, 632, 15},
                                   {284, 781, 20}, {213, 934, 19}, {153, 1041, 16}};
enum { FLEET = sizeof anchors / sizeof *anchors };
static t3_object *port, *sails[FLEET];
static P quay(float x, float h, float s) { return PT(x, h - 138, -s); }
static void pier(float x, float s, float u, float t, float w) {
  float distance = hypotf(u - x, t - s);
  P across = PT((t - s) / distance, 0, (u - x) / distance);
  P a = quay(x, 1.32f, s), b = quay(u, 1.32f, t);
  P low = PT(0, -1.64f, 0);
  P side = mul(across, w);
  panel(add(a, side), add(a, mul(side, -1)), add(b, mul(side, -1)), add(b, side), t3_color_hex(0xb5946a));
  for (int j = -1; j <= 1; j += 2) {
    P left = add(a, mul(side, j)), right = add(b, mul(side, j));
    panel(left, add(left, low), add(right, low), right, t3_color_hex(0x534340));
    rod(left, right, .143f, .143f, 0x876953, 6);
  }
  int count = (int)floorf(distance / 7);
  for (int i = 0; i < count; i++) {
    P p = add(add(a, mul(t3_vec3_sub(b, a), (i + .5f) / count)), mul(side, .863f));
    rod(add(p, low), add(p, PT(0, .56f, 0)), .17f, .163f, 0x432f2b, 6);
    if (i % 3)
      continue;
    rod(p, add(p, PT(0, 5, 0)), .061f, .052f, 0x272431, 7);
    rod(add(p, PT(0, 4.66f, 0)), add(p, PT(0, 5.24f, 0)), .151f, .228f, 0xffcc6b, 9);
  }
}
static void beacon(void) {
  float x = 94, s = 1229;
  rod(quay(x, -.3f, s), quay(x, 2.68f, s), 8.2f, 6.89f, 0x574946, 17);
  rod(quay(x, 2.64f, s), quay(x, 4.98f, s), 5.3f, 4.74f, 0xab8870, 19);
  for (int k = 0; k < 5; k++) {
    float h = 4.88f + 4.3f * k, w = 4.64f - .421f * k;
    rod(quay(x, h, s), quay(x, h + 4.3f, s), w, w - .421f, k == 1 || k == 3 ? 0xa73822 : 0xf0d7b4, 25);
    P low = quay(x, h + 1.4f, s - w + .176f), high = add(low, PT(0, 1.114f, .154f));
    rod(low, high, .316f, .277f, 0x231c27, 7);
  }
  rod(quay(x, 26.37f, s), quay(x, 27.77f, s), 2.6f, 3.84f, 0x483337, 26);
  rod(quay(x, 27.73f, s), quay(x, 28.08f, s), 4.013f, 3.98f, 0xe9c5a4, 27);
  rod(quay(x, 28.08f, s), quay(x, 32.06f, s), 2.15f, 2.15f, 0xffec9c, 21);
  for (int j = 0; j < 16; j++) {
    float a = j * .3926991f;
    P r = PT(cosf(a), 0, sinf(a));
    P p = add(quay(x, 28.04f, s), mul(r, 3.75f));
    rod(p, add(p, PT(0, 1.11f, 0)), .049f, .048f, 0x1e1821, 5);
    if (j % 2 == 0) {
      P post = add(quay(x, 28.04f, s), mul(r, 2.25f));
      rod(post, add(post, PT(0, 4.07f, 0)), .113f, .112f, 0x282029, 6);
    }
  }
  rod(quay(x, 29.11f, s), quay(x, 29.19f, s), 3.838f, 3.838f, 0x291c28, 28);
  rod(quay(x, 32.07f, s), quay(x, 34.14f, s), 3.01f, .65f, 0x9b2d16, 22);
  rod(quay(x, 34.1f, s), quay(x, 35.9f, s), .132f, .073f, 0x201820, 8);
}
static void boat(P p, float length, float angle, int sail, unsigned paint) {
  P forward = PT(sinf(angle), 0, -cosf(angle)), right = PT(cosf(angle), 0, sinf(angle));
  P up = PT(0, 1, 0);
  P bow = add(p, mul(forward, .54f * length)), stern = add(p, mul(forward, -.46f * length));
  for (int side = -1; side <= 1; side += 2) {
    P a = add(stern, mul(right, side * .155f * length)), b = add(p, mul(right, side * .19f * length));
    P c = add(bow, mul(up, .137f * length)), d = add(b, mul(up, .09f * length)),
      e = add(a, mul(up, .081f * length));
    panel(a, b, d, e, t3_color_hex(paint));
    panel(b, bow, c, d, t3_color_hex(paint));
    P rail = mul(up, .26f);
    rod(e, d, .08f, .08f, 0xf5e6c9, 5);
    rod(d, c, .08f, .08f, 0xf5e6c9, 5);
    panel(add(e, rail), add(d, rail), add(p, rail), add(stern, rail), t3_color_hex(0x957359));
  }
  P h = add(p, mul(up, length * (.92f + .53f * rnd())));
  rod(p, h, .069f, .037f, 0xede4d3, 7);
  P boom = add(p, mul(up, .181f * length));
  P tack = add(boom, mul(forward, -.408f * length));
  rod(boom, tack, .058f, .047f, 0x6f4b35, 5);
  rod(bow, h, .009f, .009f, 0xa79783, 4);
  if (sail) {
    P cinch = add(h, mul(up, -.091f * length));
    tri(boom, cinch, tack, t3_color_hex(0xffe2b1));
    tri(add(boom, mul(forward, .06f * length)), add(cinch, mul(up, -.084f * length)),
        add(bow, mul(up, .16f * length)), t3_color_hex(sail == 1 ? 0xe68040 : 0xead0bc));
  }
}
static void boathouse(float x, float z, float w, float h, unsigned wall) {
  unsigned roof = rnd() < .39f ? 0x843920 : 0x4c3734;
  block(x, -136.7f + h * .5f, -z, w, h * .5f, 5.97f, wall);
  P a = quay(x - w - .21f, h + 1.31f, z - 6.23f), b = quay(x + w + .21f, h + 1.31f, z - 6.23f);
  P c = quay(x, h + 4.36f, z - 6.23f), d = PT(0, 0, -12.46f);
  tri(a, b, c, t3_color_hex(wall));
  panel(a, c, add(c, d), add(a, d), t3_color_hex(roof));
  panel(b, c, add(c, d), add(b, d), lit(t3_color_hex(roof), 1.4f));
  block(x, -135.f, -z + 6.07f, 1.7f, 1.7f, .1f, 0x28303a);
  for (int i = -1; i <= 1; i++)
    for (float k = 5.4f; k < h + .61f; k += 2.8f)
      block(x + i * w * .57f, -138 + k, -z + 6.03f, .622f, .928f, .094f, rnd() < .37f ? 0xffad51 : 0x2e2b39);
}
static void buildHarbour(void) {
  port = parent = mount((t3_object *)world, 0, 0, 0);
  material(PLAIN);
  seed = 0xb4726d39;
  pier(31, 1276, 162, 1276, 11);
  pier(146, 1276, 217, 1207, 4.53f);
  pier(217, 1207, 208, 1158, 3.42f);
  pier(41, 1149, 94, 1229, 3.23f);
  pier(127, 1265, 127, 1218, 1.15f);
  beacon();
  float x = 24;
  for (int i = 0; i < 12; i++) {
    float w = 4.157f + 2.541f * rnd();
    x += w;
    boathouse(x, 1275 + 1.47f * rnd(), w, 5.71f + 5.46f * rnd(),
              (unsigned[]){0xc17c49, 0x833626, 0xbfaf8f, 0x709184, 0xba8e76}[i % 5]);
    x += w + .4f + rnd();
  }
  for (int k = 0; k < 10; k++) {
    float x = (k % 2) ? 134.2f : 119.8f;
    boat(quay(x, .046f, 1219 + 8.4f * (k / 2) + rnd()), 7.3f + 4.57f * rnd(), 1.397f + rnd() * .28f, 0,
         (unsigned[]){0x715551, 0xbd6841, 0x383547, 0xeee1cd}[k % 4]);
  }
  for (int k = 0; k < 4; k++)
    boat(quay(138 + 23 * rnd() + k * 26, .067f, 1091 + 53 * rnd()), 11 + 5 * rnd(), 2.71f + .72f * rnd(),
         1 + k % 2, 0xe97939);
  flush();
  for (int i = 0; i < FLEET; i++) {
    parent = sails[i] = mount((t3_object *)world, anchors[i][0], -138, -anchors[i][1]);
    boat(PT(0, 0, 0), anchors[i][2], .75f + rnd() * 1.76f, 1 + i % 3, 0xc79c79);
    flush();
  }
}
// Fade distant vessels into the same haze as the far headlands.
// The group only owns plain meshes built by boat, pier and beacon.
static void nauticalHaze(t3_object *group, float range) {
  float alpha = ease((475 - range) / 226);
  group->visible = alpha > .008f;
  if (!group->visible)
    return;
  for (int j = 0; j < group->child_count; j++) {
    t3_mesh *mesh = (t3_mesh *)group->children[j];
    t3_material *paint = mesh->materials[0];
    paint->transparent = alpha < .999f;
    paint->opacity = alpha;
  }
}
static void tide(float s, float time) {
  nauticalHaze(port, hypotf(road(s) - 94, 1212 - s));
  for (int i = 0; i < FLEET; i++) {
    float x = anchors[i][0], z = anchors[i][1];
    nauticalHaze(sails[i], hypotf(road(s) - x, z - s));
    if (!sails[i]->visible)
      continue;
    float phase = i * 2.647f + time * (.72f + i * .079f);
    t3_object_set_position(sails[i], x, -137.95f + .169f * sinf(phase), -z);
    t3_object_set_rotation(sails[i], .059f * sinf(phase), .061f * cosf(.213f * phase),
                           .09f * cosf(.83f * phase));
  }
}
