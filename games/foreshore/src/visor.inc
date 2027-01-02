// Locate the helmet after the rider, slide puck and truck suspension
// have all been fitted. Move the eye to the front of the shell along
// the view direction. A glance at the deck clears the chin bar too.
// Keep the helmet in the world for its shadow and puddle reflection.
static P helmetLens(const Rig *rig, P view, float *gap) {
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
  if (gap)
    *gap = dot(local, lens) - front;
  return add(rig->body->position, t3_vec3_apply_quat(lens, frame));
}

// The small curved face shields share a view down the road from the
// lead camera's rider. Reset the sampler *before* rendering either the
// traffic probe or this one. No frame depends on a previous capture.
static void primeVisor(float station) {
  float yaw = heading(station + 2.43f);
  direction("fsleathers", "helmetAxis", PT(sinf(yaw), 0, -cosf(yaw)));
  cw_surface_set_global("fsleathers", "helmetEye", (float[]){0, 0, 0, 0}, 4);
  cw_surface_set_global_texture("fsleathers", "courseView", grain);
}
static void reflectVisor(float station, P camera, P forward, bool inside) {
  float yaw = heading(station + 2.43f);
  P axis = PT(sinf(yaw), 0, -cosf(yaw));
  float amount = 0;
  for (int j = 0; j < RIDERS; j++) {
    if (!rigs[j].body->visible || (inside && j == 1))
      continue;
    P c = add(rigs[j].body->position, PT(0, .911f, 0));
    P view = t3_vec3_sub(camera, c);
    float d = sqrtf(dot(view, view) + .0001f);
    // Fade out as the field recedes or turns its back on the camera.
    float front = ease((dot(view, axis) / d + .721f) / .447f);
    float visible = ease((.911f - dot(view, forward)) / .917f);
    amount = fmaxf(amount, front * visible * ease((14 - d) / 6));
  }
  if (amount <= .002f)
    return;
  P p = helmetLens(&rigs[1], axis, NULL);
  t3_object_set_position(helmetEye, p.x, p.y, p.z);
  t3_object_look_at(helmetEye, p.x + axis.x, p.y, p.z + axis.z);
  t3_object_set_position(sky, p.x, p.y, p.z);
  rigs[1].body->visible = false;
  t3_renderer_set_render_target(render, shieldView);
  t3_renderer_render(render, world, helmetEye);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
  rigs[1].body->visible = true;
  t3_object_set_position(sky, camera.x, camera.y, camera.z);
  cw_surface_set_global_texture("fsleathers", "courseView", shieldView->texture);
  cw_surface_set_global("fsleathers", "helmetEye", (float[]){p.x, p.y, p.z, amount}, 4);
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
  P lens = helmetLens(&rigs[1], view, &helmetGap);
  eyeHeight = lens.y - surfaceHeight(-lens.z, lens.x - road(-lens.z));
  return lens;
}
