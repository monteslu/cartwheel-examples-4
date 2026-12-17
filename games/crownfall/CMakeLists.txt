set(CW_PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/programs/crownfall.txt)
cw_add_app(crownfall SOURCES src/main.c src/match.c src/arena.c src/champions.c PACK ${CMAKE_CURRENT_SOURCE_DIR}/assets/roots.txt)
