# THE BUILD'S LICENCE (README § License, the licence tiers): what this configure builds, and
# under which licence each game it builds goes out. The tree has three tiers, each a directory's
# nearest LICENSE.md: MPL-2.0 (no LICENSE.md: the engine, Fall Line, the other genre plugins),
# GPL-2.0-or-later (the shooter kit's plugins, Shooter's Edge and its classic games' modules) and
# GPL-3.0-or-later (a game module whose source is under version 3, such as Doom 3's). A game goes out
# under the highest tier among its own directory and the modules it builds; Shooter's Edge builds
# the modules `SE_GAMES` lists (each `games/shooters_edge/games/<id>/`), every module when it is not
# set. `tools/check-plugins.mjs` holds that no lower tier includes a higher one, so this line
# is the whole story.
#
# `ge_build_licence()`, called once by the root CMakeLists.txt after the games are added, prints
# one line a game at configure time and writes `BUILD-LICENCE.txt` into the build directory, which
# the package installs beside the licence texts.
include_guard(GLOBAL)

# The SPDX tier of `dir`'s own LICENSE.md: MPL-2.0 when it has none.
function(ge_dir_licence dir out)
  set(spdx "MPL-2.0")
  if(EXISTS "${dir}/LICENSE.md")
    file(READ "${dir}/LICENSE.md" text)
    if(text MATCHES "GPL-3\\.0-or-later")
      set(spdx "GPL-3.0-or-later")
    elseif(text MATCHES "GPL-2\\.0-or-later")
      set(spdx "GPL-2.0-or-later")
    endif()
  endif()
  set(${out} "${spdx}" PARENT_SCOPE)
endfunction()

# The higher of two tiers.
function(ge_licence_max a b out)
  set(rank_MPL-2.0 0)
  set(rank_GPL-2.0-or-later 1)
  set(rank_GPL-3.0-or-later 2)
  if(${rank_${b}} GREATER ${rank_${a}})
    set(${out} "${b}" PARENT_SCOPE)
  else()
    set(${out} "${a}" PARENT_SCOPE)
  endif()
endfunction()

# The game modules under `game_dir`: the subdirectories of its games/ that hold a LICENSE.md of their own.
function(ge_game_modules game_dir out)
  file(GLOB children LIST_DIRECTORIES true "${game_dir}/games/*")
  set(found "")
  foreach(child IN LISTS children)
    if(IS_DIRECTORY "${child}" AND EXISTS "${child}/LICENSE.md")
      get_filename_component(id "${child}" NAME)
      list(APPEND found "${id}")
    endif()
  endforeach()
  list(SORT found)
  set(${out} "${found}" PARENT_SCOPE)
endfunction()

# `game_dirs`: the games this configure adds (their directories).
function(ge_build_licence)
  set(lines "")
  foreach(game_dir IN LISTS ARGN)
    get_filename_component(game "${game_dir}" NAME)
    ge_dir_licence("${game_dir}" tier)
    ge_game_modules("${game_dir}" modules)
    set(picked "${modules}")
    if(game STREQUAL "shooters_edge" AND DEFINED SE_GAMES)
      set(picked "")
      foreach(id IN LISTS SE_GAMES)
        if(id IN_LIST modules)
          list(APPEND picked "${id}")
        endif()
      endforeach()
    endif()
    set(detail "")
    foreach(id IN LISTS picked)
      ge_dir_licence("${game_dir}/games/${id}" module_tier)
      ge_licence_max("${tier}" "${module_tier}" tier)
      list(APPEND detail "${id} ${module_tier}")
    endforeach()
    set(line "${game}: ${tier}")
    if(detail)
      list(JOIN detail ", " joined)
      string(APPEND line " (modules: ${joined})")
    endif()
    message(STATUS "Licence: ${line}")
    list(APPEND lines "${line}")
  endforeach()
  list(JOIN lines "\n" body)
  file(WRITE "${CMAKE_BINARY_DIR}/BUILD-LICENCE.txt"
    "The licence each game of this build goes out under (README § License). The engine and its\n"
    "package are MPL-2.0; a game takes the highest licence among its own code and the modules\n"
    "it was built with.\n\n${body}\n")
endfunction()
