# CPU simulation for indexed debug queries. No game shaders or rendering.
set(game "${CMAKE_CURRENT_SOURCE_DIR}/../../games/crownfall")
cw_add_app(crownfall SOURCES
  "${game}/src/main.c" "${game}/src/match.c"
  "${game}/src/arena.c" "${game}/src/champions.c"
  PACK "${game}/assets/roots.txt")
