// Rounded fenders follow the wheel openings. The roof line, glass,
// wheelbase and nose profiles change for each car on the road.
static t3_object *wheel[CARS][4];
static void trafficGeometry(t3_geometry *geo) {
  static P normals[MAXV], flat[MAXV];
  static t3_vec4 paint[MAXV];
  static int next[MAXV], table[8192];
  memset(table, -1, sizeof table);
  for (int i = 0; i < n; i += 3) {
    P edge = cross(t3_vec3_sub(xyz[i + 1], xyz[i]), t3_vec3_sub(xyz[i + 2], xyz[i]));
    P N = dot(edge, edge) < 1.e-13f ? PT(0, 1, 0) : unit(edge);
    for (int j = i; j < i + 3; j++) {
      flat[j] = N;
      unsigned cell = ((unsigned)(int)(xyz[j].x * 1000) * 824723u ^ (unsigned)(int)(xyz[j].y * 1000) * 9811u ^
                       (unsigned)(int)(xyz[j].z * 1000) * 797u) &
                      8191;
      next[j] = table[cell];
      table[cell] = j;
      paint[j] = (t3_vec4){rgb[j].r, rgb[j].g, rgb[j].b, uv[j].x};
    }
  }
  for (int i = 0; i < n; i++) {
    unsigned cell = ((unsigned)(int)(xyz[i].x * 1000) * 824723u ^ (unsigned)(int)(xyz[i].y * 1000) * 9811u ^
                     (unsigned)(int)(xyz[i].z * 1000) * 797u) &
                    8191;
    P N = PT(0, 0, 0);
    for (int j = table[cell]; j >= 0; j = next[j]) {
      P diff = t3_vec3_sub(xyz[i], xyz[j]);
      float crease = uv[i].x == 0 ? .653f : .779f;
      if (uv[i].x == uv[j].x && dot(diff, diff) < 1.e-8f && dot(flat[i], flat[j]) > crease)
        N = add(N, flat[j]);
    }
    // Each half is submitted separately. Match the normal along the
    // centre seam on the bonnet, deck lid and folded bumper.
    if (uv[i].x == 0 && fabsf(xyz[i].x) < .00001f && N.y * N.y + N.z * N.z > .01f)
      N.x = 0;
    normals[i] = unit(N);
  }
  named(geo, "finish", paint, n, 4);
  named(geo, "slope", normals, n, 3);
}
typedef struct {
  unsigned paint;
  float height, cabin, nose, base, flare;
  int style;
} Car;
static const Car fleet[CARS] = {
    {0xa91c18, 1.345f, -1.07f, .39f, 1.315f, .091f, 0}, {0xf1d9ae, 1.611f, -1.645f, .738f, 1.421f, .127f, 1},
    {0x166269, 1.372f, -.94f, .418f, 1.346f, .074f, 2}, {0x593839, 1.47f, -1.238f, .612f, 1.277f, .121f, 3},
    {0xb57921, 1.432f, -1.56f, .43f, 1.344f, .096f, 1}, {0x1d314e, 1.404f, -1.07f, .512f, 1.353f, .072f, 2},
    {0x7597a9, 1.342f, -.93f, .31f, 1.284f, .081f, 0},
};
enum { METALLIC, GLASS, TYRE, CHROME, LAMP, LINING, SIDEWALL };
#include "cabin.inc"
enum { LIP = 10, RIBS = 17 };
static void coach(const Car *car, int side, float z, P *ring) {
  float width = ease((fabsf(z) - 1.654f) / .534f);
  float arch = fabsf(z) - car->base;
  float flare = expf(-8.34f * arch * arch);
  float w = .855f + .067f * flare - width * car->flare;
  float h = .833f + .056f * flare - .127f * ease((z - 1.1f) / 1.f) + .02f * car->style;
  float opening =
      .17f + ease((.407f - fabsf(arch)) / .039f) * (.154f + sqrtf(fmaxf(0, .376f * .376f - arch * arch)));
  float waist = h - opening;
  float shroud = (car->style == 0 ? .067f : .045f) * ease((z - .916f) / .445f) * ease((2.148f - z) / .414f);
  ring[0] = PT(side * (w - .093f), opening, z);
  ring[1] = PT(side * (w - .022f), opening + .006f, z);
  ring[2] = PT(side * (w - .013f), opening + .019f, z);
  ring[3] = PT(side * (w - .039f), opening + waist * .186f, z);
  ring[4] = PT(side * (w - .029f), opening + waist * .342f, z);
  ring[5] = PT(side * (w - .024f), opening + waist * .496f, z);
  ring[6] = PT(side * w, opening + waist * .717f, z);
  ring[7] = PT(side * (w + .011f), opening + waist * .866f, z);
  ring[8] = PT(side * (w + .004f), h - .029f, z);
  ring[9] = PT(side * (w - .012f), h + .016f, z);
  ring[10] = PT(side * (w - .049f), h + .037f, z);
  ring[11] = PT(side * (w - .092f), h + .043f + .172f * shroud, z);
  ring[12] = PT(side * .612f, h + .036f, z);
  ring[13] = PT(side * .534f, h + .018f, z);
  ring[14] = PT(side * .422f, h + .023f + .277f * shroud, z);
  ring[15] = PT(side * .307f, h + .028f + .691f * shroud, z);
  ring[16] = PT(0, h + .033f + .871f * shroud, z);
  for (int k = 0; k < RIBS; k++) {
    float x = ring[k].x;
    float curve = x * x;
    float radius = .027f * curve + .23f * curve * curve * curve;
    ring[k].z -= copysignf(width * radius, z);
  }
}
static void doors(const Car *car, int side) {
  // Follow both rocker panels and the swage line above each wheel.
  P p[RIBS], q[RIBS];
  coating = TYRE;
  for (int k = 0; k < 3; k++) {
    if (k == 1 && car->style != 1)
      continue;
    float z = k == 0 ? (car->style == 1 ? -.836f : -.431f) : k == 1 ? -.167f : .813f;
    coach(car, side, z, p);
    for (int j = 2; j <= LIP; j++) {
      P out = PT(side * .0018f, .002f, 0);
      rod(add(p[j - 1], out), add(p[j], out), .0026f, .0026f, 0x101019, 4);
    }
  }
  for (int k = -40; k <= 41; k++) {
    float z = k * .047f;
    coach(car, side, z, p);
    if (k > -40) {
      if (z > car->nose + .58f || z < -1.62f) {
        P up = PT(0, .0018f, 0);
        rod(add(q[12], up), add(p[12], up), .0032f, .0032f, 0x11111a, 4);
      }
      if (fabsf(z) < .884f) {
        P out = PT(side * .004f, -.009f, 0);
        rod(add(q[2], out), add(p[2], out), .016f, .016f, 0x1a171c, 6);
      }
    }
    memcpy(q, p, sizeof q);
  }
  coating = CHROME;
  rod(PT(.861f * side, .292f, -.94f), PT(.861f * side, .255f, .893f), .007f, .007f, 0xc1b8a5, 5);
  coating = TYRE;
  P slot = PT(.873f * side, .687f, .824f);
  for (int j = 0; j < 3; j++) {
    rod(slot, add(slot, PT(-.015f * side, -.11f, -.026f)), .011f, .012f, 0x151217, 6);
    slot.z -= .034f;
  }
}
// Loft a rounded section through the wheel flare and the swage line.
// Chord length limits the handles at the tight lip of the wheel arch.
static P profileSample(const P *ring, int j, int piece, int steps) {
  if (!piece)
    return ring[j - 1];
  if (piece == steps)
    return ring[j];
  P a = ring[j - 1], b = ring[j];
  P chord = t3_vec3_sub(b, a);
  P left = j > 1 ? unit(t3_vec3_sub(b, ring[j - 2])) : unit(chord);
  P right = j + 1 < RIBS ? unit(t3_vec3_sub(ring[j + 1], a)) : unit(chord);
  float length = sqrtf(dot(chord, chord));
  float t = piece / (float)steps, k = 1 - t;
  return add(add(a, mul(chord, ease(t))), mul(t3_vec3_sub(mul(left, k), mul(right, t)), length * t * k));
}
// The leading and trailing edges fold through a quarter circle into the
// recess behind the lamp housings. Taper to zero against the side panel.
static P foldedLip(P p, float end, float fold, float seam) {
  float edge = ease((p.y - seam) / .066f);
  float radius = (.027f + .014f * p.x * p.x) * edge;
  return PT(p.x, p.y - radius * (1 - cosf(fold)), p.z + copysignf(radius * sinf(fold), end));
}
static void bodywork(const Car *car) {
  for (int side = -1; side <= 1; side += 2) {
    P old[RIBS], ring[RIBS];
    for (int k = 0; k <= 126; k++) {
      float z = (k - 63) / 30.f;
      coach(car, side, z, ring);
      if (k) {
        for (int j = 1; j < RIBS; j++) {
          if (j > LIP && z > -1.636f && z < car->nose + .674f)
            continue;
          coating = j == 1 ? TYRE : METALLIC;
          Tint color = t3_color_hex(j == 1 ? 0x211c24 : car->paint);
          float light = j <= 2 ? .736f : j == 3 ? .886f : 1;
          int steps = j < 3 ? 1 : j < 7 ? 2 : 3;
          P a = old[j - 1], b = ring[j - 1];
          for (int m = 1; m <= steps; m++) {
            P c = profileSample(old, j, m, steps), d = profileSample(ring, j, m, steps);
            panel(a, c, d, b, lit(color, light));
            a = c;
            b = d;
          }
        }
      }
      if (k == 0 || k == 126) {
        // A shallow convex nose ties the fenders into the grille.
        coating = METALLIC;
        for (int j = 1; j <= 7; j++) {
          P a = ring[j - 1], b = ring[j];
          panel(a, b, PT(0, b.y, z), PT(0, a.y, z), t3_color_hex(car->paint));
        }
        P anchor = PT(0, ring[7].y, z);
        Tint enamel = t3_color_hex(car->paint);
        for (int j = 8; j < RIBS; j++) {
          for (int m = 0; m < 3; m++) {
            P p = profileSample(ring, j, m, 3), q = profileSample(ring, j, m + 1, 3);
            P a = p, b = q;
            for (int l = 1; l <= 5; l++) {
              float angle = .31415927f * l;
              P c = foldedLip(p, z, angle, anchor.y), d = foldedLip(q, z, angle, anchor.y);
              if (z > 0)
                panel(a, b, d, c, enamel);
              else
                panel(c, d, b, a, enamel);
              a = c;
              b = d;
            }
            if (z > 0)
              tri(anchor, a, b, enamel);
            else
              tri(anchor, b, a, enamel);
          }
        }
      }
      memcpy(old, ring, sizeof old);
    }
    doors(car, side);
    flush();
  }
  coating = TYRE;
  block(0, .27f, 0, .725f, .092f, 1.982f, 0x111119);
  block(0, .591f, 0, .709f, .112f, 1.924f, 0x121119);
}
static P roofPoint(const Car *car, int side, float z, float x) {
  float middle = .5f * (car->cabin + car->nose);
  float u = fminf(1, fabsf((z - middle) / (middle - car->cabin)));
  float cap = car->height - .019f * u * u;
  float rear = 1 - ease((z + 1.837f) / (1.837f + car->cabin));
  float rise = fminf(1, fmaxf(0, (z - car->nose) / .74f));
  float front = rise * rise / (.185f + .815f * rise);
  float t = fmaxf(rear, front);
  float width = .646f + .161f * t + .012f * (1 - u * u);
  float f = x * x;
  float shoulder = (.033f * f + .049f * f * f * f * f) * (1 - .686f * t);
  return PT(x * side * width, cap - (cap - .856f - .017f * car->style) * t - shoulder,
            z - .117f * f * front + .068f * f * rear);
}

