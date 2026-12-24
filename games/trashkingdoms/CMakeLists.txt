set(CW_PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/programs/trashkingdoms.txt)
cw_add_app(trashkingdoms SOURCES src/main.c src/campaign.c PACK ${CMAKE_CURRENT_SOURCE_DIR}/assets/roots.txt)
