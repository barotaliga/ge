// HOW A DEATH BY A LENT WEAPON IS TOLD in the rules of any game wearing another's things
// (classic remix's `cr_items`, lent_things.hpp): what the weapon does to a body, and its name as
// the lending game writes it: "Ben was shot by Ana's Luger."
//
// ge:summary The death line of a weapon another game lends, by what its shot does
// ge:keywords lent-death obituary death-line cr_items lent-arm lent_death_line
// ge:skill classic shooter
// ge:test tests/shooters_edge_remix_q2_lent_arms_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "shooters_edge/classic/lent_things.hpp"

namespace ge::classic {

// How `victim` died of `killer`'s lent weapon (`self`: his own).
inline std::string lent_death_line(const LentArm& row, std::string_view victim,
                                   std::string_view killer, bool self) {
  std::string line(victim);
  const bool blast = row.shot == LentShot::grenade || row.shot == LentShot::rocket;
  if (self)
    return line + (blast                         ? " blew up."
                   : row.shot == LentShot::arc   ? " was electrocuted."
                   : row.shot == LentShot::flame ? " burned to death."
                                                 : " died.");
  line += row.shot == LentShot::blade   ? " was stabbed by "
          : row.shot == LentShot::arc   ? " was electrocuted by "
          : row.shot == LentShot::flame ? " was burned by "
          : blast                       ? " was blown up by "
                                        : " was shot by ";
  line += killer;
  line += "'s ";
  line += row.title.empty() ? row.name : row.title;
  return line + ".";
}

}  // namespace ge::classic
