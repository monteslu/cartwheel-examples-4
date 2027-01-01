// Radius in metres about the city. Sample position (row, ray) is
// centred on pixel (Y * row + 1, X * ray + 1) in the sunlight atlas.
enum { DIVIDE_RAYS = 3840, DIVIDE_ROWS = 385, DIVIDE_STEP = 4, DIVIDE_X = 2, DIVIDE_Y = 4 };
#define DIVIDE_START 7330.f
#define DIVIDE_RATIO 6.61f
