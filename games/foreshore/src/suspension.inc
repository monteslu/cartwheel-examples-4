// Independent wheels turn about their own kingpins. Hollow outer rings
// leave the vented rotor and dark barrel visible through the spokes.
static P treadAt(float w, float radius, float angle, int side) {
  return PT(w * side, cosf(angle) * radius, sinf(angle) * radius);
}
static void lip(int side, float x, float a, float u, float b, unsigned colour) {
  P p = treadAt(x, a, 0, side), q = treadAt(u, b, 0, side);
  for (int j = 1; j <= 32; j++) {
    float angle = 6.28318531f * j / 32;
    P r = treadAt(x, a, angle, side), s = treadAt(u, b, angle, side);
    panel(p, q, s, r, t3_color_hex(colour));
    p = r;
    q = s;
  }
}
// A brake caliper is fixed to the steering knuckle. The cross-drilled
// disc and rim turn together inside it as the spring compresses.
static t3_object *rotor[CARS][4];
static void brake(int side, bool rear, int style) {
  float z = rear ? .132f : -.132f;
  coating = LINING;
  unsigned paint = style == 1 ? 0x767670 : style == 2 ? 0xf8ba41 : 0xce4231;
  cushion(PT(.052f * side, 0, z), PT(.026f, .079f, .042f), paint, 9, 14);
  coating = TYRE;
  for (int k = -1; k <= 1; k += 2) {
    P p = PT(.064f * side, k * .039f, z);
    rod(p, add(p, PT(.013f * side, 0, 0)), .011f, .01f, 0x2a2326, 6);
  }
}
static void tyre(int side, int spokes) {
  static const float section[][2] = {{-.127f, .185f}, {-.126f, .278f}, {-.107f, .311f}, {-.083f, .319f},
                                     {.069f, .319f},  {.089f, .314f},  {.106f, .296f},  {.117f, .268f},
                                     {.122f, .247f},  {.118f, .229f},  {.109f, .212f}};
  coating = SIDEWALL;
  for (unsigned i = 1; i < sizeof section / sizeof *section; i++) {
    const float *a = section[i - 1], *b = section[i];
    lip(side, a[0], a[1], b[0], b[1], i > 4 ? 0x1a1718 : 0x12131b);
  }
  coating = TYRE;
  for (int k = 0; k < 4; k++)
    lip(side, -.067f + k * .041f, .3192f, -.061f + k * .041f, .3192f, 0x05060b);
  lip(side, .117f, .263f, .12f, .256f, 0x27252a);
  lip(side, .121f, .246f, .122f, .244f, 0x332c29);
  lip(side, .109f, .212f, .109f, .186f, 0x473d38);
  rod(PT(side * -.112f, 0, 0), PT(side * .036f, 0, 0), .203f, .193f, 0x15141b, 24);
  coating = CHROME;
  lip(side, .078f, .195f, .115f, .198f, 0x665f5a);
  lip(side, .116f, .214f, .123f, .21f, 0xd9cec1);
  lip(side, .123f, .21f, .12f, .197f, 0xaba49c);
  rod(PT(side * .036f, 0, 0), PT(side * .057f, 0, 0), .16f, .162f, 0x706562, 28);
  for (int i = 0; i < 2; i++)
    lip(side, .058f, .134f + .012f * i, .058f, .139f + .012f * i, 0x463e40);
  coating = TYRE;
  for (int j = 0; j < 16; j++) {
    float a = .392699082f * j;
    for (int k = 0; k < 3; k++) {
      float angle = a + .053f * k, r = .123f + .013f * k;
      panel(treadAt(.059f, r - .003f, angle - .024f, side), treadAt(.059f, r - .003f, angle + .024f, side),
            treadAt(.059f, r + .003f, angle + .024f, side), treadAt(.059f, r + .003f, angle - .024f, side),
            t3_color_hex(0x272426));
    }
  }
  coating = CHROME;
  for (int k = 0; k < spokes; k++) {
    float a = 6.28318531f * k / spokes;
    P near = treadAt(.114f, .053f, a, side);
    P p = treadAt(.092f, .157f, a + .129f, side);
    rod(near, p, .029f, .019f, 0xc4b7a5, 7);
    for (int i = -1; i <= 1; i += 2)
      rod(treadAt(.094f, .142f, a + .103f, side), treadAt(.109f, .208f, a + .13f + i * .108f, side), .019f,
          .013f, 0xf3e7cc, 6);
  }
  rod(PT(side * .085f, 0, 0), PT(side * .127f, 0, 0), .072f, .057f, 0x897e75, 16);
  rod(PT(side * .127f, 0, 0), PT(side * .132f, 0, 0), .034f, .03f, 0x2f282b, 14);
  for (int j = 0; j < 5; j++) {
    float a = 1.25663706f * j;
    rod(treadAt(.125f, .044f, a, side), treadAt(.133f, .044f, a, side), .009f, .008f, 0xffeec5, 6);
  }
}
static void sedan(int i) {
  parent = cars[i] = mount((t3_object *)world, 0, 0, 0);
  material(AUTO);
  const Car *car = &fleet[i];
  bodywork(car);
  cabin(car, i);
  roof(car, false);
  roofLoad(car, i);
  fascia(car, i);
  material(GLAZING);
  roof(car, true);
  for (int sign = -1; sign <= 1; sign += 2) {
    lamps(car, sign, .019f * car->style, true);
    tailLens(car, sign, true);
  }
  material(AUTO);
  mountBlades(i);
  for (int k = 0; k < 4; k++) {
    parent = wheel[i][k] = mount(cars[i], 0, 0, 0);
    brake(k % 2 ? 1 : -1, k >= 2, car->style);
    flush();
    parent = rotor[i][k] = mount(wheel[i][k], 0, 0, 0);
    tyre(k % 2 ? 1 : -1, 5 + car->style);
    flush();
  }
  coating = 0;
}
static void rollCar(int i, float station) {
  // Locate each suspension mount on the crowned, banked pavement.
  float x = lane(i);
  P base = at(station, x, .0015f), up = unit(slope(station, x));
  P ahead = unit(t3_vec3_sub(at(station - 1, x, 0), at(station + 1, x, 0)));
  P right = unit(cross(up, ahead));
  float yaw = heading(station) - heading(station - 2 * fleet[i].base);
  for (int k = 0; k < 4; k++) {
    t3_object *part = wheel[i][k];
    part->visible = cars[i]->visible;
    if (!part->visible)
      continue;
    float side = k % 2 ? .791f : -.791f;
    float z = k < 2 ? fleet[i].base : -fleet[i].base;
    P seat = add(base, add(mul(ahead, z), mul(right, side)));
    float roadY = surfaceHeight(-seat.z, seat.x - road(-seat.z));
    float travel = fmaxf(-.054f, fminf(.054f, (roadY - seat.y) / up.y));
    t3_object_set_position(part, side, .316f + travel, z);
    t3_quat pivot = t3_quat_from_axis_angle(PT(0, 1, 0), k < 2 ? yaw : 0);
    t3_quat spin = t3_quat_from_axis_angle(PT(1, 0, 0), -station / .319f);
    t3_object_set_quaternion(part, pivot);
    t3_object_set_quaternion(rotor[i][k], spin);
  }
}
static void groundWheels(int i, bool active) {
  // The road, the two suits and their hardware receive the same pair
  // of moving lamps, at the exact pitch and height of the car body.
  const t3_mat4 *car = &cars[i]->matrix_world;
  P origin = PT(-5004, 0, 0), ahead = PT(0, 0, 1), right = PT(1, 0, 0);
  int style = fleet[i].style;
  float width = style == 0 ? .612f : style == 1 ? .535f : .468f;
  if (active) {
    origin = t3_vec3_apply_mat4(PT(0, .601f + .019f * style, 2.158f), car);
    ahead = t3_vec3_transform_direction(PT(0, 0, 1), car);
    right = t3_vec3_transform_direction(PT(1, 0, 0), car);
  }
  const char *receivers[] = {"fsseal", "fsleathers", "fsboard", "fszinc", "fsdrizzle"};
  for (unsigned k = 0; k < sizeof receivers / sizeof *receivers; k++) {
    cw_surface_set_global(receivers[k], "bulb", (float[]){origin.x, origin.y, origin.z, width}, 4);
    direction(receivers[k], "forward", ahead);
    direction(receivers[k], "lateral", right);
  }
  // The road shader is evaluated in world space. Centre every contact
  // patch on the corresponding wheel after both rotations and banking.
  P down = active ? mul(t3_vec3_transform_direction(PT(0, -1, 0), car), .319f) : PT(0, 0, 0);
  for (int k = 0; k < 2; k++) {
    P a = PT(-5004, 0, 2 - k * 3), b = PT(-5002, 0, 2 - k * 3);
    if (active) {
      a = add(t3_vec3_apply_mat4(PT(0, 0, 0), &wheel[i][2 * k]->matrix_world), down);
      b = add(t3_vec3_apply_mat4(PT(0, 0, 0), &wheel[i][2 * k + 1]->matrix_world), down);
    }
    cw_surface_set(seal, "fsseal", k ? "rearTyres" : "frontTyres", (float[]){a.x, a.z, b.x, b.z}, 4);
  }
}
