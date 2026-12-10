/* rainfield's 3D view: the island (moss and slate land over a hanging rock), its water (clear and refracting, the
 * dusk sky in it), the falling piece and where it will land, rain, steam, leaks, the moonlilies and the veil of light. */
#ifndef RF_VIEW_H
#define RF_VIEW_H
#include "sim.h"
#include "cartwheel/scene.h"

#define RF_UNIT 0.42f /* metres a height unit */

void rf_view_init(cw_node root);
/* every rendered frame: the game as it stands, alpha (the fraction of a tick since it), dt seconds, the camera's
 * quarter turns (it eases to them) and whether the board shows as play (the footprint and the piece) */
void rf_view_frame(const rf_game *g, float alpha, float dt, int cam_quarter, bool playing);
/* the game's events of a tick (rain splashes, steam, sparks) */
void rf_view_events(const rf_game *g);
/* a cell's centre on the screen, in canvas pixels (1920 x 1080); false when behind the camera */
bool rf_view_project(float x, float y, float z, float *sx, float *sy);
/* the cell under a canvas point (1920 x 1080): the first cell whose land or water top the eye's ray meets; off the
 * island, the nearest cell to where the ray crosses the island's base (clamp) or false (no clamp) */
bool rf_view_cell_at(const rf_game *g, float sx, float sy, bool clamp, int *cx, int *cz);
/* the camera's yaw in radians (the input maps the d-pad by it) */
float rf_view_yaw(void);
void rf_view_reset(void);
/* debug: how many steam puffs, rain streaks and leak streams are showing */
void rf_view_water(float transmission, float rough, float att_dist, float thick, float nscale, float r, float g, float b);
void rf_view_counts(int *steam, int *rain, int *streams);

#endif
