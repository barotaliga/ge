// THE BUTTONS UNDER THE PICTURE on the Watch, Demo, Play and Join pages (docs/hub.md § Watching in
// a browser), and what the browser keeps of them between visits: the sound and how loud, the finer
// pictures, the theatre (the picture as large as the window takes, the panel beside it), and the
// whole screen (the picture alone).
//
// ge:summary The buttons under the hub's picture: sound and volume, finer, theatre, fullscreen
// ge:keywords hub picture-buttons theatre fullscreen finer sound-button volume size_buttons
// ge:keywords watch_main finer_script localstorage
// ge:skill net
// ge:test tests/hub_watch_test.cpp
#pragma once

#include <string>

#include "hub/spec.hpp"

namespace ge::hub {

// The page's <main>, wide from the first paint for a visitor who chose the theatre before.
std::string watch_main();
// The buttons and their script, hidden until there is a picture; the speaker until it has sound.
std::string size_buttons(const HubSpec& spec);
// The viewer told to take the finer files, unless the visitor turned them off.
std::string finer_script(const HubSpec& spec);

}  // namespace ge::hub
