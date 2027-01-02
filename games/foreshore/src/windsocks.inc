// A roadside windsock shows what the gust will do a few seconds
// before the board reaches it. Use exactly the local force and replay
// tick that act on a rider, including the quieter air by the towers.
static const struct {
  float s, x, h, length, radius;
  unsigned safety;
} windPosts[] = {
    {-580.17f, 4.27f, 4.19f, 2.143f, .316f, 0xff4816},
    {-536.16f, -4.27f, 3.27f, 2.447f, .344f, 0xff7411},
    {-472.5f, 4.27f, 4.39f, 2.251f, .297f, 0xf13d19},
};
enum {
  SOCKS = sizeof windPosts / sizeof *windPosts,
  HOOPS = 25,
  RING_STEPS = 18,
  RING_STRIDE = RING_STEPS + 1,
  SLEEVE = (HOOPS + 1) * RING_STRIDE,
  SOCK_VERTICES = SOCKS * SLEEVE
};
static t3_attribute *windShape, *windFold;
static P swivel[SOCKS];
static void indicateWind(int tick) {
  P *positions = windShape->array, *normals = windFold->array;
  for (int k = 0; k < SOCKS; k++) {
    float gust = passWind(windPosts[k].s, tick), air = ease((gust - .34f) / 4.4f);
    float phase = tick / 60.f * (9.41f + .241f * k) + windPosts[k].s * .047f;
    float angle = .234f + .311f * sinf(.161f * phase) + .164f * sinf(.439f * phase);
    P origin = swivel[k];
    for (int i = 0; i <= HOOPS; i++) {
      float u = i / (float)HOOPS;
      float flick = phase - 6.903f * u;
      float pitch = u * (-1.261f + .993f * air + .211f * sinf(flick) + .176f * sinf(1.93f * flick));
      float yaw = u * (angle + .186f * sinf(flick + .61f) + .089f * sinf(2.73f * flick - .416f));
      P tangent = PT(-cosf(yaw) * cosf(pitch), sinf(pitch), sinf(yaw) * cosf(pitch));
      P z = PT(sinf(yaw), 0, cosf(yaw)), up = cross(tangent, z);
      if (i)
        origin = add(origin, mul(tangent, windPosts[k].length / HOOPS));
      float radius = windPosts[k].radius * (1 - .593f * u);
      for (int j = 0; j <= RING_STEPS; j++) {
        float a = 6.2831853f * (j % RING_STEPS) / RING_STEPS;
        float crease = u * (.071f * sinf(flick + 3 * a) + .087f * sinf(flick * 1.86f + 7 * a) -
                            .139f * sinf(a * 2 + .27f * phase));
        P radial = add(mul(up, cosf(a)), mul(z, sinf(a)));
        int at = SLEEVE * k + i * RING_STRIDE + j;
        positions[at] = add(origin, mul(radial, radius * (1 + crease)));
      }
    }
    for (int i = 0; i <= HOOPS; i++)
      for (int j = 0; j <= RING_STEPS; j++) {
        int at = SLEEVE * k + i * RING_STRIDE + j;
        P length =
            t3_vec3_sub(positions[at + (i < HOOPS) * RING_STRIDE], positions[at - (i > 0) * RING_STRIDE]);
        P arc = t3_vec3_sub(positions[at + (j < RING_STEPS ? 1 : 1 - RING_STEPS)],
                            positions[at + (j ? -1 : RING_STEPS - 1)]);
        normals[at] = unit(cross(length, arc));
      }
  }
  windShape->version++;
  windFold->version++;
}
static void makeWindsocks(void) {
  static uint32_t faces[SOCKS * HOOPS * RING_STEPS * 6];
  static t3_vec4 print[SOCK_VERTICES];
  static Tint base[SOCK_VERTICES], trim[SOCK_VERTICES], pip[SOCK_VERTICES];
  int count = 0;
  for (int k = 0; k < SOCKS; k++) {
    P a = trussAt(windPosts[k].s, windPosts[k].x, .105f);
    P head = add(a, PT(0, windPosts[k].h, 0));
    coating = POST;
    rod(a, head, .064f, .03f, 0xb8c8ba, 10);
    rod(a, add(a, PT(0, .253f, 0)), .16f, .12f, 0x303c42, 8);
    coating = CAP_SCREW;
    rod(add(head, PT(0, -.089f, 0)), add(head, PT(0, .1f, 0)), .071f, .051f, 0x716a61, 9);
    P neck = swivel[k] = add(head, PT(-.416f, 0, 0));
    for (int j = 0; j < RING_STEPS; j++) {
      float theta = j * 6.2831853f / RING_STEPS, phi = (j + 1) * 6.2831853f / RING_STEPS;
      float r = windPosts[k].radius;
      P p = add(neck, PT(0, r * cosf(theta), r * sinf(theta)));
      P q = add(neck, PT(0, r * cosf(phi), r * sinf(phi)));
      rod(p, q, .017f, .017f, 0xa6784d, 5);
      if (j % 6 == 0)
        rod(head, p, .012f, .014f, 0xede3c7, 5);
    }
    for (int i = 0; i <= HOOPS; i++)
      for (int j = 0; j <= RING_STEPS; j++) {
        int a = k * SLEEVE + i * RING_STRIDE + j;
        print[a] = (t3_vec4){i / (float)HOOPS, j / (float)RING_STEPS, k + FLAGS, 3};
        base[a] = t3_color_hex(windPosts[k].safety);
        trim[a] = t3_color_hex(0xfff6dc);
        pip[a] = t3_color_hex(0x953b24);
        if (i < HOOPS && j < RING_STEPS) {
          uint32_t face[] = {a, a + 1, a + RING_STRIDE, a + 1, a + RING_STRIDE + 1, a + RING_STRIDE};
          memcpy(&faces[count], face, sizeof face);
          count += 6;
        }
      }
  }
  _Static_assert(SOCK_VERTICES <= MAXV, "Increase capacity for more windsocks");
  hangCloth(spanGroup, &windShape, &windFold, faces, count, SOCK_VERTICES, print, base, trim, pip);
  indicateWind(0);
}
