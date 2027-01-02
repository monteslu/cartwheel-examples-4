// Integrate the projected velocity of each visible piece of ground.
// The fragment's distance comes from the HDR frame, so a ray can cross
// a steep near bank, an empty drop or a meadow without a plane estimate.
enum { GRID_X = 48, GRID_Y = 30 };
static t3_mesh *lens;
#include "visor.inc"
static void setupExposure(void) {
  static const cw_surface_param params[] = {{"film", CW_SURFACE_TEXTURE},
                                            {"depth", CW_SURFACE_TEXTURE},
                                            {"air", CW_SURFACE_TEXTURE},
                                            {"shadow", CW_SURFACE_TEXTURE},
                                            {"c2w", CW_SURFACE_MAT4},
                                            {"mapBox", CW_SURFACE_VEC4},
                                            {"planes", CW_SURFACE_VEC4},
                                            {"pixel", CW_SURFACE_VEC2},
                                            {"sun", CW_SURFACE_VEC3},
                                            {"inversion", CW_SURFACE_VEC3},
                                            {"exposure", CW_SURFACE_FLOAT},
                                            {"aperture", CW_SURFACE_FLOAT},
                                            {"visor", CW_SURFACE_TEXTURE},
                                            {"splash", CW_SURFACE_FLOAT},
                                            {"spinRed", CW_SURFACE_MAT4},
                                            {"spinLocal", CW_SURFACE_MAT4},
                                            {"spinTeal", CW_SURFACE_MAT4},
                                            {"spinAmber", CW_SURFACE_MAT4},
                                            {"wheel", CW_SURFACE_VEC3}};
  if (!cw_surface_register(&(cw_surface_desc){.name = "sbfilm", .params = params, .param_count = sizeof params / sizeof params[0]}))
    CW_FATAL("Cannot register Skybreak camera");
  t3_geometry *geo = t3_plane_geometry_new(2, 2, GRID_X, GRID_Y);
  t3_attribute *rays = t3_attribute_new(T3_FLOAT32, NULL, (GRID_X + 1) * (GRID_Y + 1), 4);
  rays->usage = T3_DYNAMIC_DRAW;
  t3_geometry_set_named_attribute(geo, "sensor", rays);
  t3_release(rays);
  t3_attribute *pan = t3_attribute_new(T3_FLOAT32, NULL, (GRID_X + 1) * (GRID_Y + 1), 2);
  pan->usage = T3_DYNAMIC_DRAW;
  t3_geometry_set_named_attribute(geo, "pan", pan);
  t3_release(pan);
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
  if (!cw_surface_set_texture(m, "sbfilm", "depth", film->depth_texture))
    CW_FATAL("Cannot bind Skybreak depth");
  cw_surface_set(m, "sbfilm", "mapBox", (float[]){TOWN_X, TOWN_Z, TOWN_Y, TOWN_SPAN}, 4);
  cw_surface_set_float(m, "sbfilm", "exposure", 1);
  lens = t3_mesh_new(geo, m);
  t3_object_add((t3_object *)resolve, (t3_object *)lens);
  t3_release(geo);
  t3_release(m);
  t3_release(lens);
}
// Recover the helmet orientation one simulation tick earlier. The
// screen follows the same instant after a skipped frame or a rewind.
// Position comes from the wheel velocity below, independent of the
// rider looking into a turn.
static const Ride *previousRide(void);
static bool shutterBasis(P *front, P *right, P *up, float idle) {
  const Ride *r = previousRide();
  if (!r || !g.river.open || g.tick < 38 || r->scope || r->flip || g.flip ||
      g.lookX || g.lookY || r->lookX || r->lookY || r->river.open != g.river.open)
    return false;
  RideView last = rideView(r, riderSurface(r), idle);
  P level = lateral(last.facing, 1);
  *front = add(along(last.facing, cosf(last.pitch)), PT(0, -sinf(last.pitch), 0));
  *right = add(mul(level, cosf(last.bank)), mul(cross(level, *front), sinf(last.bank)));
  *up = cross(*right, *front);
  return true;
}
// Record the two live hubs, common axle and angular travel per bike.
// Coordinates are view metres, with positive distance in front. The
// bounds include the perspective stretch at the edges of a wide lens.
static void wheelShutters(t3_material *m, P forward, P right, P up, float tangent, float halfTime) {
  static const char *const name[FIELD] = {"spinRed", "spinLocal", "spinTeal", "spinAmber"};
  for (int r = 0; r < FIELD; ++r) {
    float frame[16] = {0};
    Rig *rig = &rigs[r];
    if (halfTime && r < riderCount && rig->body->visible && !(r == 1 && helmetWheel->visible)) {
      const float *mat = rig->body->matrix_world.e;
      P axle = unit(PT(mat[0], mat[1], mat[2]));
      frame[8] = dot(axle, right);
      frame[9] = dot(axle, up);
      frame[10] = dot(axle, forward);
      int index = r ? r - 1 : 0;
      const Wheels *tyre = r == 1 ? &g.bike : g.four.active ? &g.four.rider[index].bike : &g.guide;
      float velocity = g.trail ? tyre->speed : g.speed * paceScale(route, g.s);
      frame[11] = halfTime * velocity / .372f;
      frame[12] = frame[13] = 1;
      for (int i = 0; i < 2; i++) {
        const float *at = (i ? rig->rear : rig->front)->matrix_world.e;
        P d = difference(PT(at[12], at[13], at[14]), eye->base.position);
        float z = dot(d, forward);
        if (z <= .51f || z > 46)
          continue;
        float a = dot(d, right), b = dot(d, up);
        frame[4 * i] = a;
        frame[4 * i + 1] = b;
        frame[4 * i + 2] = z;
        frame[4 * i + 3] = 1;
        float q = .5f / (z * tangent);
        float u = .5f + q * a * (9.f / 16), v = .5f - q * b;
        float radius = .425f * q * z / (z - .425f);
        float du = radius * (1 + fabsf(a) / z) * (9.f / 16), dv = radius * (1 + fabsf(b) / z);
        frame[12] = fminf(frame[12], u - du);
        frame[13] = fminf(frame[13], v - dv);
        frame[14] = fmaxf(frame[14], u + du);
        frame[15] = fmaxf(frame[15], v + dv);
      }
    }
    cw_surface_set(m, "sbfilm", name[r], frame, 16);
  }
}
static void exposeTrail(P forward, P right, P up, float heading, float idle) {
  float speed = g.trail ? g.bike.speed : g.speed * paceScale(route, g.s);
  // The eye follows the rider. Keep the outer view responsive to
  // passing grass, particularly when the camera points into a bank.
  float halfTime = .00392f * turnProgress((speed - 3.5f) / 14);
  if (cameraMode != HELMET)
    halfTime *= .73f;
  if (replay || g.phase != RACING || g.scope)
    halfTime = 0;
  float s = g.s, slope = incline(s);
  P crossTrack = lateral(heading, 1);
  // Project the velocity of the contact patch into the rolled view.
  // Once airborne the bike follows its own arc above this tangent.
  P riding = add(along(heading, speed * cosf(slope)), PT(0, -speed * sinf(slope), 0));
  if (g.trail && g.bike.airTicks)
    riding = add(along(heading, g.bike.horizontal), PT(0, g.bike.vertical, 0));
  P motion = mul(add(riding, mul(crossTrack, g.slide)), halfTime);
  float horizontal = 1.222f / eye->zoom, vertical = .687f / eye->zoom;
  float vx = dot(motion, right) / horizontal, vy = dot(motion, up) / vertical, vz = dot(motion, forward);
  // The outer tread travels at road speed relative to the fork. In
  // the helmet lens its principal motion is normal to the projected
  // axle. Resolve the arc separately from the ground and the levers.
  float wheel[3] = {0};
  if (helmetWheel->visible) {
    P axle = t3_vec3_apply_quat(PT(1, 0, 0), helmetWheel->quaternion);
    P hub = t3_vec3_sub(helmetWheel->position, eye->base.position);
    float travel = .5f * speed * halfTime / fmaxf(.55f, dot(hub, forward));
    wheel[0] = -dot(axle, up) * travel / horizontal;
    wheel[1] = -dot(axle, right) * travel / vertical;
    wheel[2] = 1;
  }
  t3_material *m = lens->materials[0];
  cw_surface_set(m, "sbfilm", "wheel", wheel, 3);
  // The film pass has its own orthographic camera. Bring the scene
  // camera with it, including the full roll, zoom and replay lens.
  cw_surface_set(m, "sbfilm", "c2w", eye->base.matrix_world.e, 16);
  float tanY = tanf(69 * (3.14159265f / 360)) / eye->zoom;
  wheelShutters(m, forward, right, up, tanY, halfTime);
  cw_surface_set(m, "sbfilm", "pixel", (float[]){1.f / film->width, 1.f / film->height}, 2);
  cw_surface_set(m, "sbfilm", "planes", (float[]){eye->near, eye->far, tanY, cw_gpu_reversed_depth()}, 4);
  cw_surface_set(m, "sbfilm", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
  float seconds = windSeconds();
  float cloud[3] = {2.73f * seconds, -1.78f * seconds, route == CROWNLINE && g.river.open && lowCloud};
  cw_surface_set(m, "sbfilm", "inversion", cloud, 3);
  cw_surface_set_texture(m, "sbfilm", "air", route == CROWNLINE ? valleyAir : visor);
  cw_surface_set_texture(m, "sbfilm", "shadow", route == CROWNLINE ? cityShade : visor);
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
  t3_attribute *pan = t3_geometry_get_named_attribute(lens->geometry, "pan");
  float *arc = pan->array;
  P prior, priorRight, priorUp;
  bool turn = halfTime && cameraMode == HELMET && shutterBasis(&prior, &priorRight, &priorUp, idle);
  pan->version++;
  attr->version++;
  for (int k = 0; k < (GRID_X + 1) * (GRID_Y + 1); k++) {
    float x = v[k].x, y = v[k].y;
    // The sensor gives translation in view space. A fragment stores
    // radial distance. Multiply by the ray length to obtain 1 / depth
    // when the fragment shader applies its reciprocal range.
    float xw = horizontal * x, yh = vertical * y;
    float alongRay = sqrtf(1 + xw * xw + yh * yh);
    float peripheral = .42f + .58f * turnProgress((fabsf(x) - .074f) / .63f);
    float amount = alongRay * peripheral / 1.05f;
    float dx = amount * (x * vz - vx), dy = amount * (y * vz - vy);
    // Project a direction at infinity into the previous camera. The
    // rotation component applies to both banks and distant peaks while
    // the radial component still uses each pixel's actual distance.
    float tx = 0, ty = 0;
    if (turn) {
      P ray = add(forward, add(mul(right, xw), mul(up, yh)));
      float depth = fmaxf(.44f, dot(ray, prior));
      float shutter = 30 * halfTime * (.72f + .28f * peripheral);
      tx = shutter * (x - dot(ray, priorRight) / (depth * horizontal));
      ty = shutter * (dot(ray, priorUp) / (depth * vertical) - y);
    }
    arc[2 * k] = tx;
    arc[2 * k + 1] = ty;
    // Surface textures address the rendered film from its top left.
    coords[k] = (t3_vec4){.5f + .5f * x, .5f - .5f * y, .5f * dx, -.5f * dy};
  }
}
