// Commit with the tuck, stay on the ground for three metres, and carve
// back across the boundary. Distance is measured on the slope, including
// steep descents where progress along course stations can be very slow.
static void clearEdge(EdgeRun *e) {
  e->metres = e->nearest = 0;
  e->ready = e->turn = e->released = 0;
}
static void runEdge(Ride *r, float distance, float inward, float room, bool blocked) {
  EdgeRun *e = &r->rim;
  if (e->notice)
    --e->notice;
  if (e->cooldown)
    --e->cooldown;
  if (blocked || r->jump.id || r->phase != RACING || r->bike.speed < 5 || e->cooldown) {
    clearEdge(e);
    return;
  }
  int side = bankSide(r->route);
  // The narrowest stretches put the middle of the track close to
  // the drop. The centre line alone should never score an edge run.
  bool close = room < EDGE_WIDTH && side * r->x < -.36f;
  if (e->turn)
    --e->turn;
  if (inward >= .24f && (e->metres || close))
    e->turn = 12;
  if (close && r->crouch && !e->released) {
    e->nearest = e->metres ? fminf(room, e->nearest) : room;
    e->metres += distance;
    e->ready = e->metres >= EDGE_LENGTH;
    return;
  }
  // Allow the stick to pass through neutral on the way back. The
  // count freezes as soon as the rider sits up. A widening shelf
  // or releasing the stick to let the assist centre it cannot pay.
  if (close && e->ready && ++e->released <= 28)
    return;
  if (!close && e->ready && e->turn && side * r->slide > .64f) {
    float risk = 1 - ease(e->nearest, .05f, EDGE_WIDTH);
    float stay = ease(e->metres, EDGE_LENGTH, 14);
    float work = 11.8f + 9.7f * risk + 18.4f * stay;
    float speed = r->bike.speed;
    e->gain = fminf(2.45f, sqrtf(speed * speed + 2 * work) - speed);
    r->bike.speed += e->gain;
    r->forkVelocity += .44f + .27f * risk;
    e->last = e->metres;
    e->best = fmaxf(e->best, e->last);
    e->notice = EDGE_REPORT;
    e->cooldown = 112;
    ++e->runs;
  }
  clearEdge(e);
}
