// What the server browser's files share and nothing else reads: the words of a setting, upper
// case, and a server's text made printable (servers_page.cpp, servers_page_draw.cpp).
//
// ge:summary The server browser's text helpers its settings and its drawing share
// ge:keywords server-browser servers internal split-words upper printable
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#pragma once

#include <string>
#include <vector>

namespace shooters_edge::menu::detail::servers_page {

// `text` cut at spaces, commas and semicolons.
std::vector<std::string> split_words(const std::string& text);
// `s` with its letters a to z in upper case.
std::string upper(std::string s);
// Text a server sent, made printable: the high-bit letters folded to plain ones, control bytes
// dropped.
std::string printable(const std::string& s);

}  // namespace shooters_edge::menu::detail::servers_page
