// Rounded fenders follow the wheel openings. The roof line, glass,
// wheelbase and nose profiles change for each car on the road.
static t3_object *wheel[CARS][2];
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
      if (uv[i].x == uv[j].x && dot(diff, diff) < 1.e-8f && dot(flat[i], flat[j]) > .779f)
        N = add(N, flat[j]);
    }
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
    {0xc33023, 1.345f, -1.07f, .39f, 1.315f, .091f, 0}, {0xf1d9ae, 1.611f, -1.645f, .738f, 1.421f, .127f, 1},
    {0x166269, 1.372f, -.94f, .418f, 1.346f, .074f, 2}, {0x593839, 1.47f, -1.238f, .612f, 1.277f, .121f, 3},
    {0xb57921, 1.432f, -1.56f, .43f, 1.344f, .096f, 1}, {0x1d314e, 1.404f, -1.07f, .512f, 1.353f, .072f, 2},
    {0x7597a9, 1.342f, -.93f, .31f, 1.284f, .081f, 0},
};
enum { METALLIC, GLASS, TYRE, CHROME, LAMP };
static void coach(const Car *car, int side, float z, P *ring) {
  float nose = ease((fabsf(z) - 1.635f) / .452f);
  float flare = expf(-8.34f * (fabsf(z) - car->base) * (fabsf(z) - car->base));
  float w = .862f + .058f * flare - nose * car->flare;
  float arch = fabsf(z) - car->base;
  float h = .839f + .056f * flare - .138f * ease((z - 1.08f) / .98f) + .021f * car->style;
  float opening = fabsf(arch) < .372f ? .324f + sqrtf(.372f * .372f - arch * arch) : .172f;
  float noseTop = fmaxf(0, z - 1.37f);
  ring[0] = PT(side * (w - .09f), opening, z);
  ring[1] = PT(side * (w - .031f), opening + .014f, z);
  ring[2] = PT(side * (w - .016f), opening + .034f, z);
  ring[3] = PT(side * w, h * .75f + opening * .25f, z);
  ring[4] = PT(side * (w + .006f), h - .038f, z);
  ring[5] = PT(side * (w - .009f), h, z);
  ring[6] = PT(side * (w - .061f), h + .034f, z);
  ring[7] = PT(side * .631f, h + .029f, z);
  ring[8] = PT(side * .453f, h + .018f + .018f * noseTop, z);
  ring[9] = PT(0, h + .033f + .033f * noseTop, z);
}
static void bodywork(const Car *car) {
  for (int side = -1; side <= 1; side += 2) {
    P old[10], ring[10];
    for (int k = 0; k <= 126; k++) {
      float z = (k - 63) / 30.f;
      coach(car, side, z, ring);
      if (k) {
        for (int j = 1; j < 10; j++) {
          Tint base = t3_color_hex(j == 1 ? 0x211c24 : car->paint);
          coating = j == 1 ? TYRE : METALLIC;
          panel(old[j - 1], old[j], ring[j], ring[j - 1], lit(base, j == 2 ? .78f : j == 4 ? 1.19f : 1));
        }
      }
      if (k == 0 || k == 126) {
        for (int j = 1; j <= 6; j++) {
          P a = ring[j - 1], b = ring[j];
          panel(a, b, PT(0, b.y, z), PT(0, a.y, z), t3_color_hex(car->paint));
        }
        panel(ring[6], ring[7], ring[8], ring[9], t3_color_hex(car->paint));
      }
      memcpy(old, ring, sizeof old);
    }
  }
  coating = TYRE;
  block(0, .27f, 0, .738f, .092f, 1.98f, 0x111119);
  block(0, .591f, 0, .719f, .112f, 1.933f, 0x121119);
}

static P roofPoint(const Car *car, int side, float z, float x) {
  float cap = car->height;
  float rear = 1 - ease((z + 1.837f) / (1.837f + car->cabin));
  float front = ease((z - car->nose) / (.74f));
  float t = fmaxf(rear, front);
  return PT(x * side * (.655f + .153f * t), cap - (cap - .856f - .017f * car->style) * t - .043f * x * x, z);
}

