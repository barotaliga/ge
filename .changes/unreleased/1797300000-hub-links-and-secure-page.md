---
type: Fixed
title: The hub's game links open the game, and its viewer draws when opened at 0.0.0.0
---

The hub's Join, Spectate and Open in the game links are now written in a scheme a browser accepts (`shooters-edge://`; an id's `_` is not allowed in a URL scheme, so Chrome opened them as a page on the hub). Run `<game>_cli link register` again to register the new scheme. A hub opened at `http://0.0.0.0:<port>/` now redirects to `localhost`, the address a browser counts as secure and so gives WebGPU, and prints that address when it starts; a page that still has no WebGPU says which address to open instead of showing a black canvas.
