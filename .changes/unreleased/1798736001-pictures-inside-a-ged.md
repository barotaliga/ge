---
type: Added
title: Small pictures inside a .ged, in DEMOS and on the hub
---

A `.ged` can carry small pictures: its closing scores and its best moments. DEMOS shows them beside the scores, and a click on a moment plays from just before it. The hub shows them on the demo's page and the match's page and serves each as a JPEG (`/d/{abc}/{sha256}-{n}.jpg`). `replay/pictures.hpp` makes, writes and reads them. Older programs read such a file as before.
