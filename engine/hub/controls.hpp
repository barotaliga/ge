// THE PAGES' CONTROLS (docs/hub.md § The pages' controls): every slider, checkbox and dropdown of
// the hub in the page's own look, and the window that opens over a page. A page writes the plain
// elements (`<input type="range">`, `<input type="checkbox">`, `<select>`) and no more: `html()`
// (page_parts.hpp) links the script on a page that has any.
//
// - A SLIDER and a CHECKBOX stay the browser's own elements with its drawing turned off, so keys,
//   touch and a screen reader work as ever. The script says how far the slider is (`--at`, 0..1).
// - A DROPDOWN is a `<select>` whose face is a button and a list of the page's own, with the keys a
//   select has. The select stays the value: a form sends it, and a script reads and sets `value`
//   and hears `input` and `change` on it as on any other.
// - DIMMED: `disabled` on the element, set at any time; its face and its Settings row follow.
// - A WINDOW is a `<dialog>` (`window_html`): `data-window="<id>"` on a button opens it, and on a
//   select makes it the dropdown's list, its radio buttons the choices (one name a
//   window: those of one name are one group over the whole page). Escape, a
//   press outside it and its own button close it; the focus goes back to what opened it.
//
// Without script the sliders, the checkboxes and the selects still work, in the same colours.
//
// ge:summary The hub's own sliders, checkboxes, dropdowns and windows: their style and script
// ge:keywords hub controls slider checkbox dropdown select listbox combobox dialog window modal
// ge:keywords dimmed disabled accessibility keyboard controls.js
// ge:skill net
// ge:test tests/hub_controls_test.cpp
#pragma once

#include <string>
#include <string_view>

namespace ge::hub {

// The controls' rules, the last of the stylesheet's (style.cpp).
std::string_view controls_css();
// `/controls.js`, and the tag that links it.
std::string_view controls_script();
std::string_view controls_tag();
// Whether a page's HTML has a control the script draws.
bool has_controls(std::string_view page);

// A window over the page, closed until something with `data-window="<id>"` opens it: its title, the
// button that closes it and `body` (HTML). It goes after the page's <main>.
std::string window_html(const std::string& id, const std::string& title, const std::string& body);

}  // namespace ge::hub
