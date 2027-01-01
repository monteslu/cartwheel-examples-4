// Short runs start after a landing, with the full approach to the next
// gate visible. The same 225 stations cover five gates on any mountain.
// Pick out the headwalls, the consecutive jumps and the outside lines.
int sprintStart(int route, int number) {
  static const unsigned char sector[ROUTES][SPRINTS] = {
      {0, 5, 11, 18}, {0, 10, 23, 34}, {1, 15, 33, 54}, {0, 6, 16, 24},
      {0, 7, 19, 29}, {1, 14, 30, 42}, {0, 8, 16, 26},
  };
  int i = sector[route][number - 1];
  return i * 45 + 17;
}
void startSprint(Ride *r, int number) {
  r->sprint = number;
  r->s = sprintStart(r->route, number);
  r->marker = (int)(r->s / 45) + 1;
  r->speed = 18;
  r->rival = 0;
}
int sprintTime(const Ride *r) {
  int first = sprintStart(r->route, r->sprint) / 45 + 1;
  int missed = r->marker - first - r->gates;
  return r->tick + 30 * missed;
}
int sprintMedal(int ticks, int goal) {
  if (!ticks)
    return 0;
  if (ticks <= goal)
    return 3;
  return ticks <= goal + 54 ? 2 : 1;
}
// The gold pace rider uses the same steering, grip and automatic jump
// timing as the player. It leaves the faster teal lines and pumps open.
int sprintSteer(const Ride *r) {
  float d = 45 * r->marker - r->s;
  float aim = gate(r->route, r->marker) * fmaxf(0, 1 - fmaxf(0, d - 3) / 16);
  float err = aim - r->x - .21f * r->slide;
  return (err > .09f) - (err < -.09f);
}
