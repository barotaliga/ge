// THE GAME BESIDE THE SETTINGS (docs/hub.md § Settings): the web viewer's `--preview --map=<map>`
// mode. One player stands still on a real map (client/tv/still_scene.hpp), drawn as Watch draws
// the one it follows, and every setting is seen at once: the page's config at the start, then each
// line it sends, a choice only pointed at with them. No match, no recording and no sound; the keys
// and the pointer stay the page's.
//
// IT COSTS LITTLE: the map's files alone, as for a match on it, and a picture drawn when something
// changed (`kSettleS` after it, and while anything is still coming) instead of every frame, so a
// phone that shows the settings is not kept busy.
//
// ge:summary The web viewer's preview mode: a still player beside the hub's settings
// ge:keywords web preview settings still-scene preview_in_page live page_commands hub
// ge:skill net shooter
#pragma once

#include "shooters_edge/client/content/files.hpp"
#include "web/fetch_files.hpp"
#include "web/viewer_args.hpp"

namespace shooters_edge::web {

// Drawn on the canvas `canvas` until the page closes; 1 with the page's line said when it cannot
// start.
int preview_in_page(const ge::web::ViewerArgs& args, const client::SearchPath& files,
                    ge::web::FileStore& kept, const char* canvas);

}  // namespace shooters_edge::web
