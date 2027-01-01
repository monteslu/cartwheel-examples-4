// Sample the resolved HDR frame along the projected motion of the ground.
// The ground plane approaches the camera fastest at the foot of the view.
// Leave the horizon, rider and front wheel sharp. The lens uses coverage to protect the bars.
enum { GRID_X = 48, GRID_Y = 30 };
static t3_mesh *lens;
static void setupExposure(void) {
  static const cw_surface_param params[] = {{"film", CW_SURFACE_TEXTURE}, {"exposure", CW_SURFACE_FLOAT}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbfilm", .params = params, .param_count = 2}))
    CW_FATAL("Cannot register Skybreak camera");
  t3_geometry *geo = t3_plane_geometry_new(2, 2, GRID_X, GRID_Y);
  t3_attribute *rays = t3_attribute_new(T3_FLOAT32, NULL, (GRID_X + 1) * (GRID_Y + 1), 4);
  rays->usage = T3_DYNAMIC_DRAW;
  t3_geometry_set_named_attribute(geo, "sensor", rays);
  t3_release(rays);
  t3_material *m = t3_mesh_lambert_material_new(0xffffff);
  m->side = T3_DOUBLE_SIDE;
  m->depth_write = m->depth_test = m->fog = false;
  if (!cw_surface_apply(m, "sbfilm") || !cw_surface_set_texture(m, "sbfilm", "film", film->texture))
    CW_FATAL("Cannot bind Skybreak film");
  cw_surface_set_float(m, "sbfilm", "exposure", 1);
  lens = t3_mesh_new(geo, m);
  t3_object_add((t3_object *)resolve, (t3_object *)lens);
  t3_release(geo);
  t3_release(m);
  t3_release(lens);
}
// Intersect each view ray with the local tangent plane. A ray crossing
// the outside lip sees the distant valley, even at the bottom of the frame.
static void exposeTrail(P camera, P forward, P right, P up, float heading, float facing, float pitch) {
  float speed = g.trail ? g.bike.speed : g.speed * paceScale(route, g.s);
  float shutter = .012f * turnProgress((speed - 7) / 36);
  if (cameraMode != HELMET)
    shutter *= .62f;
  if (replay || g.phase != RACING || shutter < .0002f)
    shutter = 0;
  float s = g.s, slope = incline(s);
  P crossTrack = lateral(heading, 1);
  P normal = unit(add(uphillNormal(s, slope), mul(crossTrack, bankAngle(s))));
  P offset = t3_vec3_sub(camera, ground(s, 0));
  float height = dot(offset, normal);
  float rim = edge(route, s);
  float focusX = .81f * (heading - facing);
  float focusY = fminf(.38f, fmaxf(-.28f, 1.45f * (pitch - slope)));
  // Adapt to the light of the stretch being ridden, rather than to
  // every individual shadow crossing the camera. The samples depend
  // only on position, so a paused replay keeps exactly the same light.
  float sky = 0;
  for (int j = -3; j <= 4; ++j) {
    P sample = add(ground(s + j * 1.43f, 0), PT(0, 1.13f, 0));
    sky += cloudCover(sample);
  }
  cw_surface_set_float(lens->materials[0], "sbfilm", "exposure", 1.16f + .37f * (1 - sky / 8));
  t3_attribute *attr = t3_geometry_get_named_attribute(lens->geometry, "sensor");
  P *v = lens->geometry->attributes[T3_ATTR_POSITION]->array;
  t3_vec4 *coords = attr->array;
  attr->version++;
  for (int k = 0; k < (GRID_X + 1) * (GRID_Y + 1); k++) {
    float x = v[k].x, y = v[k].y;
    P ray = add(forward, add(mul(right, 1.222f * x), mul(up, .687f * y)));
    float depth = height / fmaxf(.01f, -dot(ray, normal));
    float side = mountainSide() * dot(add(offset, mul(ray, depth)), crossTrack);
    float land = turnProgress((rim + side + .55f) / 1.45f);
    float near = turnProgress((9 - depth) / 6);
    float peripheral = turnProgress((fabsf(x) - .12f) / .68f);
    float amount = shutter * near * land * peripheral * turnProgress((.19f - y) / .48f);
    float dx = amount * (x - focusX), dy = amount * (y - focusY);
    // Surface textures address the rendered film from its top left.
    coords[k] = (t3_vec4){.5f + .5f * x, .5f - .5f * y, .5f * dx, -.5f * dy};
  }
}
