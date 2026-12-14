// What the look's files share (look.cpp, look_cvars.cpp, look_cvars_world.cpp): the cvars'
// binding with a game's default, and the second half of add_cvars. Not part of the API: look.hpp
// is.
//
// ge:summary The classic look's internal helpers: binding a setting with a game's default
// ge:keywords look internal bind default_text add_world_cvars
// ge:skill classic shooter render
// ge:test tests/classic_look_test.cpp
#pragma once

#include <string>

#include "console/console.hpp"
#include "console/words.hpp"
#include "shooters_edge/classic/app/look.hpp"

namespace ge::classic::look {

namespace detail::look {

inline std::string default_text(double v) { return ge::console::number_text(v); }
inline std::string default_text(int32_t v) { return std::to_string(v); }
inline std::string default_text(bool v) { return v ? "1" : "0"; }
inline std::string default_text(const std::string& v) { return v; }

// Binds `spec` over `field` with the value `field` holds now as its default, so each game that
// sets its own Picture before registering keeps its own (the values' "(the default)" marks
// following, console/words.hpp's `values_for_default`).
template <class T>
ge::console::Cvar& bind(ge::console::Cvars& cv, ge::console::CvarSpec spec, T* field) {
  const std::string fallback = default_text(*field);  // the registry copies both
  const std::string values = ge::console::values_for_default(spec.values, fallback);
  spec.fallback = fallback;
  spec.values = values;
  return cv.bind(spec, field);
}

// add_cvars's second half (look_cvars_world.cpp): the world's and the players' settings.
void add_world_cvars(ge::console::Console& con, Picture& picture);

}  // namespace detail::look

}  // namespace ge::classic::look
