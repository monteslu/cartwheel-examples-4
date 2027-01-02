// The evening packet runs north on the deep side of the skerries. The
// bow wave, screw wake and their weathering follow the stern in world space.
static t3_object *ferry;
static void buildPacket(void) {
  material(MARINE);
  waterlinePaint();
  parent = ferry = mount((t3_object *)world, 0, 0, 0);
  static const float stations[][3] = {
      {33.1f, 5.46f, 4.01f},   {31.1f, 6.28f, 4.28f},   {24.0f, 6.69f, 4.41f},
      {10.5f, 6.83f, 4.38f},   {-11.27f, 6.83f, 4.61f}, {-18.71f, 6.72f, 4.81f},
      {-24.91f, 5.81f, 5.39f}, {-29.38f, 4.02f, 6.14f}, {-33.73f, .039f, 6.53f}};
  static const unsigned paint[] = {0x8a271c, 0x11324e, 0xf7be53, 0xefe1cf};
  P a[2][5], b[2][5];
  for (int i = 0; i < 9; i++) {
    const float *station = stations[i];
    float z = station[0], y = station[2], w = station[1];
    for (int k = 0; k < 2; k++) {
      float x = k ? w : -w;
      b[k][0] = PT(x * .782f, -.17f, z * .932f);
      b[k][1] = PT(x * .917f, .723f, z * .976f);
      b[k][2] = PT(x * .986f, 2.71f, z * .998f);
      b[k][3] = PT(x * .987f, 3.08f, z * .999f);
      b[k][4] = PT(x, y, z);
      if (i)
        for (int m = 0; m < 4; m++)
          panel(a[k][m], a[k][m + 1], b[k][m + 1], b[k][m], t3_color_hex(paint[m]));
    }
    if (i) {
      panel(a[0][4], a[1][4], b[1][4], b[0][4], t3_color_hex(0x977050));
      for (int k = 0; k < 2; k++)
        rod(a[k][4], b[k][4], .148f, .128f, 0xd8beb0, 5);
    } else {
      for (int m = 0; m < 4; m++)
        panel(b[0][m], b[1][m], b[1][m + 1], b[0][m + 1], t3_color_hex(paint[m]));
    }
    memcpy(a, b, sizeof a);
  }
  unsigned cream = 0xede7de, navy = 0x122437, glass = 0x193044;
  block(0, 5.69f, 2, 5.74f, 1.61f, 22, cream);
  block(0, 6.15f, 2, 5.79f, .816f, 21.11f, glass);
  block(0, 7.28f, 1, 6.09f, .23f, 23.11f, cream);
  block(0, 8.3f, 1, 5.21f, 1.23f, 18.47f, cream);
  block(0, 8.69f, 1, 5.25f, .616f, 18.26f, glass);
  block(0, 10.34f, -13.75f, 5.71f, .91f, 4.64f, cream);
  block(0, 11.53f, -14.26f, 5.76f, .697f, 4.53f, glass);
  block(0, 12.28f, -14.39f, 6.13f, .172f, 4.78f, cream);
  block(0, 9.55f, 1, 5.48f, .16f, 19.47f, cream);
  block(0, 11.18f, 11.9f, 2.24f, 2.19f, 2.65f, 0xd14518);
  block(0, 13.71f, 12.14f, 2.27f, .49f, 2.53f, navy);
  rod(PT(0, 12, -13), PT(0, 20, -11), .341f, .126f, cream, 8);
  rod(PT(0, 12, -15), PT(0, 16, -12), .167f, .151f, cream, 6);
  rod(PT(-3.3f, 16.7f, -11.78f), PT(3.3f, 16.7f, -11.78f), .19f, .19f, navy, 5);
  for (int k = -1; k <= 1; k += 2) {
    rod(PT(2 * k, 12, -17), PT(0, 18, -11.5f), .081f, .081f, navy, 5);
    rod(PT(2 * k, 12, -12), PT(2 * k, 15.7f, -12), .104f, .104f, cream, 6);
    rod(PT(4.47f * k, 9.86f, 1.73f), PT(4.47f * k, 9.86f, 8.14f), .834f, .847f, 0xe95929, 8);
    for (int j = 0; j < 19; j++) {
      coating = IRON;
      block(k * 5.791f, 6.16f, 21.97f - 2.21f * j, .15f, .84f, .14f, cream);
      if (rand2(j + 211, k + 16) > -.32f) {
        coating = WINDOW_LIGHT;
        block(k * 5.797f, 6.17f, 20.81f - 2.21f * j, .053f, .472f, .743f, 0xf4bd77);
      }
    }
    coating = WINDOW_LIGHT;
    block(k * 5.92f, 11.43f, -15.83f, .318f, .353f, .441f, k < 0 ? 0xff2b09 : 0x44ed8a);
    block(k * 5.24f, 8.68f, -12.4f, .056f, .51f, 2.16f, 0xffce7c);
    coating = IRON;
  }
  coating = WINDOW_LIGHT;
  block(0, 20, -11, .417f, .366f, .394f, 0xffdcac);
  block(0, 6.88f, 24.38f, .516f, .48f, .256f, 0xfed493);
  flush();
  reflectGroup(ferry);
  t3_release(portPaint);
}
static void packetPosition(float time, bool upper) {
  // The upper race looks down on the shorter crossing inside the
  // islands. The harbour run uses the deep channel beyond them.
  // Replay and the takeover countdown use the source run clock.
  const float x = upper ? 592.f : 1174.5f, z = (upper ? 804.7f : 117.3f) - time * 7.19f;
  float phase = time * .978f - .71f;
  t3_object_set_position(ferry, x, -137.97f + .112f * sinf(phase), z);
  t3_object_set_rotation(ferry, .00617f * cosf(phase), 0, .0123f * sinf(.66f * phase));
  ferry->visible = z > -1067;
  cw_surface_set(sea, "fscoast", "packet", (float[]){x, z}, 2);
}
