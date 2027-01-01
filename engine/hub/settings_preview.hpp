// WHAT THE SETTINGS LOOK LIKE (docs/hub.md § The settings seen as they change): beside the rows of
// the Settings page the game itself draws one of its maps, and every change shows in it at once.
//
// - Whose game and which map: the page's `?game=` and `?map=` (the picture the visitor came from,
//   picture_buttons.hpp), else the first game whose files are open and that names a map for it
//   (`HubSpec::preview_map`). No such map: no preview, the page is its rows alone.
// - The game is the ordinary viewer told `--preview --map=<map>` (web/viewer_args.hpp), with the
//   map's own pack. It waits in a <template>: the script puts it on the page only when the browser
//   can draw it (a secure page, WebGPU, no wish to save data) and the page is in view.
// - Until it draws, and where it cannot, the picture of the first row that has one
//   (pick_window.hpp) stands there and follows the choice.
// - A change goes to the game as a console line (`Module.geCommands`), each row whose value moved.
//   A choice pointed at in a pick window is shown and not kept: leaving it sends the kept values.
//
// ge:summary The Settings page's live preview: the viewer beside the rows, told each change
// ge:keywords hub settings-page preview live-preview preview_map viewer try-out hover
// ge:skill net
// ge:test tests/hub_settings_preview_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

struct PreviewOf {
  std::string game;  // "" on a hub of one game
  std::string map;   // "": no preview
};
// The game and the map the page `target` asks for, or the first there are.
PreviewOf preview_of(const HubSpec& spec, const Site& site, std::string_view target);

// The preview ("" without one): the place, the picture that stands in, the viewer kept aside.
std::string preview_html(const HubSpec& spec, const Site& site, const PreviewOf& of);
// `gePreview`, which the page's own script (settings_page.cpp) tells each change; on every Settings
// page, with a preview or not.
std::string_view preview_script();
std::string_view preview_css();

}  // namespace ge::hub
