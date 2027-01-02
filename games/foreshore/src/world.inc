// Static batches use the course coordinate system (forward is -Z).
#include "cartwheel/platform.h"
#include "cartwheel/render3d.h"
#include "cartwheel/resource.h"
#include "three.h"
typedef t3_vec3 P;
typedef t3_color Tint;
#define PT(x, y, z) ((P){x, y, z})
#define WHITE t3_color_hex(0xffffff)
static P add(P a, P b) { return PT(a.x + b.x, a.y + b.y, a.z + b.z); }
static P mul(P a, float k) { return PT(a.x * k, a.y * k, a.z * k); }
static P cross(P a, P b) { return PT(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static float dot(P a, P b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static P unit(P a) { return mul(a, 1 / sqrtf(a.x * a.x + a.y * a.y + a.z * a.z)); }
static Tint lit(Tint a, float k) { return (Tint){a.r * k, a.g * k, a.b * k}; }
#include "ease.h"
static unsigned seed;
static float rnd(void) {
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return (seed >> 8) / 16777216.f;
}
static t3_renderer *render;
static t3_camera *eye;
static t3_scene *world;
static t3_object *parent, *sky, *cars[CARS];
enum { VISTA, GRASS, ROAD, ROCK, FLORA, PLAIN, AUTO, GLAZING, BOARD, MARINE, ZINC, GROVE };
// Vertex capacity is shared by the terrain and rider staging buffers.
#define MAXV 60000
static cw_res surface[PLAIN];
static float opacity = 1;
static int n, tex, coating;
static void trafficGeometry(t3_geometry *geo);
static void boardGeometry(t3_geometry *geo);
static t3_material *deckPaint, *portPaint;
static void facets(t3_geometry *geo, const char *paintKey, const char *faceKey);
static void guardGeometry(t3_geometry *geo);
// Solid amber pairs through blind bends, single dashed lines where
// there is a clear view along the next stretch of open road.
static bool doubleLine(float s) {
  if (s < -160)
    return (s >= -871 && s < -224) || s >= -194;
  return (s >= 37 && s < 178) || (s >= 206 && s < 288) || (s >= 336 && s < 409) || (s >= 472 && s < 624) ||
         (s >= 683 && s < 797) || (s >= 849 && s < 972) || (s >= 1004 && s < 1081);
}
static P xyz[MAXV];
static Tint rgb[MAXV];
static t3_vec2 uv[MAXV];
#include "breakers.inc"
#include "sunset.inc"
#include "lens.inc"
// Both sun cameras and the main view share each plant. Reuse a vertex
// across adjacent triangles only if its colour, wind weight and exact
// position match. Keep the original triangle order and all hard edges.
static void indexLeaves(t3_geometry *geo) {
  static uint16_t indices[MAXV];
  _Static_assert(MAXV <= UINT16_MAX, "Use wider foliage indices for larger batches");
  int total = 0;
  for (int i = 0; i < n; i++) {
    int j = total - 1;
    while (j >= 0 && j + 6 >= total) {
      if (xyz[j].x == xyz[i].x && xyz[j].y == xyz[i].y && xyz[j].z == xyz[i].z && rgb[j].r == rgb[i].r &&
          rgb[j].g == rgb[i].g && rgb[j].b == rgb[i].b && uv[j].x == uv[i].x && uv[j].y == uv[i].y)
        break;
      j--;
    }
    if (j < 0 || j + 6 < total) {
      j = total++;
      xyz[j] = xyz[i];
      rgb[j] = rgb[i];
      uv[j] = uv[i];
    }
    indices[i] = j;
  }
  t3_attribute *map = t3_attribute_new(T3_UINT16, indices, n, 1);
  t3_geometry_set_index(geo, map);
  t3_release(map);
  n = total;
}
static t3_object *flush(void) {
  if (!n)
    return NULL;
  t3_geometry *geo = t3_geometry_new();
  if (tex == FLORA || tex == GROVE)
    indexLeaves(geo);
  bool automotive = tex == AUTO || tex == GLAZING;
  bool paint = tex == ZINC || tex == MARINE || tex == FLORA || tex == GROVE || automotive || tex == BOARD ||
               tex == ROAD || tex == VISTA || tex == GRASS;
  t3_material *mat = paint ? t3_retain(tex == ZINC      ? steel
                                       : tex == MARINE  ? portPaint
                                       : tex == GROVE   ? grove
                                       : tex == FLORA   ? foliage
                                       : tex == BOARD   ? deckPaint
                                       : tex == GLAZING ? carWindow
                                       : tex == AUTO    ? carPaint
                                       : tex == ROAD    ? seal
                                       : tex == GRASS   ? terrainPaint
                                                        : sea)
                           : t3_mesh_basic_material_new(0xffffff);
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, xyz, n, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, a);
  t3_release(a);
  if (tex == ZINC)
    guardGeometry(geo);
  else if (tex == MARINE)
    facets(geo, "marine", "pierNormal");
  else if (tex == BOARD)
    boardGeometry(geo);
  else if (automotive)
    trafficGeometry(geo);
  else if (tex != VISTA) {
    a = t3_attribute_new(T3_FLOAT32, rgb, n, 3);
    if (tex == GRASS || tex == FLORA || tex == GROVE) {
      t3_geometry_set_named_attribute(geo, tex == GRASS ? "bank" : "larch", a);
      t3_release(a);
      a = t3_attribute_new(T3_FLOAT32, uv, n, 2);
      t3_geometry_set_named_attribute(geo, tex == GRASS ? "ledge" : "spray", a);
    } else if (tex == ROAD) {
      t3_geometry_set_named_attribute(geo, "seal", a);
      t3_release(a);
      static t3_vec4 normals[MAXV];
      // The surface normal is (-slopeX,1,-slopeZ). Use the otherwise
      // constant second component for road curvature so the polished
      // wheel paths cut toward the inside of each bend.
      for (int k = 0; k < n; k++) {
        float bend = tanhf(curve(rgb[k].g + 4) * 68);
        normals[k] = (t3_vec4){uv[k].x, bend, uv[k].y, doubleLine(rgb[k - k % 6].g)};
      }
      a = t3_attribute_new(T3_FLOAT32, normals, n, 4);
      t3_geometry_set_named_attribute(geo, "radial", a);
      t3_release(a);
      // Keep both triangles of every road panel relative to the same
      // timing marks. A change of nearest corner inside a triangle
      // would interpolate an entire extra set of lines.
      for (int k = 0; k < n; k += 6) {
        float station = rgb[k].g;
        int index = 0;
        while (index + 1 < CORNERS && station > (corners[index].end + corners[index + 1].start) * .5f)
          index++;
        const Corner *c = &corners[index];
        for (int j = k; j < k + 6; j++) {
          float s = rgb[j].g;
          normals[j] = (t3_vec4){s - c->start, s - c->blue, s - c->end, c->side};
        }
      }
      a = t3_attribute_new(T3_FLOAT32, normals, n, 4);
      t3_geometry_set_named_attribute(geo, "cutLine", a);
      t3_release(a);
      for (int k = 0; k < n; k += 6) {
        const Repair *p = repairAt(rgb[k].g + .5f);
        for (int j = k; j < k + 6; j++) {
          float u = p ? rgb[j].r - p->lane : 0;
          normals[j] = p ? (t3_vec4){u, rgb[j].g - p->station - u * p->skew, p->width, p->length}
                         : (t3_vec4){0, 16, 1, 1};
        }
      }
      a = t3_attribute_new(T3_FLOAT32, normals, n, 4);
      t3_geometry_set_named_attribute(geo, "repair", a);
    } else
      t3_geometry_set_attribute(geo, T3_ATTR_COLOR, a);
    t3_release(a);
  }
  if (tex != PLAIN && !paint) {
    a = t3_attribute_new(T3_FLOAT32, uv, n, 2);
    t3_geometry_set_attribute(geo, T3_ATTR_UV, a);
    t3_release(a);
    t3_material_set_map(mat, cw_res_texture(surface[tex]));
  }
  if (opacity < 1) {
    mat->transparent = true;
    mat->opacity = opacity;
    mat->depth_write = false;
  }
  mat->fog = !paint;
  mat->vertex_colors = !paint;
  mat->side = T3_DOUBLE_SIDE;
  t3_mesh *mesh = t3_mesh_new(geo, mat);
  t3_object_add(parent, mesh);
  if (tex == PLAIN || tex == FLORA || tex == GRASS || tex == AUTO || tex == BOARD || tex == ZINC)
    cast(mesh);
  t3_release(mesh);
  t3_release(mat);
  t3_release(geo);
  n = 0;
  return (t3_object *)mesh;
}
static void material(int i) {
  flush();
  tex = i;
}
static void vertex(P p, Tint c, float u, float v) {
  if (n == MAXV)
    flush();
  xyz[n] = p;
  rgb[n] = c;
  uv[n++] = (t3_vec2){
      (tex == AUTO || tex == GLAZING || tex == BOARD || tex == MARINE || tex == ZINC) ? coating : u, v};
}
static void tri(P a, P b, P c, Tint t) {
  vertex(a, t, 0, 0);
  vertex(b, t, 1, 0);
  vertex(c, t, .5f, 1);
}
static void panel(P a, P b, P c, P d, Tint t) {
  vertex(a, t, 0, 0);
  vertex(b, t, 1, 0);
  vertex(c, t, 1, 1);
  vertex(c, t, 1, 1);
  vertex(d, t, 0, 1);
  vertex(a, t, 0, 0);
}
static void rod(P a, P b, float base, float top, unsigned col, int sides) {
  P w = unit(add(b, mul(a, -1))), u = unit(cross(w, fabsf(w.y) < .9f ? PT(0, 1, 0) : PT(1, 0, 0))),
    v = cross(w, u), q = u;
  for (int i = 1; i <= sides; i++) {
    float theta = i * 6.2831853f / sides;
    P m = add(mul(u, cosf(theta)), mul(v, sinf(theta)));
    Tint c = tex == BOARD || tex == MARINE || tex == ZINC
                 ? t3_color_hex(col)
                 : lit(t3_color_hex(col), .58f + .36f * m.y - .29f * m.x + .13f * m.z);
    P l = add(a, mul(q, base)), r = add(a, mul(m, base)), h = add(b, mul(m, top)), j = add(b, mul(q, top));
    panel(l, r, h, j, c);
    if (top > 0)
      tri(j, h, b, c);
    if (base > 0)
      tri(r, l, a, c);
    q = m;
  }
}
#include "skater.inc"
static void facets(t3_geometry *geo, const char *paintKey, const char *faceKey) {
  static t3_vec4 paint[MAXV];
  static P face[MAXV];
  for (int i = 0; i < n; i += 3) {
    P a = t3_vec3_sub(xyz[i + 1], xyz[i]), b = t3_vec3_sub(xyz[i + 2], xyz[i]);
    P norm = cross(a, b);
    norm = dot(norm, norm) > 1.e-13f ? unit(norm) : PT(0, 1, 0);
    for (int j = i; j < i + 3; j++) {
      paint[j] = (t3_vec4){rgb[j].r, rgb[j].g, rgb[j].b, uv[j].x};
      face[j] = norm;
    }
  }
  named(geo, paintKey, paint, n, 4);
  named(geo, faceKey, face, n, 3);
}

// The deck, trucks and both tyres of an oncoming car sit in the same
// local frame as the crown of the road, even on banked corners.
static float surfaceHeight(float s, float x) {
  float dx = fminf(4.3f, fmaxf(-4.3f, x));
  return grade(s) - .0041f * dx * dx - .075f * dx * tanhf(60 * curve(s)) + repairHeight(s, dx);
}
static P at(float s, float x, float h) { return PT(road(s) + x, surfaceHeight(s, x) + h, -s); }
static P slope(float s, float x) {
  P tangent =
      PT(.5f * (road(s + 1) - road(s - 1)), .5f * (surfaceHeight(s + 1, x) - surfaceHeight(s - 1, x)), -1);
  return cross(PT(1, 5 * (surfaceHeight(s, x + .1f) - surfaceHeight(s, x - .1f)), 0), tangent);
}
static void groundPoint(float s, float x) {
  float entrance = .837f + .163f * sinf(.061f * s + 1.19f * x);
  float open = 1 - fminf(1, fmaxf(0, -x * .42f - .52f - .71f * cosf(.11f * s))) * entrance;
  // The bridge is open to the late sun on both sides. Its shadows
  // belong to the cables and towers, not to the cliff beyond the lip.
  open += (1 - open) * ease((s + 606) / 6) * ease((-434 - s) / 6);
  P N = slope(s, x);
  vertex(at(s, x, 0), (Tint){x, s, open * (1 - .13f * fmaxf(fabsf(x) - 3.55f, 0))}, N.x, N.z);
}
static void groundStrip(float s, float x, float b) {
  groundPoint(s, x);
  groundPoint(s, b);
  groundPoint(s + 1, b);
  groundPoint(s, x);
  groundPoint(s + 1, b);
  groundPoint(s + 1, x);
}
enum {
  FIRST = -1200,
  SECTION = 40,
  COUNT = (FINISH + 90 - FIRST + SECTION - 1) / SECTION,
  GULL = (-160 - FIRST) / SECTION,
  NEAR_BANK = -600,
  FAR_BANK = -440
};
static int builtFrom;
static t3_object *passGate, *spanGroup;
static t3_object *sections[COUNT];
static t3_object *pavement[COUNT];
static t3_object *gantry[SPRINTS];
#include "headland.inc"
#include "barrier.inc"
static void drawBank(const uint32_t *indices, int count) {
  enum { POINTS = (ROWS + 1) * COLS };
  _Static_assert(POINTS <= MAXV, "Raise staging for larger terrain pieces");
  if (!count)
    return;
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *map = t3_attribute_new(T3_UINT32, indices, count, 1);
  t3_geometry_set_index(geo, map);
  t3_release(map);
  t3_attribute *points = t3_attribute_new(T3_FLOAT32, shelf, POINTS, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, points);
  t3_release(points);
  named(geo, "bank", slopeNormals, POINTS, 3);
  for (int i = 0; i <= ROWS; i++)
    for (int j = 0; j < COLS; j++)
      uv[i * COLS + j] = (t3_vec2){profile[j], skylight[i][j]};
  named(geo, "ledge", uv, POINTS, 2);
  t3_mesh *mesh = t3_mesh_new(geo, terrainPaint);
  t3_object_add(parent, mesh);
  cast(mesh);
  t3_release(mesh);
  t3_release(geo);
}
static void courseSections(int begin, int end) {
  for (int part = begin; part < end; part++) {
    int m = FIRST + part * SECTION;
    // Keep the original forest on the race course. The three extra
    // sections uphill of the start only come into view looking back.
    if (m == -40)
      seed = 274;
    parent = sections[part] = mount((t3_object *)world, 0, 0, 0);
    material(ROAD);
    for (int i = m; i < m + SECTION; i++)
      for (int j = -5; j < 5; j++)
        groundStrip(i, j * .86f, (j + 1) * .86f);
    pavement[part] = flush();
    if (m >= NEAR_BANK && m < FAR_BANK)
      continue;
    crag(m, -1);
    crag(m, 1);
    material(PLAIN);
    for (int i = m; i < m + SECTION; i++)
      verge(i);
    material(ZINC);
    for (int i = m; i < m + SECTION; i++)
      if (fenced(i))
        crashBeam(i);
    coating = 0;
    flush();
  }
}
static void course(void) {
  for (int i = 0; i < COUNT * SECTION + 3; i++)
    guardBase[i] = surfaceHeight(FIRST + i - 1, 4.256f);
  seed = 0x1c749bc3u;
  builtFrom = GULL;
  courseSections(GULL, COUNT);
  material(PLAIN);
  for (int i = 0; i < SPRINTS; i++) {
    parent = gantry[i] = mount((t3_object *)world, 0, 0, 0);
    finishLine(sectors[i].line);
    flush();
  }
}
static void block(float x, float y, float z, float w, float h, float d, unsigned col) {
  P a = PT(x - w, y - h, z - d), b = PT(x + w, y - h, z - d), c = PT(x + w, y - h, z + d),
    e = PT(x - w, y - h, z + d), u = PT(0, 2 * h, 0);
  Tint t = t3_color_hex(col);
  panel(a, b, add(b, u), add(a, u), t);
  panel(b, c, add(c, u), add(b, u), tex == MARINE ? t : lit(t, .69f));
  panel(c, e, add(e, u), add(c, u), tex == MARINE ? t : lit(t, .46f));
  panel(e, a, add(a, u), add(e, u), tex == MARINE ? t : lit(t, .51f));
  panel(add(a, u), add(b, u), add(c, u), add(e, u), t);
}
#include "coachwork.inc"
#include "harbour.inc"
#include "event.inc"
#include "crossing.inc"
#include "squall.inc"
#include "spray.inc"
static t3_quat boardFrame(float s, float x, float angle) {
  P up = unit(slope(s, x)), tangent = unit(t3_vec3_sub(at(s - 1, x, 0), at(s + 1, x, 0)));
  P side = unit(cross(up, tangent));
  t3_mat4 frame = {
      {side.x, side.y, side.z, 0, up.x, up.y, up.z, 0, tangent.x, tangent.y, tangent.z, 0, 0, 0, 0, 1}};
  return t3_quat_multiply(t3_quat_from_rotation_matrix(&frame), t3_quat_from_axis_angle(PT(0, 1, 0), angle));
}
static void place(t3_object *o, float s, float x, float angle) {
  P p = at(s, x, .0015f);
  t3_object_set_position(o, p.x, p.y, p.z);
  t3_object_set_quaternion(o, boardFrame(s, x, angle));
}
#include "contact.inc"
#include "timing.inc"
#include "markers.inc"
#include "beams.inc"
#include "wheel_dust.inc"
#include "chippings.inc"
#include "tracks.inc"

// Continue in slow motion beyond the timing beam. Neither the extra
// wheel revolutions nor the camera sweep may change a saved time.
static float rollOut(Race *r, int ticks) {
  float seconds = ticks / 60.f;
  float rise = ease(seconds / 1.03f);
  float stop = expf(-seconds * .201f);
  float distance = 1.571f * r->speed * (1 - stop);
  float x = r->x;
  float settle = ease(distance / 22);
  r->s += distance;
  r->x += (.847f - x) * settle;
  r->rolling += distance;
  r->lean *= 1 - rise;
  r->carve.rail *= 1 - rise;
  r->carve.torso *= 1 - rise;
  r->carve.yaw *= 1 - rise;
  r->carve.stand *= 1 - rise;
  r->carve.standing *= 1 - rise;
  r->carve.wrist *= 1 - rise;
  r->carve.crouch *= 1 - ease(seconds / .481f);
  r->carve.pitch *= 1 - rise;
  r->carve.pump *= 1 - rise;
  r->carve.fold *= 1 - rise;
  r->carve.reach *= 1 - rise;
  r->sling.fold *= 1 - rise;
  r->sling.rush *= 1 - rise;
  r->slide *= 1 - rise;
  r->plant *= 1 - rise;
  r->tuck *= 1 - ease(seconds / .481f);
  r->airBrake *= 1 - ease(seconds / .421f);
  r->glance *= 1 - ease(seconds / .286f);
  r->rival += distance * .835f;
  r->rivalX += (-1.93f - r->rivalX) * settle;
  r->blue.rolling += distance * .835f;
  r->blue.slide *= 1 - rise;
  r->blue.lean *= 1 - rise;
  r->blue.tuck *= 1 - rise;
  if (inPack(r)) {
    // Leave each rider in the lane they earned until the winner
    // has enough of a lead for the salute.
    r->x = x + (.847f - x) * ease((distance - 11) / 19);
    for (int i = 0; i < PACK_RIVALS; i++) {
      PackRider *m = r->pack.member + i;
      m->s += distance * .835f;
      m->pose.rolling += distance * .835f;
      m->pose.slide *= 1 - rise;
      m->pose.lean *= 1 - rise;
      m->pose.tuck *= 1 - rise;
      m->look *= 1 - rise;
      m->reach *= 1 - rise;
    }
    r->rivalX = r->pack.member[r->pack.lead].x;
  }
  return ease((seconds - .118f) / .748f);
}

#include "visor.inc"
// Each view keeps the road tangent centred ahead of the board. The
// truck camera looks past the rear axle while the high view opens
// an extra two seconds of the following bend.
static void view(const Race *run, int title) {
  int w, h;
  cw_drawable_size(&w, &h);
  if (!render) {
    render = cw_render3d_window_renderer(w, h);
    eye = t3_perspective_camera_new(59, 1920.f / 1080, .06f, 8500);
    const char *names[] = {"coast.png", "meadow.png", "road.png", "gneiss.png", "flora.png"};
    kit = cw_res_load("skate.bin", CW_RES_BINARY);
    attachments = cw_res_load("skate-joints.bin", CW_RES_BINARY);
    for (int i = 0; i < PLAIN; i++) {
      cw_res_texture_set_srgb(names[i], true);
      surface[i] = cw_res_load(names[i], CW_RES_TEXTURE);
    }
    world = t3_scene_new();
    world->fog = t3_fog_linear(0x915f66, 23, 481);
    sunset();
    makeLens(w, h);
    parent = (t3_object *)world;
    material(VISTA);
    const float d = 4100;
    // Draw the sphere of directions on a cube fixed to the eye. The
    // maritime horizon no longer pitches and rolls with the rider.
    for (int side = -1; side <= 1; side += 2) {
      panel(PT(-d, -d, d * side), PT(d, -d, d * side), PT(d, d, d * side), PT(-d, d, d * side), WHITE);
      panel(PT(-d, d * side, -d), PT(d, d * side, -d), PT(d, d * side, d), PT(-d, d * side, d), WHITE);
      panel(PT(d * side, -d, -d), PT(d * side, -d, d), PT(d * side, d, d), PT(d * side, d, -d), WHITE);
    }
    sky = flush();
    course();
    buildHarbour();
    soundings->version++;
    buildGrit();
    makeSpray();
    for (int i = 0; i < RIDERS; i++)
      skater(&rigs[i]);
    for (int i = 0; i < CARS; i++)
      sedan(i);
    buildEvent();
  }
  bool onPass = run->mode == HIGH_PASS;
  if (onPass && builtFrom) {
    openPass();
    soundings->version++;
  }
  if (trace.run != run || run->ticks != trace.tick)
    wipeMarks();
  Race coast;
  bool winner = (run == &g || run == &drill.run) && run->phase == WON;
  int saluteTicks = run == &drill.run ? practiceFinish : finishTicks;
  float salute = 0;
  float time = run->ticks / 60.f;
  if (winner) {
    coast = *run;
    salute = rollOut(&coast, saluteTicks);
    run = &coast;
    time += saluteTicks / 60.f;
    if (saluteTicks && (grit.count || dust.count || marksPresent()))
      wipeMarks();
  }
  bool rain = run->mode == SQUALL;
  bool rear = run->lookBack && run->phase == RIDING && title < 0 && !replay.active && !finishCam.active;
  bool inside = visorView && run->phase == RIDING && title < 0 && !rear &&
                !replay.active && !finishCam.active && !practice.lesson && !drill.state;
  bool panoramic = rear || (inside && fabsf(headTurn) > .175f);
  eyeHeight = helmetGap = 0;
  bool frontPass = title >= 0 && title / 426 % 3 == 0 &&
                   (motorRoad(run) || inPack(run) || run->mode == CRUISE || run->mode == SLIDE_JAM);
  setWeather(rain, time);
  shower.count = shower.droplets = 0;
  shower.mesh->base.visible = false;
  drawGrit();
  timing(run);
  markSlides(run);
  showCuts(run);
  float nearest = 1.e5f;
  int leadCar = 0;
  for (int i = 0; i < CARS; i++) {
    float t = traffic(i, run->ticks);
    place(cars[i], t, lane(i), 0);
    cars[i]->visible = motorRoad(run) && t > run->s - (panoramic || frontPass ? 310 : 24) && t < run->s + 310;
    rollCar(i, t);
    if (cars[i]->visible)
      runWipers(i, time, rain);
    if (cars[i]->visible && fabsf(t - run->s) < nearest) {
      nearest = fabsf(t - run->s);
      leadCar = i;
    }
  }
  float s = run->s;
  tide(s, time, onPass);
  eventView(run, time);
  int reviewCamera = finishCam.active ? finishCam.camera : replay.active ? replay.camera : -1;
  bool rail = reviewCamera == 3;
  int gate = match.heat ? match.sector : SPRINTS - 1;
  for (int j = 0; j < SPRINTS; j++) {
    float away = sectors[j].line - s;
    gantry[j]->visible = !onPass && j == gate && away < 492 && away > (rail || panoramic ? -407 : -10);
  }
  if (!builtFrom) {
    passGate->visible = onPass && s > -492 && s < (panoramic || rail ? 407 : 10);
    spanGroup->visible = onPass && (s < FAR_BANK + (rail || panoramic ? 475 : 83));
    if (spanGroup->visible)
      indicateWind(run->ticks);
  }
  for (int part = builtFrom; part < COUNT; part++)
    sections[part]->visible = (onPass || part >= GULL) &&
                              FIRST + part * SECTION + SECTION > s - (rail || panoramic || frontPass ? 407 : 10) &&
                              FIRST + part * SECTION < s + 492;
  bool pack = inPack(run);
  static const char *patch[RIDERS] = {"rival", "racer", "gold", "violet", "mint"};
  for (int j = 0; j < RIDERS; j++) {
    Rig *r = &rigs[j];
    bool local = j == 1;
    const PackRider *member = (pack && !local) ? &run->pack.member[j ? j - 1 : 0] : NULL;
    const Rival *pose = member ? &member->pose : &run->blue;
    bool echo = !j && run == &g && run->mode == SLALOM && ghost.shown;
    r->body->visible = local || pack || (!j && (!solo(run) || echo));
    if (!r->body->visible) {
      footprint(patch[j], 0, -1000, 0);
      continue;
    }
    if (!j) {
      // The other race suit becomes a translucent copy of our number
      // 73 in Slalom. Its pose and wheels have no physics or collision.
      if (r->paint->transparent != echo) {
        r->paint->transparent = r->finish->transparent = echo;
        Tint kit = t3_color_hex(echo ? 0x41fafa : 0x059eca);
        cw_surface_set(r->paint, "fsleathers", "team", (float[]){kit.r, kit.g, kit.b, echo ? 0 : 1}, 4);
      }
      cw_surface_set_float(r->paint, "fsleathers", "echo", echo ? ghost.opacity : 0);
      cw_surface_set_float(r->finish, "fsboard", "echo", echo ? ghost.opacity : 0);
    }
    bool rival = !local && !echo;
    float rate = member ? member->speed : run->rivalSpeed;
    float motionScale = rival ? hypotf(rate - run->speed, pose->vx - run->vx) / fmaxf(run->speed, 7) : 0;
    cw_surface_set_float(r->paint, "fsleathers", "motion", fminf(1, motionScale));
    cw_surface_set_float(r->finish, "fsboard", "motion", fminf(1, motionScale));
    float steer = local ? .63f * run->carve.torso + .37f * run->lean : echo ? ghost.rider.lean : pose->lean;
    float plant = local ? run->plant : echo ? ghost.rider.slide : pose->slide * pose->hand;
    float tuck = local ? run->carve.crouch : echo ? ghost.rider.tuck : pose->tuck;
    float x = local ? run->x : echo ? ghost.rider.x : member ? member->x : run->rivalX;
    float distance = local ? s : echo ? ghost.rider.s : member ? member->s : run->rival;
    // Each visor sees its own tangent plane. Include the camber and
    // bend so the reflected stripes travel with the actual markings.
    P crown = slope(distance, x);
    cw_surface_set(r->paint, "fsleathers", "crown",
                   (float[]){crown.x, crown.y, crown.z, -dot(at(distance, x, 0), crown)}, 4);
    cw_surface_set(r->paint, "fsleathers", "edge",
                   (float[]){road(distance), distance, .5f * (road(distance + 1) - road(distance - 1)),
                             doubleLine(distance)},
                   4);
    float rolling = local ? run->rolling : echo ? ghost.rider.rolling : pose->rolling;
    float side = copysignf(1, local ? run->carve.wrist : plant);
    TruckLine line = truckLine(local   ? run->carve.yaw
                               : rival ? pose->yaw
                                       : 0,
                               local ? run->carve.rail : steer, plant);
    float slide = local ? ease(fabsf(run->carve.wrist) / .866f) : line.slide;
    steer += (side - steer) * slide;
    int tick = run->phase == RIDING && !pack ? run->ticks - (rival ? 9 : 0) : -1;
    float effort = (pack ? 1 : .79f) * (local ? 1 - salute : 1);
    float look =
        member ? member->look : .59f * tanhf(73 * curve(distance + run->speed * .66f)) + .28f * steer;
    float brake = local ? run->airBrake : echo ? ghost.rider.airBrake : member ? member->easeOff : 0;
    float glance = local ? run->glance : echo ? ghost.rider.glance : 0;
    float phase = run->ticks * (.118f + .00609f * j) + j * 1.913f;
    static const float crouch[RIDERS] = {.397f, 0, -.269f, .476f, -.097f};
    Carve response = {.pump = pose->pump + crouch[j] * tuck * (1 - slide) * (1 - brake)};
    motion(r, tuck, slide, steer, side, tick, local ? salute : 0, rival && kits[j].goofy, look,
           member ? member->reach : 0, effort, phase, brake, glance,
           local   ? &run->carve
           : rival ? &response
                   : NULL);
    setBoard(r, distance, x, line.angle, line.load, line.slide, slide, rolling);
    footprint(patch[j], x, echo ? -1000 : distance, -line.angle);
  }
  float echo = run == &g && run->mode == SLALOM && ghost.shown ? ghost.opacity : 0;
  // The 32 road parameters are all in use. Jam and Knockout never
  // have a Slalom ghost. Negative z selects the three timing beams.
  // The magnitude of w is the gantry station, its sign selects Jam.
  _Static_assert(CUTS == 4, "Keep all three timing beams on the pavement");
  float strip = onPass ? PASS_FINISH : sectors[gate].line;
  cw_surface_set(seal, "fsseal", "echo",
                 run->mode == KNOCKOUT
                     ? (float[]){beams[0], beams[1], -beams[2], strip}
                     : (float[]){ghost.rider.x, ghost.rider.s, echo, run->mode == SLIDE_JAM ? -strip : strip},
                 4);
  float yaw = heading(s + 2.55f) + .032f * run->lean;
  float chase = lensWeight[0], truck = lensWeight[1], high = lensWeight[2];
  if (reviewCamera >= 0) {
    chase = reviewCamera == 0;
    truck = reviewCamera == 1;
    high = reviewCamera == 2;
  }
  // Back the low lens off on the push and give the board room to
  // swing about its nose. Pace the leading shoulder on the way out.
  float down = run->carve.down;
  float low = ease(run->carve.crouch * .738f + down);
  float launch = !pack ? truck * ease((58 - run->ticks) / 29.f) : 0;
  float side = (1.216f - .204f * run->carve.chase + .199f * low + .346f * down) * truck;
  float back =
      .368f * launch + (2.311f - .574f * low) * truck + 5.78f * high + (3.606f + .23f * run->tuck) * chase;
  float rise = .29f * launch + (.981f - .081f * low + .051f * run->carve.pitch + .383f * down) * truck +
               3.876f * high + (1.946f - .416f * run->tuck) * chase;
  float pitch = (.021f + .053f * low + .131f * down) * truck + .244f * high + .122f * chase +
                .5f * (grade(s - 1) - grade(s + 1));
  float span = 58 + 4 * truck + .232f * (run->speed - 13);
  // Settle with the loaded knee in the wake. Follow the new line
  // with the lens as the rider unfolds in the open air.
  float shelter = run->sling.fold * (truck + .85f * chase);
  float burst = run->sling.rush * (truck + chase + .5f * high);
  rise -= .129f * shelter;
  back -= .135f * shelter;
  span += 2.86f * burst - 1.37f * shelter;
  float pan = -.653f * atan2f(side, back);
  if (run == &g && run->mode == SLALOM && run->phase == RIDING && ghost.view > .0001f) {
    // Separate the two silhouettes as the pacer passes. Bring the low
    // lens back between the timing posts before threading each gap.
    float clear = 1;
    for (int m = 0; m < GATES; m++) {
      float gap = gates[m].station - s + back;
      clear = fminf(clear, ease((fabsf(gap) - .91f) / 8.6f));
    }
    float swing = ghost.view * (chase * 1.296f + truck * .646f + high * .812f);
    float offset = fminf(3.766f - run->x - side, swing * (.24f + .76f * clear));
    side += offset;
    pan -= atan2f(.711f * offset, back);
    float lift = ghost.view * (.498f * chase + .271f * high + .139f * truck);
    rise += lift;
    pitch += lift * .72f / back;
  }
  if (pack && title < 0 && run->phase == RIDING) {
    // Keep the line of sight over a passing shoulder in every camera.
    // The closest helmet can belong to a different rider each bend.
    float crowd = 0, near = 0;
    for (int i = 0; i < PACK_RIVALS; i++) {
      const PackRider *m = &run->pack.member[i];
      float lead = s - m->s, dx = fabsf(run->x - m->x);
      float line = ease((2.37f - dx) / 1.58f);
      float passing = ease((lead + 1.81f) / 3.83f) * ease((9.2f - lead) / 4.11f);
      crowd = fmaxf(crowd, passing * line);
      near = fmaxf(near, ease((13 - fabsf(lead)) / 8));
    }
    float lift = crowd * (1.62f * truck + .89f * chase) + near * (.38f * chase + .21f * truck);
    rise += lift;
    back += near * (.58f * chase + .39f * truck + .84f * high) + crowd * (1.24f * chase + 1.84f * truck);
    pitch += .79f * lift / back;
    span += near * (4 * chase + 4 * high + 3 * truck);
    // Let the whole rolling grid read at launch, then settle behind
    // the rider in time to see the first apex. Follow a manual
    // change of lens immediately and leave the replay rail alone.
    float grid = chase * ease((82 - run->ticks) / 81.f);
    float offset = 1.36f * grid;
    side += offset;
    rise += 1.61f * grid;
    back += .61f * grid;
    pitch += .181f * grid;
    pan -= atan2f(.757f * offset, back);
  } else if (title < 0 && run->phase == RIDING && !solo(run)) {
    // The rider we just passed can still be between the lens and
    // our back wheel. Follow through the whole overtake from above
    // their helmet, including the very low trucks camera.
    float lead = s - run->rival;
    float together = ease((lead + 1.15f) / 4.1f) * ease((8 - lead) / 3.62f);
    back += together * (chase * 1.84f + truck * 1.96f + high * 1.32f);
    float frame = .084f * together;
    pitch += frame * (chase + truck + .64f * high);
    float clearance = ease((lead - .81f) / 1.89f) * ease((8.2f - lead) / 3.78f);
    float lift = (truck * 1.36f + chase * .62f) * clearance;
    rise += lift;
    pitch += .82f * lift / back;
    // A legal pass can put the camera's normal shoulder position
    // inside a mirror. Move it to the safe side before the car arrives.
    if (truck > .0001f) {
      float first = side;
      float pass = ease((-lead + .13f) / 1.67f) * ease((6 + lead) / 3.68f);
      float near = .683f * truck * tanhf((run->rivalX - run->x) * 1.26f);
      side += (near - side) * pass;
      for (int i = 0; i < CARS && !onPass; i++) {
        float gap = traffic(i, run->ticks) - s;
        float approach = ease((32 - fabsf(gap + 3)) / 23.f);
        float offset = .534f * tanhf((run->x - lane(i)) * 1.48f);
        side += (offset * truck - side) * approach;
      }
      pan += .653f * (atan2f(first, back) - atan2f(side, back));
    }
  }
  if (title < 0 && practice.lesson && run->phase == RIDING) {
    // Keep the blue rider and oncoming headlights above the learner's
    // helmet and the contact hand clear of the controller cue.
    float lift = (practice.lesson == LESSON_SLIDE ? .491f : 1.581f) * chase;
    rise += lift;
    back += lift * .43f;
    pitch += lift * .121f;
  }
  if (title >= 0) {
    // Start on a hand-down slide, then pull back to watch a clean
    // pass. Keep the rider right of the lettering as the camera moves.
    int cut = (title / 426) % 3;
    back = cut == 0 ? 2.29f : cut == 1 ? 3.72f : 3.13f;
    side = cut == 1 ? 1.18f : cut == 2 ? -1.74f : 1.64f;
    rise = cut == 0 ? 1.236f : cut == 1 ? 2.113f : 1.061f;
    pitch = (cut == 1 ? .212f : cut == 0 ? .217f : .071f) + .5f * (grade(s - 1) - grade(s + 1));
    span = cut == 1 ? 57 : 53;
    if (frontPass) {
      // Pace the rider just ahead and uphill, with the water and the
      // road falling away over the far shoulder. Rise over an oncoming
      // car instead of cutting through its windscreen.
      float pull = ease((title % 426) / 426.f);
      back = -2.155f + .841f * pull;
      side = fmaxf(-3.64f - run->x, -2.236f - .847f * pull);
      float lift = 0;
      if (motorRoad(run)) {
        for (int i = 0; i < CARS; i++) {
          float lead = traffic(i, run->ticks) - s;
          float nearby = ease((23 - fabsf(lead + back)) / 16);
          // When there is space, hold the lens just outside the
          // mirror on the rider's side instead of swinging overhead.
          float gap = run->x - lane(i);
          float room = ease((gap - 2.632f) / .59f);
          side += nearby * room * fmaxf(0, 1.622f - gap - side);
          float dx = fabsf(gap + side);
          float over = ease((1.412f - dx) / .48f) * nearby;
          lift = fmaxf(lift, over);
        }
        float passing = ease((5.5f - fabsf(run->rival - s + back)) / 3.71f);
        lift = fmaxf(lift, passing * ease((1.76f - fabsf(run->rivalX - run->x - side)) / .96f));
      }
      if (pack) {
        // Keep the title silhouetted against the sweep of the coast.
        // Stand outside the group as the nearest board changes lane.
        side = -3.77f - run->x;
        back = -2.671f + .691f * pull;
        lift = .153f;
      }
      float distance = hypotf(side, back);
      rise = .986f + lift * 1.593f;
      pitch = (rise - .481f + .105f * fabsf(run->plant)) / distance;
      span = 52.7f + lift * 4;
    }
    pan = -.279f - atan2f(side, back);
  } else if (winner) {
    // Keep the lantern in the shot as the board follows the bend.
    yaw = onPass || (match.heat && sectors[match.sector].line < FINISH)
              ? heading(s + 6)
              : atan2f(94 - road(s) - run->x, 1229 - s) - .246f;
    back = 3.39f + .79f * ease(saluteTicks / 182.f);
    // A close runner-up can fill a low chase view after the beam.
    // Swing away from their inside shoulder until the boards separate.
    float pair = solo(run) ? 0 : ease((6.9f - (run->s - run->rival)) / 5.1f);
    side = pair * 1.38f * tanhf((run->x - run->rivalX) * 1.41f);
    pan = -.283f - atan2f(side, back);
    span = 59;
    rise = 1.64f + .342f * ease(saluteTicks / 143.f) + pair * 1.01f;
    pitch = .172f + .053f * ease(saluteTicks / 143.f) + pair * .231f;
  } else if (run->phase != RIDING && reviewCamera < 0) {
    pan = -.237f;
    rise = 1.72f;
    back = 3.32f;
    side = 0;
    pitch = .157f;
  }
  float offset = fmaxf(-3.78f - run->x, fminf(3.78f - run->x, side));
  pan += (title >= 0 ? 1 : .61f) * (atan2f(side, back) - atan2f(offset, back));
  side = offset;
  float x = road(s) + run->x - back * sinf(yaw) + side * cosf(yaw);
  float z = -s + back * cosf(yaw) + side * sinf(yaw);
  float y = surfaceHeight(s, run->x) + rise;
  float roll = title >= 0 ? .023f * run->lean : (.037f + .015f * truck) * run->carve.chase;
  if (pack && !rail && !rear && !inside) {
    // A rider can be two lanes away from our board yet directly in
    // front of the lens, particularly during an overtake in Trucks.
    // Reserve room along the entire ray to the player's shoulders.
    float origin = road(s) + run->x, ux = x - origin, uz = z + s;
    float length = hypotf(ux, uz);
    float lift = 0;
    for (int i = 0; i < PACK_RIVALS; i++) {
      const PackRider *m = &run->pack.member[i];
      if (fabsf(m->s - s) > 11)
        continue;
      float ox = road(m->s) + m->x - origin, oz = s - m->s;
      float t = fmaxf(0, fminf(1, (ox * ux + oz * uz) / (length * length)));
      float away = hypotf(ox - t * ux, oz - t * uz);
      float overlap = ease((2.44f - away) / 1.91f) * ease((t + .023f) / .524f);
      float shoulder = surfaceHeight(m->s, m->x) + 1.982f - .54f * m->pose.tuck - .57f * m->pose.slide;
      float needed = shoulder + .671f - y + .491f * (1 - t);
      lift = fmaxf(lift, overlap * needed);
    }
    y += lift;
    pitch += lift * (title >= 0 ? 1 : .866f) / length;
  }
  if (rail) {
    // Pace the board from the uphill verge. An approaching car lifts
    // the camera out of its roof and over the other rider's helmet.
    // On the open straights sweep past the board to see the sunset
    // over its nose. Preserve a front quarter view near the cliff edge.
    float ahead = finishCam.active ? (2.81f + 1.27f * ease((sectors[match.sector].line - s) / 47.f))
                                   : railLead(&recording, s);
    float move = s + ahead;
    float lift = 0;
    if (pack) {
      for (int i = 0; i < PACK_RIVALS; i++) {
        const PackRider *m = &run->pack.member[i];
        float other = fabsf(m->s - s - .5f * ahead);
        float lateral = fabsf((run->x - 4) * .5f - m->x);
        lift = fmaxf(lift, ease((3.32f - other) / 2.68f) * ease((1.95f - lateral) / 1.32f));
      }
    } else if (!solo(run)) {
      for (int i = 0; i < CARS && !onPass; i++)
        if (lane(i) < 0)
          lift = fmaxf(lift, ease((33 - fabsf(traffic(i, run->ticks) - move)) / 24.f));
      float other = fabsf(run->rival - s - .5f * ahead);
      float cross = ease((4.1f - other) / 2.37f);
      lift = fmaxf(lift, cross * ease((2 - fabsf((run->x - 4) * .5f - run->rivalX)) / 1.28f));
    }
    if (run->mode == SLALOM)
      for (int i = 0; i < GATES; i++)
        lift = fmaxf(lift, .64f * ease((14 - fabsf(gates[i].station - move)) / 10.f));
    // Clear both stays before swinging out above the gorge. On the
    // return, dive inside the cables before passing the second tower.
    float climb = onPass ? ease((s + 590) / 37) * ease((-456 - s) / 37) : 0;
    float sweep = onPass ? ease((s + 553) / 28) * ease((-484 - s) / 26) : 0;
    ahead += climb * (6.171f + 2.131f * sweep);
    move = s + ahead;
    x = road(move) - 4.016f * (1 - climb) - 28.142f * sweep;
    z = -move;
    y = surfaceHeight(move, -4.016f) + 1.37f + lift * 1.973f;
    y += climb * (12.634f + 2.14f * sweep - lift * 1.973f);
    float dx = road(s) + run->x - x;
    yaw = atan2f(dx, -ahead);
    float range = hypotf(dx, ahead);
    float support = fmaxf(range, 1.37f);
    span = 2 * atanf(1.52f / support) * 57.29578f + 6;
    span += (35.2f - 4.2f * sweep - span) * climb;
    pan = -.063f * (1 - climb);
    float aim = surfaceHeight(s, run->x) + .885f - .26f * run->tuck - .323f * fabsf(run->plant);
    pitch = (y - aim) / fmaxf(.24f, range);
    roll = 0;
  }
  if (rear) {
    // Place the lens in front of the board. Look uphill over the
    // leading shoulder, keeping enough clearance for an overtaking
    // board, a car roof, or the gate on either side.
    float gapToBlue = run->rival - s;
    float pair =
        motorRoad(run) || onPass ? ease((gapToBlue - .811f) / 1.543f) * ease((5.88f - gapToBlue) / 2.27f) : 0;
    float extent = 3.79f + 1.296f * pair;
    float move = s + extent;
    float lateral = fmaxf(-3.46f, fminf(3.46f, run->x + .601f));
    float clear = 0;
    for (int i = 0; i < (pack ? PACK_RIVALS : solo(run) ? 0 : 1); i++) {
      float ahead = (pack ? run->pack.member[i].s : run->rival) - s;
      float side = (pack ? run->pack.member[i].x : run->rivalX) - run->x;
      float overlap = ease((2.07f - fabsf(side)) / 1.56f);
      clear = fmaxf(clear, ease((ahead + .12f) / 2.31f) * ease((6.55f - ahead) / 2.93f) * overlap);
    }
    if (motorRoad(run)) {
      for (int i = 0; i < CARS; i++) {
        float gap = traffic(i, run->ticks) - move;
        float overlap = ease((3.68f - fabsf(lateral - lane(i))) / 2.22f);
        clear = fmaxf(clear, ease((14 - fabsf(gap)) / 9) * overlap);
      }
    }
    if (run->mode == SLALOM) {
      for (int i = 0; i < GATES; i++) {
        clear = fmaxf(clear, .62f * ease((6.81f - fabsf(gates[i].station - move)) / 5.25f));
      }
    }
    x = road(move) + lateral;
    z = -move;
    y = surfaceHeight(move, lateral) + 1.64f + 1.32f * clear + .317f * run->airBrake;
    float dx = road(s) + run->x - x;
    yaw = atan2f(dx, -extent);
    pitch =
        (y - surfaceHeight(s, run->x) - .895f - .135f * run->airBrake) / hypotf(extent, dx) + .054f * pair;
    span = 62.5f + 4 * clear;
    pan = .054f;
    roll = -.035f * run->lean;
  }
  if (inside) {
    P lens = skateView(run, &yaw, &pitch, &roll, &span);
    x = lens.x;
    y = lens.y;
    z = lens.z;
    pan = 0;
  }
  eye->base.up = PT(roll * cosf(yaw), 1, roll * sinf(yaw));
  eye->fov = span;
  t3_camera_update_projection_matrix(eye);
  t3_object_set_position(eye, x, y, z);
  t3_object_look_at(eye, x + sinf(yaw + pan), y - pitch, z - cosf(yaw + pan));
  t3_object_set_position(sky, x, y, z);
  cw_surface_set_float(sea, "fscoast", "seconds", time);
  t3_renderer_reset_bindings(render);
  t3_renderer_set_size(render, w, h);
  projectSun(at(s + (rear ? -5 : 7), 0, 1));
  roadShadows(run);
  // A replay seek can skip an entire vehicle. Its hidden wheels have
  // no world transforms yet and would give the road a zero-length
  // headlight axis. Use the neutral axles if all cars are out of view.
  groundWheels(leadCar, cars[leadCar]->visible);
  reflectSea(PT(x, y, z), yaw + pan);
  primeVisor(s);
  reflectTraffic(run, leadCar);
  reflectVisor(s, PT(x, y, z), unit(PT(sinf(yaw + pan), -pitch, -cosf(yaw + pan))), inside);
  if (rain) {
    P forward = unit(PT(sinf(yaw + pan), -pitch, -cosf(yaw + pan)));
    wetMirror(run, PT(x, y, z), forward);
    // The tape keeps the winning speed, but the water must follow
    // the decelerating wheels during the runout.
    float motion = winner ? 1.571f * .201f * expf(-.201f * saluteTicks / 60.f) : 1;
    drawSpray(run, leadCar, PT(x, y, z), forward, time, rail, motion);
  } else if (dust.count) {
    drawDust(run, PT(x, y, z), unit(PT(sinf(yaw + pan), -pitch, -cosf(yaw + pan))));
  }
  cw_render3d_window_target(render);
  float speed = run->phase == RIDING && title < 0 ? run->speed : 0;
  if (replay.active)
    speed = rail || replay.paused ? 0 : speed / replay.rate;
  if (finishCam.active)
    speed = rail || finishCam.paused ? 0 : speed * .5f;
  if (practice.lesson)
    speed = practice.state == TRYING ? speed / (practice.lesson == LESSON_SLIDE ? 3 : 2) : 0;
  // Express travel in the actual camera frame. A sideways glance
  // moves the world across the screen without a vanishing point.
  float slopeX = run->vx / fmaxf(7, run->speed);
  P tangent = unit(t3_vec3_sub(at(s + .5f, run->x + .5f * slopeX, 0),
                               at(s - .5f, run->x - .5f * slopeX, 0)));
  P forward = unit(PT(sinf(yaw + pan), -pitch, -cosf(yaw + pan)));
  P rightAxis = unit(cross(forward, eye->base.up));
  P upAxis = cross(rightAxis, forward);
  float closing = 1 + (12 + leadCar % 3) / fmaxf(8, run->speed);
  cw_surface_set_global("fstraffic", "closing", &closing, 1);
  if (inside && rain && shield.dirty) {
    paintGlass(glassNormals->pixels);
    glassNormals->version++;
  }
  float angle = inside ? .036f * headTurn + .016f * run->plant : 0;
  float dip = inside ? .095f * headDip + .024f * run->carve.down : 0;
  cw_surface_set(stock, "fsstock", "glass", (float[]){inside, inside && rain, angle, dip}, 4);
  P velocity = PT(dot(tangent, rightAxis), dot(tangent, upAxis), dot(tangent, forward));
  expose(w, h, mul(velocity, speed), tanf(span * .008726646f));
}
static void shutdownGame(void *u) {
  (void)u;
  if (world) {
    clearSpray();
    clearWeather();
    cw_surface_remove(meet.paint, "fsdock");
    cw_surface_remove(meet.fabric, "fssilk");
    t3_release(meet.fabric);
    t3_release(meet.paint);
    clearHarbour();
    for (int i = 0; i < RIDERS; i++) {
      cw_surface_remove(rigs[i].paint, "fsleathers");
      cw_surface_remove(rigs[i].finish, "fsboard");
      t3_release(rigs[i].finish);
    }
    cw_surface_set_global_texture("fsleathers", "courseView", NULL);
    clearLens();
    clearSunset();
    t3_release(world);
  }
  if (eye)
    t3_release(eye);
  if (render) {
    for (int i = 0; i < PLAIN; i++)
      cw_res_release(surface[i]);
    cw_res_release(kit);
    cw_res_release(attachments);
    t3_renderer_destroy(render);
  }
}
