#include "cartwheel/gpu.h"
static t3_render_target *film;
static t3_scene *resolve;
static t3_camera *screen;
static t3_material *stock;
static int scale;
static void makeLens(int w, int h) {
  // WebGPU compatibility devices need spatial samples when floating
  // point colour targets do not support multisampling.
  bool multisample = cw_gpu_backend() != CW_GPU_WEBGPU || cw_gpu_adapter_info()->core;
  scale = multisample ? 1 : w <= 2048 && h <= 1152 ? 2 : 1;
  t3_render_target_options options = t3_render_target_options_default();
  options.type = T3_HALF_FLOAT_TYPE;
  options.samples = multisample ? 4 : 0;
  film = t3_render_target_new(w * scale, h * scale, &options);
  screen = t3_orthographic_camera_new(-1, 1, 1, -1, 0, 2);
  t3_object_set_position(screen, 0, 0, 1);
  resolve = t3_scene_new();
  static const cw_surface_param params[] = {{"still", CW_SURFACE_TEXTURE}, {"shutter", CW_SURFACE_VEC4}};
  stock = layer("fsstock", params, 2);
  stock->depth_write = stock->depth_test = false;
  cw_surface_set_texture(stock, "fsstock", "still", film->texture);
  t3_geometry *sensor = t3_plane_geometry_new(2, 2, 1, 1);
  t3_mesh *display = t3_mesh_new(sensor, stock);
  t3_object_add((t3_object *)resolve, display);
  t3_release(display);
  t3_release(sensor);
}
static void expose(int w, int h, float dx, float dy, float speed, float gain) {
  t3_render_target_set_size(film, w * scale, h * scale);
  t3_renderer_set_render_target(render, film);
  t3_renderer_render(render, world, eye);
  t3_renderer_set_render_target(render, NULL);
  t3_renderer_reset_bindings(render);
  cw_render3d_window_target(render);
  float shutter = .001016f * fmaxf(0, speed - 7.1f);
  cw_surface_set(stock, "fsstock", "shutter", (float[]){.5f + dx, .5f - dy, shutter, gain}, 4);
  t3_renderer_render(render, resolve, screen);
}
static void clearLens(void) {
  cw_surface_remove(stock, "fsstock");
  t3_release(resolve);
  t3_release(stock);
  t3_release(screen);
  t3_release(film);
}
