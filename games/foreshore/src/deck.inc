// The deck surface shares the rider's live lighting. Hardware sits in
// the local frame of the truck or wheel so it turns around its own axis.
enum { PLY, GRIP_TAPE, CONTACT_BAND, STEEL, ELASTOMER, POLISHED, SIDE_WALL, STAMP };
static void boardGeometry(t3_geometry *geo) {
  static t3_vec4 alloy[MAXV];
  static P facets[MAXV];
  for (int i = 0; i < n; i += 3) {
    P normal = cross(t3_vec3_sub(xyz[i + 1], xyz[i]), t3_vec3_sub(xyz[i + 2], xyz[i]));
    normal = dot(normal, normal) < 1e-15f ? PT(0, 1, 0) : unit(normal);
    for (int k = i; k < i + 3; k++) {
      int type = (int)uv[k].x;
      alloy[k] = (t3_vec4){rgb[k].r, rgb[k].g, rgb[k].b, type};
      facets[k] = type == CONTACT_BAND ? unit(PT(0, xyz[k].y, xyz[k].z)) : normal;
    }
  }
  named(geo, "panel", alloy, n, 4);
  named(geo, "rim", facets, n, 3);
}
static float deckWidth(float z) {
  float tip = fmaxf(0, (fabsf(z) - .407f) / .096f);
  float well = fabsf(z) - .344f;
  return .127f * sqrtf(fmaxf(.0008f, 1 - tip * tip)) * (1 - .317f * expf(-495 * well * well));
}
static float depthAt(float z, float u) {
  float kick = fmaxf(0, fabsf(z) - .38f);
  return .108f + 1.378f * kick * kick + .0033f * u * u;
}
static P veneer(float z, float u, float depth) { return PT(deckWidth(z) * u, depthAt(z, u) - depth, z); }
static void laminate(unsigned paint) {
  const unsigned timber[] = {0x60311c, 0xbb7842, 0xd69f6a, 0x572e21, 0xcf9762, 0x753925, 0xa0643b, 0x4a231c};
  for (int i = -80; i < 80; i++) {
    float a = .503f * i / 80, b = .503f * (i + 1) / 80;
    for (int j = -4; j < 4; j++) {
      float x = j * .25f, y = x + .25f;
      unsigned coatingColour = abs(i) > 69 ? paint : i == 15 || i == 16 ? 0xe2d8c4 : 0x29282b;
      coating = GRIP_TAPE;
      panel(veneer(a, x, 0), veneer(a, y, 0), veneer(b, y, 0), veneer(b, x, 0), t3_color_hex(coatingColour));
      coating = PLY;
      panel(veneer(a, x, .0152f), veneer(a, y, .0152f), veneer(b, y, .0152f), veneer(b, x, .0152f),
            t3_color_hex(0x51261a));
    }
    for (int k = -1; k <= 1; k += 2)
      for (int layer = 0; layer < 8; layer++) {
        float f = .0019f * layer, g = f + .0019f;
        panel(veneer(a, k, f), veneer(b, k, f), veneer(b, k, g), veneer(a, k, g),
              t3_color_hex(timber[layer]));
      }
  }
}
static void baseplate(float z, int dir, unsigned colour) {
  coating = STEEL;
  for (int hand = -1; hand <= 1; hand += 2) {
    float x = .021f * hand;
    for (int k = -1; k <= 1; k += 2) {
      float pin = z + k * .029f;
      float h = depthAt(pin, x / deckWidth(pin));
      rod(PT(x, h - .022f, pin), PT(x, h + .0008f, pin), .0031f, .0051f, 0x969696, 10);
      coating = POLISHED;
      rod(PT(x, h + .0008f, pin), PT(x, h + .0014f, pin), .0051f, .0047f, 0xbcbab8, 12);
      coating = STEEL;
      rod(PT(x, h + .0014f, pin), PT(x, h + .0016f, pin), .0021f, .0021f, 0x252525, 6);
    }
    rod(PT(x, .088f, z - .037f), PT(x, .088f, z + .037f), .0074f, .0074f, 0x71717a, 8);
    rod(PT(x, .088f, z + .027f * dir), PT(0, .067f, z - .009f * dir), .007f, .012f, 0x55545a, 10);
  }
  P anchor = PT(0, .09f, z + .016f * dir), pin = PT(0, .033f, z - .028f * dir);
  rod(anchor, pin, .008, .006, 0xafa9a8, 12);
  coating = ELASTOMER;
  rod(PT(0, .081f, z + .009f * dir), PT(0, .061f, z - .006f * dir), .014f, .015f, colour, 18);
  coating = POLISHED;
  rod(pin, add(pin, PT(0, .007f, .005f * dir)), .009f, .009f, 0xc5bfbf, 6);
}
static P tread(float offset, float radius, float angle, int hand) {
  return PT(offset * hand, cosf(angle) * radius, sinf(angle) * radius);
}
static void sleeve(int hand, float x, float w, float y, float r, unsigned tint) {
  P a = tread(x, w, 0, hand), b = tread(y, r, 0, hand);
  for (int i = 1; i <= 48; i++) {
    float angle = 6.2831853f * i / 48;
    P c = tread(y, r, angle, hand), d = tread(x, w, angle, hand);
    panel(a, b, c, d, t3_color_hex(tint));
    a = d;
    b = c;
  }
}
static void rollers(int hand, unsigned paint) {
  // Rounded racing lips, a replaceable urethane tyre and recessed
  // bearing. Leave the annulus open so the axle nut can sit inside.
  static const float ring[][2] = {{-.028, .017f},  {-.03f, .027f}, {-.03f, .039f},  {-.028f, .045f},
                                  {-.023f, .047f}, {.021f, .047f}, {.0265f, .046f}, {.030f, .043f},
                                  {.0315f, .038f}, {.031f, .034f}, {.0315f, .032f}, {.032f, .023f},
                                  {.03f, .021f},   {.026f, .02f},  {.025f, .016f}};
  for (int k = 1; k < 15; k++) {
    coating = k == 5 ? CONTACT_BAND : SIDE_WALL;
    unsigned col = k == 10 ? 0x231f29 : k >= 13 ? 0x181923 : paint;
    sleeve(hand, ring[k - 1][0], ring[k - 1][1], ring[k][0], ring[k][1], col);
  }
  coating = STAMP;
  for (int i = 0; i < 4; i++) {
    float t = .047f + i * .09f;
    panel(tread(.0328f, .025f, t, hand), tread(.0328f, .031f, t + .043f, hand),
          tread(.0328f, .031f, t + .092f, hand), tread(.0328f, .025f, t + .052f, hand),
          t3_color_hex(0xf2debe));
  }
  coating = STEEL;
  sleeve(hand, -.028f, .017f, .025f, .016f, 0x1b1921);
  sleeve(hand, .025f, .016f, .024f, .014f, 0x9e9e93);
  sleeve(hand, .024f, .014f, .025f, .011f, 0x241c20);
  coating = POLISHED;
  sleeve(hand, .025f, .011f, .027f, .009f, 0x9b9b9d);
  rod(PT(.026f * hand, 0, 0), PT(.032f * hand, 0, 0), .009f, .0085f, 0xaea9a2, 6);
  coating = STEEL;
  rod(PT(.032f * hand, 0, 0), PT(.033f * hand, 0, 0), .0042f, .0042f, 0x2b2828, 12);
}
// The cut-outs leave a stiff section at each mounting plate. Flex
// the laminate between them, including the ply edges and their normals.
// The casters share these vertices. Keep a single unstressed profile
// for the fleet, so unloading a board never accumulates rounding error.
static float springAt(float z) {
  float span = z / .304f;
  return fmaxf(0, 1 - span * span);
}
static float deflection(float z, float load) {
  float t = springAt(z);
  return load * t * t;
}
typedef struct {
  float height, drop, normal, slope;
} Ply;
enum { PLIES = 160 * (8 * 12 + 8 * 2 * 6) };
static Ply spring[PLIES];
static void bendDeck(Rig *r, const Carve *load, float tuck, float slide, float brake) {
  float force = load ? load->pump : .31f * tuck + .47f * slide + .17f * brake;
  float flex = roundf((.004f + .0073f * force) * 4000) * .00025f;
  if (r->flex == flex)
    return;
  r->flex = flex;
  P *point = r->maple->array, *normal = r->veneer->array;
  for (int i = 0; i < PLIES; i++) {
    point[i].y = spring[i].height - flex * spring[i].drop;
    normal[i].z = spring[i].normal - flex * spring[i].slope;
  }
  r->maple->version++;
  r->veneer->version++;
}
static void board(Rig *r, unsigned paint) {
  static const cw_surface_param params[] = {BEAM_PARAMS,
                                            LAMP_PARAMS,
                                            {"motion", CW_SURFACE_FLOAT},
                                            {"grain", CW_SURFACE_TEXTURE},
                                            {"panorama", CW_SURFACE_TEXTURE},
                                            {"front", CW_SURFACE_VEC4},
                                            {"rear", CW_SURFACE_VEC4},
                                            {"pressure", CW_SURFACE_VEC4},
                                            {"echo", CW_SURFACE_FLOAT}};
  deckPaint = r->finish = layer("fsboard", params, sizeof params / sizeof *params);
  beam("fsboard", deckPaint);
  cw_surface_set_float(deckPaint, "fsboard", "echo", 0);
  cw_surface_set_texture(deckPaint, "fsboard", "grain", grain);
  cw_surface_set_texture(deckPaint, "fsboard", "panorama", cw_res_texture(surface[VISTA]));
  material(BOARD);
  laminate(paint);
  if (n != PLIES)
    CW_FATAL("Invalid Foreshore deck profile");
  baseplate(.344f, 1, paint);
  baseplate(-.344f, -1, paint);
  t3_mesh *deck = (t3_mesh *)flush();
  r->flex = -1;
  r->maple = deck->geometry->attributes[T3_ATTR_POSITION];
  r->veneer = t3_geometry_get_named_attribute(deck->geometry, "rim");
  r->maple->usage = r->veneer->usage = T3_DYNAMIC_DRAW;
  if (r == rigs) {
    P *point = r->maple->array, *normal = r->veneer->array;
    for (int i = 0; i < PLIES; i++) {
      float z = point[i].z;
      float slope = 4 * z * springAt(z) / (.304f * .304f);
      spring[i] = (Ply){point[i].y, deflection(z, 1), normal[i].z, slope * normal[i].y};
    }
  }
  for (int k = 0; k < 2; k++) {
    int dir = k * 2 - 1;
    parent = r->axle[k] = mount(r->body, 0, .047f, dir * .344f);
    coating = STEEL;
    rod(PT(-.109f, 0, 0), PT(.109f, 0, 0), .009f, .009f, 0x97979b, 16);
    for (int hand = -1; hand <= 1; hand += 2) {
      rod(PT(.092f * hand, 0, 0), PT(0, .002f, 0), .011f, .018f, 0x57545b, 10);
      rod(PT(.079f * hand, 0, 0), PT(0, .012f, -dir * .012f), .006f, .012f, 0x8f8c8d, 12);
    }
    flush();
    for (int s = 0; s < 2; s++) {
      int hand = s * 2 - 1;
      parent = r->roller[k][s] = mount(r->axle[k], .123f * hand, 0, 0);
      rollers(hand, paint);
      flush();
    }
  }
  tex = PLAIN;
  coating = 0;
}
static float axleTurn(int dir, float lean, float slide) { return dir * lean * (.127f - .063f * slide); }