static P windowBow(P header, P sill, int side, int k) {
  float f = k * .2f;
  P p = add(header, mul(t3_vec3_sub(sill, header), f));
  float weight = ease((header.y - sill.y) / .286f);
  p.x += side * f * (1 - f) * weight * .116f;
  return p;
}

#include "trim.inc"

static void roof(const Car *car, bool glass) {
  float last = -1.84f, end = car->nose + .74f;
  for (int side = -1; side <= 1; side += 2) {
    for (int k = 1; k <= 48; k++) {
      float z = -1.84f + (end + 1.84f) * k / 48.f;
      bool cabin = z >= car->cabin - .04f && z <= car->nose;
      P a = roofPoint(car, side, last, 1), b = roofPoint(car, side, z, 1);
      P c = PT(.811f * side, .834f + .022f * car->style, z);
      P d = PT(c.x, c.y, last);
      bool pillar = (!cabin && z < car->cabin) || fabsf(z + .326f) < .044f || z > car->nose + .641f;
      coating = pillar ? METALLIC : GLASS;
      if (glass != pillar) {
        if (!glass && cabin)
          coating = TYRE;
        Tint colour = t3_color_hex(pillar ? (cabin ? 0x211e21 : car->paint) : 0x192536);
        P topA = a, topB = b;
        for (int strip = 1; strip <= 5; strip++) {
          P m = windowBow(a, d, side, strip), n = windowBow(b, c, side, strip);
          panel(topA, topB, n, m, colour);
          topA = m;
          topB = n;
        }
      }
      for (int j = 0; j < 20; j++) {
        float u = j * .05f, v = (j + 1) * .05f;
        bool paint = cabin || j >= 18 || z > car->nose + .678f || z < car->cabin - .74f;
        if (paint == glass)
          continue;
        coating = paint ? METALLIC : GLASS;
        panel(roofPoint(car, side, last, u), roofPoint(car, side, z, u), roofPoint(car, side, z, v),
              roofPoint(car, side, last, v), t3_color_hex(paint ? car->paint : 0x1a2531));
      }
      if (!glass) {
        coating = TYRE;
        rod(a, b, .014f, .014f, 0x141415, 6);
        rod(c, d, .012f, .012f, 0x201e23, 6);
        if (!cabin) {
          P u = roofPoint(car, side, last, .895f), v = roofPoint(car, side, z, .895f);
          rod(u, v, .012f, .012f, 0x131019, 6);
        }
      }
      last = z;
    }
    last = -1.84f;
    if (glass)
      continue;
    coating = CHROME;
    rod(PT(side * .844f, .888f, -1.211f), PT(side * .844f, .888f, .989f), .012f, .012f, 0x818385, 7);
    doorMirror(car, side);
    if (car->style == 1) {
      coating = CHROME;
      rod(PT(.524f * side, car->height + .028f, car->cabin), PT(.524f * side, car->height + .028f, car->nose),
          .026f, .028f, 0x898583, 8);
      for (int k = 0; k < 2; k++) {
        float station = car->cabin + .3f + k * (car->nose - car->cabin - .6f);
        rod(PT(0, car->height + .04f, station), PT(side * .6f, car->height + .04f, station), .017f, .017f,
            0x241e27, 8);
      }
    }
  }
}

