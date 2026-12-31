# THE PLUGIN CONTRACT's build half (docs/architecture.md § Plugins). Every directory
# genres/<name>/ (a genre: shooter, racing) or kits/<name>/ (a kit: bsp, mountain,
# skier...) with a CMakeLists.txt is a plugin; the root CMakeLists.txt adds them all, so a
# new plugin is a new directory and nothing is registered by hand. A plugin's CMakeLists.txt is
# one call:
#
#   ge_add_genre(mountain ENGINE core PLUGINS racing)
#
# which builds every .cpp under the directory (labs/, assets/, app/, cli/ and tool/ excepted) into the target ge_<name>,
# puts genres/ and kits/ on its include path (so its headers are spelled "<name>/<file>.hpp"), and links the
# engine targets it names (ENGINE core -> ge_core) and the plugins it names (PLUGINS racing ->
# ge_racing). A plugin with a presentation half (<root>/<name>/app/: the sounds and looks a genre
# shares) adds a third list, APP audio, naming the engine targets that half needs beyond the
# simulation's; app/ is built into ge_<name>_app, which links ge_<name> and those, so the
# simulation target never links a renderer or a synth. A half whose APP list names an engine
# target this build does not make (APP render with GE_GPU=OFF) is not built, and nothing that
# links it is either. A plugin's commands in a game's player CLI (<root>/<name>/cli/: a group of
# rows a game adds to its `<game>_cli`, engine/cli/game) are built into ge_<name>_cli, which links
# ge_<name> and ge_gamecli, so neither the plugin nor the game's window links the CLI's
# machinery. A half's shaders are embedded beside the call, under
# `if(TARGET ge_<name>_app)`: ge_embed_wgsl(ge_<name>_app app/<file>.wgsl). Those lists are the plugin's whole
# dependency contract: tools/check-plugins.mjs (make agents-check) fails an #include outside them, a cycle, and a name that is not one
# lower-case word or that shadows an engine directory.
include_guard(GLOBAL)

function(ge_add_genre name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "ENGINE;PLUGINS;APP")
  get_filename_component(dir_name "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
  get_filename_component(root_dir "${CMAKE_CURRENT_SOURCE_DIR}" DIRECTORY)
  get_filename_component(root "${root_dir}" NAME)  # genres or kits
  if(NOT name STREQUAL dir_name)
    message(FATAL_ERROR "ge_add_genre(${name}) is called from ${root}/${dir_name}/. A plugin's "
      "name is its directory's: rename one of them (skill: plugins).")
  endif()
  if(NOT name MATCHES "^[a-z][a-z0-9]*$")
    message(FATAL_ERROR "plugin '${name}': a plugin name is one lower-case word, because it is "
      "the directory, the namespace ge::${name}, the target ge_${name} and the skill at once "
      "(skill: plugins).")
  endif()
  if(arg_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "ge_add_genre(${name}): unknown arguments ${arg_UNPARSED_ARGUMENTS}; "
      "the only lists are ENGINE <module>..., PLUGINS <plugin>... and APP <module>... (skill: plugins).")
  endif()

  file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
  list(FILTER sources EXCLUDE REGEX "/labs/")
  list(FILTER sources EXCLUDE REGEX "/${root}/${name}/assets/")
  set(tool_sources ${sources})
  list(FILTER tool_sources INCLUDE REGEX "/${root}/${name}/tool/")
  list(FILTER sources EXCLUDE REGEX "/${root}/${name}/tool/")
  set(cli_sources ${sources})
  list(FILTER cli_sources INCLUDE REGEX "/${root}/${name}/cli/")
  list(FILTER sources EXCLUDE REGEX "/${root}/${name}/cli/")
  set(app_sources ${sources})
  list(FILTER app_sources INCLUDE REGEX "/${root}/${name}/app/")
  list(FILTER sources EXCLUDE REGEX "/${root}/${name}/app/")
  if(app_sources AND NOT arg_APP)
    message(FATAL_ERROR "${root}/${name}/app/ has sources but ge_add_genre(${name}) has no APP "
      "list. Name the engine targets the presentation half links (APP audio) so it is built into "
      "ge_${name}_app (skill: plugins, § Add a plugin).")
  endif()
  set(target ge_${name})
  if(sources)
    add_library(${target} STATIC ${sources})
    set(scope PUBLIC)
  else()
    add_library(${target} INTERFACE)  # a header-only plugin
    set(scope INTERFACE)
  endif()
  # Installed, a plugin's headers sit beside the engine's (cmake/Packaging.cmake), so the include
  # root it inherits from ge_core serves it there.
  # A kit one game owns (games/<game>/kits/<name>/) has that kits/ as its root.
  target_include_directories(${target} ${scope} "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/genres>"
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/kits>" "$<BUILD_INTERFACE:${root_dir}>")
  foreach(module IN LISTS arg_ENGINE)
    target_link_libraries(${target} ${scope} ge_${module})
  endforeach()
  foreach(plugin IN LISTS arg_PLUGINS)
    target_link_libraries(${target} ${scope} ge_${plugin})
  endforeach()
  set_property(GLOBAL APPEND PROPERTY GE_PLUGIN_TARGETS ${target})

  # A plugin's command-line tool (<root>/<name>/tool/): the executable `<name>` beside the labs
  # in the build's root, linking the plugin, run by `ge tool <name> -- <its arguments>`.
  if(tool_sources AND (NOT DEFINED GE_HOST_TOOLS OR GE_HOST_TOOLS))
    add_executable(${name} ${tool_sources})
    target_link_libraries(${name} PRIVATE ${target})
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    set_property(GLOBAL APPEND PROPERTY GE_PLUGIN_TOOLS ${name})
  endif()

  # The plugin's group of commands in a game's player CLI (<root>/<name>/cli/).
  if(cli_sources AND TARGET ge_gamecli)
    add_library(${target}_cli STATIC ${cli_sources})
    target_link_libraries(${target}_cli PUBLIC ${target} ge_gamecli)
    set_property(GLOBAL APPEND PROPERTY GE_PLUGIN_TARGETS ${target}_cli)
  endif()

  set(missing "")
  foreach(module IN LISTS arg_APP)
    if(NOT TARGET ge_${module})
      list(APPEND missing ge_${module})
    endif()
  endforeach()
  if(app_sources AND missing)
    message(STATUS "plugin ${name}: ge_${name}_app is not built (${missing} not in this build)")
  elseif(app_sources)
    add_library(${target}_app STATIC ${app_sources})
    target_link_libraries(${target}_app PUBLIC ${target})
    foreach(module IN LISTS arg_APP)
      target_link_libraries(${target}_app PUBLIC ge_${module})
    endforeach()
    # The package publishes it when everything it links is published (cmake/Packaging.cmake).
    set_property(TARGET ${target}_app PROPERTY GE_APP_MODULES ${arg_APP})
    set_property(GLOBAL APPEND PROPERTY GE_PLUGIN_TARGETS ${target}_app)
  endif()
endfunction()
