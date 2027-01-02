#include "cartwheel/gpu.h"
// Static batches use the course coordinate system (forward is -Z).
#include "cartwheel/platform.h"
#include "cartwheel/render3d.h"
#include "cartwheel/resource.h"
#include "three.h"
#include "cartwheel/surface.h"
#include "cartwheel/shading.h"
typedef t3_vec3 P;
typedef t3_color Tint;
#define PT(x, y, z) ((P){x, y, z})
#define WHITE t3_color_hex(0xffffff)
static P add(P a, P b) { return PT(a.x + b.x, a.y + b.y, a.z + b.z); }
static P mul(P a, float k) { return PT(a.x * k, a.y * k, a.z * k); }
static P cross(P a, P b) { return PT(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static P unit(P a) { return mul(a, 1 / sqrtf(a.x * a.x + a.y * a.y + a.z * a.z)); }
static Tint lit(Tint a, float k) { return (Tint){a.r * k, a.g * k, a.b * k}; }
static unsigned seed;
static float rnd(void) {
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return (seed >> 8) / 16777216.f;
}
static t3_renderer *render;
static t3_camera *eye, *screen;
static t3_scene *resolve;
static t3_render_target *film;
// A WebGPU compatibility device cannot multisample a floating-point
// attachment. Draw at twice the linear resolution instead. Sampling
// the middle of each four-texel group resolves the HDR colour before
// the lens pass tone maps it. Keep native 4x MSAA on GL and core WebGPU.
static bool canMultisampleHDR(void) {
  return cw_gpu_backend() != CW_GPU_WEBGPU || cw_gpu_adapter_info()->core;
}
static int filmScale(int width, int height) {
  return !canMultisampleHDR() && width <= 2048 && height <= 1152 ? 2 : 1;
}
static t3_scene *world;
static t3_object *parent, *player, *sky;
enum {
  VISTA,
  GRASS,
  SOIL,
  PINE,
  PUFF,
  DAWN,
  EMBER,
  ROCK,
  REEF,
  MESA,
  FROST,
  SUIT,
  BIKE,
  JERSEY,
  RIVAL_KIT,
  TIDAL,
  AMBER,
  ALPINE,
  GRAVEL,
  FRINGE,
  SCREE,
  PLAIN,
  TRAIL,
  METRO,
  PARK,
  MAXV = 127500
};
static cw_res surface[PLAIN], townImages[6];
static t3_material *metro;
static float opacity = 1;
static int n, tex, route = -1;
// Trail follows the uncut ridge. Mesh strips, contact, shadow receivers,
// vegetation and landing checks must all agree on which ground exists.
static int uncut, openSlope;
static bool washout(float s) { return !uncut && voidAt(route, s); }
static bool bareRock(void) { return route == CATHEDRAL || route == ICEFALL; }
static P tracksideEye;
static P xyz[MAXV];
static Tint rgb[MAXV];
static t3_vec2 uv[MAXV];
static float turnProgress(float t);
#include "daylight.inc"
#include "tread.inc"
// Scene-owned batches. Exclude entire bands once the rider has passed
// above their top or they are below the backdrop. Never cull the moving bike.
typedef struct {
  t3_object *mesh;
  float highest, lowest;
} Band;
static Band bands[512];
static unsigned bandCount, signsBegin, signsEnd;
static bool staticCourse;
// A roof, balcony or leaf fan visits the same few corners many
// times. Keep the submitted triangle order. Share only complete,
// identical vertices so hard edges and separate materials survive.
// Preserve the original mesh boundaries too. The renderer sorts
// opaque objects using their bounds, including overlapping aprons.
static uint16_t streetFaces[MAXV];
static uint32_t bigStreetFaces[MAXV];
static int cityCorners, cityUnique;
static int indexStreet(void) {
  int count = 0;
  for (int i = 0; i < n; i++) {
    int j = count - 1, first = count > 12 ? count - 12 : 0;
    while (j >= first && (memcmp(&xyz[j], &xyz[i], sizeof(P)) || memcmp(&rgb[j], &rgb[i], sizeof(Tint)) ||
                          memcmp(&uv[j], &uv[i], sizeof(*uv))))
      --j;
    if (j < first) {
      j = count++;
      xyz[j] = xyz[i];
      rgb[j] = rgb[i];
      uv[j] = uv[i];
    }
    bigStreetFaces[i] = j;
  }
  cityCorners += n;
  cityUnique += count;
  return count;
}
static t3_object *batchMesh(const uint16_t *index, int size) {
  if (!n)
    return NULL;
  t3_geometry *geo = t3_geometry_new();
  t3_attribute *faces = NULL;
  if (staticCourse && tex == METRO && !size) {
    size = n;
    n = indexStreet();
    if (n > 65535)
      faces = t3_attribute_new(T3_UINT32, bigStreetFaces, size, 1);
    else {
      for (int i = 0; i < size; i++)
        streetFaces[i] = (uint16_t)bigStreetFaces[i];
      index = streetFaces;
    }
  }
  if (size) {
    if (!faces)
      faces = t3_attribute_new(T3_UINT16, index, size, 1);
    t3_geometry_set_index(geo, faces);
    t3_release(faces);
  }
  bool terrain = tex == TRAIL || tex == PARK || tex == ROCK || tex == GRASS;
  t3_material *mat = tex == PARK    ? t3_retain(parkMaterial)
                     : tex == METRO ? t3_retain(metro)
                     : terrain      ? t3_retain(tex == TRAIL ? trailMaterial : cragMaterial)
                                    : t3_mesh_basic_material_new(0xffffff);
  t3_attribute *a = t3_attribute_new(T3_FLOAT32, xyz, n, 3);
  t3_geometry_set_attribute(geo, T3_ATTR_POSITION, a);
  t3_release(a);
  a = t3_attribute_new(T3_FLOAT32, rgb, n, 3);
  if (tex == METRO)
    t3_geometry_set_named_attribute(geo, "stone", a);
  else if (terrain)
    t3_geometry_set_named_attribute(geo, "sunfall", a);
  else
    t3_geometry_set_attribute(geo, T3_ATTR_COLOR, a);
  t3_release(a);
  if (tex == TRAIL || tex == PARK) {
    a = t3_attribute_new(T3_FLOAT32, trailCoord, n, 4);
    t3_geometry_set_named_attribute(geo, tex == PARK ? "shelf" : "tread", a);
    t3_release(a);
    if (tex == TRAIL) {
      a = t3_attribute_new(T3_FLOAT32, uv, n, 2);
      t3_geometry_set_named_attribute(geo, "lanes", a);
      t3_release(a);
    }
  } else if (terrain || tex == METRO) {
    a = t3_attribute_new(T3_FLOAT32, uv, n, 2);
    t3_geometry_set_named_attribute(geo, tex == METRO ? "facade" : "shelf", a);
    t3_release(a);
  } else if (tex != PLAIN) {
    a = t3_attribute_new(T3_FLOAT32, uv, n, 2);
    t3_geometry_set_attribute(geo, T3_ATTR_UV, a);
    t3_release(a);
    t3_material_set_map(mat, cw_res_texture(surface[tex]));
  }
  if (tex == PINE)
    mat->alpha_test = .348f;
  if (opacity < 1) {
    mat->transparent = true;
    mat->opacity = opacity;
    mat->depth_write = false;
  }
  mat->fog =
      tex != METRO && !terrain && tex != VISTA && tex != DAWN && tex != EMBER && (tex < REEF || tex > FROST);
  mat->vertex_colors = !terrain && tex != METRO;
  mat->side = T3_DOUBLE_SIDE;
  t3_mesh *mesh = t3_mesh_new(geo, mat);
  t3_object_add(parent, mesh);
  if (staticCourse && bandCount < sizeof bands / sizeof bands[0]) {
    Band *band = &bands[bandCount++];
    *band = (Band){(t3_object *)mesh, xyz[0].y, xyz[0].y};
    for (int i = 1; i < n; i++) {
      if (xyz[i].y > band->highest)
        band->highest = xyz[i].y;
      if (xyz[i].y < band->lowest)
        band->lowest = xyz[i].y;
    }
  }
  t3_release(mesh);
  t3_release(mat);
  t3_release(geo);
  n = 0;
  return (t3_object *)mesh;
}
static t3_object *flush(void) { return batchMesh(NULL, 0); }

// The limestone faces share positions, surface colour and trail UVs
// across rows. Keep the same diagonals used by the tree and shadow
// queries. Repeat just the boundary row when a draw fills up.
enum { GRID_LIMIT = 22000 };
static void flushGrid(int width, int side) {
  if (!n)
    return;
  static uint16_t faces[6 * GRID_LIMIT];
  int count = 0;
  for (int row = 0; row + width < n; row += width) {
    for (int j = 0; j + 1 < width; j++) {
      int l = row + j + (side < 0), r = row + j + (side > 0);
      faces[count++] = l;
      faces[count++] = r;
      faces[count++] = l + width;
      faces[count++] = l + width;
      faces[count++] = r;
      faces[count++] = r + width;
    }
  }
  batchMesh(faces, count);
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
  uv[n++] = (t3_vec2){u, v};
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
    Tint c = daylight(t3_color_hex(col), m, cloudCover(a));
    P l = add(a, mul(q, base)), r = add(a, mul(m, base)), h = add(b, mul(m, top)), j = add(b, mul(q, top));
    panel(l, r, h, j, c);
    if (top > 0)
      tri(j, h, b, c);
    if (base > 0)
      tri(r, l, a, c);
    q = m;
  }
}
#include "field.inc"
// Turf thrives on the rolling shoulders but wears down to clay on
// the steeper slopes. Let damp ground run across the wheel track.
static float wheelGrass(float s) {
  if (route != CROWNLINE)
    return 0;
  float hollow = turnProgress((s - 4) / 10) * turnProgress((35 - s) / 7);
  float spur = turnProgress((s - 46) / 7) * turnProgress((81 - s) / 14);
  float wet = tuftField(s * .038f + 6, -4.7f);
  float broken = tuftField(s * .207f, 9 + wet);
  // Exposed ridges alternate between thin grazed turf and loose
  // aggregate. Let a strip of grass survive between two braking zones.
  float basin = tuftField(.0173f * s, .37f * wet + 19.86f);
  float sod = turnProgress(.466f + .88f * wet + .44f * broken + .47f * basin);
  return fmaxf(sod, (hollow + spur) * (.96f + .28f * broken));
}
static float width(float s) {
  return .43f + .047f * sinf(s * 1.18f) + .025f * cosf(s * 3.6f) + .11f * cosf(.38f * s);
}
// Grass recovers unevenly along the worn margins. Correlated
// patches drive the soil tint, tread width and flattened stems together.
static float regrowth(float s, int side) {
  if (bareRock())
    return 0;
  float t = s + 91 * route;
  float green = .44f + .31f * sinf(.37f * t + .9f * cosf(.71f * t)) + .21f * cosf(.16f * t + side) +
                .15f * sinf(1.9f * t + side * 2);
  if (route == CROWNLINE)
    green += (.97f - .72f * green) * wheelGrass(s);
  return fminf(1, fmaxf(0, green));
}
// The lip, channel, damp hollows and compacted strip must agree even
// between two turns. Smooth deviations accumulate over several lengths
// of the bike. Gravel along the lip breaks on a much smaller scale.
static float wheelRut(float s) {
  if (bareRock())
    return .12f * sinf(.79f * s);
  float bend = tuftField(s * .157f, 1.74f + route);
  float weave = tuftField(s * .39f + .39f * bend, 4.4f);
  return .091f * bend + .088f * weave + .025f * tuftField(.93f * s, 7.3f);
}
// The outside of a bend carries the widest band of disturbed soil.
// Cache the approach and exit of each turn at the spacing of the
// tread vertices. Stone, turf and both edges of the rut share it.
enum { LEAD_IN = 120, MAX_STATIONS = 3200 };
typedef struct {
  float left, right, load, recovery;
} Wear;
static Wear polished[MAX_STATIONS * 4];
static Wear trailWear(float s) {
  float q = fmaxf(0, fminf(MAX_STATIONS * 4 - 2, 4 * (LEAD_IN + s)));
  int i = (int)q;
  Wear a = polished[i], b = polished[i + 1];
  float t = q - i;
  return (Wear){a.left + t * (b.left - a.left), a.right + t * (b.right - a.right),
                a.load + t * (b.load - a.load), a.recovery + t * (b.recovery - a.recovery)};
}
static float margin(float s, int side) {
  float cut =
      .08f * sinf(2.17f * s + side) + .065f * cosf(6.33f * s - side) + .051f * sinf(11.13f * s + side * 2.2f);
  float tread = width(s);
  if (!bareRock()) {
    float shift = tuftField(s * .083f + .31f, route + 4.61f);
    float bruise = tuftField(.54f * s + .31f * shift, side * 3.17f);
    float breakage = tuftField(2.71f * s + .38f * bruise, side * 1.89f);
    cut = .114f * bruise + .101f * breakage + .057f * tuftField(s * 1.64f, side * 7.32f + breakage * .34f);
    tread = .427f + .17f * shift + .137f * tuftField(.241f * s, route + .84f * shift + 6.49f);
  }
  float regrow = regrowth(s, side);
  tread *= 1 - .21f * regrow;
  if (route == VERTIGO && s < 148)
    tread *= .66f + .34f * fminf(1, fmaxf(0, (s - 108) / 40));
  if (route == CROWNLINE) {
    float mat = regrow;
    float furrow = (.858f - .278f * mat) * tread + (1 - .46f * mat) * cut;
    Wear pressed = trailWear(s);
    float spill = side < 0 ? pressed.left : pressed.right;
    // Scraped turns widen abruptly. Tufts hold on inside the sheltered
    // pocket between the water channel and the piled outer shoulder.
    float line = wheelRut(s);
    float width = furrow + side * line + spill * (.81f + .38f * cut) + .071f * pressed.load;
    width -= pressed.recovery * (.49f * furrow + .73f * spill);
    return fminf(edge(route, s) * .86f, fmaxf(.117f, width));
  }
  float line = bareRock() ? .11f * sinf(.79f * s) : wheelRut(s);
  return fminf(edge(route, s) * .83f, fmaxf(.21f, tread + cut + side * line));
}
// Course stations measure progress for gates and physics. Open out the steep
// pitches in world space so the neighbouring slopes remain in view.
static float run(float s) { return courseRun(route, s); }
// Integrate horizontal distance along the heading, keeping the width of
// every cross section perpendicular to the winding centreline.
static P linePoints[MAX_STATIONS];
static float odometer[MAX_STATIONS];
static float wheelDistance(float s) {
  float q = fminf(MAX_STATIONS - 2, fmaxf(0, s + LEAD_IN));
  int i = (int)q;
  return odometer[i] + (q - i) * (odometer[i + 1] - odometer[i]);
}
// A short race can start kilometres below the summit. Use the same
// origin for the grid distance, the race clock and the fall summary.
static float firstMetre(void) {
  if (g.trap.id)
    return wheelDistance(speedTraps[g.trap.id - 1].start);
  if (g.sprint)
    return wheelDistance(sprintStart(g.route, g.sprint));
  if (g.river.active)
    return wheelDistance(g.river.open == LOWER_RIDGE ? RIDGE_START : g.river.rain ? RAIN_START : g.river.wire ? WIRE_START : 0);
  return wheelDistance(0);
}
static float duelLength(void) { return wheelDistance(raceLine(&g)) - firstMetre(); }
static float headings[MAX_STATIONS * 4];
// The renderer addresses the track by metres travelled. The tyres
// use stations. Integrate the inverse once for the water map so the
// mirrored sky, spray and resistance follow the same strip of clay.
static void surveyRain(void) {
  float start = wheelDistance(RAIN_START - 20), end = wheelDistance(RAIN_FINISH + 22);
  int i = RAIN_START - 20;
  uint8_t *p = ponds->pixels;
  for (int j = 0; j < WET_LINE; ++j) {
    float distance = start + (j + .5f) * (end - start) / WET_LINE;
    while (i < RAIN_FINISH + 22 && wheelDistance(i + 1) < distance)
      ++i;
    float a = wheelDistance(i), b = wheelDistance(i + 1);
    float s = i + (distance - a) / (b - a);
    Rut rut = rainRut(s);
    p[0] = (uint8_t)lroundf(255 * (.5f + 2 * rut.center));
    p[1] = (uint8_t)lroundf(255 * rut.depth);
    p[2] = p[3] = 255;
    p += 4;
  }
  ponds->version++;
}
static void traceCourse(void) {
  for (int i = 0; i < MAX_STATIONS * 4; i++)
    headings[i] = courseHeading(route, .25f * i - LEAD_IN);
  if (route == CROWNLINE) {
    for (int i = 0; i < MAX_STATIONS * 4; ++i) {
      float s = i * .25f - LEAD_IN;
      float yaw =
          headings[i + 14 < MAX_STATIONS * 4 ? i + 14 : MAX_STATIONS * 4 - 1] - headings[i > 7 ? i - 7 : 0];
      float scuff = tuftField(s * .106f, 5.51f);
      float grain = tuftField(s * .51f + .16f * scuff, -1.84f);
      float rain = tuftField(1.66f * s + grain * .38f, 3.86f);
      float pitch = elevation(route, s - 1) - elevation(route, s + 1);
      float load = turnProgress(.32f + .36f * scuff + .33f * grain + .09f * rain +
                                fminf(.59f, .14f * pitch + 1.41f * fabsf(yaw)));
      float turn = fminf(1, fmaxf(-1, yaw * 3.1f));
      float line = .032f + load * (.196f + .068f * rain + .056f * grain);
      float skid = .176f * turn + .052f * tuftField(s * 1.33f, -4.38f);
      // Short turf can close over both tracks in a damp fold or a
      // sheltered saddle. A skidding wheel tears it back off the bend.
      float hollow = turnProgress((s - 15) / 6) * turnProgress((37 - s) / 5);
      float spur = turnProgress((s - 47) / 6) * turnProgress((81 - s) / 12);
      float shelf = turnProgress((s - 409) / 9) * turnProgress((467 - s) / 18);
      float patch = tuftField(s * .19f, 5.15f + .44f * grain);
      float channel = tuftField(.047f * s - .35f * patch, 16.81f);
      float seam = turnProgress(.11f + .76f * channel + .293f * scuff);
      float moss = fmaxf(hollow + spur + shelf,
                         fmaxf(seam, .897f * turnProgress(1.42f * wheelGrass(s) - .42f)));
      float recovery =
          fminf(1, moss * (.93f + .46f * patch + .22f * rain)) * (1 - .62f * fabsf(turn) - .27f * load);
      polished[i] = (Wear){fmaxf(.013f, line + skid), fmaxf(.013f, line - skid), load, recovery};
    }
  }
  linePoints[LEAD_IN] = PT(0, 0, 0);
  for (int dir = -1; dir <= 1; dir += 2) {
    for (int i = LEAD_IN + dir; i >= 0 && i < MAX_STATIONS; i += dir) {
      float s = i - LEAD_IN;
      float a = courseHeading(route, s - .5f * dir);
      float d = run(s) - run(s - dir);
      float drop = elevation(route, s) - elevation(route, s - dir);
      odometer[i] = odometer[i - dir] + dir * hypotf(d, drop);
      linePoints[i] = add(linePoints[i - dir], PT(d * sinf(a), 0, -d * cosf(a)));
    }
  }
}
static P centerline(float s) {
  float t = fmaxf(0, fminf(MAX_STATIONS - 2, LEAD_IN + s));
  int i = (int)t;
  return add(mul(linePoints[i], 1 - (t - i)), mul(linePoints[i + 1], t - i));
}
static float bearing(float s) {
  float t = fmaxf(0, fminf(MAX_STATIONS * 4 - 2, 4 * (LEAD_IN + s)));
  int i = (int)t;
  return headings[i] + (t - i) * (headings[i + 1] - headings[i]);
}
static P along(float a, float d) { return PT(d * sinf(a), 0, -d * cosf(a)); }
static P lateral(float a, float d) { return PT(d * cosf(a), 0, d * sinf(a)); }
static P uphillNormal(float s, float pitch) {
  return add(along(bearing(s), sinf(pitch)), PT(0, cosf(pitch), 0));
}
static float bankAngle(float s) { return .24f * sinf(2 * (bearing(s + 4) - bearing(s - 4))); }
static float incline(float s) {
  return atan2f(elevation(route, s - 1) - elevation(route, s + 1), run(s + 1) - run(s - 1));
}
static int mountainSide(void) { return bankSide(route); }
// Keep the terrain, collision, loose grit and tyre contact on the same
// cross-section, including the extra width of an outside line.
static float shoulder(float s, int side) {
  float span = route == CROWNLINE && side < 0
                   ? (uncut ? trailEdge(route, s) : downhillEdge(route, s))
                   : edge(route, s);
  if (openSlope)
    return raceRim(s, side);
  return span;
}
static int cuts(int side) { return openSlope || (route == CROWNLINE && side < 0) ? 13 : 5; }
static float shoulderX(float s, int side, int k, float track) {
  float rim = shoulder(s, side);
  if (cuts(side) == 5)
    return side * (track + (rim - track) * k * .2f);
  float u = k / (float)cuts(side);
  return side * (track + u * (rim - track));
}
// Repeated launches take a second line through the grass. Carry that
// line into the void, so it breaks off at the lip instead of tracing
// the wall of the cut. The race gates still use the original six forks.
static float wornLine(float s) {
  if (openSlope && ridgeMeadow(s) > 0)
    return 0;
  float track = outsideLine(route, s);
  if (!uncut || route != CROWNLINE)
    return track;
  int i = crossingAt(s);
  if (i < 0)
    return track;
  const Notch *gully = &notches[i];
  float lip = takeoffs[gully->spot].lip;
  float launch = turnProgress((s - lip + 9.8f) * .124f);
  float catchLine = turnProgress((gully->end + 10.7f - s) * .098f);
  float taken = launch * catchLine;
  float fork = 1.97f + .18f * sinf(.47f * s) + .105f * sinf(.88f * s + .74f);
  if (gully->spot == 26)
    fork -= 1.29f * turnProgress((s - gully->end + 1.9f) / 4.3f);
  if (gully->spot == 18)
    fork -= .52f * turnProgress((gully->start + 2 - s) / 5);
  return track - (fork + track) * taken;
}
#include "meadowtrail.inc"
static float ravineDepth(float s) {
  if (!uncut || route != CROWNLINE)
    return 0;
  int i = crossingAt(s);
  if (i < 0)
    return 0;
  const Notch *cut = &notches[i];
  return turnProgress((s - cut->start + .89f) / 2.3f) * turnProgress((cut->end + .81f - s) / 2.6f);
}
static float branchWidth(float s) {
  return .43f - .062f * ravineDepth(s) + .068f * sinf(.76f * s) + .087f * tuftField(s * .168f, 2.65f);
}
#include "ford.inc"
static P ground(float s, float x) {
  float d = fmaxf(0, -x * mountainSide() - .8f);
  float cliff = fmaxf(0, fabsf(x) - shoulder(s, x < 0 ? -1 : 1));
  float line = x - wheelRut(s);
  float rut = .061f / (1 + 33 * line * line) + .029f / (1 + 230 * (line + .17f) * (line + .17f));
  float rough = fminf(.074f, fabsf(x) * .073f) * sinf(9 * x + 2.5f * s) * cosf(4 * x - 4.8f * s);
  if (!bareRock()) {
    float scour = tuftField(.65f * s + .53f * x, 1.79f * x + .24f * s);
    float tuft = tuftField(1.83f * s - 1.33f * x, 3.06f * x + .43f * s);
    float shoulder = turnProgress((fabsf(line) - .049f) * 2.83f);
    rough = (.013f + .101f * shoulder) * (.81f * scour + .46f * tuft);
    rut *= 1 + .22f * scour;
  }
  if (route == CROWNLINE && fabsf(line) < 1.32f) {
    Wear wear = trailWear(s);
    float out = line < 0 ? wear.left : wear.right;
    float u = fabsf(line);
    float ditch = u - .22f - .69f * out;
    float spill = u - .31f - out;
    float shelf = (1 - turnProgress((u - .06f) * 2.8f)) * wear.load;
    float cast = (1 - turnProgress((u - .78f) * 2)) * out;
    // Soil pushed sideways by a loaded rear tyre accumulates in a
    // fragile berm. Leave the centre lower and less broken.
    rough *= 1 - .55f * shelf;
    rut += .023f * shelf + .087f * cast / (1 + 124 * ditch * ditch) - .168f * cast / (1 + 81 * spill * spill);
    rut *= 1 - .48f * wear.recovery;
  }
  P p = add(centerline(s), lateral(bearing(s), x));
  float fall = d * d * (.084f + .037f * sinf(.44f * s + x) + .006f * x * x);
  if (route == CROWNLINE && x < 0) {
    // The outer tread is cut into the round shoulder, with a narrow
    // raised strip of unbroken grass between the two sets of ruts.
    float split = wornLine(s);
    float y = x - split;
    float r = d * d / (1 + .041f * d * d);
    fall = r * (.087f + .023f * sinf(.33f * s + x)) + .031f * d;
    if (split < 0) {
      float track = turnProgress(-split * 1.92f) / (1 + 7 * y * y);
      rut += (.061f + .049f / (1 + 46 * y * y)) * track;
      rough *= 1 - .43f * track;
      fall -= .13f * sinf(3.14159f * fminf(1, x / split)) * fminf(1, -split * .43f);
    }
  }
  p.y = elevation(route, s) - bankAngle(s) * x + rough - rut - 4.4f * cliff * cliff - fall -
        .013f * cosf(x * 8 + s * .3f);
  // Bench the compacted line into the hillside. The uphill verge rises
  // into the cut, while the downhill shoulder rounds off into the drop.
  p.y += bankRise(s, x * mountainSide());
  if (openSlope && ridgeMeadow(s) > 0) {
    MeadowTrail path = meadowTrail(s);
    float cross = elevation(route, s) + ridgeRise(s, x);
    float worn = x - path.line;
    float other = x - path.cut;
    // Shallow troughs widen at the merges. The disturbed soil thrown
    // towards the verge catches grazing light on the side of each rut.
    float main = (.024f + .067f * path.load) / (1 + 22 * worn * worn);
    float fork = .062f * path.press / (1 + 29 * other * other);
    float lip = fabsf(worn) - (.19f + .21f * path.load);
    float clod = .038f * path.load / (1 + 69 * lip * lip);
    cross += (.78f - 3.8f * main) * rough - fmaxf(main, fork) + clod - 4.4f * cliff * cliff;
    p.y += ridgeMeadow(s) * (cross - p.y);
  }
  return scourFord(s, p);
}
// The rider travels along the flight arc when there is no ground under
// the wheels. The cut in the hillside must never pull the camera down.
static P riderSurface(const Ride *bike) {
  P base = ground(bike->s, bike->x);
  if (bike->trail && (bike->bike.airTicks || bike->phase == FALL)) {
    float out = fmaxf(0, fabsf(bike->x) - shoulder(bike->s, bike->x < 0 ? -1 : 1));
    base.y += 4.4f * out * out;
  }
  return base;
}
static float turnProgress(float t) {
  t = fmaxf(0, fminf(1, t));
  return t * t * (3 - 2 * t);
}
#include "crown.inc"
#include "mountain.inc"
#include "city.inc"
static void turf(float s, int i, int layer) {
  int side = i < 0 ? -1 : 1;
  float track = margin(s, side);
  float x = i * track * .25f;
  if (layer == 1)
    x = shoulderX(s, side, abs(i) - 1, track);
  P a = ground(s, x);
  if (tex == TRAIL) {
    float lane = wheelRut(s);
    float branch = wornLine(s);
    float green = openSlope ? ridgeMeadow(s) : 0;
    MeadowTrail path = green > 0 ? meadowTrail(s) : (MeadowTrail){0};
    lane += green * (path.line - lane);
    float split = turnProgress(-branch * 2);
    float second = green > 0 ? lane + green * (path.cut - path.line) : branch + (1 - split) * lane;
    vertex(a, WHITE, lane, second);
    float border = fabsf(x) - track;
    float fill = regrowth(s, side);
    if (route == CROWNLINE) {
      Wear wear = trailWear(s);
      fill = fill * (1 - .61f * wear.load) + .67f * wheelGrass(s) - .42f * wear.load +
             (1.96f + 3.48f * wear.recovery) * wear.recovery;
    }
    if (green > 0) {
      // Rejoin the singletrack at its real wheel line on each end.
      float width = .242f + .347f * path.load;
      float main = fabsf(x - lane) - width;
      float fork = fabsf(x - second) - .091f - .355f * path.press;
      float load = path.load;
      if (fork < main) {
        main = fork;
        load = path.press;
      }
      border += green * (main - border);
      fill += green * (2.83f - 2.71f * load - fill);
    } else if (route == CROWNLINE && x < 0) {
      float cut = fabsf(x - branch) - branchWidth(s) * split;
      if (cut < border) {
        border = cut;
        fill *= .63f;
        if (uncut && crossingAt(s) >= 0) {
          float depth = turnProgress(-branch * .81f);
          fill = fminf(fill, .59f - .51f * depth);
        }
      }
    }
    if (atFord(s)) {
      float wet = wetStone(s, a);
      border += wet * (-.58f - border);
      // Negative cover below the worn tread range is saturated gravel.
      fill += wet * (-3.48f - fill);
    }
    trailCoord[n - 1] = (t3_vec4){x, wheelDistance(s), border, fill};
    return;
  }
  if (tex == SOIL) {
    Tint light = route == CATHEDRAL ? (Tint){1.6f, .58f, .26f} : (Tint){1.25f, 2.3f, 4.5f};
    float wear = fabsf(x - wheelRut(s));
    float sun = .93f + .07f * cosf(x * .92f + s * .47f) + .06f * sinf(s * 1.44f - x * 2.4f);
    sun *= (1.04f + .87f / (1 + 12 * wear * wear)) * (abs(i) == 4 ? .54f : 1);
    vertex(a, lit(light, sun), .45f + x * .51f + .16f * sinf(.66f * s) + .024f * s,
           wheelDistance(s) * .314f + .06f * cosf(2.07f * s + x));
    return;
  }
  float wear = .92f + .12f * sinf(.82f * s + a.y * .067f) + .08f * cosf(1.18f * a.x - a.z * .38f);
  Tint rock = route == CATHEDRAL ? (Tint){1.52f, .49f, .24f}
              : route == ICEFALL ? (Tint){1.12f, 1.98f, 3.1f}
                                 : (Tint){.81f, .88f, .92f};
  vertex(a, lit(rock, wear), 0, 1);
}
#include "pine.inc"
#include "talus.inc"
#include "limestone.inc"
static void forest(int end) {
  material(PINE);
  seed = 68115 + route;
  for (float s = 48; route < TIDEFALL && s < end; s += 32 + 49 * rnd()) {
    int side = rnd() < .5f ? 1 : -1;
    int count = 2 + (int)(rnd() * 5);
    for (int j = 0; j < count; j++) {
      int row = 3 + (int)(rnd() * 4);
      float t = s + 5 * rnd();
      if (washout(t) || edge(route, t) < 2)
        continue;
      P root = flank(t, side, row);
      pine(add(root, PT(0, -.9f, 0)), 3 + rnd() * 5, NEAR_FIR);
    }
  }
  // A small stand above the lip catches the sun at the edge of the
  // bowl. The opening between trunks frames the jump from below.
  if (route == CLOUDSPIRE) {
    const float station[] = {3.5f, 8.25f, 9, 11.75f, 36.25f, 37.5f, 57.75f, 61, 62.25f, 76, 78.5f, 79.25f};
    for (unsigned j = 0; j < sizeof station / sizeof station[0]; j++) {
      P base = flank(station[j], 1, 3 + (int)(rnd() * 3));
      pine(add(base, PT(0, -.6f, 0)), 5.4f + rnd() * 4.1f, NEAR_FIR);
    }
  }
  scree(end);
  if (route == CROWNLINE)
    limestone(end);
}
#include "park.inc"
#include "grove.inc"
#include "range.inc"
#include "headland.inc"
#include "river.inc"
#include "traffic.inc"
#include "rail.inc"
#include "course.inc"
// Build each short finish once with its feet on the sloped trail.
// The riders can still see the finish with the instruments off.
#include "streamers.inc"
static t3_object *finishGate[SPRINTS];
static void shortFinishes(void) {
  material(PLAIN);
  for (int i = 0; i < SPRINTS; ++i) {
    int s = sprintStart(route, i + 1) + SPRINT_LENGTH;
    float a = bearing(s);
    P middle = ground(s, 0), up = uphillNormal(s, incline(s));
    for (int side = -1; side <= 1; side += 2) {
      float spread = fminf(edge(route, s) - .05f, 2.32f);
      P foot = ground(s, side * spread);
      P top = add(middle, add(lateral(a, side * 3.2f), mul(up, 4.86f)));
      rod(add(foot, mul(up, -.42f)), top, .054f, .037f, 0x193442, 7);
      rod(top, add(top, mul(up, .35f)), .056f, .056f, 0xff6e18, 7);
    }
    for (int j = 0; j < 16; j++) {
      float l = (j - 8) * .4f, r = l + .4f;
      float yl = 4.72f + .14f * l * l / 10.24f, yr = 4.72f + .14f * r * r / 10.24f;
      for (int k = 0; k < 2; k++) {
        P left = add(middle, add(lateral(a, l), mul(up, yl - k * .4f)));
        P right = add(middle, add(lateral(a, r), mul(up, yr - k * .4f)));
        panel(left, right, add(right, mul(up, -.4f)), add(left, mul(up, -.4f)),
              t3_color_hex((j + k) % 2 ? 0xffffff : 0x0a1626));
      }
      P p = add(middle, add(lateral(a, l), mul(up, yl)));
      P q = add(middle, add(lateral(a, r), mul(up, yr)));
      panel(p, q, add(q, mul(up, .13f)), add(p, mul(up, .13f)), t3_color_hex(0xff6d17));
    }
    finishGate[i] = flush();
  }
  riverFinish();
}
static void ridge(int length) {
  mountainRange(length);
  bankStrip(length);
  for (int j = 0; j < 2; j++) {
    material(!bareRock() ? TRAIL : j == 0 ? SOIL : ROCK);
    for (int f = -20; f < length * 4; f++) {
      float a = f / 4.f, b = (f + 1) / 4.f;
      if (washout((a + b) * .5f))
        continue;
      P smooth = unit(add(uphillNormal(a, incline(a)), lateral(bearing(a), bankAngle(a))));
      int limit = j == 0 ? 4 : cuts(1) + 1;
      int left = j == 1 ? cuts(-1) + 1 : limit;
      for (int i = -left; i < limit; i++) {
        if (j == 1 && (i == -1 || i == 0))
          continue;
        turf(a, i, j);
        turf(a, i + 1, j);
        turf(b, i, j);
        turf(b, i, j);
        turf(a, i + 1, j);
        turf(b, i + 1, j);
        shadePatch(smooth, j == 1 ? .53f : .38f);
        if (tex == TRAIL && j == 1 && (i == -left || i == limit - 1)) {
          Tint *v = rgb + n - 6;
          Tint *edge = &vergeLight[i > 0][f + 4 * LEAD_IN];
          if (i < 0) {
            v[0] = edge[0];
            v[2] = v[3] = edge[1];
          } else {
            v[1] = v[4] = edge[0];
            v[5] = edge[1];
          }
        }
      }
    }
  }
  if (!uncut)
    gullies(length);
  material(PLAIN);
  // Keep the painted jump cues and flags in their own batches.
  // The finish banner remains visible on a HUD-free run.
  signsBegin = bandCount;
  for (int i = 45; i <= length - 60; i += 45) {
    bool end = i == length - 60;
    if (uncut && !end)
      continue;
    if (end) {
      flush();
      signsEnd = bandCount;
    }
    float span = gap(route, i / 45), lip = i - span;
    float centre = end ? 0 : gate(route, i / 45);
    float bonus = outsideGate(route, i / 45);
    if (bonus) {
      for (int side = -1; side <= 1; side += 2) {
        P p = ground(i, bonus + .76f * side);
        P up = uphillNormal(i, incline(i)), tip = add(p, mul(up, 1.62f));
        rod(add(p, PT(0, -.31f, 0)), tip, .039f, .025f, 0x13373d, 6);
        pennant(tip, up, i, side, false, true);
      }
    }
    if (span) {
      // Broken red takeoff line and bright arrows on the approach.
      for (int side = -1; side <= 1; side += 2) {
        for (int arrow = 0; arrow < 3; arrow++) {
          float s = lip - 1.1f - arrow * 1.4f;
          chevron(s, centre * (1 - .21f * arrow), side, arrow == 0);
        }
        lipPaint(lip, centre, side, 0xff2c1b);
        lipPaint(i + span, centre, side, 0x81ffba);
      }
    }
    for (int side = -1; side <= 1; side += 2) {
      // Keep the feet of both poles on the bank, even where the gate
      // extends slightly past it. Their tips show the full scoring width.
      float flag = centre + side * (end ? 4 : 1.05f);
      float root = end ? side * 2 : side * fminf(side * flag, edge(route, lip) - .05f);
      P p = ground(lip, root);
      if (end)
        p.y = elevation(route, i);
      float pitch = incline(lip);
      P up = uphillNormal(lip, pitch);
      // Keep the finish arch clear of the helmet on steep descents.
      // Its clearance is measured normal to the trail, like the fork.
      P a = add(add(p, mul(up, end ? 5.25f : 1.34f)), lateral(bearing(lip), flag - root));
      if (end)
        p.y -= 6;
      rod(add(p, PT(0, -.4f, 0)), a, .035f, .027f, 0x182438, 6);
      pennant(a, up, lip, side, span > 0, false);
      if (end && side == 1)
        for (int j = 0; j < 16; j++)
          for (int k = 0; k < 2; k++) {
            P o = add(a, add(lateral(bearing(lip), -j * .5f), PT(0, -k * .5f, 0)));
            P left = add(o, lateral(bearing(lip), -.5f));
            panel(o, left, add(left, PT(0, -.5f, 0)), add(o, PT(0, -.5f, 0)),
                  t3_color_hex((k + j) % 2 ? 0xffffff : 0x111827));
          }
    }
  }
}
#include "mist.inc"
static float wheelYaw(void) { return g.trail ? atanf(g.slide / fmaxf(9.f, g.bike.speed)) : .08f * g.slide; }
static float wheelLean(void) {
  return g.trail ? .45f * g.bankRoll - .215f * g.lean : .62f * g.bankRoll - .25f * g.lean;
}
#include "stems.inc"
#include "spray.inc"
#include "shadows.inc"
#include "cyclist.inc"
#include "controls.inc"
#include "nohands.inc"
static void pose(t3_object *body, float slope, float heading, float spin, float lean);
#include "clearance.inc"
#include "flip.inc"
#include "ghostbike.inc"
static void pose(t3_object *body, float slope, float heading, float spin, float lean) {
  t3_quat q = t3_quat_from_axis_angle(PT(0, 1, 0), heading);
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(1, 0, 0), -slope));
  q = t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 1, 0), spin * 6.2831853f));
  t3_object_set_quaternion(body, t3_quat_multiply(q, t3_quat_from_axis_angle(PT(0, 0, 1), lean)));
}
// Recycle a moving belt of grass and loose rock. World-space seeds keep
// every tussock in the same place on retries and camera switches.
enum { PATCHES = 14, METRES = 3 };
static bool showRival(void) {
  if (!demo && cw_shell_screen_now() == CW_SHELL_TITLE)
    return false;
  return !(g.trap.id || g.sprint || g.freeride || (g.phase == SELECT && mode == FREERIDE_MODE));
}
// Only upload the short stretch of trail close enough to see a tread.
static int firstTyre, wheelRows, treadBase, treadContacts, treadSignature;
static void markTrail(void) {
  treadBase = (int)floorf(wheelDistance(g.s)) - 36;
  firstTyre = showRival() ? 0 : 1;
  wheelRows = showRival() ? racers() + 1 : 2;
  TreadPoint *pixel = (TreadPoint *)ruts->pixels;
  memset(pixel, 0, RUT_WINDOW * FIELD * sizeof *pixel);
  if (g.tick > 0)
    for (int i = firstTyre; i < wheelRows; ++i) {
      float rear = wheelDistance(track[i][g.tick % TRAIL_TICKS].s) - (i == 1 ? 0 : .433f);
      readTrack(&tyreMarks[i], pixel + i * RUT_WINDOW, treadBase * RUT_RATE, rear);
    }
  // Describe the uploaded player row, including the gaps as both
  // wheels leave the ground. A replay can compare this with live play
  // independently of foliage animation and the choice of lens.
  unsigned signature = 0;
  treadContacts = 0;
  for (int k = 0; k < RUT_WINDOW; ++k) {
    TreadPoint p = pixel[RUT_WINDOW + k];
    if (!p.load)
      continue;
    ++treadContacts;
    signature = (signature * 16777619u) ^ ((unsigned)k * 8191u) ^
                ((unsigned)p.hi << 24 | p.lo << 16 | p.load << 8 | p.scrub);
  }
  treadSignature = (int)(signature & 0x7fffffff);
  ruts->version++;
  cw_surface_set(trailMaterial, "sbtread", "marks", (float[]){treadBase, wheelRows}, 2);
}
#include "contact.inc"
#include "tyre.inc"
#include "blade.inc"
#include "bank.inc"
#include "fescue.inc"
#include "sward.inc"
#include "seep.inc"
#include "rapids.inc"
#include "drops.inc"
#include "erosion.inc"
#include "shale.inc"
static t3_mesh *detail[PATCHES];
static int patchId[PATCHES];
#include "wind.inc"
#include "flowers.inc"
// A new three-metre strip usually takes 7-11 frames to reach the
// visible belt. Spread its preparation across those frames. Geometry,
// soil, film and stems enter the scene together. Slot PATCHES holds
// pending stems, so a replay seek can discard work without touching
// any live blades.
_Static_assert(SHALE_VERTS <= 99, "Reserve enough room for trail gravel");
enum { PLANT_STEPS = 4, STRIP_STEPS = PLANT_STEPS + 3 };
static struct {
  int id, step, count;
  unsigned random;
} pending;
static void cancelStrip(void) {
  memset(bend, 0, pending.count * sizeof(*bend));
  memset(bladeEdge, 0, pending.count);
  pending.step = pending.count = 0;
}
static void plant(int id, int batch) {
  int slot = PATCHES;
  int samples = bareRock() ? 1150 : openSlope ? OPEN_TUFTS : route == CROWNLINE ? TUFTS : 2020;
  // Leave room in the same strip for crushed stalks and loose gravel.
  int reserve = openSlope ? 17910 : 99;
  for (int i = batch * samples / PLANT_STEPS; i < (batch + 1) * samples / PLANT_STEPS && n < MAXV - reserve; i++) {
    float s = (id + rnd()) * METRES;
    if (washout(s))
      continue;
    int side = rnd() < .5f ? -1 : 1;
    float rim = shoulder(s, side), border = margin(s, side);
    bool gravel = i % 14 == 0 || bareRock();
    float r = rnd();
    float x = side * (gravel ? border * (.15f + 1.43f * sqrtf(r))
                             : border - .09f + (rim - border + .09f) * r * (.79f + .21f * r));
    if (fabsf(x) > rim)
      continue;
    bool meadow = openSlope && ridgeMeadow(s) > 0;
    float worn = 0;
    if (meadow) {
      x = side * rim * r;
      worn = meadowGap(meadowTrail(s), x);
      gravel = worn < .034f || (gravel && rnd() < .33f);
    } else if (route == CROWNLINE && side < 0) {
      float split = wornLine(s);
      if (split < -.26f && fabsf(x - split) < branchWidth(s) - .054f)
        gravel = true;
    }
    float alongStrip = s - id * METRES;
    Footing foot = footing(alongStrip, x);
    if (atFord(s) && wetStone(s, foot.base) > .23f + r * .67f)
      continue;
    // Young leaves grow against gravity as well as out of the soil.
    // Share the bank's upward bias on the steep outer edge of the strip.
    float bank = turnProgress((fabsf(x) - border) / fmaxf(.05f, rim - border));
    P normal = gravel ? foot.normal : unit(add(foot.normal, mul(uphillNormal(s, incline(s)), bank)));
    P forward = foot.uphill, base = foot.base;
    float clump = .83f * tuftField(2.1f * x, 1.45f * s) + .46f * tuftField(x * 4.13f + s * .61f, s * 3.28f);
    float light = .72f + .39f * rnd();
    float transmission = cloudCover(base);

    if (gravel) {
      if (!bareRock()) {
        brokenStone(foot, alongStrip, x, s, r, transmission, light);
        continue;
      }
      float size = .009f + .053f * r * rnd();
      if (rnd() < .7f)
        continue;
      // Loose chips have tilted facets, a fractured cap and an irregular
      // footprint. Expose more of the coarse aggregate at the trail edges.
      float height = size * (.34f + .58f * rnd());
      imprint(alongStrip, x, foot, size * 1.57f, height, transmission);
      float angle = 6.283185f * rnd(), aspect = .46f + .75f * rnd();
      P axis = add(mul(foot.across, cosf(angle)), mul(forward, sinf(angle)));
      P minor = cross(normal, axis);
      Tint c = t3_color_hex(route == ICEFALL ? 0xbbdced : 0xc27249);
      P peak = add(add(base, mul(normal, height)), mul(axis, size * (rnd() - .5f)));
      P ring[6];
      int count = 4 + (int)(rnd() * 3);
      for (int j = 0; j < count; j++) {
        float a = 6.283185f * (j + .32f * rnd()) / count;
        P radial = add(mul(axis, cosf(a)), mul(minor, aspect * sinf(a)));
        ring[j] = add(add(base, mul(normal, -size * .12f)), mul(radial, size * (.72f + .48f * rnd())));
      }
      for (int j = 0; j < count; j++) {
        P a = ring[j], b = ring[(j + 1) % count];
        P face = unit(cross(t3_vec3_sub(b, a), t3_vec3_sub(peak, a)));
        Tint sun = daylight(lit(c, light), face, transmission);
        vertex(a, lit(sun, .49f), 0, 0);
        vertex(b, lit(sun, .55f), 0, 0);
        vertex(peak, lit(sun, 1.25f), 0, 0);
      }
      continue;
    }
    if (clump < -.4f && rnd() < .67f)
      continue;
    float h = (.075f + .169f * rnd()) * (1 + .48f * clump) * (1 + .34f * bank);
    h *= fminf(1, .32f + 2.1f * (meadow ? worn : fabsf(x) - border + .09f));
    // Exposed hummocks dry into pale seed grass. The thin outer
    // leaves twist across the slope, while sheltered grass stays lush.
    float dry = turnProgress(.22f + .79f * tuftField(x * .71f + 3, s * .46f) + .21f * clump);
    float mat = 0;
    if (route == CROWNLINE) {
      // Cushion growth forms short, soft hummocks. Taller leaves
      // survive in the lee of these patches and against the rock.
      float ledge = tuftField(s * .37f + 2, x * .96f);
      float pad = tuftField(s * 1.61f + ledge, x * 3.6f - ledge);
      mat = turnProgress(.43f + .46f * wheelGrass(s) + ledge * .64f + pad * .31f);
      h *= 1 - mat * (.66f - .29f * bank - .13f * clump);
      dry *= (1 - .67f * mat);
    }
    float fan = 0, leanDown = 0;
    float sweep = .28f * sinf(s * 1.4f + x * 2) + .28f * clump + .39f * tuftField(x, s * .82f);
    float curl = 0;
    if (route == CROWNLINE) {
      float shelter = tuftField(.093f * s + .15f * clump, .45f * x - s * .031f);
      float trail = tuftField(.923f * s - x * .416f, .79f * x + .31f * clump);
      curl = turnProgress(.61f + .48f * trail - .32f * mat);
      // A tussock has its own axis. Neighbouring roots tend to the
      // same lee while individual leaves fan out from the crown.
      float tuft = tuftField(s * 3.34f - .91f * x, 4.96f * x + .86f * s);
      float lay = tuftValue(i, id - 733);
      fan = (1.52f * tuft + 1.17f * lay + .61f * shelter);
      leanDown = .432f * tuft + .28f * shelter + .19f * lay;
      sweep = .36f * shelter + .36f * trail + .31f * clump + .23f * lay - .09f;
      h *= 1.02f + .212f * shelter + .167f * tuft;
      if (meadow) {
        // The strokes of long grass gather in the lee of a cushion.
        // Keep their bent tips out of a recently worn wheel groove.
        float lee = turnProgress(.38f + .54f * shelter + .5f * trail + .21f * tuft);
        float verge = turnProgress((worn + .02f) / .49f);
        h *= 1 + verge * (.35f + .57f * lee);
        sweep += verge * (.39f * lee - .21f * shelter);
        leanDown -= .26f * lee;
        dry = turnProgress(dry + .18f * verge * (1 - lee));
      }
      // Do not let a long face of the bank point every blade in
      // exactly the same direction. Stems grow up through the mat.
      normal = unit(add(normal, add(PT(0, .59f + .21f * tuft, 0), mul(foot.across, .19f * lay))));
    }
    Tint top = t3_color_hex(route == NARROWS ? 0xffbb48
                            : rnd() < .09f   ? 0xf0d481
                            : clump > .1f    ? 0xa5b34f
                                             : 0x789848);
    if (route != NARROWS) {
      top.r *= .73f + .85f * dry;
      top.g *= .95f + .14f * dry;
      top.b *= 1.15f - .37f * dry;
    }
    Tint root = lit(t3_color_hex(route == NARROWS ? 0x603314 : 0x273b10), .57f + .39f * transmission);
    if (route == CROWNLINE) {
      top.r *= .92f + .31f * mat;
      top.g *= .93f + .24f * mat;
      top.b *= .97f - .34f * mat;
      root = daylight(t3_color_hex(mat > .68f ? 0x415119 : 0x263610), normal, transmission * .45f);
    }
    imprint(alongStrip, x, foot, .043f + .19f * h, h * .64f, transmission);
    base = add(base, mul(normal, -.018f + .012f * mat));
    // Broad leaves are scarce on a close-cropped ledge. Run the
    // most curved ribbons through its windward margin first.
    int ribbons = route == CROWNLINE ? 2 + (int)(rnd() * 3) : 2;
    int shoots = route == CROWNLINE ? 4 + (int)(rnd() * 3) : 4;
    GrassStem *stem = &stems[slot][stemCount[slot]++];
    *stem = (GrassStem){.first = n,
                        .s = s,
                        .x = x,
                        .h = h,
                        .normal = normal,
                        .down = mul(forward, -1),
                        .longLeaves = ribbons,
                        .shoots = shoots};
    // The plants in the wheel margin share one stem with a pressure
    // sample, so tyres flatten the entire head. The separate bank
    // mesh handles the tall spikes beyond the riding line.
    enum Blossom bloom = NONE_OPEN;
    if (route != NARROWS && n <= MAXV - BLOOM_BUDGET && normal.y > .56f) {
      float clearance = meadow ? worn : fabsf(x) - border;
      if (route == CROWNLINE && x < 0) {
        float split = wornLine(s);
        if (split < -.26f)
          clearance = fminf(clearance, fabsf(x - split) - branchWidth(s) - .05f);
      }
      bloom = flowerAt(s, x, clearance, dry, clump, tuftValue(id + 18391, i + 17));
    }
    bool awn = !bloom && h > .122f && dry > .29f && tuftValue(id, i) > .87f - .13f * dry;
    for (int j = 0; j < ribbons + shoots; j++) {
      float l = h * (.54f + .85f * rnd()), dx = rnd() - .5f;
      if (awn && !j)
        l = h * (1.52f + .5f * dry);
      if (bloom && !j) {
        l = fminf(.34f, .088f + l * 1.04f);
        dx *= .42f;
      }
      P p = add(base, add(mul(foot.across, dx * .13f), mul(forward, .09f * (rnd() - .5f))));
      P tip = add(
          p, add(mul(normal, l), add(mul(foot.across, l * (dx + sweep)), mul(forward, l * (rnd() - .5f + leanDown)))));
      P mid = add(mul(add(p, tip), .5f), mul(normal, (.19f + curl * .14f) * l));
      if (j < ribbons && curl > 0) {
        float lean = dx + sweep;
        mid = add(mid, mul(foot.across, -.153f * l * lean * curl));
        tip = add(tip, mul(normal, -.224f * l * curl));
      }
      float twist = .8f * dx + .48f * clump;
      P w = mul(add(foot.across, mul(forward, twist)), (.0024f + .0059f * rnd()) * (1 + .14f * mat));
      if (route == CROWNLINE) {
        float age = rnd();
        w = mul(w, (j < ribbons ? .65f : .42f) + age * .182f);
        if (meadow)
          w = mul(w, 1.31f + .28f * mat);
        float spread = fan + 1.51f * (rnd() - .5f);
        w = add(mul(w, cosf(spread)), mul(cross(w, normal), sinf(spread)));
      }
      if ((awn || bloom) && !j)
        w = mul(w, .44f);
      P thin = mul(w, .64f - .108f * curl);
      if (curl > 0) {
        // Older leaves twist around the midrib and turn their silvery
        // undersides towards the camera as a gust passes through.
        float twistTip = .393f * curl * (dry + dx + clump);
        thin = add(thin, mul(cross(w, normal), twistTip));
      }
      P blade = unit(add(normal, lateral(bearing(s), .65f * (dx + sweep))));
      Tint sun = leafLight(lit(top, light * (.76f + .6f * rnd())), blade, transmission);
      sun.g += .034f * transmission;
      // The longer outer leaves arch over short single-triangle blades.
      if (j >= ribbons) {
        vertex(add(p, w), root, 0, 0);
        vertex(t3_vec3_sub(p, w), root, 0, 0);
        leaf(tip, sun, l);
        leafEdges(false);
        continue;
      }
      Tint half = lit(sun, .558f + .168f * curl - .12f * mat);
      float face = route == CROWNLINE ? dot(unit(w), day.direction) * .25f : 0;
      Tint nearSide = lit(half, 1 + face), farSide = lit(half, 1 - face);
      vertex(add(p, w), root, 0, 0);
      vertex(add(p, mul(w, -1)), root, 0, 0);
      leaf(add(mid, thin), nearSide, l * .42f);
      leaf(add(mid, thin), nearSide, l * .42f);
      vertex(add(p, mul(w, -1)), root, 0, 0);
      leaf(add(mid, mul(thin, -1)), farSide, l * .42f);
      leaf(add(mid, mul(thin, -1)), farSide, l * .42f);
      leaf(add(mid, thin), nearSide, l * .42f);
      leaf(tip, sun, l);
      if (j || !(bloom || awn)) leafEdges(true);
    }
    if (bloom || awn)
      stem->stalk = dot(normal, t3_vec3_sub(xyz[stem->first + 8], base));
    if (bloom) {
      stem->blossom = bloom;
      corolla(stem, bloom, normal, forward, transmission);
    }
    if (awn) {
      // A breaking panicle catches the low sun. Keep the stem and
      // spikelets in one wind sample so they stay joined as it bends.
      unsigned saved = seed;
      P start = xyz[stem->first + 8];
      float flex = bend[stem->first + 8];
      float lean = .43f + .67f * rnd();
      P axis = unit(add(mul(normal, .79f), add(mul(foot.across, lean * sweep + .25f * (rnd() - .5f)),
                                               mul(forward, .67f * (rnd() - .5f)))));
      P u = unit(cross(axis, forward)), v = cross(axis, u);
      float open = rnd(), yaw = rnd() * 6.283185f;
      float length = (.022f + .11f * h + .032f * dry) * (.61f + .96f * rnd());
      Tint straw = blendSun(t3_color_hex(0x8a793d), t3_color_hex(route == NARROWS ? 0xf4963e : 0xd9c28a),
                            .25f + .68f * rnd());
      Tint husk = leafLight(straw, normal, transmission);
      int count = 4 + (int)(rnd() * 7);
      P tip = add(start, mul(axis, length * 1.23f));
      leaf(add(start, mul(u, .0013f)), lit(husk, .38f), flex);
      leaf(t3_vec3_sub(start, mul(u, .0013f)), lit(husk, .6f), flex);
      leaf(tip, husk, flex);
      stem->headVertices = (uint8_t)(3 + 3 * count);
      for (int k = 0; k < count; k++) {
        float f = (k + .62f * rnd()) / count;
        float angle = yaw + 2.4f * k + .39f * (rnd() - .5f);
        P ray = add(mul(u, cosf(angle)), mul(v, sinf(angle)));
        float lengthwise = length * (.165f + .247f * rnd()) * (1 - .43f * f);
        float spread = lengthwise * (.21f + open * .57f) * (1.15f - f * .61f);
        P a = add(start, mul(axis, length * f));
        P shoot = add(add(a, mul(axis, lengthwise)), mul(ray, spread));
        P shoulder = add(add(a, mul(axis, lengthwise * .67f)), mul(ray, spread * .81f + .005f));
        leaf(a, lit(husk, .52f), flex);
        leaf(shoulder, lit(husk, .67f + .41f * rnd()), flex);
        leaf(shoot, lit(husk, .97f + .27f * f), flex);
      }
      seed = saved;
    }
  }
}
static void wash(int id) {
  // Rain washes fine stone out of the rut into little fans along its edges.
  // The smallest fragments sit in the soil with darker, partially buried bases.
  int fans = 7 + (int)(rnd() * 14);
  for (int i = 0; i < fans; i++) {
    float t0 = rnd() * METRES;
    int side = rnd() < .5f ? -1 : 1;
    float fraction = .32f + .72f * rnd(), extent = .035f + .19f * rnd();
    float scale = .009f + .023f * rnd();
    Tint c = t3_color_hex(route == ICEFALL     ? 0xc9dceb
                          : route == CATHEDRAL ? 0xe09a76
                          : rnd() < .5f        ? 0xa88467
                                               : 0x715749);
    int fragments = 5 + (int)(rnd() * 26);
    bool branch = wornLine(id * METRES + t0) < -.62f && rnd() < .46f;
    for (int j = 0; j < fragments && n <= MAXV - SHALE_VERTS; j++) {
      float t = t0 + extent * (rnd() + rnd() - 1);
      float s = id * METRES + t;
      if (t < 0 || t >= METRES || washout(s))
        continue;
      float line = branch ? wornLine(s) : 0;
      float width = branch ? branchWidth(s) : margin(s, side);
      bool meadow = openSlope && ridgeMeadow(s) > 0;
      if (meadow) {
        MeadowTrail path = meadowTrail(s);
        bool high = path.press > .24f && (i % 8) < 3;
        line = high ? path.cut : path.line;
        width = .115f + .38f * (high ? path.press : path.load);
      }
      float x = line + side * width * fraction + .092f * (rnd() + rnd() - 1);
      if (fabsf(x) > shoulder(s, x < 0 ? -1 : 1))
        continue;
      Footing foot = footing(t, x);
      float r = scale * (.15f + .85f * rnd() * rnd());
      float light = cloudCover(foot.base);
      // Even the fine grit has a broken rim. A regular four-sided
      // pyramid stands out through the long lens on the shaded verge.
      float wear = 1 - turnProgress(fabsf(x - (branch || meadow ? line : wheelRut(s))) * 6.8f);
      shale(foot, t, x, r, light, lit(c, .61f + .39f * rnd()), wear);
    }
  }
  // Bent stubble on the worn margins. Each tuft starts on the actual
  // dirt triangle and lies progressively flatter towards the wheel rut.
  if (!bareRock()) {
    for (int i = 0; i < 419 && n <= MAXV - 72; ++i) {
      float t = METRES * rnd(), s = id * METRES + t;
      if (washout(s))
        continue;
      int side = rnd() < .5f ? -1 : 1;
      float green = regrowth(s, side);
      float moss = 0;
      if (route == CROWNLINE) {
        Wear wear = trailWear(s);
        moss = wear.recovery;
        green = fminf(1, green * (1 - .57f * wear.load) + .98f * moss);
      }
      float fraction = 1.14f - (.21f + .43f * green + .37f * moss) * rnd();
      if (rnd() > green + .24f || fraction < .18f)
        continue;
      float x = side * margin(s, side) * fraction;
      float groove = wheelRut(s);
      if (openSlope && ridgeMeadow(s) > 0) {
        MeadowTrail path = meadowTrail(s);
        bool high = path.press > .13f && rnd() < .46f;
        groove = high ? path.cut : path.line;
        x = groove + side * (.14f + .31f * (high ? path.press : path.load)) * fraction;
      }
      Footing foot = footing(t, x);
      float light = cloudCover(foot.base);
      float h = (.018f + .058f * rnd()) * (fraction + .39f * moss);
      float sweep = .57f * cosf(2.2f * s + x) - .52f * side;
      float shade = tuftField(.92f * s + .73f * x, 2.4f * x - 1.24f * s);
      float worn = turnProgress(1.17f - fraction + .16f * shade);
      Tint straw = t3_color_hex(route == NARROWS             ? 0xd7a452
                                : rnd() < .11f + .25f * worn ? 0xb09b60
                                : shade > .13f               ? 0x86953d
                                                             : 0x708631);
      if (route == CROWNLINE) {
        sweep = .43f * sweep + .87f * shade;
        float crease = turnProgress(1 - 4.81f * fabsf(x - groove));
        worn = fminf(1, worn + moss * crease);
        h *= 1 + moss * (.85f * shade - .42f * crease);
      }
      Tint top = daylight(lit(straw, .62f + .46f * rnd()), foot.normal, light);
      imprint(t, x, foot, .022f, h * .6f, light);
      // The blades nearest the wheel have a crease where the tyre
      // caught them. Curve each blade from a single, buried crown.
      int count = 3 + (int)(6 * rnd());
      P crown = add(foot.base, mul(foot.normal, -.003f));
      for (int j = 0; j < count; ++j) {
        float spread = rnd() - .5f, along = rnd() - .5f;
        float tall = h * (.43f + .85f * rnd()), arch = .23f + .3f * rnd();
        P base = add(crown, add(mul(foot.across, spread * (.046f + moss * .032f)),
                                mul(foot.uphill, along * (.034f + moss * .048f))));
        P slide =
            add(mul(foot.across, 1.33f * spread + sweep), mul(foot.uphill, 1.48f * along - .54f - worn));
        P mid = add(base, mul(add(mul(foot.normal, .66f - .24f * worn), mul(slide, arch)), tall));
        P tip = add(base, mul(add(mul(foot.normal, .92f - .61f * worn - .41f * rnd()), slide), tall));
        float twist = rnd() * 2.9f;
        P half =
            mul(add(mul(foot.across, cosf(twist)), mul(foot.uphill, sinf(twist))), .00074f + .00174f * rnd());
        P thin = add(mul(half, .57f), mul(cross(half, foot.normal), spread));
        Tint sun = lit(top, .64f + .5f * rnd()), baseColor = lit(sun, .18f);
        Tint left = lit(sun, .61f), right = lit(sun, .68f + .2f * spread);
        vertex(add(base, half), baseColor, 0, 0);
        vertex(t3_vec3_sub(base, half), baseColor, 0, 0);
        leaf(add(mid, thin), left, tall * .25f);
        leaf(add(mid, thin), left, tall * .25f);
        vertex(t3_vec3_sub(base, half), baseColor, 0, 0);
        leaf(t3_vec3_sub(mid, thin), right, tall * .25f);
        leaf(t3_vec3_sub(mid, thin), right, tall * .25f);
        leaf(add(mid, thin), left, tall * .25f);
        leaf(tip, sun, tall * .72f);
      }
    }
  }
}
static void advanceStrip(int id) {
  if (pending.step && id != pending.id)
    cancelStrip();
  if (pending.step == STRIP_STEPS)
    return;
  unsigned saved = seed;
  n = pending.count;
  seed = pending.random;
  if (!pending.step) {
    pending.id = id;
    stemCount[PATCHES] = 0;
    beginStrip(id);
    weatherTread(id, 0, CONTACT / 2);
  } else if (pending.step == 1) {
    weatherTread(id, CONTACT / 2, CONTACT);
    shingleShade(id);
    material(PLAIN);
    roots(id);
    undergrowth(id, false);
    seed = 0x939a6c1u ^ (unsigned)id * 0x9e3779b9u ^ route * 1753u;
  } else if (pending.step < 2 + PLANT_STEPS)
    plant(id, pending.step - 2);
  else
    wash(id);
  pending.step++;
  pending.random = seed;
  pending.count = n;
  n = 0;
  seed = saved;
}
static void patch(int id) {
  int slot = (id + PATCHES) % PATCHES;
  if (detail[slot] && patchId[slot] == id)
    return;
  // A reset, rewind or long frame can bring any strip into view.
  // Finish it immediately with the same seeds and sample order.
  while (pending.id != id || pending.step < STRIP_STEPS)
    advanceStrip(id);
  n = pending.count;
  pending.count = pending.step = 0;
  patchId[slot] = id;
  flexed[slot] = false;
  stemCount[slot] = stemCount[PATCHES];
  memcpy(stems[slot], stems[PATCHES], stemCount[slot] * sizeof(GrassStem));
  memcpy(restMeadow[slot], xyz, n * sizeof(P));
  storeMeadow(&detail[slot], MAXV);
  finishStrip(id, slot);
  seepStrip(id, slot);
  shortGrass(id, slot);
  growBank(id, slot);
}
// The next spur lies across the ravine. Its crest, folded rock walls and
// stands of firs share the same surface so they move together in parallax.
static P spur(float s, float u) {
  float z = run(s);
  float crest = -207 + 64 * cosf(.007f * z) + 35 * sinf(.017f * z) + 11 * sinf(.034f * z);
  float breadth = 35 + 13 * cosf(.029f * z) + 8 * sinf(.079f * z);
  float fluting = sinf(.18f * z + u) + .45f * sinf(.49f * z - 3 * u) + .24f * cosf(1.5f * z);
  float v = fmaxf(0, fabsf(u) - 1);
  float x = crest + breadth * fmaxf(-1, fminf(1, u)) + 4 * fluting + u * v * 1.5f;
  // On the valley side, spread the foot of the buttress into
  // lower spurs instead of ending it on a vertical face.
  float toe = fmaxf(0, -u - 1.32f);
  x -= toe * toe * (62 + 26 * sinf(z * .012f + .8f * u) + 9 * cosf(z * .045f));
  float rise = 29 * sinf(.022f * z + u * .3f) - 17 * cosf(.051f * z + .72f * u);
  float y = elevation(route, s) - 294 + rise + fluting - 13 * u * u - 94 * v * v;
  y += toe * toe * (72 + 14 * sinf(.032f * z + u) + 8 * cosf(.107f * z + u));
  return PT(x, y, centerline(s).z - 184);
}
// Map the middle column onto a footpath along the watershed. Squeeze
// the neighbouring grass columns to meet its edges without an overlay.
static float traverse(float s) {
  float z = run(s);
  return .28f + .24f * sinf(z * .047f + .67f * cosf(z * .093f)) + .13f * cosf(z * .101f);
}
// Shadow the distant watershed under the actual stands. The grid tracks
// the local slope, with one cell per course metre and 32 across the crest.
static float canopy[MAX_STATIONS][33];
static void shadeSpur(float station, float u, float size) {
  int row = (int)station + LEAD_IN;
  float column = 16 + 16 * u - .19f * size;
  for (int i = row - 5; i <= row + 5; i++) {
    if ((unsigned)i >= MAX_STATIONS)
      continue;
    for (int j = 0; j <= 32; j++) {
      float d = (i - row) * (i - row) + (j - column) * (j - column);
      canopy[i][j] = fmaxf(canopy[i][j], .62f * fmaxf(0, 1 - d / (.13f * size * size)));
    }
  }
}
static void spurPoint(float s, int j) {
  float u = j / 10.f;
  if (abs(j) < 10) {
    float offset = traverse(s);
    float half = .034f + .011f * sinf(s * .23f + sinf(.07f * s)) + .006f * cosf(.69f * s + j);
    u = j < 0   ? offset - half + (j + 1) * (1 + offset - half) / 9
        : j > 0 ? offset + half + (j - 1) * (1 - offset - half) / 9
                : offset;
  }
  P a = spur(s, u);
  P along = add(spur(s + .25f, u), mul(spur(s - .25f, u), -1));
  P across = add(spur(s, u + .05f), mul(spur(s, u - .05f), -1));
  P normal = unit(cross(across, along));
  float sun = cloudCover(a);
  float shadow = .79f + .16f * cosf(a.z * .035f + 3 * u) + .11f * sinf(a.x * .088f + a.z * .014f);
  int row = (int)s + LEAD_IN;
  if ((unsigned)row < MAX_STATIONS && fabsf(u) < 1) {
    float x = (u + 1) * 16;
    int i = (int)x;
    shadow *= 1 - (canopy[row][i] * (i + 1 - x) + canopy[row][i + 1] * (x - i));
  }
  Tint c = lit(tex == GRASS ? (Tint){1.18f, 1.19f, .68f} : (Tint){.72f, .85f, .97f}, shadow);
  c = daylight(c, normal, sun);
  if (tex == SOIL) {
    float wear = .88f + .25f * sinf(.21f * s + 1.2f * sinf(.38f * s)) + .09f * cosf(1.17f * s);
    Tint soil = j == 0 ? (Tint){2.45f, 3.18f, 2.53f} : (Tint){.82f, 1.96f, .75f};
    vertex(a, daylight(lit(soil, shadow * wear), normal, sun), .5f + j * .37f, run(s) * .08f);
    return;
  }
  c.b += .055f;
  if (tex == ROCK) {
    float ledge = .64f + .18f * cosf(.17f * a.y + .09f * a.z) + .17f * sinf(.32f * a.x + u);
    c = lit(c, ledge);
    c.g += .052f;
    c.b += .12f;
    vertex(a, c, 0, 1);
  } else
    vertex(a, c, 1, 1);
}
// The watershed is offset down the valley and sampled every two
// stations. Join its last rock edge to the foot of the main cliff
// in order along Z. Sharing each boundary edge exactly once avoids
// both T-junctions and glimpses of the distant skyline through the gulch.
static void valleyFloor(int end) {
  int k = -100, s = -20;
  P a = spur(k, 3.4f), b = section(-1, s)[RANGE_COLS - 1];
  while (k + 2 < end && spur(k + 2, 3.4f).z > b.z) {
    k += 2;
    a = spur(k, 3.4f);
  }
  material(ROCK);
  while (k + 2 <= end && s < end) {
    P c = spur(k + 2, 3.4f), d = section(-1, s + 1)[RANGE_COLS - 1];
    bool left = c.z > d.z;
    P p = left ? c : d;
    Tint shade = {.088f, .114f, .147f};
    vertex(a, shade, 0, 1);
    vertex(b, shade, 0, 1);
    vertex(p, shade, 0, 1);
    if (left) {
      k += 2;
      a = c;
    } else {
      s++;
      b = d;
    }
  }
}
static void ravine(int end) {
  valleyFloor(end);
  memset(canopy, 0, sizeof canopy);
  material(PINE);
  seed = 2403921;
  for (int s = -86; s < end; s += 12 + (int)(42 * rnd())) {
    float u = rnd() * 1.3f - .65f;
    float size = 5 + rnd() * 10;
    int count = 13 + (int)(88 * rnd());
    for (int j = 0; j < count; j++) {
      float station = s + rnd() * 16, lateral = u + .55f * (rnd() - .5f);
      if (fabsf(lateral - traverse(station)) < .11f)
        continue;
      P p = spur(station, lateral);
      float height = size * (.47f + .75f * rnd());
      shadeSpur(station, lateral, height);
      pine(add(p, PT(0, -1.4f, 0)), height, FAR_FIR);
    }
  }
  for (int k = 0; k < 3; k++) {
    material(k == 2 ? SOIL : k ? ROCK : GRASS);
    for (int s = -100; s < end; s += 2)
      for (int j = -34; j < 34; j++) {
        if ((j < -10 || j >= 10 ? 1 : j == -1 || j == 0 ? 2 : 0) != k)
          continue;
        spurPoint(s, j);
        spurPoint(s, j + 1);
        spurPoint(s + 2, j);
        spurPoint(s + 2, j);
        spurPoint(s, j + 1);
        spurPoint(s + 2, j + 1);
      }
  }
}
#include "eagle.inc"
#include "air.inc"
#include "exposure.inc"
#include "sight.inc"
#include "runout.inc"
#include "fall.inc"
static float redFlip;
static void opponent(int j) {
  Rig *rig = &rigs[j];
  t3_object *racer = rig->body;
  int id = j ? j - 1 : 0;
  const Challenger *other = g.four.active ? &g.four.rider[id] : NULL;
  const Wheels *w = other ? &other->bike : &g.guide;
  float s = g.s, t = station(id);
  racer->visible = showRival() && id < racers() && fabsf(t - s) < 100 && (!g.cup || t < length(route) + 21);
  if (!racer->visible) {
    rig->shadow->base.visible = rig->ambient->base.visible = false;
    return;
  }
  float line = lateralLine(id);
  float phase = other ? other->crank : j ? g.pack[id].crank : g.rivalCrank;
  P a = ground(t, line);
  // Load the front suspension, extend through takeoff, then absorb
  // the landing. Use one phase for the fork, legs, spin and dust.
  float air = uncut ? 4 : rivalAir(route, t);
  float arc = fmaxf(0, 1 - air * air);
  float rotation = turnProgress(.5f + .5f * air);
  float preload = turnProgress(1 - fabsf(air + 1.27f) / .27f);
  float impact = turnProgress((air - 1) * 8) * turnProgress((1.58f - air) * 2.25f);
  float fork = .052f * preload + .09f * impact - .022f * arc;
  bool summit = inBowl(&g, t);
  if (summit || wholeRidge(&g)) {
    // Push into the ramp before the lip. The fork rebounds in the
    // air, takes the first few frames of the landing, then extends.
    float push = turnProgress(1 - fabsf(t - 41.23f) / 1.26f);
    float settle = (18 - (other ? other->pump : g.river.redPump)) / 18.f;
    float load = turnProgress(settle * 4) * turnProgress((1 - settle) * 1.47f);
    fork += .081f * push - .025f * turnProgress(w->height / .73f) + .113f * load;
  }
  float slopeR = incline(t), diveR = atanf(fork / 1.232f);
  int jumpGate = (int)((t + 22.5f) / 45);
  bool spinJump = route == CROWNLINE
                      ? (jumpGate == 1 || jumpGate == 7 || jumpGate == 17 || jumpGate == 22 || jumpGate == 31)
                      : route != CLOUDSPIRE || t < 90;
  int move = g.cup ? cupMove(&g, id) : spinJump ? SPIN : WHIP;
  if (g.copycat)
    move = copyMove(route, g.attempts);
  bool upside = move == FLIP;
  spinJump = upside || move == SPIN;
  float inversion = 0;
  float rise = route == CLOUDSPIRE && spinJump ? 3.55f : 1.25f;
  if (route == CROWNLINE)
    rise = spinJump ? 2.57f : .84f + .55f * turnProgress((t - s - 1) / 5);
  if (g.cup)
    rise = upside ? 2.81f : spinJump ? 2.25f : .98f + .14f * j;
  if (g.copycat)
    rise = upside ? 2.82f : spinJump ? 2.42f : 1.87f;
  float lift = arc * rise;
  if (uncut)
    a.y += w->height;
  a = add(a, mul(uphillNormal(t, slopeR), lift - .433f * sinf(diveR)));
  t3_object_set_position(rig->front, 0, .372f + fork, -.799f);
  // Roll the bike sideways at the apex, then unwind before contact.
  // Rotate around the combined mass of the rider and frame.
  float rivalBank = -1.6f * bankAngle(t);
  float roll = arc * (.37f + .52f * sinf(3.141593f * rotation));
  float pitchR = slopeR + diveR + arc * (.27f * air - .13f);
  // On the fast lower jumps tuck the rear wheel to one side and
  // straighten out on landing, keeping the rider over the pedals.
  if (upside) {
    float u = fminf(1, fmaxf(0, .5f + .5f * air));
    inversion = u - .065f * sinf(6.2831853f * u);
    // Turn slightly across the lip while the rider looks back over
    // the downhill shoulder. Recover the bank before touching down.
    rotation = .032f * arc * (j == 2 ? -1 : 1);
    roll = .193f * arc * (j == 2 ? 1 : -1);
    pitchR -= .18f * arc * air;
  } else if (move == AIR) {
    rotation = 0;
    roll = .07f * arc;
  } else if (move == WHIP) {
    float side = route == CROWNLINE && (jumpGate & 1) ? -1 : 1;
    if (j == 2)
      side = -side;
    rotation = -(j == 3 ? .064f : .043f) * arc * side;
    roll = -(j == 2 ? .37f : .24f) * arc * side;
    if (g.copycat) {
      float sweep = turnProgress(arc);
      rotation = -.168f * sweep * side;
      roll = -.72f * sweep * side;
    }
  } else if (route == CROWNLINE && jumpGate % 3 == 1 && jumpGate > 1) {
    rotation = -rotation;
    roll = -roll;
  }
  if (uncut) {
    // Unweight the fork, then swing the rear wheel out on the side
    // away from the edge. Recover the line before the front touches.
    float age = w->span ? (float)w->airTicks / w->span : 0;
    float liftOff = turnProgress(w->airTicks / 13.f);
    float approach = turnProgress((w->span - w->airTicks) / 22.f);
    // A long flight leaves time to twist the bike flat, push the
    // front wheel down and line up both wheels before touchdown.
    float reach = turnProgress((w->span - 42) / 59.f);
    arc = turnProgress(w->height / .86f) * liftOff * approach;
    float twist = turnProgress((age - .04f) / .38f) * turnProgress((.93f - age) / .39f);
    float flick = arc * mountainSide() * (.41f + .59f * twist);
    if (arc > 0 && route == CROWNLINE && w->takeoff > 100) {
      // Choose a side before takeoff, then aim into the next bend.
      // Keep short flights low, leaving room to steer on the ground.
      float bend = bearing(w->takeoff + 7) - bearing(w->takeoff);
      float hand = bend < 0 ? -1 : 1;
      float scrub = turnProgress((fabsf(bend) - .05f) / .26f);
      flick *= hand * (.32f + .68f * reach) * (1 - .35f * scrub);
      pitchR += arc * (.04f - .15f * scrub);
    }
    // Hold a straight wheel over the Open Ridge line. The last
    // takeoff is a sprint, often with the bars almost touching.
    if (g.river.open)
      flick *= 1 - turnProgress((t - raceLine(&g) + 21) / 12);
    pitchR -= w->pitch + arc * (.17f - .29f * turnProgress((age - .47f) / .34f));
    rotation = (.087f + .126f * reach) * flick;
    roll = -(.32f + .31f * reach) * flick;
    if (summit && w->takeoff > 40 && w->takeoff < 46) {
      // Throw the rear wheel across the skyline first. Tip the
      // handlebar down, then bring the tyres back under the hips
      // well before the downslope comes up to meet the rider.
      float turn = turnProgress((age - .025f) / .185f) * turnProgress((.84f - age) / .55f);
      float table = turnProgress((age - .076f) / .192f) * turnProgress((.7f - age) / .43f);
      rotation = (.064f + .132f * turn) * arc;
      roll = -(.22f + .88f * table) * arc;
      pitchR += arc * (.22f * table - .13f * turn);
    }
    if (other) {
      // Teal scrubs the lip the other way. Amber stays lower and
      // straightens early. Leave room beside a neighbouring rider.
      float space = fabsf(gapAlong(s, t));
      for (int k = 0; k < OPPONENTS; ++k)
        if (k != id)
          space = fminf(space, fabsf(gapAlong(t, g.four.rider[k].s)));
      float style = (id == 1 ? -.75f : id == 2 ? .49f : 1) *
                    (.22f + .78f * turnProgress((space - 1.6f) / 2.34f));
      rotation *= style;
      roll *= style;
    }
    rivalBank *= turnProgress(w->speed / 9) * (1 - .6f * arc);
    if (g.duel.attempts) {
      float yaw = atan2f(other ? other->rate : g.duel.rate, fmaxf(6, w->speed));
      rotation -= yaw * (1 - arc) / 6.2831853f;
      rivalBank += (other ? other->bank : g.duel.bank) * (1 - arc);
    }
  }
  pose(racer, pitchR, -bearing(t), rotation, rivalBank + roll);
  if (arc > 0) {
    P pivot = PT(0, .94f, -.14f);
    P raised = mul(uphillNormal(t, slopeR), .94f);
    P forward = add(along(bearing(t), .14f * cosf(slopeR)), PT(0, -.14f * sinf(slopeR), 0));
    P bias = t3_vec3_sub(add(raised, forward), t3_vec3_apply_quat(pivot, racer->quaternion));
    a = add(a, mul(bias, arc));
  }
  t3_object_set_position(racer, a.x, a.y, a.z);
  if (upside && arc > 0) {
    somersault(racer, inversion, 1);
    if (!j)
      redFlip = inversion;
  }
  pedal(rig, phase, wheelDistance(t));
  relight(rig, phase, t, true, arc > 0 ? inversion : 0, uncut ? rotation : 0);
}
// Each route needs its own skyline. Saint Vertigo combines a far
// horizon with a separate view of the river. Do not retain six large
// unused panoramas behind the city and its shadow maps.
static const char *const images[PLAIN] = {"vista.png", "meadow.png",  "soil.png",   "firs.png",   "puff.png",
                                          "dawn.png",  "ember.png",   "gneiss.png", "tide.png",   "mesa.png",
                                          "frost.png", "cyclist.png", "mtb.png",    "jersey.png", "rival.png",
                                          "tidal.png", "amber.png", "alpine.ktx2", "gravel.ktx2",
                                          "fringe.ktx2", "scree.ktx2"};