#include "headlights.inc"

// Opposed wiper arms follow the pitch of the windshield. Two pieces
// per rubber blade let the tip stay on the curved glass as it rises.
static t3_object *blade[CARS][2][3];
static void mountBlades(int car) {
  coating = TYRE;
  for (int side = 0; side < 2; side++)
    for (int piece = 0; piece < 3; piece++) {
      rod(PT(0, 0, 0), PT(0, 1, 0), piece == 2 ? .009f : .005f, .005f, piece == 2 ? 0x2b2a31 : 0x15151a, 7);
      if (piece == 2)
        rod(PT(0, .85f, 0), PT(0, 1, 0), .008f, .011f, 0x3d3b3b, 8);
      blade[car][side][piece] = flush();
    }
}
static void linkWiper(t3_object *part, P a, P b) {
  P v = t3_vec3_sub(b, a);
  float length = sqrtf(dot(v, v));
  P u = mul(v, 1 / length);
  t3_object_set_position(part, a.x, a.y, a.z);
  t3_object_set_quaternion(part, t3_quat_normalize((t3_quat){u.z, 0, -u.x, 1 + u.y}));
  t3_object_set_scale(part, 1, length, 1);
}
static void runWipers(int i, float t, bool rain) {
  const Car *car = &fleet[i];
  float sweep =
      rain ? ease((.934f - cosf(t * (5.61f + .521f * car->style) + 1.913f * i + .227f)) * .517f) : 0;
  float u = sinf(1.187f * sweep), v = 1 - cosf(1.187f * sweep);
  float x = .068f + .698f * v + .077f * u;
  float z = car->nose + .585f - .432f * u - .024f * v;
  float a = .786f + .031f * u, b = car->nose + .508f + .113f * v;
  for (int k = 0; k < 2; k++) {
    int side = k * 2 - 1;
    P p = roofPoint(car, side, z, x), end = roofPoint(car, side, b, a);
    P centre = roofPoint(car, side, .467f * z + .533f * b, .467f * x + .533f * a);
    P base = roofPoint(car, side, car->nose + .682f, .721f);
    P offset = PT(0, .011f, .009f);
    p = add(p, offset);
    centre = add(centre, offset);
    end = add(end, offset);
    linkWiper(blade[i][k][0], p, centre);
    linkWiper(blade[i][k][1], centre, end);
    linkWiper(blade[i][k][2], base, add(centre, PT(0, .007f, .006f)));
  }
}
#include "suspension.inc"

