# WGSL EMBEDDING and the offline shader check (gpu skill, § Shaders).
#
#   ge_embed_wgsl(<target> <file.wgsl>...)
#
# turns each `<dir>/<name>.wgsl` (a path under engine/, genres/, kits/ or games/) into a generated header
# `<dir>/<name>.wgsl.hpp` on <target>'s include path, holding
#
#   namespace ge::wgsl { inline constexpr std::string_view <name> = R"..."; } (past 60 000 bytes,
#   literals joined into a std::string the string_view looks at: cmake/WgslEmbed.cmake)
#
# with every `#include "<path>.wgsl"` line resolved first (searched beside the including file,
# then from engine/, genres/, kits/ and games/; each file once). No shader is read from disk at run time.
# The other `#` lines are a shader's FEATURE directives (`#feature`, `#if`, `#set`, `#budget`:
# engine/shader/features.hpp) and stay in the embedded text: engine/gpu cuts it to a pipeline's
# features when it makes the module. An `#include` inside an `#if` block is refused (a file is
# included once, so it would exist for that block's feature only).
# The resolved text is also written beside the header as `<name>.wgsl`, and every one of them
# is compiled by Tint in the `shaders_check` target (make shaders-check), set by set, so a WGSL
# error fails with its file and line without a GPU. A shader's <name> is unique across the tree.
include_guard(GLOBAL)

set(GE_WGSL_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/WgslEmbed.cmake")

function(ge_embed_wgsl target)
  set(gen_root "${PROJECT_BINARY_DIR}/gen")
  file(GLOB_RECURSE all_wgsl CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/engine/*.wgsl" "${PROJECT_SOURCE_DIR}/genres/*.wgsl"
    "${PROJECT_SOURCE_DIR}/kits/*.wgsl"
    "${PROJECT_SOURCE_DIR}/games/*.wgsl")
  foreach(src IN LISTS ARGN)
    get_filename_component(abs "${src}" ABSOLUTE)
    file(RELATIVE_PATH rel "${PROJECT_SOURCE_DIR}" "${abs}")
    string(REGEX REPLACE "^(engine|genres|kits|games)/" "" rel "${rel}")
    get_filename_component(name "${abs}" NAME_WE)
    set(header "${gen_root}/${rel}.hpp")
    get_filename_component(dir "${gen_root}/${rel}" DIRECTORY)
    set(resolved "${dir}/${name}.wgsl")
    add_custom_command(OUTPUT "${header}" "${resolved}"
      COMMAND ${CMAKE_COMMAND} -DIN=${abs} -DHEADER=${header} -DRESOLVED=${resolved}
              -DNAME=${name} -DROOTS=${PROJECT_SOURCE_DIR}/engine|${PROJECT_SOURCE_DIR}/genres|${PROJECT_SOURCE_DIR}/kits|${PROJECT_SOURCE_DIR}/games
              -P "${GE_WGSL_SCRIPT}"
      DEPENDS "${abs}" ${all_wgsl} "${GE_WGSL_SCRIPT}"
      COMMENT "wgsl: ${rel}"
      VERBATIM)
    target_sources(${target} PRIVATE "${header}")
    set_property(GLOBAL APPEND PROPERTY GE_WGSL_RESOLVED "${resolved}")
  endforeach()
  target_include_directories(${target} PUBLIC "$<BUILD_INTERFACE:${gen_root}>")
endfunction()

# The shaders_check target, once every ge_embed_wgsl call has run (the root CMakeLists.txt calls
# this last): every shader through `ge shader check` (engine/cli/shader.hpp). Each SET a shader
# declares (`#set`, engine/shader/features.hpp; one empty set when it declares none) is cut from
# the resolved text and compiled by Tint entry point by entry point, to SPIR-V or, on macOS, MSL:
# the whole cut text, then the text pruned to what the entry reaches, the two forms a pipeline
# may hand a GPU. An entry past its `#budget` fails too. It needs Tint (GE_TINT, from
# cmake/Dawn.cmake) and the ge command line (GE_CLI).
function(ge_add_shaders_check)
  if(NOT TARGET ge)
    message(STATUS "shaders_check: not made (it runs `ge shader check`, and GE_CLI is off)")
    return()
  endif()
  get_property(resolved GLOBAL PROPERTY GE_WGSL_RESOLVED)
  set(stamps)
  foreach(wgsl IN LISTS resolved)
    set(stamp "${wgsl}.checked")
    add_custom_command(OUTPUT "${stamp}"
      COMMAND ge shader check "${wgsl}" "--tint=${GE_TINT}" "--out=${wgsl}.check"
      COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
      DEPENDS "${wgsl}" ge
      COMMENT "tint: ${wgsl}"
      VERBATIM)
    list(APPEND stamps "${stamp}")
  endforeach()
  add_custom_target(shaders_check DEPENDS ${stamps})
endfunction()