static bool panoramic(int i) { return i == VISTA || i == DAWN || i == EMBER || (i >= REEF && i <= FROST); }
static const int skies[] = {DAWN, EMBER, VISTA, REEF, MESA, FROST};
static void panorama(int course) {
  for (int i = 0; i < PLAIN; ++i) {
    if (!panoramic(i))
      continue;
    bool needed = course != CROWNLINE && (i == skies[course] || (course == VERTIGO && i == DAWN));
    if (needed && CW_HANDLE_IS_NULL(surface[i]))
      surface[i] = cw_res_load(images[i], CW_RES_TEXTURE);
    else if (!needed && !CW_HANDLE_IS_NULL(surface[i])) {
      cw_res_release(surface[i]);
      surface[i] = (cw_res){0};
    }
  }
}
static void view(void) {
  int w, h;
  cw_drawable_size(&w, &h);
  if (!render) {
    render = cw_render3d_window_renderer(w, h);
    // Average subpixel blade and spoke coverage in linear colour before
    // conversion to the display. Only the HUD draws after exposure.
    t3_render_target_options options = t3_render_target_options_default();
    options.samples = canMultisampleHDR() ? 4 : 0;
    options.type = T3_HALF_FLOAT_TYPE;
    int scale = filmScale(w, h);
    options.depth_texture = t3_depth_texture_new(w * scale, h * scale, T3_FLOAT_TYPE);
    film = t3_render_target_new(w * scale, h * scale, &options);
    t3_release(options.depth_texture);
    resolve = t3_scene_new();
    screen = t3_orthographic_camera_new(-1, 1, 1, -1, 0, 2);
    t3_object_set_position((t3_object *)screen, 0, 0, 1);
    setupExposure();
    // Keep the far side of the river in depth order. The near
    // plane remains inside the arc of the grips at full lock.
    eye = t3_perspective_camera_new(69, 1920.f / 1080, .117f, 11200);
    kit = cw_res_load("ride.bin", CW_RES_BINARY);
    for (int i = 0; i < PLAIN; i++) {
      cw_res_texture_set_srgb(images[i], true);
      if (!panoramic(i))
        surface[i] = cw_res_load(images[i], CW_RES_TEXTURE);
    }
    makeLand();
    makeBlades();
    makeCanopy();
    makeSward();
    registerKit();
    makeControls();
    loadGloves();
    prepareGhost();
    prepareSeep();
    prepareRapids();
    prepareDrops();
    prepareMist();
    registerCity();
  }
  bool relightCity = g.route == CROWNLINE && builtForSunset != !!lateLight;
  if (route != g.route || uncut != g.trail || openSlope != g.river.open || relightCity) {
    if (world) {
      releaseSeep();
      releaseRapids();
      releaseDrops();
      releaseMist();
      releaseKit();
      t3_release(canopyScene);
      t3_release(world);
    }
    if (route != g.route)
      panorama(g.route);
    if (relightCity) {
      // The film outlives the district. Release its old light maps
      // before allocating a second 4096-square shadow field.
      cw_surface_set_texture(lens->materials[0], "sbfilm", "air", visor);
      cw_surface_set_texture(lens->materials[0], "sbfilm", "shadow", visor);
      freeDistrict();
      builtForSunset = !!lateLight;
    }
    cancelStrip();
    world = t3_scene_new();
    canopyScene = t3_scene_new();
    canopyCount = 0;
    world->fog = t3_fog_linear(
        ((unsigned[]){0x517484, 0xffb593, 0xadcfe1, 0x98e0e6, 0xffac78, 0xc3def9, 0x425e78})[g.route], 60,
        2480);
    parent = (t3_object *)world;
    route = g.route;
    uncut = g.trail;
    openSlope = g.river.open;
    if (route == CROWNLINE && builtForSunset)
      loadSunlight();
    day = route == CROWNLINE && builtForSunset ? evening : weather[route];
    day.direction = unit(day.direction);
    lightLand("sbtread");
    lightLand("sbcrag");
    if (route == CROWNLINE) {
      skyline();
    } else {
      material(skies[route]);
      if (route == VERTIGO)
        highPanorama();
      else if (route == CLOUDSPIRE)
        valleyMesh();
      else
        panel(PT(-4680, 2640, -2000), PT(4680, 2640, -2000), PT(4680, -2640, -2000), PT(-4680, -2640, -2000),
              WHITE);
      if (route != VERTIGO)
        sky = flush();
      // The distant projection supplies parallax, never occlusion. Its
      // nearest hills should stay behind the geometry of the ravine.
      if (route == CLOUDSPIRE) {
        sky->render_order = -1;
        ((t3_mesh *)sky)->materials[0]->depth_write = false;
      }
      sky->matrix_auto_update = route != CLOUDSPIRE;
      t3_object_set_rotation(sky, -1.04f, 0, 0);
    }
    int end = length(route) + 60;
    cityCorners = cityUnique = 0;
    staticCourse = true;
    bandCount = 0;
    traceCourse();
    if (route == CROWNLINE)
      surveyRain();
    if (route == CROWNLINE)
      locateSpring();
    traceMountain(end);
    setSun();
    lightRiders();
    castRidge(end);
    links = 0;
    memset(covers, 0, sizeof covers);
    if (route == CROWNLINE)
      makePark();
    treeLine(end);
    if (route == CROWNLINE)
      parkGrove();
    forest(end);
    if (route == CROWNLINE)
      springRocks();
    ridge(end);
    if (route == CLOUDSPIRE)
      ravine(end);
    if (route == CROWNLINE)
      metropolis(end);
    clouds(end);
    staticCourse = false;
    if (route == CROWNLINE) {
      buildRapids();
      buildDrops();
      launchEagle();
      launchFerries();
      startTraffic();
      buildExpress();
    }
    shortFinishes();
    registerPosts();
    makeAir();
    riderCount = 2;
    bike(0);
    player = bike(1);
    fitControls();
    bindGloves();
    makeGhost();
    bindSilhouettes();
    for (int i = 0; i < GRASSES; ++i)
      cw_surface_set(blades[i], bladeName[i], "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
    spray();
    memset(detail, 0, sizeof detail);
    memset(meadow, 0, sizeof meadow);
    memset(fescue, 0, sizeof fescue);
    memset(rough, 0, sizeof rough);
    memset(brush, 0, sizeof brush);
    memset(hay, 0, sizeof hay);
    cw_surface_set(sward, "sbsward", "sun", (float[]){day.direction.x, day.direction.y, day.direction.z}, 3);
    memset(seep, 0, sizeof seep);
    memset(contact, 0, sizeof contact);
  }
  if (racers() > 1 && riderCount < FIELD) {
    // The incoming meadow and the bike builder both stage vertices in
    // xyz/rgb. Restart the unfinished strip after adding the extra bikes.
    cancelStrip();
    for (int j = riderCount; j < FIELD; j++)
      bike(j);
    riderCount = FIELD;
    bindSilhouettes();
  }
  for (int j = -2; j < PATCHES - 2; j++)
    patch((int)(g.s / METRES) + j);
  advanceStrip((int)(g.s / METRES) + PATCHES - 2);
  highGrass();
  float s = g.s;
  P p = riderSurface(&g);
  bool falling = g.phase == FALL;
  float look = route == VERTIGO && s < 120 ? 5 + 7 * turnProgress((s - 75) / 45)
               : route == CROWNLINE        ? 5.5f + 3 * turnProgress((s - 39) / 13)
               : route == CLOUDSPIRE       ? 5 + 4 * turnProgress((s - 43) / 5)
                                           : 12;
  float grade = (elevation(route, s) - elevation(route, s + look)) / (run(s + look) - run(s));
  // In Trail, station speed is compressed on the long descents.
  // Use metres per second on both axes for the approach to a berm.
  float pace = fmaxf(5, g.trail ? g.bike.speed : g.speed);
  float climb = atanf(fabsf(g.bankRoll) * g.slide * mountainSide() / pace);
  float yawSlip = wheelYaw();
  float bankLean = wheelLean();
  float rise = g.trail ? fminf(g.height, .88f) : g.height;
  float pitch = fminf(1.505f, .115f + atanf(.85f * grade) + .058f * rise);
  if (route == CROWNLINE) {
    // Look up with the other rider over the first lip, then pick
    // up the landing again as the trail rolls off the edge.
    float lip = turnProgress((s - 32) / 8) * turnProgress((49 - s) / 8);
    pitch -= .21f * lip;
    pitch += .048f * (1 - turnProgress(s / 29));
    // The head stays up as the front wheel leaves the crest.
    // Take in the skyline over the river before picking up the runout.
    float crest = turnProgress((s - 42) / 10) * turnProgress((71 - s) / 16);
    pitch -= crest * (.173f + .061f * rise);
    if (g.trail) {
      // Look along the arc rather than pitching down with the grass
      // under it. The eyes move to the landing as the guide unwinds.
      float takeoff = turnProgress((s - 34) / 7) * turnProgress((53 - s) / 9);
      float separation = fmaxf(3, run(g.rival) - run(s));
      float delta = elevation(route, s) - elevation(route, g.rival) + g.height - g.guide.height;
      float gaze = atan2f(delta + .35f, separation);
      // Look down the runout once abreast. Never pull the viewpoint
      // back towards the red jersey after a pass.
      float chase = g.duel.attempts ? turnProgress((run(g.rival) - run(s) - .75f) / 3.05f) : 1;
      takeoff *= chase;
      pitch += .58f * takeoff * (gaze + .098f - pitch);
      if (s > 94) {
        // Pitch the head toward the guide as the lip comes into view.
        // In flight the eye follows the bike, independent of the dip
        // underneath it. Shift sight to the runout on descent.
        float u = turnProgress((s - 94) / 10);
        float loft = turnProgress(g.guide.height / 1.6f);
        float horizon = atanf((grade + g.height / (run(s + look) - run(s))) * .85f) + .112f;
        float early = 1 - turnProgress((g.bike.airTicks - 12) / 28.f);
        float focus = g.trap.id ? 0 : chase * (.35f + loft * early * .27f);
        float target = horizon + focus * fminf(.61f, fmaxf(-.61f, gaze + .083f - horizon));
        pitch += u * (target - pitch);
      }
    }
  }
  if (route == VERTIGO) {
    float reveal = turnProgress((s - 29) / 9) * turnProgress((53 - s) / 11);
    pitch -= reveal * .085f;
  }
  if (route == CLOUDSPIRE) {
    float lip = turnProgress((s - 30) / 7) * turnProgress((47 - s) / 7);
    pitch -= lip * .14f;
    // Let the head lag the fork over the first crest. Follow the broad
    // slope through the transition, keeping the landing in sight.
    if (s > 32 && s < 54) {
      float weight = turnProgress((s - 32) / 8) * turnProgress((54 - s) / 9);
      float broad =
          (elevation(route, s - 4) - elevation(route, s + look + 2)) / (run(s + look + 2) - run(s - 4));
      pitch += weight * (.56f * (atanf(.85f * broad) - atanf(.85f * grade)) - .061f);
    }
  }
  float angle = bearing(s);
  float facing = .35f * angle + .65f * bearing(s + 6) + .035f * g.lean;
  P eyePos = add(p, along(angle, .84f * sinf(pitch)));
  // A small weight shift in the helmet and an arc around the bike
  // from outside it. Blend both to the normal riding lens at launch.
  float settle = gridTicks && !replay ? 1 - turnProgress(g.tick / 36.f) : 0;
  float idle = mountainSeconds();
  float sway = settle * (.69f * sinf(idle * .736f) + .31f * sinf(idle * .391f));
  float breath = settle * sinf(idle * 1.711f);
  float bank = headBank(s) * (cameraMode == HELMET ? 1 : .42f);
  if (cameraMode == HELMET) {
    float hips = g.phase == RACING ? .058f * tanhf(.44f * g.slide) + .033f * g.lean : 0;
    hips += g.shoulders.across.shift;
    eyePos = add(eyePos, lateral(angle, -.94f * bank + hips + .063f * sway));
    eyePos = add(eyePos, along(angle, g.shoulders.forward.shift * cosf(pitch)));
    facing += .025f * sway;
    pitch += .009f * breath + .216f * g.tap.pitch;
    bank -= .011f * sway;
  }
  float x = eyePos.x, z = eyePos.z;
  float y = p.y + 1.62f + .43f * grade + g.height;
  if (cameraMode == HELMET)
    y += .023f * breath - g.shoulders.down.shift - g.shoulders.forward.shift * sinf(pitch);
  pitch += .39f * g.compression - .36f * climb;
  y -= .43f * g.compression + .22f * g.tuck;
  bool observing = g.scope && g.phase == RACING && !replay && !resultView;
  player->visible = falling || (cameraMode != HELMET && !observing);
  // Keep casting the bike shadow in helmet view, even with the mesh hidden.
  {
    float wheel = wheelDistance(s) + (falling ? fallTravel() : 0);
    pedal(&rigs[1], g.crank, wheel);
    t3_object_set_rotation(rigs[1].rear, (g.lockedDistance - wheel) / .372f, 0, 0);
    float slope = incline(s);
    // Pitch the sprung frame around the rear contact patch. Counter the
    // rotation at the front hub to keep its tyre on the trail.
    float diveAngle = atanf(g.compression / 1.232f);
    float jump = (g.trail ? 0 : g.height * 1.65f) - .433f * sinf(diveAngle);
    t3_object_set_position(rigs[1].front, 0, .372f + g.compression, -.799f);
    float spin = g.spin * turnProgress((g.tick - g.spinStart) / 21.f);
    P bikePos = add(p, along(angle, jump * sinf(slope)));
    float px = bikePos.x;
    float py = p.y + jump * cosf(slope) + (g.trail ? g.height : 0);
    float pz = bikePos.z;
    t3_object_set_position(player, px, py, pz);
    float liftAngle = g.trail ? g.bike.pitch : .16f * g.height * 1.65f;
    pose(player, slope - climb + diveAngle - liftAngle, -angle - yawSlip, spin,
         bankLean - bankAngle(s) + .4f * sinf(spin * 3.141593f));
    if (g.tap.pitch > 0) {
      // Pivot the bike around the rider, keeping the centre of mass
      // on the arc the two wheels would follow with the brake off.
      P pivot = PT(0, .92f, -.176f);
      P axis = t3_vec3_apply_quat(pivot, player->quaternion);
      t3_quat tip = t3_quat_from_axis_angle(PT(1, 0, 0), -g.tap.pitch);
      t3_object_set_quaternion(player, t3_quat_multiply(player->quaternion, tip));
      P delta = difference(axis, t3_vec3_apply_quat(pivot, player->quaternion));
      px += delta.x;
      py += delta.y;
      pz += delta.z;
      t3_object_set_position(player, px, py, pz);
    }
    if (g.drift) {
      // Yaw in the slope plane before leaning. Rotating around the
      // leaned seat tube would lever the back tyre off the ground.
      P pivot = PT(0, g.compression, -.799f);
      P axis = t3_vec3_apply_quat(pivot, player->quaternion);
      pose(player, slope - climb + diveAngle, -angle - yawSlip, -.61f * g.drift / 6.2831853f,
           bankLean - bankAngle(s));
      P delta = difference(axis, t3_vec3_apply_quat(pivot, player->quaternion));
      t3_object_set_position(player, px + delta.x, py + delta.y, pz + delta.z);
    }
    if (g.kick) {
      // Rotate about the rider's centre of mass, keeping the flight path
      // continuous. The bank flattens before tyre contact.
      P pivot = PT(0, .91f, -.17f);
      P axis = t3_vec3_apply_quat(pivot, player->quaternion);
      t3_quat yaw = t3_quat_from_axis_angle(PT(0, 1, 0), 1.29f * g.kick);
      float turn = turnProgress(g.height / .51f) * g.kick;
      t3_quat roll = t3_quat_from_axis_angle(PT(0, 0, 1), -.83f * turn);
      t3_object_set_quaternion(player, t3_quat_multiply(player->quaternion, t3_quat_multiply(yaw, roll)));
      P correction = difference(axis, t3_vec3_apply_quat(pivot, player->quaternion));
      t3_object_set_position(player, px + correction.x, py + correction.y, pz + correction.z);
    }
    // Solve before lifting the bars. Rotation about the rear axle
    // keeps its entire tyre circle in the same plane during a manual.
    settleTyres(player, s);
    if (g.frontLift > 0) {
      P rear = PT(0, .372f, .433f);
      P axle = t3_vec3_apply_quat(rear, player->quaternion);
      t3_quat pitchUp = t3_quat_from_axis_angle(PT(1, 0, 0), .66f * g.frontLift);
      t3_object_set_quaternion(player, t3_quat_multiply(player->quaternion, pitchUp));
      P delta = difference(axle, t3_vec3_apply_quat(rear, player->quaternion));
      P seat = add(player->position, delta);
      t3_object_set_position(player, seat.x, seat.y, seat.z);
    }
    if (g.flip)
      somersault(player, riderTurn(&g), g.spot);
    if (falling)
      loseGrip();
    else if (player->visible) {
      bool close = cameraMode == SHOULDER;
      float back = close ? 2.74f : 4.45f, above = close ? 1.96f : 2.94f;
      float offset = (close ? -.84f * mountainSide() : 0) - .87f * g.bankRoll;
      offset += (close ? .59f : 1.13f) * sway;
      back += .29f * settle * sinf(idle * .653f);
      above += .174f * settle * sinf(idle * .467f);
      // Ease out over the drop to show the front axle rising in profile.
      float reveal = turnProgress(g.frontLift / .84f);
      offset -= (close ? 1.68f : 2.1f) * reveal * mountainSide();
      above -= .44f * reveal + .31f * g.tuck;
      if (g.trail) {
        float flight = airborneOrbit();
        float slide = flight * mountainSide();
        reveal += .64f * flight;
        offset -= (close ? 1.65f : 2.57f) * slide;
        back += .87f * flight;
        above -= .40f * flight;
      }
      offset -= .72f * g.drift;
      back += .33f * fabsf(g.drift);
      // A passing helmet can reach the shoulder lens from behind.
      // Lift in the slope plane before the pass. Measure along the
      // tyre track so a steep pitch leaves as much room as a flat one.
      float lift = 0;
      if (g.cup && !g.fallTicks) {
        for (int i = 0; i < OPPONENTS; ++i) {
          float behind = wheelDistance(s) - wheelDistance(g.pack[i].s);
          float passage = turnProgress((behind + 4.6f) / 6.1f) * turnProgress((12.3f - behind) / 7.1f);
          lift = fmaxf(lift, passage * (close ? 1.22f : .47f));
        }
      }
      if (g.trail && g.duel.attempts) {
        // Keep the lens on our side of the pass, including when the
        // other rider jumps over a dip and drops back in from above.
        float behind = wheelDistance(s) - wheelDistance(g.rival);
        float passage = turnProgress((behind + 4.2f) / 4.35f) * turnProgress((14 - behind) / 7);
        float away = tanhf((g.x - g.duel.line) * 1.13f);
        offset += passage * ((close ? .83f : 1.27f) * away - offset);
        reveal *= 1 - passage;
        lift = passage * (close ? .49f : .68f);
        if (g.river.open) {
          float pair = pairView();
          offset += pair * (.39f * mountainSide() - offset);
          reveal *= 1 - pair;
          lift += .26f * pair;
        }
      }
      float aim = atanf((above + lift - .99f) / back) - atanf((above - .99f) / back);
      above += lift;
      bool intro = cw_shell_screen_now() == CW_SHELL_TITLE && !demo;
      if (intro) {
        // Slide in from the valley, leaving the menu clear of the bike.
        float ease = turnProgress(coverTicks / 360.f);
        back = 3.24f - .94f * ease;
        above = 2.04f - .46f * ease;
        offset = mountainSide() * (-2.33f + .63f * ease);
      }
      eyePos = add(bikePos, lateral(angle, offset));
      eyePos = add(eyePos, along(angle, above * sinf(slope) - back * cosf(slope)));
      x = eyePos.x;
      z = eyePos.z;
      y = py + back * sinf(slope) + above * cosf(slope);
      // Leave both wheels in shot at full extension, including a spin.
      float sight = slope + (close ? .127f : .154f) + .047f * rise;
      facing = angle + .16f * (bearing(s + 6) - angle) - offset * .16f;
      facing += mountainSide() * reveal * (close ? .28f : .105f);
      if (intro)
        facing = angle + .075f * mountainSide();
      pitch = sight + (intro ? 0 : .84f * aim);
    }
  }
  float zoom = observing                           ? viewPower(g.scope)
               : falling                           ? fallZoom()
               : resultView                        ? finishZoom()
               : replay && replayShot == TELEPHOTO ? 1.58f
               : flipView()                        ? 1.43f
                                                   : 1;
  if ((g.trap.id || g.river.rain || g.river.open) && !falling && !resultView && !replay && g.phase == RACING)
    zoom -= (cameraMode == HELMET ? .075f : .045f) * turnProgress((g.bike.speed - 22) / 24.f);
  if (!demo && showcase < 0 && cw_shell_screen_now() == CW_SHELL_TITLE) {
    // Track the rider's hips rather than the ground over the drop. Start
    // beside the bike and follow the rear wheel through the whip. The
    // subject holds the right third even as the lens turns down the face.
    float lift = turnProgress(coverTicks / 98.f);
    float land = turnProgress((coverTicks - 148) / 156.f);
    zoom = 1.21f + .15f * lift - .2f * land;
    pitch = .17f - .044f * lift + .708f * land;
    facing = angle - .947f - .271f * lift + 1.257f * land;
    float distance = zoom * (2.78f - .19f * lift + .04f * land);
    P focus = add(player->position, t3_vec3_apply_quat(PT(0, .86f, -.08f), player->quaternion));
    P axis = add(along(facing, cosf(pitch)), PT(0, -sinf(pitch), 0));
    P towards = add(axis, lateral(facing, (.545f - .064f * lift + .021f * land) / zoom));
    P lens = add(focus, mul(towards, -distance));
    x = lens.x;
    y = lens.y;
    z = lens.z;
    bank = 0;
  } else if (falling) {
    P lens = fallCamera(&facing, &pitch);
    x = lens.x;
    y = lens.y;
    z = lens.z;
    bank = 0;
  } else if (resultView) {
    bank = 0;
    P lens =
        finishShot == PHOTO ? photoCamera(&facing, &pitch, &bank) : finishCamera(s, angle, &facing, &pitch);
    x = lens.x;
    y = lens.y;
    z = lens.z;
  } else if (flipView()) {
    P lens = flipCamera(s, angle, &facing, &pitch);
    x = lens.x;
    y = lens.y;
    z = lens.z;
    bank = 0;
  } else if (replay) {
    // Orbit in the plane of the grade. Raise the lens as it crosses
    // the uphill bank and sight the waist, even in a spin or whip.
    float inclineAngle = incline(s);
    P normal = uphillNormal(s, inclineAngle);
    P target = g.flip ? flipCentre(player) : add(player->position, mul(normal, .94f));
    P back = add(along(angle, -cosf(inclineAngle)), PT(0, sinf(inclineAngle), 0));
    P arm = add(mul(back, cosf(orbitYaw)), lateral(angle, sinf(orbitYaw)));
    float uphill = fmaxf(0, mountainSide() * sinf(orbitYaw));
    P lens = add(target, mul(add(arm, mul(normal, .16f + .55f * uphill * uphill)), orbitRange));
    if (replayShot == TRACKSIDE) {
      // The lens stays on the valley side even as the hillside bends.
      // Ease out into an establishing shot outside the selected jump,
      // then follow the waist through the pass with a level horizon.
      lens = tracksideEye;
      float reach = 10.7f;
      P delta = difference(target, lens);
      float distance = sqrtf(dot(delta, delta));
      float far = fmaxf(0, distance - reach);
      float height = tracksideFrame + .095f * far;
      zoom = fminf(16, fmaxf(.84f, 1.37456f * distance / height));
      float lead = fminf(1.02f, .121f * height);
      target = add(target, along(angle, lead * cosf(inclineAngle)));
      target.y -= lead * sinf(inclineAngle);
    }
    x = lens.x;
    y = lens.y;
    z = lens.z;
    P ray = difference(target, lens);
    facing = atan2f(ray.x, -ray.z);
    pitch = atan2f(-ray.y, hypotf(ray.x, ray.z));
    bank = 0;
  }
  // The left rider would sit beneath the race instructions. Look
  // slightly towards the valley until the rolling start takes over.
  if (g.four.active && settle && !resultView && !observing && !falling)
    facing -= (cameraMode == HELMET ? .304f : .11f) * settle;
  // The binoculars hide the grips, leaving room to move the near
  // plane out. Keep extra precision on GL as well as WebGPU.
  float nearClip = observing ? .713f : .117f;
  if (eye->zoom != zoom || eye->near != nearClip) {
    eye->near = nearClip;
    eye->zoom = zoom;
    t3_camera_update_projection_matrix(eye);
  }
  if (observing) {
    facing = angle + g.pan;
    pitch = g.tilt;
    x = p.x;
    y = p.y + 1.82f;
    z = p.z;
    bank = 0;
  }
  bool spinning = helmetLocked() && g.flip;
  bool glance = !observing && !spinning && g.phase == RACING && !replay && !flipView() && !resultView &&
                (g.lookX || g.lookY);
  if (glance && cameraMode != HELMET) {
    P lens = lookAcross(PT(x, y, z), s, angle, &facing, &pitch);
    x = lens.x;
    y = lens.y;
    z = lens.z;
    bank *= 1 - turnProgress(fabsf(g.lookX));
  }
  t3_object_set_position(eye, x, y, z);
  redFlip = 0;
  for (int j = 0; j < riderCount; j++)
    if (j != 1)
      opponent(j);
  animateGloves(g.hands.reach);
  relight(&rigs[1], g.crank, s, !g.fallTicks, g.flip ? flipTurn(g.tick - g.flipStart, g.flip) : 0, 0);
  rideGhost();
  if (!bareRock()) {
    float swing = yawSlip + .61f * g.drift;
    float dx = sinf(swing), ds = cosf(swing), reach = .799f;
    float tx = g.x + .799f * (sinf(yawSlip) - dx);
    float ts = wheelDistance(g.s) + .799f * (cosf(yawSlip) - ds);
    if (frontTouch.supported && rearTouch.supported) {
      float u = frontTouch.across - rearTouch.across;
      float v = frontTouch.road - rearTouch.road;
      float span = sqrtf(u * u + v * v);
      if (span > .01f) {
        dx = u / span;
        ds = v / span;
        reach = span - .433f;
        tx = rearTouch.across + dx * .433f;
        ts = rearTouch.road + ds * .433f;
      }
    }
    float load = g.fallTicks ? 0 : 1 - turnProgress(g.height / .31f);
    cw_surface_set(trailMaterial, "sbtread", "contact",
                   (float[]){tx, ts, load, 1 - turnProgress(g.frontLift / .24f)}, 4);
    cw_surface_set(trailMaterial, "sbtread", "roll", (float[]){dx, ds, reach, 0}, 4);
  }
  markTrail();
  flattenGrass();
  shadeMeadow();
  float wetStart = wheelDistance(RAIN_START - 20);
  float span = wheelDistance(RAIN_FINISH + 22) - wetStart;
  float wet = g.river.rain;
  if (route == CROWNLINE)
    for (int i = 0; i < SCUD; ++i)
      showers[i]->visible = g.river.rain;
  for (int i = 0; i < GRASSES; ++i)
    cw_surface_set_float(blades[i], bladeName[i], "moisture", wet);
  cw_surface_set_float(sward, "sbsward", "moisture", wet);
  cw_surface_set_float(trailMaterial, "sbtread", "moisture", wet);
  cw_surface_set_float(cragMaterial, "sbcrag", "moisture", wet);
  if (parkMaterial)
    cw_surface_set_float(parkMaterial, "sbcrown", "moisture", wet);
  cw_surface_set(trailMaterial, "sbtread", "runoff",
                 (float[]){wetStart, span > 0 ? 1 / span : 0, wet ? wheelDistance(g.rival) : 0}, 3);
  // The stationary long lens uses the range channel for close focus.
  float focus = observing && g.scope > 1 ? 1 : 0;
  for (int i = 0; i < GRASSES; ++i)
    cw_surface_set_float(blades[i], bladeName[i], "focus", focus);
  cw_surface_set_float(sward, "sbsward", "focus", focus);
  cw_surface_set_float(trailMaterial, "sbtread", "focus", focus);
  cw_surface_set_float(cragMaterial, "sbcrag", "focus", focus);
  if (parkMaterial)
    cw_surface_set_float(parkMaterial, "sbcrown", "focus", focus);
  cw_surface_set_float(lens->materials[0], "sbfilm", "aperture", focus * (g.scope == 3 ? 15 : 4.5f));
  for (int i = 0; i < PATCHES; ++i)
    skyReflection(i, fabsf(s - (patchId[i] + .5f) * METRES));
  for (int i = 0; i < SPRINTS; ++i)
    finishGate[i]->visible = g.sprint == i + 1;
  timeRiver();
  for (unsigned i = 0; i < bandCount; i++) {
    Band *band = &bands[i];
    band->mesh->visible = !(hideDisplay && i >= signsBegin && i < signsEnd) && band->highest > y - 2450 &&
                          band->lowest < y + 380;
  }
  float descent = fminf(1, elevation(route, s) / elevation(route, length(route)));
  if (glance && cameraMode == HELMET) {
    // Mount the controls to the bike before the rider leans out to
    // look over a shoulder. Turning the head never moves the fork.
    P stem = add(along(facing, cosf(pitch)), PT(0, -sinf(pitch), 0));
    t3_object_look_at(eye, x + stem.x, y + stem.y, z + stem.z);
    t3_object_set_quaternion(
        eye, t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), bank)));
    cockpit(angle, facing, pitch, incline(s));
    float side = turnProgress(fabsf(g.lookX));
    float down = turnProgress(g.lookY);
    P lean = add(lateral(facing, .20f * g.lookX), along(facing, .092f * side + .075f * down));
    x += lean.x;
    y += .13f * side + .079f * down;
    z += lean.z;
    t3_object_set_position(eye, x, y, z);
    facing += 1.38f * g.lookX;
    float vertical = g.lookY * .48f;
    pitch = fminf(1.48f, fmaxf(-.89f, pitch + vertical - .21f * turnProgress(fabsf(g.lookX)) * pitch));
    bank *= 1 - turnProgress(fabsf(g.lookX));
  }
  P forward = add(along(facing, cosf(pitch)), PT(0, -sinf(pitch), 0));
  t3_object_look_at(eye, x + forward.x, y + forward.y, z + forward.z);
  if (route == CROWNLINE) {
    riverTraffic();
    motorTraffic();
    expressTraffic();
    t3_object_set_position(sky, x, y, z);
  } else {
    if (route != CLOUDSPIRE)
      t3_object_set_quaternion(sky, eye->base.quaternion);
    P level = lateral(facing, 1);
    vista(PT(x, y, z), level, cross(level, forward), pitch, facing, bank, descent);
  }
  t3_object_set_quaternion(
      eye, t3_quat_multiply(eye->base.quaternion, t3_quat_from_axis_angle(PT(0, 0, 1), bank)));
  if (spinning) {
    // Rotate around the rider's hips at the true centre of flight,
    // rather than rolling the picture around its centre. Keep the
    // local horizon as a quaternion through the two verticals.
    P pivot = flipCentre(player);
    P offset = difference(PT(x, y, z), pivot);
    float arc = sinf(3.141593f * flipTurn(g.tick - g.flipStart, g.flip));
    P head = add(pivot, t3_vec3_apply_quat(mul(offset, 1 - .24f * arc * arc), pilotTurn));
    x = head.x;
    y = head.y;
    z = head.z;
    t3_object_set_position(eye, x, y, z);
    t3_object_set_quaternion(eye, t3_quat_multiply(pilotTurn, eye->base.quaternion));
    forward = t3_vec3_apply_quat(PT(0, 0, -1), eye->base.quaternion);
    t3_object_set_position(sky, x, y, z);
  }
  controls->visible = helmetWheel->visible = !observing && !falling && cameraMode == HELMET;
  if (helmetWheel->visible && !glance)
    cockpit(angle, facing, pitch, incline(s));
  P right = t3_vec3_apply_quat(PT(1, 0, 0), eye->base.quaternion);
  P up = cross(right, forward);
  headVertical = up.y;
  if (route == CROWNLINE) {
    moveRapids();
    moveDrops(right,up);
    moveCrowd(s);
    overflight();
    moveDivide(PT(x, y, z), forward, right, up);
  }
  scatter(right, up);
  lightAir(PT(x, y, z), forward, right, up);
  t3_renderer_reset_bindings(render);
  t3_renderer_set_size(render, w, h);
  cw_render3d_window_target(render);
  sunlightPass();
  canopyPass();
  int filmSize = filmScale(w, h);
  t3_render_target_set_size(film, w * filmSize, h * filmSize);
  t3_renderer_set_render_target(render, film);
  t3_renderer_render(render, world, eye);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
  cw_render3d_window_target(render);
  wetLens(helmetWheel->visible && !resultView, forward, right, up);
  exposeTrail(forward, right, up, angle);
  t3_renderer_render(render, resolve, screen);
}
static void shutdownGame(void *u) {
  (void)u;
  if (world) {
    releaseSeep();
    releaseRapids();
    releaseDrops();
    releaseMist();
    releaseKit();
    t3_release(canopyScene);
    t3_release(world);
  }
  if (eye)
    t3_release(eye);
  if (render) {
    cw_free(rimLight);
    rimLight = NULL;
    freeDistrict();
    if (beamMap) {
      cw_res_release(sunlight);
      beamMap = NULL;
    }
    releaseGhost();
    for (int i = 0; i < GRASSES; ++i) {
      cw_surface_remove(blades[i], bladeName[i]);
      t3_release(blades[i]);
    }
    cw_surface_remove(sward, "sbsward");
    t3_release(sward);
    cw_surface_remove(trailMaterial, "sbtread");
    t3_release(trailMaterial);
    cw_surface_remove(cragMaterial, "sbcrag");
    t3_release(cragMaterial);
    if (parkMaterial) {
      cw_surface_remove(parkMaterial, "sbcrown");
      t3_release(parkMaterial);
      t3_release(walkways);
    }
    cw_surface_remove(controlsMaterial, "sbpilot");
    t3_release(controlsMaterial);
    t3_release(controlsGeometry);
    t3_release(ponds);
    t3_release(ruts);
    t3_release(soilNoise);
    releaseCanopy();
    for (int i = 0; i < PLAIN; i++)
      cw_res_release(surface[i]);
    cw_surface_remove(lens->materials[0], "sbfilm");
    t3_release(visor);
    visor = NULL;
    t3_release(resolve);
    t3_release(screen);
    t3_release(film);
    t3_release(poses);
    t3_release(sunLens);
    t3_release(enamel);
    cw_free(gloveFrames);
    cw_res_release(kit);
    cw_shading_forget(render);
    t3_renderer_destroy(render);
  }
}
