// Sample the resolved HDR frame along the projected motion of the ground.
// The ground plane approaches the camera fastest at the foot of the view.
// Leave the horizon, rider and front wheel sharp. The lens uses coverage to protect the bars.
enum { GRID_X = 48, GRID_Y = 30 };
static t3_mesh *lens;
#include "visor.inc"
static void setupExposure(void) {
  static const cw_surface_param params[] = {{"film", CW_SURFACE_TEXTURE},
                                            {"exposure", CW_SURFACE_FLOAT},
                                            {"aperture", CW_SURFACE_FLOAT},
                                            {"visor", CW_SURFACE_TEXTURE},
                                            {"splash", CW_SURFACE_FLOAT}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbfilm", .params = params, .param_count = 5}))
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
  visor = t3_data_texture_new(VISOR_W, VISOR_H, NULL);
  memset(visor->pixels, 0, 4 * VISOR_W * VISOR_H);
  visor->flip_y = false;
  visor->min_filter = visor->mag_filter = T3_LINEAR;
  visor->wrap_s = visor->wrap_t = T3_CLAMP_TO_EDGE;
  cw_surface_set_texture(m, "sbfilm", "visor", visor);
  cw_surface_set_float(m, "sbfilm", "exposure", 1);
  lens = t3_mesh_new(geo, m);
  t3_object_add((t3_object *)resolve, (t3_object *)lens);
  t3_release(geo);
  t3_release(m);
  t3_release(lens);
}
// Intersect each view ray with the local tangent plane. A ray crossing
// the outside lip sees the distant valley, even at the bottom of the frame.
static void exposeTrail(P camera, P forward, P right, P up, float heading) {
  float speed = g.trail ? g.bike.speed : g.speed * paceScale(route, g.s);
  // Integrate both halves of a short shutter. A slower rider needs
  // detail at arm's length to steer around loose stones.
  float halfTime = .00268f * turnProgress((speed - 3.5f) / 14);
  if (cameraMode != HELMET)
    halfTime *= .67f;
  if (replay || g.phase != RACING)
    halfTime = 0;
  float s = g.s, slope = incline(s);
  P crossTrack = lateral(heading, 1);
  P normal = unit(add(uphillNormal(s, slope), mul(crossTrack, bankAngle(s))));
  P offset = t3_vec3_sub(camera, ground(s, 0));
  float height = dot(offset, normal);
  float rim = edge(route, s);
  // Project the velocity of the contact patch into the rolled view.
  // Once airborne the bike follows its own arc above this tangent.
  P riding = add(along(heading, speed * cosf(slope)), PT(0, -speed * sinf(slope), 0));
  if (g.trail && g.bike.airTicks)
    riding = add(along(heading, g.bike.horizontal), PT(0, g.bike.vertical, 0));
  P motion = mul(add(riding, mul(crossTrack, g.slide)), halfTime);
  float vx = dot(motion, right) / 1.222f, vy = dot(motion, up) / .687f, vz = dot(motion, forward);
  // Adapt to the light of the stretch being ridden, rather than to
  // every individual shadow crossing the camera. The samples depend
  // only on position, so a paused replay keeps exactly the same light.
  float sky = 0;
  for (int j = -3; j <= 4; ++j) {
    P sample = add(ground(s + j * 1.43f, 0), PT(0, 1.13f, 0));
    sky += cloudCover(sample);
  }
  float dark = 1 - sky / 8;
  float exposure = 1.16f + .37f * dark;
  if (route == CROWNLINE && builtForSunset) {
    // Compensate for the cold open sky in the lee of a cliff. Keep
    // highlight detail when the lens turns directly into low sunlight.
    float toward = turnProgress((dot(forward, day.direction) - .69f) / .31f);
    exposure += .21f * dark - .123f * toward;
  }
  cw_surface_set_float(lens->materials[0], "sbfilm", "exposure", exposure);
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
    float near = turnProgress((15 - depth) / 10);
    float peripheral = .29f + .71f * turnProgress((fabsf(x) - .074f) / .63f);
    float amount = near * land * peripheral * turnProgress((.41f - y) / .69f) / fmaxf(1.52f, depth);
    float dx = amount * (x * vz - vx), dy = amount * (y * vz - vy);
    // Limit streak length smoothly so the grass never separates
    // into a series of discrete copies between the shutter samples.
    float pixels = hypotf(960 * dx, 540 * dy);
    float factor = 1 / sqrtf(1 + pixels * pixels / 167);
    dx *= factor;
    dy *= factor;
    // Surface textures address the rendered film from its top left.
    coords[k] = (t3_vec4){.5f + .5f * x, .5f - .5f * y, .5f * dx, -.5f * dy};
  }
}
