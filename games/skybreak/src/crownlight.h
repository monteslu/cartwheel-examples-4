// Keep the offline scattering, ridge and cloud-shadow calculations
// aligned with the direct light in the game. See scripts/skybreak-sun.sh.
#define LOW_SUN_X .864f
#define LOW_SUN_Y .351f
#define LOW_SUN_Z .529f
#define CLOUD_BASE 3270.f
#define SHADOW_GRID 2048
#define SHADOW_METRES 18432.f
#define SHADOW_CENTRE_X 3100.f
#define SHADOW_CENTRE_Z 1500.f

#ifdef SKYBREAK_LOW_SUN
#define CROWN_SUN_X LOW_SUN_X
#define CROWN_SUN_Y LOW_SUN_Y
#define CROWN_SUN_Z LOW_SUN_Z
#else
#define CROWN_SUN_X .702f
#define CROWN_SUN_Y .724f
#define CROWN_SUN_Z .678f
#endif
