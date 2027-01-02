// Short runs into a real crest. The stations are shared with the
// full ride. Only the starting point and rolling speed change.
// Each goal is below the measured height of a timed, clean hop.
const Takeoff takeoffs[TAKEOFFS] = {
    {CLOUDSPIRE, "Sky Gate", 16, 43.437f, 395, 9, 8},
    {NARROWS, "Long Lake", 368, 405.569f, 120, 9, 8},
    {NARROWS, "The Cut", 616, 649.398f, 125, 9, 8},
    {NARROWS, "Copper Falls", 1016, 1052.018f, 250, 9, 8},
    {NARROWS, "Last Light", 1416, 1454.318f, 230, 9, 8},
    {VERTIGO, "Saint Vertigo", 96, 116.503f, 1645, 9, 8},
    {VERTIGO, "The Needle", 336, 369.146f, 750, 9, 2},
    {VERTIGO, "Cloud Bank", 704, 736.372f, 590, 9, 7},
    {VERTIGO, "River Bend", 1320, 1351.020f, 130, 9, 8},
    {TIDEFALL, "High Tide", 648, 695.918f, 390, 9, 8},
    {CATHEDRAL, "East Wall", 64, 87.845f, 120, 8, 8},
    {CATHEDRAL, "Red Arch", 240, 262.629f, 170, 9, 8},
    {CATHEDRAL, "The Pulpit", 312, 348.025f, 610, 9, 7},
    {CATHEDRAL, "Sandstone", 1328, 1356.816f, 510, 9, 7},
    {CATHEDRAL, "The Chimney", 1416, 1442.920f, 360, 9, 8},
    {ICEFALL, "Ice Shelf", 360, 391.087f, 470, 9, 8},
    {ICEFALL, "Cold Front", 1336, 1366.891f, 245, 9, 8},
    {ICEFALL, "The Crevasse", 1720, 1756.571f, 180, 9, 8},
    {CROWNLINE, "The Plunge", 616, 642.485f, 480, 7, 8},
    {CROWNLINE, "Skyline", 80, 116.466f, 310, 4, 5},
    {CROWNLINE, "Saddle", 136, 177.102f, 255, 9, 8},
    {CROWNLINE, "High Pasture", 232, 259.914f, 420, 9, 5},
    {CROWNLINE, "The Viaduct", 416, 447.150f, 420, 9, 4},
    {CROWNLINE, "Headwall", 720, 758.996f, 280, 9, 2},
    {CROWNLINE, "River Bend", 904, 942.371f, 475, 7, 5},
    {CROWNLINE, "Low Water", 1176, 1203.548f, 290, 8, 7},
    {CROWNLINE, "Lower Bowl", 1296, 1318.070f, 400, 9, 8},
    {CROWNLINE, "The Finish", 1352, 1389.544f, 310, 8, 4},
};
int firstTakeoff(int route) {
  for (int i = 0; i < TAKEOFFS; ++i)
    if (takeoffs[i].route == route)
      return i;
  return 0;
}
void startJump(Ride *r, int spot, bool direct) {
  const Takeoff *target = &takeoffs[spot];
  reset(r, target->route, true);
  r->s = target->run;
  startTrail(r);
  r->speed *= 14.f / r->bike.speed;
  r->fastest = r->guide.speed = r->bike.speed = 14;
  r->rivalSpeed = r->speed;
  r->marker = 1 + (int)(r->s / 45);
  r->direct = direct;
  r->practice = 1;
  r->jump.id = spot + 1;
}
static float offsetToLip(const Ride *r, float s) {
  float lip = takeoffs[r->jump.id - 1].lip;
  float forward = courseRun(r->route, lip) - courseRun(r->route, s);
  float down = elevation(r->route, s) - elevation(r->route, lip);
  return copysignf(hypotf(forward, down), lip - s);
}
float lipDistance(const Ride *r) { return r->jump.id ? offsetToLip(r, r->s) : 0; }
// Speed along the ground includes the slope. Base the marker on the
// rolling bike so braking or riding high on the bank moves the cue.
float ticksToLip(const Ride *r) { return 60 * lipDistance(r) / fmaxf(1.1f, r->bike.speed); }
bool hopWindow(const Ride *r) {
  if (!r->jump.id || r->jump.launch || r->jump.landing || r->bike.airTicks)
    return false;
  const Takeoff *spot = &takeoffs[r->jump.id - 1];
  float left = ticksToLip(r);
  return left <= spot->early && left >= -spot->late;
}
bool pumpWindow(const Ride *r) {
  return r->jump.launch && !r->jump.landing && r->bike.airTicks && r->lift < 0 &&
         r->bike.span - r->bike.airTicks <= 22;
}
static void measureJump(Ride *r, float previous) {
  BigAir *jump = &r->jump;
  if (r->phase != RACING)
    return;
  if (jump->landing) {
    if (jump->rolled < ROLLOUT)
      ++jump->rolled;
    return;
  }
  // Measure only the selected crest. A little ripple on the
  // approach should not steal the attempt from a later takeoff.
  if (!jump->launch) {
    float offset = offsetToLip(r, previous);
    if (offset < -8 || r->tick > 1050) {
      jump->landing = r->tick;
      jump->missed = 1;
      return;
    }
    if (r->bike.airTicks != 1 || offset > 7.5f)
      return;
    jump->launch = r->tick;
    jump->offset = offset;
  }
  int clearance = (int)roundf(100 * r->height);
  if (clearance > jump->peak) {
    jump->peak = clearance;
    jump->station = r->s;
    jump->apex = r->tick;
  }
  if (r->bike.airTicks)
    return;
  if (r->tick - jump->launch < TRICK_FLIGHT && lipDistance(r) > 0) {
    int id = jump->id;
    *jump = (BigAir){.id = id};
    return;
  }
  jump->landing = r->tick;
  if (r->flipNotice == 54)
    jump->trick = r->spot == 1 ? 2 * r->turns - 1 + (r->offAxis != 0) : r->spot;
  if (jump->peak < 18 || r->sideways || r->tick - jump->launch < TRICK_FLIGHT) {
    jump->missed = 1;
    return;
  }
  jump->pump = r->pumped == 48;
  jump->whip = r->whipNotice == 45;
  jump->rank =
      jump->peak >= takeoffs[jump->id - 1].target ? 2 + jump->pump + (jump->pump && jump->trick > 0) : 1;
}
