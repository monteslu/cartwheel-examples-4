set(CW_PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/programs/skybreak.txt)
cw_add_app(skybreak SOURCES src/main.c src/ride.c PACK ${CMAKE_CURRENT_SOURCE_DIR}/assets/roots.txt)
