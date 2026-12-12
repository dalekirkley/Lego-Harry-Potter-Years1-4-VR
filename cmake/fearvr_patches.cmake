# Applies our changes to the pinned fear-vr checkout (MIT) at configure time:
# host/patches/*.patch, each once. Used by both the mod and the host build,
# because the mod shares fear-vr's protocol.h. See THIRD_PARTY_NOTICES.md.
find_package(Git REQUIRED)
set(_fearvr ${CMAKE_CURRENT_LIST_DIR}/../third_party/fear-vr)
file(GLOB _patches ${CMAKE_CURRENT_LIST_DIR}/../host/patches/*.patch)
list(SORT _patches)
foreach(_p IN LISTS _patches)
  execute_process(COMMAND ${GIT_EXECUTABLE} -C ${_fearvr} apply --reverse --check ${_p}
                  RESULT_VARIABLE _applied OUTPUT_QUIET ERROR_QUIET)
  if(NOT _applied EQUAL 0)
    execute_process(COMMAND ${GIT_EXECUTABLE} -C ${_fearvr} apply ${_p} RESULT_VARIABLE _r)
    if(NOT _r EQUAL 0)
      message(FATAL_ERROR "Could not apply ${_p} to third_party/fear-vr (is it at the pinned commit 85b3af1?)")
    endif()
    message(STATUS "fear-vr: applied ${_p}")
  endif()
endforeach()
