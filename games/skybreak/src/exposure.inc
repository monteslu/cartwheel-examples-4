// Sample the resolved HDR frame along the projected motion of the ground.
// The ground plane approaches the camera fastest at the foot of the view.
// Leave the horizon, rider and front wheel sharp. Bars and HUD draw later.
enum { TAPS = 12, GRID_X = 40, GRID_Y = 16 };
static t3_mesh *exposure[TAPS];
static void setupExposure(void) {
  for (int i = 0; i < TAPS; ++i) {
    t3_geometry *geo = t3_plane_geometry_new(2, 1.2f, GRID_X, GRID_Y);
    geo->attributes[T3_ATTR_UV]->usage = T3_DYNAMIC_DRAW;
    t3_material *m = t3_mesh_basic_material_new(0xffffff);
    t3_material_set_map(m, film->texture);
    m->transparent = true;
    m->depth_write = m->depth_test = false;
    m->opacity = 1.f / (i + 2);
    t3_mesh *mesh = t3_mesh_new(geo, m);
    mesh->base.render_order = i + 1;
    t3_object_set_position((t3_object *)mesh, 0, -.4f, -1);
    t3_object_add((t3_object *)resolve, (t3_object *)mesh);
    exposure[i] = mesh;
    t3_release(geo);
    t3_release(m);
    t3_release(mesh);
  }
}
// Intersect each view ray with the local tangent plane. A ray crossing
// the outside lip sees the distant valley, even at the bottom of the frame.
static void exposeTrail(P camera, P forward, P right, P up, float heading, float facing, float pitch) {
  float speed = g.speed * paceScale(route, g.s);
  float shutter = .012f * turnProgress((speed - 7) / 36);
  if (cameraMode != HELMET)
    shutter *= .62f;
  bool moving = !replay && g.phase == RACING && shutter > .0002f;
  for (int i = 0; i < TAPS; ++i)
    exposure[i]->base.visible = moving;
  if (!moving)
    return;
  float s = g.s, slope = incline(s);
  P crossTrack = lateral(heading, 1);
  P normal = unit(add(uphillNormal(s, slope), mul(crossTrack, bankAngle(s))));
  P offset = t3_vec3_sub(camera, ground(s, 0));
  float height = dot(offset, normal);
  float rim = edge(route, s);
  float focusX = .81f * (heading - facing);
  float focusY = fminf(.38f, fmaxf(-.28f, 1.45f * (pitch - slope)));
  P *v = exposure[0]->geometry->attributes[T3_ATTR_POSITION]->array;
  t3_vec2 *coords[TAPS];
  for (int i = 0; i < TAPS; i++) {
    t3_attribute *attr = exposure[i]->geometry->attributes[T3_ATTR_UV];
    coords[i] = attr->array;
    attr->version++;
  }
  for (int k = 0; k < (GRID_X + 1) * (GRID_Y + 1); k++) {
    float x = v[k].x, y = v[k].y - .4f;
    P ray = add(forward, add(mul(right, 1.222f * x), mul(up, .687f * y)));
    float depth = height / fmaxf(.01f, -dot(ray, normal));
    float side = mountainSide() * dot(add(offset, mul(ray, depth)), crossTrack);
    float land = turnProgress((rim + side + .55f) / 1.45f);
    float near = turnProgress((9 - depth) / 6);
    float peripheral = turnProgress((fabsf(x) - .12f) / .68f);
    float amount = shutter * near * land * peripheral * turnProgress((.19f - y) / .48f);
    float dx = amount * (x - focusX), dy = amount * (y - focusY);
    for (int i = 0; i < TAPS; i++) {
      float tap = (i / 2 + 1) * (i % 2 ? -1.f : 1.f) / (TAPS / 2);
      coords[i][k] = (t3_vec2){.5f + .5f * (x + tap * dx), .5f + .5f * (y + tap * dy)};
    }
  }
}
