// Locate the helmet after the rider, slide puck and truck suspension
// have all been fitted. Move the eye to the front of the shell along
// the view direction. A glance at the deck clears the chin bar too.
// Keep the helmet in the world for its shadow and puddle reflection.
static P helmetLens(const Rig *rig, P view) {
  const P *v = rig->positions->array;
  t3_quat frame = rig->body->quaternion;
  t3_quat undo = {-frame.x, -frame.y, -frame.z, frame.w};
  P local = t3_vec3_apply_quat(view, undo);
  P lo = PT(10, 10, 10), hi = PT(-10, -10, -10);
  float front = -10;
  for (int j = 0; j < SHELLS; ++j) {
    const Shell *part = &rig->shell[j];
    if (part->bone != HEAD)
      continue;
    for (unsigned i = part->first; i < part->end; ++i) {
      P p = v[i];
      lo = PT(fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z));
      hi = PT(fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z));
      front = fmaxf(front, dot(local, p));
    }
  }
  P middle = mul(add(lo, hi), .5f);
  P lens = add(middle, mul(local, front - dot(local, middle) + .014f));
  helmetGap = dot(local, lens) - front;
  return add(rig->body->position, t3_vec3_apply_quat(lens, frame));
}

// Anticipate the bend, with the eyes leading the nose of the board.
// In a glove slide the board yaws much farther than the head. Keep
// the apex in sight while the rear wheels swing across the road.
static P skateView(const Race *run, float *yaw, float *pitch, float *roll, float *fov) {
  float s = run->s;
  float load = run->carve.down;
  float speed = ease((run->speed - 9) / 18);
  float look = 6.5f + .4f * run->speed;
  float ahead = s + look;
  float steer = .43f * run->lean + .57f * run->carve.torso;
  float grade = surfaceHeight(s, run->x) - surfaceHeight(ahead, run->x);
  float arc = heading(s + .56f * look);
  float angle = atan2f(grade, hypotf(look, road(s) - road(ahead))) + .164f + .065f * load;
  float dip = headDip > 0 ? 1.15f : .69f;
  *yaw = arc + .093f * steer + 1.36f * headTurn;
  *pitch = tanf(fminf(1.485f, angle + dip * headDip));
  *roll = (.096f * steer + .091f * run->plant) * (1 - .86f * fabsf(headTurn));
  *fov = 76 + 6 * speed + 3 * load;
  P view = unit(PT(sinf(*yaw), -*pitch, -cosf(*yaw)));
  P lens = helmetLens(&rigs[1], view);
  eyeHeight = lens.y - surfaceHeight(-lens.z, lens.x - road(-lens.z));
  return lens;
}
