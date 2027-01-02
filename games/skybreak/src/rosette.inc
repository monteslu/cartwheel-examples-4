// One seed per patch, one inclination and scale per root. Inner leaves
// grow straight up. Four older leaves curve back towards the ground.
enum { SMALL_BLADES = 13, ARCHES = 4, ROSETTE = 3 * SMALL_BLADES + 9 * ARCHES };
static void crownLeaves(P blade[ROSETTE], P normal[ROSETTE], t3_vec4 data[ROSETTE]) {
  int k = 0;
  for (int j = 0; j < SMALL_BLADES + ARCHES; ++j) {
    float age = (j + rnd()) / (SMALL_BLADES + ARCHES);
    float a = j * 2.39996f + .73f * rnd();
    P axis = PT(cosf(a), 0, sinf(a));
    P edge = PT(-axis.z, 0, axis.x);
    float wide = .024f + .028f * rnd();
    float start = .012f + .184f * age;
    float end = start + .12f + (.62f + .48f * rnd()) * age;
    float height = (.76f + .57f * rnd()) * (1 - .53f * age * age);
    float id = (j + rnd()) / (SMALL_BLADES + ARCHES);
    // The oldest leaves dip back towards the ground beyond the fold.
    P base = mul(axis, start), tip = add(mul(axis, end), PT(0, height, 0));
    P middle = add(mul(add(base, tip), .46f), PT(0, .31f + .27f * age, 0));
    P shape[5] = {add(base, mul(edge, wide)), add(base, mul(edge, -wide)),
                  add(middle, mul(edge, .71f * wide)), add(middle, mul(edge, -.71f * wide)), tip};
    static const int flat[] = {0, 1, 4}, folded[] = {0, 1, 2, 2, 1, 3, 3, 4, 2};
    const int *faces = j < SMALL_BLADES ? flat : folded;
    for (int i = 0; i < (j < SMALL_BLADES ? 3 : 9); ++i) {
      int at = faces[i];
      blade[k] = shape[at];
      normal[k] = PT(0, 1, 0);
      data[k++] = (t3_vec4){at == 4    ? 0
                            : (at & 1) ? -1
                                       : 1,
                            at == 4  ? 1
                            : at < 2 ? 0
                                     : .51f,
                            at == 4  ? height
                            : at < 2 ? 0
                                     : .38f * height,
                            id};
    }
  }
}
static P tyreStroke(P normal, P downhill) {
  return add(mul(downhill, .78f), mul(normal, -.86f));
}
