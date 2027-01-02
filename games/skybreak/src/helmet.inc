// The crown, straps and goggles share one rigid bind mesh. Use the
// exact phase and stance weights of the neck in sbride. Blending four
// transforms is linear in each bind vertex, including the fork between
// a crouch (positive stance) and an aero fold (negative stance).
static t3_mat4 helmetPose(const t3_mat4 *poses, int frame, int next, float mix, float stance, P neck,
                          const float lean[4]) {
  int step = stance < 0 ? 2 * PEDAL_SAMPLES : PEDAL_SAMPLES;
  float w = fabsf(stance);
  t3_mat4 local;
  for (int i = 0; i < 16; ++i) {
    float a = poses[frame].e[i], b = poses[next].e[i];
    float c = poses[frame + step].e[i], d = poses[next + step].e[i];
    local.e[i] = (a + mix * (b - a)) * (1 - w) + (c + mix * (d - c)) * w;
  }
  // Yaw around the neck, then lean around a pivot 1.1 m up the
  // spine. Only the translation column receives the pivot offsets.
  for (int i = 0; i < 16; i += 4) {
    float point = local.e[i + 3];
    float x = local.e[i] - point * neck.x, z = local.e[i + 2] - point * neck.z;
    float yaw = x * lean[0] + z * lean[1] + point * neck.x;
    float y = local.e[i + 1] - point * 1.1f;
    local.e[i] = yaw * lean[2] - y * lean[3];
    local.e[i + 1] = yaw * lean[3] + y * lean[2] + point * 1.1f;
    local.e[i + 2] = z * lean[0] - x * lean[1] + point * neck.z;
  }
  return local;
}