static void roof(const Car *car) {
  float last = -1.84f, end = car->nose + .74f;
  for (int side = -1; side <= 1; side += 2) {
    for (int k = 1; k <= 48; k++) {
      float z = -1.84f + (end + 1.84f) * k / 48.f;
      bool cabin = z >= car->cabin - .04f && z <= car->nose;
      P a = roofPoint(car, side, last, 1), b = roofPoint(car, side, z, 1);
      P c = PT(.811f * side, .834f + .022f * car->style, z);
      P d = PT(c.x, c.y, last);
      bool pillar = (!cabin && z < car->cabin) || fabsf(z + .278f) < .051f || z > car->nose + .587f;
      coating = pillar ? METALLIC : GLASS;
      panel(a, b, c, d, t3_color_hex(pillar ? car->paint : 0x192536));
      for (int j = 0; j < 10; j++) {
        float u = j * .1f, v = u + .1f;
        bool paint = cabin || j == 9 || z > car->nose + .678f || z < car->cabin - .74f;
        coating = paint ? METALLIC : GLASS;
        panel(roofPoint(car, side, last, u), roofPoint(car, side, z, u), roofPoint(car, side, z, v),
              roofPoint(car, side, last, v), t3_color_hex(paint ? car->paint : 0x1a2531));
      }
      if (!cabin) {
        coating = TYRE;
        rod(a, b, .017f, .017f, 0x141415, 6);
      }
      last = z;
    }
    last = -1.84f;
    coating = CHROME;
    rod(PT(side * .844f, .888f, -1.211f), PT(side * .844f, .888f, .989f), .012f, .012f, 0x818385, 7);
    coating = TYRE;
    float z = car->nose + .38f;
    rod(PT(side * .796f, .932f, z), PT(side * 1.013f, 1.010f, z), .021f, .028f, 0x15131b, 7);
    coating = METALLIC;
    rod(PT(side * .934f, 1.027f, z), PT(side * 1.081f, 1.027f, z), .054f, .046f, car->paint, 10);
    coating = TYRE;
    for (int j = 0; j < (car->style == 1 ? 2 : 1); j++)
      block(side * .868f, .73f, -.09f - j * .771f, .016f, .022f, .098f, 0x201e22);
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

static void lamp(float x, float y, float z, float radius) {
  coating = CHROME;
  rod(PT(x, y, z), PT(x, y, z + .033f), radius, radius * .91f, 0x534b46, 20);
  coating = LAMP;
  rod(PT(x, y, z + .034f), PT(x, y, z + .051f), radius * .84f, radius * .64f, 0xffd18a, 20);
  rod(PT(x, y, z + .051f), PT(x, y, z + .056f), radius * .56f, radius * .43f, 0xffecc5, 18);
}
static void fascia(const Car *car) {
  coating = TYRE;
  float lift = .036f * car->style;
  block(0, .599f + lift, 2.096f, .71f, .109f, .034f, 0x131019);
  block(0, .286f, 2.107f, .667f, .076f, .031f, 0x211e23);
  coating = CHROME;
  for (int i = 0; i < 6; i++) {
    float y = .521f + lift + .028f * i;
    rod(PT(-.357f, y, 2.135f), PT(.357f, y, 2.135f), .006f, .006f, 0x938780, 6);
  }
  for (int i = -7; i <= 7; i++) {
    float x = i * .076f;
    rod(PT(x, .241f, 2.142f), PT(x, .337f, 2.142f), .004f, .004f, 0x645c5a, 5);
  }
  for (int side = -1; side <= 1; side += 2) {
    coating = METALLIC;
    rod(PT(side * .673f, .429f, 2.127f), PT(side * .812f, .434f, 2.034f), .06f, .062f, car->paint, 9);
    rod(PT(0, .429f, 2.127f), PT(side * .673f, .429f, 2.127f), .06f, .06f, car->paint, 9);
    if (car->style == 2 || car->style == 1) {
      lamp(side * .473f, .611f + lift, 2.133f, .083f);
      lamp(side * .642f, .611f + lift, 2.133f, .085f);
    } else {
      coating = CHROME;
      block(side * .539f, .603f + lift, 2.132f, .167f, .073f, .009f, 0x89746c);
      lamp(side * .471f, .6f + lift, 2.139f, .057f);
      lamp(side * .614f, .6f + lift, 2.139f, .054f);
      coating = LAMP;
      block(side * .546f, .67f + lift, 2.143f, .161f, .008f, .007f, 0xefbc8c);
      block(side * .694f, .61f + lift, 2.143f, .013f, .064f, .006f, 0xff7225);
    }
    coating = LAMP;
    block(side * .719f, .61f + lift, 2.124f, .023f, .058f, .011f, 0xd05312);
    block(side * .575f, .682f, -2.112f, .173f, .063f, .019f, 0xab1910);
    coating = TYRE;
    rod(PT(side * .702f, .183f, 2.108f), PT(side * .855f, .214f, 1.795f), .025f, .031f, 0x151018, 9);
    rod(PT(0, .181f, 2.108f), PT(side * .702f, .183f, 2.108f), .021f, .026f, 0x151018, 9);
  }
  coating = CHROME;
  block(0, .422f, 2.198f, .193f, .058f, .012f, 0xd6cac2);
  coating = TYRE;
  for (int i = 0; i < 6; i++)
    block(-.132f + i * .052f, .422f, 2.212f, .012f, .028f, .003f, 0x242228);
  coating = CHROME;
  rod(PT(0, .616f + lift, 2.139f), PT(0, .616f + lift, 2.146f), .043f, .043f, 0xf8ede3, 4);
}

static void tyre(int side, int spokes) {
  float ring[] = {.664f, .691f, .846f, .893f, .909f, .913f, .915f, .918f, .92f};
  float size[] = {.263f, .319f, .319f, .304f, .269f, .212f, .201f, .186f, .058f};
  coating = TYRE;
  for (int i = 0; i < 8; i++) {
    if (i == 5)
      coating = CHROME;
    if (i == 7)
      coating = TYRE;
    rod(PT(side * ring[i], 0, 0), PT(side * ring[i + 1], 0, 0), size[i], size[i + 1],
        i <= 4   ? 0x19161b
        : i == 7 ? 0x29272c
                 : 0xb3aea9,
        30);
  }
  coating = CHROME;
  for (int k = 0; k < spokes; k++) {
    float a = k * 6.28318531f / spokes;
    rod(PT(side * .943f, .034f * cosf(a), .034f * sinf(a)),
        PT(side * .933f, .202f * cosf(a + .17f), .202f * sinf(a + .17f)), .024f, .015f, 0xc8bdb8, 6);
  }
  rod(PT(side * .934f, 0, 0), PT(side * .953f, 0, 0), .052f, .043f, 0xa8a198, 14);
}
static void sedan(int i) {
  parent = cars[i] = mount((t3_object *)world, 0, 0, 0);
  material(AUTO);
  const Car *car = &fleet[i];
  bodywork(car);
  roof(car);
  fascia(car);
  flush();
  for (int k = 0; k < 2; k++) {
    parent = wheel[i][k] = mount(cars[i], 0, .319f, (k ? 1 : -1) * car->base);
    for (int side = -1; side <= 1; side += 2)
      tyre(side, 5 + car->style);
    flush();
  }
  coating = 0;
}
static void rollCar(int i, float station) {
  for (int k = 0; k < 2; k++) {
    wheel[i][k]->visible = cars[i]->visible;
    t3_object_set_rotation(wheel[i][k], -station / .319f, 0, 0);
  }
}
