// The concourse, platform ends, junction and edge of the county survey.
// Work in metres along the line. Each bogie samples the same curve as
// the sleepers, so the coaches follow one another around the bend.
static const P sleepers[] = {{1231, 0, -1184}, {1547, 0, -1340}, {1738, 0, -1452}, {1954, 0, -1578},
                             {2163, 0, -1707}, {2347, 0, -1795}, {2680, 0, -1930}, {2853, 0, -1961},
                             {3234, 0, -2122}, {4022, 0, -2322}, {4692, 0, -2378}, {5110, 0, -2395},
                             {6980, 0, -2460}};
enum { LAST_MILE = sizeof sleepers / sizeof *sleepers - 1 };
static float mileage[LAST_MILE + 1];
static void surveyLine(void) {
  for (int i = 1; i <= LAST_MILE; i++) {
    P v = t3_vec3_sub(sleepers[i], sleepers[i - 1]);
    mileage[i] = mileage[i - 1] + sqrtf(dot(v, v));
  }
}
static P railTangent(int i) {
  return unit(t3_vec3_sub(sleepers[i == LAST_MILE ? i : i + 1], sleepers[i ? i - 1 : 0]));
}
static P railway(float s) {
  int i = 0;
  while (i < LAST_MILE - 1 && s > mileage[i + 1])
    ++i;
  float length = mileage[i + 1] - mileage[i], t = (s - mileage[i]) / length, f = t * t * (3 - 2 * t);
  P p = add(mul(sleepers[i], 1 - f), mul(sleepers[i + 1], f));
  return add(p, add(mul(railTangent(i), length * t * (1 - t) * (1 - t)),
                    mul(railTangent(i + 1), -length * t * t * (1 - t))));
}
static float switchWidth(float s) {
  return 1 - .59f * turnProgress((s - 475) / 435) - .41f * turnProgress((s - 896) / 460);
}
static P trackPoint(float s, float x, float h) {
  P p = railway(s);
  P v = t3_vec3_sub(railway(s + 1), railway(s - 1));
  P across = unit(PT(-v.z, 0, v.x));
  p.y = TOWN_Y + h + 5;
  return add(p, mul(across, x));
}
static float halfYard(float s);
static bool stationReserve(P p) {
  if (p.x < 1020 || p.z > -930 || p.z < -2660)
    return false;
  p.y = 0;
  for (int i = 0; i < LAST_MILE; i++) {
    if (p.x > sleepers[i + 1].x + 208 || p.x < sleepers[i].x - 208)
      continue;
    P v = t3_vec3_sub(sleepers[i + 1], sleepers[i]);
    P delta = t3_vec3_sub(p, sleepers[i]);
    float u = dot(v, delta) / dot(v, v);
    float s = mileage[i] + u * (mileage[i + 1] - mileage[i]);
    if (s < -158)
      continue;
    float w = halfYard(s) + (s < 1350 ? 73 : 24);
    float across = (v.x * delta.z - v.z * delta.x) / (mileage[i + 1] - mileage[i]);
    if (s < 914 && across < 0)
      w += 57 - 24 * turnProgress((s - 230) / 320.f);
    if (fabsf(across) < w)
      return true;
  }
  return false;
}
static void depotBlock(float x, float s, float w, float d, float h, float y, Tint coat, Tint roof,
                       float pitch) {
  P dir = railTangent(0);
  P across = PT(-dir.z, 0, dir.x);
  building(trackPoint(s, x, y), mul(across, w * .5f), mul(dir, d * .5f), h, coat, 4.4f, 5.3f, pitch, roof);
}
static void hallRoof(float x, float w, float h, float arch, float end, unsigned pane) {
  Tint lead = t3_color_hex(0x445158), light = t3_color_hex(0x899191), glass = t3_color_hex(pane);
  // Deep cast-iron arches spring from the platforms on either side
  // of the tracks. Weathered lead covers the low panels at the eaves.
  for (int i = -7; i < 7; i++) {
    float a = i / 7.f, b = (i + 1) / 7.f;
    float left = x + w * a, right = x + w * b;
    float ha = h + arch * (1 - a * a), hb = h + arch * (1 - b * b);
    bool roof = i < -5 || i >= 5;
    Tint hue = lit(roof ? lead : glass, .88f + .18f * rnd());
    for (int j = 0; j < 4; j++) {
      float u = 4 + (end - 4) * j / 4.f, v = 4 + (end - 4) * (j + 1) / 4.f;
      P p = trackPoint(u, left, ha), q = trackPoint(u, right, hb);
      P r = trackPoint(v, right, hb), z = trackPoint(v, left, ha);
      townWall(p, q, r, z, hue, 2, roof ? -1 : 16);
      beamBetween(p, q, 1.37f, 2.6f, light);
      if (!j)
        townWall(p, q, trackPoint(4, right, 0), trackPoint(4, left, 0), lead, 2, 4);
      if (j == 3) {
        beamBetween(z, r, 1.65f, 2.9f, light);
        townWall(z, r, trackPoint(end, right, h * .56f), trackPoint(end, left, h * .56f), glass, 2, 3);
      }
    }
  }
  for (int e = -1; e <= 1; e += 2) {
    float y = x + w * e;
    P a = trackPoint(4, y, h), b = trackPoint(end, y, h);
    townWall(a, b, trackPoint(end, y, 0), trackPoint(4, y, 0), lead, 57, 4);
    beamBetween(a, b, 1.6f, 2.8f, light);
  }
}
// Two through lines and groups of terminating platforms fan out in
// front of the trainshed. Keep their shoulders on separate triangles
// so a distant train is not swimming in z-fighting decals.
static float halfYard(float s) {
  return 22 + 78 * switchWidth(s) + 39 * turnProgress((s - 234) / 298) * (1 - turnProgress((s - 678) / 536));
}
static float railOffset(float s, int k) {
  int n = abs(k) - 1;
  float side = k < 0 ? -1 : 1;
  float f = turnProgress((s - 327 - n * 25 + side * 35) / 410);
  float u = turnProgress((s - 95) / 392) * (1 - f);
  float v = turnProgress((s - 526) / 332) * (1 - turnProgress((s - 741) / 388));
  // The opposing main lines meet at the first set of points.
  return side *
         (5.7f + 1.9f * (1 - f) + n * (5.63f + 5.47f * (1 - f)) + (6.2f + 2.35f * n) * u + v * n * 1.83f);
}
static P bedPoint(float s, int lane, float offset, float y) {
  return trackPoint(s, railOffset(s, lane) + offset, y);
}
// Negative longitudinal coordinates give the station material its
// distances in metres. An offset above 100 selects the plain ballast.
static void bedFace(P a, P b, P c, P d, Tint hue, float x, float z, float left, float right) {
  townShade(a, b, c, 210);
  townShade(a, c, d, 210);
  townLayer(a, b, c, 0, 0, TOWN_SPAN, &hue);
  townLayer(a, c, d, 0, 0, TOWN_SPAN, &hue);
  vertex(a, hue, left, -64 - x);
  vertex(b, hue, right, -64 - x);
  vertex(c, hue, right, -64 - z);
  vertex(c, hue, right, -64 - z);
  vertex(d, hue, left, -64 - z);
  vertex(a, hue, left, -64 - x);
}
static void runningLine(int lane, int merge, float start, float end) {
  Tint ballast = t3_color_hex(0x706155);
  for (float s = start; s < end;) {
    float t = fminf(end, s + (s < 1400 ? 14.7f : 39));
    float f = turnProgress((s - start) / (end - start)), w = turnProgress((t - start) / (end - start));
    float a = railOffset(s, lane), b = railOffset(t, lane);
    a += f * (railOffset(s, merge) - a);
    b += w * (railOffset(t, merge) - b);
    float y = merge == lane ? 0 : -.082f;
    bedFace(trackPoint(s, a - 2.03f, y), trackPoint(s, a + 2.03f, y), trackPoint(t, b + 2.03f, y),
            trackPoint(t, b - 2.03f, y), ballast, s, t, -2.03f, 2.03f);
    s = t;
  }
}
static void signalBridge(float s, float x, int span, int lane) {
  float centre = lane ? x + span * .5f : 0;
  float h = lane ? 8.5f : 11.5f;
  P dir = railTangent(1), side = PT(-dir.z, 0, dir.x);
  Tint post = t3_color_hex(0x414b51), steel = t3_color_hex(0x796c5d);
  for (int e = -1; e <= 1; e += 2) {
    P footing = trackPoint(s, centre + .5f * span * e, -.64f);
    block(footing, dir, mul(side, .74f), h + .7f, steel, 4, 60);
  }
  P a = trackPoint(s, centre - span * .5f, h), b = trackPoint(s, centre + span * .5f, h);
  beamBetween(a, b, .72f, 1.09f, post);
  for (int k = -3; k <= 3; k++)
    if (k) {
      float t = railOffset(s, k);
      if (fabsf(t - centre) < span * .5f - 2) {
        P p = trackPoint(s, t, h - 2.36f);
        block(p, dir, mul(side, 1.54f), 2.73f, post, 8, 20);
      }
    }
}
// Use shared verges at every bend. At two kilometres, painting the
// markings as decals a few centimetres above the road causes bands as
// the camera moves. Cut those edges directly into the cross section.
static void roadLane(float s, float t, float a, float b, float c, float d, Tint colour) {
  P p = trackPoint(s, a, -4.38f), q = trackPoint(s, b, -4.38f);
  P r = trackPoint(t, d, -4.38f), v = trackPoint(t, c, -4.38f);
  townLayer(p, q, r, 0, 0, TOWN_SPAN, &colour);
  townLayer(p, r, v, 0, 0, TOWN_SPAN, &colour);
  float w = (b - a) * .5f, h = (d - c) * .5f;
  vertex(p, colour, -w, -6);
  vertex(q, colour, w, -6);
  vertex(r, colour, h, -6);
  vertex(r, colour, h, -6);
  vertex(v, colour, -h, -6);
  vertex(p, colour, -w, -6);
}
static float avenueEdge(float s);
static void paving(void) {
  Tint asphalt = t3_color_hex(0x505153), stone = t3_color_hex(0x958f80), stripe = t3_color_hex(0xc9b684);
  Tint road = t3_color_hex(0x4b4a49), kerbstone = t3_color_hex(0xb1a694), granite = t3_color_hex(0x808079);
  for (int i = 0; i < 226; i++) {
    float s = -137 + 6.23f * i, t = -137 + 6.23f * (i + 1);
    float a = halfYard(s), b = halfYard(t);
    for (int e = -1; e <= 1; e += 2) {
      if (e > 0 && s > 884)
        continue;
      roadLane(s, t, e * a, e * (a + 39), e * b, e * (b + 39), t3_color_hex(0x888272));
      float x = e * (a + 49), z = e * (b + 49);
      roadLane(s, t, x - .141f, x + .141f, z - .141f, z + .141f, i & 1 ? stripe : asphalt);
      for (int k = -1; k <= 1; k += 2) {
        roadLane(s, t, x + k * .141f, x + k * 4.32f, z + k * .141f, z + k * 4.32f, asphalt);
        roadLane(s, t, x + k * 4.32f, x + k * 4.54f, z + k * 4.32f, z + k * 4.54f, stone);
        roadLane(s, t, x + k * 4.54f, x + k * 7.93f, z + k * 4.54f, z + k * 7.93f, lit(asphalt, .8f));
        roadLane(s, t, x + k * 7.93f, x + k * 10, z + k * 7.93f, z + k * 10, stone);
      }
      roadLane(s, t, e * (a + 59), e * (a + 72), e * (b + 59), e * (b + 72), t3_color_hex(0x52612d));
    }
    if (s > 891 || s < -117)
      continue;
    float x = avenueEdge(s), z = avenueEdge(t);
    roadLane(s, t, -a - 72, x + 16, -b - 72, z + 16, t3_color_hex(0x77776f));
    roadLane(s, t, x - 1.18f, x + 1.18f, z - 1.18f, z + 1.18f, t3_color_hex(0x424721));
    for (int k = -1; k <= 1; k += 2) {
      roadLane(s, t, x + k * 1.18f, x + k * 1.51f, z + k * 1.18f, z + k * 1.51f, kerbstone);
      roadLane(s, t, x + k * 1.51f, x + k * 6.2f, z + k * 1.51f, z + k * 6.2f, road);
      roadLane(s, t, x + k * 6.2f, x + k * 6.44f, z + k * 6.2f, z + k * 6.44f, i & 1 ? stone : road);
      roadLane(s, t, x + k * 6.44f, x + k * 11.2f, z + k * 6.44f, z + k * 11.2f, road);
      roadLane(s, t, x + k * 11.2f, x + k * 16, z + k * 11.2f, z + k * 16, granite);
    }
  }
}
static void boulevardTree(P root, float span, Tint leaf, float height);
// A lane in each direction, inset kerbs and intermittent bands of
// parked vehicles. Follow the bend outside the western retaining wall.
static void serviceRoad(void) {
  static const unsigned fleet[] = {0x354454, 0x516079, 0xca3f1d, 0x8e8e78,
                                   0x41464b, 0xeaceb1, 0x43748e, 0xf0e5d4};
  for (int e = -1; e <= 1; e += 2) {
    float end = e < 0 ? 1270 : 884;
    for (float s = -137; s < end;) {
      float t = s + 16.2f;
      float x = e * (halfYard(s) + 49), z = e * (halfYard(t) + 49);
      P a = trackPoint(s, x, -4.37f), b = trackPoint(t, z, -4.37f);
      P dir = unit(t3_vec3_sub(b, a));
      P side = PT(-dir.z, 0, dir.x);
      for (int k = -1; k <= 1; k += 2) {
        if (rnd() < .43f) {
          P place = add(add(a, mul(dir, 1.8f + 11 * rnd())), mul(side, k * (2.04f + rnd() * 2.82f)));
          float l = 1.96f + 1.31f * rnd();
          Tint paint = t3_color_hex(fleet[(int)(rnd() * 8)]);
          P centre = add(place, PT(-1.08f, .49f, -1.02f));
          P nose = mul(dir, l + .57f), w = mul(side, 1.31f);
          P low = t3_vec3_sub(centre, nose), high = add(centre, nose);
          deckFace(add(low, w), add(high, w), t3_vec3_sub(high, w), t3_vec3_sub(low, w),
                   t3_color_hex(0x34353b));
          block(place, mul(dir, l), mul(side, 1.04f), 1.06f, paint, 8, 9);
          place.y += 1;
          building(place, mul(dir, l * .62f), mul(side, .92f), .74f, t3_color_hex(0x26303a), 2, 1, 0, paint);
        }
      }
      if (s < 987 && rnd() < .81f) {
        int count = 1 + (int)(rnd() * 3);
        for (int j = 0; j < count; j++) {
          P root = trackPoint(s + 13 * rnd(), x + e * (13 + 8 * rnd()), -5);
          float phi = tuftField(root.x * .014f, root.z * .032f);
          Tint leaf = t3_color_hex(phi > .12f ? 0x627127 : phi < -.18f ? 0x364615 : 0x445827);
          boulevardTree(root, 5 + 6 * rnd(), lit(leaf, .55f + .51f * rnd()), 10 + 10 * rnd());
        }
      }
      s = t;
    }
  }
}
// The facade coordinate carries the two horizontal components of a
// leaf cluster's normal. Shade the lobes as curved surfaces. The colour
// towards the underside includes the occlusion of the leaves above it.
static void canopyPoint(P p, P centre, Tint tint) {
  P n = unit(t3_vec3_sub(p, centre));
  vertex(p, lit(tint, .28f + .96f * fmaxf(0, n.y + .36f)), n.x, n.z - 4);
}
// In the telephoto view a tree spans tens of pixels. Use an irregular
// canopy with several masses of leaves above a recessed shadowed base.
static void boulevardTree(P root, float span, Tint leaf, float height) {
  P c = add(root, PT(0, .43f * height, 0));
  block(root, PT(.38f, 0, 0), PT(0, 0, .44f), .49f * height, t3_color_hex(0x4f4839), 2, 19);
  int lobes = 4 + (int)(3 * rnd());
  float yaw = 6.28f * rnd();
  for (int j = 0; j < lobes; j++) {
    float dir = yaw + 1.53f * j + .56f * rnd();
    float radius = j ? span * (.223f + .45f * rnd()) : span * .68f;
    P centre = add(c, lateral(dir, j ? span * (.49f + .25f * rnd()) : 0));
    centre.y += height * (j ? .4f * rnd() : .3f);
    P head = add(centre, PT(0, .43f * radius + (.073f + .093f * rnd()) * height, 0));
    P base = add(centre, PT(0, -.76f * radius, 0));
    P crown[8], rim[8];
    Tint colour = lit(leaf, .68f + .52f * rnd());
    for (int k = 0; k < 8; k++) {
      P r = lateral(.785398f * k + .31f * rnd(), radius * (.65f + .54f * rnd()));
      rim[k] = add(centre, r);
      rim[k].y -= radius * .33f * rnd();
      crown[k] = add(head, mul(r, .52f + .28f * rnd()));
      crown[k].y -= radius * (.18f + .18f * rnd());
    }
    for (int k = 0; k < 8; k++) {
      int j2 = (k + 1) % 8;
      P a = rim[k], b = rim[j2], u = crown[k], v = crown[j2];
      townShade(a, b, head, 169);
      townShade(a, b, base, 169);
      canopyPoint(head, centre, colour);
      canopyPoint(u, centre, colour);
      canopyPoint(v, centre, colour);
      canopyPoint(a, centre, colour);
      canopyPoint(b, centre, colour);
      canopyPoint(v, centre, colour);
      canopyPoint(v, centre, colour);
      canopyPoint(u, centre, colour);
      canopyPoint(a, centre, colour);
      canopyPoint(a, centre, colour);
      canopyPoint(b, centre, colour);
      canopyPoint(base, centre, colour);
    }
  }
}
// The avenue outside the west carriage road bends away from the rail
// cut. Vary its verge as the space between the tracks and houses closes.
static float avenueEdge(float s) {
  return -halfYard(s) - 113 + 24 * turnProgress((s - 230) / 320.f) - 8 * turnProgress((s - 720) / 112);
}
static void stationApproach(void) {
  Tint slate = t3_color_hex(0x495467), granite = t3_color_hex(0x8c8680), lawn = t3_color_hex(0x424721),
       kerbstone = t3_color_hex(0xb1a694);
  for (float s = -114; s < 890;) {
    float t = s + 12.46f;
    float a = avenueEdge(s), b = avenueEdge(t);
    P start = trackPoint(s, a, -4), end = trackPoint(t, b, -4);
    P dir = unit(t3_vec3_sub(end, start)), side = PT(-dir.z, 0, dir.x);
    for (int k = -1; k <= 1; k += 2) {
      if (rnd() < .62f) {
        bool bus = rnd() < .108f;
        float length = bus ? 5.53f : 1.93f + rnd() * .45f;
        P pos = trackPoint(s + 6, a + k * (bus || rnd() < .57f ? 8.73f : 4.02f), -4.34f);
        Tint roof = lit(t3_color_hex(bus            ? 0x7b5363
                                     : rnd() < .27f ? 0x2e3f57
                                     : rnd() < .61f ? 0xd2d0cb
                                                    : 0x52595d),
                        .66f + .44f * rnd());
        building(pos, mul(dir, length), mul(side, bus ? 1.37f : 1.09f), bus ? 3.42f : 1.69f, slate, 2.1f,
                 1.55f, .09f, roof);
      }
      if (rnd() < .29f) {
        P p = trackPoint(s + 10 * rnd(), a + k * 14.49f, -5);
        boulevardTree(p, 3.6f + rnd() * 3.78f, lit(lawn, .84f + rnd() * .68f), 7 + 8 * rnd());
      }
    }
    s = t;
  }
  // The old freight offices still stand on the wider section near the
  // station. Skylights and chimneys catch light above the coach stands.
  static const float parcel[][3] = {{-78, 19, 16}, {-21, 13, 11}, {21, 15, 17}, {107, 17, 12},
                                    {165, 26, 9},  {253, 22, 14}, {307, 13, 9}};
  for (unsigned i = 0; i < sizeof parcel / sizeof *parcel; ++i) {
    float s = parcel[i][0], w = parcel[i][1], h = parcel[i][2];
    float lane = -halfYard(s) - 84;
    P p = trackPoint(s, lane, -5), v = unit(t3_vec3_sub(railway(s + 1), railway(s - 1))),
      u = PT(-v.z, 0, v.x);
    Tint roof = i % 3 == 2 ? t3_color_hex(0x79422c) : lit(slate, .72f + .39f * rnd());
    building(p, mul(v, w), mul(u, 7.54f), h, granite, 3.2f, 3.4f, 2.91f, roof);
    p.y += h + 1.44f;
    building(add(p, mul(v, w * .21f)), mul(v, w * .47f), mul(u, 2.47f), 2.36f, slate, 3, 1.5f, .12f,
             lit(granite, .87f));
    block(add(p, mul(v, -w * .77f)), mul(v, 1.2f), mul(u, 2.63f), 4.21f, kerbstone, 1.5f, 3);
  }
}
static void servicing(void) {
  paving();
  serviceRoad();
  Tint pine = t3_color_hex(0x465427), slate = t3_color_hex(0x5b6263), concrete = t3_color_hex(0xad9e8b);
  signalBridge(384, 0, 65, 0);
  signalBridge(566, -95, 55, 1);
  signalBridge(652, 0, 48, 0);
  signalBridge(919, 0, 64, 0);
  for (int e = -1; e <= 1; e += 2) {
    for (float s = -85; s < 1380;) {
      float edge = halfYard(s) + 12 + rnd() * 15;
      float x = e * edge;
      if (rnd() < .51f && s > 250) {
        P centre = trackPoint(s, e * (halfYard(s) + 17), -5);
        P dir = unit(t3_vec3_sub(railway(s + 1), railway(s - 1))), side = PT(-dir.z, 0, dir.x);
        building(centre, mul(dir, 8 + 19 * rnd()), mul(side, 6 + rnd() * 3), 6 + 10 * rnd(),
                 lit(concrete, .72f + .4f * rnd()), 4, 3.9f, 2.4f, lit(slate, .83f + .4f * rnd()));
        s += 39;
      } else {
        float reach = 6 + 42 * rnd();
        for (float u = s; u < s + reach; u += 3.7f + 3.9f * rnd()) {
          float size = 4.41f + 6.53f * rnd();
          P root = trackPoint(u, x + 7 * rnd() - 3.5f, -5);
          boulevardTree(root, size, lit(pine, .57f + 1.13f * rnd()), 9 + size * .67f + 9 * rnd());
          if (rnd() < .58f) {
            P g = trackPoint(u + 3, e * (halfYard(u) + 34), -5);
            boulevardTree(g, 3 + 6 * rnd(), lit(pine, .72f + 1.37f * rnd()), 9 + 10 * rnd());
          }
        }
        s += reach;
      }
      s += 13 + 43 * rnd();
    }
  }
}
static void stationClock(float x) {
  Tint sandstone = t3_color_hex(0xd7c59e), lead = t3_color_hex(0x39505a);
  depotBlock(x, -128, 24, 23, 48, -5, sandstone, lead, 0);
  depotBlock(x, -128, 27, 26, 5, 43, lead, sandstone, 0);
  depotBlock(x, -128, 21, 20, 13, 48, sandstone, lead, 0);
  depotBlock(x, -128, 25, 24, 3, 61, lead, sandstone, 0);
  P a = railTangent(0), b = PT(-a.z, 0, a.x);
  lantern(trackPoint(-128, x, 64), mul(a, 11), mul(b, 11), 19, .079f, t3_color_hex(0x50786f));
  for (int face = 0; face < 4; face++) {
    P axis = face & 1 ? b : a;
    P side = face & 1 ? a : b;
    P centre = add(trackPoint(-128, x, 54.5f), mul(axis, face < 2 ? 11.14f : -11.14f));
    P up = PT(0, 1, 0), edge = add(centre, mul(side, 5.54f));
    for (int k = 1; k <= 14; k++) {
      float r = 6.283185f * k / 14;
      P next = add(centre, add(mul(side, 5.54f * cosf(r)), mul(up, 5.54f * sinf(r))));
      townWall(centre, centre, edge, next, t3_color_hex(0xffeec4), 1, -1);
      edge = next;
    }
    P root = add(centre, mul(axis, face < 2 ? .45f : -.45f));
    for (int k = 0; k < 2; k++) {
      P tip = add(root, add(mul(side, k ? 3.9f : -2.4f), mul(up, k ? 1.78f : 2.15f)));
      P w = mul(up, .67f);
      townWall(add(root, w), add(tip, w), t3_vec3_sub(tip, w), t3_vec3_sub(root, w), lead, 1, -1);
    }
  }
}
static void terminus(void) {
  unsigned keep = seed;
  seed = 0x221cb73;
  material(METRO);
  Tint stone = t3_color_hex(0xc9b696), trim = t3_color_hex(0xb8b3a5), slate = t3_color_hex(0x515860);
  Tint ballast = t3_color_hex(0x766452);
  for (float s = -15; s < 4300;) {
    float t = s + 35;
    float a = halfYard(s), b = halfYard(t);
    P l = trackPoint(s, -a, -.64f), r = trackPoint(s, a, -.64f);
    P left = trackPoint(t, -b, -.64f), right = trackPoint(t, b, -.64f);
    bedFace(l, r, right, left, ballast, s, t, 131, 156);
    P sink = PT(0, -5, 0);
    townWall(l, left, add(left, sink), add(l, sink), stone, 1, -1);
    townWall(r, right, add(right, sink), add(r, sink), stone, 1, -1);
    s = t;
  }
  for (int e = -1; e <= 1; e += 2) {
    runningLine(7 * e, 6 * e, 484, 610);
    runningLine(4 * e, 3 * e, 545 - e * 21, 686 - e * 21);
    runningLine(1 * e, 2 * e, 559 + e * 17, 735 + e * 17);
    runningLine(e, -e, 730 + e * 59, 844 + e * 59);
    runningLine(e * 3, e * 2, 887, 1023);
    runningLine(e * 5, e * 4, 761 + e * 25, 926 + e * 25);
    for (int k = 1; k <= 7; k++) {
      runningLine(k * e, k * e, 14, k == 1 ? 4280 : k == 2 ? 3539 : 784 + 63 * (7 - k) + e * 32);
      if (k == 7)
        continue;
      float x = e * (13.75f + 11.1f * (k - 1)), end = 396 + 97 * rnd() + 36 * e;
      // Island platform and the projecting end of its canopy.
      P p = trackPoint(12, x, -.2f);
      for (float s = 29; s < end; s += 17) {
        P q = bedPoint(s, e * k, e * 5.55f, 1.29f);
        beamBetween(p, q, 2.26f, 2.2f, lit(trim, k % 3 == 0 ? .45f : .68f));
        if (k % 3 == 2 && s < end - 46)
          beamBetween(add(p, PT(0, 5, 0)), add(q, PT(0, 5, 0)), 2.88f, 1.18f, slate);
        p = q;
      }
    }
  }
  hallRoof(-54, 25, 18, 12, 281, 0x638791);
  hallRoof(1, 30, 21, 15, 319, 0x78959c);
  hallRoof(54, 23, 17, 11, 302, 0x5f7278);
  depotBlock(0, -55, 161, 112, 26, -5, stone, slate, 0);
  depotBlock(0, -62, 117, 83, 6, 21, slate, slate, 9);
  depotBlock(0, -125, 167, 30, 29, -5, trim, slate, 4.3f);
  depotBlock(0, -143, 51, 18, 31, -5, stone, slate, 9);
  for (int e = -1; e <= 1; e += 2) {
    depotBlock(e * 87, 64, 18, 338, 22, -5, stone, slate, 3);
    depotBlock(e * 83, -118, 28, 35, 35, -5, trim, slate, 10);
    depotBlock(e * 88, 2, 28, 41, 31, -5, stone, slate, 7);
    depotBlock(e * 95, 237, 34, 42, 26, -5, trim, slate, 4);
  }
  stationClock(-39);
  servicing();
  stationApproach();
  seed = keep;
  flush();
}
enum { TRAINS = 2, COACHES = 11 };
static t3_object *carriage[TRAINS][COACHES];
static void buildExpress(void) {
  material(METRO);
  Tint ivory = t3_color_hex(0xdbded9), window = t3_color_hex(0x153248), steel = t3_color_hex(0x7b8686);
  for (int i = 0; i < TRAINS; i++) {
    Tint stripe = t3_color_hex(i ? 0x07677a : 0xb12512);
    Tint body = i ? ivory : stripe, trim = i ? stripe : ivory;
    for (int j = 0; j < COACHES; j++) {
      bool lead = j == 0, last = j == COACHES - 1;
      float a = lead ? -7.3f : -12.1f, b = last ? 7.3f : 12.1f;
      // Project the moving skirt out from under the cars. The two
      // directions share a sun but have opposite local axes.
      float side = i ? 1 : -1, dx = side * 6.04f, dz = -side * 2.13f;
      deckFace(PT(0, .63f, -12.32f), PT(dx, .63f, -12.32f + dz), PT(dx, .63f, 12.32f + dz),
               PT(0, .63f, 12.32f), t3_color_hex(0x453c37));
      deckhouse(1.74f, a, b, .42f, 1.26f, body, body);
      deckhouse(1.77f, a, b, 1.68f, .38f, trim, trim);
      deckhouse(1.79f, a, b, 2.06f, 1, window, window);
      deckhouse(1.69f, a, b, 3.06f, 1, body, body);
      deckhouse(1.12f, -3.46f, 4.88f, 4.06f, .36f, window, steel);
      if (!lead && !last) {
        deckhouse(.91f, -10, -7.2f, 4.06f, .24f, window, lit(steel, .39f));
        if (j == 3 || j == 8)
          deckhouse(1.31f, 6.6f, 10.66f, 4.06f, .71f, window, steel);
      }
      if (lead || last) {
        float e = lead ? -1 : 1;
        for (int k = -1; k <= 1; k += 2) {
          P l = PT(1.67f * k, 4.06f, 7.3f * e), q = PT(1.35f * k, 2.27f, 10.67f * e),
            r = PT(.88f * k, 1.78f, 12.44f * e);
          deckFace(l, q, PT(0, q.y, q.z), PT(0, l.y, l.z), window);
          deckFace(q, r, PT(0, r.y, r.z), PT(0, q.y, q.z), trim);
          deckFace(l, q, PT(q.x, .57f, q.z), PT(l.x, .57f, l.z), body);
          deckFace(q, r, PT(r.x, .83f, r.z), PT(q.x, .57f, q.z), body);
        }
        deckFace(PT(-.88f, 1.78f, 12.44f * e), PT(.88f, 1.78f, 12.44f * e), PT(.88f, .83f, 12.44f * e),
                 PT(-.88f, .83f, 12.44f * e), stripe);
      }
      carriage[i][j] = flush();
    }
  }
}
static float expressRun(float seconds) {
  // Accelerate at .92 metres per second squared to line speed.
  float t = fmaxf(0, seconds), ramp = fminf(46, t);
  return .46f * ramp * ramp + 42.32f * (t - ramp);
}
static void expressTraffic(void) {
  float now = g.tick / 60.f;
  for (int i = 0; i < TRAINS; i++) {
    int lane = i ? -1 : 1;
    float front = i ? 45 + expressRun(120 - now) : 311 + expressRun(now - 67);
    for (int j = 0; j < COACHES; j++) {
      t3_object *car = carriage[i][j];
      float s = front - lane * j * 24.78f;
      car->visible = s < mileage[LAST_MILE] - 26;
      if (!car->visible)
        continue;
      P a = bedPoint(s - 9 * lane, lane, 0, .42f), b = bedPoint(s + 9 * lane, lane, 0, .42f);
      P p = mul(add(a, b), .5f);
      t3_object_set_position(car, p.x, p.y, p.z);
      t3_object_set_rotation(car, 0, -atan2f(b.x - a.x, a.z - b.z), 0);
    }
  }
}
