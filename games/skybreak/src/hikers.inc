#include "tailoring.inc"
// A single mesh for the hikers' upper bodies. Yaw follows the moving
// bike. Raising a hand rotates the shoulder, then the forearm about the
// transformed elbow. Evaluate from the rest pose for rewind and replay.
typedef struct {
  P shoulder, elbow;
  int upper, lower, end;
  bool wave;
} HikingArm;
typedef struct {
  float s, scale, offset, rate;
  P head, look, across;
  int hat, chin, face, jacket, pose;
  HikingArm arm[2];
  bool active;
} Hiker;
static Hiker hiker[160];
static int hikerCount;
static P initialPose[MAXV];
static t3_attribute *crowdJoints;
static P hinge(P p, P axis, float c, float s) {
  return add(add(mul(p, c), mul(cross(axis, p), s)), mul(axis, dot(axis, p) * (1 - c)));
}
static void moveCrowd(float station) {
  if (!crowdJoints)
    return;
  int begin = MAXV, end = 0;
  P *v = crowdJoints->array, bike = centerline(station);
  const P yawAxis = PT(0, -1, 0);
  float now = (float)(g.tick + g.fallTicks + titleTicks) / 60;
  for (int k = 0; k < hikerCount; k++) {
    Hiker *p = &hiker[k];
    float gap = station - p->s;
    bool near = fabsf(gap) < 61;
    if (!near && !p->active)
      continue;
    p->active = near;
    float nearby = turnProgress((61 - fabsf(gap)) / 18);
    float phase = now * p->rate + p->offset;
    float wake = turnProgress((36 - fabsf(gap - p->offset)) / 19) * nearby;
    float pulse = sinf(phase + .53f * sinf(.64f * phase));
    P toBike = t3_vec3_sub(bike, p->head);
    float bearing = atan2f(dot(toBike, p->across), dot(toBike, p->look));
    float yaw = nearby * (.087f * sinf(phase * .3f) + wake * fminf(.76f, fmaxf(-.76f, bearing)));
    float c = cosf(yaw), s = sinf(yaw);
    for (int i = p->chin; i < p->hat; i++)
      v[i] = add(p->head, hinge(t3_vec3_sub(initialPose[i], p->head), yawAxis, c, s));
    if (p->chin < begin)
      begin = p->chin;
    end = p->arm[1].end;
    for (int j = 0; j < 2; j++) {
      HikingArm arm = p->arm[j];
      float side = j ? 1 : -1;
      float wave = wake * sinf(phase + side * .61f + .17f * pulse);
      float upper = arm.wave ? side * (1.91f * (1 - wake) + .193f * wave) : .074f * nearby * pulse;
      float lower = arm.wave ? side * (2.79f * (1 - wake) + .56f * wave) : upper + .083f * nearby * pulse;
      if (p->pose == 0) {
        upper = .017f * nearby * pulse;
        lower = upper;
      }
      P axis = arm.wave ? p->look : p->across;
      c = cosf(upper);
      s = sinf(upper);
      P joint = arm.shoulder;
      P elbow = add(joint, hinge(t3_vec3_sub(arm.elbow, joint), axis, c, s));
      float aim = p->pose == 0 ? yaw * .89f : 0;
      float h = cosf(aim), w = sinf(aim);
      for (int i = arm.upper; i < arm.end; i++) {
        if (i == arm.lower) {
          c = cosf(lower);
          s = sinf(lower);
        }
        bool wrist = i >= arm.lower;
        P rel = t3_vec3_sub(initialPose[i], wrist ? arm.elbow : joint);
        P hand = add(wrist ? elbow : joint, hinge(rel, axis, c, s));
        if (p->pose == 0) {
          // Blend the aiming rotation in along the sleeve. Both lenses
          // and hands follow the gaze without opening the shoulder seam.
          P aimed = add(p->head, hinge(t3_vec3_sub(hand, p->head), yawAxis, h, w));
          float reach = dot(rel, rel) / (p->scale * p->scale);
          hand = betweenPoints(hand, aimed, wrist ? 1 : turnProgress((reach - .008f) / .052f));
        }
        v[i] = hand;
      }
    }
  }
  if (end > begin) {
    t3_attribute_add_update_range(crowdJoints, begin, end - begin);
    crowdJoints->version++;
  }
}
static void crowdMesh(void) {
  material(PLAIN);
  for (int i = 0; i < hikerCount; i++) {
    Hiker *p = &hiker[i];
    float scale = p->scale;
    P up = PT(0, scale, 0), f = mul(p->look, scale), right = mul(p->across, scale), head = p->head;
    int hat = rnd() < .43f ? p->jacket : rnd() < .58f ? 0x35271f : 0x312e39;
    // An oval jaw, bridge and wraparound shades under the wool hat.
    // The face alone is over thirty pixels high on some of the passes.
    p->chin = n;
    SEW(right, f, 7, p->face, {add(head, mul(up, -.18f)), .068f, .061f, .64f},
        {add(head, mul(up, -.056f)), .059f, .055f, .48f});
    SEW(right, f, 10, p->face, {add(head, add(mul(up, -.109f), mul(f, .048f))), 0, 0, .62f},
        {add(head, add(mul(up, -.093f), mul(f, .028f))), .061f, .065f, .88f},
        {add(head, add(mul(up, -.058f), mul(f, .009f))), .079f, .086f, 1},
        {add(head, mul(up, -.008f)), .087f, .099f, 1.04f}, {add(head, mul(up, .032f)), .083f, .093f, .76f},
        {add(head, mul(up, .064f)), .076f, .092f, .51f});
    P nose = add(head, add(mul(f, .102f), mul(up, -.027f)));
    SEW(right, f, 5, p->face, {add(nose, mul(up, -.017f)), 0, 0, .62f}, {nose, .02f, .021f, 1.12f},
        {add(nose, add(mul(f, -.012f), mul(up, .043f))), .009f, .014f, .86f});
    P mouth = add(head, add(mul(f, .096f), mul(up, -.058f)));
    SEW(right, f, 6, p->offset < 3.29f ? 0x60382d : 0x7c433b, {add(mouth, mul(up, -.011f)), 0, 0, .57f},
        {mouth, .031f, .006f, .68f}, {add(mouth, mul(up, .004f)), 0, 0, .84f});
    bool shades = p->offset > 3.17f;
    for (int sign = -1; sign <= 1; sign += 2) {
      P eye = add(head, add(mul(f, .093f), mul(right, sign * .041f)));
      P sweep = add(right, mul(f, -.35f * sign));
      if (shades) {
        SEW(sweep, f, 6, p->rate > 5.7f ? 0x20212a : 0x45372a, {add(eye, mul(up, -.013f)), 0, 0, .41f},
            {add(eye, mul(up, -.006f)), .036f, .011f, 1}, {add(eye, mul(up, .016f)), .044f, .008f, 2.63f},
            {add(eye, mul(up, .022f)), 0, 0, 1.54f});
      } else {
        eye = add(eye, mul(right, -.01f * sign));
        SEW(sweep, f, 5, 0x322624, {add(eye, mul(up, -.007f)), 0, 0, .29f}, {eye, .014f, .006f, .7f},
            {add(eye, mul(up, .007f)), 0, 0, .64f});
        eye = add(eye, mul(up, .014f));
        SEW(sweep, f, 4, 0x4b3225, {eye, .024f, .005f, .87f}, {add(eye, mul(up, .008f)), .017f, .004f, .91f});
      }
    }
    bool brimmed = rnd() < .39f;
    if (p->pose == 1)
      hat = 0xc6432a;
    else if (p->pose == 3 && !brimmed)
      hat = p->rate > 5.97f ? 0x96613a : 0x50311c;
    SEW(right, f, 10, hat, {add(head, mul(up, .021f)), .089f, .1f, .47f},
        {add(head, mul(up, .028f)), .098f, .113f, 1.64f}, {add(head, mul(up, .067f)), .093f, .106f, 1.05f},
        {add(head, mul(up, .105f)), .073f, .081f, 1},
        {add(head, add(mul(up, .132f), mul(f, -.021f))), 0, 0, .94f});
    if (brimmed) {
      P brim = add(head, add(mul(up, .027f), mul(f, .1f)));
      SEW(right, f, 7, hat, {add(brim, mul(up, -.011f)), 0, 0, .42f}, {brim, .094f, .071f, .86f},
          {add(brim, mul(up, .008f)), 0, 0, 1.36f});
    }
    p->hat = n;
    for (int index = 0; index < 2; index++) {
      float side = index ? 1 : -1;
      HikingArm *arm = &p->arm[index];
      bool photo = p->pose == 0;
      bool high = p->pose == 1 || (p->pose == 2 && index == 1) || (p->pose == 4 && index == 0);
      P joint = add(add(head, mul(up, -.211f)), mul(right, .175f * side));
      P elbow =
          add(joint, add(mul(right, side * (high ? .231f : .083f)), add(mul(up, high    ? .175f
                                                                                : photo ? -.115f
                                                                                        : -.289f),
                                                                        mul(f, photo ? .258f : .092f))));
      P hand =
          add(elbow, add(mul(up, high    ? .308f
                                 : photo ? .302f
                                         : -.216f),
                         add(mul(right, side * (photo ? -.193f : .012f)), mul(f, photo ? .054f : .145f))));
      P wrist = add(mul(elbow, .226f), mul(hand, .774f));
      *arm = (HikingArm){.shoulder = joint, .elbow = elbow, .wave = high, .upper = n};
      P upper = unit(t3_vec3_sub(elbow, joint));
      P x = sewAxis(upper, f, scale), z = cross(upper, x);
      SEW(x, z, 7, p->jacket, {betweenPoints(joint, elbow, -.22f), .018f, .018f, .97f},
          {betweenPoints(joint, elbow, -.083f), .077f, .071f, 1.13f},
          {betweenPoints(joint, elbow, .37f), .076f, .077f, .87f},
          {betweenPoints(joint, elbow, .82f), .058f, .06f, 1.02f}, {elbow, .059f, .057f, .74f},
          {betweenPoints(joint, elbow, 1.126f), 0, 0, .52f});
      arm->lower = n;
      P lower = unit(t3_vec3_sub(hand, elbow));
      x = sewAxis(lower, f, scale);
      z = cross(lower, x);
      SEW(x, z, 7, p->rate > 5.51f ? p->jacket : p->face,
          {betweenPoints(elbow, wrist, -.16f), .004f, .004f, .69f}, {elbow, .058f, .058f, .8f},
          {betweenPoints(elbow, wrist, .34f), .061f, .061f, 1.13f},
          {betweenPoints(elbow, wrist, .92f), .04f, .039f, .83f}, {wrist, .04f, .041f, .66f});
      SEW(x, z, 6, p->face, {betweenPoints(elbow, wrist, .86f), .036f, .032f, .72f},
          {betweenPoints(wrist, hand, .54f), .034f, .026f, 1.13f}, {hand, .044f, .029f, 1.18f},
          {betweenPoints(wrist, hand, high ? 1.69f : 1.31f), .035f, .017f, 1.31f},
          {betweenPoints(wrist, hand, high ? 1.91f : 1.51f), 0, 0, 1.14f});
      P thumb = add(hand, mul(x, side * .033f));
      SEW(x, z, 4, p->face, {thumb, .018f, .023f, .96f}, {add(thumb, mul(x, .048f * side)), 0, 0, 1.07f});
      if (photo && index == 1) {
        P camera = add(hand, mul(right, -.065f));
        SEW(right, f, 6, 0x22242b, {add(camera, mul(up, -.043f)), .079f, .026f, .47f},
            {add(camera, mul(up, .039f)), .081f, .026f, 1.05f}, {add(camera, mul(up, .042f)), 0, 0, 1.39f});
        SEW(right, up, 6, 0x273442, {camera, .031f, .031f, .94f},
            {add(camera, mul(f, .062f)), .03f, .03f, 1.8f}, {add(camera, mul(f, .063f)), 0, 0, .33f});
      }
      arm->end = n;
    }
  }
  memcpy(initialPose, xyz, n * sizeof *xyz);
  t3_mesh *mesh = finishSewing();
  crowdJoints = mesh ? mesh->geometry->attributes[T3_ATTR_POSITION] : NULL;
  if (crowdJoints)
    crowdJoints->usage = T3_DYNAMIC_DRAW;
}
