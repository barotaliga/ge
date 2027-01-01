// THE VISITOR'S CONFIG IN A PAGE (docs/hub.md § The visitor's settings): the one script the
// Settings page changes it by, and a page with a picture reads it by.
// It is `gePrefs` in the page, over the text the browser keeps (`localStorage`, `ge-config`):
//
//   read(), keep(text)     the text; `keep` says false when the browser kept nothing (the page
//                          goes on with it all the same)
//   get(text, name)        the value the text leaves the setting at: its last line, else the
//                          game's default (`HubSetting::value`)
//   put(text, name, value) the text with the setting so. Its last line is changed where it stands,
//                          or one is added; a text row (a code that sets several settings) goes to
//                          the end, and so does any setting a text row's line stands after, since a
//                          later line wins. Then the lines the row names along with it
//                          (`HubSetting::along`), those that are not so already. An empty text row
//                          is taken out.
//   same(a, b)             whether two values are one ("1" and "1.0")
//   send(was, now)         the lines in `now` that are not in `was`, to the running game
//
// ge:summary The page script that reads and changes a visitor's config, its lines sent to the game
// ge:keywords hub config ge-config localstorage visitor-config setting line along linked-settings
// ge:skill net
// ge:test tests/hub_settings_page_test.cpp
#pragma once

#include <string>

#include "hub/spec.hpp"

namespace ge::hub {

std::string config_script(const HubSpec& spec);

}  // namespace ge::hub
