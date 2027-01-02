// Blend planted endpoints first. A direct blend between the tucked
// arms and open arms can put the wrist only a few centimetres from
// its elbow. Solve the elbow and knee on the circle where the two
// bone lengths meet, then bring each sleeve and trouser leg along
// before blending the wrinkles and occlusion from the source poses.
static float kneeError, elbowError;
typedef struct {
  int root, bend, tip;
} Chain;
static const Chain limbs[] = {{1, 3, PALM_L}, {2, 4, PALM_R}, {5, KNEE_L, FRONT}, {6, KNEE_R, REAR}};
static float spanSquared(P a, P b) {
  P v = t3_vec3_sub(a, b);
  return dot(v, v);
}
// The elbow can swing nearly half a turn between a tucked shoulder and
// a glove on the road. Averaging its position can pass right through
// the line of the arm and flip the elbow in one frame. Transport the
// bend directions to a common axis and blend their signed angles.
typedef struct {
  P axis, up, side;
  float angle[POSES];
} Swing;
static Swing arms[2];
static P carryBend(P direction, P from, P to) {
  float length = 1 + dot(from, to);
  return t3_vec3_sub(direction, mul(add(from, to), dot(direction, to) / fmaxf(length, .0001f)));
}
static void armAngles(const P *joints) {
  for (int arm = 0; arm < 2; arm++) {
    Swing *f = arms + arm;
    f->axis = unit(PT(arm ? -.7f : .7f, -.32f, .58f));
    f->up = unit(t3_vec3_sub(PT(0, 0, 1), mul(f->axis, f->axis.z)));
    f->side = cross(f->axis, f->up);
    const Chain *c = limbs + arm;
    for (int i = 0; i < POSES; i++) {
      const P *p = joints + i * PIVOTS;
      P axis = unit(t3_vec3_sub(p[c->tip], p[c->root]));
      P bend = t3_vec3_sub(p[c->bend], p[c->root]);
      P pole = t3_vec3_sub(bend, mul(axis, dot(axis, bend)));
      P reference = carryBend(pole, axis, f->axis);
      f->angle[i] = atan2f(dot(reference, f->side), dot(reference, f->up));
    }
  }
}
static P elbowPole(int arm, P axis, float stance, const float *weights) {
  const Swing *f = &arms[arm];
  float angle = 0;
  for (int i = 0; i < POSES; i++)
    angle += f->angle[i] * weights[i];
  P bend = add(mul(f->up, cosf(angle)), mul(f->side, sinf(angle)));
  return mirrorStance(carryBend(bend, f->axis, mirrorStance(axis, stance)), stance);
}
static void hinge(P *target, const P *bind, int limb, const float *weights, float stance) {
  int a = limbs[limb].root, k = limbs[limb].bend, b = limbs[limb].tip;
  P v = t3_vec3_sub(target[b], target[a]);
  float length = sqrtf(dot(v, v));
  P axis = mul(v, 1 / length);
  float upper = spanSquared(bind[a], bind[k]), lower = spanSquared(bind[k], bind[b]);
  float along = (upper - lower + length * length) * .5f / length;
  P radial = limb < 2 ? elbowPole(limb, axis, stance, weights) : t3_vec3_sub(target[k], target[a]);
  radial = t3_vec3_sub(radial, mul(axis, dot(radial, axis)));
  if (dot(radial, radial) < .000001f)
    radial = cross(axis, fabsf(axis.y) < .85f ? PT(0, 1, 0) : PT(0, 0, 1));
  P end = add(target[a], mul(axis, along));
  target[k] = add(end, mul(unit(radial), sqrtf(fmaxf(0, upper - along * along))));
  float error = fmaxf(fabsf(sqrtf(upper) - sqrtf(spanSquared(target[a], target[k]))),
                      fabsf(sqrtf(lower) - sqrtf(spanSquared(target[k], target[b]))));
  if (limb < 2)
    elbowError = fmaxf(elbowError, error);
  else
    kneeError = fmaxf(kneeError, error);
}
static P articulate(Rig *r, Pose *pose, const float *weights, float stance, const Carve *load) {
  P *joint = pose->joint;
  for (int i = 0; i < POSES; i++)
    if (weights[i] > .00001f)
      for (int j = 0; j < PIVOTS; j++)
        joint[j] = add(joint[j], mul(mirrorStance(r->joint[i * PIVOTS + j], stance), weights[i]));
  P move = {0};
  if (load) {
    float free =
        1 - weights[4] - weights[5] - weights[6] - weights[7] - weights[8] - weights[9] - weights[10];
    // Sink when the rail takes the load. Momentum carries the hips
    // through a quick reversal while the front foot checks the deck.
    move = mul(PT(.051f * (load->rail - load->torso), -.054f * load->pump - .016f * load->pitch,
                  -.041f * load->pitch),
               free);
    for (int j = 0; j < PIVOTS; j++)
      if (j != FRONT && j != REAR)
        joint[j] = add(joint[j], move);
  }
  // The right hand swings under the elbow on its way behind the
  // back. The left comes around the outside to close the tuck.
  float open = 4 * weights[1] * (1 - weights[1]);
  joint[PALM_L] = add(joint[PALM_L], mul(PT(.08f * stance, .03f, .01f), open));
  joint[PALM_R] = add(joint[PALM_R], mul(PT(-.10f * stance, -.13f, -.04f), open));
  for (int i = 0; i < 4; i++)
    hinge(joint, r->joint, i, weights, stance);
  return move;
}
typedef struct {
  P axis[3], offset;
  t3_quat turn;
} Fit;
static inline P redirect(const Fit *f, P p) {
  return add(add(mul(f->axis[0], p.x), mul(f->axis[1], p.y)), mul(f->axis[2], p.z));
}
static Fit rotateBone(P a, P b, P u, P v) {
  P source = unit(t3_vec3_sub(b, a)), target = unit(t3_vec3_sub(v, u));
  P axis = cross(source, target);
  float cosine = dot(source, target);
  if (cosine < -.99999f)
    axis = unit(cross(source, fabsf(source.y) < .85f ? PT(0, 1, 0) : PT(0, 0, 1)));
  t3_quat turn = t3_quat_normalize((t3_quat){axis.x, axis.y, axis.z, 1 + cosine});
  Fit f = {.turn = turn};
  f.axis[0] = t3_vec3_apply_quat(PT(1, 0, 0), turn);
  f.axis[1] = t3_vec3_apply_quat(PT(0, 1, 0), turn);
  f.axis[2] = t3_vec3_apply_quat(PT(0, 0, 1), turn);
  f.offset = t3_vec3_sub(u, redirect(&f, a));
  return f;
}
static void fitPose(Fit fit[4][2], Pose *pose, const P *bind, int frame, float stance) {
  P *to = pose->joint;
  for (int i = 0; i < 4; i++) {
    int a = limbs[i].root, k = limbs[i].bend, b = limbs[i].tip;
    P upper = mirrorStance(bind[a], stance), bend = mirrorStance(bind[k], stance),
      lower = mirrorStance(bind[b], stance);
    fit[i][0] = rotateBone(upper, bend, to[a], to[k]);
    fit[i][1] = rotateBone(bend, lower, to[k], to[b]);
    pose->cuff[i][frame] = fit[i][1].turn;
    if (i >= 2)
      pose->guard[i - 2][frame] = t3_quat_slerp(fit[i][0].turn, fit[i][1].turn, .5f);
  }
}
static inline void fitCloth(const Fit fit[4][2], const uint8_t *skin, P move, P *p, P *n) {
  int part = skin[0] - 2;
  P point = add(*p, move);
  if ((unsigned)part < 4 && skin[1]) {
    float alpha = skin[1] / 255.f;
    P normal = mul(*n, 1 - alpha);
    point = mul(point, 1 - alpha);
    float lower = fminf(alpha, skin[2] / 255.f);
    for (int i = 0; i < 2; i++) {
      float w = i ? lower : alpha - lower;
      if (w <= 0)
        continue;
      const Fit *f = &fit[part][i];
      point = add(point, mul(add(redirect(f, *p), f->offset), w));
      normal = add(normal, mul(redirect(f, *n), w));
    }
    *n = normal;
  }
  *p = point;
}
