// The movie group: a film's text file (movie/script.hpp) read, looked through and packed with no
// game running, by whoever writes one.
//
//   movie check <film>          every line that does not read, and files that are not beside it
//   movie show <film>           its scenes, cameras and files
//   movie pack <film> [<out>]   the film and its files as one .gesz
//
// ge:summary Toolkit rows: a .ges film checked, its scenes and files listed, packed as a .gesz
// ge:keywords toolkit movie film ges gesz check show pack scenes files machinima
// ge:skill agent-interface movie
// ge:test tests/toolkit_movie_test.cpp
#pragma once

#include <span>

#include "cli/toolkit/call.hpp"

namespace ge::toolkit {

std::span<const Row> movie_rows();

}  // namespace ge::toolkit
