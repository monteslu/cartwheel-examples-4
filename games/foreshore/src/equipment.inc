// The key poses describe the motion of the joints and folds of the
// garment. A hard slider, helmet or sole moves as a unit. Blend the
// orientation of each one at its own pivot, then rotate the original
// profile. This also preserves the moulded normals under hard light.
static float soleGap, soleShift;
static t3_quat shellTurn(const Shell *s, const float *weight, float stance, const t3_quat *fit) {
  t3_quat a = {0};
  for (int i = 0; i < POSES; i++) {
    if (weight[i] <= .00001f)
      continue;
    t3_quat q = s->orientation[i];
    q.y *= stance;
    q.z *= stance;
    if (fit)
      q = t3_quat_multiply(fit[i], q);
    a.x += weight[i] * q.x;
    a.y += weight[i] * q.y;
    a.z += weight[i] * q.z;
    a.w += weight[i] * q.w;
  }
  return t3_quat_normalize(a);
}
static P mirrorStance(P point, float stance) {
  point.x *= stance;
  return point;
}
// Project the sole onto the actual 160 by 8 panels of the maple
// laminate, including the wheel wells and the two raised tips.
static float topOfDeck(P p, float flex) {
  static float width[161], kick[161];
  if (!width[80]) {
    for (int j = 0; j <= 160; j++) {
      float z = .503f * (j - 80) / 80;
      width[j] = deckWidth(z);
      kick[j] = depthAt(z, 0);
    }
  }
  float along = 80 + 80 / .503f * p.z;
  if (along < 0 || along >= 160)
    return -1;
  int row = (int)along;
  float near = .503f * (row - 80) / 80, far = .503f * (row - 79) / 80;
  float t = (p.z - near) / (far - near);
  float w = width[row] + (width[row + 1] - width[row]) * t;
  float u = p.x / w;
  if (fabsf(u) > 1)
    return -1;
  // laminate splits each trapezoid from its left corner to the
  // right corner of the next row. Use that diagonal at the wells.
  float k = fminf(.75f, floorf(u * 4) * .25f);
  float dx = p.x - k * w, cut = t * .25f * width[row + 1];
  float across = dx <= cut ? dx / width[row + 1] : t * .25f + (dx - cut) / width[row];
  float a = kick[row] - deflection(near, flex), b = kick[row + 1] - deflection(far, flex);
  return a + (b - a) * t + .0033f * (k * k + (2 * k + .25f) * across);
}
static float plantSole(Rig *r, const Shell *s, const Pose *pose, t3_quat turn, float stance, float push,
                       float *contact) {
  int foot = s->bone - FRONT;
  P *position = r->positions->array;
  float low = 1;
  unsigned support = s->first;
  for (unsigned i = s->first; i < s->end; i++) {
    P p = position[i];
    if (p.y > .150f)
      continue;
    float top = topOfDeck(p, r->flex);
    if (top > 0 && p.y - top < low) {
      low = p.y - top;
      support = i;
    }
  }
  float swing = foot ? ease(push * 2) : 0;
  float lift = -fminf(.015f, fmaxf(-.024f, low)) * (1 - swing);
  for (unsigned i = s->first; i < s->end; i++)
    position[i].y += lift;
  if (swing < .00001f) {
    P point = position[support];
    soleGap = fmaxf(soleGap, fabsf(point.y - topOfDeck(point, r->flex)));
    soleShift = fmaxf(soleShift, fabsf(lift));
  }
  // Bring the shader's shoe shadow along with the actual heel and
  // forefoot. The trailing heel rises as the hips move forward.
  const float *marks = (const float *)r->poses;
  for (int m = 2 * foot; m < 2 * foot + 2; m++) {
    P mark = PT(marks[2 * m], .108f + marks[m + 8], marks[2 * m + 1]);
    P d = mirrorStance(t3_vec3_sub(mark, r->joint[s->bone]), stance);
    P p = add(pose->joint[s->bone], t3_vec3_apply_quat(d, turn));
    p.y += lift;
    float top = topOfDeck(p, r->flex);
    contact[m * 2] = p.x;
    contact[m * 2 + 1] = p.z;
    contact[m + 8] = p.y - (top > 0 ? top : .108f);
  }
  return lift;
}
static void mountEquipment(Rig *r, const Pose *pose, const float *weight, float stance, float *contact) {
  P *position = r->positions->array;
  t3_vec4 *normal = r->normals->array;
  float lift = 0;
  for (int j = 0; j < SHELLS; j++) {
    const Shell *part = &r->shell[j];
    int bone = part->bone;
    bool boot = bone == FRONT || bone == REAR;
    bool newJoint = !j || r->shell[j - 1].bone != part->bone;
    P root = pose->joint[bone];
    if (boot && !newJoint)
      root.y += lift;
    // A cuff follows the forearm or shin. The wrist can still roll
    // its puck flat and the toe can pivot without moving its tread.
    const t3_quat *fit = NULL;
    t3_quat base = pose->turn[bone];
    if (bone == KNEE_L || bone == KNEE_R)
      fit = pose->guard[bone - KNEE_L];
    else if ((bone == PALM_L || bone == PALM_R) && newJoint)
      fit = pose->cuff[bone - PALM_L];
    else if (boot && !newJoint && r->shell[j + 1].bone == part->bone) {
      fit = pose->cuff[2 + bone - FRONT];
      base = pose->shin[bone - FRONT];
    }
    t3_quat turn = t3_quat_multiply(base, shellTurn(part, weight, stance, fit));
    for (unsigned i = part->first; i < part->end; i++) {
      P p = r->anchor[i];
      p.z = -p.z;
      p = mirrorStance(t3_vec3_sub(p, r->joint[bone]), stance);
      position[i] = add(root, t3_vec3_apply_quat(p, turn));
      const int8_t *n = r->hardNormals + 4 * (i - r->shell[0].first);
      P spun = t3_vec3_apply_quat(mul(PT(n[0] * stance, n[1], n[2]), 1 / 127.f), turn);
      normal[i].x = spun.x;
      normal[i].y = spun.y;
      normal[i].z = spun.z;
    }
    if (boot && newJoint)
      lift = plantSole(r, part, pose, turn, stance, weight[6] + weight[7] + weight[8] + weight[9], contact);
    if ((bone == PALM_L || bone == PALM_R) && !newJoint) {
      // The last two rows form the face of the 28-sided nylon pad.
      const P *edge = position + part->end - 58;
      P a = mul(t3_vec3_sub(edge[0], edge[14]), .5f);
      P b = mul(t3_vec3_sub(edge[7], edge[21]), .5f);
      P n = unit(cross(a, b));
      r->hand[bone - PALM_L] =
          (Palm){mul(add(edge[0], edge[14]), .5f), n.y < 0 ? mul(n, -1) : n, part->first, part->end};
    }
  }
}
