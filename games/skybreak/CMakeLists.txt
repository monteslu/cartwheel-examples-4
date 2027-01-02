set(CW_PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/programs/skybreak.txt)

# Keep the full-width survey and sky masters in the source tree. Only the
# build tree needs the folded textures. Share all other files with cwpack.
set(source ${CMAKE_CURRENT_SOURCE_DIR}/assets)
set(stage ${CMAKE_CURRENT_BINARY_DIR}/panels)
set(tools ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(panels)
file(STRINGS "${source}/roots.txt" inputs)
foreach(asset IN LISTS inputs ITEMS roots.txt)
  set(src "${source}/${asset}")
  set(dst "${stage}/${asset}")
  if(asset MATCHES "^(cumulus|sundown|divide)[.]png$")
    add_custom_command(OUTPUT "${dst}"
      COMMAND node "${tools}/scripts/skybreak-panels.mjs" "${src}" "${dst}" --check
      DEPENDS "${src}" "${tools}/scripts/skybreak-panels.mjs" "${tools}/tests/lib/png.mjs"
      COMMENT "Skybreak panorama ${asset}" VERBATIM)
    list(APPEND panels "${dst}")
  elseif(CMAKE_HOST_WIN32 OR asset STREQUAL "roots.txt")
    configure_file("${src}" "${dst}" COPYONLY)
  else()
    get_filename_component(dir "${dst}" DIRECTORY)
    file(MAKE_DIRECTORY "${dir}")
    file(CREATE_LINK "${src}" "${dst}" SYMBOLIC)
  endif()
endforeach()
# cwpack caches the imports beside the manifest. Reuse the original
# cache across build targets, including when building from the SDK.
if(CMAKE_HOST_UNIX AND NOT EXISTS "${stage}/.cwcache")
  execute_process(COMMAND "${CMAKE_COMMAND}" -E make_directory "${source}/.cwcache"
                  RESULT_VARIABLE cache_status ERROR_QUIET)
  if(cache_status EQUAL 0)
    file(CREATE_LINK "${source}/.cwcache" "${stage}/.cwcache" SYMBOLIC)
  endif()
endif()
add_custom_target(skybreak_panels DEPENDS ${panels})
cw_add_app(skybreak SOURCES src/main.c src/ride.c PACK "${stage}/roots.txt")
add_dependencies(skybreak_pack skybreak_panels)
