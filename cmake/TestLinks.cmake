# WHAT A TEST LINKS: the libraries of the directories its includes reach, and no others, so a test
# of one game never waits for another game's library and a change to one library relinks only the
# tests that use it.
#
#   ge_test_links(<out> <test source> <candidate target>...)
#
# sets <out> to the candidates the test needs. A candidate is needed when one of its sources sits
# in a directory the test reaches; a test reaches the directory of every header it includes
# ("<module>/<file>.hpp" under engine/, genres/, kits/ or games/; "bot/<dir>/<file>.hpp" from the
# tree's root), and from a directory every directory
# its headers include, and so on. A rig beside the tests (tests/<name>.hpp, included by its bare
# name) is read as part of the test. What a library's own sources call is that library's link
# interface, as for any other target.
#
# The reach is by directory, read from the text: coarser than the compiler's, never narrower, and
# it needs no build. A test that uses a library through none of its headers names it:
#
#   // test-links: <target> [<target>...]
include_guard(GLOBAL)

set(GE_TEST_LINK_ROOTS ${PROJECT_SOURCE_DIR}/engine ${PROJECT_SOURCE_DIR}/genres ${PROJECT_SOURCE_DIR}/kits
    ${PROJECT_SOURCE_DIR}/games ${PROJECT_SOURCE_DIR})
file(GLOB GE_TEST_LINK_GAME_KITS LIST_DIRECTORIES true ${PROJECT_SOURCE_DIR}/games/*/kits)
list(APPEND GE_TEST_LINK_ROOTS ${GE_TEST_LINK_GAME_KITS})

# The directories (absolute) the `#include "a/b.hpp"` lines of <file> name, and the tests' rigs it
# includes by bare name.
function(_ge_test_links_of_file file out_dirs out_rigs)
  file(STRINGS ${file} lines REGEX "^[ \t]*#[ \t]*include[ \t]+\"")
  set(dirs "")
  set(rigs "")
  foreach(line IN LISTS lines)
    string(REGEX REPLACE "^[ \t]*#[ \t]*include[ \t]+\"([^\"]+)\".*" "\\1" inc "${line}")
    if(inc MATCHES "/")
      foreach(root IN LISTS GE_TEST_LINK_ROOTS)
        if(EXISTS ${root}/${inc})
          get_filename_component(dir ${root}/${inc} DIRECTORY)
          list(APPEND dirs ${dir})
          break()
        endif()
      endforeach()
    elseif(EXISTS ${PROJECT_SOURCE_DIR}/tests/${inc})
      list(APPEND rigs ${PROJECT_SOURCE_DIR}/tests/${inc})
    endif()
  endforeach()
  list(REMOVE_DUPLICATES dirs)
  set(${out_dirs} "${dirs}" PARENT_SCOPE)
  set(${out_rigs} "${rigs}" PARENT_SCOPE)
endfunction()

# The directories <dir>'s headers include, read once.
function(_ge_test_links_of_dir dir out)
  string(MD5 key ${dir})
  get_property(known GLOBAL PROPERTY GE_TEST_LINK_DIR_${key} SET)
  if(NOT known)
    file(GLOB headers ${dir}/*.hpp ${dir}/*.h ${dir}/*.inc)
    set(all "")
    foreach(header IN LISTS headers)
      _ge_test_links_of_file(${header} dirs rigs)
      list(APPEND all ${dirs})
    endforeach()
    list(REMOVE_DUPLICATES all)
    list(REMOVE_ITEM all ${dir})
    set_property(GLOBAL PROPERTY GE_TEST_LINK_DIR_${key} "${all}")
  endif()
  get_property(all GLOBAL PROPERTY GE_TEST_LINK_DIR_${key})
  set(${out} "${all}" PARENT_SCOPE)
endfunction()

# Which candidates build a source of each directory, read once from the targets' SOURCES.
function(_ge_test_links_index)
  get_property(done GLOBAL PROPERTY GE_TEST_LINK_INDEXED)
  if(done)
    return()
  endif()
  set_property(GLOBAL PROPERTY GE_TEST_LINK_INDEXED TRUE)
  foreach(target IN LISTS ARGN)
    get_target_property(sources ${target} SOURCES)
    get_target_property(base ${target} SOURCE_DIR)
    if(NOT sources)
      continue()
    endif()
    set(dirs "")
    foreach(src IN LISTS sources)
      if(src MATCHES "^\\$<")
        continue()
      endif()
      get_filename_component(abs ${src} ABSOLUTE BASE_DIR ${base})
      get_filename_component(dir ${abs} DIRECTORY)
      list(APPEND dirs ${dir})
    endforeach()
    list(REMOVE_DUPLICATES dirs)
    foreach(dir IN LISTS dirs)
      string(MD5 key ${dir})
      set_property(GLOBAL APPEND PROPERTY GE_TEST_LINK_TARGETS_${key} ${target})
    endforeach()
  endforeach()
endfunction()

function(ge_test_links out src)
  _ge_test_links_index(${ARGN})
  # The test and its rigs, file by file.
  set(queue ${src})
  set(start "")
  while(queue)
    list(POP_FRONT queue file)
    string(MD5 key ${file})
    if(DEFINED seen_file_${key})
      continue()
    endif()
    set(seen_file_${key} TRUE)
    _ge_test_links_of_file(${file} dirs rigs)
    list(APPEND start ${dirs})
    list(APPEND queue ${rigs})
  endwhile()
  # Then directory by directory.
  set(queue ${start})
  set(links "")
  while(queue)
    list(POP_FRONT queue dir)
    string(MD5 key ${dir})
    if(DEFINED seen_dir_${key})
      continue()
    endif()
    set(seen_dir_${key} TRUE)
    get_property(targets GLOBAL PROPERTY GE_TEST_LINK_TARGETS_${key})
    list(APPEND links ${targets})
    _ge_test_links_of_dir(${dir} next)
    list(APPEND queue ${next})
  endwhile()
  # What the test names itself.
  file(STRINGS ${src} named REGEX "^// test-links: ")
  foreach(line IN LISTS named)
    string(REGEX REPLACE "^// test-links: +" "" names "${line}")
    string(REGEX REPLACE " +" ";" names "${names}")
    foreach(name IN LISTS names)
      if(TARGET ${name})
        list(APPEND links ${name})
      endif()
    endforeach()
  endforeach()
  list(REMOVE_DUPLICATES links)
  set(${out} "${links}" PARENT_SCOPE)
endfunction()
