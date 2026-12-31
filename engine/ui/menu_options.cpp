// The menu's own settings, registered: what each is called, what it takes and what a player reads.
//
// ge:summary menu_scale, menu_fill, menu_padding, menu_align and menu_advanced registered with
// ge:summary their help
// ge:keywords ui menu settings cvar menu_scale menu_fill menu_padding menu_align menu_advanced
// ge:keywords bind help
// ge:skill ui console
// ge:test tests/ui_menu_size_test.cpp
#include "ui/menu_options.hpp"

namespace ge::ui {

void MenuOptions::bind(console::Cvars& cvars, bool sized) {
  cvars.bind(
      {.name = "menu_advanced",
       .fallback = "0",
       .flags = console::kArchive,
       .help = "Whether the settings pages show every row or only the ones most players want.",
       .kind = console::CvarKind::boolean,
       .values = "0: the simple rows (the default); 1: the advanced ones too"},
      &advanced);
  if (!sized) return;
  cvars.bind({.name = "menu_scale",
              .fallback = "1",
              .flags = console::kArchive,
              .help = "How large the menu is.",
              .min = kLeastMenuScale,
              .max = 1,
              .values = "0.25..1: that share of its full size, 0.5 half as large (1 the default)",
              .related = "menu_fill menu_padding menu_align"},
             &scale);
  cvars.bind({.name = "menu_fill",
              .fallback = "1",
              .flags = console::kArchive,
              .help = "Whether a menu made smaller uses the room that frees.",
              .kind = console::CvarKind::boolean,
              .values = "0: the same page, smaller; 1: more rows and longer words in sight (the "
                        "default)",
              .related = "menu_scale menu_padding"},
             &fill);
  cvars.bind({.name = "menu_padding",
              .fallback = "0.05",
              .flags = console::kArchive,
              .help = "How much of the window a smaller menu keeps free at each edge.",
              .min = 0,
              .max = kMostMenuPadding,
              .values = "0..0.25: that share of the window's height (0.05 the default), "
                        "nothing at full size",
              .related = "menu_scale menu_fill"},
             &padding);
  cvars.bind({.name = "menu_align",
              .fallback = "0",
              .flags = console::kArchive,
              .help = "Where a smaller menu stands in the window.",
              .kind = console::CvarKind::integer,
              .min = 0,
              .max = 1,
              .values = "0: in the middle (the default); 1: at the top",
              .related = "menu_scale menu_padding"},
             &align);
}

}  // namespace ge::ui
