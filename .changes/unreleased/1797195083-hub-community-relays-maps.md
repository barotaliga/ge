---
type: Added
title: The hub lists the relays' recordings and fetches maps it lacks
---

A hub now lists the recordings a game's TV relays keep (`hub_demo_relays`, with `browsed` for every relay a browsed server names) on its Demos page and fetches one into its archive when a visitor watches it; with a web viewer served, Watch in the page is each demo's main button. A game can hand the hub web map sources (`hub_map_backends_<game>`, `HubSpec::map_backends`, `map_wanted`, `map_step`): a page whose map the hub lacks waits while it is fetched and then plays. Folders beside the viewer's packs are mounted as loose game folders. A browse master that does not resolve is left out with a warning instead of stopping the hub, and the status line counts the browse's asks and answers.
