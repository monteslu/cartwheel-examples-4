// The cuts are measured in lane coordinates, with the downhill axis
// sheared by skew metres per metre across the road. A dug-out settled
// patch can sit lower than the earlier seal. The long cross-road seams
// lie on the approaches, away from the expansion joints on the viaduct.
static const Repair paving[] = {
    {-803.8f, 1.93f, 1.33f, 5.72f, .089f, -.008f},  {-717.1f, -.58f, 4.2f, 1.17f, -.334f, .012f},
    {-649.6f, -3.01f, 1.12f, 2.76f, .513f, .007f},  {-409.2f, 2.57f, 1.39f, 2.21f, .237f, -.009f},
    {-351.5f, -.86f, 3.46f, 5.62f, -.164f, .006f},  {-229.2f, 0, 4.41f, 1.81f, .46f, .011f},
    {-152.7f, 2.8f, 1.08f, 7.27f, .314f, .007f},    {-68.3f, -2.23f, 1.96f, 3.06f, -.140f, -.009f},
    {44.4f, -2.84f, 1.09f, 2.23f, .48f, .006f},     {93.1f, .16f, 4.29f, 1.52f, -.418f, .012f},
    {196.8f, -1.84f, 1.52f, 6.82f, .025f, -.009f},  {233.5f, 1.76f, 2.37f, 2.91f, .297f, .008f},
    {360.7f, -1.61f, 2.96f, 1.11f, -.334f, .010f},  {402.1f, 3.2f, .907f, 4.52f, -.141f, .007f},
    {489.3f, -.02f, 4.39f, 3.13f, .111f, -.007f},   {547.6f, 1.96f, 1.98f, 1.16f, -.235f, .013f},
    {596.9f, -2.37f, 1.65f, 7.36f, .191f, .008f},   {648.7f, .9f, 3.39f, 2.29f, -.66f, .009f},
    {735.3f, -2.79f, 1.28f, 3.84f, .122f, -.012f},  {818.9f, 0, 4.35f, 1.03f, .317f, .011f},
    {843.8f, 2.16f, 1.33f, 5.13f, -.527f, .007f},   {931.6f, -1.f, 2.83f, 2.01f, -.276f, -.009f},
    {1019.6f, -.046f, 4.63f, 1.98f, -.077f, .013f}, {1081.3f, 2.34f, 1.93f, 6.63f, .427f, .006f},
};
const Repair *repairAt(float s) {
  int first = 0, end = sizeof(paving) / sizeof(paving[0]);
  while (first < end) {
    int i = (first + end) / 2;
    float along = s - paving[i].station;
    if (along < -11)
      end = i;
    else if (along > 11)
      first = i + 1;
    else
      return &paving[i];
  }
  return NULL;
}

static float repairDepth(const Repair *p, float s, float x) {
  float u = x - p->lane;
  float v = s - p->station - p->skew * u;
  return fminf(p->width - fabsf(u), p->length - fabsf(v));
}
float repairHeight(float s, float x) {
  const Repair *p = repairAt(s);
  if (!p)
    return 0;
  return p->lift * easeIn(.5f + repairDepth(p, s, x) / .68f);
}

// Steering under grip follows the tangent of the rider's own path.
// Break the wheels free before lowering the glove. The tread, spray
// and contact shadows all use this same reverse-kingpin steering.
TruckLine truckLine(float yaw, float load, float plant) {
  float side = copysignf(1, plant), force = fabsf(plant);
  float slide = easeIn(force / .891f);
  float skid = .623f * easeIn(force / .454f) + .377f * easeIn((force - .353f) / .491f);
  load += (side - load) * slide;
  float angle = (yaw - .032f * load) * (1 - skid) + .914f * side * skid;
  return (TruckLine){angle, load, slide};
}

// Each axle crosses the lip in its own tick. Drive the knee spring
// with both impacts and use just the front truck for sound and the
// controller. This never changes the speed or line of a saved run.
static float boardLoad(float *flex, float *spring, float pressure, float before, float left, float s, float x,
                       float angle) {
  float tap = 0;
  const Repair *p = repairAt(s);
  if (p) {
    // Project the turned wheelbase back into station/lane space.
    float tangent = .5f * (road(s + 1) - road(s - 1));
    float turn = atanf(tangent) - angle;
    float truck = .344f * cosf(turn);
    float side = .344f * sinf(turn) - truck * tangent;
    for (int i = 0; i < 2; i++) {
      float along = i ? -truck : truck;
      float dx = i ? -side : side;
      float a = repairDepth(p, before + along, left + dx), b = repairDepth(p, s + along, x + dx);
      if ((a >= 0) == (b >= 0))
        continue;
      float hit = clamp(fabsf(b - a) * fabsf(p->lift) * 158, 0, 1);
      *spring += hit * (i ? .067f : .098f);
      if (!i)
        tap = hit;
    }
  }
  float damping = .286f * (*spring);
  *spring += .061f * (pressure - *flex) - damping;
  *flex = clamp(*flex + *spring, -.27f, 1);
  return tap;
}
