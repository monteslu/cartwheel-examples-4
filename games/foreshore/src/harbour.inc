// The finish overlooks a working harbour. Dimensions are in metres
// above the same water plane that the sun reflects in.
static const float anchors[][4] = {{217, 212, 17, 1.944f}, {318, 325, 23, 2.431f},
                                  {182, 632, 15, 1.111f}, {284, 781, 20, 2.75f},
                                  {219, 912, 14, .822f}, {169, 1026, 19, 1.377f}};
enum { FLEET = sizeof anchors / sizeof *anchors };
static t3_object *port, *sails[FLEET];
static float launchEast;
static P quay(float x, float h, float s) { return PT(x, h - 138, -s); }
enum { IRON, TIMBER, WHITEWASH, BREAKWATER, SLATE, CLOTH, WINDOW_LIGHT, LANTERN, PANE };
static t3_scene *portShade;
static t3_camera *portSun;
static t3_render_target *portDepths;
static t3_material *roofShade;
static P bay;

static void waterlinePaint(void) {
  static const cw_surface_param params[] = {
      PORT_PARAMS, {"grain", CW_SURFACE_TEXTURE}, {"haze", CW_SURFACE_FLOAT}, {"seconds", CW_SURFACE_FLOAT}};
  portPaint = layer("fsdock", params, sizeof params / sizeof *params);
  direction("fsdock", "sun", sun);
  direction("fsdock", "crossU", mul(across, 1.f / 358));
  direction("fsdock", "crossV", mul(below, 1.f / 96));
  direction("fsdock", "lightAt", bay);
  cw_surface_set_texture(portPaint, "fsdock", "grain", grain);
  cw_surface_set_texture(portPaint, "fsdock", "depths", portDepths->texture);
  cw_surface_set_float(portPaint, "fsdock", "haze", 1);
  coating = IRON;
}
#include "boatyard.inc"
static void pier(float x, float s, float u, float t, float w) {
  coating = TIMBER;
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
  P span = t3_vec3_sub(b, a);
  float height = w > 2 ? 1.0f : .57f;
  P postHeight = PT(0, height, 0);
  if (w < 6) {
    int boards = (int)(distance / .345f);
    for (int k = 0; k < boards; k++) {
      P p = add(a, mul(span, (float)k / boards));
      P next = add(p, mul(span, .051f / distance));
      P edge = mul(side, .979f);
      p.y += .018f;
      next.y += .018f;
      panel(add(p, edge), add(p, mul(edge, -1)), add(next, mul(edge, -1)), add(next, edge),
            lit(t3_color_hex(0x453738), .57f + .646f * rnd()));
    }
    int posts = (int)(distance / 3.1f);
    for (int k = -1; k <= 1; k += 2) {
      for (int l = 0; l <= posts; l++) {
        P p = add(add(a, mul(span, (float)l / posts)), mul(side, k * .944f));
        rod(add(p, low), add(p, postHeight), .147f, .12f, 0x372724, 6);
        if (w > 2 && l < posts) {
          P upper = add(p, postHeight);
          rod(upper, add(upper, mul(span, 1.f / posts)), .064f, .063f, 0xd9c198, 6);
        }
        if (w > 2 && l % 3 == 1) {
          P p2 = add(p, mul(side, k * .41f));
          riprap(p2.x, -p2.z, 1.24f + .693f * rnd(), .17f);
          coating = TIMBER;
        }
      }
    }
  }
  int count = (int)floorf(distance / 7);
  for (int i = 0; i < count; i++) {
    P p = add(add(a, mul(t3_vec3_sub(b, a), (i + .5f) / count)), mul(side, .863f));
    rod(add(p, low), add(p, PT(0, .56f, 0)), .17f, .163f, 0x432f2b, 6);
    if (i % 3)
      continue;
    coating = IRON;
    rod(p, add(p, PT(0, 5, 0)), .081f, .069f, 0x272431, 7);
    rod(add(p, PT(0, 5.24f, 0)), add(p, PT(0, 5.58f, 0)), .33f, .027f, 0x34272b, 7);
    coating = WINDOW_LIGHT;
    rod(add(p, PT(0, 4.66f, 0)), add(p, PT(0, 5.24f, 0)), .17f, .262f, 0xffcc6b, 9);
    coating = TIMBER;
  }
}
static void beacon(void) {
  float x = 94, s = 1229;
  for (int i = 0; i < 112; i++) {
    float angle = rnd() * 6.283185f;
    float d = 6.33f + rnd() * 4.85f;
    float dx = x + cosf(angle) * d, z = s + sinf(angle) * d;
    if (fabsf(.834f * (dx - x) - .553f * (z - s)) < 3.34f && z < s)
      continue;
    riprap(dx, z, .51f + rnd() * 1.69f, .17f + .57f * rnd());
    riprap(dx + (rnd() - .5f) * 3.1f, z + (rnd() - .5f) * 3.1f, .48f + .83f * rnd(), .31f);
  }
  coating = WHITEWASH;
  rod(quay(x, -.3f, s), quay(x, 2.68f, s), 8.2f, 6.89f, 0x574946, 17);
  rod(quay(x, 2.64f, s), quay(x, 4.98f, s), 5.3f, 4.74f, 0xab8870, 38);
  rod(quay(x, 2.61f, s), quay(x, 2.89f, s), 5.74f, 5.74f, 0x583d34, 42);
  rod(quay(x, 4.83f, s), quay(x, 5.11f, s), 5.27f, 5.15f, 0x644734, 46);
  for (int k = 0; k < 14; k++) {
    float d = 8.107f - .243f * k;
    P step = quay(x - d * .711f, 1.4f + .259f * k, s - d * .705f);
    block(step.x, step.y, step.z, .872f, .244f, .881f, 0x96735d);
  }
  for (int k = 0; k < 5; k++) {
    float h = 4.88f + 4.3f * k, w = 4.64f - .421f * k;
    rod(quay(x, h, s), quay(x, h + 4.3f, s), w, w - .421f, k == 1 || k == 3 ? 0xa73822 : 0xfde4c7, 52);
    for (int j = 0; j < 3; j++) {
      float angle = .364f - j * 1.831f;
      P across = PT(cosf(angle), 0, -sinf(angle)), radial = PT(sinf(angle), 0, cosf(angle));
      P low = add(quay(x, h + 1.23f, s), mul(radial, w + .04f));
      P width = mul(across, .42f);
      P top = add(add(low, PT(0, 1.24f, 0)), mul(radial, -.114f));
      P a = add(low, width), b = add(low, mul(width, -1)), c = add(top, mul(width, -1)), d = add(top, width);
      coating = (k == 2 && j == 1) ? WINDOW_LIGHT : PANE;
      panel(a, b, c, d, t3_color_hex(coating == WINDOW_LIGHT ? 0xc57f38 : 0x241927));
      coating = IRON;
      rod(a, d, .077f, .077f, 0x634f42, 5);
      rod(b, c, .077f, .077f, 0x634f42, 5);
      rod(a, b, .119f, .119f, 0x684a3f, 6);
      rod(c, d, .091f, .093f, 0x52382f, 6);
      rod(low, top, .036f, .031f, 0x9a8879, 5);
    }
    coating = WHITEWASH;
  }
  rod(quay(x, 26.37f, s), quay(x, 27.77f, s), 2.6f, 3.84f, 0x483337, 26);
  rod(quay(x, 27.73f, s), quay(x, 28.08f, s), 4.013f, 3.98f, 0xe9c5a4, 27);
  coating = LANTERN;
  rod(quay(x, 28.08f, s), quay(x, 32.06f, s), 2.15f, 2.15f, 0xffec9c, 21);
  coating = IRON;
  for (int j = 0; j < 16; j++) {
    float a = j * .3926991f;
    P r = PT(cosf(a), 0, sinf(a));
    P p = add(quay(x, 28.04f, s), mul(r, 3.75f));
    rod(p, add(p, PT(0, 1.11f, 0)), .049f, .048f, 0x1e1821, 5);
    for (int k = 0; k < 2; k++) {
      P ring = add(p, PT(0, .53f + .56f * k, 0));
      P end = add(quay(x, 28.57f + .56f * k, s), mul(PT(cosf(a + .3926991f), 0, sinf(a + .3926991f)), 3.75f));
      rod(ring, end, .048f, .048f, 0x241e26, 5);
    }
    P brace = add(quay(x, 24.74f, s), mul(r, 2.68f));
    rod(brace, add(p, PT(0, -.36f, 0)), .09f, .126f, 0x251719, 6);
    if (j % 2 == 0) {
      P post = add(quay(x, 28.04f, s), mul(r, 2.25f));
      rod(post, add(post, PT(0, 4.07f, 0)), .113f, .112f, 0x282029, 6);
    }
  }
  rod(quay(x, 27.71f, s), quay(x, 27.82f, s), 4.08f, 4.08f, 0x211a1f, 42);
  rod(quay(x, 31.91f, s), quay(x, 32.14f, s), 3.12f, 3.16f, 0x28191b, 38);
  rod(quay(x, 32.07f, s), quay(x, 34.14f, s), 3.01f, .65f, 0x9b2d16, 22);
  rod(quay(x, 34.1f, s), quay(x, 35.9f, s), .132f, .073f, 0x201820, 8);
}
#include "rigging.inc"
// Mirror just the boats and the shoreline into a second scene. Meshes
// share the source geometry and materials. Water never samples itself.
static Projections reflectors;
static void reflectGroup(t3_object *o) {
  for (int k = 0; k < o->child_count; k++) {
    t3_mesh *m = (t3_mesh *)o->children[k];
    t3_mesh *copy = t3_mesh_new(m->geometry, m->materials[0]);
    t3_object_add((t3_object *)marina, copy);
    t3_release(copy);
    addProjection(&reflectors, (Projection){m, copy, NULL});
    if (o == port && m->materials[0] == portPaint) {
      t3_mesh *shadow = t3_mesh_new(m->geometry, roofShade);
      t3_object_add((t3_object *)portShade, shadow);
      t3_release(shadow);
    }
  }
}

