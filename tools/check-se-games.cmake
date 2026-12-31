# THE BUILD'S LICENCE, SUBSET BY SUBSET (`make se-games-check`, CI's gates): Shooter's Edge goes out
# under the highest tier among its own directory and the game modules `SE_GAMES` picks
# (cmake/Licence.cmake). This runs that rule, in CMake's script mode with nothing configured, for
# every subset a build can pick (no module, each module alone, every module, `SE_GAMES` unset),
# and holds each line of BUILD-LICENCE.txt to a tier this script works out on its own from each
# LICENSE.md's `SPDX-License-Identifier:` line. It runs twice: on the tree, and on a made tree
# with one module of each GPL tier, so the rule is held before any real module exists.
#
# It also fails a game module's LICENSE.md that names no tier on its SPDX line, or whose SPDX line
# and cmake/Licence.cmake's reading of the whole file disagree (a GPL-2.0 text that quotes
# "GPL-3.0-or-later" in its prose would ship as v3).
#
#   cmake -P tools/check-se-games.cmake
#
# ge:summary Holds BUILD-LICENCE.txt for every SE_GAMES subset to each module's SPDX tier (make se-games-check)
# ge:keywords ci check licence tiers se-games build-licence spdx game-module subsets gpl
# ge:skill build
cmake_minimum_required(VERSION 3.25)

get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
include("${root}/cmake/Licence.cmake")

set(failures 0)
macro(fail text)
  message(SEND_ERROR "se-games-check: ${text}")
  math(EXPR failures "${failures} + 1")
endmacro()

# The tier on `dir/LICENSE.md`'s SPDX line, read apart from cmake/Licence.cmake: MPL-2.0 when the
# directory has no LICENSE.md, "" when its SPDX line is missing or names no tier we know.
function(spdx_tier dir out)
  set(tier "MPL-2.0")
  if(EXISTS "${dir}/LICENSE.md")
    set(tier "")
    file(STRINGS "${dir}/LICENSE.md" ids REGEX "^SPDX-License-Identifier: ")
    if(ids MATCHES "^SPDX-License-Identifier: (MPL-2\\.0|GPL-2\\.0-or-later|GPL-3\\.0-or-later)$")
      set(tier "${CMAKE_MATCH_1}")
    endif()
  endif()
  set(${out} "${tier}" PARENT_SCOPE)
endfunction()

# The line BUILD-LICENCE.txt should hold for `game_dir` with `picked` modules.
function(expected_line game_dir picked out)
  get_filename_component(game "${game_dir}" NAME)
  spdx_tier("${game_dir}" tier)
  set(detail "")
  foreach(id IN LISTS picked)
    spdx_tier("${game_dir}/games/${id}" module_tier)
    # Ranked here, not by ge_licence_max, so a wrong ranking there shows.
    if(module_tier STREQUAL "GPL-3.0-or-later" OR
       (module_tier STREQUAL "GPL-2.0-or-later" AND tier STREQUAL "MPL-2.0"))
      set(tier "${module_tier}")
    endif()
    list(APPEND detail "${id} ${module_tier}")
  endforeach()
  set(line "${game}: ${tier}")
  if(detail)
    list(JOIN detail ", " joined)
    string(APPEND line " (modules: ${joined})")
  endif()
  set(${out} "${line}" PARENT_SCOPE)
endfunction()

# One subset: `mode` is "unset" or "set" (then `picked` is SE_GAMES, possibly empty).
function(check_subset game_dir mode picked work)
  file(REMOVE_RECURSE "${work}")
  file(MAKE_DIRECTORY "${work}")
  set(CMAKE_BINARY_DIR "${work}")
  if(mode STREQUAL "unset")
    unset(SE_GAMES)
    ge_game_modules("${game_dir}" picked)
    set(label "SE_GAMES unset")
  else()
    set(SE_GAMES "${picked}")
    set(label "SE_GAMES=\"${picked}\"")
  endif()
  ge_build_licence("${game_dir}")
  expected_line("${game_dir}" "${picked}" want)
  file(STRINGS "${work}/BUILD-LICENCE.txt" lines)
  if(NOT want IN_LIST lines)
    list(JOIN lines "\n  " got)
    message(SEND_ERROR "se-games-check: ${game_dir} with ${label}: BUILD-LICENCE.txt lacks "
      "\"${want}\"; it holds:\n  ${got}\n"
      "next: make cmake/Licence.cmake pick the modules SE_GAMES names and rank their tiers as the "
      "LICENSE.md files' SPDX lines say")
    set(bad 1 PARENT_SCOPE)
  else()
    message(STATUS "se-games-check: ${label}: ${want}")
    set(bad 0 PARENT_SCOPE)
  endif()