// Render a wide, upward-looking view through the centre of the nearest
// windshield. The riders, trees, coast and their shadows move across the
// clear coat in real time. Hide the cars while their own target is bound.
static void reflectTraffic(const Race *run, int car) {
  float t = traffic(car, run->ticks), d = t - run->s;
  P p = at(t, lane(car), 1.13f);
  p.z += .843f;
  float mix = !motorRoad(run) ? 0 : ease((53 - d) / 22) * ease((d + 14) / 8);
  float side = lane(car) < 0 ? 1 : -1;
  cw_surface_set_global("fstraffic", "probeEye", (float[]){p.x, p.y, p.z, side * mix}, 4);
  if (mix <= 0)
    return;
  bool save[COUNT], shown[CARS];
  for (int i = 0; i < CARS; i++) {
    shown[i] = cars[i]->visible;
    cars[i]->visible = false;
  }
  for (int i = builtFrom; i < COUNT; i++) {
    save[i] = sections[i]->visible;
    float ahead = FIRST + i * SECTION - t;
    sections[i]->visible = i >= GULL && ahead < 75 && ahead + SECTION > -178;
  }
  t3_object_set_position(oncoming, p.x, p.y, p.z);
  t3_object_look_at(oncoming, p.x, p.y + .563f, p.z + 1);
  t3_renderer_set_render_target(render, surround);
  t3_renderer_render(render, world, oncoming);
  // An oblique view down the hill supplies the side panels and glass
  // as the board draws alongside. Reuse the exact same probe centre.
  t3_object_look_at(oncoming, p.x + side, p.y + .159f, p.z - .617f);
  t3_renderer_set_render_target(render, flank);
  t3_renderer_render(render, world, oncoming);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
  for (int i = 0; i < CARS; i++)
    cars[i]->visible = shown[i];
  for (int i = builtFrom; i < COUNT; i++)
    sections[i]->visible = save[i];
}
