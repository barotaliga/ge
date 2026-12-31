// PAGES, AND WHAT LIES FLAT ON THE PICTURE, at a time (movie/moment.hpp asks): where someone shown
// on a page stands so that they are as tall in the picture as the film says, how a title comes and
// goes, how far a transition has come. All of it a pure function of the timeline and the time.
//
// A page has no world. It is looked at along +z from the origin through a narrow lens, and each
// one shown on it stands as far off as makes them their size, so a game draws them as it draws
// anyone, with nothing behind them but the page's colour or picture.
//
// ge:summary A film's title pages, titles and transitions at a time: places, ways in and out
// ge:keywords movie page title-page figure credits roll transition dissolve wipe flash join slide
// ge:skill movie
// ge:test tests/movie_page_test.cpp
#pragma once

#include "movie/moment.hpp"

namespace ge::movie {

camera::Pose page_pose();
// The window a lens is meant for, and the shape of a film that says none.
inline constexpr double kWindow = 16.0 / 9;

Vec3 page_place(const Plan& plan, const ActorTrack& actor, const Posed& posed);
Flat flat_at(const Block& block, double t);
// The transition at `t` into `m`: its fade, its white or its join.
void join_at(const Plan& plan, double t, Moment& m);

}  // namespace ge::movie