endfunction()

# Every subset of one game directory, and its modules' LICENSE.md files.
function(check_game game_dir work)
  set(count 0)
  spdx_tier("${game_dir}" own)
  if(own STREQUAL "")
    message(SEND_ERROR "se-games-check: ${game_dir}/LICENSE.md has no SPDX line naming "
      "MPL-2.0, GPL-2.0-or-later or GPL-3.0-or-later; next: add one")
    math(EXPR count "${count} + 1")
  endif()
  ge_game_modules("${game_dir}" modules)
  foreach(id IN LISTS modules)
    spdx_tier("${game_dir}/games/${id}" spdx)
    ge_dir_licence("${game_dir}/games/${id}" read)
    if(spdx STREQUAL "" OR spdx STREQUAL "MPL-2.0")
      message(SEND_ERROR "se-games-check: ${game_dir}/games/${id}/LICENSE.md: a game module's "
        "SPDX line must name GPL-2.0-or-later or GPL-3.0-or-later; next: add it")
      math(EXPR count "${count} + 1")
    elseif(NOT spdx STREQUAL read)
      message(SEND_ERROR "se-games-check: ${game_dir}/games/${id}/LICENSE.md: its SPDX line says "
        "${spdx} but cmake/Licence.cmake reads the file as ${read} (the other tier's name is in "
        "its prose); next: word the prose so only its own tier is named")
      math(EXPR count "${count} + 1")
    endif()
  endforeach()
  check_subset("${game_dir}" unset "" "${work}/unset")
  math(EXPR count "${count} + ${bad}")
  check_subset("${game_dir}" set "" "${work}/none")
  math(EXPR count "${count} + ${bad}")
  foreach(id IN LISTS modules)
    check_subset("${game_dir}" set "${id}" "${work}/${id}")
    math(EXPR count "${count} + ${bad}")
  endforeach()
  list(LENGTH modules n)
  if(n GREATER 1)
    check_subset("${game_dir}" set "${modules}" "${work}/all")
    math(EXPR count "${count} + ${bad}")
  endif()
  set(game_failures "${count}" PARENT_SCOPE)
endfunction()

set(work "${root}/build/se-games-check")
file(REMOVE_RECURSE "${work}")

# The tree as it is.
check_game("${root}/games/shooters_edge" "${work}/tree")
math(EXPR failures "${failures} + ${game_failures}")

# A made tree: a GPL-2.0-or-later game with a v2 module and a v3 module, so the rule that a v3
# module lifts the whole build to v3, and only when picked, is held today.
set(made "${work}/made/shooters_edge")
foreach(entry "${made}|GPL-2.0-or-later" "${made}/games/q2|GPL-2.0-or-later" "${made}/games/d3|GPL-3.0-or-later")
  string(REPLACE "|" ";" parts "${entry}")
  list(GET parts 0 dir)
  list(GET parts 1 spdx)
  file(WRITE "${dir}/LICENSE.md" "# Licence\n\nSPDX-License-Identifier: ${spdx}\n")
endforeach()
check_game("${made}" "${work}/made-run")
math(EXPR failures "${failures} + ${game_failures}")
# The made tree's tiers, stated outright as well as derived: d3 alone or with q2 is v3, q2 alone v2.
foreach(entry "d3|GPL-3.0-or-later" "q2|GPL-2.0-or-later" "d3,q2|GPL-3.0-or-later" "|GPL-2.0-or-later")
  string(FIND "${entry}" "|" bar)
  string(SUBSTRING "${entry}" 0 ${bar} picked)
  math(EXPR after "${bar} + 1")
  string(SUBSTRING "${entry}" ${after} -1 tier)
  string(REPLACE "," ";" picked "${picked}")
  set(SE_GAMES "${picked}")
  set(CMAKE_BINARY_DIR "${work}/made-fixed")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}")
  ge_build_licence("${made}")
  file(STRINGS "${CMAKE_BINARY_DIR}/BUILD-LICENCE.txt" lines REGEX "^shooters_edge: ")
  if(NOT lines MATCHES "^shooters_edge: ${tier}")
    fail("SE_GAMES=\"${picked}\" on the made tree gives \"${lines}\", not ${tier}; next: fix the ranking in cmake/Licence.cmake")
  endif()
endforeach()

file(REMOVE_RECURSE "${work}")
if(failures GREATER 0)
  message(FATAL_ERROR "se-games-check: ${failures} failure(s) above")
endif()
message(STATUS "se-games-check: ok")