#include "offshore.inc"
#include "packet.inc"
static void reflectSea(P eye, float angle) {
  // Mirror the camera below mean sea level and centre the reflected
  // field slightly above the horizon to keep steep angles in frame.
  P right = PT(cosf(angle), 0, sinf(angle));
  P to = PT(right.z, .312f, -right.x);
  P p = PT(eye.x, -276 - eye.y, eye.z);
  P look = add(p, to);
  t3_object_set_position(mirrorEye, p.x, p.y, p.z);
  t3_object_look_at(mirrorEye, look.x, look.y, look.z);
  cw_surface_set(sea, "fscoast", "horizon", (float[]){right.x, right.z}, 2);
  for (int k = 0; k < reflectors.count; k++) {
    Projection o = reflectors.items[k];
    o.shade->base.visible = o.mesh->base.parent->visible;
    if (o.shade->base.visible)
      t3_object_set_matrix_world(o.shade, &o.mesh->base.matrix_world);
  }
  t3_renderer_set_clear_color(render, 0, 0);
  t3_renderer_set_render_target(render, reflection);
  t3_renderer_render(render, marina, mirrorEye);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
}

static void buildHarbour(void) {
  bay = quay(90, 16, 1246);
  portShade = t3_scene_new();
  portSun = t3_orthographic_camera_new(-179, 179, 48, -48, .01f, 400);
  P light = add(bay, mul(sun, 200));
  portSun->base.up = mul(below, -1);
  t3_object_set_position(portSun, light.x, light.y, light.z);
  t3_object_look_at(portSun, bay.x, bay.y, bay.z);
  t3_render_target_options depth = t3_render_target_options_default();
  portDepths = t3_render_target_new(3072, 768, &depth);
  roofShade = t3_mesh_lambert_material_new(0xffffff);
  roofShade->side = T3_DOUBLE_SIDE;
  roofShade->fog = false;
  if (!cw_surface_apply(roofShade, "fsshadow"))
    CW_FATAL("Foreshore harbour shade unavailable");
  P lightScale = mul(sun, 96.f / 400);
  cw_surface_set(roofShade, "fsshadow", "sun", (float[]){lightScale.x, lightScale.y, lightScale.z}, 3);
  cw_surface_set(roofShade, "fsshadow", "lightAt", (float[]){bay.x, bay.y, bay.z}, 3);
  port = parent = mount((t3_object *)world, 0, 0, 0);
  material(MARINE);
  waterlinePaint();
  seed = 0xb4726d39;
  pier(6, 1276, 162, 1276, 11);
  pier(146, 1276, 217, 1207, 4.53f);
  pier(217, 1207, 208, 1158, 3.42f);
  pier(41, 1149, 94, 1229, 3.23f);
  pier(127, 1265, 127, 1218, 1.15f);
  beacon();
  boatyard();
  const float slips[][4] = {{119.2f, 1220, 11.4f, 1.456f}, {134.3f, 1224, 8.1f, 4.68f},
                            {117.4f, 1232, 13.14f, 1.54f}, {136.2f, 1233, 11.87f, 1.46f},
                            {134.1f, 1242, 8.48f, 4.54f},  {119.61f, 1249, 9.73f, 4.76f},
                            {117.7f, 1256, 13.08f, 1.39f}, {133.2f, 1259, 6.82f, 1.85f}};
  unsigned hull[] = {0xf4d9a4, 0x9e442c, 0x152747, 0xe1ded2, 0x562021, 0x3b7569, 0xc3c6c5, 0x5e2419};
  for (unsigned i = 0; i < sizeof slips / sizeof *slips; i++) {
    const float *m = slips[i];
    boat(quay(m[0], .036f, m[1]), m[2], m[3], i == 1 || i == 2 || i == 5 || i == 7 ? -1 : 0, hull[i]);
  }
  // A launch off the pier, a sloop tied up with sails furled and a
  // ketch turning across the channel out beyond the breakwater.
  boat(quay(108, .061f, 1139), 8.29f, 1.816f, -1, 0x26464e);
  boat(quay(171, .034f, 1184), 12.16f, 1.043f, 0, 0xe1d5be);
  boat(quay(216, .042f, 1079), 18.83f, 3.389f, 4, 0x582b17);
  flush();
  reflectGroup(port);
  t3_release(portPaint);
  // The buildings, pontoons and moored fleet stay put. Their casting
  // geometry is in world coordinates, so one pass covers the harbour.
  t3_renderer_set_clear_color(render, 0, 0);
  t3_renderer_set_render_target(render, portDepths);
  t3_renderer_render(render, portShade, portSun);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
  for (int i = 0; i < FLEET; i++) {
    waterlinePaint();
    parent = sails[i] = mount((t3_object *)world, anchors[i][0], -138, -anchors[i][1]);
    const int rig[] = {6, 4, 1, 3, 5, -1};
    const unsigned paint[] = {0xe2e1cc, 0x2a2728, 0xbb6234, 0x423126, 0x2b4857, 0xa0371b};
    boat(PT(0, 0, 0), anchors[i][2], anchors[i][3], rig[i], paint[i]);
    flush();
    reflectGroup(sails[i]);
    t3_release(portPaint);
  }
  outerIslands();
  buildPacket();
  coating = 0;
  tex = PLAIN;
}
static void clearHarbour(void) {
  clearProjections(&reflectors);
  cw_surface_remove(((t3_mesh *)outerRocks->children[0])->materials[0], "fsshelf");
  cw_surface_remove(((t3_mesh *)ferry->children[0])->materials[0], "fsdock");
  for (int i = -1; i < FLEET; i++) {
    t3_object *group = i < 0 ? port : sails[i];
    t3_mesh *mesh = (t3_mesh *)group->children[0];
    cw_surface_remove(mesh->materials[0], "fsdock");
  }
  cw_surface_remove(roofShade, "fsshadow");
  t3_release(roofShade);
  t3_release(portSun);
  t3_release(portShade);
  t3_release(portDepths);
}
// Fade distant vessels into the same haze as the far headlands.
static void nauticalHaze(t3_object *group, float range) {
  float alpha = ease((475 - range) / 226);
  group->visible = alpha > .008f;
  if (!group->visible)
    return;
  t3_mesh *mesh = (t3_mesh *)group->children[0];
  t3_material *paint = mesh->materials[0];
  paint->transparent = alpha < .999f;
  cw_surface_set_float(paint, "fsdock", "haze", alpha);
  if (group == port)
    for (int i = 1; i < group->child_count; i++) {
      t3_material *leaf = ((t3_mesh *)group->children[i])->materials[0];
      if (leaf != paint) {
        leaf->transparent = paint->transparent;
        if (leaf == grove)
          cw_surface_set_float(grove, "fsfrond", "haze", alpha);
        else
          leaf->opacity = alpha;
      }
    }
}
static void tide(float s, float time, bool upper) {
  packetPosition(time, upper);
  cw_surface_set_global("fsdock", "seconds", &time, 1);
  nauticalHaze(port, hypotf(road(s) - 94, 1212 - s));
  for (int i = 0; i < FLEET; i++) {
    float x = anchors[i][0], z = anchors[i][1];
    // The last vessel is the red pilot launch, running out past the
    // moorings as riders come down the hill. Navigate the same line
    // on a replay, including the prop wash and the mirror image.
    if (i == FLEET - 1) {
      float east = sinf(anchors[i][3]), north = cosf(anchors[i][3]);
      float travel = time * 4.57f - 98.37f;
      x += east * travel;
      launchEast = x;
      z += north * travel;
      cw_surface_set(sea, "fscoast", "launch", (float[]){x, -z, east, -north}, 4);
    }
    nauticalHaze(sails[i], hypotf(road(s) - x, z - s));
    if (!sails[i]->visible)
      continue;
    float phase = i * 2.647f + time * (.72f + i * .079f);
    t3_object_set_position(sails[i], x, -137.95f + .169f * sinf(phase), -z);
    t3_object_set_rotation(sails[i], .059f * sinf(phase),
                           (i == FLEET - 1 ? .009f : .061f) * cosf(.213f * phase), .09f * cosf(.83f * phase));
  }
}
