set(CW_PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/programs/foreshore.txt)
cw_add_app(foreshore SOURCES src/main.c src/race.c PACK ${CMAKE_CURRENT_SOURCE_DIR}/assets/roots.txt)
